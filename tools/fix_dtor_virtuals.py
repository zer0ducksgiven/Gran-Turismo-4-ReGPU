"""gcc 2.9 layout for decomp classes whose only virtual functions are destructors.

The decomp writes `struct Base { int f0; ...; virtual ~Base(); }; struct X : Base { ...; virtual
~X(); }; X::X(...) {...}` for objects the game constructs itself. clang (Itanium) puts the vptr at
+0, before f0; gcc 2.9 put it after the class's own data members (+4 for the ref-counted objects).
Every field then sits where the game's other code expects it, except the vptr, which overwrites
the reference count and leaves the base's table (set by its native constructor) in place.

With no virtual function to dispatch, the table pointer is just a field: the destructors go,
`void *gt4_vptr` takes gcc's slot in the root class, and each constructor/destructor defined in
the file assigns the class's table (its `<Class>__vtable` symbol, or the class is named after it)."""
import re

STRUCT_HEAD = re.compile(r"^(struct|class)\s+(\w+)\s*(?::\s*(?:public\s+)?(\w+)\s*)?\{", re.M)
VDTOR = re.compile(r"virtual\s*~(\w+)\s*\(\s*(?:void)?\s*\)\s*;[ \t]*\n?")
DEFN = re.compile(r"^(\w+)::(~?)\1\s*\(([^)]*)\)\s*(?:throw\s*\(\s*\)\s*)?(?::[^{;]*)?\{", re.M)
ANY_OTHER_VIRTUAL = re.compile(r"\bvirtual\s+(?!~)")


def match_brace(text, i):
    depth = 0
    while i < len(text):
        c = text[i]
        if c == "{":
            depth += 1
        elif c == "}":
            depth -= 1
            if depth == 0:
                return i
        i += 1
    return -1


def vtable_symbol(name, syms):
    if name.endswith("__vtable") and name in syms:
        return name
    if re.fullmatch(r"D_[0-9A-Fa-f]{8}", name):
        return name
    if (name + "__vtable") in syms:
        return name + "__vtable"
    return None


def fix(text, syms, stats):
    if "virtual" not in text or ANY_OTHER_VIRTUAL.search(text):
        return text
    structs = {}
    for m in STRUCT_HEAD.finditer(text):
        s = m.end() - 1
        e = match_brace(text, s)
        if e < 0:
            return text
        structs[m.group(2)] = (s, e, m.group(3))
    virt = {n for n, (s, e, b) in structs.items() if VDTOR.search(text[s + 1:e])}
    if not virt:
        return text
    for n in virt:
        s, e, b = structs[n]
        if b is not None and b not in structs:
            return text  # a base we cannot see: its layout is unknown
        if "{" in VDTOR.sub("", text[s + 1:e]):
            return text  # inline member functions: out of scope
    def has_virtual_ancestor(n):
        # through bases without a virtual destructor of their own: mBlinkActor : mActor (none) :
        # mActorBase (virtual) already has the slot, a second one would sit past the object
        seen = set()
        b = structs[n][2]
        while b is not None and b in structs and b not in seen:
            if b in virt:
                return True
            seen.add(b)
            b = structs[b][2]
        return False

    roots = {n for n in virt if not has_virtual_ancestor(n)}
    edits = []
    for n in virt:
        s, e, b = structs[n]
        for vm in VDTOR.finditer(text, s + 1, e):
            edits.append((vm.start(), vm.end(), ""))
        if n in roots:
            vp = "    void *gt4_vptr; /* GT4 port: gcc 2.9 vtable pointer */\n"
            # `delete p` still runs the game's destructor (the table's first entry after the
            # type's, gcc 2.9's in-charge flag 2: destroy; the native delete frees). Dropped, a
            # delete only freed the object and left all it owned in the game heap: the voice
            # streams' Speex decoders and the engine's shared objects, 0.9 MB a race, until the
            # third race entry waited for memory for good. (Not where the file defines a
            # destructor itself.)
            if not any(re.search(r"\b" + c + r"\s*::\s*~\s*" + c + r"\s*\(", text) for c in virt):
                vp += (f"    ~{n}() {{ const char *gt4_e = (const char *)gt4_vptr + 8; "
                       "((void (*)(void *, int))*(void *const *)(gt4_e + 4))((char *)this + *(const short *)gt4_e, 2); }"
                       " /* GT4 port: the game's virtual destructor */\n")
                stats["dtor-dispatch"] = stats.get("dtor-dispatch", 0) + 1
            edits.append((e, e, vp))
    externs = []
    for dm in DEFN.finditer(text):
        n = dm.group(1)
        # a derived class with no `virtual` of its own (mCrossTransition : mTransition : hObject)
        # still has its own table: without it the object keeps the base's and loses its attributes
        if n not in virt and not (n in structs and has_virtual_ancestor(n)):
            continue
        vt = vtable_symbol(n, syms)
        if not vt:
            continue
        if vt not in externs:
            externs.append(vt)
        # under its own identifier: the class is often named after the table symbol itself
        edits.append((dm.end(), dm.end(), f"\n    gt4_vptr = (void *)gt4_vt_{vt}; /* GT4 port: this class's gcc 2.9 table */"))
    out, last = [], len(text)
    for s, e, rep in sorted(edits, key=lambda x: (-x[0], -x[1])):
        if e > last:
            return text  # overlapping edits: leave the file alone
        out.append(text[e:last])
        out.append(rep)
        last = s
    out.append(text[:last])
    text = "".join(reversed(out))
    if externs:
        decl = "".join(f'extern "C" char gt4_vt_{vt}[] __asm__("_{vt}");\n' for vt in externs)
        # after the last #include, else at the top
        incs = list(re.finditer(r"^#include[^\n]*\n", text, re.M))
        at = incs[-1].end() if incs else 0
        text = text[:at] + decl + text[at:]
    stats["dtor-virtuals"] = stats.get("dtor-virtuals", 0) + len(virt)
    return text


