// GuestPtr: game code written for 32-bit pointers, run as native arm64 with 64-bit pointers.
// Input: IR from a 32-bit-pointer target (arm64_32). Every pointer kept in memory stays 4 bytes:
// it holds a guest offset. In registers a pointer is a host address, base + offset.
//   load ptr  -> load i32, host = off ? base + off : null
//   store ptr -> store i32 (p ? p - base : 0)
//   ptrtoint / inttoptr convert the same way; types in memory map ptr -> i32 (same size and
//   alignment, so every struct keeps its layout).
// The program's own image (code and data) is mirrored at base + 0x60000000 (mach_vm_remap), and
// every use of a global or function's address goes through the mirror, so it fits in 32 bits.
// Output: arm64-apple-macosx IR.
#include "llvm/IR/Constants.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/IntrinsicInst.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/Operator.h"
#include "llvm/IR/PassManager.h"
#include "llvm/IR/ReplaceConstant.h"
#include "llvm/IR/Verifier.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Plugins/PassPlugin.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/raw_ostream.h"
#include <set>
#include <map>
#include <fstream>

using namespace llvm;

static cl::opt<std::string> HostSyms("guestptr-host", cl::desc("file of host symbol names (their globals hold host values)"), cl::init(""));
static cl::opt<bool> NullBase("guestptr-nullbase", cl::desc("guest 0 is the window's base, not host null: no null checks"), cl::init(false));
static cl::opt<std::string> AbsSyms("guestptr-abs", cl::desc("file of 'name value' absolute guest symbols"), cl::init(""));

namespace {
constexpr uint64_t kMirror = 0x60000000ull; // (src/platform/macos/guest_memory.cpp: below 2 GB)

struct Rewriter {
    Module& M;
    LLVMContext& C;
    const DataLayout OldDL;
    Type *I32, *I64, *Ptr;
    DenseMap<Type*, Type*> tmap;
    std::set<std::string> host;
    std::map<std::string, uint64_t> abs;
    GlobalVariable *gBase = nullptr, *gDelta = nullptr;
    Constant* header = nullptr;
    unsigned nLoad = 0, nStore = 0, nCast = 0, nGlob = 0, nArgs = 0, nHostNull = 0, nSret = 0, nHostCall = 0, nRet = 0, nLabel = 0;
    std::vector<std::string> problems;

    explicit Rewriter(Module& m) : M(m), C(m.getContext()), OldDL(m.getDataLayout())
    {
        I32 = Type::getInt32Ty(C); I64 = Type::getInt64Ty(C); Ptr = PointerType::get(C, 0);
        if (!HostSyms.empty()) { std::ifstream f(HostSyms); std::string s; while (f >> s) host.insert(s); }
        if (!AbsSyms.empty()) { std::ifstream f(AbsSyms); std::string s; uint64_t v; while (f >> s >> std::hex >> v) abs[s] = v; }
    }

    bool hasPtr(Type* T)
    {
        if (T->isPointerTy()) return true;
        if (auto* S = dyn_cast<StructType>(T)) { for (Type* E : S->elements()) if (hasPtr(E)) return true; return false; }
        if (auto* A = dyn_cast<ArrayType>(T)) return hasPtr(A->getElementType());
        if (auto* V = dyn_cast<VectorType>(T)) return hasPtr(V->getElementType());
        return false;
    }
    Type* mapT(Type* T)
    {
        if (T->isPointerTy()) return I32;
        if (!hasPtr(T)) return T;
        auto it = tmap.find(T);
        if (it != tmap.end()) return it->second;
        Type* R = T;
        if (auto* S = dyn_cast<StructType>(T)) {
            SmallVector<Type*, 8> el;
            if (S->isLiteral()) { for (Type* E : S->elements()) el.push_back(mapT(E)); R = StructType::get(C, el, S->isPacked()); }
            else {
                StructType* N = StructType::create(C, (S->getName() + ".g").str());
                tmap[T] = N;
                for (Type* E : S->elements()) el.push_back(mapT(E));
                N->setBody(el, S->isPacked());
                R = N;
            }
        } else if (auto* A = dyn_cast<ArrayType>(T)) R = ArrayType::get(mapT(A->getElementType()), A->getNumElements());
        else if (auto* V = dyn_cast<FixedVectorType>(T)) R = FixedVectorType::get(mapT(V->getElementType()), V->getNumElements());
        tmap[T] = R;
        return R;
    }
    static std::string plain(const GlobalValue* G)
    {
        StringRef n = G->getName();
        if (n.starts_with("\1")) { n = n.drop_front(); if (n.starts_with("_")) n = n.drop_front(); } // (an asm label: Mach-O's own _)
        return n.str();
    }
    bool isHost(const GlobalValue* G) { return host.count(plain(G)) != 0; }
    // the function a call names, even when the call's type differs from the declaration's (getCalledFunction()
    // gives null then: the x64 rewrites leave such calls, and a call to gt4_tty went unrewritten into the mirror)
    static Function* callee(CallBase* CB) { return dyn_cast<Function>(CB->getCalledOperand()->stripPointerCasts()); }
    const uint64_t* absAddr(const GlobalValue* G)
    {
        auto it = abs.find(plain(G));
        return it == abs.end() ? nullptr : &it->second;
    }

