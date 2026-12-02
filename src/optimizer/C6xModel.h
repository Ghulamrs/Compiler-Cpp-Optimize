#pragma once

// The C6000 machine model the text passes share: a parsed line, the scheduler's view of an instruction, an execute
// packet being filled, and the readers of the ISA - delay slots, units, cross paths - written once in C6xSched.cpp
// and read by the software pipeliner in C6xPipe.cpp.

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace c6x {

enum { UL = 1, US = 2, UD = 4, UM = 8 };   // the units, as a bitmask

// Every edit of the text - a line copied, or assigned over another - counted, for liveness to tell it is stale.
extern thread_local std::uint64_t textEdits;

struct LineFields {
    std::string raw;
    bool instr = false;
    bool verbatim = false;              // scheduled already: printed as it stands, never rescheduled
    std::string pred;                   // "A1" or "!A1", read as A1
    std::string mnem;
    std::vector<std::string> ops;
    std::uint64_t liveOut = ~0ull;      // the registers live at the end of this line's block
    std::uint64_t liveIn = ~0ull;       // and at its start
};

// A line of the text; an assignment over one, or a copy of one, is an edit, which is how a vector of them is edited.
struct Line : LineFields {
    Line() = default;
    Line(Line &&) = default;
    Line(const Line &o) : LineFields(o) { textEdits++; }
    Line &operator=(const Line &o) { LineFields::operator=(o); textEdits++; return *this; }
    Line &operator=(Line &&o) { LineFields::operator=(std::move(o)); textEdits++; return *this; }
};

// One instruction as the scheduler sees it: what it reads and writes, its
// latency, the units it has a form on, its side and cross path, its memory
// access, and the edges from the earlier instructions it must follow.
struct Node {
    Line line;
    std::uint64_t reads = 0, writes = 0;
    std::uint64_t stepped = 0;          // the address register a `*R++` or `*R--` access writes, in E1 rather than at its latency
    int lat = 1;
    int late = 0;                       // the cycles after issue its sources are still read, and its unit held
    std::uint64_t early = 0;            // the register a double result lands in one cycle before its latency: its low word
    unsigned units = 0;                 // a bitmask of UL, US, UD, UM; 0 for a form the table does not know
    int side = -1;                      // 0 A, 1 B, -1 either (a branch to a label)
    int cross = -1;                     // the cross path used, by the side that reads: 0 1X, 1 2X, -1 none
    bool mem = false, store = false;
    bool vol = false;                   // a volatile access: kept in its order among the others (volatileAccess)
    int tpath = -1;                     // a load's or store's data path: the data register's side
    std::string memBase; long memOff = 0; int memSize = 0; bool memFrame = false;
    bool priv = false;                  // a frame slot no pointer reaches (kPrivateMark)
    bool frameBased = false;            // the address names A15, read or not
    int ptrBase = -1; long ptrOff = 0;  // `*R`, `*+R(k)`, `*-R(k)`: R's bit, and k (signed); -1 for any other form
    int rootReg = -1, rootVer = 0; long rootOff = 0;   // the address as a register's value in the block, plus bytes
    long objOff = 0, objSize = 0;       // the local object the address lies in (kObjectMark), its bytes at A15 - objOff; size 0 none
    bool branch = false, call = false;
    std::vector<std::pair<int, int> > preds;   // (earlier node, the least distance in cycles)
    int issue = -1, height = 0;
};

// The packet being filled at one cycle: the units taken on each side, the
// cross paths, the data paths, the registers written and the branch.
struct Packet {
    bool unit[2][4] = { { false, false, false, false }, { false, false, false, false } };
    bool held[2][4] = { { false, false, false, false }, { false, false, false, false } };   // by an earlier cycle's DP instruction
    bool cross[2] = { false, false }, tpath[2] = { false, false };
    std::uint64_t writes = 0;
    bool branch = false, alone = false;
    int count = 0;
    std::vector<const Node *> members;
};

bool startsWith(const std::string &s, const char *p);
bool endsWith(const std::string &s, const char *p);
int delaySlots(const std::string &m);
int lateReads(const std::string &m);
bool lowWordFirst(const std::string &m);
Line parse(const std::string &raw);
Line make(const std::string &mnem, const std::string &a, const std::string &b = "", const std::string &c = "");
Line rebuilt(const std::string &mnem, const std::vector<std::string> &ops, const std::string &pred = "");
void registersIn(const std::string &op, std::vector<std::string> &out);
bool isStore(const std::string &m);
bool isLoad(const std::string &m);
// **A volatile access carries a mark in its memory operand** - `LDW *A4!v, A4` - from the backend to the end of the
// scheduling, where it is taken off (1.72). The mark is in the operand so that every rewrite that keeps the operand keeps
// it, and a pass that looks for an operand's exact spelling does not find a marked one: it leaves the access alone.
// What a pass may still do with a marked line is move it within its block, among instructions it does not depend on;
// what none may do is drop it, merge it with another, or run it more or fewer times than the program does.
extern const char *const kVolatileMark;
bool volatileAccess(const Line &l);
// **A local scalar no pointer can reach carries a mark in its frame operand too** - `LDW *-A15(56)!p, A4` - where the
// backend knows its address is never formed (Tms6747::privateSlot): a store through a pointer cannot change it.
extern const char *const kPrivateMark;
bool privateAccess(const Line &l);
// **A local object's address carries the object's bytes on its A15** - `SUBAW A15!o232_64, 58, A4`, the 64 bytes at
// A15 - 232 (Tms6747::localAddr). What is reached from it lies in them, so the pipeliner's address forms take it as an
// object of its own, apart from another whose bytes are apart. Only the address is marked, never an access.
extern const char *const kObjectMark;
bool objectMarked(const std::string &op, long &off, long &size);   // A15 with the mark, and its bytes
std::string withoutMarks(std::string op);                         // every mark off
// Whether register X holds a constant every way to line `at` agrees on, and which (C6xSched.cpp).
bool constantAt(const std::vector<Line> &v, std::size_t at, const std::string &X, long &k);
char sideOf(const std::string &r);
int sideIndex(const std::string &r);
std::uint64_t bitOf(const std::string &r);
std::uint64_t maskOf(const std::vector<std::string> &regs);
void readsAndWrites(const Line &l, std::vector<std::string> &reads, std::vector<std::string> &writes);
bool has(const std::vector<std::string> &v, const std::string &r);
bool isNumber(const std::string &s);
bool isLabel(const Line &l);
std::string labelName(const Line &l);
bool isBranch(const std::string &m);
bool blockEnd(const Line &l);
bool isCall(const Line &l, const std::set<std::string> &labels);
void computeLiveness(std::vector<Line> &v);
// The liveness of this text, recomputed first where an edit since makes it stale - unless a LivenessHeld is open.
std::uint64_t liveOutAt(const std::vector<Line> &v, std::size_t i);
std::uint64_t liveInAt(const std::vector<Line> &v, std::size_t i);
// A pass that vouches its edits only shrink liveness reads it as computed; CPP11_C6XLIVECHECK=1 checks that it does.
struct LivenessHeld {
    LivenessHeld(const std::vector<Line> &v, const char *pass);
    ~LivenessHeld();
    const char *outer;
};
// **Where each label of a text stands and how many instructions name it**, for the loop passes that ask it of every
// conditional branch: asked by scanning the text, a switch's chain of 16384 compares took minutes. Like the liveness, a
// cache of one text, rebuilt by refresh where the text has been edited since.
struct LabelIndex {
    void refresh(const std::vector<Line> &v);
    // The last line before i that is the label name; none where there is no such line.
    std::size_t lastBefore(const std::string &name, std::size_t i, std::size_t none) const;
    // How many operands of the instructions are the label name: 0 for a name no line labels.
    int uses(const std::string &name) const;
    const Line *data = nullptr;
    std::size_t size = 0;
    std::uint64_t edits = ~0ull;
    std::map<std::string, std::vector<std::size_t> > at;
    std::map<std::string, int> named;
};
int accessSize(const std::string &m);
std::string renamed(const std::string &op, const std::string &from, const std::string &to);
int crossings(const Line &l);
unsigned unitsFor(const Line &l);
Node makeNode(const Line &l, const std::set<std::string> &labels);
bool fits(const Packet &p, const Node &n);
void add(Packet &p, const Node &n);
bool passThrough(const Line &l, const std::set<std::string> &named);
std::string steppedRegister(const Line &l, long &by);
std::string pairOf(const std::string &lo, const std::string &hi);
bool legalForm(Line &r);

// The software pipeliner (C6xPipe.cpp): the innermost counted loops of the text rewritten as verbatim lines.
void pipelineLoops(std::vector<Line> &v);

}   // namespace c6x
