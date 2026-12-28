// The tools for changes to the menus' scripts and layouts (script_patch.h)
#include "hal/script_patch.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

#include "hal/disc_volume.h"
#include "hal/modules.h"
#include "host/log.h"

namespace hal::script
{
namespace
{
// the operands of ops 0..36: u u32, s string, p a u32 count of strings, c code, b u8
const char* const kOperands[37] = { "u", "", "s", "s", "s", "s", "u", "sp", "", "u", "sc", "ps", "u", "u", "u", "u", "u", "s", "u", "u", "sc", "p", "", "", "", "u", "", "b",
    "s", "s", "u", "", "u", "s", "s", "p", "pu" };

struct Reader
{
    const std::string& d;
    size_t at;
    bool ok = true;

    uint32_t Number(uint32_t bytes)
    {
        uint32_t v = 0;
        if (at + bytes > d.size())
            ok = false;
        for (uint32_t i = 0; ok && i < bytes; i++)
            v |= uint32_t(uint8_t(d[at + i])) << (8 * i);
        at += bytes;
        return v;
    }
    // (looked at where it is: every change reads the whole script, and with a copy of each name some 250 of them
    // held the game up for 290 ms as GT Mode opened)
    std::string_view String()
    {
        const uint32_t n = Number(2);
        if (!ok || at + n > d.size())
            return ok = false, std::string_view();
        at += n;
        return std::string_view(d).substr(at - n, n);
    }
};

// the code at r; the functions (and methods) called want go to found
void Code(Reader& r, std::string_view self, std::string_view want, std::vector<Function>& found, int depth = 0)
{
    r.String();
    for (uint32_t n = r.Number(4); r.ok && n; n--)
        r.String();
    r.at += 8;
    const size_t countAt = r.at;
    const uint32_t count = r.Number(4);
    const bool mine = self == want;
    Function f{ countAt, r.at, 0, {} };
    for (uint32_t i = 0; r.ok && i < count; i++)
    {
        r.at += 4;
        const uint32_t op = r.Number(1);
        if (op >= 37 || depth > 16)
        {
            r.ok = false;
            return;
        }
        if (mine)
            f.list.push_back({ uint8_t(op), r.at });
        std::string_view name;
        for (const char* k = kOperands[op]; *k && r.ok; k++)
            switch (*k)
            {
            case 'u': r.at += 4; break;
            case 'b': r.at += 1; break;
            case 's': name = r.String(); break;
            case 'p':
                for (uint32_t n = r.Number(4); r.ok && n; n--)
                    r.String();
                break;
            case 'c': Code(r, name, want, found, depth + 1); break;
            }
    }
    f.end = r.at;
    if (mine && r.ok)
        found.push_back(std::move(f));
}
}

std::string Word(uint32_t v) { return std::string(reinterpret_cast<const char*>(&v), 4); }
std::string Text(const std::string& s) { return std::string{ char(s.size()), char(s.size() >> 8) } + s; }
std::string Line(Op op, const std::string& operands) { return Word(0) + char(op) + operands; }

// the one function of that name that has known (a string or a name path's last part) in it; "a|b": both a and b
bool Find(const std::string& d, const char* name, const char* known, Function& f)
{
    if (d.size() < 8 || memcmp(d.data(), "ADCH005", 8))
        return false;
    Reader r{ d, 8 };
    std::vector<Function> all;
    Code(r, "", name, all);
    for (std::string_view rest = known;;)
    {
        const size_t bar = rest.find('|');
        const std::string k = Text(std::string(rest.substr(0, bar)));
        // (it starts in the function: no need to look past that)
        std::erase_if(all, [&](const Function& a) { return std::string_view(d).substr(0, a.end + k.size() - 1).find(k, a.body) == std::string_view::npos; });
        if (bar == std::string_view::npos)
            break;
        rest.remove_prefix(bar + 1);
    }
    if (!r.ok || all.size() != 1)
        return false;
    f = std::move(all[0]);
    return true;
}

// a constant in a function: was -> now, where exactly that many instructions of that kind have it
bool SetConstant(std::string& d, const char* function, const char* known, Op op, uint32_t was, uint32_t now, size_t count)
{
    Function f;
    if (!Find(d, function, known, f))
        return false;
    std::erase_if(f.list, [&](const Instruction& i) { return i.op != op || memcmp(&d[i.operands], &was, 4); });
    if (f.list.size() != count)
        return false;
    for (const Instruction& i : f.list)
        memcpy(&d[i.operands], &now, 4);
    return true;
}

// a string the script has once: a message's key, or (the game shows a key it has no text for as it is) the message itself
bool SetString(std::string& d, const char* was, const char* now)
{
    const std::string s = char(kStringConst) + Text(was);
    const size_t at = d.find(s);
    if (at == std::string::npos || d.find(s, at + 1) != std::string::npos)
        return false;
    d.replace(at, s.size(), char(kStringConst) + Text(now));
    return true;
}

// (a function returns the value its last Pop took, at SetState 1)
// a function's whole body, where it holds the string it is known by
bool SetBody(std::string& d, const char* function, const char* known, const std::vector<std::string>& body)
{
    Function f;
    if (!Find(d, function, known, f))
        return false;
    std::string code;
    for (const std::string& i : body)
        code += i;
    d.replace(f.body, f.end - f.body, code);
    const uint32_t n = uint32_t(body.size());
    memcpy(&d[f.count], &n, 4);
    return true;
}

// in a function, its one constant was becomes the instructions now(its index); jumps past it are moved along
bool SetCode(std::string& d, const char* function, const char* known, Op op, uint32_t was, const std::function<Lines(uint32_t index)>& now)
{
    Function f;
    if (!Find(d, function, known, f))
        return false;
    size_t index = f.list.size();
    for (size_t i = 0; i < f.list.size(); i++)
        if (f.list[i].op == op && !memcmp(&d[f.list[i].operands], &was, 4))
        {
            if (index != f.list.size())
                return false;
            index = i;
        }
    if (index == f.list.size())
        return false;
    const std::vector<std::string> lines = now(uint32_t(index));
    for (const Instruction& i : f.list)
        if (i.op == kJump || i.op == kJumpNotZero || i.op == kJumpZero || i.op == kLogicalAnd || i.op == kLogicalOr || i.op == kTryCatch)
        {
            uint32_t to;
            memcpy(&to, &d[i.operands], 4);
            if (to > index)
                to += uint32_t(lines.size()) - 1, memcpy(&d[i.operands], &to, 4);
        }
    std::string code;
    for (const std::string& l : lines)
        code += l;
    d.replace(f.list[index].operands - 5, 9, code);
    const uint32_t n = uint32_t(f.list.size() + lines.size()) - 1;
    memcpy(&d[f.count], &n, 4);
    return true;
}

// lines put in a function before its instruction at, jumps moved to match; slot is the first of own variable slots
// for them (a function's u32 before the one before its instruction count says how many it has), and lines() gets it
// (a jump to at goes past them, or with reached to them)
bool Insert(std::string& d, const Function& f, size_t at, const Maker& lines, uint32_t own, bool reached)
{
    if (at > f.list.size())
        return false;
    uint32_t slots;
    memcpy(&slots, &d[f.count - 8], 4);
    const std::vector<std::string> code = lines(slots, uint32_t(at));
    const uint32_t n = uint32_t(code.size());
    for (const Instruction& i : f.list)
        if (i.op == kJump || i.op == kJumpNotZero || i.op == kJumpZero || i.op == kLogicalAnd || i.op == kLogicalOr || i.op == kTryCatch)
        {
            uint32_t to;
            memcpy(&to, &d[i.operands], 4);
            if (to > at || (to == at && !reached))
                to += n, memcpy(&d[i.operands], &to, 4);
        }
    std::string bytes;
    for (const std::string& l : code)
        bytes += l;
    d.insert(at < f.list.size() ? f.list[at].operands - 5 : f.end, bytes);
    const uint32_t count = uint32_t(f.list.size()) + n, more = slots + own;
    uint32_t stack; // the most values the function has waiting at once: the game gives it room for that many and no more
    memcpy(&stack, &d[f.count - 4], 4);
    stack += kStack;
    memcpy(&d[f.count], &count, 4);
    memcpy(&d[f.count - 4], &stack, 4);
    memcpy(&d[f.count - 8], &more, 4);
    return true;
}
bool Prepend(std::string& d, const char* function, const char* known, const Maker& now)
{
    Function f;
    return Find(d, function, known, f) && Insert(d, f, 0, now);
}
// the instruction after the first one of that op with operand text, then the first of op after it
size_t After(const std::string& d, const Function& f, Op op, const std::string& operands, Op then)
{
    size_t i = 0;
    while (i < f.list.size() && !(f.list[i].op == op && !d.compare(f.list[i].operands, operands.size(), operands)))
        i++;
    while (++i < f.list.size() && f.list[i - 1].op != then)
        ;
    return i;
}

uint32_t Bits(float v)
{
    uint32_t b;
    memcpy(&b, &v, 4);
    return b;
}

std::string Path(std::initializer_list<const char*> parts, uint32_t slot) // a name with its path: the parts, then the whole
{
    std::string p = Word(uint32_t(parts.size()) + 1), whole;
    for (const char* k : parts)
        p += Text(k), whole += (whole.empty() ? "" : "::") + std::string(k);
    return p + Text(whole) + Word(slot);
}
// ... + main::menu::MUtility::GetFormatString("@owned", label): the override of it gives " (owned)" or nothing
std::string Local(const char* name, uint32_t slot) { return Line(kVariablePush, Word(1) + Text(name) + Word(slot)); }
void Add(Lines& c, std::initializer_list<std::string> more) { c.insert(c.end(), more.begin(), more.end()); }

namespace
{
struct Compiler
{
    const char* at;
    uint32_t base = 0;               // where the first line goes in its function
    uint32_t slots = 0;              // the function's variables so far
    Lines out;
    std::vector<std::string> own;    // the function's own names
    std::vector<std::pair<std::string, uint32_t>> known{}; // a name and its slot
    bool ok = true;

