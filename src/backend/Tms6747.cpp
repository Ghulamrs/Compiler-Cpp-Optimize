#include "Tms6747.h"
#include "../optimizer/C6xSched.h"
#include "../optimizer/OptDeclines.h"
#include "../optimizer/DivMagic.h"

#include "../Abi.h"
#include "../Ast.h"
#include "../Source.h"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <cstring>
#include <ostream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

bool skipped(const char *pass);   // CPP11_C6XSKIP, optimizer/C6xSched.cpp

static int align8(int n) { return (n + 7) / 8 * 8; }

// ---- the target: sizes for a 32-bit C6000 (EABI) -------------------------
int Tms6747Target::sizeOf(Kind k) const {
    switch (k) {
    case Kind::Void:                                     return 1;
    case Kind::Bool:                                     return 1;
    case Kind::Char: case Kind::SChar: case Kind::UChar: return 1;
    case Kind::Short: case Kind::UShort:                 return 2;
    case Kind::WChar:                                    return sizeOf(wcharType());
    case Kind::Char16:                                   return 2;
    case Kind::Char32:                                   return 4;
    case Kind::Int: case Kind::UInt:                     return 4;
    case Kind::Long: case Kind::ULong:                   return 4;
    case Kind::LongLong: case Kind::ULongLong:           return 8;
    case Kind::Float:                                    return 4;
    case Kind::Double: case Kind::LongDouble:            return 8;
    case Kind::Pointer: case Kind::NullPtr:              return 4;
    default:
        std::fprintf(stderr, "target: no size for this type yet (tms6747)\n");
        compileFailed();
    }
}
int Tms6747Target::alignOf(Kind k) const { return sizeOf(k); }

// ---- the backend ---------------------------------------------------------
// C6000 EABI argument registers, in order; the result comes back in A4.
static const char *const kTiIntRegs[] = {
    "A4", "B4", "A6", "B6", "A8", "B8", "A10", "B10", "A12", "B12"
};

// Set by name, as the host ABIs are. structReturnLimit 8: a class of 8 bytes or less
// comes back in A5:A4, a larger one through the pointer the caller hands over in A3 -
// TI's rule, measured against cl6x - and goes in by the address of a copy.
static Abi ti() {
    Abi a;
    a.intRegs = kTiIntRegs;             a.intCount = 10;
    a.positional = true;                a.structReturnLimit = 8;
    a.scratch = "A0";                   a.scratch32 = "A0";
    a.elfSymbolAttributes = true;
    return a;
}

const Abi &Tms6747Backend::abi() const {
    static const Abi kAbi = ti();
    return kAbi;
}

const char *const *Tms6747Backend::identityMacros() const {
    static const char *const kMacros[] = {
        "__tms320c6x__=1", "__TMS320C6X__=1", "__TMS320C6700__=1",
        "__TMS320C6740__=1", "__C6X__=1", "__LITTLE_ENDIAN__=1",
        // TI's cl6x spellings, which its headers and its users' code test (the electrical engineer's trial)
        "_TMS320C6X=1", "_TMS320C6740=1", "__TI_EABI__=1", "__little_endian__=1", nullptr
    };
    return kMacros;
}

std::unique_ptr<CodeGen> Tms6747Backend::codegen(std::ostream &sink, Syntax) const {
    return std::unique_ptr<CodeGen>(new Tms6747(sink, target_, abi()));
}

// ---- small helpers -------------------------------------------------------
void Tms6747::unsupported(const char *what) {
    std::fprintf(stderr, "codegen: %s is not supported yet by the tms6747 backend\n",
                 what);
    compileFailed();
}

// A 32-bit constant in two halves: MVKL takes the low 16 (sign extended), MVKH
// the high 16. Works for any A- or B-file register.
void Tms6747::movImm(const char *reg, long long value) {
    long long v = static_cast<int>(value);
    out_ << "\tMVKL\t" << v << ", " << reg << "\n";
    out_ << "\tMVKH\t" << v << ", " << reg << "\n";
}

// A symbol as the assembler sees it. The parser names string literals
// `.L.str.N`, GNU style; a leading dot reads as a directive, so it is dropped:
// `L.str.N` beside the `L.` code labels, tiSpelling respelling the rest.
// A name that is also a register's - a0 to a31, B0 to B31, any case, as asm6x reads a register: an extern "C"
// function or a namespace-scope object, whose names are not mangled - is written ||name||, TI's escape for a
// symbol (cl6x writes every C name so): `extern "C" int B3(int)` stays a function, its object's symbol B3.
// Three tests that must stay equal: this one, c90's copy (Compiler-Ci\src\backend\Tms6747.cpp, registerLike) and
// asm6x's reg_name (TI\ASM6x\src\c6x.cpp). A name asm6x comes to read as a register - SP, DP, FP - is added to all three.
static bool registerLike(const std::string &s) {
    if (s.size() < 2 || s.size() > 3 || (s[0] != 'A' && s[0] != 'B' && s[0] != 'a' && s[0] != 'b')) return false;
    for (std::size_t i = 1; i < s.size(); i++) if (!std::isdigit(static_cast<unsigned char>(s[i]))) return false;
    return std::atoi(s.c_str() + 1) <= 31;
}
std::string Tms6747::symName(const std::string &sym) {
    const std::string s = sym[0] == '.' ? sym.substr(1) : sym;
    return registerLike(s) ? "||" + s + "||" : s;
}

// The TI assembler admits no dot inside a name, `$` it does: the finished text
// is respelled once, every dot between two name characters (outside a quoted
// string, a comment, or a number) becoming `$` - `L$return$main`, `f$arr`.
static std::string tiSpelling(const std::string &text) {
    std::string out = text;
    bool quoted = false, comment = false, name = false;
    for (size_t i = 0; i < out.size(); i++) {
        char c = out[i];
        if (c == '\n') { quoted = comment = name = false; continue; }
        if (comment) continue;
        if (quoted) { if (c == '\\') i++; else if (c == '"') quoted = false; continue; }
        if (c == '"') { quoted = true; name = false; continue; }
        if (c == ';') { comment = true; continue; }
        bool word = std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '$';
        char next = i + 1 < out.size() ? out[i + 1] : ' ';
        if (c == '.' && name &&
            (std::isalnum(static_cast<unsigned char>(next)) || next == '_' || next == '$'))
            out[i] = '$';
        else if (!word) name = false;
        else if (!name && (std::isalpha(static_cast<unsigned char>(c)) || c == '_')) name = true;
    }
    return out;
}

// The TI assembler takes an undefined name for an error unless it is
// declared: the finished text is read once more, and every name it uses but
// neither defines nor declares - printf, the helpers, the runtime - gets a .ref.
// The end of a name written ||name|| at i, or 0.
static std::size_t quotedAt(const std::string &line, std::size_t i) {
    if (line.compare(i, 2, "||") != 0 || i + 2 >= line.size() || !(std::isalpha(static_cast<unsigned char>(line[i + 2])) || line[i + 2] == '_')) return 0;
    std::size_t j = i + 2;
    while (j < line.size() && (std::isalnum(static_cast<unsigned char>(line[j])) || line[j] == '_' || line[j] == '$')) j++;
    return line.compare(j, 2, "||") == 0 ? j + 2 : 0;
}

static std::string tiExternals(const std::string &text) {
    std::set<std::string> defined, used;
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line)) {
        size_t cut = line.find(';');
        if (cut != std::string::npos) line.erase(cut);
        if (line.compare(0, 2, "||") == 0 && !quotedAt(line, 0)) line = "\t" + line.substr(2);   // in a packet: not a label
        size_t first = line.find_first_not_of(" \t");
        if (first == std::string::npos) continue;
        bool label = first == 0;
        if (line[first] == '[') {                                   // a predicate
            cut = line.find(']', first);
            line = cut == std::string::npos ? std::string() : line.substr(cut + 1);
        }
        std::vector<std::string> words;
        for (size_t i = 0; i < line.size();) {
            char c = line[i];
            if (c == '"') { cut = line.find('"', i + 1); i = cut == std::string::npos ? line.size() : cut + 1; continue; }
            if (std::size_t q = quotedAt(line, i)) { words.push_back(line.substr(i, q - i)); i = q; continue; }   // ||B3||, a symbol
            if (!std::isalnum(static_cast<unsigned char>(c)) && c != '_' && c != '$' && c != '.') { i++; continue; }
            size_t j = i;
            while (j < line.size() && (std::isalnum(static_cast<unsigned char>(line[j])) || line[j] == '_' ||
                                       line[j] == '$' || line[j] == '.')) j++;
            words.push_back(line.substr(i, j - i));
            i = j;
        }
        size_t k = 0;
        if (label && !words.empty()) { defined.insert(words[0]); k = 1; }
        if (k >= words.size()) continue;
        const std::string &m = words[k];
        bool declares = m == ".global" || m == ".weak" || m == ".def" || m == ".ref" || m == ".bss";
        if (declares) { if (k + 1 < words.size()) defined.insert(words[k + 1]); continue; }
        if (m[0] == '.' && m != ".word" && m != ".ulong" && m != ".half") continue;
        for (size_t w = k + 1; w < words.size(); w++) {
            const std::string &t = words[w];
            if (std::isdigit(static_cast<unsigned char>(t[0])) || t[0] == '$') continue;   // a number, an operator
            if ((t[0] == 'A' || t[0] == 'B') && t.size() <= 3 && t.size() > 1 &&
                std::isdigit(static_cast<unsigned char>(t[1])) && (t.size() == 2 || std::isdigit(static_cast<unsigned char>(t[2]))))
                continue;                                           // a register
            used.insert(t);
        }
    }
    std::string out = text;
    for (const std::string &n : used)
        if (!defined.count(n)) out += "\t.ref\t" + n + "\n";
    return out;
}

// A symbol's address, the same two halves; the assembler and linker fill them.
void Tms6747::movSym(const char *reg, const std::string &sym) {
    out_ << "\tMVKL\t" << symName(sym) << ", " << reg << "\n";
    out_ << "\tMVKH\t" << symName(sym) << ", " << reg << "\n";
}

// dst = base + off. A large offset goes through the scratch register of the
// destination's file so the ADD stays on one side.
void Tms6747::regAdd(const char *base, int off, const char *dst) {
    if (off >= 0 && off <= 31) {
        out_ << "\tADD\t" << base << ", " << off << ", " << dst << "\n";
    } else {
        const char *tmp = dst[0] == 'B' ? "B0" : "A0";
        movImm(tmp, off);
        out_ << "\tADD\t" << base << ", " << tmp << ", " << dst << "\n";
    }
}

// B15 is the stack pointer. Small adjustments use the 5-bit immediate; larger
// ones go through a B-file scratch so the ADD/SUB stays on one register file.
void Tms6747::spAdjust(int delta) {
    if (delta == 0) return;
    int m = delta < 0 ? -delta : delta;
    const char *op = delta < 0 ? "SUB" : "ADD";
    if (m <= 31) {
        out_ << "\t" << op << "\tB15, " << m << ", B15\n";
    } else if (optimize_ > 0 && m <= 32767) {
        out_ << "\tADDK\t" << delta << ", B15\n";       // one word for three
    } else {
        movImm("B0", m);
        out_ << "\t" << op << "\tB15, B0, B15\n";
    }
}

static const int kSaveBytes = 40;   // under A15 whatever is saved, so a local's address does not wait on the body

// dst = A15 - saveBytes_ - off, past the saved registers; the stack parameters lie at A15 + 4 on.
// dst is an A-file register. This is the one place a local's address is formed: on the first
// walk, forming one costs the local its register, and records the slot's extent for the layout.
//
// **A local object's address is marked with the object's bytes** at -O2 (object, from genAddr of the local itself):
// `SUBAW A15!o232_64, 58, A4` says that A4 is the start of the 64 bytes at A15 - 232. Whatever is reached from it by
// adding to it lies in those bytes - C's pointer arithmetic leaves an object only to its end - so the pipeliner tells
// `C[i][j] = s` from the loads of `A[i][k]` and `B[k][j]` of three local arrays whose indices it cannot bound (the 4x4
// product of the electrical engineer's kernel_bench). The scheduler takes the mark off.
void Tms6747::localAddr(int off, const char *dst, int size, int align, bool object) {
    if (planning_) {
        if (!plainAccess_) slots_[localBase_ + off].addressed = true;
        noteExtent(localBase_ + off, size, align);
        slots_[localBase_ + off].winUses += 1 << (loopDepth_ > 4 ? 12 : 3 * loopDepth_);   // SUBAW reaches 124
    }
    off = saveBytes_ + placed(localBase_ + off);
    const std::string base = object && optimize_ >= 2 && size > 0 && !::skipped("objects")
                                 ? "A15" + std::string(c6xObjectMark()) + std::to_string(off) + "_" + std::to_string(size) : std::string("A15");
    if (off >= 0 && off <= 31) {
        out_ << "\tSUB\t" << base << ", " << off << ", " << dst << "\n";
    } else if (optimize_ > 0 && off % 4 == 0 && off / 4 <= 31) {
        out_ << "\tSUBAW\t" << base << ", " << off / 4 << ", " << dst << "\n";   // one word, the .D unit's scaled form
    } else {
        movImm("A0", off);
        out_ << "\tSUB\t" << base << ", A0, " << dst << "\n";
    }
}

// The slot's bytes and alignment as this access sees them, the largest of every access winning.
void Tms6747::noteExtent(int key, int size, int align) {
    Slot &s = slots_[key];
    if (size > s.extent) s.extent = size;
    if (align > s.align) s.align = align;
}

// A slot's offset in the frame as laid out, or as the parser gave it where no layout is in force.
int Tms6747::placed(int key) const {
    if (!relayout_) return key;
    std::map<int, int>::const_iterator it = place_.find(key);
    if (it == place_.end()) {
        std::fprintf(stderr, "codegen: frame slot %d of %s was reached by the second walk and not the first\n", key, functionName_.c_str());
        compileFailed();
    }
    return it->second;
}

// The parameters' own slots, which the body may never name: an unused one is still stored on entry.
void Tms6747::planParams(const Function &fn) {
    const std::vector<Param> &ps = fn.params();
    for (std::size_t i = 0; i < ps.size(); i++) {
        noteExtent(localBase_ + ps[i].offset, ps[i].type->size(target_), ps[i].type->align(target_));
        slots_[localBase_ + ps[i].offset].winUses += 1;    // the store on entry
    }
}

// The declared locals' whole objects: the parser names an array's first element by a Var of the
// element's type at the array's offset, so a Var's type alone can understate the slot.
void Tms6747::planLocals(const Function &fn) {
    const std::vector<Local> &ls = fn.locals();
    for (std::size_t i = 0; i < ls.size(); i++)
        if (ls[i].type != nullptr && ls[i].staticName.empty())
            noteExtent(localBase_ + ls[i].offset, ls[i].type->size(target_),
                       ls[i].align > ls[i].type->align(target_) ? ls[i].align : ls[i].type->align(target_));
}

// The most used slot first, so the short *-A15(k) form reaches the accesses that run most, each at its
// own alignment; a slot never reached, or promoted to a register, takes no room. A key inside another slot's
// bytes (a class array's element, which the parser names as a slot) keeps its distance from that owner and adds its uses to it.
void Tms6747::planFrame() {
    place_.clear();
    relayout_ = false;
    std::vector<int> keys;
    for (std::map<int, Slot>::const_iterator it = slots_.begin(); it != slots_.end(); ++it)
        if (it->second.extent > 0 && !regOf_.count(it->first)) keys.push_back(it->first);
    std::map<int, int> owner;                                 // key -> the slot holding it
    for (std::size_t i = 0; i < keys.size(); i++) {
        const int k = keys[i];
        for (std::size_t j = i + 1; j < keys.size(); j++) {
            Slot &o = slots_[keys[j]];
            if (keys[j] - o.extent >= k) continue;
            owner[k] = keys[j];
            const Slot &n = slots_[k];
            if (keys[j] - (k - n.extent) > o.extent) o.extent = keys[j] - (k - n.extent);
            if (n.align > o.align) o.align = n.align;
            break;
        }
    }
    std::map<int, long long> weight;
    for (std::size_t i = 0; i < keys.size(); i++) {
        int k = keys[i];
        const long long w = slots_[k].winUses;
        for (int guard = 0; guard < 64; guard++) { std::map<int, int>::const_iterator it = owner.find(k); if (it == owner.end()) break; k = it->second; }
        weight[k] += w;
    }
    std::vector<std::pair<long long, int> > order;          // (-weight, key), the top-level slots
    for (std::map<int, long long>::const_iterator it = weight.begin(); it != weight.end(); ++it)
        order.push_back(std::make_pair(-it->second, it->first));
    std::sort(order.begin(), order.end());
    int c = 0;
    for (std::size_t k = 0; k < order.size(); k++) {
        const Slot &s = slots_[order[k].second];
        const int a = s.align < 1 ? 1 : s.align > 8 ? 8 : s.align;
        c = (c + s.extent + a - 1) / a * a;
        place_[order[k].second] = c;
    }
    for (std::size_t i = keys.size(); i-- > 0; ) {           // owners first: an owner is the larger key
        const int k = keys[i];
        std::map<int, int>::const_iterator it = owner.find(k);
        if (it == owner.end()) continue;
        const int at = place_[it->second] - (it->second - k), a = slots_[k].align > 8 ? 8 : slots_[k].align;
        if (a > 1 && at % a != 0) { place_.clear(); return; }
        place_[k] = at;
    }
    placedTop_ = align8(c);
    relayout_ = true;
}

// A local, or a member reached from one by `.` alone, has a fixed place in the frame: its
// displacement from A15, negative for a local and positive for a stack parameter.
bool Tms6747::frameSlot(const Expr &e, int &disp) {
    if (const Var *v = dynamic_cast<const Var *>(&e)) {
        if (!v->isLocal()) return false;
        if (planning_) {              // an access the *-A15(k) form can reach: what the layout is for
            if (v->type()) noteExtent(localBase_ + v->offset(), v->type()->size(target_), v->type()->align(target_));
            slots_[localBase_ + v->offset()].winUses += 1 << (loopDepth_ > 4 ? 12 : 3 * loopDepth_);
        }
        disp = -(saveBytes_ + placed(localBase_ + v->offset()));
        return true;
    }
    if (const MemberAccess *m = dynamic_cast<const MemberAccess *>(&e)) {
        if (m->isBitField() || !frameSlot(m->object(), disp)) return false;
        disp += m->offset();
        // A slot reached by a member is no scalar: an inlined callee's scalar at the same key
        // would otherwise take a register that this access never consults.
        if (planning_) {
            const Expr *root = &m->object();
            while (const MemberAccess *in = dynamic_cast<const MemberAccess *>(root)) root = &in->object();
            if (const Var *v = dynamic_cast<const Var *>(root)) slots_[localBase_ + v->offset()].addressed = true;
        }
        return true;
    }
    return false;
}

// **A local scalar no pointer can reach** - its address never formed (localAddr's plain access, a member's, a cast's would
// have marked the slot addressed on the first walk) and the frame small enough that every access to it is an `*-A15(k)`
// operand - is marked so in the text (c6xPrivateMark): a store through a pointer cannot change it, so -O2's passes may keep
// its load out of a loop that stores through pointers, and order such accesses freely. Volatile ones are not.
bool Tms6747::privateSlot(const Expr &e) {
    const Var *v = dynamic_cast<const Var *>(&e);
    if (planning_ || optimize_ < 2 || v == nullptr || !v->isLocal() || v->type() == nullptr) return false;
    const Type *t = v->type();
    if (t->isVolatile() || t->isStructOrUnion() || t->isArray() || t->isFunction()) return false;
    if (frame_ + saveBytes_ + 64 > 32767) return false;
    std::map<int, Slot>::const_iterator s = slots_.find(localBase_ + v->offset());
    return s != slots_.end() && !s->second.addressed;
}

// The ucst5 form holds 31 units of the access size, the register form 32767 (MVK into A0).
bool Tms6747::frameFits(int disp, int size) {
    int k = disp < 0 ? -disp : disp;
    return k % size == 0 && k / size <= 32767;
}