    // a pointer constant as the guest offset it will have
    Constant* guestConst(Constant* P)
    {
        if (P->isNullValue() || isa<UndefValue>(P)) return ConstantInt::get(I32, 0);
        if (auto* CE = dyn_cast<ConstantExpr>(P); CE && CE->getOpcode() == Instruction::IntToPtr)
        {
            if (auto* CI = dyn_cast<ConstantInt>(CE->getOperand(0))) return ConstantInt::get(I32, CI->getZExtValue() & 0xFFFFFFFFu);
            problems.push_back("inttoptr of a non-integer constant");
            return ConstantInt::get(I32, 0);
        }
        APInt off(32, 0);
        const Value* b = P->stripAndAccumulateConstantOffsets(OldDL, off, true);
        if (auto* BA = dyn_cast<BlockAddress>(b)) { // a label's address in data: through the mirror, as below
            Constant* d = ConstantExpr::getSub(ConstantExpr::getPtrToInt(const_cast<BlockAddress*>(BA), I64), ConstantExpr::getPtrToInt(header, I64));
            return ConstantExpr::getTrunc(ConstantExpr::getAdd(d, ConstantInt::get(I64, kMirror + off.getZExtValue())), I32);
        }
        auto* G = dyn_cast<GlobalValue>(b);
        if (!G) { problems.push_back("pointer constant not on a global"); return ConstantInt::get(I32, 0); }
        if (const uint64_t* a = absAddr(G)) return ConstantInt::get(I32, *a + off.getZExtValue());
        Constant* d = ConstantExpr::getSub(ConstantExpr::getPtrToInt(const_cast<GlobalValue*>(G), I64), ConstantExpr::getPtrToInt(header, I64));
        d = ConstantExpr::getAdd(d, ConstantInt::get(I64, kMirror + off.getZExtValue()));
        return ConstantExpr::getTrunc(d, I32);
    }
    Constant* mapConst(Constant* K)
    {
        Type* T = K->getType();
        if (!hasPtr(T)) return K;
        if (T->isPointerTy()) return guestConst(K);
        Type* N = mapT(T);
        if (isa<ConstantAggregateZero>(K)) return ConstantAggregateZero::get(N);
        if (isa<PoisonValue>(K)) return PoisonValue::get(N);
        if (isa<UndefValue>(K)) return UndefValue::get(N);
        SmallVector<Constant*, 16> el;
        for (unsigned i = 0, n = K->getNumOperands(); i < n; i++) el.push_back(mapConst(cast<Constant>(K->getOperand(i))));
        if (auto* S = dyn_cast<StructType>(N)) return ConstantStruct::get(S, el);
        if (auto* A = dyn_cast<ArrayType>(N)) return ConstantArray::get(A, el);
        if (isa<VectorType>(N)) return ConstantVector::get(el);
        problems.push_back("aggregate constant kind");
        return K;
    }

    void globals()
    {
        header = M.getOrInsertGlobal("_mh_execute_header", Type::getInt8Ty(C));
        gBase = cast<GlobalVariable>(M.getOrInsertGlobal("gt4_guest_base", Ptr));
        gDelta = cast<GlobalVariable>(M.getOrInsertGlobal("gt4_mirror_delta", I64));
        host.insert("gt4_guest_base"); host.insert("gt4_mirror_delta"); host.insert("_mh_execute_header");
        std::vector<GlobalVariable*> gvs;
        for (GlobalVariable& G : M.globals()) gvs.push_back(&G);
        for (GlobalVariable* G : gvs) {
            if (isHost(G) || G->getName().starts_with("llvm.")) continue;
            Type* T = G->getValueType();
            Type* N = mapT(T);
            if (N == T && (!G->hasInitializer() || !hasPtr(G->getInitializer()->getType()))) continue;
            auto* NG = new GlobalVariable(M, N, G->isConstant(), G->getLinkage(),
                                          G->hasInitializer() ? mapConst(G->getInitializer()) : nullptr, "", G,
                                          G->getThreadLocalMode(), 0);
            NG->copyAttributesFrom(G);
            NG->takeName(G);
            G->replaceAllUsesWith(NG);
            G->eraseFromParent();
        }
    }

    // The address of something in the image, in the mirror (where a 32-bit value can hold it). Whichever copy of the code
    // runs, the compiler may hand over either copy's address: PC-relative (adrp) gives the running copy's, an absolute one
    // (a constant-pool word, as for a vector of label addresses) the image's. So the address is taken as it comes and moved
    // up by the mirror delta when it is in the image, below the guest window. (G - image start + mirror, the earlier form,
    // went wrong when one side came PC-relative from the mirror and the other absolute from the image.)
    Value* inMirror(IRBuilder<>& B, Constant* X, Value* base, Value* delta)
    {
        Value* raw = B.CreatePtrToInt(X, I64);
        Value* below = B.CreateICmpULT(raw, B.CreatePtrToInt(base, I64));
        return B.CreateIntToPtr(B.CreateSelect(below, B.CreateAdd(raw, delta), raw), Ptr);
    }
    Value* toHost(IRBuilder<>& B, Value* off, Value* base)
    {
        Type* T = off->getType();
        if (auto* V = dyn_cast<FixedVectorType>(T)) {
            Value* r = PoisonValue::get(FixedVectorType::get(Ptr, V->getNumElements()));
            for (unsigned i = 0; i < V->getNumElements(); i++) r = B.CreateInsertElement(r, toHost(B, B.CreateExtractElement(off, i), base), i);
            return r;
        }
        // inttoptr, not a GEP on base: the result may point at anything (a local, a global's
        // mirror), and the optimiser must not assume it only reaches the window's own object
        Value* h = B.CreateIntToPtr(B.CreateAdd(B.CreatePtrToInt(base, I64), B.CreateZExt(off, I64)), Ptr);
        if (NullBase) return h;
        return B.CreateSelect(B.CreateICmpNE(off, ConstantInt::get(I32, 0)), h, ConstantPointerNull::get(cast<PointerType>(Ptr)));
    }
    Value* toGuest(IRBuilder<>& B, Value* p, Value* base)
    {
        Type* T = p->getType();
        if (auto* V = dyn_cast<FixedVectorType>(T)) {
            Value* r = PoisonValue::get(FixedVectorType::get(I32, V->getNumElements()));
            for (unsigned i = 0; i < V->getNumElements(); i++) r = B.CreateInsertElement(r, toGuest(B, B.CreateExtractElement(p, i), base), i);
            return r;
        }
        Value* d = B.CreateTrunc(B.CreateSub(B.CreatePtrToInt(p, I64), B.CreatePtrToInt(base, I64)), I32);
        if (NullBase) return d;
        return B.CreateSelect(B.CreateIsNull(p), ConstantInt::get(I32, 0), d);
    }