    void Space()
    {
        while (*at == ' ' || *at == '\n')
            at++;
    }
    bool Is(const char* token)
    {
        Space();
        const size_t n = strlen(token);
        if (strncmp(at, token, n) || (isalpha((unsigned char)*token) && (isalnum((unsigned char)at[n]) || at[n] == '_')))
            return false;
        at += n;
        return true;
    }
    void Need(const char* token) { ok = Is(token) && ok; }
    std::string Word_()
    {
        Space();
        const char* from = at;
        while (isalnum((unsigned char)*at) || *at == '_')
            at++;
        ok = ok && at != from;
        return std::string(from, at);
    }
    void Name()
    {
        std::vector<std::string> parts{ Word_() };
        while (ok && at[0] == ':' && at[1] == ':')
            at += 2, parts.push_back(Word_());
        std::string whole, p;
        for (const std::string& k : parts)
            p += Text(k), whole += (whole.empty() ? "" : "::") + k;
        const bool mine = parts.size() == 1 && std::find(own.begin(), own.end(), whole) != own.end();
        auto i = std::find_if(known.begin(), known.end(), [&](const auto& k) { return k.first == whole; });
        if (i == known.end())
            i = known.insert(known.end(), { whole, slots++ });
        Add(out, { Line(kVariablePush, (mine ? Word(1) + p : Word(uint32_t(parts.size()) + 1) + p + Text(whole)) + Word(i->second)), Line(kEval) });
    }
    void Value()
    {
        if (Is("!"))
            return Value(), out.push_back(Line(kUnaryOperator, Text("!")));
        if (Is("-"))
            return Value(), out.push_back(Line(kUnaryOperator, Text("-@")));
        Space();
        if (Is("nil"))
            out.push_back(Line(kNilConst));
        else if (isdigit((unsigned char)*at))
        {
            char* end;
            const long n = strtol(at, &end, 10);
            const bool whole = *end != '.';
            out.push_back(whole ? Line(kIntConst, Word(uint32_t(n))) : Line(kFloatConst, Word(Bits(strtof(at, &end)))));
            at = end;
        }
        else if (*at == '"')
        {
            const char* from = ++at;
            while (*at && *at != '"')
                at++;
            out.push_back(Line(kStringConst, Text(std::string(from, at))));
            ok = ok && *at++ == '"';
        }
        else if (Is("("))
            Expression(), Need(")");
        else if (Is("[")) // a list: its items, then how many
        {
            uint32_t n = 0;
            if (!Is("]"))
            {
                do
                    Expression(), n++;
                while (ok && Is(","));
                Need("]");
            }
            out.push_back(Line(kArrayPush, Word(n)));
        }
        else
            Name();
        while (ok)
            if (Is("."))
                Add(out, { Line(kAttributePush, Text(Word_())), Line(kEval) });
            else if (Is("["))
                Expression(), Need("]"), Add(out, { Line(kBinaryOperator, Text("[]")), Line(kEval) });
            else if (Is("("))
            {
                uint32_t n = 0;
                if (!Is(")"))
                {
                    do
                        Expression(), n++;
                    while (ok && Is(","));
                    Need(")");
                }
                Add(out, { Line(kCall, Word(n)), Line(kEval) });
            }
            else
                break;
    }
    void Product()
    {
        Value();
        for (bool more = true; ok && more;)
        {
            more = false;
            for (const char* op : { "*", "/" })
                if (Is(op))
                    Value(), out.push_back(Line(kBinaryOperator, Text(op))), more = true;
        }
    }
    void Sum()
    {
        Product();
        for (bool more = true; ok && more;)
        {
            more = false;
            for (const char* op : { "+", "-" })
                if (Is(op))
                    Product(), out.push_back(Line(kBinaryOperator, Text(op))), more = true;
        }
    }
    void Expression()
    {
        Sum();
        for (const char* op : { "==", "!=", "<=", ">=", "<", ">" })
            if (Is(op))
                return Sum(), out.push_back(Line(kBinaryOperator, Text(op)));
    }
    size_t Jump() { return out.push_back({}), out.size() - 1; }
    void Here(size_t jump, Op op) { out[jump] = Line(op, Word(base + uint32_t(out.size()))); }
    void Block()
    {
        Need("{");
        while (ok && !Is("}"))
            ok = *at != 0, Statement();
    }
    void Statement()
    {
        const std::string leave = Line(kSetState, std::string(1, 1));
        if (Is("if"))
        {
            Need("("), Expression(), Need(")");
            const size_t no = Jump();
            Block();
            if (!Is("else"))
                return Here(no, kJumpZero);
            const size_t done = Jump();
            Here(no, kJumpZero);
            Block();
            Here(done, kJump);
        }
        else if (Is("while"))
        {
            const uint32_t again = base + uint32_t(out.size());
            Need("("), Expression(), Need(")");
            const size_t done = Jump();
            Block();
            out.push_back(Line(kJump, Word(again)));
            Here(done, kJumpZero);
        }
        else if (Is("return"))
        {
            if (!Is(";"))
                Expression(), Need(";"), out.push_back(Line(kPop));
            out.push_back(leave);
        }
        else
        {
            const bool global = Is("global"); // global a = b; gives the project's own variable a value
            const char* from = at;
            Space();
            const std::string name = Word_(); // a bare name that gets a value is the function's own from here on
            Space();
            if (!global && *at == '=' && at[1] != '=')
                own.push_back(name);
            at = from;
            Expression();
            if (Is("="))
                ok = ok && out.back() == Line(kEval), out.pop_back(), Expression(), out.push_back(Line(kAssign));
            Need(";");
            out.push_back(Line(kPop));
        }
    }
    bool All()
    {
        for (Space(); ok && *at; Space())
            Statement();
        return ok;
    }
};
}
// a function's definition, from text ({}: the text has a fault)
std::string FunctionText(const char* name, std::initializer_list<const char*> parameters, const char* text)
{
    Compiler c{ text };
    for (const char* p : parameters)
        c.own.push_back(p), c.known.emplace_back(p, c.slots++);
    c.slots++; // the module's
    if (!c.All())
    {
        const size_t done = size_t(c.at - text);
        Log("scripts: text for %s has a fault %zu characters in, at \"%.40s\" (no // notes in it)", name, done, c.at);
        return {};
    }
    c.out.push_back(Line(kSetState, std::string(1, 1)));
    return Line(kFunctionDefine, CodeOf(name, parameters, c.slots, c.out));
}
// text put in a function of the game's before its instruction at; own: its variables the text uses, with their slots
bool InsertText(std::string& d, const char* function, const char* known, size_t at, std::vector<std::pair<std::string, uint32_t>> own, const char* text)
{
    Function f;
    if (!Find(d, function, known, f) || at > f.list.size())
        return false;
    uint32_t slots;
    memcpy(&slots, &d[f.count - 8], 4);
    Compiler c{ text, uint32_t(at), slots };
    for (const auto& [name, slot] : own)
        c.own.push_back(name), c.known.emplace_back(name, slot);
    return c.All() && Insert(d, f, at, [&](uint32_t, uint32_t) { return c.out; }, c.slots - slots, at == 0 ? false : true);
}
// a module's start in the project's own code: where it is, and where its first line goes
size_t ModuleAt(const std::string& d, const Function& root, std::initializer_list<const char*> path)
{
    std::string p = path.size() == 1 ? Word(1) + Text(*path.begin()) : Path(path, 0);
    if (path.size() != 1)
        p.resize(p.size() - 4); // (no slot)
    size_t at = 0;
    while (at < root.list.size() && !(root.list[at].op == kModuleDefine && !d.compare(root.list[at].operands, p.size(), p)))
        at++;
    return at;
}
bool AddFunctions(std::string& d, std::initializer_list<const char*> path, const Lines& functions, bool newModule, std::initializer_list<const char*> before)
{
    Function root;
    std::string place; // the module they go in, or before
    for (const char* p : newModule ? before : path)
        place += (place.empty() ? "" : "::") + std::string(p);
    if (std::find(functions.begin(), functions.end(), std::string()) != functions.end() || !Find(d, "", place.c_str(), root))
        return false;
    Lines lines;
    if (newModule)
    {
        std::string p = Path(path, 0);
        p.resize(p.size() - 4);
        Add(lines, { Line(kModuleDefine, p), Line(kNop) });
    }
    lines.insert(lines.end(), functions.begin(), functions.end());
    if (newModule)
        Add(lines, { Line(kNop), Line(kSetState, std::string(1, 0)) });
    const size_t module = ModuleAt(d, root, newModule ? before : path), at = newModule ? module : module + 2; // (its Nop)
    return module < root.list.size() && Insert(d, root, at, [&](uint32_t, uint32_t) { return lines; }, 0);
}

// a function's own code: its parameters' names, its variable slots (a parameter each, one for the module, then its own)
std::string CodeOf(const char* name, std::initializer_list<const char*> parameters, uint32_t slots, const Lines& lines)
{
    std::string c = Text(name) + Text("vspec") + Word(uint32_t(parameters.size()));
    for (const char* p : parameters)
        c += Text(p);
    c += Word(slots) + Word(2 * kStack) + Word(uint32_t(lines.size()));
    for (const std::string& l : lines)
        c += l;
    return c;
}
void AddModule(Lines& c, std::initializer_list<const char*> path, const char* function, const Lines& body)
{
    std::string p = Path(path, 0);
    p.resize(p.size() - 4); // (no slot)
    Add(c, { Line(kModuleDefine, p), Line(kNop), Line(kFunctionDefine, CodeOf(function, { "context" }, 12, body)), Line(kNop), Line(kSetState, std::string(1, 0)) });
}
std::string Node(const std::string& kind, const std::string& inside) { return kind + " {\n" + inside + "\n}\n"; }
std::string Box(const char* name, const std::string& rect, const std::string& more) { return "name string {\"" + std::string(name) + "\"}\ngeometry rectangle {" + rect + "}\n" + more; }
std::string Children(const Lines& nodes)
{
    std::string c = "children [" + std::to_string(nodes.size()) + "] {\n";
    for (const std::string& n : nodes)
        c += n;
    return c + "}\n";
}
std::string DropDown(const char* name, int x, int y, int w, int list)
{
    const std::string W = std::to_string(w), L = std::to_string(list);
    const auto frame = [&](const char* n, const char* cond, const char* image, const char* tr, const char* br, const char* colour) {
        return Node("FrameImageFace", Box(n, "0 0 " + W + " 24", std::string(cond) + colour + "image_path string {\"image/arcade/common/" + image + ".png\"}\n"
            "t_image_path string {\"image/DesignWork/txtarea_3.png\"}\nb_image_path string {\"image/DesignWork/txtarea_4.png\"}\n"
            "tl_image_path string {\"image/DesignWork/txtarea_1.png\"}\ntr_image_path string {\"image/DesignWork/" + tr + ".png\"}\n"
            "bl_image_path string {\"image/DesignWork/txtarea_2.png\"}\nbr_image_path string {\"image/DesignWork/" + br + ".png\"}\nframe_width digit {21}\nframe_height digit {12}\n"));
    };
    return Node("OptionMenu", Box(name, std::to_string(x) + " " + std::to_string(y) + " " + W + " 24", "has_script digit {1}\ncursor_align digit {3}\n" + Children({
        frame("bg", "visible_compare digit {10}\n", "popup_item_button", "popup_pulldown1", "popup_pulldown2", ""),
        frame("bga", "visible_condition digit {2}\nvisible_compare digit {10}\n", "popup_item_button_o", "popup_pulldown_o1", "popup_pulldown_o2", ""),
        frame("bgi", "visible_condition digit {8}\nvisible_compare digit {8}\n", "popup_item_button", "popup_pulldown1", "popup_pulldown2", "color [1] {\nRGBA {141 141 148 255}\n}\n"),
        Node("Composite", Box("popup", "0 0 " + L + " 24", Children({ Node("ColorFace", Box("shadow", "2.41 2 " + L + " 24", "color [1] {\nRGBA {0 0 0 120}\n}\n")),
            Node("VBox", Box("vbox", "0 0 " + L + " 24", "clip digit {0}\n" + Children({ Node("ColorFace", Box("bg", "-2.41 0 " + std::to_string(list + 2.41) + " 24", "color [1] {\nRGBA {191 191 191 210}\n}\n")) }))) }))) })));
}
// A page's own variable, nil at first
bool AddStatic(std::string& d, std::initializer_list<const char*> path, const char* module, const char* name)
{
    Function root;
    if (!Find(d, "", module, root))
        return false;
    const size_t at = ModuleAt(d, root, path);
    return at < root.list.size() && Insert(d, root, at + 2, [&](uint32_t slot, uint32_t) {
        return Lines{ Line(kStaticDefine, Text(name)), Line(kVariablePush, Word(2) + Text(name) + Text(name) + Word(slot)), Line(kNilConst), Line(kAssign), Line(kPop) };
    });
}
// a node put last among the children of the one whose name comes after those names, one after another
bool AddChild(std::string& t, std::initializer_list<const char*> names, const std::string& node)
{
    size_t at = 0;
    for (const char* n : names)
        if ((at = t.find("name string {\"" + std::string(n) + "\"}", at)) == std::string::npos)
            return false;
    at = t.find("children [", at);
    const size_t count = at + 10, open = at == std::string::npos ? at : t.find('{', at);
    if (open == std::string::npos || open - at > 20)
        return false;
    size_t end = open + 1;
    for (int depth = 1; end < t.size(); end++)
    {
        depth += (t[end] == '{') - (t[end] == '}');
        if (!depth)
            break;
    }
    if (end >= t.size())
        return false;
    t.insert(end, node);
    const size_t countEnd = t.find(']', count);
    t.replace(count, countEnd - count, std::to_string(strtol(&t[count], nullptr, 10) + 1));
    return true;
}
// One more button in a row of a dialog's buttons (120 wide each): a copy of the row's first with text of its own, before the last
// one (OK). The row's buttons then share its width, narrower only where they must be; so several mods can each add one.
bool AddButton(std::string& t, std::initializer_list<const char*> row, const char* name, const char* text)
{
    struct Button
    {
        size_t at, end; // its node
        int x;
    };
    const auto rect = [&](size_t from, int (&r)[4]) { // the first rectangle after from
        const size_t at = t.find("geometry rectangle {", from);
        return at != t.npos && sscanf(&t[at + 20], "%d %d %d %d", &r[0], &r[1], &r[2], &r[3]) == 4 ? at : t.npos;
    };
    const auto put = [&](size_t at, const int (&r)[4]) {
        t.replace(at + 20, t.find('}', at) - at - 20, std::to_string(r[0]) + " " + std::to_string(r[1]) + " " + std::to_string(r[2]) + " " + std::to_string(r[3]));
    };
    const auto all = [&](int& width) {
        std::vector<Button> found;
        size_t at = 0;
        for (const char* n : row)
            if ((at = t.find("name string {\"" + std::string(n) + "\"}", at)) == t.npos)
                return found;
        int r[4];
        if (rect(at, r) == t.npos || (at = t.find("children [", at)) == t.npos || (at = t.find('{', at)) == t.npos)
            return found;
        width = r[2];
        int depth = 1;
        for (size_t i = at + 1, from = i; i < t.size() && depth; i++)
        {
            if (t[i] == '{' && depth++ == 1)
                from = t.rfind("Composite", i);
            else if (t[i] == '}' && --depth == 1 && from != t.npos && from > at && rect(from, r) != t.npos)
                found.push_back({ from, i + 1, r[0] });
        }
        return found;
    };
    int width = 0;
    std::vector<Button> buttons = all(width);
    if (buttons.size() < 2)
        return false;
    std::string copy = t.substr(buttons[0].at, buttons[0].end - buttons[0].at);
    const size_t named = copy.find("name string {\""), key = copy.rfind("key string {\"");
    if (named == copy.npos || key == copy.npos || key < named)
        return false;
    copy.replace(key, copy.find('}', key) - key, "text string {\"" + std::string(text) + "\"");
    copy.replace(named, copy.find('}', named) - named, "name string {\"" + std::string(name) + "\"");
    std::string now = t;
    if (!AddChild(now, row, copy + "\n"))
        return false;
    t.swap(now);
    buttons = all(width);
    std::vector<size_t> order;
    for (size_t i = 0; i + 1 < buttons.size(); i++)
        order.push_back(i);
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return buttons[a].x < buttons[b].x; });
    order.insert(order.end() - 1, buttons.size() - 1);
    constexpr int kGap = 6;
    const int n = int(order.size()), w = std::min(120, (width - 20 - (n - 1) * kGap) / n / 2 * 2), first = (width - n * w - (n - 1) * kGap) / 2;
    std::vector<int> places(order.size());
    for (int i = 0; i < n; i++)
        places[order[size_t(i)]] = first + i * (w + kGap);
    for (size_t i = buttons.size(); i-- > 0;) // (from the last, so the ones before stay where they are)
    {
        int r[4];
        size_t words = t.find("TextFace {", buttons[i].at);
        if (words < buttons[i].end && (words = rect(words, r)) != t.npos && words < buttons[i].end)
        {
            r[2] = w, put(words, r);
            if (w < 120 && t.substr(words, t.find("\n}", words) - words).find("scale_x") == t.npos)
                t.insert(t.find('}', words) + 1, "\nscale_x digit {0.85}\n"); // (its text too)
        }
        const size_t own = rect(buttons[i].at, r);
        r[0] = places[i], r[2] = w;
        put(own, r);
    }
    return true;
}
// A pack of pictures: "gpb2", 0, 0, how many, then { where its name is, where its data is, its size, 0 } each, in the
// names' order, the names, and the data
std::vector<Picture> Unpack(const std::vector<uint8_t>& d)
{
    const auto u32 = [&](size_t at) { uint32_t v = 0; if (at + 4 <= d.size()) memcpy(&v, &d[at], 4); return v; };
    std::vector<Picture> all;
    if (d.size() < 16 || memcmp(d.data(), "gpb2", 4) || u32(12) > (d.size() - 16) / 16)
        return all;
    for (uint32_t i = 0; i < u32(12); i++)
    {
        const size_t name = u32(16 + 16 * i), at = u32(20 + 16 * i), size = u32(24 + 16 * i);
        const void* end = name < d.size() ? memchr(&d[name], 0, d.size() - name) : nullptr;
        if (!end || at > d.size() || size > d.size() - at)
            return {};
        all.push_back({ std::string(reinterpret_cast<const char*>(&d[name])), std::vector<uint8_t>(d.begin() + at, d.begin() + at + size) });
    }
    return all;
}
std::vector<uint8_t> Pack(const std::vector<Picture>& all)
{
    std::vector<uint8_t> d(16 + 16 * all.size());
    const auto put = [&](size_t at, size_t v) { const uint32_t w = uint32_t(v); memcpy(&d[at], &w, 4); };
    memcpy(d.data(), "gpb2", 4);
    put(12, all.size());
    for (size_t i = 0; i < all.size(); i++)
    {
        put(16 + 16 * i, d.size());
        d.insert(d.end(), all[i].name.c_str(), all[i].name.c_str() + all[i].name.size() + 1);
    }
    for (size_t i = 0; i < all.size(); i++)
    {
        d.resize((d.size() + 15) & ~size_t(15), '^');
        put(20 + 16 * i, d.size());
        put(24 + 16 * i, all[i].data.size());
        d.insert(d.end(), all[i].data.begin(), all[i].data.end());
    }
    return d;
}
void Put(std::vector<Picture>& pack, const Picture& p)
{
    const auto at = std::lower_bound(pack.begin(), pack.end(), p.name, [](const Picture& a, const std::string& b) { return a.name < b; });
    if (at == pack.end() || at->name != p.name)
        pack.insert(at, p);
}