// The operand naming the frame slot at disp for an access of size bytes: `*-A15(k)` where k
// fits, the scaled register form past that, A0 written. The caller asked frameFits first.
std::string Tms6747::frameOperand(int disp, int size, bool priv) {
    int k = disp < 0 ? -disp : disp;
    const char *sign = disp < 0 ? "-" : "+";
    if (k / size <= 31) return std::string("*") + sign + "A15(" + std::to_string(k) + ")" + (priv ? c6xPrivateMark() : "");
    out_ << "\tMVK\t" << k / size << ", A0\n";
    return std::string("*") + sign + "A15[A0]";
}

int Tms6747::accessSize(const Type *t) const {
    return isWide(t) || inPairWide(t) ? 8 : t->size(target_);
}

// A4 += bytes, for a member's offset.
void Tms6747::addOffset(int bytes) {
    if (bytes == 0) return;
    regAdd("A4", bytes, "A4");
}

// A struct copy, word by word then halfword and byte, each through A3 with
// the addresses formed in A0: the zero-offset forms, like every other access
// here. from and to are A-file registers other than A0 and A3.
void Tms6747::copyBlock(int size, const char *from, const char *to, int align, bool wide, const char *pred) {
    if (optimize_ > 0) { copyBlockBatched(size, from, to, align, wide, pred); return; }
    int off = 0;
    while (off < size) {
        int step = size - off >= 4 ? 4 : size - off >= 2 ? 2 : 1;
        if (step > align) step = align;     // a struct of chars may sit anywhere
        const char *ld = step == 4 ? "LDW" : step == 2 ? "LDH" : "LDB";
        const char *st = step == 4 ? "STW" : step == 2 ? "STH" : "STB";
        regAdd(from, off, "A0");
        out_ << "\t" << ld << "\t*A0, A3\n\tNOP\t4\n";
        regAdd(to, off, "A0");
        out_ << "\t" << st << "\tA3, *A0\n";
        off += step;
    }
}

// At -O1 and -O2 the loads of a batch go first, into B16-B23, and the stores after them, so the
// loads pipeline instead of each waiting its four slots (review B9); LDDW/STDW pairs where the caller
// vouches for both addresses being 8-aligned. B16-B23 are nobody's: the scheduler's push folding takes A16 up.
void Tms6747::copyBlockBatched(int size, const char *from, const char *to, int align, bool wide, const char *pred) {
    const std::string p = *pred ? std::string("\t[") + pred + "]" : "";   // every load and store under it; the address adds need none
    int off = 0;
    while (off < size) {
        // One batch: up to eight registers of words, or four pairs, from a base within ucst5 reach.
        const int base = off;
        std::string src = from, dst = to;
        if (base > 0) { regAdd(to, base, "A3"); regAdd(from, base, "A0"); src = "A0"; dst = "A3"; }   // A3 first: A0 is regAdd's scratch
        std::vector<std::pair<int, int> > chunks;              // (offset, step) of this batch
        int regs = 0, at = off;
        while (at < size && regs < 8) {
            int step = wide && size - at >= 8 ? 8 : size - at >= 4 ? 4 : size - at >= 2 ? 2 : 1;
            if (step > align && step != 8) step = align;
            if (step == 8 && (regs == 7 || (at - base) / 8 > 31)) step = 4;
            if ((at - base) / step > 31) break;
            chunks.push_back(std::make_pair(at, step));
            regs += step == 8 ? 2 : 1;
            at += step;
        }
        for (std::size_t k = 0, r = 16; k < chunks.size(); k++) {
            const int o = chunks[k].first - base, step = chunks[k].second;
            const std::string reg = step == 8 ? pairOf(("B" + std::to_string(r)).c_str()) : "B" + std::to_string(r);
            const char *ld = step == 8 ? "LDDW" : step == 4 ? "LDW" : step == 2 ? "LDH" : "LDB";
            out_ << p << "\t" << ld << "\t*" << (o ? "+" : "") << src << (o ? "(" + std::to_string(o) + ")" : "") << ", " << reg << "\n";
            r += step == 8 ? 2 : 1;
        }
        out_ << "\tNOP\t4\n";
        for (std::size_t k = 0, r = 16; k < chunks.size(); k++) {
            const int o = chunks[k].first - base, step = chunks[k].second;
            const std::string reg = step == 8 ? pairOf(("B" + std::to_string(r)).c_str()) : "B" + std::to_string(r);
            const char *st = step == 8 ? "STDW" : step == 4 ? "STW" : step == 2 ? "STH" : "STB";
            out_ << p << "\t" << st << "\t" << reg << ", *" << (o ? "+" : "") << dst << (o ? "(" + std::to_string(o) + ")" : "") << "\n";
            r += step == 8 ? 2 : 1;
        }
        off = at;
    }
}

// A call's area - the word the callee saves A15 in, and its stack arguments. At -O1 and -O2 the
// frame keeps that word at its bottom, so a call with nothing pushed and nothing on the stack opens none.
void Tms6747::openArea(int area, bool stackArgs) {
    int a = optimize_ > 0 && !stackArgs && pushDepth_ == 0 ? 0 : area;
    areas_.push_back(a);
    spAdjust(-a);
    stackMoved(a);
}
void Tms6747::closeArea() {
    spAdjust(areas_.back());
    stackMoved(-areas_.back());
    areas_.pop_back();
}

// At -O1 and -O2 a word is pushed into the upper half of its slot, leaving *B15 - the word a
// callee saves A15 in - free, so a call under it needs no area; a pair fills the slot and counts.
void Tms6747::push() {
    if (spillPush(false)) return;
    stackMoved(8);
    out_ << "\tSUB\tB15, 8, B15\n";
    out_ << (optimize_ > 0 ? "\tSTW\tA4, *+B15(4)\n" : "\tSTW\tA4, *B15\n");
}
void Tms6747::pop(const char *reg) {
    if (spillPop(false, reg)) return;
    stackMoved(-8);
    out_ << "\tLDW\t" << (optimize_ > 0 ? "*+B15(4)" : "*B15") << ", " << reg << "\n\tNOP\t4\n";
    out_ << "\tADD\tB15, 8, B15\n";
}

// An expression of the parameters alone - registers, constants, the arithmetic that calls nothing - which
// the early exit below can evaluate before any frame exists.
bool Tms6747::simpleOfParams(const Expr &e, const Function &fn) const {
    if (e.type() == nullptr || e.type()->isFloating() || e.type()->isStructOrUnion() || isWide(e.type())) return false;
    if (const Num *n = dynamic_cast<const Num *>(&e)) return !n->type()->isFloating();
    if (const Var *v = dynamic_cast<const Var *>(&e)) {
        if (!v->isLocal()) return false;
        const std::vector<Param> &ps = fn.params();
        for (std::size_t i = 0; i < ps.size() && i < firstStack_; i++)
            if (ps[i].offset == v->offset()) return !ps[i].type->isFloating() && !ps[i].type->isStructOrUnion() && ps[i].type->size(target_) == 4 && !inPair(ps[i].type);
        return false;
    }
    if (const Unary *u = dynamic_cast<const Unary *>(&e)) return (u->op() == '-' || u->op() == '!' || u->op() == '~' || u->op() == '+') && simpleOfParams(u->operand(), fn);
    if (const Cast *c = dynamic_cast<const Cast *>(&e)) return !c->value().type()->isFloating() && !isWide(c->value().type()) && simpleOfParams(c->value(), fn);
    if (const Binary *b = dynamic_cast<const Binary *>(&e))
        return b->op() != BinOp::Div && b->op() != BinOp::Mod && b->op() != BinOp::LAnd && b->op() != BinOp::LOr &&
               simpleOfParams(b->lhs(), fn) && simpleOfParams(b->rhs(), fn);
    return false;
}
// **A leading `if (c) return t;` of the parameters alone runs before the prologue**: `n < 2 ? n : ...` in a
// recursive function is answered with nothing saved and nothing restored, the frame's memory round trips
// being what the base case cost. The parameters are read where they arrive, A4 copied aside first.
static bool backendSkipped(const char *what) {
    const char *e = std::getenv("CPP11_C6XSKIP");
    return e != nullptr && (std::string(",") + e + ",").find(std::string(",") + what + ",") != std::string::npos;
}
std::string Tms6747::earlyExit(const Function &fn) {
    const Block *blk = dynamic_cast<const Block *>(&fn.body());
    if (optimize_ <= 0 || forSize_ || backendSkipped("early") || fn.isVariadic() || sretSlot_ != 0 || fn.params().size() > 6 || blk == nullptr || blk->body().empty()) return std::string();
    if (fn.returns()->isFloating() || fn.returns()->isStructOrUnion() || isWide(fn.returns()) || inPair(fn.returns())) return std::string();
    const Expr *cond = nullptr, *value = nullptr;
    const Stmt &first = *blk->body()[0];
    if (const Return *r = dynamic_cast<const Return *>(&first)) {
        if (r->hasValue()) if (const Conditional *c = dynamic_cast<const Conditional *>(&r->value())) { cond = &c->cond(); value = &c->thenArm(); }
    } else if (const If *i = dynamic_cast<const If *>(&first)) {
        if (i->elseArm() == nullptr) if (const Return *r = dynamic_cast<const Return *>(&i->thenArm())) if (r->hasValue()) { cond = &i->cond(); value = &r->value(); }
    }
    if (cond == nullptr || !simpleOfParams(*cond, fn) || !simpleOfParams(*value, fn)) return std::string();
    const std::vector<Param> &ps = fn.params();
    for (std::size_t i = 0; i < ps.size(); i++) if (ps[i].type->isFloating() || ps[i].type->isStructOrUnion() || isWide(ps[i].type) || inPair(ps[i].type)) return std::string();
    // Every parameter is copied to A16-A21 first: the walker's scratch registers include A6 and A8, where
    // the third and fifth arrive. The copies come back where the test fails; the unread ones are dropped.
    std::map<int, std::string> saved = regOf_;
    std::map<std::string, std::string> savedGlobals = globalReg_;   // filled by the prologue, which this runs ahead of
    regOf_.clear();
    globalReg_.clear();
    const std::size_t seq = pushSeq_;
    pushSeq_ = 1u << 20;                                   // any push goes to the stack, below B15
    std::ostringstream keep;
    keep.swap(out_);
    const std::string enter = label("enter", nextLabel());
    for (std::size_t i = 0; i < ps.size(); i++) {
        const std::string held = "A" + std::to_string(16 + i);
        regOf_[localBase_ + ps[i].offset] = held;
        out_ << "\tMV\t" << abi_.intRegs[i] << ", " << held << "\n";
    }
    genTruth(*cond);
    out_ << "\tMV\tA4, A1\n\t[!A1]\tB\t" << enter << "\n\tNOP\t5\n";
    value->accept(*this);
    narrowInt(fn.returns());
    out_ << "\tB\tB3\n\tNOP\t5\n";
    defineLabel(enter);
    for (std::size_t i = 0; i < ps.size(); i++) out_ << "\tMV\tA" << 16 + i << ", " << abi_.intRegs[i] << "\n";
    std::string text = out_.str();
    keep.swap(out_);
    pushSeq_ = seq;
    regOf_ = saved;
    globalReg_ = savedGlobals;
    return text;
}

// The spare callee-saved register a push takes: the first free one, an even one whose odd partner is
// free too for a pair. Replayed by planSpills and again live, over the same events, so both agree.
std::string Tms6747::chooseSpill(bool wide) {
    for (std::size_t k = 0; k < spillPool_.size(); k++) {
        const std::string &r = spillPool_[k];
        bool held = false;
        for (std::size_t h = 0; h < spillHeld_.size(); h++) if (spillHeld_[h] == r || (wide && spillHeld_[h] == pairHigh(r))) held = true;
        if (held || (wide && ((r[2] - '0') % 2 != 0 || std::find(spillPool_.begin(), spillPool_.end(), pairHigh(r)) == spillPool_.end()))) continue;
        bool wideHeld = false;             // a pair held over this one's odd partner
        for (std::size_t h = 0; h < spillHeld_.size(); h++) if (!spillHeld_[h].empty() && pairHigh(spillHeld_[h]) == r) wideHeld = true;
        if (wideHeld) continue;
        if (std::find(spillUsed_.begin(), spillUsed_.end(), r) == spillUsed_.end()) spillUsed_.push_back(r);
        if (wide && std::find(spillUsed_.begin(), spillUsed_.end(), pairHigh(r)) == spillUsed_.end()) spillUsed_.push_back(pairHigh(r));
        return r;
    }
    return std::string();
}
// The first walk's pushes and pops replayed, so the registers they will take are saved by the prologue.
void Tms6747::planSpills() {
    spillUsed_.clear();
    spillHeld_.clear();
    std::size_t seq = 0;
    for (std::size_t e = 0; e < pushEvents_.size(); e++) {
        if (pushEvents_[e] < 0) { spillHeld_.pop_back(); continue; }
        const std::size_t s = seq++;
        spillHeld_.push_back(s < pushCrossesCall_.size() && pushCrossesCall_[s] ? chooseSpill(pushEvents_[e] == 2) : std::string());
    }
    spillHeld_.clear();
}
bool Tms6747::spillPush(bool wide) {
    const std::size_t seq = pushSeq_++;
    if (planning_) {
        pushOpen_.push_back(std::make_pair(seq, callCount_));
        pushEvents_.push_back(wide ? 2 : 1);
        if (pushLoop_.size() <= seq) pushLoop_.resize(seq + 1, 0);
        pushLoop_[seq] = loopDepth_;
        if (pushCrossesCall_.size() <= seq) pushCrossesCall_.resize(seq + 1, false);
        return false;
    }
    std::string r;
    if (optimize_ > 0 && seq < pushCrossesCall_.size() && pushCrossesCall_[seq]) r = chooseSpill(wide);
    spillHeld_.push_back(r);
    if (r.empty()) return false;
    out_ << "\tMV\tA4, " << r << "\n";
    if (wide) out_ << "\tMV\tA5, " << pairHigh(r) << "\n";
    return true;
}
bool Tms6747::spillPop(bool wide, const char *reg) {
    if (planning_) {
        if (!pushOpen_.empty()) { pushCrossesCall_[pushOpen_.back().first] = callCount_ != pushOpen_.back().second; pushOpen_.pop_back(); }
        pushEvents_.push_back(-1);
        return false;
    }
    if (spillHeld_.empty()) return false;
    const std::string r = spillHeld_.back();
    spillHeld_.pop_back();
    if (r.empty()) return false;
    out_ << "\tMV\t" << r << ", " << reg << "\n";
    if (wide) out_ << "\tMV\t" << pairHigh(r) << ", " << pairHigh(reg) << "\n";
    return true;
}

// ---- doubles: a register pair, and 8-byte moves through the stack --------
// A double lives in an even:odd pair, its high word in the odd register:
// A5:A4 is the accumulator, A7:A6 the second operand, B5:B4 an argument.
bool Tms6747::isDouble(const Type *t) const {
    return t->isFloating() && t->size(target_) == 8;
}
bool Tms6747::isWide(const Type *t) const {
    return (t->isFloating() || t->isInteger()) && t->size(target_) == 8;
}
std::string Tms6747::pairOf(const char *reg) {
    int n = std::atoi(reg + 1);
    return std::string(1, reg[0]) + std::to_string(n + 1) + ":" + reg;
}
// The value of type t in the accumulator, to and from the stack. A push slot
// is already 8 bytes and B15 stays 8-aligned, which STDW and LDDW need.
void Tms6747::pushValue(const Type *t) {
    if (!isWide(t) && !inPairWide(t)) { push(); return; }
    if (spillPush(true)) return;
    pushDepth_++;
    stackMoved(8);
    out_ << "\tSUB\tB15, 8, B15\n";
    out_ << "\tSTDW\tA5:A4, *B15\n";
}
void Tms6747::popValue(const Type *t, const char *reg) {
    if (!isWide(t) && !inPairWide(t)) { pop(reg); return; }
    if (spillPop(true, reg)) return;
    pushDepth_--;
    stackMoved(-8);
    out_ << "\tLDDW\t*B15, " << pairOf(reg) << "\n\tNOP\t4\n";
    out_ << "\tADD\tB15, 8, B15\n";
}
// The accumulator's value into reg (and its pair for a double).
void Tms6747::moveValue(const Type *t, const char *reg) {
    out_ << "\tMV\tA4, " << reg << "\n";
    if (isWide(t) || inPairWide(t)) out_ << "\tMV\tA5, " << pairOf(reg).substr(0, pairOf(reg).find(':')) << "\n";
}
// A floating constant's bits: one word for a float, two for a double, the
// low word in reg and the high in its pair.
void Tms6747::fpConst(const Type *t, double v, const char *reg) {
    if (isDouble(t)) {
        unsigned long long bits;
        std::memcpy(&bits, &v, sizeof bits);
        movImm(reg, static_cast<long long>(bits & 0xffffffffu));
        std::string hi = pairOf(reg).substr(0, pairOf(reg).find(':'));
        movImm(hi.c_str(), static_cast<long long>(bits >> 32));
    } else {
        float f = static_cast<float>(v);
        unsigned int bits;
        std::memcpy(&bits, &f, sizeof bits);
        movImm(reg, static_cast<long long>(bits));
    }
}

// ---- addresses, loads, stores --------------------------------------------
void Tms6747::genAddr(const Expr &e) {
    VolatileScope volatileScope(*this, e);
    if (const Var *v = dynamic_cast<const Var *>(&e)) {
        if (v->isLocal()) {
            const Type *t = v->type();   // null where the parser typed the object through its Assign alone
            localAddr(v->offset(), "A4", t ? t->size(target_) : 4, t ? t->align(target_) : 4, t != nullptr);
            return;
        }
        // A global, or a function: its address goes through the register the planner gave it, if any.
        if (planning_) globalUses_[v->symbol()] += 2 << (loopDepth_ > 4 ? 12 : 3 * loopDepth_);
        const std::map<std::string, std::string>::const_iterator g = globalReg_.find(v->symbol());
        if (g != globalReg_.end()) out_ << "\tMV\t" << g->second << ", A4\n";
        else movSym("A4", v->symbol());
        return;
    }
    if (const StrLit *s = dynamic_cast<const StrLit *>(&e)) {
        movSym("A4", s->label());
        return;
    }
    if (const Unary *u = dynamic_cast<const Unary *>(&e)) {
        if (u->op() == '*') { u->operand().accept(*this); return; }
    }
    if (const MemberAccess *m = dynamic_cast<const MemberAccess *>(&e)) {
        if (m->isBitField()) {
            std::fprintf(stderr, "codegen: '%s' is a bit-field and has no address\n",
                         m->name().c_str());
            compileFailed();
        }
        genAddr(m->object());
        addOffset(m->offset());
        return;
    }
    // A struct-valued call or conditional: its value already is an address.
    if (const Call *c = dynamic_cast<const Call *>(&e)) {
        if (c->type()->isStructOrUnion()) { c->accept(*this); return; }
    }
    if (const Conditional *q = dynamic_cast<const Conditional *>(&e)) {
        if (q->type()->isStructOrUnion()) { q->accept(*this); return; }
    }
    // **A constructed temporary is a Comma, and it has an address** - so is a
    // virtual call whose result is bound to a reference; the hosts had this.
    if (const Comma *c = dynamic_cast<const Comma *>(&e)) {
        c->left().accept(*this);
        genAddr(c->right());
        return;
    }
    unsupported("this address");
}

void Tms6747::load(const Type *t) { loadFrom(t, "*A4"); }
void Tms6747::loadFrom(const Type *t, const std::string &mem) {
    if (t->isArray() || t->isStructOrUnion()) return;   // the address is the value
    if (isWide(t)) { out_ << "\tLDDW\t" << mem << ", A5:A4\n\tNOP\t4\n"; return; }
    int sz = t->size(target_);
    bool sign = t->isSigned(target_);
    const char *op = sz == 1 ? (sign ? "LDB" : "LDBU")
                   : sz == 2 ? (sign ? "LDH" : "LDHU")
                             : "LDW";
    out_ << "\t" << op << "\t" << mem << ", A4\n\tNOP\t4\n";
}

void Tms6747::store(const Type *t, const std::string &mem) {
    if (isWide(t)) { out_ << "\tSTDW\tA5:A4, " << mem << "\n"; return; }
    int sz = t->size(target_);
    const char *op = sz == 1 ? "STB" : sz == 2 ? "STH" : "STW";
    out_ << "\t" << op << "\tA4, " << mem << "\n";
}