# `~T() __asm__("_sym");` binds a C++ destructor to a gcc 2.96 one, which takes an in-charge flag
# as its second argument (bit 0: operator delete this). clang passes none, so the flag is whatever
# the stack holds and an odd value frees the object. Give the destructor a body that passes 2
# (complete object, no delete), the value the game's own callers pass.
ASM_DTOR = re.compile(r"(?<!virtual )(~\w+\s*\(\s*(?:void)?\s*\)\s*(?:throw\s*\(\s*\)\s*)?)__asm__\s*\(\s*\"_(\w+)\"\s*\)\s*;")


# A bound destructor is the game's complete one: it already destroys the bases. When a base
# class's destructor is bound too, C++ would run it again after the derived one (a second release
# of a handle, a second free), so the derived destructor marks the object and the bases skip it.
def fix_asm_dtors(text, stats):
    syms = []
    base_of = {m.group(2): m.group(3) for m in STRUCT_HEAD.finditer(text) if m.group(3)}
    bound = {re.match(r"~(\w+)", m.group(1)).group(1) for m in ASM_DTOR.finditer(text)}

    def ancestors(cls):
        out, b = [], base_of.get(cls)
        while b and b not in out:
            out.append(b)
            b = base_of.get(b)
        return out

    chained = []

    def rep(m):
        cls = re.match(r"~(\w+)", m.group(1)).group(1)
        if re.search(r"\b" + cls + r"\s*::\s*~\s*" + cls + r"\s*\(", text):
            return m.group(0)  # the file defines this destructor itself: the label names it
        if m.group(2) not in syms:
            syms.append(m.group(2))
        call = f"gt4_dtor_{m.group(2)}(this, 2);"
        if any(b in bound for b in ancestors(cls)):
            chained.append(cls)
            body = f"if (gt4_dtor_skip != this) {{ {call} gt4_dtor_skip = this; }}"
        elif any(cls in ancestors(c) for c in bound):
            chained.append(cls)
            body = f"if (gt4_dtor_skip == this) gt4_dtor_skip = 0; else {call}"
        else:
            body = call
        return f"{m.group(1)}{{ {body} }} /* GT4 port: gcc 2.96 in-charge flag */"

    out = ASM_DTOR.sub(rep, text)
    if not syms:
        return text
    decl = "".join(f'extern "C" void gt4_dtor_{s}(void *, int) __asm__("_{s}");\n' for s in syms)
    if chained:
        decl += "static void *gt4_dtor_skip; /* GT4 port: a derived bound destructor already ran the bases */\n"
        stats["asm-dtor-chains"] = stats.get("asm-dtor-chains", 0) + len(chained)
    at = 0
    first = out.split("\n", 1)[0]
    if first.startswith("/*") and first.rstrip().endswith("*/"):
        at = len(first) + 1
    stats["asm-dtors"] = stats.get("asm-dtors", 0) + len(syms)
    return out[:at] + decl + out[at:]



# The handle struct the STL vector instantiations hold (`Elem() __asm__("_func_0030BB18")`, null)
# declares its copy constructor and never binds it, so it links to an unimplemented stub: vector
# fills and copies leave garbage in the slots and take no reference. The game's handle copy is
# func_00328768(dst, src): copy the pointer, retain it.
HANDLE_STRUCT = re.compile(r"\bstruct\s+(\w+)\s*\{")


def fix_handle_copy(text, stats):
    n = 0
    for m in reversed(list(HANDLE_STRUCT.finditer(text))):
        s = m.end() - 1
        e = match_brace(text, s)
        if e < 0:
            continue
        body = text[s:e]
        cls = m.group(1)
        if not re.search(r"\b" + cls + r'\(\)\s*__asm__\("_?func_0030BB18"\)', body):
            continue
        body, k = re.subn(r"(\b" + cls + r"\(\s*const\s+" + cls + r"\s*&\s*\w*\s*\))\s*;",
                          r'\1 __asm__("_func_00328768"); /* GT4 port: handle copy, retains */', body)
        if k:
            text = text[:s] + body + text[e:]
            n += k
    if n:
        stats["handle-copy"] = stats.get("handle-copy", 0) + n
    return text



# x86 returns a bool in AL and leaves the rest of EAX undefined; the EE returned it in a full
# register. Callers elsewhere (other units, recompiled code, vtable slots) often declare these
# functions as returning int and read all of EAX, so a false comes back true. Define every
# exported bool function as returning int (0 or 1): correct for int and bool callers alike.
BOOL_DEF = re.compile(r'^(\s*extern\s+"C"\s+)bool(\s+(\w+)\s*\([^;{]*\)\s*(?:throw\s*\(\s*\)\s*)?\{)', re.M)


def fix_bool_returns(text, stats):
    names = [m.group(3) for m in BOOL_DEF.finditer(text)]
    if not names:
        return text
    text = BOOL_DEF.sub(r"\1int\2", text)
    for n in set(names):
        # same-file declarations must agree with the definition
        text = re.sub(r'(extern\s+"C"\s+)bool(\s+' + n + r'\s*\([^;{]*\)\s*(?:throw\s*\(\s*\)\s*)?(?:__asm__\s*\([^)]*\)\s*)?;)', r"\1int\2", text)
    stats["bool-returns"] = stats.get("bool-returns", 0) + len(names)
    return text