// A menu text file ("RT03", 0, 0, how many groups; then { name, how many, where its pairs are, "^^^^" } each; a group's
// name, then its { key, text } pairs, sorted by key, each string with zeros to a multiple of 4)
bool ReadTexts(const std::vector<uint8_t>& d, Texts& all)
{
    const auto u32 = [&](size_t at) { uint32_t v = 0; if (at + 4 <= d.size()) memcpy(&v, &d[at], 4); return v; };
    const auto str = [&](size_t at) { const void* end = at < d.size() ? memchr(&d[at], 0, d.size() - at) : nullptr; return end ? std::string(reinterpret_cast<const char*>(&d[at])) : std::string(); };
    if (d.size() < 16 || memcmp(d.data(), "RT03", 4) || u32(12) > (d.size() - 16) / 16)
        return false;
    for (uint32_t i = 0; i < u32(12); i++)
    {
        const uint32_t name = u32(16 + 16 * i), n = u32(20 + 16 * i), at = u32(24 + 16 * i);
        if (at > d.size() || n > (d.size() - at) / 8)
            return false;
        auto& g = all.emplace_back(str(name), std::vector<std::pair<std::string, std::string>>{});
        for (uint32_t k = 0; k < n; k++)
            g.second.emplace_back(str(u32(at + 8 * k)), str(u32(at + 8 * k + 4)));
    }
    return true;
}
std::vector<uint8_t> WriteTexts(const std::vector<uint8_t>& head, const Texts& all)
{
    std::vector<uint8_t> out(head.begin(), head.begin() + 16);
    out.resize(16 + 16 * all.size());
    const auto put = [&](size_t at, size_t v) { const uint32_t w = uint32_t(v); memcpy(&out[at], &w, 4); };
    const auto add = [&](const std::string& t) { out.insert(out.end(), t.begin(), t.end()); out.resize((out.size() + 4) & ~size_t(3)); };
    put(12, all.size());
    for (size_t i = 0; i < all.size(); i++)
    {
        put(16 + 16 * i, out.size());
        add(all[i].first);
        const size_t at = out.size();
        put(20 + 16 * i, all[i].second.size()), put(24 + 16 * i, at), put(28 + 16 * i, 0x5E5E5E5E);
        out.resize(out.size() + 8 * all[i].second.size());
        for (size_t k = 0; k < all[i].second.size(); k++)
        {
            put(at + 8 * k, out.size()), add(all[i].second[k].first);
            put(at + 8 * k + 4, out.size()), add(all[i].second[k].second);
        }
    }
    return out;
}
// the texts of from whose keys name it (in groups d has), added to d where d has none of that key. How many
size_t CopyTexts(std::vector<uint8_t>& d, const std::vector<uint8_t>& from, const char* name)
{
    Texts mine, theirs;
    if (!ReadTexts(d, mine) || !ReadTexts(from, theirs))
        return 0;
    size_t n = 0;
    for (auto& [group, pairs] : mine)
        for (const auto& [g, more] : theirs)
            if (g == group)
                for (const auto& e : more)
                    if (e.first.find(name) != std::string::npos && std::none_of(pairs.begin(), pairs.end(), [&](const auto& x) { return x.first == e.first; }))
                        pairs.push_back(e), n++;
    if (!n)
        return 0;
    for (auto& g : mine)
        std::sort(g.second.begin(), g.second.end());
    d = WriteTexts(d, mine);
    return n;
}

bool Apply(const char* path, std::string& text, std::span<const Patch> list, const char* log, const char* module, const std::function<std::string(const Patch&)>& left)
{
    bool changed = false;
    for (const Patch& p : list)
    {
        if (!Same(path, p.file))
            continue;
        if (const std::string why = left(p); !why.empty())
        {
            Log("%s: %s: left out (%s)", log, p.what, why.c_str());
            continue;
        }
        if (text.empty())
        {
            const std::vector<uint8_t> d = DiscVolumeFile(p.file);
            text.assign(d.begin(), d.end());
        }
        const bool done = !text.empty() && p.apply(text);
        changed |= done;
        Log("%s: %s: %s", log, p.what, done ? "in" : "the file is not as expected, left as it is");
        if (!done && module && *module)
            ModuleNotApplied(module, p.feature, "a menu file is not as expected");
    }
    return changed;
}
bool Same(const char* path, const char* file)
{
    const size_t n = path ? strlen(path) : 0, w = strlen(file);
    return n >= w && !strcmp(path + n - w, file) && (n == w || path[n - w - 1] == '/');
}
}