void Tms6747::narrowInt(const Type *t) {
    int sz = t->size(target_);
    bool sign = t->isSigned(target_);
    if (sz == 1)      out_ << (sign ? "\tEXT\tA4, 24, 24, A4\n" : "\tEXTU\tA4, 24, 24, A4\n");
    else if (sz == 2) out_ << (sign ? "\tEXT\tA4, 16, 16, A4\n" : "\tEXTU\tA4, 16, 16, A4\n");
    // 4 bytes and up: the value already fills the 32-bit register.
}

// ---- Walker hooks --------------------------------------------------------
std::string Tms6747::label(const char *kind, int id) const {
    return labelPrefix_ + kind + std::to_string(id);
}
std::string Tms6747::userLabel(const std::string &name) const {
    return "L." + functionName_ + "." + name;
}
void Tms6747::defineLabel(const std::string &l) { out_ << l << ":\n"; }

// -g: the statement's source position as cl6x spells it (measured, 8.2.2: `.dwpsn file "t.c",line 2,column
// 11,is_stmt,isa 0`), so TI's assembler takes the file as it stands and vm6747 and sim6747 stop on the line.
void Tms6747::emitLoc(int file, int line, int column) {
    const std::vector<std::string> &files = lineSource()->files();
    if (file < 1 || static_cast<std::size_t>(file) > files.size()) return;
    out_ << "\t.dwpsn\tfile \"" << files[static_cast<std::size_t>(file) - 1] << "\",line " << line
         << ",column " << column << ",is_stmt,isa 0\n";
}
void Tms6747::jump(const std::string &l) { out_ << "\tB\t" << l << "\n\tNOP\t5\n"; }

// Only A0-A2 and B0-B2 can predicate a branch, so the truth value is moved into
// A1 first.
void Tms6747::branchIfZero(const std::string &l) {
    out_ << "\tMV\tA4, A1\n\t[!A1]\tB\t" << l << "\n\tNOP\t5\n";
}
void Tms6747::branchIfNotZero(const std::string &l) {
    out_ << "\tMV\tA4, A1\n\t[A1]\tB\t" << l << "\n\tNOP\t5\n";
}
void Tms6747::caseBranch(long long v, const std::string &l) {
    movImm("A0", v);
    out_ << "\tCMPEQ\tA0, A4, A1\n";
    if (wideSwitch_) {                       // both halves, A2 the second predicate
        movImm("A0", v >> 32);
        out_ << "\tCMPEQ\tA0, A5, A2\n\tAND\tA1, A2, A1\n";
    }
    out_ << "\t[A1]\tB\t" << l << "\n\tNOP\t5\n";
}

// The pair by a constant: 32 or more moves a word across, less splices the
// two through A3; 0 is nothing. The right shift fills from the sign or 0.
void Tms6747::shiftPairLeft(int count) {
    if (count == 0) return;
    if (count >= 32) {
        if (count > 32) out_ << "\tSHL\tA4, " << (count - 32) << ", A5\n";
        else            out_ << "\tMV\tA4, A5\n";
        out_ << "\tZERO\tA4\n";
        return;
    }
    out_ << "\tSHL\tA5, " << count << ", A5\n\tSHRU\tA4, " << (32 - count)
         << ", A3\n\tOR\tA5, A3, A5\n\tSHL\tA4, " << count << ", A4\n";
}
void Tms6747::shiftPairRight(int count, bool sign) {
    if (count == 0) return;
    const char *shr = sign ? "SHR" : "SHRU";
    if (count >= 32) {
        if (count > 32) out_ << "\t" << shr << "\tA5, " << (count - 32) << ", A4\n";
        else            out_ << "\tMV\tA5, A4\n";
        if (sign) out_ << "\tSHR\tA5, 31, A5\n";
        else      out_ << "\tZERO\tA5\n";
        return;
    }
    out_ << "\tSHRU\tA4, " << count << ", A4\n\tSHL\tA5, " << (32 - count)
         << ", A3\n\tOR\tA4, A3, A4\n\t" << shr << "\tA5, " << count << ", A5\n";
}
// A landing pad: the exception in A4, and in B4 - from the trampoline the
// table names - the parser's index of the handler type that matched, or 0
// for a cleanup; B15 is the throwing call's and goes back to the base.
void Tms6747::landingPad(int pointerSlot, int selectorSlot) {
    localAddr(pointerSlot, "A0");
    out_ << "\tSTW\tA4, *A0\n";
    localAddr(selectorSlot, "A0");
    out_ << "\tSTW\tB4, *A0\n";
    out_ << "\tMV\tA15, B15\n";
    spAdjust(-(saveBytes_ + frame_ + (optimize_ > 0 ? 8 : 0)));    // the call word below the frame, as the prologue keeps it
}

// An upper bound on a function's bytes: four per instruction line, labels and directives none.
static std::size_t codeBytes(const std::string &text) {
    std::size_t n = 0;
    std::istringstream in(text);
    for (std::string line; std::getline(in, line);) {
        std::size_t k = line.find_first_not_of(" \t|");
        if (k == std::string::npos || line[k] == '.' || line[k] == ';' || line.back() == ':') continue;
        n += 4;
    }
    return n;
}

// Past 64 KB a 16-bit scope cannot hold an offset: cl6x's pr2, 32-bit scope, the frame as byte-codes.
static const std::size_t kLongScope = 0xF000;

// **Which of a function's labels have no instruction between them.** A scope written from two such labels has
// the length 0, and in the 32-bit form a descriptor's first word is its length alone - where the 16-bit form
// packs the offset beside it - and a first word of 0 is how the list of descriptors ends (EHABI 9.2, and TI's
// tdeh_pr_common.cpp reads it so, as RTS6x does). Until 1.76 such a scope was written: a `try` is split around
// the regions inside it, a piece of it can be empty, and in a function past kLongScope every handler after
// that piece was then no part of the table - `try { std::stoi("99999999999"); } catch (const
// std::out_of_range &)` ended the program when an earlier `try` of a 64 KB main had an empty first piece.
namespace {
struct CodeLines {
    std::map<std::string, std::size_t> label;      // a label's line
    std::vector<char> code;                        // per line: an instruction
    explicit CodeLines(const std::string &text) {
        std::istringstream in(text);
        for (std::string line; std::getline(in, line);) {
            const std::size_t k = line.find_first_not_of(" 	|");
            const bool isLabel = k != std::string::npos && line.back() == ':';
            if (isLabel) label.insert(std::make_pair(line.substr(k, line.size() - 1 - k), code.size()));
            code.push_back(k != std::string::npos && line[k] != '.' && line[k] != ';' && !isLabel);
        }
    }
    // False where either label is not this text's: a range is left out only when it is known to be empty.
    bool noneBetween(const std::string &begin, const std::string &end) const {
        const std::map<std::string, std::size_t>::const_iterator b = label.find(begin), e = label.find(end);
        if (b == label.end() || e == label.end() || e->second < b->second) return false;
        for (std::size_t i = b->second + 1; i < e->second; i++) if (code[i]) return false;
        return true;
    }
};
}

// The function's exception table in TI's form (lib/src/tdeh_pr_common.cpp):
// the unwind word (pr3's compact one, or pr2's byte-codes past kLongScope),
// then the scope descriptors the personality routine reads in order, and a zero.

// A descriptor: the range's length and its offset in the function (+2, so
// a return address at the range's end is in and one at its start is not),
// the low bits telling a catch from a cleanup; the pad; a catch's type.

// A row's catches come first, one per type in its chain, its cleanup last:
// phase 2 then lands once, on the pad of the barrier phase 1 found, whose
// selector walks the chain of pads the parser built.
void Tms6747::emitExceptionTable(const Function &fn) {
    std::vector<CallSite> rows;
    std::map<std::string, std::size_t> region;
    // **A cleanup region is one scope here, unsplit**: TI's personality scans a frame's scopes in order and
    // goes on after a cleanup from the next one at the address that threw, which pieces split around an
    // inner region would not cover - unless a pad in it jumps to another, whose resume would run it twice.
    for (const CallSite &c : callSites()) {
        const bool pure = c.types.empty() && !c.terminate && !c.handsOver;
        std::map<std::string, std::size_t>::const_iterator at = pure ? region.find(c.pad) : region.end();
        if (at != region.end()) { rows[at->second].end = c.end; continue; }
        if (pure) region[c.pad] = rows.size();
        rows.push_back(c);
    }
    const bool states = fn.isNoexcept() || !fn.exceptionSpec().empty();
    if (rows.empty() && !states) return;
    const std::string table = "__c6xabi_extab$" + fn.symbol();
    std::ostringstream pads;
    std::set<std::string> made;
    // The trampoline for (pad, selector), made once and named by both.
    auto trampoline = [&](const std::string &pad, int selector) {
        std::string l = pad + ".s" + std::to_string(selector);
        if (made.insert(l).second)
            pads << l << ":\n\tMVK\t" << selector << ", B4\n\tB\t" << pad << "\n\tNOP\t5\n";
        return l;
    };
    std::ostringstream t;
    char word[16];
    // The trampolines lie between the body and fnEnd, which the noexcept row's length reaches.
    std::size_t padLines = 0;
    for (const CallSite &c : rows) padLines += 3 * (c.types.size() + 1);
    const bool wide = codeBytes(out_.str()) + 4 * padLines >= kLongScope;
    const char *const scope = wide ? "\t.ulong\t" : "\t.half\t";
    t << "\t.sect\t\"" << ".c6xabi.extab:" << fn.symbol() << "\"\n\t.align\t4\n" << table << ":\n";
    for (unsigned w : wide ? longUnwindWords() : std::vector<unsigned>(1, unwindWord(true))) {
        std::snprintf(word, sizeof word, "0x%08x", w);
        t << "\t.ulong\t" << word << "\n";
    }
    const CodeLines lines(wide ? out_.str() : std::string());
    for (std::size_t i = 0; i < rows.size(); i++) {
        const CallSite &c = rows[i];
        // No return address lies in a range without an instruction, and its length of 0 would end the list.
        if (wide && lines.noneBetween(c.begin, c.end)) continue;
        std::string len = "$EXTAB_SCOPE(" + c.end + ") - $EXTAB_SCOPE(" + c.begin + ")";
        std::string off = "$EXTAB_SCOPE(" + c.begin + ") - $EXTAB_SCOPE(" + symName(fn.symbol()) + ") + 2";
        if (c.terminate) {           // catch anything, and terminate: cl6x's scope over a cleanup pad
            t << scope << len << " + 1\n" << scope << off << "\n\t.ulong\t0\n\t.ulong\t0xfffffffe\n";
            continue;
        }
        for (std::size_t k = 0; k < c.types.size(); k++) {
            int ix = k < c.indices.size() ? c.indices[k] : static_cast<int>(k) + 1;
            t << scope << len << " + 1\n" << scope << off << "\n"
              << "\t.ulong\t$EXTAB_LP(" << trampoline(c.pad, ix) << ")\n"
              << "\t.ulong\t" << (c.types[k].empty() ? std::string("0xffffffff") : "$EXTAB_RTTI(" + c.types[k] + ")") << "\n";
        }
        if (c.cleanup || c.types.empty())
            t << scope << len << "\n" << scope << off << "\n"
              << "\t.ulong\t$EXTAB_LP(" << trampoline(c.pad, 0) << ")\n";
    }
    // A function's exception specification, over the whole of it and last: the types
    // `throw(T...)` allows - none for noexcept - and no pad, so TI's runtime calls
    // __cxa_call_unexpected - cl6x's row, with the offset's low bit set.
    const std::string fnEnd = "L." + fn.symbol() + ".fnend";
    if (states) {
        t << scope << "$EXTAB_SCOPE(" << fnEnd << ") - $EXTAB_SCOPE(" << symName(fn.symbol()) << ")\n" << scope << "3\n"
          << "\t.ulong\t" << fn.exceptionSpec().size() << "\n";
        for (const std::string &type : fn.exceptionSpec()) t << "\t.ulong\t$EXTAB_RTTI(" << type << ")\n";
        t << "\t.symdepend\t\"__cxa_call_unexpected\", \".c6xabi.extab:" << fn.symbol() << "\"\n";
    }
    t << "\t.ulong\t0\n\t.symdepend\t\"__c6xabi_unwind_cpp_pr" << (wide ? 2 : 3) << "\", \".c6xabi.extab:" << fn.symbol() << "\"\n";
    if (wide) needsPr2_ = true;
    out_ << pads.str() << fnEnd << ":\n" << t.str() << sectionLine();
    if (states) needsUnexpected_ = true;
}
// A4 = (value == 0) ? 1 : 0, for the value of type t in the accumulator. A
// floating zero is compared as a number, so -0.0 is zero and NaN is not.
void Tms6747::isZero(const Type *t) {
    if (isDouble(t)) {
        out_ << "\tZERO\tA7:A6\n\tCMPEQDP\tA5:A4, A7:A6, A4\n\tNOP\t1\n";
    } else if (t->isFloating()) {
        out_ << "\tZERO\tA6\n\tCMPEQSP\tA4, A6, A4\n\tNOP\t1\n";
    } else if (isWide(t)) {
        out_ << "\tOR\tA4, A5, A4\n\tCMPEQ\t0, A4, A4\n";
    } else {
        out_ << "\tCMPEQ\t0, A4, A4\n";
    }
}
void Tms6747::genTruth(const Expr &e) {
    VolatileScope volatileScope(*this, e);
    e.accept(*this);
    if (e.type()->kind() == Kind::Bool) return;   // a bool is already 0 or 1
    isZero(e.type());
    out_ << "\tXOR\t1, A4, A4\n";  // A4 = (value != 0) ? 1 : 0
}

// **A ?: of cheap arms is a select** (-O2, 1.88): the condition and both arms evaluated, the then-value kept by the
// expression stack, and `[A1] MV A6, A4` choosing - no branch, so none of its five delay slots. A Q15 FIR's saturation,
// `acc > 32767 ? 32767 : (acc < -32768 ? -32768 : acc)`, was two branches an output sample. What is not cheap keeps the
// walker's branches: an arm with a call, a store, a volatile access or a division is evaluated only when it is taken.
bool Tms6747::cheapValue(const Expr &e, int depth) const {
    if (depth > 8 || touchesVolatile(e)) return false;
    const Type *t = e.type();
    if (t == nullptr || t->isFloating() || t->isStructOrUnion() || t->isArray() || t->isFunction() || t->isVoid() || t->isVolatile() || t->isReference()) return false;
    if (isWide(t) || t->size(target_) > 4) return false;
    if (dynamic_cast<const Num *>(&e)) return true;
    if (dynamic_cast<const Var *>(&e)) return true;
    if (const Cast *c = dynamic_cast<const Cast *>(&e)) return cheapValue(c->value(), depth + 1);
    // -x, +x, ~x, !x; never *p, which `p ? *p : 0` must not read where p is null
    if (const Unary *u = dynamic_cast<const Unary *>(&e)) {
        const Expr *cond = nullptr, *a = nullptr, *b = nullptr;
        if (chosenLvalues(*u, cond, a, b))
            return cheapValue(*cond, depth + 1) && cheapValue(*a, depth + 1) && cheapValue(*b, depth + 1);
        return (u->op() == '-' || u->op() == '+' || u->op() == '~' || u->op() == '!') && cheapValue(u->operand(), depth + 1);
    }
    if (const Binary *b = dynamic_cast<const Binary *>(&e)) {
        switch (b->op()) {
        case BinOp::Add: case BinOp::Sub: case BinOp::BitAnd: case BinOp::BitOr: case BinOp::BitXor:
        case BinOp::Shl: case BinOp::Shr: case BinOp::Eq: case BinOp::Ne: case BinOp::Lt: case BinOp::Le:
        case BinOp::Gt: case BinOp::Ge:
            return cheapValue(b->lhs(), depth + 1) && cheapValue(b->rhs(), depth + 1);
        default:
            return false;
        }
    }
    if (const Conditional *c = dynamic_cast<const Conditional *>(&e))
        return cheapValue(c->cond(), depth + 1) && cheapValue(c->thenArm(), depth + 1) && cheapValue(c->elseArm(), depth + 1);
    return false;
}

void Tms6747::choose(const Expr &cond, const Expr &a, const Expr &b) {
    if (optimize_ < 2 || ::skipped("select") || !cheapValue(cond, 1) || !cheapValue(a, 1) || !cheapValue(b, 1)) {
        Walker::choose(cond, a, b);
        return;
    }
    cond.accept(*this);                           // nonzero is taken, as [A1] reads it
    push();
    a.accept(*this);
    push();
    b.accept(*this);
    pop("A6");
    pop("A1");
    out_ << "\t[A1]\tMV\tA6, A4\n";
}

// ---- expressions ---------------------------------------------------------
void Tms6747::visit(const Num &n) {
    if (n.type()->isFloating()) { fpConst(n.type(), static_cast<double>(n.dvalue()), "A4"); return; }
    movImm("A4", n.value());
    if (isWide(n.type())) movImm("A5", n.value() >> 32);
}
// A local in a register is read from it; any other scalar local where it sits, A15-relative
// (the review's C-B1); an aggregate answers with its address.
void Tms6747::visit(const Var &n) {
    VolatileScope volatileScope(*this, n);
    if (const std::string *r = regFor(n)) { regRead(*r, isWide(n.type())); return; }
    int disp;
    if (!n.type()->isArray() && !n.type()->isStructOrUnion() && frameSlot(n, disp) && frameFits(disp, accessSize(n.type()))) {
        loadFrom(n.type(), frameOperand(disp, accessSize(n.type()), privateSlot(n)));
        return;
    }
    plainAccess_ = regCandidate(n);
    genAddr(n);
    plainAccess_ = false;
    load(n.type());
}

// ---- volatile ----------------------------------------------------------------
// The outermost expression that touches a volatile lvalue: where its text begins, and at its end the marks.
Tms6747::VolatileScope::VolatileScope(Tms6747 &backend, const Node &n) : b(backend) {
    if (!b.fnVolatile_ || b.optimize_ <= 0) return;
    if (b.volatileDepth_ > 0) { b.volatileDepth_++; from = -2; return; }
    if (!touchesVolatile(n)) return;
    from = static_cast<long>(b.out_.tellp());
    b.volatileDepth_ = 1;
}
Tms6747::VolatileScope::~VolatileScope() {
    if (from == -1) return;
    b.volatileDepth_--;
    if (from < 0) return;
    b.out_.str(c6xMarkVolatile(b.out_.str(), static_cast<std::size_t>(from)));
    b.out_.seekp(0, std::ios_base::end);
}

// ---- locals in registers ---------------------------------------------------
bool Tms6747::regCandidate(const Var &v) const {
    if (!v.isLocal() || optimize_ <= 0) return false;
    const Type *t = v.type();   // a target the parser typed through the Assign alone stays in memory
    if (t != nullptr && t->isVolatile()) return false;      // a volatile local is an object in memory, read and written there
    if (t == nullptr || t->isStructOrUnion() || t->isArray() || t->isFunction() || t->isVoid()) return false;
    const int size = t->size(target_);
    return size == 4 || size == 8 || size == 2 || size == 1;
}
// A use is counted on the first walk; the register is answered on the second.
const std::string *Tms6747::regFor(const Var &v) {
    if (!regCandidate(v)) return nullptr;
    if (planning_) { noteUse(localBase_ + v.offset(), v.type()); return nullptr; }
    std::map<int, std::string>::const_iterator it = regOf_.find(localBase_ + v.offset());
    return it == regOf_.end() ? nullptr : &it->second;
}
void Tms6747::noteUse(int key, const Type *t) {
    Slot &s = slots_[key];
    const int size = t->size(target_);
    if (s.size != 0 && s.size != size) s.addressed = true;   // two types on one slot: left in memory
    s.size = size;
    s.wide = size == 8;
    s.uses += 1 << (loopDepth_ > 4 ? 12 : 3 * loopDepth_);
    noteExtent(key, size, t->align(target_));
}
std::string Tms6747::pairHigh(const std::string &r) { return r.substr(0, 1) + std::to_string(std::atoi(r.c_str() + 1) + 1); }
void Tms6747::regRead(const std::string &r, bool wide) {
    out_ << "\tMV\t" << r << ", A4\n";
    if (wide) out_ << "\tMV\t" << pairHigh(r) << ", A5\n";
}
void Tms6747::regWrite(const std::string &r, bool wide) {
    out_ << "\tMV\tA4, " << r << "\n";
    if (wide) out_ << "\tMV\tA5, " << pairHigh(r) << "\n";
}