    void function(Function& F)
    {
        if (F.isDeclaration()) return;
        IRBuilder<> E(&*F.getEntryBlock().getFirstInsertionPt());
        auto* base = E.CreateLoad(Ptr, gBase, "gt4.base");
        auto* delta = E.CreateLoad(I64, gDelta, "gt4.delta");
        std::set<Instruction*> skip{base, delta};
        // Pointer parameters: decomp files disagree on prototypes (an int in one, a pointer in another; recompiled code
        // calls through unprototyped declarations), so a guest offset can arrive where a pointer is expected. A real
        // host pointer is never below 4 GB on macOS (the 4 GB zero page, the window above it), so one below is a guest
        // offset: rebase it.
        for (Argument& A : F.args()) {
            if (!A.getType()->isPointerTy() || A.use_empty()) continue;
            // (the struct-return pointer too: recompiled callers pass the result's guest address, RacePS2Base__render_cars's
            // to func_0041B898)
            if (F.getParamAttribute(A.getArgNo(), Attribute::ByVal).isValid()) continue;
            // built by hand (no folding) so every new instruction is known and left alone below
            // A 32-bit int passed for a pointer may come zero- or sign-extended (AArch64 leaves the top half to the caller:
            // 0xFFFFFFFF9A8FFB20 for a stack address above 2 GB), so a value whose top half is all zeros, or all ones with
            // bit 31 set, is a guest offset; so is one with anything else above bit 46, where macOS has no addresses (two
            // 32-bit values side by side): not 2^32 <= v < 2^47. Its low 32 bits are used.
            auto* i = CastInst::Create(Instruction::PtrToInt, &A, I64, "gt4.arg", E.GetInsertPoint());
            auto* sh = BinaryOperator::Create(Instruction::Sub, i, ConstantInt::get(I64, 1ull << 32), "", E.GetInsertPoint());
            auto* lt = new ICmpInst(E.GetInsertPoint(), ICmpInst::ICMP_UGE, sh, ConstantInt::get(I64, (1ull << 47) - (1ull << 32)));
            auto* m = BinaryOperator::Create(Instruction::And, i, ConstantInt::get(I64, 0xFFFFFFFFull), "", E.GetInsertPoint());
            auto* nz = new ICmpInst(E.GetInsertPoint(), ICmpInst::ICMP_NE, m, ConstantInt::get(I64, 0));
            // with -guestptr-nullbase, null is the window's base, so a host null (0) is rebased like any guest offset
            Instruction* low = NullBase ? static_cast<Instruction*>(BinaryOperator::Create(Instruction::Or, lt, lt, "", E.GetInsertPoint()))
                                        : BinaryOperator::Create(Instruction::And, lt, nz, "", E.GetInsertPoint());
            auto* bi = CastInst::Create(Instruction::PtrToInt, base, I64, "", E.GetInsertPoint());
            auto* sum = BinaryOperator::Create(Instruction::Add, bi, m, "", E.GetInsertPoint());
            auto* hp = CastInst::Create(Instruction::IntToPtr, sum, Ptr, "", E.GetInsertPoint());
            auto* sel = SelectInst::Create(low, hp, &A, "gt4.argfix", E.GetInsertPoint());
            for (Instruction* In : std::initializer_list<Instruction*>{i, sh, lt, m, nz, low, bi, sum, hp, sel}) skip.insert(In);
            A.replaceUsesWithIf(sel, [&](Use& U) { return U.getUser() != i && U.getUser() != sel; });
            nArgs++;
        }
        std::vector<Instruction*> all;
        for (BasicBlock& BB : F) for (Instruction& I : BB) if (!skip.count(&I)) all.push_back(&I);
        // addresses of globals and functions: through the mirror; absolute guest symbols: base + value
        for (Instruction* I : all) {
            for (unsigned i = 0; i < I->getNumOperands(); i++) {
                // label addresses (&&label: the Adhoc interpreter keeps its own in the thread object): through the mirror as
                // functions are. Taken as they stand they hold whichever copy the code runs in, and one taken in the image
                // itself loses its top bits in 32 (0x1_0035A618 -> 0x0035A618).
                if (auto* BA = dyn_cast<BlockAddress>(I->getOperand(i))) {
                    if (isa<IndirectBrInst>(I) || isa<CallBrInst>(I)) continue;
                    Instruction* at = I;
                    if (auto* PN = dyn_cast<PHINode>(I)) at = PN->getIncomingBlock(i)->getTerminator();
                    IRBuilder<> B(at);
                    I->setOperand(i, inMirror(B, BA, base, delta));
                    nLabel++;
                    continue;
                }
                // a fixed guest address written as a constant (inttoptr 0x00600000): base + address
                if (auto* CE = dyn_cast<ConstantExpr>(I->getOperand(i)); CE && CE->getOpcode() == Instruction::IntToPtr) {
                    Instruction* at = I;
                    if (auto* PN = dyn_cast<PHINode>(I)) at = PN->getIncomingBlock(i)->getTerminator();
                    IRBuilder<> B(at);
                    auto* CI = dyn_cast<ConstantInt>(CE->getOperand(0));
                    if (!CI) { problems.push_back("inttoptr of a non-integer constant"); continue; }
                    I->setOperand(i, B.CreateIntToPtr(B.CreateAdd(B.CreatePtrToInt(base, I64), ConstantInt::get(I64, CI->getZExtValue() & 0xFFFFFFFFu)), Ptr));
                    nCast++;
                    continue;
                }
                auto* G = dyn_cast<GlobalValue>(I->getOperand(i));
                if (!G || isa<GlobalAlias>(G) || G->getName().starts_with("llvm.")) continue;
                if (auto* CB = dyn_cast<CallBase>(I); CB && CB->isCallee(&I->getOperandUse(i))) continue;
                if (G == gBase || G == gDelta || G == header) continue;
                Instruction* at = I;
                if (auto* PN = dyn_cast<PHINode>(I)) at = PN->getIncomingBlock(i)->getTerminator();
                IRBuilder<> B(at);
                Value* v;
                if (const uint64_t* a = absAddr(G))
                    v = B.CreateIntToPtr(B.CreateAdd(B.CreatePtrToInt(base, I64), ConstantInt::get(I64, *a)), Ptr);
                else if (isHost(G))
                    continue; // outside the image (the system's libraries): no mirror
                else
                    v = inMirror(B, G, base, delta);
                I->setOperand(i, v);
                nGlob++;
            }
        }
        if (NullBase)
            for (Instruction* I : all) {
                if (auto* CB = dyn_cast<CallBase>(I)) {
                    Function* f = callee(CB);
                    if (!f || f->isIntrinsic() || isHost(f)) continue;
                }
                for (unsigned i = 0; i < I->getNumOperands(); i++) {
                    Value* v = I->getOperand(i);
                    if (!isa<ConstantPointerNull>(v)) continue;
                    if (isa<StoreInst>(I) && i == 0) continue; // a stored null is guest 0 anyway
                    if (auto* PN = dyn_cast<PHINode>(I)) { (void)PN; I->setOperand(i, base); continue; }
                    I->setOperand(i, base);
                }
            }
        // Pointer results of game calls: the callee may return a 32-bit guest offset (its own prototype says int),
        // so a result below 4 GB is rebased, as pointer parameters are on entry
        for (Instruction* I : all) {
            auto* CB = dyn_cast<CallBase>(I);
            if (!CB || !CB->getType()->isPointerTy() || CB->use_empty() || isa<InvokeInst>(CB)) continue;
            Function* f = callee(CB);
            if (f && (f->isIntrinsic() || isHost(f))) continue;
            // (every other call, named game functions too: CourseData__getRunway returns a course pointer as an int.
            // A system call's real pointer is never below 4 GB, so it is left as it is.)
            IRBuilder<> A(CB->getNextNode());
            auto* i = cast<Instruction>(A.CreatePtrToInt(CB, I64));
            // (as for parameters above.) func_0021A760 and others like it give back their one 64-bit argument, which comes in two
            // 32-bit halves (x64_slots.py): called with a pointer, the second is whatever the register held. Entering GT Mode
            // crashed on it. Of those only the low half is ever a pointer, small as the other may be.
            static const std::set<std::string> gives = { "func_0021A760", "func_0021B788", "func_002F3A48", "func_003284E0", "func_0032B8C0", "func_005654D8" };
            Value* low = f && gives.count(f->getName().str()) ? static_cast<Value*>(ConstantInt::getTrue(C))
                                                              : A.CreateICmpUGE(A.CreateSub(i, ConstantInt::get(I64, 1ull << 32)), ConstantInt::get(I64, (1ull << 47) - (1ull << 32)));
            Value* m = A.CreateAnd(i, ConstantInt::get(I64, 0xFFFFFFFFull));
            if (!NullBase) low = A.CreateAnd(low, A.CreateICmpNE(m, ConstantInt::get(I64, 0)));
            auto* fixed = cast<Instruction>(A.CreateSelect(low, A.CreateIntToPtr(A.CreateAdd(A.CreatePtrToInt(base, I64), m), Ptr), CB));
            CB->replaceUsesWithIf(fixed, [&](Use& U) { return U.getUser() != i && U.getUser() != fixed; });
            nRet++;
        }
        if (NullBase)
            // calls into the host: the game's null (the base) goes over as a real null, and a null the host
            // returns comes back as the base, so `if (p)` agrees on both sides
            for (Instruction* I : all) {
                auto* CB = dyn_cast<CallBase>(I);
                Function* f = CB ? callee(CB) : nullptr;
                if (!f || f->isIntrinsic() || !f->isDeclaration() || !isHost(f)) continue;
                IRBuilder<> B(CB);
                for (unsigned a = 0; a < CB->arg_size(); a++) {
                    Value* v = CB->getArgOperand(a);
                    if (!v->getType()->isPointerTy() || isa<Constant>(v)) continue;
                    if (CB->paramHasAttr(a, Attribute::ByVal) || CB->paramHasAttr(a, Attribute::StructRet)) continue;
                    CB->setArgOperand(a, B.CreateSelect(B.CreateICmpEQ(v, base), ConstantPointerNull::get(cast<PointerType>(Ptr)), v));
                    nHostNull++;
                }
                if (CB->getType()->isPointerTy() && !CB->use_empty() && !isa<InvokeInst>(CB)) {
                    IRBuilder<> A(CB->getNextNode());
                    auto* isNull = cast<Instruction>(A.CreateIsNull(CB));
                    auto* sel = cast<Instruction>(A.CreateSelect(isNull, base, CB));
                    CB->replaceUsesWithIf(sel, [&](Use& U) { return U.getUser() != isNull && U.getUser() != sel; });
                    nHostNull++;
                }
            }
        for (Instruction* I : all) {
            IRBuilder<> B(I);
            if (auto* L = dyn_cast<LoadInst>(I)) {
                Type* T = L->getType();
                if (!hasPtr(T)) continue;
                if (T->isPtrOrPtrVectorTy()) {
                    if (auto* G = dyn_cast<GlobalValue>(L->getPointerOperand()->stripPointerCasts()); G && isHost(G)) continue;
                    auto* N = B.CreateAlignedLoad(mapT(T), L->getPointerOperand(), L->getAlign(), L->isVolatile());
                    L->replaceAllUsesWith(toHost(B, N, base));
                    L->eraseFromParent();
                    nLoad++;
                } else problems.push_back("aggregate load with a pointer");
            } else if (auto* S = dyn_cast<StoreInst>(I)) {
                Type* T = S->getValueOperand()->getType();
                if (!hasPtr(T)) continue;
                if (T->isPtrOrPtrVectorTy()) {
                    B.CreateAlignedStore(toGuest(B, S->getValueOperand(), base), S->getPointerOperand(), S->getAlign(), S->isVolatile());
                    S->eraseFromParent();
                    nStore++;
                } else problems.push_back("aggregate store with a pointer");
            } else if (auto* A = dyn_cast<AllocaInst>(I)) {
                A->setAllocatedType(mapT(A->getAllocatedType()));
            } else if (auto* G = dyn_cast<GetElementPtrInst>(I)) {
                Type* T = G->getSourceElementType();
                if (hasPtr(T)) { G->setSourceElementType(mapT(T)); G->setResultElementType(mapT(G->getResultElementType())); }
            } else if (auto* P = dyn_cast<PtrToIntInst>(I)) {
                Value* g = toGuest(B, P->getOperand(0), base);
                P->replaceAllUsesWith(B.CreateZExtOrTrunc(g, P->getType()));
                P->eraseFromParent();
                nCast++;
            } else if (auto* Q = dyn_cast<IntToPtrInst>(I)) {
                Q->replaceAllUsesWith(toHost(B, B.CreateZExtOrTrunc(Q->getOperand(0), I32), base));
                Q->eraseFromParent();
                nCast++;
            } else if (auto* CB = dyn_cast<CallBase>(I)) {
                for (unsigned a = 0; a < CB->arg_size(); a++)
                    for (Attribute::AttrKind k : {Attribute::ByVal, Attribute::StructRet, Attribute::ByRef, Attribute::InAlloca, Attribute::Preallocated, Attribute::ElementType})
                        if (Type* t = CB->getParamAttr(a, k).getValueAsType(); t && hasPtr(t)) {
                            CB->removeParamAttr(a, k);
                            CB->addParamAttr(a, Attribute::get(C, k, mapT(t)));
                        }
            } else if (isa<VAArgInst>(I)) problems.push_back("va_arg");
            else if (isa<AtomicRMWInst>(I) || isa<AtomicCmpXchgInst>(I)) { if (hasPtr(I->getType())) problems.push_back("atomic on a pointer"); }
        }
        for (Argument& A : F.args())
            for (Attribute::AttrKind k : {Attribute::ByVal, Attribute::StructRet, Attribute::ByRef})
                if (Type* t = F.getParamAttribute(A.getArgNo(), k).getValueAsType(); t && hasPtr(t)) {
                    F.removeParamAttr(A.getArgNo(), k);
                    F.addParamAttr(A.getArgNo(), Attribute::get(C, k, mapT(t)));
                }
    }

