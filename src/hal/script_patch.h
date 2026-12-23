#pragma once
// Changes to the menus' scripts and layouts, for every mod built in (docs/MODS.md): each keeps a table of Patch and gives
// Apply() its files as the game reads them (src/hal/menu_scripts.cpp). The scripts are GT4's own .adc files
// (tools/adc_dump.py describes the format):
//   "ADCH005", 0, code;  code = name, names, u32, u32, u32 count, instructions;  instruction = s32 line, u8 op, operands
// An edit names the function it is in and what it expects to find there: a file that differs is left as it is. New code is
// written as text (Compiler) or as instructions; layouts (.mproject) are text and get whole nodes.
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace hal::script
{
enum Op : uint8_t { kArrayPush = 0, kAssign = 1, kAttributePush = 3, kBinaryOperator = 5, kCall = 6, kEval = 8, kFloatConst = 9, kFunctionDefine = 10, kIntConst = 12, kJump = 13, kJumpNotZero = 14, kJumpZero = 15, kLogicalAnd = 18, kLogicalOr = 19, kMethodDefine = 20, kModuleDefine = 21, kNilConst = 22, kNop = 23, kPop = 24, kSetState = 27, kStaticDefine = 28, kStringConst = 29, kTryCatch = 32, kUnaryOperator = 34, kVariablePush = 36 };


struct Instruction
{
    uint8_t op;
    size_t operands;
};
struct Function
{
    size_t count = 0, body = 0, end = 0; // where its instruction count, first instruction and end are
    std::vector<Instruction> list;
};

using Lines = std::vector<std::string>;                       // instructions, a string each
using Maker = std::function<Lines(uint32_t slot, uint32_t at)>; // the instructions for a place: the first of their own variable slots, and the place

std::string Word(uint32_t v);
std::string Text(const std::string& s);
std::string Line(Op op, const std::string& operands = {});
uint32_t Bits(float v);
std::string Path(std::initializer_list<const char*> parts, uint32_t slot); // a name with its path: the parts, then the whole
std::string Local(const char* name, uint32_t slot);                        // a variable of the function's own
void Add(Lines& c, std::initializer_list<std::string> more);

// The one function of that name that has known (a string or a name path's last part) in it; "a|b": both a and b
bool Find(const std::string& d, const char* name, const char* known, Function& f);
// The instruction after the first one of that op with operand text, then the first of op after it
size_t After(const std::string& d, const Function& f, Op op, const std::string& operands, Op then);

// Edits. Each gives false and leaves the file alone when it does not find what it is for.
bool SetConstant(std::string& d, const char* function, const char* known, Op op, uint32_t was, uint32_t now, size_t count = 1);
bool SetString(std::string& d, const char* was, const char* now);
bool SetBody(std::string& d, const char* function, const char* known, const Lines& body);
bool SetCode(std::string& d, const char* function, const char* known, Op op, uint32_t was, const std::function<Lines(uint32_t index)>& now);
constexpr uint32_t kStack = 16; // enough values for any line of ours
// Lines put in a function before its instruction at (a jump to at goes past them, or with reached to them)
bool Insert(std::string& d, const Function& f, size_t at, const Maker& lines, uint32_t own = 1, bool reached = false);
bool Prepend(std::string& d, const char* function, const char* known, const Maker& now);

// Code as text
// Script written as text, for whole pages of ours: statements  a = b;  global a = b; (a variable of the project's own)  a.b(c);  if (a) { } else { }  while (a) { }
// return a;  and in expressions names (with ::), "texts", whole numbers, nil, . [ ] ( ) ! - + * / == != < > <= >=. A name is the
// function's own when it is one of its parameters or given a value as a bare name, and the project's otherwise.
// A function's definition, from text ({}: the text has a fault, logged)
std::string FunctionText(const char* name, std::initializer_list<const char*> parameters, const char* text);
// Text put in a function of the game's before its instruction at; own: its variables the text uses, with their slots
bool InsertText(std::string& d, const char* function, const char* known, size_t at, std::vector<std::pair<std::string, uint32_t>> own, const char* text);
std::string CodeOf(const char* name, std::initializer_list<const char*> parameters, uint32_t slots, const Lines& lines);
void AddModule(Lines& c, std::initializer_list<const char*> path, const char* function, const Lines& body);
// Where a module starts in the project's own code (Find of the function "")
size_t ModuleAt(const std::string& d, const Function& root, std::initializer_list<const char*> path);
// Functions (FunctionText) for a module (a page, a button) of the project: one there is, or a new one before another
bool AddFunctions(std::string& d, std::initializer_list<const char*> path, const Lines& functions, bool newModule, std::initializer_list<const char*> before = {});
// a variable of a page's own (static), nil at first; module: the page's path as text, which its own code has
bool AddStatic(std::string& d, std::initializer_list<const char*> path, const char* module, const char* name);

// Layouts
std::string Node(const std::string& kind, const std::string& inside);
std::string Box(const char* name, const std::string& rect, const std::string& more = {});
std::string Children(const Lines& nodes);
// a node put last among the children of the one whose name comes after those names, one after another
bool AddChild(std::string& t, std::initializer_list<const char*> names, const std::string& node);
// a button more in a row of a dialog's buttons, before its last (OK); the row makes room
bool AddButton(std::string& t, std::initializer_list<const char*> row, const char* name, const char* text);

// a drop-down (an OptionMenu) in the look of the game's own settings popups; the page's script fills its list
std::string DropDown(const char* name, int x, int y, int w, int list);

// Packs of pictures (.gpb)
struct Picture
{
    std::string name;
    std::vector<uint8_t> data;
};
std::vector<Picture> Unpack(const std::vector<uint8_t>& d);
std::vector<uint8_t> Pack(const std::vector<Picture>& all);
void Put(std::vector<Picture>& pack, const Picture& p); // in its place by name, unless the pack has one of that name
// Menu text files (rtext.rt2): groups of { key, text }
using Texts = std::vector<std::pair<std::string, std::vector<std::pair<std::string, std::string>>>>;
bool ReadTexts(const std::vector<uint8_t>& d, Texts& all);
std::vector<uint8_t> WriteTexts(const std::vector<uint8_t>& head, const Texts& all);
size_t CopyTexts(std::vector<uint8_t>& d, const std::vector<uint8_t>& from, const char* name);

// A mod's change to one file
struct Patch
{
    const char *file, *what;
    bool (*apply)(std::string& d);
    const char* feature; // its switch in the mod's features (src/hal/modules.h); "": on with the mod
};
// The changes of a mod's list for the file at path, put on text one after another (on the disc's file where text is empty).
// left: why one is left out, "" to make it. Whether any was made. Logged as log, and one that can't be made is told to the module
bool Apply(const char* path, std::string& text, std::span<const Patch> list, const char* log, const char* module, const std::function<std::string(const Patch&)>& left);
bool Same(const char* path, const char* file); // the file of GT4.VOL the game asks for with path
}