// The most used locals take the callee-saved registers the function's calls leave alone - the A
// file first, since a copy to the accumulator folds there - a 64-bit one an even:odd pair. B16-B23
// for a leaf measured neutral: cross-file copies do not fold, and the epilogue's load hides the restore.
void Tms6747::planRegisters(const Function &fn) {
    regOf_.clear();
    promoted_.clear();
    if (fn.params().size() + sretShift_ > 6) usesSavedArgRegs_ = usesSavedPairRegs_ = true;
    // A caller fills B10-B13 first: with B3 saved the B pairs sit on 8-aligned words - one STDW, one LDDW -
    // and the A pairs do not; a function with no call fills the A side first, where a copy to A4 folds.
    static const char *const kSaved[] = { "A10", "A11", "A12", "A13", "B10", "B11", "B12", "B13" };
    static const char *const kCaller[] = { "B10", "B11", "B12", "B13", "A10", "A11", "A12", "A13" };
    // A leaf with no loop - no call, no pad - keeps its locals in A16-A23, which nothing saves, and needs no
    // frame; one with a loop keeps the callee-saved set, the pipeliner wanting A16-A23 for the loop's values.
    static const char *const kLeaf[] = { "A16", "A17", "A18", "A19", "A20", "A21", "A22", "A23" };
    leaf_ = !hasCall_ && !hasLoop_ && !fn.hasLandingPads() && !fn.isVariadic();
    std::vector<const char *> kRegs((leaf_ ? kLeaf : hasCall_ ? kCaller : kSaved), (leaf_ ? kLeaf : hasCall_ ? kCaller : kSaved) + 8);
    // A function with a loop and no call keeps eight locals more at -O2, in B16-B23: nothing it calls can clobber them,
    // and nothing saves them for its caller, which owns none of them. An FFT's fifteen - the pointers, the counts, the
    // twiddles and the butterfly's sums - were half in the frame, reloaded every turn, and len/2 made again each turn.
    static const char *const kMore[] = { "B16", "B17", "B18", "B19", "B20", "B21", "B22", "B23" };
    const bool more = optimize_ >= 2 && !leaf_ && !hasCall_ && !fn.hasLandingPads() && !fn.isVariadic();
    if (more) kRegs.insert(kRegs.end(), kMore, kMore + 8);
    std::map<std::string, bool> free;
    for (std::size_t k = 0; k < kRegs.size(); k++) {
        const char *r = kRegs[k];
        const bool even = (r[2] - '0') % 2 == 0;
        free[r] = leaf_ || (k >= 8) || (even ? !usesSavedArgRegs_ : !usesSavedPairRegs_);
    }
    // The pushes that cross a call, by how many are held at once: each level a slot weighted as a local
    // would be, wide where any pair is pushed at it, competing with the locals for the registers.
    std::vector<Slot> demand;
    {
        std::vector<bool> heldCross;
        std::size_t seq = 0, level = 0;
        for (std::size_t e = 0; e < pushEvents_.size(); e++) {
            if (pushEvents_[e] < 0) { if (heldCross.back()) level--; heldCross.pop_back(); continue; }
            const bool c = seq < pushCrossesCall_.size() && pushCrossesCall_[seq];
            if (c) {
                if (demand.size() <= level) demand.push_back(Slot());
                demand[level].uses += 2 << (pushLoop_[seq] > 4 ? 12 : 3 * pushLoop_[seq]);
                if (pushEvents_[e] == 2) demand[level].wide = true;
                level++;
            }
            heldCross.push_back(c);
            seq++;
        }
    }
    // A global's address formed twice or more is a candidate too - MVKL/MVKH per use against one pair in the prologue and a copy the scheduler folds into the access - weighted at two words a use, above.
    // At -O1 only: -O2's loop passes hoist the pair themselves, and a callee-saved register taken here is one the pipeliner cannot rename into - matmul's inner loop lost its schedule, 158 k to 352 k cycles.
    std::vector<std::string> globals;
    if (optimize_ == 1)
        for (std::map<std::string, int>::const_iterator it = globalUses_.begin(); it != globalUses_.end(); ++it)
            if (it->second >= 4) globals.push_back(it->first);
    std::vector<std::pair<int, int> > order;   // (-uses, key): a slot's offset, -1 - level for a push, -1000 - i for a global
    for (std::map<int, Slot>::const_iterator it = slots_.begin(); it != slots_.end(); ++it)
        if (!it->second.addressed && it->second.uses >= 2) order.push_back(std::make_pair(-it->second.uses, it->first));
    for (std::size_t d = 0; d < demand.size(); d++) order.push_back(std::make_pair(-demand[d].uses, -1 - static_cast<int>(d)));
    for (std::size_t g = 0; g < globals.size(); g++) order.push_back(std::make_pair(-globalUses_[globals[g]], -1000 - static_cast<int>(g)));
    std::sort(order.begin(), order.end());
    spillPool_.clear();
    globalReg_.clear();
    const Slot narrow;
    for (std::size_t k = 0; k < order.size(); k++) {
        const bool globalSlot = order[k].second <= -1000, pushSlot = !globalSlot && order[k].second < 0;
        const Slot &s = globalSlot ? narrow : pushSlot ? demand[static_cast<std::size_t>(-1 - order[k].second)] : slots_[order[k].second];
        for (std::size_t q = 0; q < kRegs.size(); q++) {
            const char *r = kRegs[q];
            if (!free[r]) continue;
            const std::string hi = pairHigh(r);
            if (s.wide && ((r[2] - '0') % 2 != 0 || !free[hi])) continue;
            free[r] = false;
            if (pushSlot) { spillPool_.push_back(r); if (s.wide) { free[hi] = false; spillPool_.push_back(hi); } break; }
            promoted_.push_back(r);
            if (s.wide) { free[hi] = false; promoted_.push_back(hi); }
            if (globalSlot) globalReg_[globals[static_cast<std::size_t>(-1000 - order[k].second)]] = r;
            else regOf_[order[k].second] = r;
            break;
        }
    }
    std::sort(spillPool_.begin(), spillPool_.end());
    planSpills();
}

void Tms6747::visit(const While &n) { hasLoop_ = true; loopDepth_++; Walker::visit(n); loopDepth_--; }
void Tms6747::visit(const For &n) { hasLoop_ = true; loopDepth_++; Walker::visit(n); loopDepth_--; }
void Tms6747::visit(const DoWhile &n) { hasLoop_ = true; loopDepth_++; Walker::visit(n); loopDepth_--; }

// ---- bit-fields ----------------------------------------------------------
// A bit-field is width bits from bitOffset in the unit at the member's offset:
// read by EXT/EXTU in one instruction; written by CLR, EXTU + SHL, OR, store.
void Tms6747::bitFieldUnitAddr(const MemberAccess &m) {
    genAddr(m.object());
    addOffset(m.offset());
}
void Tms6747::bitFieldExtract(const MemberAccess &m) {    // unit in A4 -> field
    // A 64-bit unit is the pair A5:A4: the field goes to the top and back.
    if (isWide(m.type())) {
        shiftPairLeft(64 - m.bitOffset() - m.width());
        shiftPairRight(64 - m.width(), m.type()->isSigned(target_));
        return;
    }
    int left = 32 - m.bitOffset() - m.width();
    int right = 32 - m.width();
    out_ << (m.type()->isSigned(target_) ? "\tEXT\tA4, " : "\tEXTU\tA4, ")
         << left << ", " << right << ", A4\n";
}
void Tms6747::bitFieldInsert(const MemberAccess &m) {     // value A4 -> *A6
    int low = m.bitOffset(), high = m.bitOffset() + m.width() - 1;
    if (isWide(m.type())) {
        // The value A5:A4 is masked to its width and moved into place while
        // it is still the pair, then held in A9:A8 (no call intervenes) as
        // the unit is loaded, cleared a half at a time, and merged.
        shiftPairLeft(64 - m.width());
        shiftPairRight(64 - m.width() - low, false);
        out_ << "\tMV\tA4, A8\n\tMV\tA5, A9\n\tMV\tA6, A4\n";
        load(m.type());
        if (low <= 31) out_ << "\tCLR\tA4, " << low << ", " << (high < 31 ? high : 31) << ", A4\n";
        if (high >= 32) out_ << "\tCLR\tA5, " << (low > 32 ? low - 32 : 0) << ", " << (high - 32) << ", A5\n";
        out_ << "\tOR\tA4, A8, A4\n\tOR\tA5, A9, A5\n";
        store(m.type(), "*A6");
        bitFieldExtract(m);
        return;
    }
    out_ << "\tMV\tA4, A3\n";                               // A3 = the value
    out_ << "\tMV\tA6, A4\n";
    load(m.type());                                          // A4 = the unit
    out_ << "\tCLR\tA4, " << low << ", " << high << ", A4\n";
    out_ << "\tEXTU\tA3, " << (32 - m.width()) << ", " << (32 - m.width())
         << ", A3\n";                                       // the low width bits
    if (low != 0) out_ << "\tSHL\tA3, " << low << ", A3\n";
    out_ << "\tOR\tA4, A3, A4\n";
    store(m.type(), "*A6");
    bitFieldExtract(m);                     // the expression's value: the field
}

void Tms6747::visit(const Assign &n) {
    VolatileScope volatileScope(*this, n);
    const MemberAccess *bf = dynamic_cast<const MemberAccess *>(&n.target());
    if (bf != nullptr && !bf->isBitField()) bf = nullptr;

    n.value().accept(*this);        // A4 = value (a struct's is its address), and stays it: the result
    // A local in a register takes the value as a sub-word store and load would leave it: extended.
    const Var *target = bf == nullptr ? dynamic_cast<const Var *>(&n.target()) : nullptr;
    if (target != nullptr && regCandidate(*target))
        if (const std::string *r = regFor(*target)) { narrowInt(n.type()); regWrite(*r, isWide(n.type())); return; }
    // Any other scalar in the frame is stored where it sits, A15-relative.
    int disp;
    if (bf == nullptr && !n.type()->isStructOrUnion() && frameSlot(n.target(), disp) && frameFits(disp, accessSize(n.type()))) {
        store(n.type(), frameOperand(disp, accessSize(n.type()), privateSlot(n.target())));
        return;
    }
    // A double or a 64-bit value is saved whole: the address may call a helper, and TI's clobber A5.
    if (target != nullptr && regCandidate(*target)) {
        pushValue(n.type());
        plainAccess_ = true;
        genAddr(n.target());
        plainAccess_ = false;
        out_ << "\tMV\tA4, A6\n";
        popValue(n.type(), "A4");
        store(n.type(), "*A6");
        return;
    }
    pushValue(n.type());            // save the value, both words of a double
    if (bf) bitFieldUnitAddr(*bf);  // A4 = the unit's address
    else    genAddr(n.target());    // A4 = address
    out_ << "\tMV\tA4, A6\n";        // A6 = address
    popValue(n.type(), "A4");        // A4 (and A5) = value again
    if (bf) { bitFieldInsert(*bf); return; }
    if (n.type()->isStructOrUnion()) {
        copyBlock(n.type()->size(target_), "A4", "A6", n.type()->align(target_), n.type()->align(target_) >= 8);
        out_ << "\tMV\tA6, A4\n";    // the result: the target, by address
        return;
    }
    store(n.type(), "*A6");           // *A6 = A4 ; A4 stays the value (the result)
}

void Tms6747::visit(const Unary &n) {
    VolatileScope volatileScope(*this, n);
    switch (n.op()) {
    case '+': n.operand().accept(*this); return;
    case '-':
        n.operand().accept(*this);
        if (n.type()->isFloating()) {
            // Flip the sign bit, which is right for -0.0 and NaN where 0 - x
            // would not be. The bit is in the high word of a double.
            movImm("A0", 0x80000000LL);
            out_ << "\tXOR\t" << (isDouble(n.type()) ? "A5, A0, A5" : "A4, A0, A4") << "\n";
            return;
        }
        if (isWide(n.type())) {
            // -x = ~x + 1: the low word negates, the high word inverts and
            // takes the carry, which is there exactly when the low word was 0.
            out_ << "\tCMPEQ\t0, A4, A0\n\tNEG\tA4, A4\n\tNOT\tA5, A5\n\tADD\tA5, A0, A5\n";
            return;
        }
        out_ << "\tNEG\tA4, A4\n";
        return;
    case '~':
        n.operand().accept(*this);
        out_ << "\tNOT\tA4, A4\n";
        if (isWide(n.type())) out_ << "\tNOT\tA5, A5\n";
        return;
    case '!':
        n.operand().accept(*this);
        isZero(n.operand().type());
        return;
    case '&': genAddr(n.operand()); return;
    case '*':
        if (readChosen(n)) return;
        n.operand().accept(*this);
        load(n.type());
        return;
    default:  unsupported("this unary operator");
    }
}

// A right operand that is a small constant goes into the instruction (the review's B4): the
// scst5 forms of ADD, AND, OR, XOR and the compares (constant first, so a compare turns about),
// SUB's and a shift's ucst5, and ADDK's 16 bits for any other add or subtract.
bool Tms6747::immediateBinary(const Binary &n) {
    const Num *c = dynamic_cast<const Num *>(&n.rhs());
    if (c == nullptr) return false;
    const long long k = c->value();
    const bool sign = n.lhs().type()->isSigned(target_), small = k >= -16 && k <= 15, ucst = k >= 0 && k <= 31;
    const bool wide16 = k >= -32768 && k <= 32767;
    std::string code;
    switch (n.op()) {
    case BinOp::Add:
        if (small) code = "\tADD\t" + std::to_string(k) + ", A4, A4\n";
        else if (wide16) code = "\tADDK\t" + std::to_string(k) + ", A4\n";
        break;
    case BinOp::Sub:
        if (ucst) code = "\tSUB\tA4, " + std::to_string(k) + ", A4\n";
        else if (-k >= -32768 && -k <= 32767) code = "\tADDK\t" + std::to_string(-k) + ", A4\n";
        break;
    case BinOp::BitAnd: case BinOp::BitOr: case BinOp::BitXor:
        if (small) code = std::string(n.op() == BinOp::BitAnd ? "\tAND\t" : n.op() == BinOp::BitOr ? "\tOR\t" : "\tXOR\t") + std::to_string(k) + ", A4, A4\n";
        break;
    case BinOp::Shl: case BinOp::Shr:
        if (ucst) code = std::string(n.op() == BinOp::Shl ? "\tSHL" : sign ? "\tSHR" : "\tSHRU") + "\tA4, " + std::to_string(k) + ", A4\n";
        break;
    case BinOp::Eq: case BinOp::Ne: case BinOp::Lt: case BinOp::Gt: case BinOp::Le: case BinOp::Ge: {
        // CMPEQ and the signed compares take scst5; CMPGTU and CMPLTU take ucst4 - 0 to 15, not 31.
        const bool equality = n.op() == BinOp::Eq || n.op() == BinOp::Ne;
        if (equality || sign ? !small : !(k >= 0 && k <= 15)) break;
        // x < k is k > x, x > k is k < x; <= and >= are their opposites negated.
        const bool lt = n.op() == BinOp::Lt || n.op() == BinOp::Ge, gt = n.op() == BinOp::Gt || n.op() == BinOp::Le;
        const char *cmp = lt ? (sign ? "CMPGT" : "CMPGTU") : gt ? (sign ? "CMPLT" : "CMPLTU") : "CMPEQ";
        code = std::string("\t") + cmp + "\t" + std::to_string(k) + ", A4, A4\n";
        if (n.op() == BinOp::Ne || n.op() == BinOp::Le || n.op() == BinOp::Ge) code += "\tXOR\t1, A4, A4\n";
        n.lhs().accept(*this);
        out_ << code;
        return true;
    }
    default: break;
    }
    if (code.empty()) return false;
    n.lhs().accept(*this);
    out_ << code;
    narrowInt(n.type());
    return true;
}

static bool low32(const Expr &e, const Target &t, unsigned &v);

void Tms6747::visit(const Binary &n) {
    VolatileScope volatileScope(*this, n);
    if (n.op() == BinOp::LAnd || n.op() == BinOp::LOr) {
        int id = nextLabel();
        std::string sc = label("shortcut", id);
        bool isAnd = n.op() == BinOp::LAnd;
        genTruth(n.lhs());
        out_ << "\tMV\tA4, A1\n\t[" << (isAnd ? "!" : "") << "A1]\tB\t" << sc
             << "\n\tNOP\t5\n";
        genTruth(n.rhs());
        defineLabel(sc);
        return;
    }

    const Type *ot = n.lhs().type();        // the operands' common type
    // A multiply by 1 or a power of two - the parser's index scaling - is nothing or a shift.
    if (n.op() == BinOp::Mul && !ot->isFloating() && !isWide(ot)) {
        const Num *k = dynamic_cast<const Num *>(&n.rhs());
        long long v = k ? k->value() : 0;
        if (k && v > 0 && (v & (v - 1)) == 0) {
            n.lhs().accept(*this);
            int sh = 0;
            while ((1LL << sh) < v) sh++;
            if (sh) out_ << "\tSHL\tA4, " << sh << ", A4\n";
            narrowInt(n.type());
            return;
        }
    }
    long long divisor;
    if (constDivisor(n, divisor)) {
        n.lhs().accept(*this);
        divideByConstant(n.op() == BinOp::Div, ot->isSigned(target_), divisor);
        narrowInt(n.type());
        return;
    }
    if (optimize_ > 0 && !ot->isFloating() && !isWide(ot) && immediateBinary(n)) return;
    // A 64-bit shift by a constant is the pair moved or spliced in place, not wideBinary's branch on the count.
    unsigned count;
    if (optimize_ > 0 && isWide(ot) && (n.op() == BinOp::Shl || n.op() == BinOp::Shr) && low32(n.rhs(), target_, count)) {
        n.lhs().accept(*this);      // A5:A4 = lhs
        if (n.op() == BinOp::Shl) shiftPairLeft(static_cast<int>(count & 63));
        else shiftPairRight(static_cast<int>(count & 63), ot->isSigned(target_));
        return;
    }
    n.lhs().accept(*this);          // A4 = lhs
    pushValue(ot);
    n.rhs().accept(*this);          // A4 = rhs
    moveValue(ot, "A6");             // A6 = rhs
    popValue(ot, "A4");              // A4 = lhs   (now A4=lhs, A6=rhs)

    if (ot->isFloating()) { fpBinary(n, isDouble(ot)); return; }
    if (isWide(ot)) { wideBinary(n); return; }

    bool sign = ot->isSigned(target_);
    switch (n.op()) {
    case BinOp::Add:    out_ << "\tADD\tA4, A6, A4\n";  narrowInt(n.type()); return;
    case BinOp::Sub:    out_ << "\tSUB\tA4, A6, A4\n";  narrowInt(n.type()); return;
    case BinOp::Mul:    out_ << "\tMPY32\tA4, A6, A4\n\tNOP\t3\n"; narrowInt(n.type()); return;
    case BinOp::BitAnd: out_ << "\tAND\tA4, A6, A4\n";  narrowInt(n.type()); return;
    case BinOp::BitOr:  out_ << "\tOR\tA4, A6, A4\n";   narrowInt(n.type()); return;
    case BinOp::BitXor: out_ << "\tXOR\tA4, A6, A4\n";  narrowInt(n.type()); return;
    case BinOp::Shl:    out_ << "\tSHL\tA4, A6, A4\n";  narrowInt(n.type()); return;
    case BinOp::Shr:
        out_ << (sign ? "\tSHR\tA4, A6, A4\n" : "\tSHRU\tA4, A6, A4\n");
        narrowInt(n.type());
        return;
    case BinOp::Div: case BinOp::Mod: {
        // No divide instruction: the EABI's helper takes A4 and B4 and
        // returns in A4, called like any function - an area opened, B3 set -
        // so nothing it may clobber is assumed to survive.
        const char *helper = n.op() == BinOp::Div ? (sign ? "__c6xabi_divi" : "__c6xabi_divu")
                                                  : (sign ? "__c6xabi_remi" : "__c6xabi_remu");
        openArea(8);
        out_ << "\tMV\tA6, B4\n";
        call(helper);
        closeArea();
        narrowInt(n.type());
        return;
    }
    case BinOp::Eq: out_ << "\tCMPEQ\tA4, A6, A4\n"; return;
    case BinOp::Ne: out_ << "\tCMPEQ\tA4, A6, A4\n\tXOR\t1, A4, A4\n"; return;
    case BinOp::Lt: out_ << (sign ? "\tCMPLT\tA4, A6, A4\n" : "\tCMPLTU\tA4, A6, A4\n"); return;
    case BinOp::Gt: out_ << (sign ? "\tCMPGT\tA4, A6, A4\n" : "\tCMPGTU\tA4, A6, A4\n"); return;
    case BinOp::Le: // !(lhs > rhs)
        out_ << (sign ? "\tCMPGT\tA4, A6, A4\n" : "\tCMPGTU\tA4, A6, A4\n") << "\tXOR\t1, A4, A4\n";
        return;
    case BinOp::Ge: // !(lhs < rhs)
        out_ << (sign ? "\tCMPLT\tA4, A6, A4\n" : "\tCMPLTU\tA4, A6, A4\n") << "\tXOR\t1, A4, A4\n";
        return;
    default: unsupported("this binary operator");
    }
}