    // Clang promises a pointer's alignment from its C++ type (`this` and references: align 8 for a struct
    // with a long long), and the optimiser then folds the 32-bit mask of a guest offset into `& 0xFFFFFFF8`.
    // PS2 data keeps no such promise: a 4-aligned buffer passed to S::S(const S&) (func_004B2A40) was copied
    // 4 bytes low, and every GT4.VOL lookup failed. So pointer parameters, results and loaded pointers carry
    // no alignment here; loads and stores keep theirs (AArch64 does unaligned accesses in normal memory).
    unsigned nAlign = 0;
    void dropAlignment()
    {
        for (Function& F : M) {
            for (unsigned i = 0; i < F.arg_size(); i++)
                if (F.hasParamAttribute(i, Attribute::Alignment)) { F.removeParamAttr(i, Attribute::Alignment); nAlign++; }
            if (F.hasRetAttribute(Attribute::Alignment)) { F.removeRetAttr(Attribute::Alignment); nAlign++; }
            for (BasicBlock& BB : F)
                for (Instruction& I : BB) {
                    if (auto* CB = dyn_cast<CallBase>(&I)) {
                        for (unsigned i = 0; i < CB->arg_size(); i++)
                            if (CB->paramHasAttr(i, Attribute::Alignment)) { CB->removeParamAttr(i, Attribute::Alignment); nAlign++; }
                        if (CB->hasRetAttr(Attribute::Alignment)) { CB->removeRetAttr(Attribute::Alignment); nAlign++; }
                    }
                    if (I.hasMetadata(LLVMContext::MD_align)) { I.setMetadata(LLVMContext::MD_align, nullptr); nAlign++; }
                }
        }
    }