// An integer constant's low 32 bits: a literal, and +, -, ~ and the casts to integers of 4 bytes or
// more over one, which all commute with truncation; anything else, or a narrower cast, is not one.
static bool low32(const Expr &e, const Target &t, unsigned &v) {
    const Type *ty = e.type();
    if (ty == nullptr || !ty->isInteger() || ty->isBool()) return false;
    if (const Num *k = dynamic_cast<const Num *>(&e)) { v = static_cast<unsigned>(k->value()); return true; }
    if (const Cast *c = dynamic_cast<const Cast *>(&e)) return ty->size(t) >= 4 && low32(c->value(), t, v);
    if (const Unary *u = dynamic_cast<const Unary *>(&e)) {
        if (!low32(u->operand(), t, v)) return false;
        if (u->op() == '-') v = 0u - v;
        else if (u->op() == '~') v = ~v;
        else if (u->op() != '+') return false;
        return true;
    }
    const Binary *b = dynamic_cast<const Binary *>(&e);
    unsigned l, r;
    if (b == nullptr || (b->op() != BinOp::Add && b->op() != BinOp::Sub)) return false;
    if (!low32(b->lhs(), t, l) || !low32(b->rhs(), t, r)) return false;
    v = b->op() == BinOp::Add ? l + r : l - r;
    return true;
}

// A 32-bit `/` or `%` whose divisor is a constant other than 0, at -O1 and up, as a value of the
// operands' type. 0 stays the helper's, as at -O0.
bool Tms6747::constDivisor(const Binary &n, long long &d) const {
    const Type *ot = n.lhs().type();
    if (optimize_ <= 0 || (n.op() != BinOp::Div && n.op() != BinOp::Mod)) return false;
    if (!ot->isInteger() || ot->size(target_) != 4) return false;
    unsigned u;
    if (!low32(n.rhs(), target_, u)) return false;
    d = ot->isSigned(target_) ? static_cast<long long>(static_cast<int>(u)) : static_cast<long long>(u);
    // -Os keeps the helper call for anything but a power of two - nine words of magic multiply against three, cl6x -ms3's trade too - in a function that calls anyway: in one that does not, the call would cost the frame, B3 and the callee-saved set.
    const unsigned long long a = d < 0 ? 0ull - static_cast<unsigned long long>(d) : static_cast<unsigned long long>(d);
    if (forSize_ && planHasCall_ && !planning_ && (a & (a - 1)) != 0) return false;
    return d != 0;
}

// Division by a constant as Hacker's Delight has it (chapter 10): a power of two a shift, with the
// signed bias; otherwise the high word of MPY32U or MPY32SU by the magic number and a shift, and a
// remainder n - q*d. The dividend is in A4; A0, A1, A3 and A6 are scratch, as elsewhere here.
void Tms6747::divideByConstant(bool quotient, bool sign, long long d) {
    unsigned a = sign ? (d < 0 ? 0u - static_cast<unsigned>(d) : static_cast<unsigned>(d))
                      : static_cast<unsigned>(d);
    bool negate = sign && d < 0;
    if (a == 1) {                           // n / -1 wraps INT_MIN to itself, as NEG does
        if (!quotient) out_ << "\tMVK\t0, A4\n";
        else if (negate) out_ << "\tNEG\tA4, A4\n";
        return;
    }
    int k = 0;
    while (k < 32 && (1ULL << k) < a) k++;
    if ((1ULL << k) == a) {
        if (!sign) {
            if (quotient) out_ << "\tSHRU\tA4, " << k << ", A4\n";
            else out_ << "\tEXTU\tA4, " << (32 - k) << ", " << (32 - k) << ", A4\n";
            return;
        }
        // Round toward zero: a negative n is biased by 2^k - 1 before the shift.
        if (k == 1) out_ << "\tSHRU\tA4, 31, A0\n";
        else out_ << "\tSHR\tA4, 31, A0\n\tSHRU\tA0, " << (32 - k) << ", A0\n";
        out_ << "\tADD\tA4, A0, A0\n";
        if (quotient) {
            out_ << "\tSHR\tA0, " << k << ", A4\n";
            if (negate) out_ << "\tNEG\tA4, A4\n";
        } else {
            out_ << "\tCLR\tA0, 0, " << (k - 1) << ", A0\n\tSUB\tA4, A0, A4\n";
        }
        return;
    }
    unsigned long long M;
    int s;
    if (!sign && a >= 0x80000000u) {        // the quotient is 0 or 1
        movImm("A6", a);
        out_ << "\tCMPLTU\tA4, A6, A3\n\tXOR\t1, A3, A3\n";
    } else if (!sign) {
        bool add;
        opt::unsignedMagicAdd(a, M, s, add);
        movImm("A6", static_cast<long long>(M));
        out_ << "\tMPY32U\tA4, A6, A1:A0\n\tNOP\t3\n";
        if (!add) {
            out_ << (s ? "\tSHRU\tA1, " + std::to_string(s) + ", A3\n" : std::string("\tMV\tA1, A3\n"));
        } else {
            out_ << "\tSUB\tA4, A1, A3\n\tSHRU\tA3, 1, A3\n\tADD\tA3, A1, A3\n";
            if (s > 1) out_ << "\tSHRU\tA3, " << (s - 1) << ", A3\n";
        }
    } else {
        opt::signedMagic(a, M, s);
        movImm("A6", static_cast<long long>(M));
        out_ << "\tMPY32SU\tA4, A6, A1:A0\n\tNOP\t3\n";   // n signed, M unsigned: the high word
        out_ << (s ? "\tSHR\tA1, " + std::to_string(s) + ", A3\n" : std::string("\tMV\tA1, A3\n"));
        out_ << "\tSHRU\tA4, 31, A0\n\tADD\tA3, A0, A3\n";   // plus one where n is negative
        if (negate) out_ << "\tNEG\tA3, A3\n";
    }
    if (quotient) { out_ << "\tMV\tA3, A4\n"; return; }
    movImm("A6", d);
    out_ << "\tMPY32\tA3, A6, A3\n\tNOP\t3\n\tSUB\tA4, A3, A4\n";
}

// The C674x's own SP/DP instructions, each with its delay slots as NOPs
// (TMS6747.md has the counts); division through the EABI helpers. <= and >=
// are two compares ORed, which keeps NaN unordered where !(a > b) would not.
void Tms6747::fpBinary(const Binary &n, bool dp) {
    const char *l = dp ? "A5:A4" : "A4", *r = dp ? "A7:A6" : "A6";
    const char *sfx = dp ? "DP" : "SP";
    auto op3 = [&](const char *mnem, int slots) {
        out_ << "\t" << mnem << sfx << "\t" << l << ", " << r << ", " << l
             << "\n\tNOP\t" << slots << "\n";
    };
    auto cmp = [&](const char *mnem, const char *dst) {
        out_ << "\t" << mnem << sfx << "\t" << l << ", " << r << ", " << dst
             << "\n\tNOP\t1\n";
    };
    switch (n.op()) {
    case BinOp::Add: op3("ADD", dp ? 6 : 3); return;
    case BinOp::Sub: op3("SUB", dp ? 6 : 3); return;
    case BinOp::Mul: op3("MPY", dp ? 9 : 3); return;
    case BinOp::Div:
        openArea(8);
        out_ << "\tMV\tA6, B4\n";
        if (dp) out_ << "\tMV\tA7, B5\n";
        call(dp ? "__c6xabi_divd" : "__c6xabi_divf");
        closeArea();
        return;
    case BinOp::Eq: cmp("CMPEQ", "A4"); return;
    case BinOp::Ne: cmp("CMPEQ", "A4"); out_ << "\tXOR\t1, A4, A4\n"; return;
    case BinOp::Lt: cmp("CMPLT", "A4"); return;
    case BinOp::Gt: cmp("CMPGT", "A4"); return;
    case BinOp::Le: cmp("CMPLT", "A0"); cmp("CMPEQ", "A4"); out_ << "\tOR\tA0, A4, A4\n"; return;
    case BinOp::Ge: cmp("CMPGT", "A0"); cmp("CMPEQ", "A4"); out_ << "\tOR\tA0, A4, A4\n"; return;
    default: unsupported("this floating-point operator");
    }
}

// 64-bit integers in A5:A4 and A7:A6 with 32-bit instructions: carry by
// CMPLTU of the low words, MPY32U plus the cross products, division by the
// EABI's helpers, compares on the high word falling to the low on a tie.
void Tms6747::wideBinary(const Binary &n) {
    bool sign = n.lhs().type()->isSigned(target_);
    switch (n.op()) {
    case BinOp::Add:
        out_ << "\tADD\tA4, A6, A4\n\tCMPLTU\tA4, A6, A0\n";   // carry: sum < addend
        out_ << "\tADD\tA5, A7, A5\n\tADD\tA5, A0, A5\n";
        return;
    case BinOp::Sub:
        out_ << "\tCMPLTU\tA4, A6, A0\n\tSUB\tA4, A6, A4\n";   // borrow: lhs < rhs
        out_ << "\tSUB\tA5, A7, A5\n\tSUB\tA5, A0, A5\n";
        return;
    case BinOp::Mul:
        out_ << "\tMPY32U\tA4, A6, A1:A0\n\tNOP\t3\n";       // the full low product
        out_ << "\tMPY32\tA4, A7, A3\n\tNOP\t3\n\tADD\tA1, A3, A1\n";
        out_ << "\tMPY32\tA5, A6, A3\n\tNOP\t3\n\tADD\tA1, A3, A1\n";
        out_ << "\tMV\tA0, A4\n\tMV\tA1, A5\n";
        return;
    case BinOp::Div: case BinOp::Mod: {
        const char *helper = n.op() == BinOp::Div ? (sign ? "__c6xabi_divlli" : "__c6xabi_divull")
                                                  : (sign ? "__c6xabi_remlli" : "__c6xabi_remull");
        openArea(8);
        out_ << "\tMV\tA6, B4\n\tMV\tA7, B5\n";
        call(helper);
        closeArea();
        return;
    }
    case BinOp::BitAnd: out_ << "\tAND\tA4, A6, A4\n\tAND\tA5, A7, A5\n"; return;
    case BinOp::BitOr:  out_ << "\tOR\tA4, A6, A4\n\tOR\tA5, A7, A5\n";   return;
    case BinOp::BitXor: out_ << "\tXOR\tA4, A6, A4\n\tXOR\tA5, A7, A5\n"; return;
    case BinOp::Eq:
        out_ << "\tCMPEQ\tA4, A6, A0\n\tCMPEQ\tA5, A7, A4\n\tAND\tA0, A4, A4\n";
        return;
    case BinOp::Ne:
        out_ << "\tCMPEQ\tA4, A6, A0\n\tCMPEQ\tA5, A7, A4\n\tAND\tA0, A4, A4\n\tXOR\t1, A4, A4\n";
        return;
    case BinOp::Lt: case BinOp::Ge: {
        // lhs < rhs: high < high, or high == high and low <u low.
        out_ << (sign ? "\tCMPLT\tA5, A7, A0\n" : "\tCMPLTU\tA5, A7, A0\n");
        out_ << "\tCMPEQ\tA5, A7, A3\n\tCMPLTU\tA4, A6, A4\n\tAND\tA3, A4, A4\n\tOR\tA0, A4, A4\n";
        if (n.op() == BinOp::Ge) out_ << "\tXOR\t1, A4, A4\n";
        return;
    }
    case BinOp::Gt: case BinOp::Le: {
        out_ << (sign ? "\tCMPGT\tA5, A7, A0\n" : "\tCMPGTU\tA5, A7, A0\n");
        out_ << "\tCMPEQ\tA5, A7, A3\n\tCMPGTU\tA4, A6, A4\n\tAND\tA3, A4, A4\n\tOR\tA0, A4, A4\n";
        if (n.op() == BinOp::Le) out_ << "\tXOR\t1, A4, A4\n";
        return;
    }
    case BinOp::Shl: case BinOp::Shr: {
        // The count is in A6. A shift by 32 or more of a single word gives 0
        // (or the sign), which is what makes the splice right at a count of 0.
        int id = nextLabel();
        std::string big = label("wide", id), done = label("widend", id);
        bool left = n.op() == BinOp::Shl;
        const char *shr = sign ? "SHR" : "SHRU";
        out_ << "\tEXTU\tA6, 26, 26, A6\n";                       // count & 63: AND takes no 6-bit constant
        movImm("A0", 32);
        out_ << "\tCMPLTU\tA6, A0, A1\n\t[!A1]\tB\t" << big << "\n\tNOP\t5\n";
        out_ << "\tSUB\tA0, A6, A0\n";                           // 32 - count
        if (left) {
            out_ << "\tSHL\tA5, A6, A5\n\tSHRU\tA4, A0, A3\n\tOR\tA5, A3, A5\n";
            out_ << "\tSHL\tA4, A6, A4\n";
        } else {
            out_ << "\t" << shr << "\tA5, A6, A3\n\tSHRU\tA4, A6, A4\n\tSHL\tA5, A0, A5\n";
            out_ << "\tOR\tA4, A5, A4\n\tMV\tA3, A5\n";
        }
        jump(done);
        defineLabel(big);
        out_ << "\tSUB\tA6, A0, A0\n";                           // count - 32: A0 is still 32 here
        if (left) out_ << "\tSHL\tA4, A0, A5\n\tZERO\tA4\n";
        else if (sign) out_ << "\tSHR\tA5, A0, A4\n\tSHR\tA5, 31, A5\n";
        else out_ << "\tSHRU\tA5, A0, A4\n\tZERO\tA5\n";
        defineLabel(done);
        return;
    }
    default: unsupported("this 64-bit operator");
    }
}

void Tms6747::visit(const Postfix &n) {
    VolatileScope volatileScope(*this, n);
    const Type *t = n.type();
    // The old value in A4 (A5:A4) to the new one in the same place, by the step.
    auto stepValue = [&]() {
        int step = n.step();
        if (t->isFloating()) {
            bool dp = isDouble(t);
            fpConst(t, static_cast<double>(step), "A6");   // the step, as a number
            out_ << (n.increment() ? "\tADD" : "\tSUB") << (dp ? "DP\tA5:A4, A7:A6, A5:A4" : "SP\tA4, A6, A4")
                 << "\n\tNOP\t" << (dp ? 6 : 3) << "\n";
        } else if (isWide(t)) {
            if (step != 1) unsupported("a 64-bit step other than 1");
            if (n.increment()) out_ << "\tADD\tA4, 1, A4\n\tCMPEQ\t0, A4, A0\n\tADD\tA5, A0, A5\n";
            else               out_ << "\tCMPEQ\t0, A4, A0\n\tSUB\tA4, 1, A4\n\tSUB\tA5, A0, A5\n";
        } else {
            if (step >= 0 && step <= 31)
                out_ << (n.increment() ? "\tADD\tA4, " : "\tSUB\tA4, ") << step << ", A4\n";
            else { movImm("A0", step); out_ << (n.increment() ? "\tADD\tA4, A0, A4\n" : "\tSUB\tA4, A0, A4\n"); }
            narrowInt(t);               // A4 = new value
        }
    };
    const Var *target = dynamic_cast<const Var *>(&n.target());
    if (target != nullptr && regCandidate(*target)) {
        if (const std::string *r = regFor(*target)) {
            regRead(*r, isWide(t));     // A4 = old value
            pushValue(t);
            stepValue();
            regWrite(*r, isWide(t));
            popValue(t, "A4");          // the expression's value is the old value
            return;
        }
    }
    // An integer local in its slot: the old value kept in A6 (A7) while A4 is stepped and stored.
    int disp;
    if (!t->isFloating() && frameSlot(n.target(), disp) && frameFits(disp, accessSize(t))) {
        loadFrom(t, frameOperand(disp, accessSize(t), privateSlot(n.target())));
        moveValue(t, "A6");
        stepValue();
        store(t, frameOperand(disp, accessSize(t), privateSlot(n.target())));
    } else {
        plainAccess_ = target != nullptr && regCandidate(*target);
        genAddr(n.target());        // A4 = address
        plainAccess_ = false;
        push();                     // save address
        load(t);                    // A4 = old value
        pushValue(t);               // save old value  (stack: top=old, next=addr)
        stepValue();
        popValue(t, "A6");          // A6 = old value
        pop("A3");                  // A3 = address
        store(t, "*A3");            // *A3 = new value (A4)
    }
    out_ << "\tMV\tA6, A4\n";        // the expression's value is the old value
    if (isWide(t)) out_ << "\tMV\tA7, A5\n";
}

// A struct of 8 bytes or less whose copy and destruction are not calls
// travels in registers like a scalar of its size - one up to 4 bytes, the
// pair A5:A4 up to 8 - as an argument and as a result: TI's rule, measured.
bool Tms6747::inPair(const Type *t) const {
    return t->isStructOrUnion() && !t->nonTrivialCopy() && !t->hasDestructor() && t->size(target_) <= abi_.structReturnLimit;
}
bool Tms6747::inPairWide(const Type *t) const { return inPair(t) && t->size(target_) > 4; }
// A class whose copy or destruction is a call comes back through a pointer
// that is the first parameter, A4, never null; a trivially copyable one
// over 8 bytes through A3, null from a caller that discards it (cl6x).
bool Tms6747::hiddenInA4(const Type *t) const {
    return t->isStructOrUnion() && (t->nonTrivialCopy() || t->hasDestructor());
}

// A5:A4 from the struct at *A4, and the struct at *A3 from A5:A4, in pieces
// no wider than the struct's alignment: a struct of three chars sits at any
// address, so it goes byte by byte, and nothing reaches past its last byte.
void Tms6747::loadPair(int size, int align) {
    int w = align >= 4 ? 4 : align;
    out_ << "\tMV\tA4, A3\n\tZERO\tA5:A4\n";
    for (int at = 0; at < size; at += w) {
        const char *reg = at < 4 ? "A4" : "A5";
        int shift = (at % 4) * 8;
        std::string base = at == 0 ? "*A3" : "*+A3(" + std::to_string(at) + ")";
        const char *ld = w == 4 ? "LDW" : w == 2 ? "LDHU" : "LDBU";
        if (w == 4) { out_ << "\t" << ld << "\t" << base << ", " << reg << "\n\tNOP\t4\n"; continue; }
        out_ << "\t" << ld << "\t" << base << ", A0\n\tNOP\t4\n";
        if (shift > 0) out_ << "\tSHL\tA0, " << shift << ", A0\n";
        out_ << "\tOR\t" << reg << ", A0, " << reg << "\n";
    }
}

void Tms6747::storePair(int size, int align) {
    int w = align >= 4 ? 4 : align;
    for (int at = 0; at < size; at += w) {
        const char *reg = at < 4 ? "A4" : "A5";
        int shift = (at % 4) * 8;
        std::string base = at == 0 ? "*A3" : "*+A3(" + std::to_string(at) + ")";
        const char *st = w == 4 ? "STW" : w == 2 ? "STH" : "STB";
        if (shift > 0) { out_ << "\tSHRU\t" << reg << ", " << shift << ", A0\n"; reg = "A0"; }
        out_ << "\t" << st << "\t" << reg << ", " << base << "\n";
    }
}