    // The IPU's register pages: the IPU registers (0x10002000), its FIFO (0x10007000), its DMA channels 3 and 4
    // (0x1000B000) and the DMA controller's (0x1000E000). On Windows they are protected and every access traps into
    // the IPU model (src/hal/ipu.cpp IpuTrap): a write that starts channel 4 must reach it, not plain memory. The Mac's
    // 16 KB pages would take other registers with them, so here each load and store at a constant address in those
    // pages becomes a call of the model's own accessors (gt4_ipu_rd / gt4_ipu_wr, as tools/fix_ipu_access.py does to
    // the hot libmpeg sources by hand). Narrow stores merge into the word, as the trap does.
    unsigned nIpu = 0;
    static bool ipuPage(uint64_t a)
    {
        const uint64_t p = a & 0xFFFFF000u;
        return p == 0x10002000u || p == 0x10007000u || p == 0x1000B000u || p == 0x1000E000u;
    }
    // The fixed address an access is based on: inttoptr of a constant, stepped by GEPs whose indices may vary
    // (IPU_IN[i] in a loop). True with its value in `a` when there is one.
    static bool ipuBase(Value* P, uint64_t& a)
    {
        for (int depth = 0; depth < 8; depth++) {
            if (auto* G = dyn_cast<GEPOperator>(P)) { P = G->getPointerOperand(); continue; }
            if (auto* CE = dyn_cast<ConstantExpr>(P); CE && CE->getOpcode() == Instruction::IntToPtr) {
                auto* CI = dyn_cast<ConstantInt>(CE->getOperand(0));
                if (!CI) return false;
                a = CI->getZExtValue() & 0xFFFFFFFFu;
                return true;
            }
            return false;
        }
        return false;
    }
    void ipuAccesses()
    {
        const DataLayout& DL = M.getDataLayout();
        FunctionCallee rd = M.getOrInsertFunction("gt4_ipu_rd", FunctionType::get(I32, {I32}, false));
        FunctionCallee wr = M.getOrInsertFunction("gt4_ipu_wr", FunctionType::get(Type::getVoidTy(C), {I32, I32}, false));
        for (Function& F : M) {
            if (F.isDeclaration()) continue;
            std::vector<Instruction*> todo;
            for (BasicBlock& BB : F)
                for (Instruction& I : BB)
                    if (isa<LoadInst>(I) || isa<StoreInst>(I)) todo.push_back(&I);
            for (Instruction* I : todo) {
                Value* P = getLoadStorePointerOperand(I);
                uint64_t base;
                if (!ipuBase(P, base) || !ipuPage(base)) continue;
                auto* SI = dyn_cast<StoreInst>(I);
                Type* T = SI ? SI->getValueOperand()->getType() : I->getType();
                const uint64_t bits = DL.getTypeStoreSizeInBits(T);
                if (T->isPointerTy() || bits % 8 || bits > 128 || (bits > 32 && bits % 32)) {
                    problems.push_back("IPU register access of an odd size");
                    continue;
                }
                IRBuilder<> B(I);
                // the guest address itself: the pointer still holds it here (rebasing comes later)
                Value* addr = B.CreateTrunc(B.CreatePtrToInt(P, I64), I32);
                Value* aligned = B.CreateAnd(addr, ConstantInt::get(I32, ~3u));
                Value* sh = B.CreateShl(B.CreateAnd(addr, ConstantInt::get(I32, 3)), ConstantInt::get(I32, 3));
                const auto at = [&](uint64_t k) { return k ? B.CreateAdd(addr, ConstantInt::get(I32, k * 4)) : addr; };
                Type* IT = IntegerType::get(C, unsigned(bits));
                if (!SI) {
                    Value* v;
                    if (bits <= 32)
                        v = B.CreateTrunc(B.CreateLShr(B.CreateCall(rd, {aligned}), sh), IT);
                    else {
                        v = ConstantInt::get(IT, 0);
                        for (uint64_t k = 0; k < bits / 32; k++) {
                            Value* w = B.CreateZExt(B.CreateCall(rd, {at(k)}), IT);
                            v = B.CreateOr(v, k ? B.CreateShl(w, ConstantInt::get(IT, k * 32)) : w);
                        }
                    }
                    if (T != IT) v = B.CreateBitCast(v, T);
                    I->replaceAllUsesWith(v);
                } else {
                    Value* v = SI->getValueOperand();
                    if (T != IT) v = B.CreateBitCast(v, IT);
                    if (bits == 32)
                        B.CreateCall(wr, {addr, v}); // (registers are written whole and aligned)
                    else if (bits < 32) {
                        // a narrow store merges into the word as last seen, as the trap does
                        Value* m = B.CreateShl(ConstantInt::get(I32, (1ull << bits) - 1), sh);
                        Value* old = B.CreateCall(rd, {aligned});
                        Value* nv = B.CreateShl(B.CreateZExt(v, I32), sh);
                        B.CreateCall(wr, {aligned, B.CreateOr(B.CreateAnd(old, B.CreateNot(m)), B.CreateAnd(nv, m))});
                    } else
                        for (uint64_t k = 0; k < bits / 32; k++)
                            B.CreateCall(wr, {at(k), B.CreateTrunc(k ? B.CreateLShr(v, ConstantInt::get(IT, k * 32)) : v, I32)});
                }
                I->eraseFromParent();
                nIpu++;
            }
        }
    }