void Tms6747::visit(const Return &n) {
    VolatileScope volatileScope(*this, n);
    markLine(n);
    if (n.hasValue()) {
        n.value().accept(*this);    // result in A4
        if (inPair(n.value().type())) {
            loadPair(n.value().type()->size(target_), n.value().type()->align(target_));
        } else if (n.value().type()->isStructOrUnion()) {
            // Copy it to where the caller asked (the pointer kept in the sret
            // slot) and answer with that address - unless the caller passed
            // none, as TI's do for an unused trivially copyable result.
            std::string skip = label("noresult", nextLabel());
            localAddr(sretSlot_, "A6");
            out_ << "\tLDW\t*A6, A6\n\tNOP\t4\n";
            // At -O1 and -O2 the copy is predicated on the pointer instead of branched around: no delay slots.
            const bool guard = sretShift_ == 0;
            if (guard) out_ << "\tMV\tA6, A1\n" << (optimize_ > 0 ? "" : "\t[!A1]\tB\t" + skip + "\n\tNOP\t5\n");
            copyBlock(n.value().type()->size(target_), "A4", "A6", n.value().type()->align(target_),
                      n.value().type()->align(target_) >= 8, guard && optimize_ > 0 ? "A1" : "");
            defineLabel(skip);
            out_ << "\tMV\tA6, A4\n";
        }
    }
    jump(returnLabel_);
}

// Conversions with a 64-bit integer on one side. Widening is a sign or zero
// fill of A5; narrowing drops it; to and from floating point is the EABI's.
void Tms6747::wideCast(const Type *from, const Type *to) {
    bool fromW = !from->isFloating() && isWide(from);
    bool toW = !to->isFloating() && isWide(to);
    const char *helper = nullptr;
    if (fromW && toW) return;
    if (toW && from->isFloating())
        helper = to->isSigned(target_) ? (isDouble(from) ? "__c6xabi_fixdlli" : "__c6xabi_fixflli")
                                       : (isDouble(from) ? "__c6xabi_fixdull" : "__c6xabi_fixfull");
    else if (fromW && to->isFloating())
        helper = from->isSigned(target_) ? (isDouble(to) ? "__c6xabi_fltllid" : "__c6xabi_fltllif")
                                         : (isDouble(to) ? "__c6xabi_fltulld" : "__c6xabi_fltullf");
    if (helper != nullptr) {
        openArea(8);
        call(helper);
        closeArea();
        return;
    }
    if (toW) out_ << (from->isSigned(target_) ? "\tSHR\tA4, 31, A5\n" : "\tZERO\tA5\n");
    else     narrowInt(to);
}

// **`_alloca(n)`, lowered where it stands** (docs\Runtime_Design.md 9.4). The frame is addressed from A15 and the
// epilogue takes B15 back from A15, so the function's own slots do not move; what is addressed from B15 is what this
// function has pushed or opened for a call being built, and at -O1 and -O2 the 8 bytes the frame keeps at its floor for
// the word a callee saves A15 in (kept whenever the body calls `_alloca`; at -O0 every call opens an area of its own).
// B15 moves down by n rounded to 8, the pushed words are copied down with it, and the block is the n bytes above them
// and a fresh floor: its top is where the old floor ended, which nothing reads once B15 has left it.
void Tms6747::genAlloca(const Call &n) {
    allocaHere_ = true;
    n.args()[0]->accept(*this);
    out_ << "\tADD\tA4, 7, A4\n\tAND\t-8, A4, A4\n\tMV\tA4, B0\n";
    const int pushed = stackBytes_;
    if (pushed > 0) out_ << "\tMV\tB15, B1\n";
    out_ << "\tSUB\tB15, B0, B15\n";
    if (pushed > 0) {
        out_ << "\tMV\tB15, B2\n";
        for (int k = 0; k < pushed; k += 4)
            out_ << "\tLDW\t*B1, A4\n\tNOP\t4\n\tSTW\tA4, *B2\n\tADD\tB1, 4, B1\n\tADD\tB2, 4, B2\n";
    }
    out_ << "\tMV\tB15, A4\n";
    addOffset(pushed + (optimize_ > 0 ? 8 : 0));
}

// A call under the C6000 EABI: ten word arguments in registers, the rest
// above the reserved word at *B15, B3 built by hand, B + NOP 5, result in A4.
// A variadic callee takes its last named argument onward on the stack.
// **abs and labs as one ABS**, as cl6x writes them, when optimizing and the unit defines neither: int and long are
// 32 bits here, and ABS of INT_MIN saturates where C leaves it undefined.
bool Tms6747::absInPlace(const Call &n) {
    if (optimize_ <= 0 || n.callee() != nullptr || n.args().size() != 1) return false;
    if ((n.symbol() != "abs" && n.symbol() != "labs") || bodies_.count(n.symbol()) != 0) return false;
    const Type *a = n.args()[0]->type();
    if (!a->isInteger() || !a->isSigned(target_) || a->size(target_) != 4 || n.type()->size(target_) != 4) return false;
    n.args()[0]->accept(*this);
    out_ << "\tABS\tA4, A4\n";
    return true;
}

void Tms6747::visit(const Call &n) {
    // [dcl.asm] (1.96): the text, a line of the assembly where the declaration stands, as cl6x writes it
    if (n.isAsm()) { out_ << n.asmText() << "\n"; return; }
    if (absInPlace(n)) return;
    VolatileScope volatileScope(*this, n);
    if (n.isAlloca()) { genAlloca(n); return; }
    const std::vector<ExprPtr> &args = n.args();
    bool pair = inPair(n.type());
    bool sret = n.type()->isStructOrUnion() && !pair;
    const std::size_t shift = sret && hiddenInA4(n.type()) ? 1 : 0;   // the hidden pointer takes A4

    // A struct argument is passed by the address of a copy: each is copied
    // into the slot the parser gave it first, and the slot's address then
    // stands in for the argument wherever it goes.
    for (std::size_t i = 0; i < args.size(); i++) {
        if (!args[i]->type()->isStructOrUnion()) continue;
        args[i]->accept(*this);               // A4 = the struct's address
        localAddr(n.argSlot(i), "A6", args[i]->type()->size(target_), args[i]->type()->align(target_));
        copyBlock(args[i]->type()->size(target_), "A4", "A6", args[i]->type()->align(target_), args[i]->type()->align(target_) >= 8);
    }

    std::size_t regCount = static_cast<std::size_t>(abi_.intCount) - shift;
    std::size_t inRegs = args.size() < regCount ? args.size() : regCount;
    if (n.isVariadic()) {
        std::size_t named = static_cast<std::size_t>(n.namedArgs());
        std::size_t last = named > 0 ? named - 1 : 0;   // the anchor for va_start
        if (last < inRegs) inRegs = last;
    }
    int onStack = static_cast<int>(args.size() - inRegs);

    // The area under the call: the reserved word, then the stack arguments
    // each where stackArg puts it. Opened even for a call with none, so a
    // value an enclosing expression pushed is not what sits at *B15.
    std::vector<int> at(onStack);
    int end = 4;
    for (int k = 0; k < onStack; k++) at[k] = stackArg(args[inRegs + k]->type(), end);
    int area = align8(end);
    // A callee walked in place needs no area: nothing is on the stack and nothing is called.
    const Function *inPlace = onStack == 0 && !pair && !sret ? inlineTarget(n) : nullptr;
    if (inPlace == nullptr) openArea(area, onStack > 0);
    for (int k = 0; k < onStack; k++) {
        genArg(n, inRegs + k);
        regAdd("B15", at[k], "B0");
        out_ << stackArgAccess(args[inRegs + k]->type(), true, "*B0");
    }

    if (n.callee() != nullptr) {
        n.callee()->accept(*this);  // the function's address
        push();
    }
    for (std::size_t i = 0; i + 1 < inRegs; i++) {
        genArg(n, i);
        pushValue(args[i]->type());
    }
    if (inRegs > 0) {
        // A double rides in the pair above its register: A5:A4, B5:B4, ...
        genArg(n, inRegs - 1);
        const char *last = abi_.intRegs[inRegs - 1 + shift];
        if (std::string(last) != "A4") moveValue(args[inRegs - 1]->type(), last);
        for (std::size_t i = inRegs - 1; i-- > 0; ) popValue(args[i]->type(), abi_.intRegs[i + shift]);
    }
    if (inRegs + shift > 6) usesSavedArgRegs_ = true;  // A10, B10, A12, B12 are callee-saved
    for (std::size_t i = 6; i < inRegs + shift; i++)   // and so are the partners a 64-bit argument writes
        if (isWide(args[i - shift]->type()) || inPairWide(args[i - shift]->type())) usesSavedPairRegs_ = true;
    if (n.callee() != nullptr) pop("B1");
    if (inPlace != nullptr) { walkInPlace(*inPlace); return; }
    if (sret) localAddr(n.resultSlot(), shift != 0 ? "A4" : "A3", n.type()->size(target_), n.type()->align(target_));    // where the result goes

    call(n.callee() != nullptr ? "B1" : symName(n.symbol()));
    closeArea();
    if (pair) { localAddr(n.resultSlot(), "A3", n.type()->size(target_), n.type()->align(target_)); storePair(n.type()->size(target_), n.type()->align(target_)); }
    if (sret || pair) localAddr(n.resultSlot(), "A4", n.type()->size(target_), n.type()->align(target_));    // the value: its address
}

// Where a stack-passed parameter (from firstStack_ on) sits relative to the
// caller's B15 - the layout the Call visit uses. i == ps.size() names the
// word past the last parameter, where a variadic function's extras begin.
int Tms6747::stackParamOffset(const std::vector<Param> &ps, std::size_t i) {
    int end = 4;
    for (std::size_t k = firstStack_; k < i; k++) stackArg(ps[k].type, end);
    return i < ps.size() ? stackArg(ps[i].type, end) : end;
}
// Where the next stack argument of type t sits, as cl6x places it: a scalar
// at its own alignment in its own size (a char and a short pack), a class of
// 8 bytes or less in a word or an 8-aligned doubleword, a larger one a word.
int Tms6747::stackArg(const Type *t, int &end) {
    int size, align;
    if (isWide(t) || inPairWide(t)) { size = 8; align = 8; }
    else if (t->isStructOrUnion() || t->isArray()) { size = 4; align = 4; }
    else { size = t->size(target_); align = size; }
    end = (end + align - 1) / align * align;
    const int at = end;
    end += size;
    return at;
}
// The load or store of a stack argument of type t at *reg, in its own size.
std::string Tms6747::stackArgAccess(const Type *t, bool store, const std::string &mem) {
    if (isWide(t) || inPairWide(t)) return std::string(store ? "\tSTDW\tA5:A4, " : "\tLDDW\t") + mem + (store ? "\n" : ", A5:A4\n\tNOP\t4\n");
    int sz = t->isStructOrUnion() || t->isArray() ? 4 : t->size(target_);
    bool sign = !t->isStructOrUnion() && !t->isArray() && t->isSigned(target_);
    const char *op = store ? (sz == 1 ? "STB" : sz == 2 ? "STH" : "STW")
                           : (sz == 1 ? (sign ? "LDB" : "LDBU") : sz == 2 ? (sign ? "LDH" : "LDHU") : "LDW");
    if (store) return std::string("\t") + op + "\tA4, " + mem + "\n";
    return std::string("\t") + op + "\t" + mem + ", A4\n\tNOP\t4\n";
}

// Argument i into A4: its value, or for a struct the address of its copy.
void Tms6747::genArg(const Call &n, std::size_t i) {
    const Type *t = n.args()[i]->type();
    if (inPair(t)) { localAddr(n.argSlot(i), "A4", t->size(target_), t->align(target_)); loadPair(t->size(target_), t->align(target_)); }
    else if (t->isStructOrUnion()) localAddr(n.argSlot(i), "A4", t->size(target_), t->align(target_));
    else n.args()[i]->accept(*this);
}

void Tms6747::setOptimizeForSize(bool size) { forSize_ = size; }
void Tms6747::setOptimize(int level) {
    optimize_ = level;
    if (level <= 0 || costs_) return;
    costs_ = opt::Costs::forLevel(level);
    if (costs_->inlines()) inliner_.reset(new Inliner(*costs_));
}

// A node is several instructions of a stack machine: only a member this small is taken, and its own small members to kInlineDepth.
static const int kSmallMember = 12;
// A leaf - no call, no loop - is straight-line code shorter than the call it replaces: to 24.
static const int kLeafMember = 24;
static const int kInlineDepth = 3;

// **A direct call to a small function of this unit, walked in its place**: every argument
// in a register, no struct in or out, and not nested past kInlineDepth callees walked in place. A
// noexcept callee keeps its call - its terminate is in its own exception-table entry.
bool Tms6747::cannotThrow(const Function &fn) const {
    for (const Call *c : callsMade(fn.body())) {
        if (c->callee() != nullptr) return false;
        const auto it = bodies_.find(c->symbol());
        if (it == bodies_.end() || !it->second->isNoexcept()) return false;
    }
    return true;
}

const Function *Tms6747::inlineTarget(const Call &n) const {
    if (!inliner_ || inlineDepth_ >= kInlineDepth || n.callee() != nullptr || n.isVariadic()) return nullptr;
    const auto it = bodies_.find(n.symbol());
    if (it == bodies_.end() || !inliner_->allows(n)) return nullptr;
    const Function &fn = *it->second;
    const std::string site = n.symbol() + " in " + (functionOf_ ? functionOf_->symbol() : std::string());
    auto decline = [&](const char *why) { if (!planning_) opt::noteDecline(why, site); return static_cast<const Function *>(nullptr); };
    // A noexcept callee that cannot throw never reaches its terminate, and is walked in place like any other: every
    // call it makes goes straight to a noexcept function of this unit - std::string's p(), empty0() and
    // char_traits, called as functions since 1.83 at +93M cycles in Compiler++'s harness (2026-12-19).
    if (!fn.exceptionSpec().empty() || (fn.isNoexcept() && !cannotThrow(fn))) return decline("inline-callee-noexcept");
    // A callee that touches a volatile lvalue is called: its body is never scheduled into the caller's.
    if (touchesVolatile(fn.body())) return decline("inline-callee-volatile");
    if (holdsAsm(fn.body())) return decline("inline-callee-asm");
    if (inliner_->size(fn) > (inliner_->leaf(fn) ? kLeafMember : kSmallMember)) return decline("inline-callee-not-small");
    if (fn.params().size() > static_cast<std::size_t>(abi_.intCount)) return decline("inline-site-stack-arguments");
    for (const Param &p : fn.params())
        if (p.type->isStructOrUnion()) return decline("inline-callee-struct-parameter");
    if (fn.returns()->isStructOrUnion()) return decline("inline-callee-struct-result");
    return &fn;
}

// The arguments are in their registers, as for a call; the callee's parameters take them into
// its own slots past the caller's frame, its body runs here, and every return jumps to the end.
void Tms6747::walkInPlace(const Function &fn) {
    const std::string ret = returnLabel_;
    const int sret = sretSlot_, base = localBase_, va = vaStart_, top = inlineTop_;
    const std::size_t shift = sretShift_, first = firstStack_;
    localBase_ = inlineDepth_ == 0 ? inlineBase_ : inlineTop_;
    inlineTop_ = localBase_ + align8(fn.frameSize());
    inlineDepth_++;
    sretSlot_ = 0;
    sretShift_ = 0;
    firstStack_ = static_cast<std::size_t>(abi_.intCount);
    returnLabel_ = label("inline", nextLabel());
    if (planning_) planLocals(fn);
    emitParams(fn);
    std::vector<DwarfBlock> outer = takeBlocks();           // -g: the callee's blocks are not the caller's
    fn.body().accept(*this);
    putBlocks(std::move(outer));
    // A return as the body's last statement branches to the next line: dropped.
    const std::string tail = "\tB\t" + returnLabel_ + "\n\tNOP\t5\n";
    std::string text = out_.str();
    if (text.size() >= tail.size() && text.compare(text.size() - tail.size(), tail.size(), tail) == 0) {
        text.erase(text.size() - tail.size());
        out_.str(text);
        out_.seekp(0, std::ios::end);
    }
    defineLabel(returnLabel_);
    if (!relayout_ && inlineTop_ > frame_) frame_ = inlineTop_;
    inlineDepth_--;
    inlineTop_ = top;
    returnLabel_ = ret;
    sretSlot_ = sret;
    sretShift_ = shift;
    firstStack_ = first;
    vaStart_ = va;
    localBase_ = base;
}

// The call itself: the return address into B3, the branch - to a symbol or
// through B1 - and its five delay slots. The caller has opened the area.
void Tms6747::call(const std::string &target) {
    std::string ret = label("ret", nextLabel());
    movSym("B3", ret);
    out_ << "\tB\t" << target << "\n\tNOP\t5\n";
    defineLabel(ret);
    hasCall_ = true;
    callCount_++;
}

// Between integers and pointers a conversion is a narrowing at most: A4
// holds every value extended to the word, so widening is nothing and an
// array decays to the address it already is.
void Tms6747::visit(const Cast &n) {
    VolatileScope volatileScope(*this, n);
    n.value().accept(*this);
    const Type *from = n.value().type(), *to = n.type();
    if (to->isVoid()) return;
    if (from->isArray() || from->isFunction()) return;   // decay: the address it is
    bool fromF = from->isFloating(), toF = to->isFloating();
    bool fromW = !fromF && isWide(from), toW = !toF && isWide(to);
    if (fromW || toW) { wideCast(from, to); return; }
    if (fromF && toF) {
        // float <-> double; long double is double here.
        bool fromD = isDouble(from), toD = isDouble(to);
        if (fromD && !toD) out_ << "\tDPSP\tA5:A4, A4\n\tNOP\t3\n";   // 3 on the C674x, measured on TI's simulator; the C67x's 1 is a silent 0
        if (!fromD && toD) out_ << "\tSPDP\tA4, A5:A4\n\tNOP\t1\n";
        return;
    }
    if (!fromF && toF) {
        // Integer to floating: INTSP/INTDP, or their U forms for unsigned.
        const char *u = from->isSigned(target_) ? "" : "U";
        if (isDouble(to)) out_ << "\tINTDP" << u << "\tA4, A5:A4\n\tNOP\t4\n";
        else              out_ << "\tINTSP" << u << "\tA4, A4\n\tNOP\t3\n";
        return;
    }
    if (fromF && !toF) {
        // Floating to integer, truncating toward zero as C says. SPTRUNC and
        // DPTRUNC give a signed word; a full unsigned word is the helper's.
        bool dp = isDouble(from);
        if (to->size(target_) == 4 && !to->isSigned(target_)) {
            openArea(8);
            call(dp ? "__c6xabi_fixdu" : "__c6xabi_fixfu");
            closeArea();
        } else {
            out_ << (dp ? "\tDPTRUNC\tA5:A4, A4" : "\tSPTRUNC\tA4, A4") << "\n\tNOP\t3\n";
        }
        narrowInt(to);
        return;
    }
    narrowInt(to);
}
void Tms6747::visit(const StrLit &n) { genAddr(n); }  // an array: its address
// va_list is a char *: va_start points it at the word past the last named
// parameter, on the stack with everything after it; va_arg reads the value
// there (8-byte ones 8-aligned, a struct through its pointer) and steps on.
void Tms6747::visit(const VaStart &n) {
    n.list().accept(*this);                 // A4 = &ap
    regAdd("A15", vaStart_, "A6");
    out_ << "\tSTW\tA6, *A4\n";
}
void Tms6747::visit(const VaArg &n) {
    VolatileScope volatileScope(*this, n);
    const Type *t = n.type();
    bool byRef = t->isStructOrUnion() && !inPair(t);
    int slot = isWide(t) || inPairWide(t) ? 8 : 4;
    n.list().accept(*this);                 // A4 = &ap
    out_ << "\tLDW\t*A4, A6\n\tNOP\t4\n";  // A6 = ap
    if (slot == 8) out_ << "\tADD\tA6, 7, A6\n\tCLR\tA6, 0, 2, A6\n";   // round up to 8: AND puts no constant second
    out_ << "\tADD\tA6, " << slot << ", A3\n\tSTW\tA3, *A4\n";   // ap += slot
    out_ << "\tMV\tA6, A4\n";
    if (byRef) { out_ << "\tLDW\t*A4, A4\n\tNOP\t4\n"; return; }  // the struct's address
    load(t);
}
void Tms6747::visit(const Switch &n) {
    const bool outer = wideSwitch_;
    wideSwitch_ = isWide(n.cond().type());
    Walker::visit(n);
    wideSwitch_ = outer;
}

void Tms6747::visit(const MemberAccess &n) {
    VolatileScope volatileScope(*this, n);
    if (n.isBitField()) {
        bitFieldUnitAddr(n);
        load(n.type());
        bitFieldExtract(n);
        return;
    }
    int disp;
    if (!n.type()->isArray() && !n.type()->isStructOrUnion() && frameSlot(n, disp) && frameFits(disp, accessSize(n.type()))) {
        loadFrom(n.type(), frameOperand(disp, accessSize(n.type()), privateSlot(n)));
        return;
    }
    genAddr(n);
    load(n.type());
}

// ---- functions and the file ----------------------------------------------
// Initialised data in TI's directives: .byte, .short, .word (32-bit; a 64-bit
// piece is two, low first), .word of a symbol + addend, .space for a gap.
void Tms6747::emitGlobal(const Global &g, Segment seg) {
    int size = g.type->size(target_);
    // The type's own alignment: lifting a 16-byte object to 16 is x86's rule.
    int align = g.align > g.type->align(target_) ? g.align : g.type->align(target_);
    // An inline object - a vtable, a typeinfo, a template's static member -
    // is one object however many units define it: `.weak` in place of
    // `.global`, and zero-filled ones in .data by .space, not the .bss form.
    if (g.isInline)       out_ << "\t.weak\t" << symName(g.symbol) << "\n";
    else if (!g.isStatic) out_ << "\t.global " << symName(g.symbol) << "\n";

    if (seg == Segment::Bss && !g.isInline) {
        out_ << "\t.bss\t" << symName(g.symbol) << ", " << size << ", " << align << "\n";
        return;
    }
    // **A scalar goes where TI's code can reach it through DP**: `.neardata`
    // or `.rodata`, as cl6x places every scalar; an aggregate stays in
    // `.data`/`.const`, which TI reaches by absolute address (measured).
    const bool scalar = !g.type->isStructOrUnion() && !g.type->isArray();
    if (scalar) out_ << (seg == Segment::Const || seg == Segment::ConstRelocated ? "\t.sect\t\".rodata\"\n" : "\t.sect\t\".neardata\", RW\n");
    else if (seg == Segment::Bss) out_ << "\t.data\n";
    else out_ << (seg == Segment::Data ? "\t.data\n" : "\t.sect\t\".const\"\n");

    if (align > 1) out_ << "\t.align\t" << align << "\n";
    // The word in front, where there is one: after the alignment, so that it
    // is the label and not the block that ends up aligned. A pointer here is
    // a word.
    if (!g.prefixWord.empty()) out_ << "\t.word\t" << symName(g.prefixWord) << "\n";
    out_ << symName(g.symbol) << ":\n";
    if (seg == Segment::Bss) { out_ << "\t.space\t" << size << "\n"; return; }
    int at = 0;
    for (const GlobalPiece &p : g.init) {
        if (p.offset > at) out_ << "\t.space\t" << (p.offset - at) << "\n";
        if (!p.symbol.empty()) {
            if (p.size != 4) unsupported("a relocated piece that is not a word");
            out_ << "\t.word\t" << symName(p.symbol);
            if (p.value > 0) out_ << "+" << p.value;
            else if (p.value < 0) out_ << "-" << -p.value;
            out_ << "\n";
        } else {
            switch (p.size) {
            case 1: out_ << "\t.byte\t" << p.value << "\n"; break;
            case 2: out_ << "\t.short\t" << p.value << "\n"; break;
            case 4: out_ << "\t.word\t" << p.value << "\n"; break;
            case 8: {
                unsigned long long v = static_cast<unsigned long long>(p.value);
                out_ << "\t.word\t" << (v & 0xffffffffu) << "\n";
                out_ << "\t.word\t" << (v >> 32) << "\n";
                break;
            }
            default: unsupported("a data piece of this size");
            }
        }
        at = p.offset + p.size;
    }
    if (at < size) out_ << "\t.space\t" << (size - at) << "\n";
}

// String literals into .const as plain .byte lists - no escape syntax to
// get wrong, and wide strings are the same form - then the globals by
// segment, each opening the section its kind belongs in (emitGlobal).
void Tms6747::emitData(const Program &program) {
    bool inConst = !program.strings.empty();
    if (inConst) out_ << "\t.sect\t\".const\"\n";
    for (const StringLit &s : program.strings) {
        if (s.width > 1) out_ << "\t.align\t" << s.width << "\n";
        out_ << symName(s.label) << ":\n";
        for (std::size_t i = 0; i < s.bytes.size(); i++) {
            if (i % 16 == 0) out_ << "\t.byte\t";
            out_ << static_cast<int>(static_cast<unsigned char>(s.bytes[i]));
            out_ << ((i + 1 == s.bytes.size() || i % 16 == 15) ? "\n" : ", ");
        }
    }

    struct Bucket { Segment seg; };
    const Bucket order[] = { { Segment::Const }, { Segment::ConstRelocated }, { Segment::Data }, { Segment::Bss } };
    for (const Bucket &b : order)
        for (const Global &g : program.globals)
            if (segmentFor(g) == b.seg) emitGlobal(g, b.seg);   // each names its own section
}

// Parameters arrive in the argument registers and, from the eleventh, on
// the stack; each is copied to its own frame slot so the body sees a local.
// Runs after the body has been walked, when the frame link's size is known.
void Tms6747::emitParams(const Function &fn) {
    const std::vector<Param> &ps = fn.params();
    for (std::size_t i = 0; i < ps.size(); i++) {
        const Type *t = ps[i].type;
        bool byRef = t->isStructOrUnion() && !inPair(t);   // the address of the caller's copy
        if (i < firstStack_) {
            const char *reg = abi_.intRegs[i + sretShift_];
            if (std::string(reg) != "A4") {
                out_ << "\tMV\t" << reg << ", A4\n";
                if (isWide(t) || inPairWide(t)) {
                    std::string hi = pairOf(reg).substr(0, pairOf(reg).find(':'));
                    out_ << "\tMV\t" << hi << ", A5\n";
                }
            }
        } else {
            // The caller's B15 was A15; its stack arguments start one word above that.
            paramInFrame_ = true;
            const int at = stackParamOffset(ps, i);
            const int sz = byRef ? 4 : accessSize(t);
            if (frameFits(at, sz)) out_ << stackArgAccess(t, false, frameOperand(at, sz));
            else { regAdd("A15", at, "A0"); out_ << stackArgAccess(t, false, "*A0"); }
        }
        if (inPair(t)) {
            // The value itself, into the parameter's slot, in its own bytes.
            paramInFrame_ = true;
            localAddr(ps[i].offset, "A3", t->size(target_), t->align(target_));
            storePair(t->size(target_), t->align(target_));
            continue;
        }
        if (byRef) {
            // Through A1, not A6: A6 is the third argument's register, still
            // to be read when an earlier struct parameter is being copied.
            paramInFrame_ = true;
            localAddr(ps[i].offset, "A1", t->size(target_), t->align(target_));
            copyBlock(t->size(target_), "A4", "A1", t->align(target_), t->align(target_) >= 8);
            continue;
        }
        // A parameter in a register: the value as the walk found it, its arrival counted as a use.
        const int key = localBase_ + ps[i].offset;
        if (planning_) noteUse(key, t);
        if (regOf_.count(key)) { narrowInt(t); regWrite(regOf_[key], isWide(t)); continue; }
        paramInFrame_ = true;
        const int disp = -(saveBytes_ + placed(localBase_ + ps[i].offset));
        if (frameFits(disp, accessSize(t))) { store(t, frameOperand(disp, accessSize(t))); continue; }
        plainAccess_ = true;
        localAddr(ps[i].offset, "A0", t->size(target_), t->align(target_));
        plainAccess_ = false;
        store(t, "*A0");
    }
}

// A15 points at the caller's B15 word - the ABI leaves it to the callee -
// and holds the caller's A15 there; the other saved registers sit below it
// in the order TI's unwinder pops them, so its index entry fits this frame.

// In TI's pop order; the position in the list is the word below A15.
std::vector<std::string> Tms6747::savedRegs() const {
    static const char *const kOrder[] = { "B13", "B12", "B11", "B10", "B3", "A13", "A12", "A11", "A10" };
    std::vector<std::string> r;
    r.push_back("A15");
    for (const char *reg : kOrder) {
        const bool odd = (reg[2] - '0') % 2 != 0;
        bool want = std::string(reg) == "B3" ? hasCall_ : odd ? usesSavedPairRegs_ : usesSavedArgRegs_;
        for (std::size_t k = 0; k < promoted_.size(); k++) if (promoted_[k] == reg) want = true;
        for (std::size_t k = 0; k < spillUsed_.size(); k++) if (spillUsed_[k] == reg) want = true;
        if (want) r.push_back(reg);
    }
    // A14, never used, is saved as a filler where it puts the A pairs on 8-aligned words: B3 and an even
    // number of B registers above them leave A13:A12 and A11:A10 straddling, and one word mends both.
    if (optimize_ > 0) {
        std::size_t nB = 0, at = 0;
        bool b3 = false, a13 = false, a12 = false, a11 = false, a10 = false;
        for (std::size_t k = 0; k < r.size(); k++) {
            if (r[k][0] == 'B' && r[k] != "B3") nB++;
            if (r[k] == "B3") { b3 = true; at = k + 1; }
            a13 |= r[k] == "A13"; a12 |= r[k] == "A12"; a11 |= r[k] == "A11"; a10 |= r[k] == "A10";
        }
        if (b3 && nB % 2 == 0 && ((a13 && a12) || (a11 && a10))) r.insert(r.begin() + static_cast<long>(at), "A14");
    }
    return r;
}
// The bytes those take below A15; A15 itself goes in the caller's word.
int Tms6747::savedBytes() const { return align8(4 * (static_cast<int>(savedRegs().size()) - 1)); }
// The frame as the second word of TI's exception index entry (tdeh_pr_c6000):
// personality 3, SP restored from A15 (0x7f), the pop bitmask in the order
// A15, B15-B10, B3, A14-A10 from bit 12 down, and B3 the return register.
unsigned Tms6747::unwindWord(bool needFrame) const {
    static const struct { const char *reg; int bit; } bits[] = {
        { "A15", 12 }, { "B13", 9 }, { "B12", 8 }, { "B11", 7 }, { "B10", 6 }, { "B3", 5 }, { "A14", 4 },
        { "A13", 3 }, { "A12", 2 }, { "A11", 1 }, { "A10", 0 } };
    unsigned mask = 0;
    if (needFrame)
        for (const std::string &r : savedRegs())
            for (size_t k = 0; k < sizeof bits / sizeof bits[0]; k++)
                if (r == bits[k].reg) mask |= 1u << bits[k].bit;
    return 0x83000000u | (needFrame ? 0x7fu << 17 : 0u) | (mask << 4) | 7u;
}
// The same frame as pr2's byte-codes (readelf's tic6x decoder): MV FP, SP; pop the mask down
// from A15; RETURN - padded with RETURN, the extra words' count in the first word's second byte.
std::vector<unsigned> Tms6747::longUnwindWords() const {
    const unsigned mask = unwindWord(true) >> 4 & 0x1fffu;
    std::vector<unsigned> ops = { 0xd0u, 0x80u | mask >> 8, mask & 0xffu, 0xe7u };
    while (ops.size() % 4 != 2) ops.push_back(0xe7u);
    std::vector<unsigned> words(1, 0x82000000u | static_cast<unsigned>((ops.size() - 2) / 4) << 16 | ops[0] << 8 | ops[1]);
    for (std::size_t k = 2; k < ops.size(); k += 4)
        words.push_back(ops[k] << 24 | ops[k + 1] << 16 | ops[k + 2] << 8 | ops[k + 3]);
    return words;
}

// One walk of the body: the per-function state reset, the statements, and the fall off the end.
void Tms6747::walkBody(const Function &fn) {
    resetLabels();
    clearCallSites();
    hasCall_ = false;
    allocaHere_ = false;
    stackBytes_ = 0;
    usesSavedArgRegs_ = false;
    usesSavedPairRegs_ = false;
    loopDepth_ = 0;
    callCount_ = 0;
    hasLoop_ = false;
    pushSeq_ = 0;
    pushOpen_.clear();
    spillHeld_.clear();
    if (planning_) { pushCrossesCall_.clear(); pushEvents_.clear(); pushLoop_.clear(); }
    frame_ = relayout_ ? placedTop_ : align8(fn.frameSize());
    inlineBase_ = align8(fn.frameSize());
    // A pad sets SP from the frame as it stands, so room for any callee walked in place - unless the frame is laid out.
    if (!relayout_ && inliner_ && fn.hasLandingPads()) frame_ += kInlineDepth * align8(inliner_->largestFrame());
    // -g: each block's begin and end label, so its variables can be tagged with the code they live in
    if (lineSource() != nullptr) resetBlocks(fn.blocks());
    fn.body().accept(*this);
    // -g (2.8, D10): the closing brace has a line of its own, as cl6x writes it, so the code after the last
    // statement - an `if` that was not taken, the epilogue - is not the last statement's line
    if (lineSource() != nullptr)
        if (const Block *b = dynamic_cast<const Block *>(&fn.body())) markLine(b->endPos());
    // Falling off the end returns 0 - main's C99 meaning, and what the other
    // backends do for every function - or the result pointer for a struct.
    if (sretSlot_ != 0) { localAddr(sretSlot_, "A4"); out_ << "\tLDW\t*A4, A4\n\tNOP\t4\n"; }
    else if (isWide(fn.returns())) out_ << "\tZERO\tA5:A4\n";
    else out_ << "\tZERO\tA4\n";
}

// -g: parameters, then locals, in TI's .dwtag spelling for sim6747 and vm6747 (GRIDEd docs\C6747-LOCALS-DESIGN.md): a frame
// variable at its slot from A15 (DWARF register 15), one kept in a register or given no room left out, a static by its symbol.
// An inner block's variables go inside its DW_TAG_lexical_block (phase F), so a debugger lists them only while the stop is in it.
void Tms6747::emitVariables(const Function &fn) {
    if (lineSource() == nullptr) return;
    // ASM6x ends a string at the next quote, so a literal operator's `operator"" _km` is `operator'' _km` here.
    std::string name = fn.name();
    for (char &c : name) if (c == '"') c = '\'';
    out_ << "\t.dwtag\tDW_TAG_subprogram, DW_AT_name(\"" << name << "\"), DW_AT_low_pc(" << symName(fn.symbol()) << ")\n";
    emitScope(fn, 0);
    out_ << "\t.dwendtag\n";
}

// a block's own variables (the function's, scope 0, parameters first), then each inner block that declares
// something: as a lexical block when it has code of its own, else folded into this one
void Tms6747::emitScope(const Function &fn, int scope) {
    for (int pass = 0; pass < 2; pass++)
        for (const Local &l : fn.locals()) {
            if (l.scope != scope || l.isParam != (pass == 0) || l.name.empty() || l.type == nullptr) continue;
            std::string where;
            if (!l.staticName.empty()) where = "DW_OP_addr " + l.staticName;
            else {
                int key = localBase_ + l.offset;
                if (regOf_.count(key)) continue;
                std::map<int, int>::const_iterator it = place_.find(key);
                if (relayout_ && it == place_.end()) continue;
                where = "DW_OP_breg15 " + std::to_string(-(saveBytes_ + (relayout_ ? it->second : key)));
            }
            out_ << "\t.dwtag\t" << (l.isParam ? "DW_TAG_formal_parameter" : "DW_TAG_variable")
                 << ", DW_AT_name(\"" << l.name << "\"), DW_AT_type(\"" << l.type->describe() << "\"), "
                 << "DW_AT_location[" << where << "]\n";
            noteType(l.type);
        }
    const std::vector<DwarfBlock> &bs = blocks();
    for (std::size_t b = 1; b < bs.size(); b++) {
        if (bs[b].parent != scope || !declaresAnything(fn, static_cast<int>(b))) continue;
        if (bs[b].begin.empty() || bs[b].end.empty()) { emitScope(fn, static_cast<int>(b)); continue; }
        out_ << "\t.dwtag\tDW_TAG_lexical_block, DW_AT_low_pc(" << bs[b].begin << "), DW_AT_high_pc(" << bs[b].end << ")\n";
        emitScope(fn, static_cast<int>(b));
        out_ << "\t.dwendtag\n";
    }
}

bool Tms6747::declaresAnything(const Function &fn, int scope) const {
    for (const Local &l : fn.locals()) if (l.scope == scope && !l.name.empty()) return true;
    const std::vector<DwarfBlock> &bs = blocks();
    for (std::size_t b = 1; b < bs.size(); b++)
        if (bs[b].parent == scope && declaresAnything(fn, static_cast<int>(b))) return true;
    return false;
}

// -g (2.8, the full-scale audit's D11): every object the file defines at namespace scope - extern, static or in a
// namespace (named as written, geo::depth) - and every static data member, as a DW_TAG_variable outside any
// subprogram, located at its symbol, so the debugger prints and watches it as a local; after the functions, so no
// subprogram is open. What the compiler makes itself (a vtable, a typeinfo and its name, a guard, a function's
// static, which is tagged in its function) is left out: its name is its symbol, or holds a '$'.
void Tms6747::emitGlobalVariables(const Program &program) {
    if (lineSource() == nullptr) return;
    std::set<std::string> inFunctions;
    for (const Function &fn : program.functions)
        for (const Local &l : fn.locals()) if (!l.staticName.empty()) inFunctions.insert(l.staticName);
    std::ostringstream o;
    for (const Global &g : program.globals) {
        if (g.type == nullptr || g.type->isFunction() || g.name.empty() || g.symbol.empty()) continue;
        if (g.name.find('$') != std::string::npos || g.symbol.find('$') != std::string::npos || inFunctions.count(g.symbol)) continue;
        if (g.name.compare(0, 2, "_Z") == 0 || g.name.compare(0, 2, "__") == 0 || g.name[0] == '.' || g.name.compare(0, 2, "L$") == 0) continue;
        std::string name = g.name;
        for (char &c : name) if (c == '"') c = '\'';
        o << "\t.dwtag\tDW_TAG_variable, DW_AT_name(\"" << name << "\"), DW_AT_type(\"" << g.type->describe()
          << "\"), DW_AT_location[DW_OP_addr " << symName(g.symbol) << "]\n";
        noteType(g.type);
    }
    file_ += o.str();
}

// A type and every type it is made of, each once: an array's element, what a pointer or a reference
// refers to, a class's members and its non-virtual bases.
void Tms6747::noteType(const Type *t) {
    if (t == nullptr || t->isFunction() || t->isVoid()) return;
    const Kind k = t->kind();
    if (k != Kind::Pointer && k != Kind::LValueRef && k != Kind::RValueRef && k != Kind::Array && !t->isStructOrUnion() &&
        !t->isArithmetic() && k != Kind::NullPtr)
        return;                                    // a member pointer, a template's own: nothing to show
    for (const Type *seen : debugTypes_) if (seen == t) return;
    debugTypes_.push_back(t);
    if (k == Kind::Pointer || k == Kind::LValueRef || k == Kind::RValueRef || k == Kind::Array) noteType(t->pointee());
    if (t->isStructOrUnion() && t->isComplete()) {
        for (const Type::BaseSpec &b : t->bases()) if (b.direct && !b.isVirtual) noteType(b.type);
        for (const Member &m : t->members()) noteType(m.type);
    }
}