    // Stack arguments. AArch64 on Darwin packs them at their own size: a pointer past the eighth integer argument
    // takes 8 bytes, 8-aligned, a char 1. Recompiled callers (every argument an int) and decomp files that say int
    // pass 4, so func_00420AA8's twelfth argument (a pointer after three floats) was read 4 bytes off, as 0. In game
    // code such arguments go as 32-bit values on both sides: a pointer as its guest offset (as stored in memory, and
    // rebased on entry like any pointer argument), a small integer widened.
    unsigned nStackArg = 0;
    std::vector<unsigned> stackNarrow(FunctionType* FT, const AttributeList& AL)
    {
        std::vector<unsigned> r;
        if (FT->isVarArg()) return r;
        unsigned gpr = 0;
        for (unsigned i = 0; i < FT->getNumParams(); i++) {
            Type* T = FT->getParamType(i);
            if (AL.hasParamAttr(i, Attribute::ByVal) || T->isFloatingPointTy() || T->isVectorTy()) continue;
            if (T->isIntegerTy(128)) { gpr += 2; continue; }
            if (!T->isIntegerTy() && !T->isPointerTy()) return {}; // (an aggregate: left as it is)
            if (gpr++ >= 8 && (T->isPointerTy() || T->getIntegerBitWidth() < 32)) r.push_back(i);
        }
        return r;
    }
    static AttributeList dropParamAttrs(LLVMContext& C, AttributeList AL, const std::vector<unsigned>& idx)
    {
        for (unsigned i : idx) AL = AL.removeParamAttributes(C, i);
        return AL;
    }
    void stackArgs()
    {
        for (Function& F : M) {
            if (F.isDeclaration()) continue;
            std::vector<CallInst*> calls;
            for (BasicBlock& BB : F) for (Instruction& I : BB) if (auto* CI = dyn_cast<CallInst>(&I)) calls.push_back(CI);
            for (CallInst* CB : calls) {
                Function* f = callee(CB);
                if (CB->isInlineAsm() || (f && (f->isIntrinsic() || (f->isDeclaration() && isHost(f))))) continue;
                FunctionType* OT = CB->getFunctionType();
                const std::vector<unsigned> idx = stackNarrow(OT, CB->getAttributes());
                if (idx.empty()) continue;
                std::vector<Type*> ps(OT->param_begin(), OT->param_end());
                std::vector<Value*> args(CB->arg_begin(), CB->arg_end());
                IRBuilder<> B(CB);
                for (unsigned i : idx) {
                    ps[i] = I32;
                    if (args[i]->getType()->isPointerTy())
                        args[i] = B.CreateTrunc(B.CreatePtrToInt(args[i], I64), I32); // (the window's base has no low bits)
                    else if (CB->paramHasAttr(i, Attribute::SExt))
                        args[i] = B.CreateSExt(args[i], I32);
                    else
                        args[i] = B.CreateZExt(args[i], I32);
                }
                SmallVector<OperandBundleDef, 1> bundles;
                CB->getOperandBundlesAsDefs(bundles);
                CallInst* N = B.CreateCall(FunctionType::get(OT->getReturnType(), ps, false), CB->getCalledOperand(), args, bundles);
                N->setAttributes(dropParamAttrs(C, CB->getAttributes(), idx));
                N->setCallingConv(CB->getCallingConv());
                N->copyMetadata(*CB);
                N->takeName(CB);
                CB->replaceAllUsesWith(N);
                CB->eraseFromParent();
                nStackArg++;
            }
        }
        std::vector<Function*> fs;
        for (Function& F : M)
            if (!F.isIntrinsic() && !(F.isDeclaration() && isHost(&F))) fs.push_back(&F);
        for (Function* F : fs) {
            const std::vector<unsigned> idx = stackNarrow(F->getFunctionType(), F->getAttributes());
            if (idx.empty()) continue;
            FunctionType* OT = F->getFunctionType();
            std::vector<Type*> ps(OT->param_begin(), OT->param_end());
            for (unsigned i : idx) ps[i] = I32;
            Function* NF = Function::Create(FunctionType::get(OT->getReturnType(), ps, false), F->getLinkage(), F->getAddressSpace(), "", &M);
            NF->copyAttributesFrom(F);
            NF->setAttributes(dropParamAttrs(C, F->getAttributes(), idx));
            NF->copyMetadata(F, 0);
            NF->splice(NF->begin(), F);
            if (!NF->isDeclaration()) {
                IRBuilder<> E(&*NF->getEntryBlock().getFirstInsertionPt());
                for (unsigned i = 0; i < OT->getNumParams(); i++) {
                    Argument* A = F->getArg(i);
                    Argument* NA = NF->getArg(i);
                    NA->takeName(A);
                    if (std::find(idx.begin(), idx.end(), i) == idx.end()) { A->replaceAllUsesWith(NA); continue; }
                    Value* v = A->getType()->isPointerTy() ? E.CreateIntToPtr(E.CreateZExt(NA, I64), Ptr) : E.CreateTrunc(NA, A->getType());
                    A->replaceAllUsesWith(v);
                }
            }
            F->replaceAllUsesWith(NF);
            NF->takeName(F);
            F->eraseFromParent();
            nStackArg++;
        }
    }

    void run()
    {
        ipuAccesses();
        // constant expressions on globals become instructions, so each address gets converted once
        std::vector<Constant*> gs;
        for (GlobalValue& G : M.global_values()) gs.push_back(&G);
        convertUsersOfConstantsToInstructions(gs);
        globals();
        dropAlignment();
        for (Function& F : M) function(F);
        // A struct result's hidden pointer: the PS2 and x86-64 pass it as the first argument, AArch64 in x8.
        // Decomp callers often pass it as an ordinary first argument (the callee's prototype says struct
        // return, theirs says void f(void*)), so game code drops sret: the pointer goes in x0 on both sides.
        // (Calls into the host keep theirs: host code is compiled normally.)
        for (Function& F : M) {
            if (F.isIntrinsic() || (F.isDeclaration() && isHost(&F))) continue;
            for (unsigned a = 0; a < F.arg_size(); a++)
                if (F.hasParamAttribute(a, Attribute::StructRet)) { F.removeParamAttr(a, Attribute::StructRet); nSret++; }
            for (BasicBlock& BB : F) for (Instruction& I : BB)
                if (auto* CB = dyn_cast<CallBase>(&I)) {
                    Function* f = callee(CB);
                    if (f && (f->isIntrinsic() || (f->isDeclaration() && isHost(f)))) continue;
                    for (unsigned a = 0; a < CB->arg_size(); a++)
                        if (CB->paramHasAttr(a, Attribute::StructRet)) CB->removeParamAttr(a, Attribute::StructRet);
                }
        }
        stackArgs();
        // Calls into the host go through the host function's real address. Game code runs in the image's mirror,
        // where a direct call (bl, PC-relative) would land in the mirror's copy of the host function, and host
        // code there sees its globals at mirror addresses: a std::map's end node then never matches the
        // pointers stored in it (the image's), and the kernel's ready queue fell apart.
        {
            std::map<Function*, GlobalVariable*> slots;
            for (Function& F : M) {
                if (F.isDeclaration()) continue;
                for (BasicBlock& BB : F) for (Instruction& I : BB) {
                    auto* CB = dyn_cast<CallBase>(&I);
                    Function* f = CB ? callee(CB) : nullptr;
                    if (!f || f->isIntrinsic() || !f->isDeclaration() || !isHost(f)) continue;
                    GlobalVariable*& slot = slots[f];
                    if (!slot) {
                        slot = new GlobalVariable(M, Ptr, false, GlobalValue::InternalLinkage, f, "gt4.hostfn." + f->getName());
                        slot->setExternallyInitialized(true); // (never folded back into a direct call)
                    }
                    IRBuilder<> B(CB);
                    CB->setCalledOperand(B.CreateLoad(Ptr, slot));
                    nHostCall++;
                }
            }
        }
        M.setTargetTriple(Triple("arm64-apple-macosx14.0.0"));
        M.setDataLayout("e-m:o-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-n32:64-S128-Fn32");
        // check every struct kept its layout
        DataLayout NewDL(M.getDataLayout());
        for (auto& [from, to] : tmap)
            if (auto* S = dyn_cast<StructType>(from); S && S->isSized() && OldDL.getTypeAllocSize(from) != NewDL.getTypeAllocSize(to))
                problems.push_back(("layout changed: " + S->getName()).str());
        errs() << "guestptr: " << nLoad << " pointer loads, " << nStore << " stores, " << nCast << " casts, " << nGlob << " global addresses, " << nArgs << " pointer args, " << nHostNull << " host-call nulls, " << nSret << " struct returns in x0, " << nHostCall << " host calls by address, " << nRet << " pointer results, " << nLabel << " label addresses, " << nIpu << " IPU register accesses, " << nStackArg << " stack-argument rewrites"
               << ", " << tmap.size() << " types mapped\n";
        for (auto& p : problems) errs() << "guestptr: PROBLEM " << p << "\n";
    }
};

struct GuestPtrPass : PassInfoMixin<GuestPtrPass> {
    PreservedAnalyses run(Module& M, ModuleAnalysisManager&)
    {
        Rewriter(M).run();
        return PreservedAnalyses::none();
    }
};
} // namespace

extern "C" LLVM_ATTRIBUTE_WEAK PassPluginLibraryInfo llvmGetPassPluginInfo()
{
    return {LLVM_PLUGIN_API_VERSION, "GuestPtr", "0.1", [](PassBuilder& PB) {
                PB.registerPipelineParsingCallback([](StringRef name, ModulePassManager& MPM, ArrayRef<PassBuilder::PipelineElement>) {
                    if (name != "guestptr") return false;
                    MPM.addPass(GuestPtrPass());
                    return true;
                });
            }};
}