// -g: the types, named as the variables' DW_AT_type names them, each closed by .dwendtag: a base type's size
// and encoding, a pointer's or a reference's size, an array's element and bound, a class's non-virtual bases
// (as gdb names them, <Base>) and members at their offsets (a bit-field is left out).
void Tms6747::emitTypes() {
    if (lineSource() == nullptr) return;
    std::ostringstream o;
    for (const Type *t : debugTypes_) {
        const std::string name = t->describe();
        const Kind k = t->kind();
        // A reference's size is its referent's, and a function's is none: only the kinds below ask.
        const bool sized = k != Kind::Pointer && k != Kind::LValueRef && k != Kind::RValueRef && !t->isFunction();
        const int size = sized && t->isComplete() ? t->size(target_) : 0;
        if (k == Kind::Pointer || k == Kind::LValueRef || k == Kind::RValueRef) {
            o << "\t.dwtag\tDW_TAG_pointer_type, DW_AT_name(\"" << name << "\"), DW_AT_type(\""
              << (t->pointee()->isFunction() ? std::string("void") : t->pointee()->describe()) << "\"), DW_AT_byte_size(4)\n";
        } else if (k == Kind::Array) {
            o << "\t.dwtag\tDW_TAG_array_type, DW_AT_name(\"" << name << "\"), DW_AT_type(\"" << t->pointee()->describe()
              << "\"), DW_AT_upper_bound(" << (t->length() - 1) << "), DW_AT_byte_size(" << size << ")\n";
        } else if (t->isStructOrUnion()) {
            o << "\t.dwtag\t" << (k == Kind::Union ? "DW_TAG_union_type" : t->declaredClass() ? "DW_TAG_class_type" : "DW_TAG_structure_type")
              << ", DW_AT_name(\"" << name << "\"), DW_AT_byte_size(" << size << ")\n";
            if (t->isComplete()) {
                for (const Type::BaseSpec &b : t->bases())
                    if (b.direct && !b.isVirtual)
                        o << "\t.dwtag\tDW_TAG_member, DW_AT_name(\"<" << b.type->describe() << ">\"), DW_AT_type(\"" << b.type->describe()
                          << "\"), DW_AT_data_member_location(" << b.offset << ")\n";
                for (const Member &m : t->members())
                    if (m.width == 0 && !m.name.empty() && m.inVirtualBase == nullptr && m.declaredIn == nullptr)
                        o << "\t.dwtag\tDW_TAG_member, DW_AT_name(\"" << m.name << "\"), DW_AT_type(\"" << m.type->describe()
                          << "\"), DW_AT_data_member_location(" << m.offset << ")\n";
            }
        } else {
            const bool isSigned = t->isArithmetic() && t->isSigned(target_);
            const char *enc = t->isFloating() ? "DW_ATE_float"
                            : k == Kind::Bool ? "DW_ATE_boolean"
                            : (k == Kind::Char || k == Kind::SChar || k == Kind::UChar) ? (isSigned ? "DW_ATE_signed_char" : "DW_ATE_unsigned_char")
                            : isSigned ? "DW_ATE_signed" : "DW_ATE_unsigned";
            o << "\t.dwtag\tDW_TAG_base_type, DW_AT_name(\"" << name << "\"), DW_AT_byte_size(" << size << "), DW_AT_encoding(" << enc << ")\n";
        }
        o << "\t.dwendtag\n";
    }
    file_ += o.str();
}

// **An interrupt service routine's entry** (1.93; TI's `interrupt`, with CCS 7.4 for reference) - c90's, word for
// word. The vector table branches to the function's name with the interrupted code's registers live in all of
// them, so what is at that name is this: every register a C++ function may change is saved - A0-A9, A16-A31,
// B0-B9, B16-B31 (the C6000 EABI's save-on-call set, B3 among them) and the loop buffer's ILC and RILC - the
// function's body, compiled as any function is under the name <name>$body, is called, everything is put back, and
// the return is through IRP, which gives GIE back - NRP for the NMI's. cl6x saves only what a routine that calls
// nothing uses; this saves all, as cl6x does for a routine that calls another, and is the same for both.
// The frame is taken before anything is stored: this compiler's code keeps a live word at *SP, where TI's
// convention has a free one, and the entry must be safe over both.
static std::string interruptEntry(const std::string &name, const std::string &body, bool isStatic, bool nmi) {
    std::vector<std::string> regs;
    for (int k = 0; k < 10; k++) regs.push_back("A" + std::to_string(k));
    for (int k = 16; k < 32; k++) regs.push_back("A" + std::to_string(k));
    for (int k = 0; k < 10; k++) regs.push_back("B" + std::to_string(k));
    for (int k = 16; k < 32; k++) regs.push_back("B" + std::to_string(k));
    const int ilc = 4 * static_cast<int>(regs.size()) + 4, frame = (ilc + 8 + 7) / 8 * 8;
    std::string s;
    if (!isStatic) s += "\t.global " + name + "\n";
    s += name + ":\n\tADDK\t-" + std::to_string(frame) + ", B15\n";
    for (size_t k = 0; k < regs.size(); k++) s += "\tSTW\t" + regs[k] + ", *+B15(" + std::to_string(4 * (k + 1)) + ")\n";
    s += "\tMVC\tILC, B0\n\tMVC\tRILC, B1\n";
    s += "\tSTW\tB0, *+B15(" + std::to_string(ilc) + ")\n\tSTW\tB1, *+B15(" + std::to_string(ilc + 4) + ")\n";
    s += "\tCALLP\t" + body + ", B3\n";
    s += "\tLDW\t*+B15(" + std::to_string(ilc) + "), B0\n\tLDW\t*+B15(" + std::to_string(ilc + 4) + "), B1\n\tNOP\t4\n";
    s += "\tMVC\tB0, ILC\n\tMVC\tB1, RILC\n";
    for (size_t k = 0; k < regs.size(); k++) s += "\tLDW\t*+B15(" + std::to_string(4 * (k + 1)) + "), " + regs[k] + "\n";
    s += "\tADDK\t" + std::to_string(frame) + ", B15\n";
    s += std::string("\tB\t") + (nmi ? "NRP" : "IRP") + "\n\tNOP\t5\n";
    return s;
}

void Tms6747::emitFunction(const Function &fn) {
    resetLabels();
    // **A function that reads or writes a volatile lvalue keeps its -O** (1.72): a volatile local stays in memory
    // (regCandidate), each expression that touches a volatile lvalue has its accesses marked (VolatileScope), and the
    // scheduler keeps a marked access as it is, in its order, as often as the program runs it. Until 1.72 such a
    // function was written as at -O0, the whole of it; it still is where the scheduler reports a marked access lost,
    // which no pass should cause, and where CPP11_VOLATILE_O0 asks for the old way.
    const int fileLevel = optimize_;
    // An asm declaration (1.96): its line is written where it stands and read by no pass, so the function is written
    // as at -O0 - the scheduler would move what it cannot see around it. optimize_ is the file's again at the end.
    if (optimize_ > 0 && holdsAsm(fn.body())) { optimize_ = 0; opt::noteDecline("asm-no-scheduler", fn.symbol()); }
    fnVolatile_ = optimize_ > 0 && touchesVolatile(fn.body());
    volatileDepth_ = 0;
    if (fnVolatile_ && (volatileAsO0_ || std::getenv("CPP11_VOLATILE_O0") != nullptr)) {
        fnVolatile_ = false;
        optimize_ = 0;
        opt::noteDecline("volatile-no-scheduler", fn.symbol());
    }
    // The symbol, not the name: with C++ linkage that is the mangled name, and
    // two overloads share a name but must not share a label.
    functionName_ = fn.symbol();
    labelPrefix_ = "L." + fn.symbol() + ".";
    returnLabel_ = "L.return." + fn.symbol();
    functionOf_ = &fn;
    // **A landing pad sets B15 from the frame as it stands**, the floor before any `_alloca`, where the next call
    // would write over the blocks: a cleanup leaves the function, but a catch goes on in it.
    if (callsAlloca(fn.body()) && catchesHere(fn.body())) unsupported("_alloca in a function with a catch");

    sretSlot_ = fn.sretSlot();
    sretShift_ = sretSlot_ != 0 && hiddenInA4(fn.returns()) ? 1 : 0;

    // Which parameters the caller put on the stack, and where a variadic
    // function's unnamed arguments start. The hidden pointer in A4 takes a
    // register from the explicit parameters.
    std::size_t regCount = static_cast<std::size_t>(abi_.intCount);
    firstStack_ = regCount - sretShift_;
    vaStart_ = 0;
    if (fn.isVariadic()) {
        std::size_t named = fn.params().size();
        std::size_t last = named > 0 ? named - 1 : 0;
        if (last < firstStack_) firstStack_ = last;
        vaStart_ = (stackParamOffset(fn.params(), named) + 3) / 4 * 4;   // a word past a packed char
    }

    // The body first, into its own text: what it does decides the prologue. At -O1 and -O2 it is
    // walked once to learn the locals, the text dropped, and again with the chosen ones in registers.
    slots_.clear();
    regOf_.clear();
    globalUses_.clear();
    globalReg_.clear();
    promoted_.clear();
    spillPool_.clear();
    spillUsed_.clear();
    pushCrossesCall_.clear();
    pushEvents_.clear();
    leaf_ = false;
    planHasCall_ = false;
    paramInFrame_ = false;
    relayout_ = false;
    saveBytes_ = kSaveBytes;
    if (optimize_ > 0) {
        planning_ = true;
        walkBody(fn);
        planHasCall_ = hasCall_;
        planParams(fn);
        planLocals(fn);
        planning_ = false;
        out_.str(std::string());
        planRegisters(fn);
        planFrame();
        saveBytes_ = savedBytes();
    }
    walkBody(fn);
    // The walk may keep a push in a callee-saved register the plan did not count on. The save area then reaches past
    // the bytes the locals were laid under, and the body is written again below the larger one.
    while (optimize_ > 0 && savedBytes() > saveBytes_) {
        saveBytes_ = savedBytes();
        out_.str(std::string());
        walkBody(fn);
    }
    std::string body = out_.str();
    out_.str(std::string());
    if (sretSlot_ != 0) {
        // The caller's pointer to where the result goes - A4 for a class
        // non-trivial for calls, A3 otherwise - kept in its slot for the
        // return to find, before the parameters are copied in.
        localAddr(sretSlot_, "A0");
        out_ << (sretShift_ != 0 ? "\tSTW\tA4, *A0\n" : "\tSTW\tA3, *A0\n");
    }
    emitParams(fn);
    std::string params = out_.str();
    out_.str(std::string());

    // 2.10: a function #pragma CODE_SECTION names goes into its section, as TI's cl6x puts it, and its unwind entry into
    // .c6xabi.exidx:<section> - asm6x ties that table to the code section its name ends with
    section_ = fn.codeSection().empty() ? std::string(".text") : fn.codeSection();
    out_ << sectionLine();
    // an interrupt service routine: its entry at the name the program gave, the function itself after it
    if (fn.interrupt() != 0) out_ << interruptEntry(symName(fn.interruptEntry()), symName(fn.symbol()), fn.isStatic(), fn.interrupt() == 2);
    // An inline definition may appear in several translation units, so the
    // linker keeps one rather than rejecting the rest: a weak definition,
    // `.weak` in place of `.global` for TI's assembler.
    if (fn.isInline())       out_ << "\t.weak\t" << symName(fn.symbol()) << "\n";
    else if (!fn.isStatic()) out_ << "\t.global " << symName(fn.symbol()) << "\n";
    out_ << symName(fn.symbol()) << ":\n";
    // A second name for the same code (Function::alias): a label at the same
    // address, not a copy of the body.
    if (!fn.alias().empty()) {
        if (fn.isInline())       out_ << "\t.weak\t" << symName(fn.alias()) << "\n";
        else if (!fn.isStatic()) out_ << "\t.global " << symName(fn.alias()) << "\n";
        out_ << symName(fn.alias()) << ":\n";
    }

    int frame = frame_;
    const std::string early = earlyExit(fn);
    std::ostringstream pro;
    pro.swap(out_);                                        // the prologue, scheduled with the body at -O1 and -O2
    markLine(fn.pos());                                     // -g: the function's own line, as cl6x's first .dwpsn names it
    std::vector<std::string> saved = savedRegs();
    // A leaf whose parameters and locals are all in registers needs no frame at all.
    bool needFrame = frame > 0 || hasCall_ || (optimize_ > 0 ? paramInFrame_ : !fn.params().empty()) || sretSlot_ != 0 ||
                     saved.size() > 1 || fn.hasLandingPads() || fn.isVariadic() || allocaHere_;
    // An odd:even pair saved side by side on an 8-aligned word (A15 is the caller's B15, 8-aligned) goes
    // in one STDW and comes back in one LDDW - one round trip to memory where there were two.
    auto pairAt = [&](std::size_t k) -> bool {
        if (optimize_ <= 0 || k + 1 >= saved.size() || (4 * (k + 1)) % 8 != 0) return false;
        const std::string &hi = saved[k], &lo = saved[k + 1];
        return hi[0] == lo[0] && hi.size() == 3 && lo.size() == 3 && (lo[2] - '0') % 2 == 0 && hi == pairHigh(lo);
    };
    if (needFrame) {
        out_ << "\tSTW\tA15, *B15\n";               // in the caller's word
        out_ << "\tMV\tB15, A15\n";
        // 1.93: the frame is taken before anything is stored in it. The saves came first, below a stack pointer not
        // yet moved, and an interrupt between a save and the move wrote its own frame over B3 (the stress of the
        // timer example: a return to 0x68). The scheduler keeps the order (C6xSched.cpp, the frame and B15).
        spAdjust(-(saveBytes_ + frame + (optimize_ > 0 && (hasCall_ || fn.hasLandingPads() || allocaHere_) ? 8 : 0)));
        for (size_t k = 1; k < saved.size(); k++) {   // a leaf leaves B3 alone
            if (pairAt(k)) { out_ << "\tSTDW\t" << saved[k] << ":" << saved[k + 1] << ", *-A15(" << 4 * (k + 1) << ")\n"; k++; continue; }
            out_ << "\tSTW\t" << saved[k] << ", *-A15(" << 4 * k << ")\n";
        }
    }
    // The globals the planner gave a register: their addresses formed once, here, for the whole body.
    for (std::map<std::string, std::string>::const_iterator g = globalReg_.begin(); g != globalReg_.end(); ++g)
        movSym(g->second.c_str(), g->first);

    pro.swap(out_);
    // The prologue holds no padding, and the frame is decided after the body.
    std::ostringstream epi;
    epi << returnLabel_ << ":\n";
    if (needFrame) {
        for (size_t k = 1; k < saved.size(); k++) {
            if (pairAt(k)) { epi << "\tLDDW\t*-A15(" << 4 * (k + 1) << "), " << saved[k] << ":" << saved[k + 1] << "\n"; k++; continue; }
            epi << "\tLDW\t*-A15(" << 4 * k << "), " << saved[k] << "\n";
        }
        epi << "\tMV\tA15, B15\n";                 // drop the frame: SP = FP
        epi << "\tLDW\t*A15, A15\n\tNOP\t4\n";      // the caller's FP, last
    }
    epi << "\tB\tB3\n\tNOP\t5\n";
    emitVariables(fn);                                      // -g: after the label, outside the scheduled code
    // Scheduled with the body at -O1 and -O2, so a result in flight at its end lands under the return's delay slots.
    bool volatileLost = false;
    const bool withPrologue = optimize_ > 0 && !backendSkipped("pro");
    // What the return leaves live: nothing of A5:A4 for a void function, A4 for a scalar of a word, both otherwise.
    const Type *rt = fn.returns();
    const int result = rt == nullptr ? 2 : rt->isVoid() ? 0 : (!rt->isStructOrUnion() && !rt->isArray() && !isWide(rt) && !inPair(rt) && !inPairWide(rt) && rt->size(target_) <= 4) ? 1 : 2;
    const std::string scheduled = withPrologue ? c6xSchedule(early + pro.str() + params + body + epi.str(), optimize_, &volatileLost, result)
                                               : c6xSchedule(early + params + body + epi.str(), optimize_, &volatileLost, result);
    if (volatileLost && !volatileAsO0_) {
        // Fewer marked accesses left the scheduler than entered it: the function is written again, as at -O0.
        opt::noteDecline("volatile-access-lost", fn.symbol());
        out_.str(std::string());
        optimize_ = fileLevel;
        volatileAsO0_ = true;
        emitFunction(fn);
        volatileAsO0_ = false;
        return;
    }
    if (withPrologue) out_ << scheduled;
    else out_ << pro.str() << scheduled;
    // TI's index entry for a function an exception can pass through - one that calls, so saves B3 - naming the table
    // when there are handlers, holding the word itself when there are none. A function that calls nothing gets no
    // entry, as cl6x gives none: the linker covers the run it sits in with one EXIDX_CANTUNWIND.
    emitExceptionTable(fn);
    char word[16];
    std::snprintf(word, sizeof word, "0x%08x", unwindWord(needFrame));
    const bool states = fn.isNoexcept() || !fn.exceptionSpec().empty();
    bool calls = !callSites().empty() || states;
    for (const std::string &r : savedRegs()) if (r == "B3") calls = true;
    if (calls) { anyExidx_ = true; exidxSections_.insert(section_); }
    if (calls)
        out_ << "\t.sect\t\".c6xabi.exidx:" << section_ << "\"\n\t.align\t4\n\t.ulong\t$EXIDX_FUNC(" << symName(fn.symbol()) << ")\n\t.ulong\t"
             << (callSites().empty() && !states ? std::string(word) : "$EXIDX_EXTAB(\"__c6xabi_extab$" + fn.symbol() + "\")") << "\n" << sectionLine();

    file_ += out_.str();
    out_.str(std::string());
    optimize_ = fileLevel;
}

void Tms6747::run(const Program &program) {
    // [dcl.asm] at namespace scope (1.96): the lines, in the file's order, before the data and the code
    for (const std::string &line : program.fileAsm) file_ += line + "\n";
    for (const Function &fn : program.functions) bodies_[fn.symbol()] = &fn;
    if (inliner_) inliner_->summarize(program);
    emitData(program);
    file_ += out_.str();
    out_.str(std::string());
    for (const Function &fn : program.functions) emitFunction(fn);
    // atomic_flag's exchange, private to the file. One CPU, and no interrupt is taken in a branch's delay slots:
    // the load and the store sit in them. The byte lands in A5 for the last slot.
    // TI's __cregister (1.94): the control registers the file reads and writes, a routine of one MVC for each - as
    // c90 writes them. A read lands in B4 and is in A4 when the branch is taken; a write is done in the branch's
    // delay slots, and A4, the value written, is the routine's value too.
    for (const std::string &r : program.cregisterGets)
        file_ += "\t.text\n__cregister_get_" + r + ":\n\tMVC\t" + r + ", B4\n\tB\tB3\n\tMV\tB4, A4\n\tNOP\t4\n";
    for (const std::string &r : program.cregisterSets)
        file_ += "\t.text\n__cregister_set_" + r + ":\n\tMV\tA4, B4\n\tB\tB3\n\tMVC\tB4, " + r + "\n\tNOP\t4\n";
    if (program.usesFlagExchange)
        file_ += "\t.text\n__cxx1_flag_exchange:\n\tLDBU\t*A4, A5\n||\tB\tB3\n\tSTB\tB4, *A4\n\tNOP\t3\n\tMV\tA5, A4\n";
    emitGlobalVariables(program);
    emitTypes();
    // Dynamic initialisation: the init function's address in .init_array,
    // which the EABI's start-up code - and the VM6747 emulator - walk before
    // main.
    if (!program.initFunction.empty()) {
        out_ << "\t.sect\t\".init_array\"\n\t.align\t4\n\t.word\t" << program.initFunction << "\n";
        file_ += out_.str();
        out_.str(std::string());
    }
    // The personality routine the index entries name by number, which the
    // linker cannot otherwise see them need.
    if (anyExidx_)
    {
        // 2.10: from each index table the file has - one for each section #pragma CODE_SECTION opened, beside .text's: a
        // file whose calling functions all went elsewhere has no .c6xabi.exidx:.text, and asm6x refuses a line naming it
        file_ += "\t.global\t__c6xabi_unwind_cpp_pr3\n";
        for (const std::string &s : exidxSections_)
            file_ += "\t.symdepend\t\"__c6xabi_unwind_cpp_pr3\", \".c6xabi.exidx:" + s + "\"\n";
    }
    if (needsPr2_) file_ += "\t.global\t__c6xabi_unwind_cpp_pr2\n";
    if (needsUnexpected_) file_ += "\t.global\t__cxa_call_unexpected\n";
    sink_ << tiExternals(tiSpelling(file_));
}
