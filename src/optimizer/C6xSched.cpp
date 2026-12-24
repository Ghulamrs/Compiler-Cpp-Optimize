// The C6000 passes over one function's text: the -O0 NOPs are dropped, the sequential program is rewritten
// by the peepholes under a liveness of its blocks, and each block is list-scheduled into execute packets,
// the delay slots of its branch filled, and padded to the hazards that remain.

#include "C6xSched.h"
#include "C6xModel.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <set>
#include <sstream>
#include <vector>

bool skipped(const char *pass);   // CPP11_C6XSKIP, below

namespace c6x {

bool startsWith(const std::string &s, const char *p) { return s.compare(0, std::string(p).size(), p) == 0; }
// Whether a line of finished text is a packet's second or later member: it begins with the parallel bars. A C name
// that is also a register's is written ||B3|| (TI's escape, cpp11 2.4 and c90 1.19), and its label `||B3||:` begins
// with two bars as well - that is a name, as asm6x's quoted_name reads it (bars, a name, bars, nothing between), and
// never a member. Every pass that reads `||` at a line's start asks here, so such a label cannot be drawn into the
// packet before it, whatever stands between them.
bool packetMember(const std::string &raw) {
    if (raw.compare(0, 2, "||") != 0) return false;
    if (raw.size() < 3 || !(std::isalpha(static_cast<unsigned char>(raw[2])) || raw[2] == '_' || raw[2] == '$')) return true;
    std::size_t j = 3;
    while (j < raw.size() && (std::isalnum(static_cast<unsigned char>(raw[j])) || raw[j] == '_' || raw[j] == '$' || raw[j] == '.')) j++;
    return raw.compare(j, 2, "||") != 0;       // ||name||: a symbol
}
bool endsWith(const std::string &s, const char *p) {
    std::string q(p);
    return s.size() >= q.size() && s.compare(s.size() - q.size(), q.size(), q) == 0;
}

// Delay slots by mnemonic, as the -O0 backend pads them: the unknown floating
// forms take the longest of their precision rather than none.
int delaySlots(const std::string &m) {
    if (m == "B" || m == "CALLP") return 5;
    if (startsWith(m, "LD")) return 4;
    if (m == "MPYDP") return 9;
    if (m == "ADDDP" || m == "SUBDP") return 6;
    if (m == "INTDP" || m == "INTDPU") return 4;
    if (startsWith(m, "CMP") && (endsWith(m, "DP") || endsWith(m, "SP"))) return 1;
    if (m == "SPDP" || m == "ABSDP") return 1;
    if (m == "MPYSP" || m == "ADDSP" || m == "SUBSP") return 3;
    if (m == "INTSP" || m == "INTSPU" || m == "SPTRUNC" || m == "DPTRUNC" || m == "SPINT" || m == "DPINT" || m == "DPSP") return 3;
    if (startsWith(m, "MPY")) return 3;
    if (endsWith(m, "DP")) return 9;
    if (endsWith(m, "SP")) return 3;
    return 0;
}

// The C67x's double-precision instructions read a pair's high word after issue - one cycle later for ADDDP, SUBDP, CMPxxDP, MPYSPDP and the DPxx
// conversions, up to three for MPYDP, MPYI and MPYID - and hold their unit that long (SPRUFE8). TI's cycle-accurate simulator: 1.0 + 2.0 by ADDDP
// with A7 zeroed in its packet is 1, 3.0 * 2.0 by MPYDP with A7 zeroed in the next is 0 (tools/c6x-dphazards finds both in a schedule).
int lateReads(const std::string &m) {
    if (m == "MPYDP" || m == "MPYI" || m == "MPYID") return 3;
    if (m == "ADDDP" || m == "SUBDP" || m == "MPYSPDP" || m == "DPSP" || m == "DPINT" || m == "DPTRUNC") return 1;
    return startsWith(m, "CMP") && endsWith(m, "DP") ? 1 : 0;
}

// A double-precision result lands low word first, one cycle before the high word its delay slots count to (SPRUFE8, and SIM6747's table:
// INTDP writes dst_l in E4 and dst_h in E5, ADDDP in E6 and E7, MPYDP in E9 and E10, SPDP in E1 and E2). So whatever was written to that
// low register before it has to have landed a cycle sooner than the two latencies alone say: `LDBU *m, A4` and, a cycle on,
// `INTDP A16, A5:A4` were issued a cycle apart with five cycles each, and the load and the low word reached A4 together - two results in
// one register in one cycle (SPRUFE8 3.8.8), which sim6747 stops on: cpp-table's main at -O2 (1.65).
bool lowWordFirst(const std::string &m) {
    return m == "INTDP" || m == "INTDPU" || m == "SPDP" || m == "ADDDP" || m == "SUBDP" || m == "MPYDP" || m == "MPYSPDP" ||
           m == "MPYSP2DP" || m == "MPYID" || m == "ABSDP" || m == "RCPDP" || m == "RSQRDP";
}

Line parse(const std::string &raw) {
    Line l;
    l.raw = raw;
    if (raw.empty() || raw[0] != '\t') return l;        // a label, or blank
    std::size_t i = 1;
    if (i < raw.size() && raw[i] == '[') {
        std::size_t close = raw.find(']', i);
        if (close == std::string::npos) return l;
        l.pred = raw.substr(i + 1, close - i - 1);
        i = close + 1;
        while (i < raw.size() && raw[i] == '\t') i++;
    }
    if (i >= raw.size() || !std::isupper(static_cast<unsigned char>(raw[i]))) return l;   // a directive
    std::size_t tab = raw.find('\t', i);
    l.mnem = raw.substr(i, tab == std::string::npos ? std::string::npos : tab - i);
    if (tab != std::string::npos) {
        std::string rest = raw.substr(tab + 1);
        std::size_t at = 0;
        while (at <= rest.size()) {
            std::size_t comma = rest.find(", ", at);
            l.ops.push_back(rest.substr(at, comma == std::string::npos ? std::string::npos : comma - at));
            if (comma == std::string::npos) break;
            at = comma + 2;
        }
    }
    l.instr = true;
    return l;
}

Line make(const std::string &mnem, const std::string &a, const std::string &b, const std::string &c) {
    std::string raw = "\t" + mnem + "\t" + a;
    if (!b.empty()) raw += ", " + b;
    if (!c.empty()) raw += ", " + c;
    return parse(raw);
}

// An instruction rebuilt from its parts, every operand kept, and the predicate with it.
Line rebuilt(const std::string &mnem, const std::vector<std::string> &ops, const std::string &pred) {
    std::string raw = "\t" + (pred.empty() ? std::string() : "[" + pred + "]\t") + mnem;
    for (std::size_t o = 0; o < ops.size(); o++) raw += (o == 0 ? "\t" : ", ") + ops[o];
    return parse(raw);
}

// `|` too: a C name that is also a register's, written ||B3|| as TI writes it, is a symbol and no register is in it.
bool isNameChar(char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '$' || c == '.' || c == '|'; }

// The registers an operand names: A0-A31 and B0-B31 as whole words, so a
// label or symbol that happens to contain one is not counted.
void registersIn(const std::string &op, std::vector<std::string> &out) {
    for (std::size_t i = 0; i < op.size(); i++) {
        if ((op[i] != 'A' && op[i] != 'B') || (i > 0 && isNameChar(op[i - 1]))) continue;
        std::size_t j = i + 1;
        while (j < op.size() && std::isdigit(static_cast<unsigned char>(op[j]))) j++;
        if (j == i + 1 || (j < op.size() && isNameChar(op[j]))) continue;
        out.push_back(op.substr(i, j - i));
        i = j - 1;
    }
}

bool isStore(const std::string &m) { return startsWith(m, "ST"); }
bool isLoad(const std::string &m) { return startsWith(m, "LD"); }
const char *const kVolatileMark = "!v";
const char *const kPrivateMark = "!p";
bool privateAccess(const Line &l) {
    if (!l.instr) return false;
    for (std::size_t o = 0; o < l.ops.size(); o++) if (l.ops[o].find(kPrivateMark) != std::string::npos) return true;
    return false;
}
bool volatileAccess(const Line &l) {
    if (!l.instr) return false;
    for (std::size_t o = 0; o < l.ops.size(); o++) if (l.ops[o].find(kVolatileMark) != std::string::npos) return true;
    return false;
}
const char *const kObjectMark = "!o";
bool objectMarked(const std::string &op, long &off, long &size) {
    if (op.compare(0, 5, "A15!o") != 0) return false;
    const std::size_t u = op.find('_', 5);
    if (u == std::string::npos || u == 5 || u + 1 >= op.size()) return false;
    for (std::size_t k = 5; k < op.size(); k++) if (k != u && !std::isdigit(static_cast<unsigned char>(op[k]))) return false;
    off = std::atol(op.c_str() + 5);
    size = std::atol(op.c_str() + u + 1);
    return size > 0;
}
std::string withoutMarks(std::string op) {
    for (const char *mk : { kVolatileMark, kPrivateMark }) {
        const std::string m = mk;
        for (std::size_t at = op.find(m); at != std::string::npos; at = op.find(m, at)) op.erase(at, m.size());
    }
    // !o, then the displacement, `_` and the size
    for (std::size_t at = op.find(kObjectMark); at != std::string::npos; at = op.find(kObjectMark, at + 1)) {
        std::size_t e = at + 2, d1 = 0, d2 = 0;
        while (e < op.size() && std::isdigit(static_cast<unsigned char>(op[e]))) { e++; d1++; }
        if (d1 == 0 || e >= op.size() || op[e] != '_') continue;
        e++;
        while (e < op.size() && std::isdigit(static_cast<unsigned char>(op[e]))) { e++; d2++; }
        if (d2 == 0) continue;
        op.erase(at, e - at);
        at = at == 0 ? 0 : at - 1;
    }
    return op;
}

// A register's file: 'A' or 'B', or 0 for anything else.
char sideOf(const std::string &r) { return r.size() >= 2 && (r[0] == 'A' || r[0] == 'B') && std::isdigit(static_cast<unsigned char>(r[1])) ? r[0] : 0; }
int sideIndex(const std::string &r) { return sideOf(r) == 'B' ? 1 : 0; }

// A register as one bit of a 64-bit set: A0-A31 low, B0-B31 high.
std::uint64_t bitOf(const std::string &r) {
    if (!sideOf(r)) return 0;
    int n = std::atoi(r.c_str() + 1);
    if (n < 0 || n > 31) return 0;
    return 1ull << (n + (r[0] == 'B' ? 32 : 0));
}
std::uint64_t maskOf(const std::vector<std::string> &regs) {
    std::uint64_t m = 0;
    for (std::size_t i = 0; i < regs.size(); i++) m |= bitOf(regs[i]);
    return m;
}
std::uint64_t maskOf(const char *const *names, std::size_t n) {
    std::uint64_t m = 0;
    for (std::size_t i = 0; i < n; i++) m |= bitOf(names[i]);
    return m;
}

// What the instruction reads and writes: the last operand is the destination
// unless it is memory (a store) or a branch target, and MVKH keeps its low half.
void readsAndWrites(const Line &l, std::vector<std::string> &reads, std::vector<std::string> &writes) {
    if (!l.pred.empty()) reads.push_back(l.pred[0] == '!' ? l.pred.substr(1) : l.pred);
    if (l.ops.empty()) return;
    bool hasDest = !isStore(l.mnem) && l.mnem != "B" && l.mnem != "NOP" && l.ops.back()[0] != '*';
    std::size_t n = hasDest ? l.ops.size() - 1 : l.ops.size();
    for (std::size_t i = 0; i < n; i++) registersIn(l.ops[i], reads);
    for (std::size_t i = 0; i < l.ops.size(); i++)      // `*R++`, `*R--`: the access writes its address register too
        if (l.ops[i][0] == '*' && (l.ops[i].find("++") != std::string::npos || l.ops[i].find("--") != std::string::npos)) registersIn(l.ops[i], writes);
    if (!hasDest) return;
    registersIn(l.ops.back(), writes);
    if (l.mnem == "MVKH" || l.mnem == "ADDK") registersIn(l.ops.back(), reads);
}

// The address register a `*R++(k)` or `*R--(k)` operand steps, and by how many bytes (signed), or "" for none.
std::string steppedRegister(const Line &l, long &by) {
    by = 0;
    for (std::size_t i = 0; i < l.ops.size(); i++) {
        const std::string &m = l.ops[i];
        std::size_t p = m.find("++");
        if (m.empty() || m[0] != '*' || (p == std::string::npos && (p = m.find("--")) == std::string::npos)) continue;
        std::vector<std::string> regs;
        registersIn(m, regs);
        if (regs.size() != 1) return "";
        std::size_t open = m.find('(', p);
        by = open == std::string::npos ? 1 : std::atol(m.substr(open + 1).c_str());
        if (m[p] == '-') by = -by;
        return regs[0];
    }
    return "";
}

bool has(const std::vector<std::string> &v, const std::string &r) {
    for (std::size_t i = 0; i < v.size(); i++) if (v[i] == r) return true;
    return false;
}

bool isNumber(const std::string &s) {
    std::size_t i = s.size() > 1 && s[0] == '-' ? 1 : 0;
    if (i >= s.size()) return false;
    for (; i < s.size(); i++) if (!std::isdigit(static_cast<unsigned char>(s[i]))) return false;
    return true;
}

bool isLabel(const Line &l) { return !l.instr && !l.raw.empty() && l.raw[0] != '\t'; }
std::string labelName(const Line &l) { return l.raw.substr(0, l.raw.find(':')); }
// CALLP is a branch that ends its block too, and a call: A4's rule that no push/pop pair spans a call rests on it.
bool isBranch(const std::string &m) { return m == "B" || m == "CALLP"; }
bool blockEnd(const Line &l) { return !l.instr || isBranch(l.mnem); }

// ----- the calls, the returns and what they read and write -----

const char *const kArgRegs[] = { "A3", "A4", "A5", "B4", "B5", "A6", "A7", "B6", "B7", "A8", "A9", "B8", "B9",
                                 "A10", "A11", "B10", "B11", "A12", "A13", "B12", "B13", "B3", "A15", "B15", "B14" };
const char *const kExitRegs[] = { "A10", "A11", "A12", "A13", "A14", "A15", "B3", "B10", "B11", "B12", "B13", "B14", "B15" };
// **What the function returns is live where it returns, and no more** (cpp11 1.89): A5:A4 unless the backend says the
// result is one word (A4) or none (c6xSchedule's `result`). A void function's loop that formed an address in A5 kept
// the ADD, A5 "read by the return", and the access through it could not take the offset.
thread_local std::uint64_t exitResult = (1ull << 4) | (1ull << 5);

// The registers a call reads (the EABI's argument registers, A3 the hidden result pointer, B3, the stack pointers) and clobbers.
std::uint64_t callReads() { return maskOf(kArgRegs, sizeof kArgRegs / sizeof kArgRegs[0]); }
std::uint64_t callWrites() {
    std::uint64_t m = 0;
    for (int n = 0; n < 32; n++) if (n <= 9 || n >= 16) m |= (1ull << n) | (1ull << (n + 32));
    return m;
}
std::uint64_t exitLive() { return maskOf(kExitRegs, sizeof kExitRegs / sizeof kExitRegs[0]) | exitResult; }

// A branch to a symbol that is no label of this text, or through a register other than B3, is a call.
bool isCall(const Line &l, const std::set<std::string> &labels) {
    if (l.mnem == "CALLP") return true;
    if (l.mnem != "B" || l.ops.empty()) return false;
    if (sideOf(l.ops[0])) return l.ops[0] != "B3";
    return labels.count(l.ops[0]) == 0 && !startsWith(l.ops[0], "L$return$") && !startsWith(l.ops[0], "L.return.");
}
bool isReturn(const Line &l, const std::set<std::string> &labels) {
    if (l.mnem != "B" || l.ops.empty()) return false;
    if (sideOf(l.ops[0])) return l.ops[0] == "B3";
    return labels.count(l.ops[0]) == 0 && (startsWith(l.ops[0], "L$return$") || startsWith(l.ops[0], "L.return."));
}

// ----- liveness over the blocks -----

// **The guard.** Liveness is a cache of one text: it keeps the text's buffer, its length and the edit count it was
// computed at, and a question asked of it after an edit recomputes it first - so a pass that removes a definition and
// then asks whether a register is free cannot read the answer from before the removal (numberValues, 2026-10-07).
thread_local std::uint64_t textEdits = 0;
namespace {
struct LiveStamp { const Line *data = nullptr; std::size_t size = 0; std::uint64_t edits = ~0ull; };
thread_local LiveStamp liveStamp;
thread_local const char *heldBy = nullptr;     // the pass inside a LivenessHeld, if any
bool liveCurrent(const std::vector<Line> &v) {
    return liveStamp.data == v.data() && liveStamp.size == v.size() && liveStamp.edits == textEdits;
}
// Recompute where stale: the fields are a cache, the vector is never a const object, and nothing but them is written.
void ensureLiveness(const std::vector<Line> &v) {
    if (!liveCurrent(v)) computeLiveness(const_cast<std::vector<Line> &>(v));
}
bool liveChecking() { static const bool on = std::getenv("CPP11_C6XLIVECHECK") != nullptr; return on; }
}   // namespace

LivenessHeld::LivenessHeld(const std::vector<Line> &v, const char *pass) : outer(heldBy) { if (!heldBy) ensureLiveness(v); heldBy = pass; }
LivenessHeld::~LivenessHeld() { heldBy = outer; }

std::uint64_t liveOutAt(const std::vector<Line> &v, std::size_t i) { if (!heldBy) ensureLiveness(v); return v[i].liveOut; }
std::uint64_t liveInAt(const std::vector<Line> &v, std::size_t i) { if (!heldBy) ensureLiveness(v); return v[i].liveIn; }

void LabelIndex::refresh(const std::vector<Line> &v) {
    if (data == v.data() && size == v.size() && edits == textEdits) return;
    at.clear();
    named.clear();
    for (std::size_t i = 0; i < v.size(); i++) if (isLabel(v[i])) at[labelName(v[i])].push_back(i);
    for (std::size_t i = 0; i < v.size(); i++)
        if (v[i].instr) for (std::size_t o = 0; o < v[i].ops.size(); o++) if (at.count(v[i].ops[o])) named[v[i].ops[o]]++;
    data = v.data(); size = v.size(); edits = textEdits;
}
std::size_t LabelIndex::lastBefore(const std::string &name, std::size_t i, std::size_t none) const {
    std::map<std::string, std::vector<std::size_t> >::const_iterator it = at.find(name);
    if (it == at.end()) return none;
    std::vector<std::size_t>::const_iterator k = std::lower_bound(it->second.begin(), it->second.end(), i);
    return k == it->second.begin() ? none : *(k - 1);
}
int LabelIndex::uses(const std::string &name) const {
    std::map<std::string, int>::const_iterator it = named.find(name);
    return it == named.end() ? 0 : it->second;
}

// Every line takes the registers live at the end of its block: a label or a
// directive opens a block, a branch closes one, a call reads its arguments
// and clobbers the caller-saved registers, and a return leaves the exit set.
void computeLiveness(std::vector<Line> &v) {
    std::set<std::string> labels;
    for (std::size_t i = 0; i < v.size(); i++) if (isLabel(v[i])) labels.insert(labelName(v[i]));
    std::vector<std::size_t> starts;                       // the first line of each block
    for (std::size_t i = 0; i < v.size(); i++)
        if (i == 0 || isLabel(v[i]) || !v[i].instr || blockEnd(v[i - 1])) starts.push_back(i);
    std::size_t nb = starts.size();
    std::map<std::string, std::size_t> blockOfLabel;
    for (std::size_t b = 0; b < nb; b++) if (isLabel(v[starts[b]])) blockOfLabel[labelName(v[starts[b]])] = b;
    std::vector<std::uint64_t> use(nb, 0), def(nb, 0), in(nb, 0), out(nb, 0);
    std::vector<std::vector<std::size_t> > succ(nb);
    std::vector<bool> exits(nb, false), unknown(nb, false);
    for (std::size_t b = 0; b < nb; b++) {
        std::size_t end = b + 1 < nb ? starts[b + 1] : v.size();
        bool fall = true;
        for (std::size_t i = starts[b]; i < end; i++) {
            const Line &l = v[i];
            if (!l.instr) continue;
            std::vector<std::string> reads, writes;
            readsAndWrites(l, reads, writes);
            std::uint64_t r = maskOf(reads), w = maskOf(writes);
            if (isBranch(l.mnem)) {
                if (isCall(l, labels)) { r |= callReads(); w = callWrites(); if (l.mnem == "CALLP") { r &= ~bitOf("B3"); w |= bitOf("B3"); } }
                else if (isReturn(l, labels)) { exits[b] = true; if (l.pred.empty()) fall = false; }      // `[P] B B3` goes on where P is not set
                else if (labels.count(l.ops[0])) { succ[b].push_back(blockOfLabel[l.ops[0]]); if (l.pred.empty()) fall = false; }
                else { unknown[b] = true; if (l.pred.empty()) fall = false; }
            }
            use[b] |= r & ~def[b];
            if (l.pred.empty()) def[b] |= w;
        }
        if (fall && b + 1 < nb) succ[b].push_back(b + 1);
    }
    bool changed = true;
    while (changed) {
        changed = false;
        for (std::size_t b = nb; b-- > 0;) {
            std::uint64_t o = exits[b] ? exitLive() : 0;
            if (unknown[b] || v[starts[b]].verbatim) o = ~0ull;
            for (std::size_t k = 0; k < succ[b].size(); k++) o |= in[succ[b][k]];
            std::uint64_t n = v[starts[b]].verbatim ? ~0ull : use[b] | (o & ~def[b]);
            if (o != out[b] || n != in[b]) { out[b] = o; in[b] = n; changed = true; }
        }
    }
    for (std::size_t b = 0; b < nb; b++) {
        std::size_t end = b + 1 < nb ? starts[b + 1] : v.size();
        for (std::size_t i = starts[b]; i < end; i++) { v[i].liveOut = out[b]; v[i].liveIn = in[b]; }
    }
    liveStamp.data = v.data(); liveStamp.size = v.size(); liveStamp.edits = textEdits;
}

// What line j says of reg on the straight path from i: 1 dead (overwritten
// first, or dead at the block's end), 0 live (a directive too), -1 go on; only
// a non-instruction, a CALLP or B, or a line using reg can answer.
int deadAt(const std::vector<Line> &v, std::size_t i, std::size_t j, const std::string &reg) {
    if (!v[j].instr) return isLabel(v[j]) && (v[i].liveOut & bitOf(reg)) == 0 ? 1 : 0;
    // A line that does not spell the register neither reads nor writes it, and this question is asked of every line.
    if (!isBranch(v[j].mnem) && v[j].raw.find(reg) == std::string::npos) return -1;
    std::vector<std::string> reads, writes;
    readsAndWrites(v[j], reads, writes);
    if (has(reads, reg)) return 0;
    if (v[j].mnem == "CALLP") {
        if (callReads() & bitOf(reg)) return 0;                  // a call: its arguments
        return (callWrites() & bitOf(reg)) || reg == "B3" || (v[j].liveOut & bitOf(reg)) == 0 ? 1 : 0;
    }
    if (v[j].mnem == "B") {
        if (sideOf(v[j].ops[0]) ? v[j].ops[0] != "B3" : !startsWith(v[j].ops[0], "L$") && !startsWith(v[j].ops[0], "L.")) {
            if (callReads() & bitOf(reg)) return 0;              // a call: its arguments
            if (callWrites() & bitOf(reg)) return 1;             // clobbered by the callee
        }
        return (v[j].liveOut & bitOf(reg)) == 0 ? 1 : 0;
    }
    if (has(writes, reg) && v[j].pred.empty()) return 1;
    return -1;
}

// Whether reg is overwritten before it is read on the straight path from i, or
// is not live where the block ends; a directive ends the path and answers no.
bool deadAfterAsComputed(const std::vector<Line> &v, std::size_t i, const std::string &reg) {
    for (std::size_t j = i + 1; j < v.size(); j++) {
        const int at = deadAt(v, i, j, reg);
        if (at >= 0) return at == 1;
    }
    return (v[i].liveOut & bitOf(reg)) == 0;
}

// A dead answer given inside a LivenessHeld, which CPP11_C6XLIVECHECK=1 holds to the held pass's vow: a "dead" the
// current text would answer "live" to stops the compiler.
bool heldDeadAnswer(const std::vector<Line> &v, std::size_t i, const std::string &reg, const bool dead) {
    if (dead && liveChecking() && !liveCurrent(v)) {
        const std::uint64_t edits = textEdits;
        const LiveStamp stamp = liveStamp;
        std::vector<Line> now(v);
        computeLiveness(now);
        const bool really = deadAfterAsComputed(now, i, reg);
        textEdits = edits; liveStamp = stamp;
        if (!really) {
            std::fprintf(stderr, "cpp11: liveness held by %s is stale: %s is live after line %zu,%s\n", heldBy, reg.c_str(), i, v[i].raw.c_str());
            std::abort();
        }
    }
    return dead;
}

// The question every pass asks, of liveness that is current - or, inside a LivenessHeld, as it was computed.
bool deadAfter(const std::vector<Line> &v, std::size_t i, const std::string &reg) {
    if (!heldBy) { ensureLiveness(v); return deadAfterAsComputed(v, i, reg); }
    return heldDeadAnswer(v, i, reg, deadAfterAsComputed(v, i, reg));
}

// MVKL then MVKH of a constant that fits sixteen signed bits is one MVK. One pass, the lines kept slid down over the
// MVKHs dropped: erasing each from the middle moved every line after it, once for each - quadratic on a long block.
void foldMvk(std::vector<Line> &v) {
    std::size_t w = 0, r = 0;   // v[0, w) the text so far; v[r] the next line to read
    while (r < v.size()) {
        if (r + 1 < v.size()) {
            const Line &a = v[r], &b = v[r + 1];
            if (a.mnem == "MVKL" && b.mnem == "MVKH" && a.ops.size() == 2 && a.ops == b.ops && isNumber(a.ops[0])) {
                const long k = std::atol(a.ops[0].c_str());
                if (k >= -32768 && k <= 32767) {
                    Line mvk = make("MVK", a.ops[0], a.ops[1]);
                    v[w++] = std::move(mvk);
                    r += 2;
                    continue;
                }
            }
        }
        if (w != r) v[w] = std::move(v[r]);
        w++;
        r++;
    }
    v.erase(v.begin() + static_cast<long>(w), v.end());
}

int accessSize(const std::string &m) {
    if (m == "LDDW" || m == "STDW") return 8;   // LDW ends in DW too
    if (endsWith(m, "W")) return 4;
    if (endsWith(m, "H") || endsWith(m, "HU")) return 2;
    return 1;
}

// A local's address built and used once becomes the *-A15(k) form where k
// fits ucst5 scaled by the access: MVK k,A0; SUB A15,A0,R; LDW *R,D, and
// the SUB A15,k,R spelling of a small k, each with R and A0 dead after.
void foldFrame(std::vector<Line> &v) {
    LivenessHeld held(v, "foldFrame");   // It removes only definitions of A0 and of an address register, each dead where it goes.
    for (std::size_t i = 0; i + 1 < v.size(); i++) {
        if ((v[i].mnem != "SUB" && v[i].mnem != "SUBAW") || v[i].ops.size() != 3 || withoutMarks(v[i].ops[0]) != "A15") continue;
        std::string reg = v[i].ops[2];
        long k;
        std::size_t first = i;
        if (v[i].mnem == "SUBAW") { if (!isNumber(v[i].ops[1])) continue; k = 4 * std::atol(v[i].ops[1].c_str()); }
        else if (isNumber(v[i].ops[1])) k = std::atol(v[i].ops[1].c_str());
        else if (v[i].ops[1] == "A0" && i > 0 && v[i - 1].mnem == "MVK" && v[i - 1].ops.size() == 2 &&
                 v[i - 1].ops[1] == "A0" && isNumber(v[i - 1].ops[0]) && deadAfter(v, i, "A0")) {
            k = std::atol(v[i - 1].ops[0].c_str());
            first = i - 1;
        } else continue;
        Line &use = v[i + 1];
        if (!use.instr || use.ops.size() != 2 || !use.pred.empty()) continue;
        bool load = startsWith(use.mnem, "LD") && use.ops[0] == "*" + reg;
        bool store = isStore(use.mnem) && use.ops[1] == "*" + reg;
        if (!load && !store) continue;
        int size = accessSize(use.mnem);
        if (k < 0 || k % size != 0) continue;
        // A load into its own address register consumes the address itself: `LDW *A4, A4`.
        std::vector<std::string> into;
        if (load) registersIn(use.ops[1], into);
        if (!has(into, reg) && !deadAfter(v, i + 1, reg)) continue;
        // Past ucst5, the scaled register offset: MVK k/size, A0; LDW *-A15[A0], D - A0 was dead after anyway.
        const bool far = k / size > 31;
        if (far && (first == i || k / size > 32767)) continue;
        std::string mem = far ? "*-A15[A0]" : "*-A15(" + std::to_string(k) + ")";
        v[i + 1] = load ? make(use.mnem, mem, use.ops[1]) : make(use.mnem, use.ops[0], mem);
        if (far) {
            v[first] = make("MVK", std::to_string(k / size), "A0");
            v.erase(v.begin() + static_cast<long>(i));
        } else {
            v.erase(v.begin() + static_cast<long>(first), v.begin() + static_cast<long>(i) + 1);
            i = first;
        }
    }
}

std::string renamed(const std::string &op, const std::string &from, const std::string &to) {
    std::string out;
    for (std::size_t i = 0; i < op.size();) {
        std::size_t j = i;
        if ((op[i] == 'A' || op[i] == 'B') && (i == 0 || !isNameChar(op[i - 1]))) {
            j = i + 1;
            while (j < op.size() && std::isdigit(static_cast<unsigned char>(op[j]))) j++;
            if (j > i + 1 && (j >= op.size() || !isNameChar(op[j])) && op.substr(i, j - i) == from) {
                out += to;
                i = j;
                continue;
            }
        }
        out += op[i++];
    }
    return out;
}

// Whether operand o of this instruction may come over the cross path: TI's src2 - the second source of the
// arithmetic, either of a commutative one or a compare (asm6x turns them about), the value of a shift or EXT
// (written first) - and never a count, a field instruction's source (EXTU, CLR), or a conversion's.
bool mayCross(const std::string &m, std::size_t o) {
    if (m == "ADD" || m == "AND" || m == "OR" || m == "XOR" || m == "SUB" || startsWith(m, "CMP")) return true;
    if (m == "MV" || m == "NEG" || m == "ABS" || m == "NOT" || m == "SPDP" || m == "INTSP" || m == "INTDP" || m == "SPTRUNC") return true;
    if (m == "SHL" || m == "SHR" || m == "SHRU") return o == 0;
    if (startsWith(m, "MPY") || m == "ADDSP" || m == "SUBSP" || m == "ADDDP" || m == "SUBDP") return o == 1;
    return false;
}

unsigned unitsFor(const Line &l);

// A pair crosses only as the second source of MPYDP, ADDDP or SUBDP - the xdp forms ASM6x's table has (ADDDP and SUBDP on .S alone).
bool pairMayCross(const std::string &m) { return m == "MPYDP" || m == "ADDDP" || m == "SUBDP"; }

// How many of an instruction's source registers sit on the other side from
// its destination - at most one may, over the cross path, and only in a
// position that has a crossed form; 2 answers for anything illegal.
int crossings(const Line &l) {
    if (l.ops.empty() || isStore(l.mnem) || isLoad(l.mnem) || isBranch(l.mnem)) return 0;
    std::vector<std::string> dst;
    registersIn(l.ops.back(), dst);
    if (dst.empty()) return 0;
    int n = 0;
    for (std::size_t o = 0; o + 1 < l.ops.size(); o++) {
        std::vector<std::string> regs;
        registersIn(l.ops[o], regs);
        bool crossed = false;
        for (std::size_t k = 0; k < regs.size(); k++) if (sideOf(regs[k]) != sideOf(dst[0])) crossed = true;
        if (crossed && (!mayCross(l.mnem, o) || (regs.size() > 1 && !pairMayCross(l.mnem)))) return 2;
        if (crossed) n++;
    }
    return n;
}

// The aligned pair `odd:even` the two registers make, lo the even one, or "" where they are not one pair of one side.
std::string pairOf(const std::string &lo, const std::string &hi) {
    if (!sideOf(lo) || sideOf(lo) != sideOf(hi)) return "";
    int a = std::atoi(lo.c_str() + 1), b = std::atoi(hi.c_str() + 1);
    return a % 2 == 0 && b == a + 1 ? hi + ":" + lo : "";
}

// A rebuilt instruction with one legal crossing at most: a commutative one turns its sources about where the first crosses.
bool legalForm(Line &r) {
    const std::string &m = r.mnem;
    const bool commutes = m == "ADD" || m == "AND" || m == "OR" || m == "XOR" || m == "MPYDP" || m == "ADDDP" || m == "MPYSP" || m == "ADDSP" || m == "MPY32" || m == "CMPEQ";
    if (crossings(r) > 1 && commutes && r.ops.size() == 3 && !isNumber(r.ops[0]) && !isNumber(r.ops[1])) {
        std::vector<std::string> ops = r.ops;
        std::swap(ops[0], ops[1]);
        r = rebuilt(m, ops, r.pred);
    }
    return crossings(r) <= 1 && (unitsFor(r) != 0 || isLoad(m) || isStore(m));
}

// A register-to-register instruction whose operands may be renamed: no
// memory operand, and no pair - a half of A5:A4 cannot be renamed alone.
bool renameable(const Line &l) {
    if (!l.instr || isBranch(l.mnem) || isStore(l.mnem) || isLoad(l.mnem) || l.mnem == "ADDK") return false;   // ADDK reads its destination
    for (std::size_t o = 0; o < l.ops.size(); o++) if (l.ops[o].find(':') != std::string::npos || l.ops[o][0] == '*') return false;
    return true;
}

// Whether a memory operand of l steps reg: `*reg++(k)`, `*++reg(k)`, `*reg--`, `*--reg[k]`. The step is a write of reg
// that keeps its old value going, so a reader that steps D is not where D's value dies.
bool stepsAddress(const Line &l, const std::string &reg) {
    for (std::size_t o = 0; o < l.ops.size(); o++) {
        const std::string &op = l.ops[o];
        if (op.empty() || op[0] != '*') continue;
        if (op.find("++") == std::string::npos && op.find("--") == std::string::npos) continue;
        std::vector<std::string> m;
        registersIn(op, m);
        if (!m.empty() && m[0] == reg) return true;
    }
    return false;
}

// **A copy's one reader takes the source itself**, on the straight path: `MV S, D` then the first reader of D, neither
// S nor D written between and D dead after it - across the register files too, where the reader is left with one crossing
// source. And the other way: an instruction whose result is only copied on writes the copy's destination itself.
bool forwardMoves(std::vector<Line> &v) {
    LivenessHeld held(v, "forwardMoves");   // A copy goes only where its destination's old value is read by nobody, its source read later in the same block.
    bool changed = false;
    // The text is v[0, w) then v[r, end): a dropped copy stays in the gap, not
    // erased mid-vector (quadratic); everything asked reads v[w - 1] or
    // v[r, end), as the erased text would stand.
    std::size_t w = 0, r = 0;
    // deadAfter of the text as it stands, asked at line at (r or after). Only CPP11_C6XLIVECHECK's check reads the whole
    // text, so with a gap open it is given the text itself.
    auto deadHere = [&](std::size_t at, const std::string &reg) -> bool {
        const bool dead = deadAfterAsComputed(v, at, reg);
        if (!dead || w == r || !liveChecking()) return heldDeadAnswer(v, at, reg, dead);
        std::vector<Line> text(v.begin(), v.begin() + static_cast<long>(w));
        text.insert(text.end(), v.begin() + static_cast<long>(r), v.end());
        return heldDeadAnswer(text, w + (at - r), reg, dead);
    };
    // Whether the copy at v[r] goes: a self-copy, or its work done by the line before or by its one reader.
    auto goes = [&]() -> bool {
        const Line &mv = v[r];
        if (mv.mnem != "MV" || mv.ops.size() != 2 || !mv.pred.empty()) return false;
        const std::string S = mv.ops[0], D = mv.ops[1];
        if (sideOf(S) && S == D) return true;   // a self-copy
        if (!sideOf(S) || !sideOf(D) || S == "A15" || D == "A15" || S == "B15" || D == "B15") return false;
        // Retarget: the instruction before made S for this copy alone.
        if (w > 0 && renameable(v[w - 1]) && v[w - 1].pred.empty() && v[w - 1].mnem != "MVKH" &&
            !v[w - 1].ops.empty() && v[w - 1].ops.back() == S && deadHere(r, S)) {
            std::vector<std::string> reads, writes;
            readsAndWrites(v[w - 1], reads, writes);
            if (writes.size() == 1) {
                Line p = v[w - 1];
                p.ops.back() = D;
                Line made = rebuilt(p.mnem, p.ops);
                if (crossings(made) <= 1 && unitsFor(made) != 0) {
                    v[w - 1] = made;
                    return true;
                }
            }
        }
        for (std::size_t j = r + 1; j < v.size(); j++) {
            if (blockEnd(v[j])) break;
            std::vector<std::string> reads, writes;
            readsAndWrites(v[j], reads, writes);
            if (has(reads, D)) {
                if (!v[j].pred.empty() || (!has(writes, D) && !deadHere(j, D))) break;
                if (v[j].mnem == "ADDK" || v[j].mnem == "MVKH") break;      // the destination is read too
                if (stepsAddress(v[j], D)) break;      // `*D++(4)` leaves the stepped D for later readers, not S
                Line u = v[j];
                bool pair = false;          // a register pair is odd:even, and a half cannot be renamed alone
                for (std::size_t o = 0; o < u.ops.size(); o++) if (u.ops[o].find(':') != std::string::npos) pair = true;
                if (pair) break;
                const std::size_t last = isStore(u.mnem) || u.mnem == "B" || u.ops.back()[0] == '*' ? u.ops.size() : u.ops.size() - 1;
                for (std::size_t o = 0; o < last; o++) u.ops[o] = renamed(u.ops[o], D, S);
                for (std::size_t o = last; o < u.ops.size(); o++)
                    if (u.ops[o][0] == '*') u.ops[o] = renamed(u.ops[o], D, S);
                Line made = rebuilt(u.mnem, u.ops, u.pred);
                // A memory operand's registers stay on the unit's side; a branch register stays B.
                bool memSide = false;
                for (std::size_t o = 0; o < made.ops.size(); o++)
                    if (made.ops[o][0] == '*') { std::vector<std::string> m; registersIn(made.ops[o], m); if (m.size() > 1 && sideOf(m[0]) != sideOf(m[1])) memSide = true; }
                if (memSide || crossings(made) > 1 || unitsFor(made) == 0 || (made.mnem == "B" && sideOf(made.ops[0]) == 'A')) break;
                v[j] = made;
                return true;
            }
            if (has(writes, D) || has(writes, S)) break;
        }
        return false;
    };
    for (r = 0; r < v.size(); r++) {
        if (goes()) { changed = true; continue; }
        if (w != r) v[w] = std::move(v[r]);
        w++;
    }
    v.erase(v.begin() + static_cast<long>(w), v.end());
    // A copy nothing reads before it is written again.
    w = 0;
    for (r = 0; r < v.size(); r++) {
        const Line &l = v[r];
        if (l.mnem == "MV" && l.ops.size() == 2 && l.pred.empty() && sideOf(l.ops[1]) &&
            l.ops[1] != "A15" && l.ops[1] != "B15" && deadHere(r, l.ops[1])) {
            changed = true;
            continue;
        }
        if (w != r) v[w] = std::move(v[r]);
        w++;
    }
    v.erase(v.begin() + static_cast<long>(w), v.end());
    return changed;
}

// The other half of an aligned pair, and the register it is copied from or to beside this copy: `MV S, L` wants `MV S^1, L^1`.
std::string partner(const std::string &r) {
    if (!sideOf(r)) return "";
    int n = std::atoi(r.c_str() + 1);
    return std::string(1, r[0]) + std::to_string(n ^ 1);
}

// Whether line j reads or writes any of the registers named, the predicate included.
bool touches(const Line &l, const std::vector<std::string> &regs) {
    std::vector<std::string> reads, writes;
    readsAndWrites(l, reads, writes);
    for (std::size_t k = 0; k < regs.size(); k++) if (has(reads, regs[k]) || has(writes, regs[k])) return true;
    return false;
}

// **A pair copied whole is made where the copies go**: `W ..., H:L` then `MV L, X` and `MV H, Y`, Y:X one aligned pair the
// lines between leave alone and L, H dead after the two, writes Y:X itself; and `MV S, L; MV T, H` then the first reader of
// L or H, reading them as the pair H:L and leaving them dead, reads T:S. The backend's A5:A4 result, moved into a temporary.
bool forwardPairMoves(std::vector<Line> &v) {
    LivenessHeld held(v, "forwardPairMoves");   // As forwardMoves, a half at a time - copies of values nobody reads after, the sources read within the block.
    bool changed = false;
    for (std::size_t i = 0; i < v.size(); i++) {
        const Line &w = v[i];
        if (!w.instr || !w.pred.empty() || isStore(w.mnem) || isBranch(w.mnem) || w.mnem == "MVKH" || w.mnem == "ADDK" || w.ops.empty()) continue;
        if (w.ops.back().find(':') == std::string::npos) continue;
        std::vector<std::string> dst, reads, writes;
        registersIn(w.ops.back(), dst);
        readsAndWrites(w, reads, writes);
        if (dst.size() != 2 || writes.size() != 2) continue;
        const std::string H = dst[0], L = dst[1];
        std::size_t mL = 0, mH = 0;
        std::string X, Y;
        std::vector<std::string> halves; halves.push_back(L); halves.push_back(H);
        for (std::size_t j = i + 1; j < v.size() && !blockEnd(v[j]) && (!mL || !mH); j++) {
            const Line &m = v[j];
            if (m.mnem == "MV" && m.ops.size() == 2 && m.pred.empty() && sideOf(m.ops[1])) {
                if (m.ops[0] == L && !mL) { mL = j; X = m.ops[1]; continue; }
                if (m.ops[0] == H && !mH) { mH = j; Y = m.ops[1]; continue; }
            }
            if (touches(m, halves)) break;
        }
        if (!mL || !mH) continue;
        const std::string pair = pairOf(X, Y);
        if (pair.empty() || X == L || X == H || Y == L || Y == H || X == "A15" || X == "B15") continue;
        const std::size_t last = std::max(mL, mH);
        std::vector<std::string> both; both.push_back(X); both.push_back(Y);
        bool ok = deadAfter(v, last, L) && deadAfter(v, last, H);
        for (std::size_t k = i + 1; k < last && ok; k++) if (k != mL && k != mH && touches(v[k], both)) ok = false;
        if (!ok) continue;
        Line r = w;
        r.ops.back() = pair;
        r = rebuilt(r.mnem, r.ops, r.pred);
        if (!legalForm(r)) continue;
        v[i] = r;
        v.erase(v.begin() + static_cast<long>(last));
        v.erase(v.begin() + static_cast<long>(std::min(mL, mH)));
        changed = true;
    }
    for (std::size_t i = 0; i < v.size(); i++) {
        const Line &a = v[i];
        if (!a.instr || a.mnem != "MV" || a.ops.size() != 2 || !a.pred.empty() || !sideOf(a.ops[0]) || !sideOf(a.ops[1])) continue;
        const std::string S = a.ops[0], L = a.ops[1], T = partner(S), H = partner(L);
        if (S == "A15" || S == "B15" || L == "A15" || L == "B15" || T == "A15" || T == "B15" || sideOf(S) != sideOf(T)) continue;
        // The halves keep their places: `MV S, L` with S the odd register of its pair and L the even one of its own
        // would be read as T:S with the two words changed about - a zero held in A19 copied to a pair's low word and
        // the high word from A18 came out as `ADDDP A19:A18` for A17:A16 (the random check's seed 179, cpp11 at -O1).
        if ((std::atoi(S.c_str() + 1) ^ std::atoi(L.c_str() + 1)) & 1) continue;
        std::vector<std::string> four; four.push_back(S); four.push_back(T); four.push_back(L); four.push_back(H);
        std::size_t j = i + 1;
        for (; j < v.size() && !blockEnd(v[j]); j++) {
            const Line &b = v[j];
            if (b.mnem == "MV" && b.ops.size() == 2 && b.pred.empty() && b.ops[0] == T && b.ops[1] == H) break;
            if (touches(b, four)) { j = v.size(); break; }
        }
        // Stopped at a block's end, not at the partner copy: the label there is no copy to remove.
        if (j >= v.size() || blockEnd(v[j])) continue;
        const std::string from = pairOf(std::min(L, H), std::max(L, H)), to = pairOf(std::min(S, T), std::max(S, T));
        if (from.empty() || to.empty()) continue;
        std::size_t r = j + 1;
        for (; r < v.size() && !blockEnd(v[r]); r++) {
            std::vector<std::string> reads, writes;
            readsAndWrites(v[r], reads, writes);
            if (has(reads, L) || has(reads, H)) break;
            if (has(writes, L) || has(writes, H) || has(writes, S) || has(writes, T)) { r = v.size(); break; }
        }
        if (r >= v.size() || !v[r].instr || !v[r].pred.empty()) continue;
        Line u = v[r];
        std::vector<std::string> reads, writes;
        readsAndWrites(u, reads, writes);
        const bool hasDest = !isStore(u.mnem) && u.ops.back()[0] != '*';
        bool ok = u.mnem != "MVKH" && u.mnem != "ADDK", seen = false;
        for (std::size_t o = 0; o + (hasDest ? 1 : 0) < u.ops.size() && ok; o++) {
            if (u.ops[o] == from) { u.ops[o] = to; seen = true; continue; }
            std::vector<std::string> regs;                                      // a half read on its own stays a copy
            registersIn(u.ops[o], regs);
            if (has(regs, L) || has(regs, H)) ok = false;
        }
        const bool overwrites = hasDest && u.ops.back() == from;
        if (!ok || !seen || (!overwrites && (has(writes, L) || has(writes, H)))) continue;
        if (!overwrites && !(deadAfter(v, r, L) && deadAfter(v, r, H))) continue;
        Line nu = rebuilt(u.mnem, u.ops, u.pred);
        if (!legalForm(nu)) continue;
        v[r] = nu;
        v.erase(v.begin() + static_cast<long>(j));
        v.erase(v.begin() + static_cast<long>(i));
        i--;
        changed = true;
    }
    return changed;
}

// **A small constant goes into its one reader**: `MVK k, R` then the first reader of R, R
// dead after, where the reader has a constant form - ADD, AND, OR, XOR and the compares
// take -16..15 in either place, SUB r,k takes 0..31, a shift takes a count of 0..31.
bool forwardConstants(std::vector<Line> &v) {
    LivenessHeld held(v, "forwardConstants");   // A constant goes only where its register is dead after its one reader.
    bool changed = false;
    for (std::size_t i = 0; i < v.size(); i++) {
        const Line &mk = v[i];
        if (mk.mnem != "MVK" || mk.ops.size() != 2 || !mk.pred.empty() || !isNumber(mk.ops[0])) continue;
        const long k = std::atol(mk.ops[0].c_str());
        const std::string R = mk.ops[1];
        for (std::size_t j = i + 1; j < v.size(); j++) {
            if (blockEnd(v[j])) break;
            std::vector<std::string> reads, writes;
            readsAndWrites(v[j], reads, writes);
            if (has(reads, R)) {
                const Line &u = v[j];
                if (!u.pred.empty() || !renameable(u) || u.ops.size() != 3 || (!has(writes, R) && !deadAfter(v, j, R))) break;
                const std::string &m = u.mnem;
                bool ok = false;
                std::vector<std::string> ops = u.ops;
                int at = ops[0] == R ? 0 : ops[1] == R ? 1 : -1;
                if (at < 0 || ops[0] == ops[1] || isNumber(ops[1 - at])) break;
                bool small = k >= -16 && k <= 15, ucst = k >= 0 && k <= 31;
                // A commutative operation takes its constant first, the spelling both assemblers read.
                bool first = m == "ADD" || m == "AND" || m == "OR" || m == "XOR";
                if (first && small) ok = true;
                else if ((m == "CMPEQ" || m == "CMPGT" || m == "CMPLT") && small && at == 0) ok = true;
                else if ((m == "CMPGTU" || m == "CMPLTU") && ucst && at == 0) ok = true;
                else if (m == "SUB" && ucst && at == 1 && crossings(u) == 0) ok = true;
                else if ((m == "SHL" || m == "SHR" || m == "SHRU") && ucst && at == 1) ok = true;
                if (!ok) break;
                if (first && at == 1) { ops[1] = ops[0]; at = 0; }
                ops[static_cast<std::size_t>(at)] = std::to_string(k);
                v[j] = rebuilt(m, ops);
                v.erase(v.begin() + static_cast<long>(i));
                i--;
                changed = true;
                break;
            }
            if (has(writes, R)) break;
        }
    }
    return changed;
}

// **A negated truth read only by a branch flips the branch instead**: `XOR 1, R, P` feeding
// `[P] B` or `[!P] B` next, P dead after the branch, becomes the copy `MV R, P` - or nothing
// where P is R - under the branch of the other sense.
bool flipPredicates(std::vector<Line> &v) {
    LivenessHeld held(v, "flipPredicates");   // The XOR becomes a copy with the same reads and writes, or goes where it read and wrote one register.
    bool changed = false;
    for (std::size_t i = 0; i + 1 < v.size(); i++) {
        const Line &x = v[i];
        if (x.mnem != "XOR" || x.ops.size() != 3 || x.ops[0] != "1" || !sideOf(x.ops[1]) || !x.pred.empty()) continue;
        const std::string R = x.ops[1], P = x.ops[2];
        const Line &b = v[i + 1];
        if (b.mnem != "B" || b.pred.empty() || (b.pred[0] == '!' ? b.pred.substr(1) : b.pred) != P) continue;
        if (!deadAfter(v, i + 1, P)) continue;
        v[i + 1] = rebuilt(b.mnem, b.ops, b.pred[0] == '!' ? b.pred.substr(1) : "!" + b.pred);
        if (R == P) v.erase(v.begin() + static_cast<long>(i));
        else v[i] = make("MV", R, P);
        changed = true;
    }
    return changed;
}

bool passThrough(const Line &l, const std::set<std::string> &named);

// **A branch to a test it has just made goes where that test goes**: `MV X, P; [P] B L` where L's first
// instruction is `MV X, P` again and the next `[P] B M` - the same sense - is taken at L for certain, so it
// goes to M; and `[P] B L` where L is `[P] B M` outright likewise. What `a && b` in a condition leaves behind.
bool threadPredicates(std::vector<Line> &v) {
    std::map<std::string, std::size_t> at;
    for (std::size_t i = 0; i < v.size(); i++) if (isLabel(v[i])) at[labelName(v[i])] = i;
    bool changed = false;
    for (std::size_t i = 0; i < v.size(); i++) {
        Line &b = v[i];
        if (!b.instr || b.mnem != "B" || b.pred.empty() || !at.count(b.ops[0])) continue;
        const Line *mv = i > 0 && v[i - 1].instr && v[i - 1].mnem == "MV" && v[i - 1].ops.size() == 2 &&
                         v[i - 1].pred.empty() && v[i - 1].ops[1] == (b.pred[0] == '!' ? b.pred.substr(1) : b.pred) ? &v[i - 1] : nullptr;
        for (int hops = 0; hops < 8; hops++) {
            std::size_t j = at[b.ops[0]] + 1;
            while (j < v.size() && isLabel(v[j])) j++;
            if (j >= v.size() || !v[j].instr) break;
            if (v[j].mnem == "MV" && mv != nullptr && v[j].ops == mv->ops && v[j].pred.empty()) j++;
            if (j >= v.size() || !v[j].instr || v[j].mnem != "B" || v[j].pred != b.pred || !at.count(v[j].ops[0]) || v[j].ops[0] == b.ops[0]) break;
            b = rebuilt("B", std::vector<std::string>(1, v[j].ops[0]), b.pred);
            changed = true;
        }
    }
    return changed;
}

// A label of the backend's own flow that no branch names any longer - a `shortcut` threaded past, the return
// label of a function whose one return falls into it - ends no block, so the epilogue's `B B3` can be hoisted
// over the body's tail and the tail's results land in its delay slots.
void dropUnnamedLabels(std::vector<Line> &v) {
    std::set<std::string> named;
    for (std::size_t i = 0; i < v.size(); i++) if (v[i].instr) for (std::size_t o = 0; o < v[i].ops.size(); o++) named.insert(v[i].ops[o]);
    std::vector<Line> out;
    for (std::size_t i = 0; i < v.size(); i++) {
        if (isLabel(v[i]) && (passThrough(v[i], named) || (startsWith(labelName(v[i]), "L.return.") && !named.count(labelName(v[i]))))) continue;
        out.push_back(v[i]);
    }
    v.swap(out);
}

// **A short arm is predicated instead of branched over**: `[P] B L; i1..ik; B M; L:` with k at most four
// plain instructions none of which writes P or a stack pointer becomes `[!P] i1..ik; [!P] B M; L:` - the
// arm skipped by its predicate where the branch skipped it, and the branch that skipped it gone; k may be 0.
bool predicateArms(std::vector<Line> &v, bool pipelining) {
    std::set<std::string> labels;
    for (std::size_t i = 0; i < v.size(); i++) if (isLabel(v[i])) labels.insert(labelName(v[i]));
    bool changed = false;
    for (std::size_t i = 0; i < v.size(); i++) {
        const Line &b = v[i];
        if (!b.instr || b.mnem != "B" || b.pred.empty() || !labels.count(b.ops[0])) continue;
        const std::string P = b.pred[0] == '!' ? b.pred.substr(1) : b.pred;
        const std::string sense = b.pred[0] == '!' ? P : "!" + P;
        std::size_t j = i + 1;
        bool ok = true;
        for (; j < v.size() && v[j].instr && !isBranch(v[j].mnem) && ok; j++) {
            const Line &l = v[j];
            if (j - i > 4 || !l.pred.empty() || (!isLoad(l.mnem) && !isStore(l.mnem) && unitsFor(l) == 0)) ok = false;
            std::vector<std::string> reads, writes;
            readsAndWrites(l, reads, writes);
            if (has(writes, P) || has(reads, "B15") || has(writes, "B15") || has(writes, "A15")) ok = false;
        }
        // An arm with nothing after it (c90 1.31): `[P] B L; i1..ik; L:` is `[!P] i1..ik` - `a < b ? a : b` came to
        // this once its other arm was predicated, and kept a branch and its five slots for one move.
        if (ok && j > i + 1 && j < v.size() && isLabel(v[j]) && !skipped("arms1")) {
            bool here = false;
            for (std::size_t m = j; m < v.size() && isLabel(v[m]); m++) if (labelName(v[m]) == b.ops[0]) here = true;
            if (here) {
                for (std::size_t k = i + 1; k < j; k++) v[k] = rebuilt(v[k].mnem, v[k].ops, sense);
                v.erase(v.begin() + static_cast<long>(i));
                i--;
                changed = true;
                continue;
            }
        }
        if (!ok || j >= v.size() || !v[j].instr || v[j].mnem != "B" || !v[j].pred.empty() || !labels.count(v[j].ops[0])) continue;
        // Not a counted loop's own branch back, where loops are pipelined (c90 1.31): `L: test; [P] B end; body; B L;
        // end:` with a body of four lines and a test that loads nothing is a loop - a sieve's inner one, once its store
        // took one line - which is turned round and pipelined, where every line of it under the predicate was six cycles
        // a turn and no loop the pipeliner knows. One whose test reads memory (`while (a[i] < p) i++`) is not pipelined,
        // and is a cycle shorter under the predicate: as before.
        bool counted = false;
        for (std::size_t k = 0; k < i && pipelining && !counted; k++) {
            if (!isLabel(v[k]) || labelName(v[k]) != v[j].ops[0]) continue;
            counted = true;
            for (std::size_t q = k + 1; q < i && counted; q++) if (!v[q].instr || isBranch(v[q].mnem) || isLoad(v[q].mnem)) counted = false;
        }
        if (counted) continue;
        std::size_t m = j + 1;
        bool target = false;
        for (; m < v.size() && isLabel(v[m]); m++) if (labelName(v[m]) == b.ops[0]) target = true;
        if (!target) continue;
        for (std::size_t k = i + 1; k <= j; k++) v[k] = rebuilt(v[k].mnem, v[k].ops, sense);
        v.erase(v.begin() + static_cast<long>(i));
        i--;
        changed = true;
    }
    return changed;
}

// **A switch's short arms are predicated instead of branched to** (c90 1.31): a chain of tests of one register against
// constants that differ - `[MVK c, T]; CMPEQ T, X, P; [P] B Lk`, one after another, then `B E` or the label E - whose
// arms are at most three plain instructions that end at E takes each arm in place of its branch, under P. No two
// tests can hold, so after an arm the tests left are false and the chain ends at E as the arm did; T and P, which the
// tests left then write, must be dead at E, and an arm writes neither them nor X. Only the chain's last arms: one whose
// branch is kept would pay every test after it. A vowel count's six tests were 48 cycles and its arm two branches;
// they are seven cycles and no branch.
bool predicateCaseArms(std::vector<Line> &v) {
    bool changed = false;
    for (int pass = 0; pass < 64; pass++) {
        computeLiveness(v);
        std::map<std::string, std::size_t> at;
        for (std::size_t i = 0; i < v.size(); i++) if (isLabel(v[i])) at[labelName(v[i])] = i;
        auto posOf = [&](std::size_t k) { while (k < v.size() && isLabel(v[k])) k++; return k; };
        bool did = false;
        for (std::size_t i = 0; i < v.size() && !did; i++) {
            struct Test { std::size_t branch; long c; std::string T; std::vector<Line> arm; bool ok; };
            std::vector<Test> tests;
            std::string X, P;
            std::size_t j = i;
            for (;;) {
                std::size_t k = j;
                long c = 0;
                std::string T;
                if (k < v.size() && v[k].instr && !v[k].verbatim && v[k].mnem == "MVK" && v[k].pred.empty() && v[k].ops.size() == 2 && isNumber(v[k].ops[0]) && sideOf(v[k].ops[1])) {
                    T = v[k].ops[1]; c = std::atol(v[k].ops[0].c_str()); k++;
                }
                if (k + 1 >= v.size()) break;
                const Line &cmp = v[k], &br = v[k + 1];
                if (!cmp.instr || cmp.verbatim || cmp.mnem != "CMPEQ" || !cmp.pred.empty() || cmp.ops.size() != 3) break;
                std::string x;
                if (!T.empty()) { if (cmp.ops[0] == T) x = cmp.ops[1]; else if (cmp.ops[1] == T) x = cmp.ops[0]; else break; }
                else { if (!isNumber(cmp.ops[0])) break; c = std::atol(cmp.ops[0].c_str()); x = cmp.ops[1]; }
                const std::string &p = cmp.ops[2];
                if (!sideOf(x) || !sideOf(p) || x == p || x == T || p == T) break;
                if (!br.instr || br.verbatim || br.mnem != "B" || br.pred != p || br.ops.size() != 1 || !at.count(br.ops[0])) break;
                if (tests.empty()) { X = x; P = p; } else if (x != X || p != P) break;
                bool distinct = true;
                for (std::size_t q = 0; q < tests.size(); q++) if (tests[q].c == c || tests[q].T == X || tests[q].T == P) distinct = false;
                if (!distinct) break;
                Test t; t.branch = k + 1; t.c = c; t.T = T; t.ok = false;
                tests.push_back(t);
                j = k + 2;
                // Seventeen is refused below, and so is every chain longer: reading on was the square of a long
                // switch's tests from each of them (16384 case labels at -O1: two seconds became minutes).
                if (tests.size() > 16) break;
            }
            if (tests.size() < 2 || tests.size() > 16 || j >= v.size()) continue;
            std::size_t endPos = 0;
            if (v[j].instr && !v[j].verbatim && v[j].mnem == "B" && v[j].pred.empty() && v[j].ops.size() == 1 && at.count(v[j].ops[0])) endPos = posOf(at[v[j].ops[0]]);
            else if (isLabel(v[j])) endPos = posOf(j);
            else continue;
            if (endPos == 0 || !isLabel(v[endPos - 1])) continue;
            std::uint64_t scratch = bitOf(P);
            for (std::size_t q = 0; q < tests.size(); q++) if (!tests[q].T.empty()) scratch |= bitOf(tests[q].T);
            if (v[endPos - 1].liveIn & scratch) continue;
            for (std::size_t q = 0; q < tests.size(); q++) {
                Test &t = tests[q];
                std::size_t s = posOf(at[v[t.branch].ops[0]]);
                bool ok = true, ended = false;
                for (; s < v.size() && ok && !ended; s++) {
                    const Line &l = v[s];
                    if (s == endPos) { ended = true; break; }
                    if (isLabel(l)) { ended = posOf(s) == endPos; ok = ended; break; }
                    if (!l.instr || l.verbatim) { ok = false; break; }
                    if (l.mnem == "B") { ended = l.pred.empty() && l.ops.size() == 1 && at.count(l.ops[0]) && posOf(at[l.ops[0]]) == endPos; ok = ended; break; }
                    if (isBranch(l.mnem) || !l.pred.empty() || t.arm.size() == 3 || volatileAccess(l) || (!isLoad(l.mnem) && !isStore(l.mnem) && unitsFor(l) == 0)) { ok = false; break; }
                    std::vector<std::string> reads, writes;
                    readsAndWrites(l, reads, writes);
                    if ((maskOf(writes) & (scratch | bitOf(X))) || has(reads, "B15") || has(writes, "B15") || has(writes, "A15")) { ok = false; break; }
                    t.arm.push_back(l);
                }
                t.ok = ok && ended;
            }
            std::size_t from = tests.size();
            while (from > 0 && tests[from - 1].ok) from--;
            if (from == tests.size()) continue;
            std::vector<Line> out;
            std::size_t q = from;
            for (std::size_t k = 0; k < v.size(); k++) {
                if (q < tests.size() && k == tests[q].branch) {
                    for (std::size_t a = 0; a < tests[q].arm.size(); a++) out.push_back(rebuilt(tests[q].arm[a].mnem, tests[q].arm[a].ops, P));
                    q++;
                    continue;
                }
                out.push_back(v[k]);
            }
            v.swap(out);
            did = changed = true;
        }
        if (!did) break;
    }
    return changed;
}

// **A chain of tests is one branch a cycle** (c90 1.31): the same chain - `[MVK c, T]; CMPEQ T, X, P; [P] B Lk` over
// constants that differ - whose arms are not short enough to predicate was eight cycles a test, each branch waiting
// out its five delay slots before the next test began. A branch may stand in the delay slots of another, and no two
// of these can be taken: so the tests go one a cycle, each branch the cycle after its compare, and the five slots
// are paid once, after the last. What runs in the slots of a branch that is taken is the tests after it, which write
// T and P alone: both must be dead at every arm. Where the chain ends in `B D` and a predicate register S is dead at
// every arm and at D, S sums the compares and `[!S] B D` follows the last branch at once. The text is written as
// its packets, which the scheduler passes through. A bytecode loop's fourth case was 28 cycles from its load; it is 10.
void overlapTests(std::vector<Line> &v) {
    computeLiveness(v);
    std::map<std::string, std::size_t> at;
    std::set<std::string> labels;
    for (std::size_t i = 0; i < v.size(); i++) if (isLabel(v[i])) { at[labelName(v[i])] = i; labels.insert(labelName(v[i])); }
    std::vector<Line> out;
    bool changed = false;
    for (std::size_t i = 0; i < v.size(); i++) {
        struct Test { std::size_t mvk, cmp, branch; long c; std::string T; };
        std::vector<Test> tests;
        std::string X, P;
        std::size_t j = i;
        for (;;) {
            std::size_t k = j;
            Test t;
            t.mvk = v.size(); t.c = 0;
            if (k < v.size() && v[k].instr && !v[k].verbatim && v[k].mnem == "MVK" && v[k].pred.empty() && v[k].ops.size() == 2 && isNumber(v[k].ops[0]) && sideOf(v[k].ops[1])) {
                t.T = v[k].ops[1]; t.c = std::atol(v[k].ops[0].c_str()); t.mvk = k; k++;
            }
            if (k + 1 >= v.size()) break;
            const Line &cmp = v[k], &br = v[k + 1];
            if (!cmp.instr || cmp.verbatim || cmp.mnem != "CMPEQ" || !cmp.pred.empty() || cmp.ops.size() != 3) break;
            std::string x;
            if (!t.T.empty()) { if (cmp.ops[0] == t.T) x = cmp.ops[1]; else if (cmp.ops[1] == t.T) x = cmp.ops[0]; else break; }
            else { if (!isNumber(cmp.ops[0])) break; t.c = std::atol(cmp.ops[0].c_str()); x = cmp.ops[1]; }
            const std::string &p = cmp.ops[2];
            if (!sideOf(x) || !sideOf(p) || x == p || x == t.T || p == t.T) break;
            if (!br.instr || br.verbatim || br.mnem != "B" || br.pred != p || br.ops.size() != 1 || !at.count(br.ops[0])) break;
            if (tests.empty()) { X = x; P = p; } else if (x != X || p != P) break;
            bool distinct = t.T != X && t.T != P;
            for (std::size_t q = 0; q < tests.size(); q++) if (tests[q].c == t.c || tests[q].T == x || tests[q].T == p) distinct = false;
            if (!distinct) break;
            t.cmp = k; t.branch = k + 1;
            tests.push_back(t);
            j = k + 2;
        }
        const std::size_t N = tests.size();
        bool ok = N >= 2;
        std::uint64_t scratch = ok ? bitOf(P) : 0;
        for (std::size_t q = 0; q < N; q++) if (!tests[q].T.empty()) scratch |= bitOf(tests[q].T);
        for (std::size_t q = 0; q < N && ok; q++) if (v[at[v[tests[q].branch].ops[0]]].liveIn & scratch) ok = false;
        if (!ok) { out.push_back(v[i]); continue; }
        // The sum: a predicate register dead at every way out.
        std::string S, D;
        if (j < v.size() && v[j].instr && !v[j].verbatim && v[j].mnem == "B" && v[j].pred.empty() && v[j].ops.size() == 1 && at.count(v[j].ops[0])) {
            D = v[j].ops[0];
            static const char *const candidates[] = { "A2", "A1", "A0", "B0", "B1", "B2" };
            for (std::size_t c = 0; c < 6 && S.empty(); c++) {
                const std::string r = candidates[c];
                if (r == X || (scratch & bitOf(r)) || (v[at[D]].liveIn & bitOf(r))) continue;
                bool dead = true;
                for (std::size_t q = 0; q < N && dead; q++) if (v[at[v[tests[q].branch].ops[0]]].liveIn & bitOf(r)) dead = false;
                if (dead) S = r;
            }
        }
        std::vector<std::vector<Line> > cycles(N + 1 + (S.empty() ? 0 : 1));
        for (std::size_t q = 0; q < N; q++) {
            if (q >= 1 && tests[q].mvk < v.size()) cycles[q - 1].push_back(v[tests[q].mvk]);
            cycles[q].push_back(v[tests[q].cmp]);
            cycles[q + 1].push_back(v[tests[q].branch]);
            if (!S.empty()) cycles[q + 1].push_back(q == 0 ? make("MV", P, S) : make("ADD", P, S, S));
        }
        if (!S.empty()) cycles[N + 1].push_back(rebuilt("B", std::vector<std::string>(1, D), "!" + S));
        for (std::size_t c = 0; c < cycles.size() && ok; c++) {
            Packet packet;
            std::vector<Node> nodes;
            nodes.reserve(cycles[c].size());
            for (std::size_t k = 0; k < cycles[c].size() && ok; k++) {
                if (!legalForm(cycles[c][k])) { ok = false; break; }
                nodes.push_back(makeNode(cycles[c][k], labels));
                if (!fits(packet, nodes.back())) ok = false;
                else add(packet, nodes.back());
            }
        }
        if (!ok) { out.push_back(v[i]); continue; }
        if (tests[0].mvk < v.size()) out.push_back(v[tests[0].mvk]);
        for (std::size_t c = 0; c < cycles.size(); c++)
            for (std::size_t k = 0; k < cycles[c].size(); k++) {
                Line l; l.raw = (k ? "||" : "") + cycles[c][k].raw; l.verbatim = true;
                // The label a branch goes to stays named: schedule() merges blocks across a label nothing names, and
                // took `L.f.case13` and `L.f.default16` for such - the arm before ran into the arm's own lines
                // (cpp11's random check, seeds 6, 8 and 12 at -O1 and -O2).
                if (cycles[c][k].mnem == "B") l.ops = cycles[c][k].ops;
                out.push_back(l);
            }
        { Line l; l.raw = "\tNOP\t5"; l.verbatim = true; out.push_back(l); }
        i = j - (S.empty() ? 1 : 0);
        changed = true;
    }
    if (changed) { v.swap(out); computeLiveness(v); }
}

// **The return address is read back before the return's block** (c90 1.31): a function with more than one way to its
// epilogue has a label there, so `LDW *-A15(k), B3` opened a block of its own and `B B3` waited five cycles for it.
// B3 holds nothing the function needs once it is saved - a call writes it afresh - so reading it back early is
// harmless: the load goes to the end of each block that leads to the label, and lands in the branch's slots or
// while that block's own work is done. Only where the save is in the function's first block, before every way there.
void hoistReturnAddress(std::vector<Line> &v) {
    for (std::size_t i = 0; i < v.size(); i++) {
        if (!isLabel(v[i]) || !startsWith(labelName(v[i]), "L.return.")) continue;
        const std::string name = labelName(v[i]);
        std::size_t load = v.size();
        for (std::size_t k = i + 1; k < v.size() && v[k].instr && !v[k].verbatim && !isBranch(v[k].mnem); k++)
            if (v[k].mnem == "LDW" && v[k].pred.empty() && v[k].ops.size() == 2 && v[k].ops[1] == "B3" && startsWith(v[k].ops[0], "*-A15(")) { load = k; break; }
        if (load == v.size()) return;
        const Line reload = v[load];
        std::size_t save = v.size();
        for (std::size_t k = 0; k < i; k++) {
            if (!v[k].instr || v[k].verbatim || isBranch(v[k].mnem)) break;
            if (v[k].mnem == "STW" && v[k].pred.empty() && v[k].ops.size() == 2 && v[k].ops[0] == "B3" && v[k].ops[1] == reload.ops[0]) { save = k; break; }
        }
        if (save == v.size()) return;
        // Every way to the label: the branches that name it, and the block above it where that falls in.
        std::vector<std::size_t> before;
        for (std::size_t k = 0; k < v.size(); k++) {
            if (v[k].verbatim) return;
            if (v[k].instr && v[k].mnem == "B" && v[k].ops.size() == 1 && v[k].ops[0] == name) { if (k < save) return; before.push_back(k); }
        }
        if (before.empty()) return;             // one way in: the scheduler has the load in that block already
        const Line &above = v[i - 1];
        if (!above.instr && !isLabel(above)) return;
        if (!(above.instr && above.mnem == "B" && above.pred.empty())) before.push_back(i);
        std::vector<Line> out;
        for (std::size_t k = 0; k < v.size(); k++) {
            if (k == load) continue;
            if (std::find(before.begin(), before.end(), k) != before.end()) out.push_back(reload);
            out.push_back(v[k]);
        }
        v.swap(out);
        return;
    }
}

// **A call whose arguments take cycles to make is a branch with them in its slots** (c90 1.31): CALLP carries
// its five NOPs with it, so `LDW a; LDW b; MV; MV; CALLP f` was the loads, their four cycles, the moves, and then six
// more. Written out again - `MVKL r, B3; MVKH r, B3; B f` with r the label after it - the branch goes as early as its
// block allows and the arguments land in its delay slots, as the scheduler does for any branch. Two words more, so only
// where the block before the call has two instructions or more to put there; a call with nothing before it stays CALLP.
void unfoldCalls(std::vector<Line> &v) {
    std::vector<Line> out;
    std::size_t work = 0;                       // the instructions of the block so far
    for (std::size_t i = 0; i < v.size(); i++) {
        const Line &l = v[i];
        if (l.instr && !l.verbatim && l.mnem == "CALLP" && l.pred.empty() && l.ops.size() == 2 && l.ops[1] == "B3" && !sideOf(l.ops[0]) &&
            work >= 2 && i + 1 < v.size() && isLabel(v[i + 1]) && !v[i + 1].verbatim) {
            const std::string r = labelName(v[i + 1]);
            out.push_back(make("MVKL", r, "B3"));
            out.push_back(make("MVKH", r, "B3"));
            out.push_back(make("B", l.ops[0]));
            work = 0;
            continue;
        }
        if (l.instr && !l.verbatim && !isBranch(l.mnem)) work++; else work = 0;
        out.push_back(l);
    }
    v.swap(out);
}

// **A way out before the frame is made** (c90 1.31): `if (n < 2) return n;` at the top of a function that goes on to
// call made the frame, saved its registers, tested, branched to the epilogue and undid it all - 22 cycles of a
// recursion's every leaf. Where the function's first block ends in `[P] B L.return` and what P and the result are made
// from is register arithmetic on what the function was entered with, that arithmetic is done first, into registers
// of its own (A16-A31, B16-B31: no argument, saved by no one), and `[P] B B3` returns at once; the block itself then
// runs as it stood, less the branch and what was done under P. The rest of the block must be what the epilogue undoes
// or what nobody sees - the frame's own stores, loads, register work - and the epilogue nothing but that undoing.
bool returnEarly(std::vector<Line> &v) {
    if (v.empty() || !v[0].instr || v[0].raw != "\tSTW\tA15, *B15") return false;
    std::map<std::string, std::size_t> at;
    for (std::size_t i = 0; i < v.size(); i++) if (isLabel(v[i])) at[labelName(v[i])] = i;
    std::size_t b = 0;
    for (; b < v.size(); b++) { if (!v[b].instr || v[b].verbatim) return false; if (isBranch(v[b].mnem)) break; }
    if (b >= v.size()) return false;
    const Line br = v[b];
    if (br.mnem != "B" || br.pred.empty() || br.ops.size() != 1 || !startsWith(br.ops[0], "L.return.") || !at.count(br.ops[0])) return false;
    const std::string P = br.pred[0] == '!' ? br.pred.substr(1) : br.pred;
    {   // the epilogue: what was saved read back, the frame dropped, the return
        bool ended = false;
        for (std::size_t k = at[br.ops[0]] + 1; k < v.size() && !ended; k++) {
            const Line &l = v[k];
            if (isLabel(l)) continue;
            if (!l.instr || l.verbatim || !l.pred.empty()) return false;
            if (l.mnem == "B") { if (l.ops.size() != 1 || l.ops[0] != "B3") return false; ended = true; }
            else if (l.mnem == "LDW" && l.ops.size() == 2 && (startsWith(l.ops[0], "*-A15(") || l.ops[0] == "*A15")) continue;
            else if (l.mnem == "MV" && l.ops.size() == 2 && l.ops[1] == "B3" && sideOf(l.ops[0])) continue;      // the return address from the register that kept it
            else if (l.raw != "\tMV\tA15, B15") return false;
        }
        if (!ended) return false;
    }
    // What the way out needs, back from the branch: P and the result, and what makes them.
    std::uint64_t needed = bitOf(P) | exitResult;
    const std::uint64_t frame = bitOf("A15") | bitOf("B15");
    std::vector<bool> in(b, false);
    bool pWritten = false;
    for (std::size_t k = b; k-- > 0;) {
        const Line &l = v[k];
        std::vector<std::string> reads, writes;
        readsAndWrites(l, reads, writes);
        const std::uint64_t rm = maskOf(reads), wm = maskOf(writes);
        if (!(wm & needed)) {
            if (isStore(l.mnem)) { if (l.ops.size() != 2 || (l.ops[1] != "*B15" && l.ops[1].find("A15") == std::string::npos)) return false; }
            else if (isLoad(l.mnem)) { if (volatileAccess(l)) return false; }
            else if (unitsFor(l) == 0 || l.mnem == "MVC") return false;
            continue;
        }
        if (isLoad(l.mnem) || isStore(l.mnem) || l.mnem == "MVKH" || l.mnem == "MVKL" || l.mnem == "ADDK" || l.mnem == "MVC" || unitsFor(l) == 0) return false;
        for (std::size_t o = 0; o < l.ops.size(); o++) if (l.ops[o].find(':') != std::string::npos || l.ops[o][0] == '*') return false;
        if (((rm | wm) & frame) || writes.size() != 1 || writes[0] != l.ops.back()) return false;
        if (l.pred.empty()) { if (wm & bitOf(P)) pWritten = true; }
        else if (l.pred != br.pred || pWritten || (wm & bitOf(P))) return false;
        in[k] = true;
        needed = (needed & ~wm) | rm | (l.pred.empty() ? 0 : bitOf(P));
    }
    if (!pWritten || (needed & frame)) return false;
    // The same arithmetic first, what it writes without the predicate renamed.
    std::set<std::string> named, taken;
    for (std::size_t k = 0; k <= b; k++) { std::vector<std::string> regs; registersIn(v[k].raw, regs); named.insert(regs.begin(), regs.end()); }
    auto scratch = [&](char side) {
        for (int k = 31; k >= 16; k--) {
            const std::string r = std::string(1, side) + std::to_string(k);
            if (!named.count(r) && taken.insert(r).second) return r;
        }
        return std::string();
    };
    auto predicate = [](const std::string &r) { return r == "A0" || r == "A1" || r == "A2" || r == "B0" || r == "B1" || r == "B2"; };
    std::map<std::string, std::string> now;       // a register the block writes -> where the early copy has it
    std::vector<Line> early;
    for (std::size_t k = 0; k < b; k++) {
        if (!in[k]) continue;
        std::vector<std::string> ops = v[k].ops;
        const std::size_t d = ops.size() - 1;
        for (std::size_t o = 0; o < d; o++)
            for (std::map<std::string, std::string>::const_iterator it = now.begin(); it != now.end(); ++it) {
                const std::string to = renamed(ops[o], it->first, it->second);
                if (to != ops[o]) { ops[o] = to; break; }
            }
        const std::string W = ops[d];
        if (!sideOf(W)) return false;
        if (v[k].pred.empty()) {
            if (predicate(W)) now.erase(W);
            else { const std::string T = scratch(W[0]); if (T.empty()) return false; now[W] = T; ops[d] = T; }
        } else {
            const int n = std::atoi(W.c_str() + 1);
            if ((n >= 10 && n <= 15) || W == "B3") return false;
            now.erase(W);
        }
        Line l = rebuilt(v[k].mnem, ops, v[k].pred);
        if (!legalForm(l)) return false;
        early.push_back(l);
    }
    static const char *const results[] = { "A4", "A5" };
    for (std::size_t r = 0; r < 2; r++)
        if ((exitResult & bitOf(results[r])) && now.count(results[r])) {
            std::vector<std::string> ops;
            ops.push_back(now[results[r]]); ops.push_back(results[r]);
            early.push_back(rebuilt("MV", ops, br.pred));
        }
    // A copy made only to be read is read through: `MV A4, T; CMPGT 2, T, A1; [A1] MV T, A4` is the compare.
    for (std::size_t i = 0; i < early.size(); i++) {
        const Line c = early[i];
        if (c.mnem != "MV" || !c.pred.empty() || c.ops.size() != 2 || !taken.count(c.ops[1]) || sideOf(c.ops[0]) != sideOf(c.ops[1])) continue;
        bool left = false, intact = true;
        for (std::size_t j = i + 1; j < early.size(); j++) {
            std::vector<std::string> reads, writes;
            readsAndWrites(early[j], reads, writes);
            if (has(reads, c.ops[1])) {
                if (!intact) { left = true; continue; }
                std::vector<std::string> ops = early[j].ops;
                for (std::size_t o = 0; o + 1 < ops.size(); o++) ops[o] = renamed(ops[o], c.ops[1], c.ops[0]);
                Line l = rebuilt(early[j].mnem, ops, early[j].pred);
                if (legalForm(l)) early[j] = l; else left = true;
            }
            if (has(writes, c.ops[0])) intact = false;
        }
        if (!left) { early.erase(early.begin() + static_cast<long>(i)); i--; }
    }
    std::vector<Line> out;
    for (std::size_t i = 0; i < early.size(); i++) {
        if (early[i].mnem == "MV" && early[i].ops.size() == 2 && early[i].ops[0] == early[i].ops[1]) continue;
        out.push_back(early[i]);
    }
    std::vector<std::string> to(1, "B3");
    out.push_back(rebuilt("B", to, br.pred));
    for (std::size_t k = 0; k < v.size(); k++) {
        if (k == b || (k < b && in[k] && !v[k].pred.empty())) continue;
        if (k < b && !in[k] && v[k].mnem == "LDW" && v[k].ops.size() == 2 && v[k].ops[1] == "B3") continue;     // the return address read back for the branch that went
        out.push_back(v[k]);
    }
    v.swap(out);
    return true;
}

// A label of the backends' own flow, by its last part: cpp11's `.case7`, c90's `.case1_0` and `.default1_3`, and the
// kinds passThrough knows. Not a landing pad (`.pad63`: the exception table names it, and that is not in this text),
// not a call's return label, not a function's.
bool flowLabel(const std::string &name) {
    static const char *const kinds[] = { "begin", "step", "end", "else", "shortcut", "wide", "widend", "noresult", "case", "default", "inline" };
    std::size_t dot = name.rfind('.');
    if (dot == std::string::npos) return false;
    std::string kind = name.substr(dot + 1);
    std::size_t d = kind.find_last_not_of("0123456789");
    if (d == std::string::npos || d + 1 >= kind.size()) return false;      // no number at its end
    kind.erase(d + 1);
    if (kind[kind.size() - 1] == '_') {
        kind.erase(kind.size() - 1);
        d = kind.find_last_not_of("0123456789");
        if (d == std::string::npos || d + 1 >= kind.size()) return false;
        kind.erase(d + 1);
    }
    for (std::size_t i = 0; i < sizeof kinds / sizeof kinds[0]; i++) if (kind == kinds[i]) return true;
    return false;
}

// The arms left behind: a label of the backend's own flow that nothing names any longer, standing after an unconditional
// jump (or after such a label), is reached by nothing - it goes, and tidyJumps takes the instructions after the jump.
void dropDeadLabels(std::vector<Line> &v) {
    std::set<std::string> labels, named;
    std::string directives;
    for (std::size_t i = 0; i < v.size(); i++) {
        if (isLabel(v[i])) labels.insert(labelName(v[i]));
        else if (v[i].instr) for (std::size_t o = 0; o < v[i].ops.size(); o++) named.insert(v[i].ops[o]);
        else directives += v[i].raw + "\n";
    }
    std::vector<Line> out;
    bool dead = false;
    for (std::size_t i = 0; i < v.size(); i++) {
        const Line &l = v[i];
        if (isLabel(l)) {
            const std::string name = labelName(l);
            if (dead && !l.verbatim && startsWith(name, "L.") && flowLabel(name) && !named.count(name) && directives.find(name) == std::string::npos) continue;
            dead = false;
        } else if (l.instr) dead = dead || (l.mnem == "B" && l.pred.empty() && !l.verbatim && !isCall(l, labels));   // what follows it is not reached either
        else dead = false;
        out.push_back(l);
    }
    v.swap(out);
}

// **A value already in a register is not made again**: within a straight run - a block and those it falls into
// that no branch names - each result is numbered by its operation and its sources' numbers, a load's by its
// address and the store count; one that would remake a number a register holds becomes a copy. `a[j]` read twice.
void numberValues(std::vector<Line> &v) {
    std::set<std::string> named;
    for (std::size_t i = 0; i < v.size(); i++)
        if (v[i].instr && v[i].mnem == "B") named.insert(v[i].ops[0]);
    std::map<std::string, long> val;            // register -> number
    std::map<std::string, long> made;           // key -> the number it makes
    std::map<long, std::size_t> defAt;          // number -> the line that made it, this run
    long next = 1, stores = 0;
    std::size_t runStart = 0;
    std::map<std::string, std::size_t> labelAt;
    for (std::size_t i = 0; i < v.size(); i++) if (isLabel(v[i])) labelAt[labelName(v[i])] = i;
    // Whether reg is read where the conditional branch at k goes: a run falls past such branches, and each leaves it.
    auto readAtTarget = [&](std::size_t k, const std::string &reg) -> bool {
        std::map<std::string, std::size_t>::const_iterator t = labelAt.find(v[k].ops[0]);
        return t == labelAt.end() || (liveInAt(v, t->second) & bitOf(reg)) != 0;
    };
    auto reset = [&](std::size_t at) { val.clear(); made.clear(); defAt.clear(); next++; stores++; runStart = at; };
    // The number's register was overwritten before the remake: the line that made it is given a fresh
    // register - one dead there and untouched up to here - its readers up to the next write of the old
    // register renamed with it, and the remake becomes a copy. `a[j]` read twice with `a[j]` in the way.
    auto renameFirst = [&](std::size_t p, std::size_t here, const std::string &D) -> std::string {
        std::size_t end = here;                 // the web: D's readers before its next write, up to here
        for (std::size_t k = p + 1; k < here; k++) {
            std::vector<std::string> r, w;
            readsAndWrites(v[k], r, w);
            if (!has(w, D)) continue;
            // A predicated write merges into D: the value after it is the old one or the new, and the old cannot move.
            if (!v[k].pred.empty()) return std::string();
            end = k;
            break;
        }
        // A branch out of the run before that write takes D's value with it where D is read there: `a && b && a` returns
        // the first `a != 0` from its first exit, and the return knows it as A4 alone.
        for (std::size_t k = p + 1; k < end; k++)
            if (v[k].instr && isBranch(v[k].mnem) && readAtTarget(k, D)) return std::string();
        for (int n = 16; n < 32; n++) {
            const std::string F = "A" + std::to_string(n);
            bool ok = deadAfter(v, p, F);
            for (std::size_t k = p + 1; k <= here && ok; k++) {
                std::vector<std::string> r, w;
                readsAndWrites(v[k], r, w);
                if (has(r, F) || has(w, F)) ok = false;
            }
            if (!ok) continue;
            std::vector<Line> changed;
            std::vector<std::size_t> where;
            Line d = v[p];
            d.ops.back() = F;
            d = rebuilt(d.mnem, d.ops, d.pred);
            if (crossings(d) > 1 || (unitsFor(d) == 0 && !isLoad(d.mnem))) continue;
            changed.push_back(d); where.push_back(p);
            for (std::size_t k = p + 1; k <= end && k < here && ok; k++) {   // the web's last line may write D too
                std::vector<std::string> r, w;
                readsAndWrites(v[k], r, w);
                if (!has(r, D)) continue;
                Line u = v[k];
                if (!u.pred.empty() || u.mnem == "MVKH" || u.mnem == "ADDK" || (has(w, D) && k != end)) { ok = false; break; }
                // `*D++(4)` keeps D's value going, stepped: renamed, F would be stepped and no longer the number.
                if (stepsAddress(u, D)) { ok = false; break; }
                for (std::size_t o = 0; o + 1 < u.ops.size() || (o < u.ops.size() && (isStore(u.mnem) || u.ops[o][0] == '*')); o++) {
                    if (u.ops[o].find(':') != std::string::npos) { ok = false; break; }
                    if (u.ops[o][0] == '*' && sideOf(D) != 'A' && renamed(u.ops[o], D, F) != u.ops[o]) { ok = false; break; }
                    u.ops[o] = renamed(u.ops[o], D, F);
                }
                if (!ok) break;
                Line r2 = rebuilt(u.mnem, u.ops, u.pred);
                if (crossings(r2) > 1 || (unitsFor(r2) == 0 && !isLoad(r2.mnem) && !isStore(r2.mnem))) { ok = false; break; }
                changed.push_back(r2); where.push_back(k);
            }
            if (!ok) continue;
            for (std::size_t c = 0; c < changed.size(); c++) v[where[c]] = changed[c];
            return F;
        }
        return std::string();
    };
    auto numberOf = [&](const std::string &r) -> long { std::map<std::string, long>::iterator it = val.find(r); if (it == val.end()) { val[r] = next++; return val[r]; } return it->second; };
    auto keyOf = [&](const std::string &op) -> std::string {   // an operand with its registers' numbers
        std::string out;
        for (std::size_t k = 0; k < op.size();) {
            if ((op[k] == 'A' || op[k] == 'B') && k + 1 < op.size() && std::isdigit(static_cast<unsigned char>(op[k + 1])) && (k == 0 || !isNameChar(op[k - 1]))) {
                std::size_t e = k + 1;
                while (e < op.size() && std::isdigit(static_cast<unsigned char>(op[e]))) e++;
                out += "#" + std::to_string(numberOf(op.substr(k, e - k)));
                k = e;
            } else out += op[k++];
        }
        return out;
    };
    for (std::size_t i = 0; i < v.size(); i++) {
        Line &l = v[i];
        if (isLabel(l)) { if (named.count(labelName(l))) reset(i); continue; }
        if (!l.instr) { reset(i); continue; }
        std::vector<std::string> reads, writes;
        readsAndWrites(l, reads, writes);
        if (isBranch(l.mnem)) { if (l.pred.empty() || l.mnem == "CALLP" || sideOf(l.ops[0])) reset(i); continue; }
        bool pair = false, incr = false;
        for (std::size_t o = 0; o < l.ops.size(); o++) {
            if (l.ops[o].find(':') != std::string::npos) pair = true;
            if (l.ops[o][0] == '*' && (l.ops[o].find("++") != std::string::npos || l.ops[o].find("--") != std::string::npos)) incr = true;
        }
        // A volatile load is a read each time it is written: never the remake of an earlier one, nor one a later one remakes.
        const bool plain = !volatileAccess(l) && l.pred.empty() && !pair && !incr && writes.size() == 1 && !isStore(l.mnem) && l.ops.size() >= 2 &&
                           writes[0] != "A15" && writes[0] != "B15" && writes[0] != "B14" && writes[0] != "B3";
        if (plain) {
            std::string key = l.mnem;
            for (std::size_t o = 0; o + 1 < l.ops.size(); o++) key += " " + keyOf(l.ops[o]);
            if (l.mnem == "MVKH" || l.mnem == "ADDK") key += " #" + std::to_string(numberOf(writes[0]));
            if (isLoad(l.mnem)) key += " @" + std::to_string(stores);
            const std::string dst = writes[0];
            if (l.mnem == "MV" && sideOf(l.ops[0])) {                           // a copy carries the number
                const long n = numberOf(l.ops[0]);
                if (val.count(dst) && val[dst] == n) { l = parse(""); continue; }   // a copy back of what it holds
                val[dst] = n;
                continue;
            }
            std::map<std::string, long>::iterator it = made.find(key);
            const long number = it != made.end() ? it->second : next++;   // the same operation on the same sources
            if (it == made.end()) made[key] = number;
            std::string holder;                 // a register still holding that number, the destination itself first
            if (val.count(dst) && val[dst] == number) holder = dst;
            for (std::map<std::string, long>::const_iterator h = val.begin(); h != val.end() && holder.empty(); ++h)
                if (h->second == number && sideOf(h->first) && h->first != "A15" && h->first != "B15") holder = h->first;
            if (holder.empty() && it != made.end() && defAt.count(number) && defAt[number] >= runStart && !isStore(l.mnem)) {
                const std::size_t p = defAt[number];
                std::vector<std::string> r0, w0;
                readsAndWrites(v[p], r0, w0);
                if (v[p].mnem != "MVKL" && v[p].mnem != "MVKH" && v[p].mnem != "ADDK" && sideOf(w0[0]) && w0[0] != "A15" && w0[0] != "B15") {
                    holder = renameFirst(p, i, w0[0]);
                    if (!holder.empty()) val[holder] = number;
                }
            }
            if (!holder.empty()) {
                if (holder == dst) { l = parse(""); continue; }   // gone: no operands left to read
                Line r = make("MV", holder, dst);
                if (crossings(r) <= 1) { l = r; val[dst] = number; continue; }
            }
            val[dst] = number;
            defAt[number] = i;
            continue;
        }
        for (std::size_t w = 0; w < writes.size(); w++) val[writes[w]] = next++;
        if (isStore(l.mnem)) stores++;
    }
    std::vector<Line> out;
    for (std::size_t i = 0; i < v.size(); i++) if (v[i].instr || !v[i].raw.empty()) out.push_back(v[i]);
    v.swap(out);
}

// **A loop's back edge takes the test with it**: `B L` where L's block is a test ending in `[P] B M` and
// M is the label after the jump becomes a copy of the test ending in `[!P] B L$rot`, a label placed after
// the head's own branch - one branch a turn instead of two, and the test overlapping the step.
void rotateLoops(std::vector<Line> &v) {
    std::map<std::string, std::size_t> at;
    for (std::size_t i = 0; i < v.size(); i++) if (isLabel(v[i])) at[labelName(v[i])] = i;
    std::vector<Line> out;
    std::set<std::string> rotated;
    for (std::size_t i = 0; i < v.size(); i++) {
        const Line &b = v[i];
        bool taken = false;
        if (b.instr && b.mnem == "B" && b.pred.empty() && at.count(b.ops[0]) && i + 1 < v.size() && isLabel(v[i + 1])) {
            std::size_t h = at[b.ops[0]], e = h + 1;
            while (e < v.size() && v[e].instr && !isBranch(v[e].mnem)) e++;
            if (e < v.size() && e - h <= 17 && v[e].instr && v[e].mnem == "B" && !v[e].pred.empty() &&
                v[e].ops[0] == labelName(v[i + 1]) && (i < h || i > e)) {
                for (std::size_t k = h + 1; k < e; k++) out.push_back(v[k]);
                const std::string &p = v[e].pred;
                out.push_back(rebuilt("B", std::vector<std::string>(1, b.ops[0] + "$rot"), p[0] == '!' ? p.substr(1) : "!" + p));
                rotated.insert(b.ops[0]);
                taken = true;
            }
        }
        if (!taken) out.push_back(b);
    }
    v.swap(out);
    for (std::size_t i = 0; i < v.size(); i++) {
        if (!isLabel(v[i]) || !rotated.count(labelName(v[i]))) continue;
        std::size_t e = i + 1;
        while (v[e].mnem != "B") e++;
        v.insert(v.begin() + static_cast<long>(e) + 1, parse(labelName(v[i]) + "$rot:"));
    }
}

// **A byte read for the test is not read again for the work**: a rotated loop whose block opens with `LDx *R, X`
// and ends - after R's last write - with the same `LDx *R, X` that its test reads, entered from a block whose
// last write of X is that load too, opens without the load: on either path X holds `*R` already. `for (; *p; ++p)`.
void reuseEntryLoads(std::vector<Line> &v) {
    std::map<std::string, std::size_t> at;
    for (std::size_t i = 0; i < v.size(); i++) if (isLabel(v[i])) at[labelName(v[i])] = i;
    for (std::size_t i = 0; i < v.size(); i++) {
        const Line &b = v[i];
        if (!b.instr || b.mnem != "B" || b.pred.empty() || !at.count(b.ops[0])) continue;
        const std::size_t h = at[b.ops[0]];
        if (h >= i || h + 1 >= v.size()) continue;
        const Line &top = v[h + 1];
        if (!top.instr || !isLoad(top.mnem) || top.ops.size() != 2 || top.ops[0][0] != '*' || !top.pred.empty()) continue;
        if (volatileAccess(top)) continue;      // read at the entry and read again at the top: two reads, both kept
        std::vector<std::string> addr;
        registersIn(top.ops[0], addr);
        if (addr.size() != 1 || top.ops[0].find('+') != std::string::npos || top.ops[0].find('-') != std::string::npos) continue;
        const std::string R = addr[0], X = top.ops[1];
        if (X.find(':') != std::string::npos) continue;
        // One block: no label between; the same load again after R's last write, nothing after it touching R, X or memory.
        std::size_t last = 0;
        bool ok = true;
        for (std::size_t k = h + 2; k < i && ok; k++) {
            if (!v[k].instr || isBranch(v[k].mnem)) { ok = false; break; }
            if (v[k].raw == top.raw) { last = k; continue; }
            std::vector<std::string> r, w;
            readsAndWrites(v[k], r, w);
            if (last != 0 && (has(w, R) || has(w, X) || isStore(v[k].mnem))) last = 0;
        }
        if (!ok || last == 0) continue;
        // The entry: back from the head over one block's fall-through, the last write of X the same load, memory untouched.
        bool entry = false;
        for (std::size_t k = h; k-- > 0;) {
            if (isLabel(v[k]) || !v[k].instr || (isBranch(v[k].mnem) && v[k].pred.empty())) break;
            if (v[k].raw == top.raw) { entry = true; break; }
            std::vector<std::string> r, w;
            readsAndWrites(v[k], r, w);
            if (has(w, R) || has(w, X) || isStore(v[k].mnem) || v[k].mnem == "CALLP") break;
        }
        if (!entry) continue;
        v[h + 1] = parse("");
    }
    std::vector<Line> out;
    for (std::size_t i = 0; i < v.size(); i++) if (v[i].instr || !v[i].raw.empty()) out.push_back(v[i]);
    v.swap(out);
}

// One loop's rewrite applied before the next loop is looked at, so liveness asked of the text is of the text: the lines
// `pre` before line h, the lines blanked dropped; where the back edge at i went.
std::size_t applyLoop(std::vector<Line> &v, std::size_t h, const std::vector<Line> &pre, std::size_t i) {
    std::vector<Line> out;
    std::size_t at = i;
    for (std::size_t k = 0; k < v.size(); k++) {
        if (k == h) out.insert(out.end(), pre.begin(), pre.end());
        if (v[k].instr || !v[k].raw.empty()) out.push_back(v[k]);
        if (k == i) at = out.size() - 1;
    }
    v.swap(out);
    return at;
}

// **A constant made inside a loop nest is made before it**: `MVKL sym, d; MVKH sym, d`, the only writer of d
// anywhere in a loop's region - inner loops and all - with d not live into the head and no branch into
// the region but the back edge to its head, goes in front of the head. `comp` in sieve's outer loop.
void hoistConstantPairs(std::vector<Line> &v) {
    computeLiveness(v);
    std::map<std::string, std::size_t> at;
    std::map<std::string, int> named;
    for (std::size_t i = 0; i < v.size(); i++) {
        if (isLabel(v[i])) at[labelName(v[i])] = i;
        if (v[i].instr) for (std::size_t o = 0; o < v[i].ops.size(); o++) named[v[i].ops[o]]++;
    }
    std::set<std::string> hoistedHeads;                    // a region holding one of these has been rewritten already
    for (std::size_t i = 0; i < v.size(); i++) {
        const Line &b = v[i];
        if (!b.instr || b.mnem != "B" || !at.count(b.ops[0]) || named[b.ops[0]] != 1) continue;
        const std::size_t h = at[b.ops[0]];
        if (h >= i || h == 0 || !v[h - 1].instr || v[h - 1].mnem != "B" || v[h - 1].pred.empty()) continue;
        bool ok = true;                                     // every branch into the region starts inside it
        std::set<std::string> inside;
        for (std::size_t k = h; k <= i; k++) if (isLabel(v[k])) inside.insert(labelName(v[k]));
        for (std::size_t k = 0; k < v.size() && ok; k++)
            if ((k < h || k > i) && v[k].instr && v[k].mnem == "B" && inside.count(v[k].ops[0])) ok = false;
        for (std::size_t k = h + 1; k < i && ok; k++) if ((!v[k].instr && !isLabel(v[k])) || (isLabel(v[k]) && hoistedHeads.count(labelName(v[k])))) ok = false;
        if (!ok) continue;
        const std::uint64_t headIn = liveInAt(v, h);
        std::map<std::string, int> writers;
        for (std::size_t k = h + 1; k < i; k++) {
            if (!v[k].instr) continue;
            std::vector<std::string> r, w;
            readsAndWrites(v[k], r, w);
            if (v[k].mnem == "CALLP" || (v[k].mnem == "B" && !inside.count(v[k].ops[0]) && !at.count(v[k].ops[0]))) { writers["*"]++; }
            for (std::size_t x = 0; x < w.size(); x++) writers[w[x]]++;
        }
        if (writers.count("*")) continue;                   // a call clobbers what a constant would sit in
        std::set<std::string> used;
        for (std::size_t k = h; k <= i; k++) if (v[k].instr) { std::vector<std::string> r, w; readsAndWrites(v[k], r, w); used.insert(r.begin(), r.end()); used.insert(w.begin(), w.end()); }
        std::vector<Line> hoisted;
        for (std::size_t k = h + 1; k + 1 < i; k++) {
            const Line &l = v[k], &m = v[k + 1];
            if (!l.instr || l.mnem != "MVKL" || l.ops.size() != 2 || !l.pred.empty() || !m.instr || m.mnem != "MVKH" || m.ops != l.ops || !m.pred.empty()) continue;
            const std::string d = l.ops[1];
            if (!sideOf(d) || d == "A15" || d == "B15" || d == "B3" || d == "B14") continue;
            std::string f = d;
            std::vector<std::pair<std::size_t, Line> > web;         // the readers renamed, where d is written elsewhere too
            if (writers[d] != 2 || (headIn & bitOf(d))) {
                // A fresh register the region never names and the head is not entered with: the pair's value in
                // it, its readers up to d's next write in this straight run renamed, or the pair stays.
                f.clear();
                for (int side = 0; side < 2 && f.empty(); side++)
                    for (int n = 16; n < 32 && f.empty(); n++) {
                        const std::string c = std::string(sideOf(d) == 'A' ? (side ? "B" : "A") : (side ? "A" : "B")) + std::to_string(n);
                        if (!used.count(c) && !(headIn & bitOf(c))) f = c;
                    }
                if (f.empty()) continue;
                bool ok = true, ended = false;
                for (std::size_t x = k + 2; x < i && ok && !ended; x++) {
                    const Line &u = v[x];
                    if (!u.instr || isBranch(u.mnem)) { ok = false; break; }
                    std::vector<std::string> r, w;
                    readsAndWrites(u, r, w);
                    if (has(w, d) && !u.pred.empty()) { ok = false; break; }   // a predicated write keeps the old value too
                    if (has(w, d)) ended = true;
                    if (!has(r, d)) continue;
                    if (!u.pred.empty() || u.mnem == "MVKH" || u.mnem == "ADDK") { ok = false; break; }
                    std::vector<std::string> ops = u.ops;
                    for (std::size_t o = 0; o < ops.size(); o++) {
                        if (ops[o].find(':') != std::string::npos) { ok = false; break; }
                        const bool read = o + 1 < ops.size() || isStore(u.mnem) || ops[o][0] == '*';
                        if (read && !(o + 1 == ops.size() && !isStore(u.mnem) && ops[o][0] != '*')) {
                            if (ops[o][0] == '*' && sideOf(f) != sideOf(d) && renamed(ops[o], d, f) != ops[o]) { ok = false; break; }
                            ops[o] = renamed(ops[o], d, f);
                        }
                    }
                    if (!ok) break;
                    Line r2 = rebuilt(u.mnem, ops, u.pred);
                    if (crossings(r2) > 1 || (unitsFor(r2) == 0 && !isLoad(r2.mnem) && !isStore(r2.mnem))) { ok = false; break; }
                    web.push_back(std::make_pair(x, r2));
                }
                if (!ok || !ended) continue;
            }
            Line a = l, b2 = m;
            a.ops[1] = f; b2.ops[1] = f;
            hoisted.push_back(rebuilt(a.mnem, a.ops));
            hoisted.push_back(rebuilt(b2.mnem, b2.ops));
            for (std::size_t x = 0; x < web.size(); x++) v[web[x].first] = web[x].second;
            used.insert(f);
            v[k] = parse("");
            v[k + 1] = parse("");
            k++;
        }
        if (hoisted.empty()) continue;
        hoistedHeads.insert(b.ops[0]);
        i = applyLoop(v, h, hoisted, i);
        at.clear();
        for (std::size_t k = 0; k < v.size(); k++) if (isLabel(v[k])) at[labelName(v[k])] = k;
    }
}

// **A loop's invariants move to its preheader**: in a rotated loop - one block, entered by falling into its
// head from the test that guards it - an instruction whose sources the loop never writes is computed once
// before the head; a destination the loop also writes elsewhere takes a fresh register for that one value.
bool frameSlot(const std::string &raw, long &off);

void hoistInvariants(std::vector<Line> &v) {
    computeLiveness(v);
    std::set<std::string> labels, named;
    for (std::size_t i = 0; i < v.size(); i++) {
        if (isLabel(v[i])) labels.insert(labelName(v[i]));
        for (std::size_t o = 0; o < v[i].ops.size(); o++) named.insert(v[i].ops[o]);
    }
    LabelIndex index;
    for (std::size_t i = 0; i < v.size(); i++) {
        if (!v[i].instr || v[i].mnem != "B" || v[i].pred.empty() || !labels.count(v[i].ops[0])) continue;
        index.refresh(v);
        std::size_t h = index.lastBefore(v[i].ops[0], i, i);
        const int uses = index.uses(v[i].ops[0]);
        if (h == i || uses != 1 || h == 0 || !v[h - 1].instr || v[h - 1].mnem != "B" || v[h - 1].pred.empty()) continue;
        // The body may leave by a conditional branch to a label outside it - an exit - and by nothing else.
        bool ok = true;
        std::vector<std::size_t> body, exits;
        std::set<std::string> inside;
        for (std::size_t k = h; k <= i; k++) if (isLabel(v[k])) inside.insert(labelName(v[k]));
        for (std::size_t k = h + 1; k < i && ok; k++) {
            if (isLabel(v[k])) { ok = passThrough(v[k], named); continue; }
            if (!v[k].instr) ok = false;
            else if (isBranch(v[k].mnem)) { if (v[k].mnem != "B" || v[k].pred.empty() || inside.count(v[k].ops[0]) || !labels.count(v[k].ops[0])) ok = false; else exits.push_back(k); }
            else body.push_back(k);
        }
        if (!ok) continue;
        // The liveness of the loop as it is entered: its own edits rename what they hoist, never what is asked about after.
        const std::uint64_t backOut = liveOutAt(v, i);
        std::vector<std::uint64_t> exitOut(exits.size());
        std::uint64_t liveAtExits = backOut;
        for (std::size_t e = 0; e < exits.size(); e++) liveAtExits |= exitOut[e] = liveOutAt(v, exits[e]);
        std::set<std::string> used;
        for (std::size_t b = 0; b < body.size(); b++) {
            std::vector<std::string> reads, writes;
            readsAndWrites(v[body[b]], reads, writes);
            for (std::size_t r = 0; r < reads.size(); r++) used.insert(reads[r]);
            for (std::size_t w = 0; w < writes.size(); w++) used.insert(writes[w]);
        }
        std::vector<std::string> pool;
        for (int side = 0; side < 2; side++)
            for (int k = 3; k < 32; k++) {
                if ((k >= 10 && k <= 15) || (side == 1 && k == 3)) continue;
                std::string r = std::string(side ? "B" : "A") + std::to_string(k);
                if (!used.count(r) && !(liveAtExits & bitOf(r))) pool.push_back(r);
            }
        // **A load of a slot no pointer reaches is invariant where the loop stores no word of it** (kPrivateMark): what the
        // loop stores in the frame, by offset; a frame store this cannot place stops every such load.
        std::vector<std::pair<long, long> > frameStores;
        bool frameUnknown = false;
        for (std::size_t b = 0; b < body.size(); b++) {
            const Line &l = v[body[b]];
            if (!isStore(l.mnem) || l.ops.size() != 2) continue;
            long off = 0;
            if (frameSlot(l.ops[1], off)) frameStores.push_back(std::make_pair(off, off + accessSize(l.mnem)));
            else if (l.ops[1].find("A15") != std::string::npos) frameUnknown = true;
        }
        auto steadyLoad = [&](const Line &l) -> bool {
            long off = 0;
            if (frameUnknown || !isLoad(l.mnem) || l.ops.size() != 2 || !privateAccess(l) || volatileAccess(l) || !frameSlot(l.ops[0], off)) return false;
            const long end = off + accessSize(l.mnem);
            for (std::size_t s = 0; s < frameStores.size(); s++) if (off < frameStores[s].second && frameStores[s].first < end) return false;
            return true;
        };
        std::vector<Line> hoisted;
        std::vector<bool> gone(body.size(), false);
        for (bool changed = true; changed;) {
            changed = false;
            std::map<std::string, int> writers;                 // the loop's writes per register, this round
            for (std::size_t b = 0; b < body.size(); b++) {
                if (gone[b]) continue;
                std::vector<std::string> reads, writes;
                readsAndWrites(v[body[b]], reads, writes);
                for (std::size_t w = 0; w < writes.size(); w++) writers[writes[w]]++;
            }
            for (std::size_t b = 0; b < body.size() && !changed; b++) {
                const Line &l = v[body[b]];
                if (gone[b] || !l.pred.empty() || (isLoad(l.mnem) && !steadyLoad(l)) || isStore(l.mnem) || l.mnem == "MVKH" || l.mnem == "ADDK" || l.ops.size() < 2) continue;
                std::vector<std::string> reads, writes;
                readsAndWrites(l, reads, writes);
                if (writes.size() != 1) continue;
                const std::string d = writes[0];
                if (d == "A15" || d == "B15" || d == "B3" || d == "B14" || has(reads, d)) continue;
                bool pair = l.mnem == "MVKL" && b + 1 < body.size() && !gone[b + 1] && v[body[b + 1]].mnem == "MVKH" && v[body[b + 1]].ops == l.ops && v[body[b + 1]].pred.empty();
                if (l.mnem == "MVKL" && !pair) continue;
                bool invariant = true;
                for (std::size_t r = 0; r < reads.size(); r++) if (writers.count(reads[r])) invariant = false;
                if (!invariant) continue;
                // The value's web: its reads up to the next write of d; none may come before the loop's first write.
                std::size_t next = body.size(), first = b;
                for (std::size_t k = 0; k < body.size(); k++) {
                    if (gone[k] || k == b || (pair && k == b + 1)) continue;
                    std::vector<std::string> r2, w2;
                    readsAndWrites(v[body[k]], r2, w2);
                    if (has(w2, d)) { if (k < first) first = k; if (k > b && k < next) next = k; }
                }
                // A branch reads its predicate, and no branch is in `body`: an exit before the first write, the back edge
                // and the exits after this one read d as surely as a line of the body does.
                auto branchReads = [&](std::size_t k) { std::vector<std::string> r2, w2; readsAndWrites(v[k], r2, w2); return has(r2, d); };
                bool early = false;
                for (std::size_t k = 0; k < first; k++) { std::vector<std::string> r2, w2; readsAndWrites(v[body[k]], r2, w2); if (has(r2, d)) early = true; }
                for (std::size_t e = 0; e < exits.size(); e++) if (exits[e] < body[first] && branchReads(exits[e])) early = true;
                if (early && next == body.size()) continue;                        // this value reaches the next turn
                if (next < body.size() && (v[body[next]].mnem == "MVKH" || v[body[next]].mnem == "ADDK")) continue;
                // A predicated write ends no web - where its predicate is false d keeps this value - so the value stays:
                // `MVK 0, A4 ... [A1] MV B7, A4` of a select read the load before it once the 0 had gone (1.88).
                if (next < body.size() && !v[body[next]].pred.empty()) continue;
                // The web renamed to f: every reader rebuilt, the next writer's sources too; false where a
                // reader cannot take f - a memory operand or a predicate, or a crossing the form lacks.
                auto renameWeb = [&](const std::string &f, bool apply) -> bool {
                    Line own = l; own.ops.back() = f;                          // the hoisted instruction's own form
                    if (crossings(rebuilt(own.mnem, own.ops)) > 1 || unitsFor(rebuilt(own.mnem, own.ops)) == 0) return false;
                    const std::size_t webEnd = next < body.size() ? body[next] : i + 1;
                    for (std::size_t e = 0; e < exits.size(); e++) if (exits[e] > body[b] && exits[e] < webEnd && branchReads(exits[e])) return false;
                    if (next == body.size() && branchReads(i)) return false;
                    for (std::size_t k = b + 1; k <= next && k < body.size(); k++) {
                        if (gone[k] || (pair && k == b + 1)) continue;
                        Line &u = v[body[k]];
                        std::vector<std::string> ops = u.ops;
                        std::size_t last = isStore(u.mnem) || u.mnem == "B" || ops.back()[0] == '*' ? ops.size() : ops.size() - 1;
                        for (std::size_t o = 0; o < ops.size(); o++)
                            if ((o < last || ops[o][0] == '*' || (k != next && (u.mnem == "MVKH" || u.mnem == "ADDK"))) && renamed(ops[o], d, f) != ops[o]) {
                                if ((sideOf(f) != sideOf(d) && ops[o][0] == '*') || ops[o].find(':') != std::string::npos) return false;
                                ops[o] = renamed(ops[o], d, f);
                            }
                        if (!u.pred.empty() && renamed(u.pred, d, f) != u.pred) return false;
                        Line r = rebuilt(u.mnem, ops, u.pred);
                        if (sideOf(f) != sideOf(d) && (crossings(r) > 1 || unitsFor(r) == 0)) return false;
                        if (apply) u = r;
                    }
                    return true;
                };
                // The same value hoisted already - the same instruction over the same sources - is reused.
                std::string f;
                std::uint64_t liveAfter = backOut, liveBefore = 0;   // d at the exits past this write, and before it
                for (std::size_t e = 0; e < exits.size(); e++) (exits[e] > body[b] ? liveAfter : liveBefore) |= exitOut[e];
                if (liveBefore & bitOf(d)) continue;                       // an exit before the write reads the value coming in
                const bool exits = next == body.size() && (liveAfter & bitOf(d));
                if (!exits) for (std::size_t e = 0; e < hoisted.size() && f.empty(); e++) {
                    const Line &m = hoisted[e];
                    if (m.mnem != l.mnem || m.ops.size() != l.ops.size()) continue;
                    bool same = true;
                    for (std::size_t o = 0; o + 1 < l.ops.size(); o++) if (m.ops[o] != l.ops[o]) same = false;
                    if (same && pair && !(e + 1 < hoisted.size() && hoisted[e + 1].mnem == "MVKH" && hoisted[e + 1].ops == m.ops)) same = false;
                    if (same && renameWeb(m.ops.back(), false)) f = m.ops.back();
                }
                const bool reuse = !f.empty();
                if (!reuse) {
                    if (writers[d] <= (pair ? 2 : 1)) f = d;
                    else {
                        if (exits) continue;                                       // the exit reads this value
                        for (int side = 1; side >= 0 && f.empty(); side--)
                            for (std::size_t k = 0; k < pool.size() && f.empty(); k++)
                                if (sideIndex(pool[k]) == side && renameWeb(pool[k], false)) { f = pool[k]; pool.erase(pool.begin() + static_cast<long>(k)); }
                        if (f.empty()) continue;
                    }
                }
                if (f != d) renameWeb(f, true);
                if (reuse) { for (std::size_t k = b; k < b + (pair ? 2u : 1u); k++) gone[k] = true; changed = true; continue; }
                for (std::size_t k = b; k < b + (pair ? 2u : 1u); k++) {
                    Line m = v[body[k]];
                    m.ops.back() = f;
                    hoisted.push_back(rebuilt(m.mnem, m.ops));
                    gone[k] = true;
                }
                changed = true;
            }
        }
        if (hoisted.empty()) continue;
        for (std::size_t b = 0; b < body.size(); b++) if (gone[b]) v[body[b]] = parse("");
        i = applyLoop(v, h, hoisted, i);
    }
}

// **An address stepped with the counter is a pointer the access steps itself**: in a rotated loop whose counter iv is stepped
// once by `ADD 1, iv, iv`, `SHL iv, k, S; ADD base, S, T; LDx/STx *T` - or `ADD base, iv, T` - with base never written in the
// loop and S, T read nowhere else, is `*P++(1<<k)`, P made once in the preheader: T where nothing else writes or exits with it.
void inductionPointers(std::vector<Line> &v) {
    computeLiveness(v);
    std::set<std::string> labels, named;
    for (std::size_t i = 0; i < v.size(); i++) {
        if (isLabel(v[i])) labels.insert(labelName(v[i]));
        for (std::size_t o = 0; o < v[i].ops.size(); o++) named.insert(v[i].ops[o]);
    }
    LabelIndex index;
    for (std::size_t i = 0; i < v.size(); i++) {
        if (!v[i].instr || v[i].mnem != "B" || v[i].pred.empty() || !labels.count(v[i].ops[0])) continue;
        index.refresh(v);
        std::size_t h = index.lastBefore(v[i].ops[0], i, i);
        const int uses = index.uses(v[i].ops[0]);
        if (h == i || uses != 1 || h == 0) continue;
        // Entered by falling in from the guard's branch over a straight run - the preheader, where the pointers are made.
        std::size_t g = h;
        while (g > 0 && v[g - 1].instr && !isBranch(v[g - 1].mnem)) g--;
        if (g == 0 || !v[g - 1].instr || v[g - 1].mnem != "B" || v[g - 1].pred.empty()) continue;
        bool ok = true;
        std::vector<std::size_t> body, exits;
        std::set<std::string> inside;
        for (std::size_t k = h; k <= i; k++) if (isLabel(v[k])) inside.insert(labelName(v[k]));
        for (std::size_t k = h + 1; k < i && ok; k++) {
            if (isLabel(v[k])) { ok = passThrough(v[k], named); continue; }
            if (!v[k].instr) ok = false;
            else if (isBranch(v[k].mnem)) { if (v[k].mnem != "B" || v[k].pred.empty() || inside.count(v[k].ops[0]) || !labels.count(v[k].ops[0])) ok = false; else exits.push_back(k); }
            else body.push_back(k);
        }
        if (!ok) continue;
        // The liveness of the loop as it is entered: its own edits step pointers it chose from registers free here.
        const std::uint64_t headIn = liveInAt(v, h);
        std::uint64_t liveAtExits = liveOutAt(v, i);
        for (std::size_t e = 0; e < exits.size(); e++) liveAtExits |= liveOutAt(v, exits[e]);
        std::map<std::string, int> writers, readers;
        std::vector<std::vector<std::string> > reads(body.size()), writes(body.size());
        std::set<std::string> used;
        for (std::size_t b = 0; b < body.size(); b++) {
            readsAndWrites(v[body[b]], reads[b], writes[b]);
            for (std::size_t r = 0; r < reads[b].size(); r++) { readers[reads[b][r]]++; used.insert(reads[b][r]); }
            for (std::size_t w = 0; w < writes[b].size(); w++) { writers[writes[b][w]]++; used.insert(writes[b][w]); }
        }
        // The counter: stepped once, by one.
        std::string iv; std::size_t stepAt = 0;
        for (std::size_t b = 0; b < body.size(); b++) {
            const Line &l = v[body[b]];
            if (l.mnem != "ADD" || !l.pred.empty() || l.ops.size() != 3 || writers[l.ops[2]] != 1) continue;
            if ((l.ops[0] == "1" && l.ops[1] == l.ops[2]) || (l.ops[1] == "1" && l.ops[0] == l.ops[2])) { if (!iv.empty()) { iv.clear(); break; } iv = l.ops[2]; stepAt = b; }
        }
        if (iv.empty()) continue;
        std::vector<std::string> pool;
        for (int side = 0; side < 2; side++)
            for (int k = 3; k < 32; k++) {
                if ((k >= 10 && k <= 15) || (side == 1 && k == 3)) continue;
                std::string r = std::string(side ? "B" : "A") + std::to_string(k);
                if (!used.count(r) && !(liveAtExits & bitOf(r)) && !(headIn & bitOf(r))) pool.push_back(r);
            }
        // The last write of r before b, with no read of r between it and b but at b itself; body.size() for none.
        auto reaches = [&](const std::string &r, std::size_t b) -> std::size_t {
            for (std::size_t k = b; k-- > 0;) {
                if (has(writes[k], r)) return k;
                if (has(reads[k], r)) return body.size();
            }
            return body.size();
        };
        // Whether the value r holds at b is read again after b, before the loop writes r anew.
        auto readAgain = [&](const std::string &r, std::size_t b) -> bool {
            for (std::size_t k = b + 1; k < body.size(); k++) {
                if (has(reads[k], r)) return true;
                if (has(writes[k], r)) return false;
            }
            return (liveAtExits & bitOf(r)) != 0 || (headIn & bitOf(r)) != 0;
        };
        std::vector<Line> entry;
        std::set<std::size_t> gone;
        // The loop's loads and stores by the side of their address register: the .D unit each takes.
        int memSide[2] = { 0, 0 };
        for (std::size_t b = 0; b < body.size(); b++) {
            const Line &m = v[body[b]];
            if (m.ops.size() != 2 || (!isLoad(m.mnem) && !isStore(m.mnem))) continue;
            std::vector<std::string> a;
            registersIn(isStore(m.mnem) ? m.ops[1] : m.ops[0], a);
            if (!a.empty()) memSide[sideIndex(a[0])]++;
        }
        for (std::size_t b = 0; b < body.size(); b++) {
            const Line &m = v[body[b]];
            if (!m.pred.empty() || m.ops.size() != 2 || (!isLoad(m.mnem) && !isStore(m.mnem)) || volatileAccess(m)) continue;
            const std::string &addr = isStore(m.mnem) ? m.ops[1] : m.ops[0];
            // **`*+base[iv]`, the counter itself the index** (c90 1.31, whose backend writes `p[i]` so): the base never
            // written in the loop. A pointer of its own, made before the loop and stepped by the access - on the side
            // whose .D unit the loop uses less, where the base and the counter held every such access on one side and
            // two loads a turn took two cycles.
            if (addr.size() > 5 && addr.compare(0, 2, "*+") == 0 && addr.back() == ']' && addr.find('[') != std::string::npos && !skipped("indexed")) {
                const std::string ib = addr.substr(2, addr.find('[') - 2), ix = addr.substr(addr.find('[') + 1, addr.size() - addr.find('[') - 2);
                std::vector<std::string> data;
                registersIn(m.ops[isStore(m.mnem) ? 0 : 1], data);
                if (ix != iv || !sideOf(ib) || ib == iv || ib == "A15" || ib == "B15" || writers.count(ib) || has(data, ib) || has(data, iv)) continue;
                const long size = accessSize(m.mnem);
                const int k = size == 1 ? 0 : size == 2 ? 1 : size == 4 ? 2 : size == 8 ? 3 : -1;
                if (k < 0) continue;
                const bool afterStep = stepAt < b;
                const char bSide = sideOf(ib), other = bSide == 'A' ? 'B' : 'A';
                const char first = memSide[sideIndex(std::string(1, other) + "0")] < memSide[sideIndex(ib)] - 1 ? other : bSide;
                std::string P;
                std::vector<Line> made;
                for (int attempt = 0; attempt < 2 && P.empty(); attempt++) {
                    const char want = attempt == 0 ? first : (first == bSide ? other : bSide);
                    std::size_t at = pool.size();
                    for (std::size_t f = 0; f < pool.size() && at == pool.size(); f++) if (sideOf(pool[f]) == want) at = f;
                    if (at == pool.size()) continue;
                    const std::string cand = pool[at];
                    made.clear();
                    if (k > 0) { made.push_back(make("SHL", iv, std::to_string(k), cand)); made.push_back(make("ADD", ib, cand, cand)); }
                    else made.push_back(make("ADD", ib, iv, cand));
                    if (afterStep) made.push_back(make("ADD", std::to_string(size), cand, cand));
                    bool legal = true;
                    for (std::size_t e = 0; e < made.size(); e++) if (!legalForm(made[e])) legal = false;
                    if (!legal) continue;
                    P = cand;
                    pool.erase(pool.begin() + static_cast<long>(at));
                }
                if (P.empty()) continue;
                memSide[sideIndex(ib)]--;
                memSide[sideIndex(P)]++;
                entry.insert(entry.end(), made.begin(), made.end());
                std::vector<std::string> ops = m.ops;
                ops[isStore(m.mnem) ? 1 : 0] = "*" + P + "++(" + std::to_string(size) + ")";
                if (std::getenv("CPP11_INDUCT")) std::fprintf(stderr, "induct%s -> P=%s size=%ld base=%s after=%d\n", m.raw.c_str(), P.c_str(), size, ib.c_str(), afterStep ? 1 : 0);
                v[body[b]] = rebuilt(m.mnem, ops);
                continue;
            }
            if (addr.size() < 2 || addr[0] != '*' || !sideOf(addr.substr(1))) continue;
            const std::string T = addr.substr(1);
            std::vector<std::string> data;
            registersIn(m.ops[isStore(m.mnem) ? 0 : 1], data);
            // A load into its own address register (`LDW *A4, A4`, as the allocator likes to reuse it) leaves nothing of the
            // address to read after it: T is the loaded value from here on, and the pointer is another register.
            const bool loadInto = isLoad(m.mnem) && has(data, T);
            if ((has(data, T) && !loadInto) || T == "A15" || T == "B15" || T == iv || (!loadInto && readAgain(T, b))) continue;
            const std::size_t ta = reaches(T, b);
            if (ta >= body.size() || gone.count(ta)) continue;
            const Line &add = v[body[ta]];
            if (add.mnem != "ADD" || !add.pred.empty() || add.ops.size() != 3 || isNumber(add.ops[0]) || isNumber(add.ops[1])) continue;
            // One source is the counter, or a shift of it reaching here alone; the other the base, which the loop never writes.
            // Or the counter counted down from an invariant c - `SUB c, iv, R`, shifted or not - as `x[c - k]` walks back:
            // then the pointer steps down.
            std::string S, base, C; long k = 0; std::size_t sa = ta, subAt = ta; bool found = false, down = false;
            auto countsDown = [&](const Line &l, const std::string &R) -> bool {
                return l.mnem == "SUB" && l.pred.empty() && l.ops.size() == 3 && l.ops[1] == iv && l.ops[2] == R && sideOf(l.ops[0]) &&
                       l.ops[0] != iv && l.ops[0] != R && !writers.count(l.ops[0]);
            };
            for (int side = 0; side < 2 && !found; side++) {
                const std::string &cand = add.ops[static_cast<std::size_t>(side)], &other = add.ops[static_cast<std::size_t>(1 - side)];
                if (!sideOf(cand) || !sideOf(other) || writers.count(other) || cand == other || other == iv) continue;
                if (cand == iv) { base = other; found = true; break; }
                const std::size_t sh = reaches(cand, ta);
                if (sh >= body.size() || gone.count(sh) || (cand != T && readAgain(cand, ta))) continue;   // `ADD base, S, S` reads S once more, as T
                const Line &shl = v[body[sh]];
                if (shl.mnem == "SHL" && shl.pred.empty() && shl.ops.size() == 3 && shl.ops[0] == iv && isNumber(shl.ops[1]) && cand != iv) {
                    S = cand; k = std::atol(shl.ops[1].c_str()); sa = sh; base = other; found = true;
                } else if (shl.mnem == "SHL" && shl.pred.empty() && shl.ops.size() == 3 && isNumber(shl.ops[1]) && sideOf(shl.ops[0]) && shl.ops[0] != iv) {
                    const std::string &R = shl.ops[0];
                    const std::size_t su = reaches(R, sh);
                    if (su < body.size() && !gone.count(su) && (R == cand || !readAgain(R, sh)) && countsDown(v[body[su]], R)) {
                        C = v[body[su]].ops[0]; S = cand; k = std::atol(shl.ops[1].c_str()); sa = sh; subAt = su; base = other;
                        down = found = true;
                    }
                } else if (countsDown(shl, cand)) {
                    C = shl.ops[0]; S = cand; k = 0; sa = subAt = sh; base = other; down = found = true;
                }
            }
            if (!found || k < 0 || k > 3 || base == T || (down && (C == base || C == T))) continue;
            const long size = accessSize(m.mnem), stride = 1L << k;
            if (stride % size != 0 || stride / size > 31) continue;
            // The address the first turn uses: base + (iv << k), or base + ((c - iv) << k) counting down, one stride further
            // on where the chain reads the stepped counter.
            const bool afterStep = stepAt < (down ? subAt : sa);
            auto entryFor = [&](const std::string &P, bool viaCopy) -> std::vector<Line> {
                std::vector<Line> made;
                if (down) {
                    if (viaCopy) { made.push_back(make("MV", iv, P)); made.push_back(make("SUB", C, P, P)); }
                    else made.push_back(make("SUB", C, iv, P));
                    if (k > 0) made.push_back(make("SHL", P, std::to_string(k), P));
                    made.push_back(make("ADD", base, P, P));
                    if (afterStep) made.push_back(make("ADD", "-" + std::to_string(stride), P, P));
                } else {
                    made.push_back(S.empty() ? make("ADD", base, iv, P) : make("SHL", iv, std::to_string(k), P));
                    if (!S.empty()) made.push_back(make("ADD", base, P, P));
                    if (afterStep) made.push_back(make("ADD", std::to_string(stride), P, P));
                }
                for (std::size_t e = 0; e < made.size(); e++) if (!legalForm(made[e])) return std::vector<Line>();
                return made;
            };
            // The pointer: on the side whose load/store unit the loop uses less (the C674x has a .D on each, and an access
            // through a B pointer reaches an A register over its data path), T where it is T's side and this is T's only
            // write and no exit reads it, else a register the loop never names; T's side where the other cannot be set up.
            const bool keepT = writers[T] == 1 && !(liveAtExits & bitOf(T)) && !(headIn & bitOf(T));
            const char tSide = sideOf(T);
            const char other = tSide == 'A' ? 'B' : 'A';
            const char first = memSide[sideIndex(std::string(1, other) + "0")] < memSide[sideIndex(T)] - 1 ? other : tSide;
            std::string P;
            std::vector<Line> made;
            for (int attempt = 0; attempt < 2 && P.empty(); attempt++) {
                const char want = attempt == 0 ? first : (first == tSide ? other : tSide);
                std::string cand;
                std::size_t at = pool.size();
                if (keepT && want == tSide) cand = T;
                else for (std::size_t f = 0; f < pool.size() && cand.empty(); f++) if (sideOf(pool[f]) == want) { cand = pool[f]; at = f; }
                if (cand.empty()) continue;
                made = entryFor(cand, false);
                if (made.empty() && down) made = entryFor(cand, true);
                if (made.empty()) continue;
                P = cand;
                if (at < pool.size()) pool.erase(pool.begin() + static_cast<long>(at));
            }
            if (P.empty()) { if (std::getenv("CPP11_STEPPED")) std::fprintf(stderr, "stepped %s: no register for %s\n", v[i].ops[0].c_str(), T.c_str()); continue; }
            memSide[sideIndex(T)]--;
            memSide[sideIndex(P)]++;
            entry.insert(entry.end(), made.begin(), made.end());
            std::vector<std::string> ops = m.ops;
            ops[isStore(m.mnem) ? 1 : 0] = "*" + P + (down ? "--(" : "++(") + std::to_string(stride) + ")";
            if (std::getenv("CPP11_INDUCT")) std::fprintf(stderr, "induct%s -> P=%s stride=%ld base=%s S=%s after=%d\n", m.raw.c_str(), P.c_str(), stride, base.c_str(), S.c_str(), afterStep ? 1 : 0);
            v[body[b]] = rebuilt(m.mnem, ops);
            gone.insert(ta);
            if (!S.empty()) gone.insert(sa);
            if (down) gone.insert(subAt);
        }
        if (entry.empty()) continue;
        for (std::set<std::size_t>::const_iterator it = gone.begin(); it != gone.end(); ++it) v[body[*it]] = parse("");
        i = applyLoop(v, h, entry, i);
    }
}

// **A base address the loop makes afresh each turn from its counter is a pointer it steps**: in a rotated loop whose
// counter iv is stepped once by `ADD 1, iv, iv`, a register T written once in the body by an ADD whose value is an
// invariant plus iv times a stride - through ADD, SUB, SHL by a constant, MV, and MPY32 by an invariant register or a
// constant, no intermediate carried round the loop - and read as an address after it, is made once before the loop
// by those same lines, and stepped by the stride at the end of each turn; the ADD goes, and the lines that fed it are
// left to removeDead. T must be dead where the loop is entered and left. A biquad stage's `q + s*28`, read seven times,
// was a four-cycle MPY32 and an ADD at the head of every turn; an FFT butterfly's `re + (i + k)*4` the same, for a load
// and a store.
void steppedBases(std::vector<Line> &v) {
    computeLiveness(v);
    std::set<std::string> labels, named;
    for (std::size_t i = 0; i < v.size(); i++) {
        if (isLabel(v[i])) labels.insert(labelName(v[i]));
        for (std::size_t o = 0; o < v[i].ops.size(); o++) named.insert(v[i].ops[o]);
    }
    LabelIndex index;
    for (std::size_t i = 0; i < v.size(); i++) {
        if (!v[i].instr || v[i].verbatim || v[i].mnem != "B" || v[i].pred.empty() || !labels.count(v[i].ops[0])) continue;
        index.refresh(v);
        const std::size_t h = index.lastBefore(v[i].ops[0], i, i);
        if (h == i || index.uses(v[i].ops[0]) != 1 || h == 0) continue;
        std::size_t g = h;
        while (g > 0 && v[g - 1].instr && !isBranch(v[g - 1].mnem)) g--;
        if (g == 0 || !v[g - 1].instr || v[g - 1].mnem != "B" || v[g - 1].pred.empty()) continue;
        bool ok = true;
        std::vector<std::size_t> body, exits;
        std::set<std::string> inside;
        for (std::size_t k = h; k <= i; k++) if (isLabel(v[k])) inside.insert(labelName(v[k]));
        for (std::size_t k = h + 1; k < i && ok; k++) {
            if (isLabel(v[k])) { ok = passThrough(v[k], named); continue; }
            if (!v[k].instr || v[k].verbatim) ok = false;
            else if (isBranch(v[k].mnem)) { if (v[k].mnem != "B" || v[k].pred.empty() || inside.count(v[k].ops[0]) || !labels.count(v[k].ops[0])) ok = false; else exits.push_back(k); }
            else body.push_back(k);
        }
        if (!ok) continue;
        const std::uint64_t headIn = liveInAt(v, h);
        std::uint64_t liveAtExits = liveOutAt(v, i);
        for (std::size_t e = 0; e < exits.size(); e++) liveAtExits |= liveOutAt(v, exits[e]);
        std::map<std::string, int> writers;
        std::vector<std::vector<std::string> > reads(body.size()), writes(body.size());
        for (std::size_t b = 0; b < body.size(); b++) {
            readsAndWrites(v[body[b]], reads[b], writes[b]);
            for (std::size_t w = 0; w < writes[b].size(); w++) writers[writes[b][w]]++;
        }
        std::string iv; std::size_t stepAt = 0;
        for (std::size_t b = 0; b < body.size(); b++) {
            const Line &l = v[body[b]];
            if (l.mnem != "ADD" || !l.pred.empty() || l.ops.size() != 3 || writers[l.ops[2]] != 1) continue;
            if ((l.ops[0] == "1" && l.ops[1] == l.ops[2]) || (l.ops[1] == "1" && l.ops[0] == l.ops[2])) { if (!iv.empty()) { iv.clear(); break; } iv = l.ops[2]; stepAt = b; }
        }
        if (iv.empty()) continue;
        auto lastWrite = [&](const std::string &r, std::size_t b) -> std::size_t {
            for (std::size_t k = b; k-- > 0;) if (has(writes[k], r)) return k;
            return body.size();
        };
        // r's value just before body line b as an invariant plus iv times (c, or the invariant register R): the lines
        // that make it gathered in chain, and whether they read iv before its step or after.
        // rs: R is taken shifted left by so many bits (`cw[k * step]`: step, by 2). key: the value spelled over the
        // invariants and the counter, so that two registers that hold one address are told to.
        struct Form { long c = 0; std::string R; int rs = 0; bool before = false, after = false; std::string key; };
        std::set<std::size_t> chain;
        std::map<std::string, Form> pointerForm;                        // a pointer made here: what it holds before its step
        std::function<bool(const std::string &, std::size_t, int, Form &)> formOf = [&](const std::string &r, std::size_t b, int depth, Form &f) -> bool {
            f = Form();
            if (depth > 8) return false;
            if (isNumber(r)) { f.key = r; return true; }
            if (!sideOf(r)) return false;
            if (r == iv) {
                const std::size_t w = lastWrite(iv, b);
                f.c = 1;
                if (w == body.size()) { f.before = true; f.key = "i"; return true; }
                if (w == stepAt) { f.after = true; f.key = "I"; return true; }
                return false;
            }
            if (pointerForm.count(r)) { f = pointerForm[r]; return true; }
            if (!writers.count(r)) { f.key = r; return true; }          // invariant
            const std::size_t w = lastWrite(r, b);
            if (w == body.size()) return false;                         // carried round the loop
            const Line &l = v[body[w]];
            if (!l.pred.empty() || l.ops.empty() || l.ops.back() != r || (headIn & bitOf(r))) return false;
            chain.insert(w);
            Form a, c2;
            auto merge = [&](const Form &x, const Form &y, long sign) -> bool {
                if (!x.R.empty() && !y.R.empty()) return false;
                if ((!x.R.empty() && y.c != 0) || (!y.R.empty() && x.c != 0)) return false;
                f.c = x.c + sign * y.c;
                f.R = x.R.empty() ? y.R : x.R;
                f.rs = x.R.empty() ? y.rs : x.rs;
                if (!y.R.empty() && sign < 0) return false;
                f.before = x.before || y.before; f.after = x.after || y.after;
                f.key = sign > 0 ? "(+ " + std::min(x.key, y.key) + " " + std::max(x.key, y.key) + ")" : "(- " + x.key + " " + y.key + ")";
                return true;
            };
            if ((l.mnem == "ADD" || l.mnem == "SUB") && l.ops.size() == 3) {
                if (!formOf(l.ops[0], w, depth + 1, a) || !formOf(l.ops[1], w, depth + 1, c2)) return false;
                return merge(a, c2, l.mnem == "ADD" ? 1 : -1);
            }
            if (l.mnem == "MV" && l.ops.size() == 2) return formOf(l.ops[0], w, depth + 1, f) && (chain.insert(w), true);
            if (l.mnem == "SHL" && l.ops.size() == 3 && isNumber(l.ops[1])) {
                if (!formOf(l.ops[0], w, depth + 1, a)) return false;
                const long k = std::atol(l.ops[1].c_str());
                if (k < 0 || k > 12 || (!a.R.empty() && a.rs + k > 12)) return false;
                f = a; f.c = a.c << k;
                if (!a.R.empty()) f.rs = a.rs + static_cast<int>(k);
                f.key = "(<< " + a.key + " " + l.ops[1] + ")";
                return true;
            }
            if (l.mnem == "MPY32" && l.ops.size() == 3) {
                for (int s = 0; s < 2; s++) {
                    const std::string &x = l.ops[static_cast<std::size_t>(s)], &y = l.ops[static_cast<std::size_t>(1 - s)];
                    if (!formOf(x, w, depth + 1, a)) continue;
                    const std::string key = "(* " + std::min(a.key, y) + " " + std::max(a.key, y) + ")";
                    if (isNumber(y) && a.R.empty()) { f = a; f.c = a.c * std::atol(y.c_str()); f.key = key; return true; }
                    if (sideOf(y) && !writers.count(y) && !pointerForm.count(y) && a.R.empty() && a.c == 1) { f = a; f.c = 0; f.R = y; f.rs = 0; f.key = key; return true; }
                    if (sideOf(y) && !writers.count(y) && !pointerForm.count(y) && a.R.empty() && a.c == 0) { f = a; f.key = key; return true; }
                }
                return false;
            }
            return false;
        };
        std::vector<Line> entry;
        std::set<std::size_t> gone;
        std::vector<Line> steps;
        std::set<std::string> taken;
        // **A register the body writes again may still be a pointer, under a name of its own** (cpp11 1.89): the
        // renaming before this pass hands the same few registers to one value after another, so an FFT butterfly's
        // `cw + k*step*4` sat in a register written twice a turn and stayed a MPY32, a SHL and an ADD. Such a value
        // takes a register no line from the block before the loop to its back branch names, dead where the loop is
        // entered and left, and its readers up to T's next write are renamed to it. Two registers that hold one
        // address (the same key) share one pointer; a stride that is a register shifted (step, by 2) is shifted once
        // before the loop into a register of its own.
        std::set<std::string> regionNamed;
        for (std::size_t k = g; k <= i; k++) { std::vector<std::string> regs; registersIn(v[k].raw, regs); regionNamed.insert(regs.begin(), regs.end()); }
        std::set<std::string> freshTaken;
        auto fresh = [&](char side) -> std::string {
            for (int pass = 0; pass < 2; pass++) {
                const char c = pass == 0 ? side : (side == 'A' ? 'B' : 'A');
                for (int k = 0; k < 22; k++) {
                    const int n = k < 16 ? 16 + k : (c == 'A' ? 3 : 4) + (k - 16);
                    if (n > 9 && n < 16) continue;
                    const std::string r = std::string(1, c) + std::to_string(n);
                    if (regionNamed.count(r) || freshTaken.count(r) || (headIn & bitOf(r)) || (liveAtExits & bitOf(r))) continue;
                    return r;
                }
            }
            return std::string();
        };
        std::map<std::string, std::string> pointerOf;                   // key -> the pointer that holds it
        std::map<std::string, std::string> strideOf;                    // R<<rs -> the register that holds it
        for (std::size_t ta = 0; ta < body.size(); ta++) {
            const Line &add = v[body[ta]];
            // A register plus a constant is an offset from a base the loop has already: left for foldAddressing to make
            // `*+R(k)`, one pointer stepped rather than one per field.
            if (add.mnem != "ADD" || !add.pred.empty() || add.ops.size() != 3 || !sideOf(add.ops[2]) || isNumber(add.ops[0]) || isNumber(add.ops[1])) continue;
            const std::string T = add.ops[2];
            if (T == iv || (headIn & bitOf(T)) || T == "A15" || T == "B15" || taken.count(T) || pointerForm.count(T) || has(reads[ta], T)) { if (std::getenv("CPP11_STEPPED") && std::atoi(std::getenv("CPP11_STEPPED")) > 1) std::fprintf(stderr, "stepped %s:%s not a candidate (head %d taken %d pointer %d self %d)\n", v[i].ops[0].c_str(), add.raw.c_str(), (headIn & bitOf(T)) ? 1 : 0, static_cast<int>(taken.count(T)), static_cast<int>(pointerForm.count(T)), has(reads[ta], T) ? 1 : 0); continue; }
            // T's value lives to T's next write in the body, if there is one.
            std::size_t webEnd = body.size();
            for (std::size_t b = ta + 1; b < body.size(); b++) if (has(writes[b], T)) { webEnd = b; break; }
            const bool whole = writers[T] == 1 && !(liveAtExits & bitOf(T));        // T itself may be the pointer
            if (!whole) {
                if (skipped("basename")) continue;
                if (webEnd == body.size() && (liveAtExits & bitOf(T))) continue;   // the value leaves the loop in T
                bool leaves = false;
                for (std::size_t e = 0; e < exits.size(); e++)
                    if (exits[e] > body[ta] && (webEnd == body.size() || exits[e] < body[webEnd]) && (liveOutAt(v, exits[e]) & bitOf(T))) leaves = true;
                if (leaves) continue;
            }
            // Read as an address after it, so that a pointer pays.
            bool asAddress = false;
            for (std::size_t b = ta + 1; b < body.size() && b <= webEnd && !asAddress; b++)
                for (std::size_t o = 0; o < v[body[b]].ops.size(); o++)
                    if (v[body[b]].ops[o][0] == '*' && renamed(v[body[b]].ops[o], T, "A31") != v[body[b]].ops[o]) asAddress = true;
            if (!asAddress) { if (std::getenv("CPP11_STEPPED") && std::atoi(std::getenv("CPP11_STEPPED")) > 1) std::fprintf(stderr, "stepped %s:%s no address read\n", v[i].ops[0].c_str(), add.raw.c_str()); continue; }
            chain.clear();
            Form f;
            if (!formOf(T, ta + 1, 0, f) || (f.c == 0 && f.R.empty()) || (f.before && f.after)) { if (std::getenv("CPP11_STEPPED")) std::fprintf(stderr, "stepped %s: %s no form (c %ld R %s key %s)\n", v[i].ops[0].c_str(), T.c_str(), f.c, f.R.c_str(), f.key.c_str()); continue; }
            const std::map<std::string, std::string>::const_iterator shared = pointerOf.find(f.key);
            std::string P = shared != pointerOf.end() ? shared->second : whole ? T : fresh(sideOf(T));
            if (P.empty()) { if (std::getenv("CPP11_STEPPED")) std::fprintf(stderr, "stepped %s: no register for %s\n", v[i].ops[0].c_str(), T.c_str()); continue; }
            // T's readers take P where P is not T: every one must be able to.
            std::vector<std::pair<std::size_t, Line> > web;
            if (P != T) {
                bool can = true;
                for (std::size_t b = ta + 1; b < body.size() && b <= webEnd && can; b++) {
                    const Line &u = v[body[b]];
                    if (!has(reads[b], T)) continue;
                    if (!u.pred.empty() && renamed(u.pred, T, P) != u.pred) { can = false; break; }
                    std::vector<std::string> ops = u.ops;
                    const std::size_t last = isStore(u.mnem) || u.mnem == "B" || ops.back()[0] == '*' ? ops.size() : ops.size() - 1;
                    for (std::size_t o = 0; o < ops.size() && can; o++) {
                        if ((o >= last && ops[o][0] != '*') || renamed(ops[o], T, P) == ops[o]) continue;
                        if (ops[o].find(':') != std::string::npos) { can = false; break; }
                        ops[o] = renamed(ops[o], T, P);
                        if (ops[o][0] == '*') { std::vector<std::string> m; registersIn(ops[o], m); if (m.size() > 1 && sideOf(m[0]) != sideOf(m[1])) can = false; }
                    }
                    if (!can) break;
                    const Line r2 = rebuilt(u.mnem, ops, u.pred);
                    if (crossings(r2) > 1 || (unitsFor(r2) == 0 && !isLoad(r2.mnem) && !isStore(r2.mnem))) { can = false; break; }
                    web.push_back(std::make_pair(b, r2));
                }
                if (!can) { if (std::getenv("CPP11_STEPPED")) std::fprintf(stderr, "stepped %s: a reader of %s cannot take %s\n", v[i].ops[0].c_str(), T.c_str(), P.c_str()); continue; }
            }
            if (shared == pointerOf.end()) {
                // The lines that make the value, made once before the loop as they are, in their order - the last into P.
                std::vector<Line> made;
                for (std::set<std::size_t>::const_iterator it = chain.begin(); it != chain.end(); ++it) {
                    Line m = v[body[*it]];
                    if (*it == ta && P != T) { std::vector<std::string> ops = m.ops; ops.back() = P; m = rebuilt(m.mnem, ops, m.pred); if (crossings(m) > 1 || unitsFor(m) == 0) { made.clear(); break; } }
                    made.push_back(m);
                }
                if (made.empty()) continue;
                Line stepLine;
                std::string strideReg, strideKey;
                Line strideLine;
                if (!f.R.empty() && f.rs > 0) {
                    strideKey = f.R + "<<" + std::to_string(f.rs);
                    if (strideOf.count(strideKey)) strideReg = strideOf[strideKey];
                    else { const bool held = P != T && freshTaken.insert(P).second; strideReg = fresh(sideOf(P)); if (held) freshTaken.erase(P); if (strideReg.empty() || strideReg == P) continue; strideLine = make("SHL", f.R, std::to_string(f.rs), strideReg); if (crossings(strideLine) > 1 || unitsFor(strideLine) == 0) continue; }
                    stepLine = make("ADD", strideReg, P, P);
                }
                else if (!f.R.empty()) stepLine = make("ADD", f.R, P, P);
                else if (f.c >= -16 && f.c <= 15) stepLine = make("ADD", std::to_string(f.c), P, P);
                else if (f.c >= -32768 && f.c <= 32767) stepLine = parse("\tADDK\t" + std::to_string(f.c) + ", " + P);
                else continue;
                if (stepLine.mnem != "ADDK" && !legalForm(stepLine)) continue;
                if (strideLine.instr) { made.push_back(strideLine); strideOf[strideKey] = strideReg; freshTaken.insert(strideReg); }
                if (f.after) made.push_back(stepLine);
                if (std::getenv("CPP11_STEPPED")) std::fprintf(stderr, "stepped %s: %s%s by %s (%zu lines made before)\n", v[i].ops[0].c_str(), P.c_str(), P != T ? (" for " + T).c_str() : "", f.R.empty() ? std::to_string(f.c).c_str() : (f.R + (f.rs ? "<<" + std::to_string(f.rs) : "")).c_str(), chain.size());
                entry.insert(entry.end(), made.begin(), made.end());
                steps.push_back(stepLine);
                pointerOf[f.key] = P;
                pointerForm[P] = f;
                if (P != T) freshTaken.insert(P);
            } else if (std::getenv("CPP11_STEPPED")) std::fprintf(stderr, "stepped %s: %s shares %s\n", v[i].ops[0].c_str(), T.c_str(), P.c_str());
            for (std::size_t x = 0; x < web.size(); x++) {
                v[body[web[x].first]] = web[x].second;
                reads[web[x].first].clear(); writes[web[x].first].clear();
                readsAndWrites(v[body[web[x].first]], reads[web[x].first], writes[web[x].first]);
            }
            gone.insert(ta);
            if (P == T) taken.insert(T);
        }
        if (entry.empty()) continue;
        for (std::set<std::size_t>::const_iterator it = gone.begin(); it != gone.end(); ++it) v[body[*it]] = parse("");
        // The steps at the end of the turn: after every read of T, before the compare the back branch reads (the
        // pipeliner finds the two together), else before the branch.
        std::size_t at = i;
        {
            std::vector<std::string> r, w;
            readsAndWrites(v[i - 1], r, w);
            const std::string P = v[i].pred[0] == '!' ? v[i].pred.substr(1) : v[i].pred;
            if (v[i - 1].instr && has(w, P)) at = i - 1;
        }
        v.insert(v.begin() + static_cast<long>(at), steps.begin(), steps.end());
        i += steps.size();
        i = applyLoop(v, h, entry, i);
    }
}

// **A loop that fills memory with one value stores doublewords**: a rotated loop of `ADD 1, iv, iv`, `STB|STH|STW V,
// *P++(k)` and the compare of iv against a bound the loop never writes - K elements, known at entry - becomes, past 15
// elements, a loop up to the next 8-byte boundary, `STDW` of the value replicated, and the elements left over.
void widenFills(std::vector<Line> &v) {
    computeLiveness(v);
    std::set<std::string> labels, named;
    for (std::size_t i = 0; i < v.size(); i++) {
        if (isLabel(v[i])) labels.insert(labelName(v[i]));
        for (std::size_t o = 0; o < v[i].ops.size(); o++) named.insert(v[i].ops[o]);
    }
    LabelIndex index;
    for (std::size_t i = 0; i + 1 < v.size(); i++) {
        if (!v[i].instr || v[i].mnem != "B" || v[i].pred.empty() || !labels.count(v[i].ops[0]) || !isLabel(v[i + 1])) continue;
        index.refresh(v);
        std::size_t h = index.lastBefore(v[i].ops[0], i, i);
        const int uses = index.uses(v[i].ops[0]);
        if (h == i || uses != 1 || h == 0) continue;
        std::size_t g = h;
        while (g > 0 && v[g - 1].instr && !isBranch(v[g - 1].mnem)) g--;
        if (g == 0 || !v[g - 1].instr || v[g - 1].mnem != "B" || v[g - 1].pred.empty()) continue;
        std::vector<std::size_t> body;
        bool ok = true;
        for (std::size_t k = h + 1; k < i && ok; k++) {
            if (isLabel(v[k])) { ok = passThrough(v[k], named); continue; }
            if (!v[k].instr || !v[k].pred.empty()) ok = false; else body.push_back(k);
        }
        if (!ok || body.size() != 3) continue;
        // The three: the step, the store through the stepped pointer, and the compare the branch reads.
        std::string iv, V, P, n, C = v[i].pred[0] == '!' ? v[i].pred.substr(1) : v[i].pred;
        const bool negated = v[i].pred[0] == '!';
        long k = 0; std::size_t stepAt = 0, cmpAt = 0, storeAt = 0; bool plusOne = false;
        for (std::size_t b = 0; b < 3; b++) {
            const Line &l = v[body[b]];
            if (l.mnem == "ADD" && l.ops.size() == 3 && ((l.ops[0] == "1" && l.ops[1] == l.ops[2]) || (l.ops[1] == "1" && l.ops[0] == l.ops[2])) && iv.empty()) { iv = l.ops[2]; stepAt = b; }
            else if (isStore(l.mnem) && l.ops.size() == 2 && P.empty() && !volatileAccess(l) && (l.mnem == "STB" || l.mnem == "STH" || l.mnem == "STW")) {
                long by = 0;
                P = steppedRegister(l, by); V = l.ops[0]; k = accessSize(l.mnem); storeAt = b;
                if (by != k || P.empty() || !sideOf(V)) P.clear();
            } else if ((l.mnem == "CMPLT" || l.mnem == "CMPGT") && l.ops.size() == 3 && l.ops[2] == C && cmpAt == 0 && b > 0) cmpAt = b;
        }
        if (iv.empty() || P.empty() || cmpAt == 0 || cmpAt < stepAt) continue;
        const Line &c = v[body[cmpAt]];
        const bool lt = c.mnem == "CMPLT";
        if (lt == !negated) { if (c.ops[0] != iv) continue; n = c.ops[1]; }
        else { if (c.ops[1] != iv) continue; n = c.ops[0]; }
        plusOne = negated;
        if (n == iv || n == P || n == V || P == iv || V == iv || V == P || P == "A15" || P == "B15" || (!isNumber(n) && !sideOf(n))) continue;
        if (storeAt == cmpAt || (liveOutAt(v, i) & bitOf(C)) || (liveInAt(v, i + 1) & bitOf(C))) continue;
        const std::uint64_t liveAtExits = liveOutAt(v, i) | liveInAt(v, i + 1), liveHead = liveInAt(v, h);
        std::set<std::string> used;
        used.insert(iv); used.insert(P); used.insert(V); used.insert(C); if (!isNumber(n)) used.insert(n);
        const char S = sideOf(P), SV = sideOf(V);
        // Seven registers beside the pointer and a condition, from what the loop never names and nothing after it reads.
        auto takeReg = [&](char side, bool pair) -> std::string {
            for (int kk = 3; kk < 32; kk++) {
                if ((kk >= 10 && kk <= 15) || (side == 'B' && kk == 3) || (pair && kk % 2)) continue;
                std::string r = std::string(1, side) + std::to_string(kk), r2 = std::string(1, side) + std::to_string(kk + 1);
                if (used.count(r) || (liveAtExits & bitOf(r)) || (liveHead & bitOf(r))) continue;
                if (pair && (kk + 1 >= 32 || used.count(r2) || (liveAtExits & bitOf(r2)) || (liveHead & bitOf(r2)))) continue;
                used.insert(r); if (pair) used.insert(r2);
                return r;
            }
            return "";
        };
        std::string cond;
        for (int kk = 0; kk < 3 && cond.empty(); kk++) {
            std::string r = std::string(1, S) + std::to_string(kk);
            if (!used.count(r) && !(liveAtExits & bitOf(r)) && !(liveHead & bitOf(r))) { cond = r; used.insert(r); }
        }
        const std::string K = takeReg(S, false), A = takeReg(S, false), M = takeReg(S, false), T = takeReg(S, false), X = takeReg(S, false), lo = takeReg(SV, true);
        if (cond.empty() || K.empty() || A.empty() || M.empty() || T.empty() || X.empty() || lo.empty()) continue;
        const std::string hi = std::string(1, lo[0]) + std::to_string(std::atoi(lo.c_str() + 1) + 1);
        const int log2k = k == 1 ? 0 : k == 2 ? 1 : 2, per = 3 - log2k;
        std::vector<Line> out;
        bool legal = true;
        // A line with a form, a crossed first source brought over through X where the machine has none for it.
        auto put = [&](Line l) {
            if (legalForm(l)) { out.push_back(l); return; }
            if (l.ops.size() == 3 && sideOf(l.ops[0]) && sideOf(l.ops[0]) != sideOf(l.ops[2])) {
                Line mv = make("MV", l.ops[0], X), again = rebuilt(l.mnem, std::vector<std::string>{ X, l.ops[1], l.ops[2] }, l.pred);
                if (legalForm(mv) && legalForm(again)) { out.push_back(mv); out.push_back(again); return; }
            }
            legal = false;
        };
        // Each loop is named `$fill`: memory-bound on this part, so the pipeliner leaves them as written rather than unroll them.
        const std::string base = labelName(v[h]), Lh = base + "$fh$fill", Lw = base + "$fw", Lk = base + "$fw$fill", Lt = base + "$ft$fill", exit = labelName(v[i + 1]);
        auto branch = [&](const std::string &to, const std::string &pred) { out.push_back(rebuilt("B", std::vector<std::string>(1, to), pred)); };
        if (isNumber(n)) {
            const long nk = std::atol(n.c_str());
            if (nk >= -32768 && nk <= 32767) put(make("MVK", n, K)); else { put(make("MVKL", n, K)); put(make("MVKH", n, K)); }
            put(make("SUB", K, iv, K));
        } else put(make("SUB", n, iv, K));
        if (plusOne) put(make("ADD", "1", K, K));
        put(make("CMPGT", "15", K, cond)); branch(base, cond);
        if (k == 1) { put(rebuilt("EXTU", std::vector<std::string>{ V, "24", "24", lo })); put(make("SHL", lo, "8", hi)); put(make("OR", lo, hi, lo)); put(make("SHL", lo, "16", hi)); put(make("OR", lo, hi, lo)); put(make("MV", lo, hi)); }
        else if (k == 2) { put(rebuilt("EXTU", std::vector<std::string>{ V, "16", "16", lo })); put(make("SHL", lo, "16", hi)); put(make("OR", lo, hi, lo)); put(make("MV", lo, hi)); }
        else { put(make("MV", V, lo)); put(make("MV", V, hi)); }
        put(make("NEG", P, A)); put(make("AND", "7", A, A)); if (log2k) put(make("SHR", A, std::to_string(log2k), A));
        put(make("SUB", K, A, M)); put(make("SHR", M, std::to_string(per), M));
        put(make("SHL", M, std::to_string(per), T)); put(make("SUB", K, T, T)); put(make("SUB", T, A, T));
        put(make("ADD", K, iv, iv));
        put(make("CMPEQ", "0", A, cond)); branch(Lw, cond);
        out.push_back(parse(Lh + ":"));
        out.push_back(v[body[storeAt]]); put(make("SUB", A, "1", A)); put(make("CMPGT", A, "0", cond)); branch(Lh, cond);
        out.push_back(parse(Lh + "$x:"));
        out.push_back(parse(Lw + ":"));
        put(make("MVK", "0", X));
        out.push_back(parse(Lk + ":"));
        put(make("STDW", hi + ":" + lo, "*" + P + "++(8)")); put(make("ADD", "1", X, X)); put(make("CMPLT", X, M, cond)); branch(Lk, cond);
        out.push_back(parse(Lk + "$x:"));
        put(make("CMPEQ", "0", T, cond)); branch(exit, cond);
        out.push_back(parse(Lt + ":"));
        out.push_back(v[body[storeAt]]); put(make("SUB", T, "1", T)); put(make("CMPGT", T, "0", cond)); branch(Lt, cond);
        out.push_back(parse(Lt + "$x:"));
        branch(exit, "");
        if (!legal) continue;
        if (std::getenv("CPP11_FILL")) std::fprintf(stderr, "fill %s: %s of %s through %s, %ld-byte elements\n", base.c_str(), v[body[storeAt]].mnem.c_str(), V.c_str(), P.c_str(), k);
        i = applyLoop(v, h, out, i);
    }
}

// **An index scaled by the access width goes into the access**: `SHL I, log2(size), T` read by `ADD R, T, U`s whose U is first touched by a load or store through `*U` of that width (U dead after, or the load's own destination, R untouched between) becomes `*+R[I]`, the machine scaling a register offset itself, and the ADD goes; the SHL goes too once every reader folded.
// I stepped before the last access, or on the other side from an R, makes the SHL `MV I, T` and the accesses `*+R[T]` - which wants every reader folded and T on each R's side.
bool foldScaledIndex(std::vector<Line> &v, std::size_t i, const std::set<std::string> &named) {
    const Line &l = v[i];
    if (l.mnem != "SHL" || l.ops.size() != 3 || !isNumber(l.ops[1]) || !sideOf(l.ops[0]) || !sideOf(l.ops[2]) || l.ops[0] == l.ops[2]) return false;
    const std::string I = l.ops[0], T = l.ops[2];
    const long shift = std::atol(l.ops[1].c_str());
    if (shift < 0 || shift > 3) return false;
    struct Use { std::size_t add, access; std::string R, U; bool iWritten; };
    std::vector<Use> uses;
    std::vector<std::size_t> unfolded;                            // readers of T that are not such an ADD
    bool iWritten = false, tLive = true;
    std::size_t last = i;
    for (std::size_t j = i + 1; j < v.size(); j++) {
        if (isLabel(v[j]) && passThrough(v[j], named)) continue;
        if (blockEnd(v[j])) { tLive = !deadAfter(v, j - 1, T); break; }
        std::vector<std::string> r2, w2;
        readsAndWrites(v[j], r2, w2);
        if (has(w2, I)) iWritten = true;
        if (has(r2, T) && has(w2, T)) { unfolded.push_back(j); tLive = false; break; }   // reads T, then ends it
        if (has(w2, T)) { tLive = false; break; }                 // T written over: nothing after reads this value
        if (!has(r2, T)) continue;
        const Line &a = v[j];
        const bool shape = a.pred.empty() && a.mnem == "ADD" && a.ops.size() == 3 && a.ops[2] != T && a.ops[2] != I &&
                           ((a.ops[0] == T && sideOf(a.ops[1]) && a.ops[1] != T) || (a.ops[1] == T && sideOf(a.ops[0]) && a.ops[0] != T));
        if (!shape) { unfolded.push_back(j); continue; }
        Use u{ j, 0, a.ops[0] == T ? a.ops[1] : a.ops[0], a.ops[2], iWritten };
        if (u.R == "A15" || u.R == "B15" || u.U == "A15" || u.U == "B15" || u.R == I) { unfolded.push_back(j); continue; }
        for (std::size_t k = j + 1; k < v.size() && u.access == 0; k++) {
            if (isLabel(v[k]) && passThrough(v[k], named)) continue;
            if (blockEnd(v[k])) break;
            std::vector<std::string> r3, w3;
            readsAndWrites(v[k], r3, w3);
            const bool access = v[k].pred.empty() && v[k].ops.size() == 2 && (isLoad(v[k].mnem) || isStore(v[k].mnem));
            if (has(w3, u.R) || has(w3, T) || has(w3, I)) { if (!(access && isLoad(v[k].mnem) && v[k].ops[1] == u.R && has(r3, u.U) && !has(w3, T) && !has(w3, I))) break; }
            if (!has(r3, u.U) && !has(w3, u.U)) continue;
            if (!access) break;
            const std::size_t m = isStore(v[k].mnem) ? 1 : 0;
            if (v[k].ops[m] != "*" + u.U || accessSize(v[k].mnem) != (1L << shift)) break;
            std::vector<std::string> data;
            registersIn(v[k].ops[1 - m], data);
            if (has(data, u.R) || has(data, T) || has(data, I)) break;
            if (!(has(data, u.U) || deadAfter(v, k, u.U))) break;
            u.access = k;
        }
        if (u.access == 0) { unfolded.push_back(j); continue; }
        uses.push_back(u);
        if (u.access > last) last = u.access;
    }
    if (uses.empty()) return false;
    // Direct: I itself is the offset, so I must hold its value through the last folded access and sit on each R's side.
    bool direct = true;
    for (std::size_t k = 0; k < uses.size(); k++) direct = direct && !uses[k].iWritten && sideOf(I) == sideOf(uses[k].R);
    for (std::size_t j = i + 1; j <= last && direct; j++) {        // stepped between an ADD and its access, too
        std::vector<std::string> r2, w2;
        if (v[j].instr) { readsAndWrites(v[j], r2, w2); if (has(w2, I)) direct = false; }
    }
    if (!direct) {
        if (!unfolded.empty() || tLive) return false;
        for (std::size_t k = 0; k < uses.size(); k++) if (sideOf(T) != sideOf(uses[k].R)) return false;
    }
    const std::string X = direct ? I : T;
    std::vector<std::size_t> gone;
    for (std::size_t k = 0; k < uses.size(); k++) {
        const Line &u = v[uses[k].access];
        const std::size_t m = isStore(u.mnem) ? 1 : 0;
        std::vector<std::string> ops = u.ops;
        ops[m] = "*+" + uses[k].R + "[" + X + "]";
        v[uses[k].access] = rebuilt(u.mnem, ops);
        gone.push_back(uses[k].add);
    }
    if (direct && unfolded.empty() && !tLive) gone.push_back(i);
    else if (!direct) v[i] = rebuilt("MV", std::vector<std::string>{ I, T });
    std::sort(gone.begin(), gone.end());
    for (std::size_t k = gone.size(); k-- > 0;) v.erase(v.begin() + static_cast<long>(gone[k]));
    return true;
}

// **Addresses folded into the access**: `ADD R, k, T` whose one reader is a load or store through `*T`, T dead
// after, is `*+R(k)`; and `*R` followed by `ADD k, R, R` with nothing touching R between, k whole elements
// up to 31, is `*R++` or `*R++[n]` and the ADD goes - `SUB` the same way with a minus.
void foldAddressing(std::vector<Line> &v) {
    LivenessHeld held(v, "foldAddressing");   // An address goes into its access later in the run, the register it lived in dead after; I and R stay unwritten.
    std::set<std::string> named;
    for (std::size_t i = 0; i < v.size(); i++) for (std::size_t o = 0; o < v[i].ops.size(); o++) named.insert(v[i].ops[o]);
    for (std::size_t i = 0; i + 1 < v.size(); i++) {
        const Line &l = v[i];
        if (!l.instr || !l.pred.empty()) continue;
        if (!skipped("index") && foldScaledIndex(v, i, named)) { i--; continue; }
        std::vector<std::string> reads, writes;
        readsAndWrites(l, reads, writes);
        // `ADD k, R, R` whose next touch of R is an access through `*R` is that access through `*++R(k)`.
        if ((l.mnem == "ADD" || l.mnem == "SUB") && l.ops.size() == 3 && writes.size() == 1 && l.ops[2] == writes[0] &&
            sideOf(writes[0]) && writes[0] != "A15" && writes[0] != "B15" && (isNumber(l.ops[0]) != isNumber(l.ops[1])) &&
            (isNumber(l.ops[0]) ? l.ops[1] : l.ops[0]) == writes[0] && !(l.mnem == "SUB" && isNumber(l.ops[0]))) {
            const std::string R = writes[0];
            long k = std::atol((isNumber(l.ops[0]) ? l.ops[0] : l.ops[1]).c_str());
            if (l.mnem == "SUB") k = -k;
            for (std::size_t j = i + 1; j < v.size(); j++) {
                if (isLabel(v[j]) && passThrough(v[j], named)) continue;
                if (blockEnd(v[j])) break;
                std::vector<std::string> r2, w2;
                readsAndWrites(v[j], r2, w2);
                if (!has(r2, R) && !has(w2, R)) continue;
                const Line &u = v[j];
                if (u.pred.empty() && u.ops.size() == 2 && (isLoad(u.mnem) || isStore(u.mnem))) {
                    const std::size_t at = isStore(u.mnem) ? 1 : 0;
                    const long size = accessSize(u.mnem), mag = k < 0 ? -k : k;
                    std::vector<std::string> data;
                    registersIn(u.ops[1 - at], data);
                    if (u.ops[at] == "*" + R && mag != 0 && mag % size == 0 && mag <= 31 && !has(data, R)) {
                        std::vector<std::string> ops = u.ops;
                        ops[at] = (k < 0 ? "*--" : "*++") + R + "(" + std::to_string(mag) + ")";
                        v[j] = rebuilt(u.mnem, ops);
                        v.erase(v.begin() + static_cast<long>(i));
                        i--;
                    }
                }
                break;
            }
            continue;
        }
        if ((l.mnem == "ADD" || l.mnem == "SUB" || l.mnem == "SUBAW") && l.ops.size() == 3 && writes.size() == 1 && !has(reads, writes[0])) {
            const bool k0 = isNumber(l.ops[0]), k1 = isNumber(l.ops[1]);
            if (l.mnem != "ADD" && !k1) continue;
            if (k0 == k1) continue;
            const std::string R = withoutMarks(k0 ? l.ops[1] : l.ops[0]), T = writes[0];   // an object's A15: the access names the frame
            long k = std::atol((k0 ? l.ops[0] : l.ops[1]).c_str());
            if (l.mnem == "SUBAW") k *= 4;             // scaled by the word
            if (l.mnem != "ADD") k = -k;
            if (!sideOf(R) || R == T) continue;
            for (std::size_t j = i + 1; j < v.size(); j++) {
                if (isLabel(v[j]) && passThrough(v[j], named)) continue;
                if (blockEnd(v[j])) break;
                std::vector<std::string> r2, w2;
                readsAndWrites(v[j], r2, w2);
                const bool access = v[j].pred.empty() && v[j].ops.size() == 2 && (isLoad(v[j].mnem) || isStore(v[j].mnem));
                if (has(w2, R) && !(access && isLoad(v[j].mnem) && v[j].ops[1] == R && has(r2, T))) break;   // the load through *T into R reads R first; any other leaves R a new value
                if (!has(r2, T) && !has(w2, T)) continue;
                const Line &u = v[j];
                if (access) {
                    const std::size_t at = isStore(u.mnem) ? 1 : 0;
                    const long size = accessSize(u.mnem), mag = k < 0 ? -k : k;
                    std::vector<std::string> data;
                    registersIn(u.ops[1 - at], data);
                    if (u.ops[at] == "*" + T && mag % size == 0 && mag / size <= 31 && (!has(data, R) || isLoad(u.mnem)) && (has(data, T) || deadAfter(v, j, T))) {
                        std::vector<std::string> ops = u.ops;
                        ops[at] = mag == 0 ? "*" + R : (k < 0 ? "*-" : "*+") + R + "(" + std::to_string(mag) + ")";
                        v[j] = rebuilt(u.mnem, ops);
                        v.erase(v.begin() + static_cast<long>(i));
                        i--;
                    }
                }
                break;
            }
            continue;
        }
        if ((isLoad(l.mnem) || isStore(l.mnem)) && l.ops.size() == 2) {
            const std::size_t at = isStore(l.mnem) ? 1 : 0;
            if (l.ops[at].size() < 2 || l.ops[at][0] != '*' || !sideOf(l.ops[at].substr(1))) continue;
            const std::string R = l.ops[at].substr(1);
            std::vector<std::string> data;
            registersIn(l.ops[1 - at], data);
            if (has(data, R) || R == "A15" || R == "B15") continue;      // a push keeps its shape
            for (std::size_t j = i + 1; j < v.size(); j++) {
                if (isLabel(v[j]) && passThrough(v[j], named)) continue;
                if (blockEnd(v[j])) break;
                std::vector<std::string> r2, w2;
                readsAndWrites(v[j], r2, w2);
                if (!has(r2, R) && !has(w2, R)) continue;
                const Line &u = v[j];
                const bool k0 = u.ops.size() == 3 && isNumber(u.ops[0]), k1 = u.ops.size() == 3 && isNumber(u.ops[1]);
                if (u.pred.empty() && (u.mnem == "ADD" || u.mnem == "SUB") && u.ops.size() == 3 && u.ops[2] == R && (k0 != k1) &&
                    (k0 ? u.ops[1] : u.ops[0]) == R && !(u.mnem == "SUB" && k0)) {
                    long k = std::atol((k0 ? u.ops[0] : u.ops[1]).c_str());
                    if (u.mnem == "SUB") k = -k;
                    const long size = accessSize(l.mnem), mag = k < 0 ? -k : k;
                    if (mag != 0 && mag % size == 0 && mag / size <= 31) {
                        std::vector<std::string> ops = l.ops;
                        ops[at] = "*" + R + (k < 0 ? "--" : "++") + "(" + std::to_string(mag) + ")";
                        v[i] = rebuilt(l.mnem, ops);
                        v.erase(v.begin() + static_cast<long>(j));
                    }
                }
                break;
            }
        }
    }
}

// **Jumps tidied**: what follows an unconditional branch up to the next label never runs; a branch to
// a label whose first instruction is an unconditional jump goes where that one goes; and a branch to
// the next label - or, last in the text, to the epilogue after it - is nothing.
void tidyJumps(std::vector<Line> &v) {
    std::set<std::string> labels;
    for (std::size_t i = 0; i < v.size(); i++) if (isLabel(v[i])) labels.insert(labelName(v[i]));
    std::vector<Line> out;
    for (std::size_t i = 0; i < v.size(); i++) {
        out.push_back(v[i]);
        if (!v[i].instr || v[i].mnem != "B" || !v[i].pred.empty() || isCall(v[i], labels)) continue;
        while (i + 1 < v.size() && v[i + 1].instr) i++;
    }
    v.swap(out);
    std::map<std::string, std::string> onward;          // a label whose first instruction is `B M`
    for (std::size_t i = 0; i < v.size(); i++) {
        if (!isLabel(v[i])) continue;
        std::size_t j = i + 1;
        while (j < v.size() && isLabel(v[j])) j++;
        if (j < v.size() && v[j].instr && v[j].mnem == "B" && v[j].pred.empty() && !isCall(v[j], labels) && !sideOf(v[j].ops[0]))
            onward[labelName(v[i])] = v[j].ops[0];
    }
    for (std::size_t i = 0; i < v.size(); i++) {
        if (!v[i].instr || v[i].mnem != "B" || sideOf(v[i].ops[0]) || isCall(v[i], labels)) continue;
        std::string t = v[i].ops[0];
        for (int hops = 0; hops < 8 && onward.count(t) && onward[t] != t; hops++) t = onward[t];
        if (t != v[i].ops[0]) v[i] = rebuilt("B", std::vector<std::string>(1, t), v[i].pred);
    }
    out.clear();
    for (std::size_t i = 0; i < v.size(); i++) {
        if (v[i].instr && v[i].mnem == "B" && !sideOf(v[i].ops[0]) && !isCall(v[i], labels)) {
            std::size_t j = i + 1;
            bool next = false;
            for (; j < v.size() && !v[j].instr; j++) if (isLabel(v[j]) && labelName(v[j]) == v[i].ops[0]) next = true;
            if (!next && j == v.size() && isReturn(v[i], labels)) next = true;
            if (next) continue;
        }
        out.push_back(v[i]);
    }
    v.swap(out);
}

bool isPush(const std::vector<Line> &v, std::size_t i) {
    return i + 1 < v.size() && v[i].raw == "\tSUB\tB15, 8, B15" && isStore(v[i + 1].mnem) &&
           v[i + 1].ops.size() == 2 && ((v[i + 1].ops[1] == "*B15" && (v[i + 1].mnem == "STW" || v[i + 1].mnem == "STDW")) ||
                                     (v[i + 1].ops[1] == "*+B15(4)" && v[i + 1].mnem == "STW"));
}
bool isPop(const std::vector<Line> &v, std::size_t i) {
    return i + 1 < v.size() && (v[i].mnem == "LDW" || v[i].mnem == "LDDW") && v[i].ops.size() == 2 &&
           (v[i].ops[0] == "*B15" || (v[i].ops[0] == "*+B15(4)" && v[i].mnem == "LDW")) && v[i + 1].raw == "\tADD\tB15, 8, B15";
}

// Where a straight path can stop, for A16-A31 (foldPushPop's registers): the
// lines ending every path (no instruction, CALLP, B) and each register's users;
// a path's answer is found by lookup, not by walking every line between.
class PathStops {
public:
    explicit PathStops(const std::vector<Line> &v) : v_(v) {
        for (int r = 16; r < 32; r++) names_.push_back("A" + std::to_string(r));
        touches_.resize(names_.size());
        for (std::size_t j = 0; j < v_.size(); j++) note(j);
    }
    // Line j was rewritten: what it stops and touches now.
    void renew(std::size_t j) {
        ends_.erase(j);
        for (std::size_t r = 0; r < touches_.size(); r++) touches_[r].erase(j);
        note(j);
    }
    // deadAfterAsComputed, by lookup; a register outside A16-A31 is asked line by line.
    bool deadAfter(std::size_t i, const std::string &reg) const {
        const std::set<std::size_t> *t = touching(reg);
        if (!t) return deadAfterAsComputed(v_, i, reg);
        std::size_t j = i;
        for (;;) {
            const std::set<std::size_t>::const_iterator e = ends_.upper_bound(j), w = t->upper_bound(j);
            if (e == ends_.end() && w == t->end()) return (v_[i].liveOut & bitOf(reg)) == 0;
            j = e == ends_.end() ? *w : w == t->end() ? *e : std::min(*e, *w);
            const int at = deadAt(v_, i, j, reg);
            if (at >= 0) return at == 1;
        }
    }
    // Whether a line from first to last, both included, reads or writes reg.
    bool touched(std::size_t first, std::size_t last, const std::string &reg) const {
        const std::set<std::size_t> *t = touching(reg);
        if (!t) {
            for (std::size_t k = first; k <= last; k++) {
                std::vector<std::string> r, w;
                readsAndWrites(v_[k], r, w);
                if (has(r, reg) || has(w, reg)) return true;
            }
            return false;
        }
        const std::set<std::size_t>::const_iterator at = t->lower_bound(first);
        return at != t->end() && *at <= last;
    }

private:
    void note(std::size_t j) {
        const Line &l = v_[j];
        if (!l.instr || l.mnem == "CALLP" || l.mnem == "B") ends_.insert(j);
        std::vector<std::string> reads, writes;
        readsAndWrites(l, reads, writes);
        for (std::size_t r = 0; r < names_.size(); r++)
            if (has(reads, names_[r]) || has(writes, names_[r])) touches_[r].insert(j);
    }
    const std::set<std::size_t> *touching(const std::string &reg) const {
        for (std::size_t r = 0; r < names_.size(); r++) if (names_[r] == reg) return &touches_[r];
        return nullptr;
    }
    const std::vector<Line> &v_;
    std::vector<std::string> names_;
    std::set<std::size_t> ends_;
    std::vector<std::set<std::size_t> > touches_;
};

// A push whose pop is in the same block, with no call and no other use of
// B15 between, keeps its value in A16-A31 instead: the pair's slot d takes
// A(16+2d):A(17+2d), and the two stack adjustments go with the memory access.
void foldPushPop(std::vector<Line> &v) {
    LivenessHeld held(v, "foldPushPop");   // A pair's registers are written and read between its push and its pop, in one block.
    std::vector<std::size_t> open;             // pushes not yet popped, this block
    std::vector<std::pair<std::size_t, std::size_t> > pairs;
    for (std::size_t i = 0; i < v.size(); i++) {
        if (blockEnd(v[i])) { open.clear(); continue; }
        if (isPush(v, i)) { open.push_back(i); i++; continue; }
        if (isPop(v, i)) {
            if (!open.empty()) { pairs.push_back(std::make_pair(open.back(), i)); open.pop_back(); }
            i++;
            continue;
        }
        std::vector<std::string> reads, writes;
        readsAndWrites(v[i], reads, writes);
        if (has(reads, "B15") || has(writes, "B15")) open.clear();
    }
    std::vector<bool> drop(v.size(), false);
    PathStops stops(v);
    for (std::size_t p = 0; p < pairs.size(); p++) {
        std::size_t push = pairs[p].first, pop = pairs[p].second;
        int depth = 0;
        for (std::size_t q = 0; q < pairs.size(); q++)
            if (pairs[q].first < push && pairs[q].second > pop) depth++;
        // The pair's registers must be dead at the push and untouched up to the pop - a leaf's local may
        // live in A16-A23 - so the depth steps up past any that are not.
        std::string lo, hi;
        for (; depth < 8 && lo.empty(); depth++) {
            const std::string l = "A" + std::to_string(16 + 2 * depth), h = "A" + std::to_string(17 + 2 * depth);
            bool ok = heldDeadAnswer(v, push, l, stops.deadAfter(push, l)) && heldDeadAnswer(v, push, h, stops.deadAfter(push, h));
            if (ok && (stops.touched(push + 1, pop + 1, l) || stops.touched(push + 1, pop + 1, h))) ok = false;
            if (ok) { lo = l; hi = h; }
        }
        if (lo.empty()) continue;
        std::string src = v[push + 1].ops[0], dst = v[pop].ops[1];
        if (v[push + 1].mnem == "STDW") {      // the pair's halves take the two stack lines
            v[push] = make("MV", src.substr(src.find(':') + 1), lo);
            v[push + 1] = make("MV", src.substr(0, src.find(':')), hi);
            v[pop] = make("MV", lo, dst.substr(dst.find(':') + 1));
            v[pop + 1] = make("MV", hi, dst.substr(0, dst.find(':')));
            stops.renew(push); stops.renew(push + 1); stops.renew(pop); stops.renew(pop + 1);
            continue;
        }
        v[push + 1] = make("MV", src, lo);
        v[pop] = make("MV", lo, dst);
        stops.renew(push + 1); stops.renew(pop);
        drop[push] = true;
        drop[pop + 1] = true;
    }
    std::vector<Line> out;
    for (std::size_t i = 0; i < v.size(); i++) if (!drop[i]) out.push_back(v[i]);
    v.swap(out);
}

// ----- the list scheduler -----


// The units a mnemonic has a form on for these operands, from asm6x's table
// (ASM6x src/forms.h): the three-operand arithmetic on any of .L .S .D with a
// register, the small constants on .L and .S, the wider ones on .D alone.
unsigned unitsFor(const Line &l) {
    const std::string &m = l.mnem;
    if (isBranch(m) || m == "ADDK") return US;
    if (isLoad(m) || isStore(m)) return UD;
    if (m == "MPY32" || m == "MPY32U" || m == "MPYSP" || m == "MPYDP" || startsWith(m, "MPY")) return UM;
    bool pair = false;
    for (std::size_t o = 0; o < l.ops.size(); o++) if (l.ops[o].find(':') != std::string::npos) pair = true;
    long k = 0; int at = -1;
    if (l.ops.size() == 3) { if (isNumber(l.ops[0])) { at = 0; k = std::atol(l.ops[0].c_str()); } else if (isNumber(l.ops[1])) { at = 1; k = std::atol(l.ops[1].c_str()); } }
    bool small = at >= 0 && k >= -16 && k <= 15, ucst = at >= 0 && k >= 0 && k <= 31;
    if (m == "ADD" || m == "AND" || m == "OR" || m == "XOR") {
        if (pair) return UL;
        if (at < 0) return UL | US | UD;
        if (small) return UL | US | (ucst ? UD : 0);
        return ucst && m == "ADD" && crossings(l) == 0 ? UD : 0;
    }
    if (m == "SUBAW" || m == "ADDAW") return crossings(l) == 0 ? UD : 0;   // .D alone, the sources on its side
    if (m == "SUB") {
        if (pair) return UL;
        if (at < 0) {               // a crossed first source has the .S form and .L's crossed-first one, never .D's
            std::vector<std::string> first, dst;
            registersIn(l.ops[0], first); registersIn(l.ops[2], dst);
            bool firstCrosses = !first.empty() && !dst.empty() && sideOf(first[0]) != sideOf(dst[0]);
            return firstCrosses ? UL | US : UL | US | UD;
        }
        if (at == 0 && small) return UL | US;
        if (at == 1 && ucst && crossings(l) == 0) return UD;
        return 0;
    }
    if (m == "NOT") return UL | US | UD;
    if (m == "NEG") return UL | US;
    if (m == "ABS") return UL;
    if (m == "MV") return pair ? UL : UL | US | UD;
    if (m == "ZERO") return UL;
    if (m == "CLR" || m == "EXT" || m == "EXTU" || m == "SHL" || m == "SHR" || m == "SHRU") return US;
    if (m == "MVK") return isNumber(l.ops[0]) && std::atol(l.ops[0].c_str()) >= -16 && std::atol(l.ops[0].c_str()) <= 15 ? UL | US : US;
    if (m == "MVKL" || m == "MVKH") return US;
    if (m == "CMPEQ" || m == "CMPGT" || m == "CMPLT" || m == "CMPGTU" || m == "CMPLTU") return UL;
    if (endsWith(m, "SP") || endsWith(m, "DP")) {
        if (startsWith(m, "CMP") || m == "SPDP" || m == "ABSDP") return US;      // ABSDP: c90's fabs
        if (m == "ADDDP" || m == "SUBDP") return crossings(l) > 0 ? US : UL | US;   // the xdp form is .S's alone
        if (m == "ADDSP" || m == "SUBSP") return UL | US;
        if (m == "DPSP" || m == "SPTRUNC" || m == "DPTRUNC" || startsWith(m, "INT")) return UL;
    }
    return 0;
}

// The frame slot a memory operand names, `*-A15(k)` or `*+A15(k)`, so two such accesses that do not overlap need no order.
bool frameSlot(const std::string &raw, long &off) {
    // Both marks off: a private slot's store inside a volatile expression is `*-A15(52)!p!v`.
    const std::string op = withoutMarks(raw);
    if (op == "*A15") { off = 0; return true; }
    if (!startsWith(op, "*-A15(") && !startsWith(op, "*+A15(")) return false;
    std::string k = op.substr(6, op.size() - 7);
    if (!isNumber(k)) return false;
    off = std::atol(k.c_str()) * (op[1] == '-' ? -1 : 1);
    return true;
}

Node makeNode(const Line &l, const std::set<std::string> &labels) {
    Node n;
    n.line = l;
    std::vector<std::string> reads, writes;
    readsAndWrites(l, reads, writes);
    n.reads = maskOf(reads);
    n.writes = maskOf(writes);
    n.lat = delaySlots(l.mnem) + 1;
    n.late = lateReads(l.mnem);
    n.units = unitsFor(l);
    if (isBranch(l.mnem)) {
        n.branch = true;
        n.call = isCall(l, labels);
        if (n.call) { n.reads |= callReads(); n.writes |= callWrites(); }
        if (l.mnem == "CALLP") { n.reads &= ~bitOf("B3"); n.side = 1; return n; }
        if (sideOf(l.ops[0])) { n.side = 1; if (sideOf(l.ops[0]) == 'A') n.cross = 1; }
        return n;
    }
    if (isLoad(l.mnem) || isStore(l.mnem)) {
        n.mem = true;
        n.store = isStore(l.mnem);
        const std::string &addr = n.store ? l.ops[1] : l.ops[0];
        const std::string &data = n.store ? l.ops[0] : l.ops[1];
        std::vector<std::string> a, d;
        registersIn(addr, a);
        registersIn(data, d);
        n.side = a.empty() ? 0 : sideIndex(a[0]);
        n.tpath = d.empty() ? 0 : sideIndex(d[0]);
        n.memSize = accessSize(l.mnem);
        n.memFrame = frameSlot(addr, n.memOff);
        n.priv = n.memFrame && addr.find(kPrivateMark) != std::string::npos;
        n.frameBased = addr.find("A15") != std::string::npos;
        // Through a register at a constant offset, the register unstepped: where two such meet, their bytes say.
        if (!n.memFrame && !n.stepped && a.size() == 1 && sideOf(a[0])) {
            const std::string m = withoutMarks(addr);
            if (m == "*" + a[0]) { n.ptrBase = (a[0][0] == 'B' ? 32 : 0) + std::atoi(a[0].c_str() + 1); n.ptrOff = 0; }
            else if (m.size() > a[0].size() + 4 && (m[1] == '+' || m[1] == '-') && m.compare(2, a[0].size(), a[0]) == 0 && m[2 + a[0].size()] == '(' && m.back() == ')') {
                const std::string k = m.substr(3 + a[0].size(), m.size() - 4 - a[0].size());
                if (isNumber(k)) { n.ptrBase = (a[0][0] == 'B' ? 32 : 0) + std::atoi(a[0].c_str() + 1); n.ptrOff = std::atol(k.c_str()) * (m[1] == '-' ? -1 : 1); }
            }
        }
        n.vol = volatileAccess(l);
        long by;
        n.stepped = bitOf(steppedRegister(l, by));
        return n;
    }
    std::vector<std::string> dst;
    if (!l.ops.empty()) registersIn(l.ops.back(), dst);
    n.side = dst.empty() ? 0 : sideIndex(dst[0]);
    if (crossings(l) > 0) n.cross = n.side;
    // the low word of a pair `A5:A4` is the name after the colon
    if (lowWordFirst(l.mnem) && n.lat > 1 && !l.ops.empty()) {
        const std::size_t colon = l.ops.back().find(':');
        if (colon != std::string::npos) n.early = bitOf(l.ops.back().substr(colon + 1));
    }
    return n;
}

// Two memory accesses are independent when both are frame slots that do not overlap.
bool mayAlias(const Node &a, const Node &b) {
    // A slot no pointer reaches is not met by an access through a pointer - one through no A15 form at all, so that a
    // frame access this could not read stays in the slot's way.
    if ((a.priv && !b.memFrame && !b.frameBased) || (b.priv && !a.memFrame && !a.frameBased)) return false;
    // Two local objects whose bytes are apart (accessObjects).
    if (a.objSize > 0 && b.objSize > 0 && (-a.objOff + a.objSize <= -b.objOff || -b.objOff + b.objSize <= -a.objOff)) return false;
    if (!a.memFrame || !b.memFrame) return true;
    return a.memOff < b.memOff + b.memSize && b.memOff < a.memOff + a.memSize;
}

// Whether every member, with the candidate added, can be given a unit: a
// depth-first assignment over the four letters of a side, the side of a
// branch to a label chosen too.
bool assignUnits(const std::vector<const Node *> &m, std::size_t k, bool taken[2][4]) {
    if (k == m.size()) return true;
    const Node *n = m[k];
    for (int side = 0; side < 2; side++) {
        if (n->side >= 0 && n->side != side) continue;
        for (int u = 0; u < 4; u++) {
            if (!(n->units & (1u << u)) || taken[side][u]) continue;
            taken[side][u] = true;
            if (assignUnits(m, k + 1, taken)) { taken[side][u] = false; return true; }
            taken[side][u] = false;
        }
    }
    return false;
}

bool fits(const Packet &p, const Node &n) {
    if (p.alone || p.count >= 8) return false;
    if (n.units == 0) return p.count == 0;
    if (n.branch && p.branch) return false;
    if (n.cross >= 0 && p.cross[n.cross]) return false;
    if (n.mem && p.tpath[n.tpath]) return false;
    if (n.writes & p.writes) return false;
    std::vector<const Node *> m = p.members;
    m.push_back(&n);
    bool taken[2][4];
    for (int s = 0; s < 2; s++) for (int u = 0; u < 4; u++) taken[s][u] = p.held[s][u];
    return assignUnits(m, 0, taken);
}

void add(Packet &p, const Node &n) {
    p.members.push_back(&n);
    p.count++;
    if (n.units == 0) p.alone = true;
    if (n.branch) p.branch = true;
    if (n.cross >= 0) p.cross[n.cross] = true;
    if (n.mem) p.tpath[n.tpath] = true;
    p.writes |= n.writes;
}

struct Pending { std::uint64_t writes; int lands; };   // a write in flight where a block ends, for the one fallen into

// One block - the instructions between two labels, ending in its branch if it has one - scheduled by list scheduling: the edges between instructions
// are the register and memory orders with their distances in cycles, each cycle takes the ready instructions of greatest height that its packet has
// units for, and the branch goes as early as leaves every other instruction issued in its window and landed by the time its target runs.
std::vector<Pending> scheduleBlock(std::vector<Node> &nodes, std::ostringstream &out, const std::vector<Pending> &in, bool carry) {
    const std::size_t n = nodes.size();
    int branchAt = -1, landing = 0;
    std::vector<int> minIssue(n, 0);                     // what the block before still has in flight
    for (std::size_t p = 0; p < in.size(); p++) {
        landing = std::max(landing, in[p].lands);
        for (std::size_t i = 0; i < n; i++) {
            if (nodes[i].reads & in[p].writes) minIssue[i] = std::max(minIssue[i], in[p].lands);
            if (nodes[i].writes & in[p].writes) minIssue[i] = std::max(minIssue[i], in[p].lands - nodes[i].lat + 1 + ((nodes[i].early & in[p].writes) ? 1 : 0));
        }
    }
    for (std::size_t i = 0; i < n; i++) if (nodes[i].branch) branchAt = static_cast<int>(i);
    // **Two accesses through one value tell themselves apart by their bytes**: each register's value as the block goes,
    // as some register's value at a write of it (its version) plus a constant - `ADD R, k, X` follows R - so that
    // `STW *A20` with A20 = A10 + 20 and `LDW *+A10(8)` are seen to touch different words of what A10 points at.
    {
        std::vector<int> root(64), ver(64, 0), next(64, 0);
        std::vector<long> off(64, 0);
        for (int r = 0; r < 64; r++) root[static_cast<std::size_t>(r)] = r;
        auto regIndex = [](const std::string &r) { return (r[0] == 'B' ? 32 : 0) + std::atoi(r.c_str() + 1); };
        for (std::size_t i = 0; i < n; i++) {
            Node &x = nodes[i];
            if (x.ptrBase >= 0) {
                const std::size_t p = static_cast<std::size_t>(x.ptrBase);
                x.rootReg = root[p]; x.rootVer = ver[p]; x.rootOff = off[p] + x.ptrOff;
            }
            const Line &l = x.line;
            for (int r = 0; r < 64; r++) {
                if (!(x.writes & (1ull << r))) continue;
                const std::size_t q = static_cast<std::size_t>(r);
                std::string from; long k = 0;
                if (l.mnem == "ADD" && l.pred.empty() && l.ops.size() == 3 && sideOf(l.ops[2]) && regIndex(l.ops[2]) == r) {
                    if (isNumber(l.ops[1]) && sideOf(l.ops[0])) { from = l.ops[0]; k = std::atol(l.ops[1].c_str()); }
                    else if (isNumber(l.ops[0]) && sideOf(l.ops[1])) { from = l.ops[1]; k = std::atol(l.ops[0].c_str()); }
                }
                if (!from.empty() && regIndex(from) == r) {
                    off[q] += k;                                    // the same value, moved
                } else if (!from.empty()) {
                    const std::size_t s = static_cast<std::size_t>(regIndex(from));
                    root[q] = root[s]; ver[q] = ver[s]; off[q] = off[s] + k;
                } else {
                    root[q] = r; ver[q] = ++next[q]; off[q] = 0;
                }
            }
        }
    }
    for (std::size_t i = 0; i < n; i++) {
        Node &b = nodes[i];
        for (std::size_t j = 0; j < i; j++) {
            const Node &a = nodes[j];
            int d = -1;
            if (a.writes & b.reads) d = std::max(d, (a.writes & ~a.stepped & b.reads) ? a.lat : 1);
            if (a.reads & b.writes) d = std::max(d, std::max(a.store ? 1 : 0, a.late - b.lat + 1));
            if (a.writes & b.writes) d = std::max(d, std::max(1, a.lat - b.lat + 1 + ((a.writes & b.early) ? 1 : 0)));   // b's low word lands a cycle early
            const bool apart = a.rootReg >= 0 && a.rootReg == b.rootReg && a.rootVer == b.rootVer &&
                               (a.rootOff + a.memSize <= b.rootOff || b.rootOff + b.memSize <= a.rootOff);
            if (a.mem && b.mem && (a.store || b.store) && !apart && mayAlias(a, b)) d = std::max(d, 1);
            if (a.vol && b.vol) d = std::max(d, 1);     // two volatile accesses, loads too: in the program's order, a cycle apart
            // **A frame access keeps its place against a move of the stack pointer** (1.93, with interrupts): the
            // two share no register - the access goes through A15 - and so were free to pass each other. The
            // epilogue then gave the frame up (`MV A15, B15`) a cycle before it read B3 back from it, and the prologue
            // could store into a frame not yet taken: an interrupt between the two writes its own frame below the
            // stack pointer, over the word (the C++ timer example at -O2, B3 read back as 5). In the order written,
            // then - the same packet will do: an instruction past E1 completes before an interrupt's first.
            if ((a.mem && a.frameBased && (b.writes & bitOf("B15"))) || (b.mem && b.frameBased && (a.writes & bitOf("B15")))) d = std::max(d, 0);
            if (d >= 0) b.preds.push_back(std::make_pair(static_cast<int>(j), d));
        }
    }
    // Every edge is taken once, from its later end, whose height is settled by then. A block is thousands of lines in a
    // large initializer and every line that touches a register has an edge to every earlier one that does: what asks
    // the edges again for each node, or each cycle, is minutes.
    for (std::size_t i = 0; i < n; i++) nodes[i].height = nodes[i].lat;
    std::vector<std::vector<std::pair<int, int> > > follows(n);   // (later node, the least distance in cycles)
    std::vector<int> unmet(n, 0), earliest(n, 0);                 // the edges not yet issued, and the cycle those issued allow
    for (std::size_t i = n; i-- > 0;) {
        for (std::size_t e = 0; e < nodes[i].preds.size(); e++) {
            const std::pair<int, int> &edge = nodes[i].preds[e];
            Node &a = nodes[static_cast<std::size_t>(edge.first)];
            a.height = std::max(a.height, edge.second + nodes[i].height);
            if (a.branch) continue;
            follows[static_cast<std::size_t>(edge.first)].push_back(std::make_pair(static_cast<int>(i), edge.second));
            unmet[i]++;
        }
    }
    std::vector<std::size_t> waiting;                             // not yet issued, in order: the first of the greatest height wins
    for (std::size_t i = 0; i < n; i++) if (!nodes[i].branch) waiting.push_back(i);
    std::vector<Packet> cycles;
    std::size_t left = n - (branchAt >= 0 ? 1 : 0);
    for (int c = 0; left > 0; c++) {
        if (static_cast<int>(cycles.size()) <= c) cycles.push_back(Packet());
        for (;;) {
            Packet &p = cycles[static_cast<std::size_t>(c)];   // taken afresh: holding a unit may grow the vector
            int best = -1;
            std::size_t bestAt = 0;
            for (std::size_t w = 0; w < waiting.size(); w++) {
                const std::size_t i = waiting[w];
                Node &x = nodes[i];
                if (unmet[i] != 0 || c < earliest[i] || c < minIssue[i] || !fits(p, x)) continue;
                if (best < 0 || x.height > nodes[static_cast<std::size_t>(best)].height) { best = static_cast<int>(i); bestAt = w; }
            }
            if (best < 0) break;
            waiting.erase(waiting.begin() + static_cast<long>(bestAt));
            Node &chosen = nodes[static_cast<std::size_t>(best)];
            chosen.issue = c;
            for (std::size_t e = 0; e < follows[static_cast<std::size_t>(best)].size(); e++) {
                const std::pair<int, int> &edge = follows[static_cast<std::size_t>(best)][e];
                unmet[static_cast<std::size_t>(edge.first)]--;
                earliest[static_cast<std::size_t>(edge.first)] = std::max(earliest[static_cast<std::size_t>(edge.first)], c + edge.second);
            }
            add(p, chosen);
            left--;
            // A DP instruction holds its unit on its side - each it might be given - for its late cycles, and a crossed pair the cross path.
            for (int k = 1; k <= chosen.late; k++) {
                while (static_cast<int>(cycles.size()) <= c + k) cycles.push_back(Packet());
                for (int side = 0; side < 2; side++) {
                    if (chosen.side >= 0 && chosen.side != side) continue;
                    for (int u = 0; u < 4; u++) if (chosen.units & (1u << u)) cycles[static_cast<std::size_t>(c + k)].held[side][u] = true;
                }
                if (chosen.cross >= 0) cycles[static_cast<std::size_t>(c + k)].cross[chosen.cross] = true;
            }
        }
    }
    int length = 0;
    for (std::size_t i = 0; i < n; i++) if (!nodes[i].branch) length = std::max(length, nodes[i].issue + nodes[i].lat);
    if (branchAt >= 0) {
        Node &b = nodes[static_cast<std::size_t>(branchAt)];
        // What the block before left in flight lands before the target runs - and before the branch itself where the
        // branch reads it, as its register or its predicate (c90 1.31): `B B3` in a block fallen into two cycles
        // after B3's load read the old B3.
        std::vector<std::string> ownReads, ownWrites;
        readsAndWrites(b.line, ownReads, ownWrites);
        const std::uint64_t own = maskOf(ownReads);
        int at = std::max(0, landing - 6);
        for (std::size_t p = 0; p < in.size(); p++) if (own & in[p].writes) at = std::max(at, in[p].lands);
        // A call written as a branch (c90 1.31) reads its arguments where it arrives, not where it is issued: what
        // makes them need only be issued in its window and landed when the target runs, which the loop below asks.
        const bool arriving = b.call && b.line.mnem != "CALLP" && !skipped("callslots");
        for (std::size_t e = 0; e < b.preds.size(); e++) {
            const Node &y = nodes[static_cast<std::size_t>(b.preds[e].first)];
            if (arriving && !(y.writes & own)) continue;
            at = std::max(at, y.issue + b.preds[e].second);
        }
        for (std::size_t i = 0; i < n; i++) {
            if (nodes[i].branch) continue;
            at = std::max(at, nodes[i].issue - (b.line.mnem == "CALLP" ? 0 : 5));   // issued in the window, and CALLP's is NOPs
            at = std::max(at, nodes[i].issue + nodes[i].lat - 6);  // landed when the target runs
        }
        // What a call destroys it destroys where it arrives: an instruction that writes such a register shares its packet.
        Node probe = b;
        if (arriving) probe.writes = 0;
        for (;;) {
            while (static_cast<int>(cycles.size()) <= at) cycles.push_back(Packet());
            if (fits(cycles[static_cast<std::size_t>(at)], probe)) break;
            at++;
        }
        b.issue = at;
        add(cycles[static_cast<std::size_t>(at)], b);
        length = b.line.mnem == "CALLP" ? at + 1 : at + 6;
    }
    // Falling into a label: the block ends at its last issue, its late landings handed on; else it waits for them.
    std::vector<Pending> pend;
    if (carry && branchAt < 0) {
        length = 0;
        for (std::size_t i = 0; i < n; i++) length = std::max(length, nodes[i].issue + 1 + nodes[i].late);
        for (std::size_t i = 0; i < n; i++)
            if (nodes[i].issue + nodes[i].lat > length) { Pending p = { nodes[i].writes, nodes[i].issue + nodes[i].lat - length }; pend.push_back(p); }
        for (std::size_t p = 0; p < in.size(); p++)
            if (in[p].lands > length) { Pending q = { in[p].writes, in[p].lands - length }; pend.push_back(q); }
    } else length = std::max(length, landing);
    int nops = 0;
    for (int c = 0; c < length; c++) {
        const Packet *p = c < static_cast<int>(cycles.size()) ? &cycles[static_cast<std::size_t>(c)] : nullptr;
        if (!p || p->count == 0) { nops++; continue; }
        while (nops > 0) { out << "\tNOP\t" << std::min(nops, 9) << "\n"; nops -= std::min(nops, 9); }
        for (std::size_t k = 0; k < p->members.size(); k++) out << (k == 0 ? "" : "||") << p->members[k]->line.raw << "\n";
    }
    while (nops > 0) { out << "\tNOP\t" << std::min(nops, 9) << "\n"; nops -= std::min(nops, 9); }
    return pend;
}

// A label of the backend's own flow - the kinds only a branch of this text
// names - that no instruction names is no block boundary: the instructions
// on either side are scheduled together and the label is kept in front.
bool passThrough(const Line &l, const std::set<std::string> &named) {
    static const char *const kinds[] = { ".begin", ".step", ".end", ".else", ".shortcut", ".wide", ".widend", ".noresult", ".case", ".default", ".inline" };
    const std::string name = labelName(l);   // spelled with dots here; the TI spelling makes them $ later
    if (named.count(name)) return false;
    std::size_t d = name.find_last_not_of("0123456789");
    if (d == std::string::npos || d + 1 >= name.size()) return false;
    std::size_t k = name.rfind('.', d);
    if (k == std::string::npos) return false;
    const std::string kind = name.substr(k, d + 1 - k);
    for (std::size_t i = 0; i < sizeof kinds / sizeof kinds[0]; i++) if (kind == kinds[i]) return true;
    return false;
}

// The whole text: each block scheduled on its own, every label and directive kept where it is.
// **A local no pointer reaches, stored and read back in one straight run, is read from the register it was stored from**
// (kPrivateMark): `STW A30, *-A15(44)!p ... LDW *-A15(44)!p, A9` with A30 unwritten and no store to those bytes between
// is `MV A30, A9`. And a store to such a slot that no load in the function reads - every frame load placed by its offset,
// none through a form this cannot place - goes. An FFT butterfly spilled its `ti` and read it back twice a turn: a
// store and two loads the pipeliner had to keep in turn order, which held it from overlapping the turns at all.
void forwardPrivateSlots(std::vector<Line> &v) {
    auto slotOf = [](const Line &l, long &off, int &size) -> bool {
        if (!l.instr || l.verbatim || l.ops.size() != 2 || !l.pred.empty() || volatileAccess(l)) return false;
        if (!isLoad(l.mnem) && !isStore(l.mnem)) return false;
        const std::string &m = isStore(l.mnem) ? l.ops[1] : l.ops[0];
        if (m.find(kPrivateMark) == std::string::npos || !frameSlot(m, off)) return false;
        size = accessSize(l.mnem);
        return l.mnem == "LDW" || l.mnem == "STW" || l.mnem == "LDH" || l.mnem == "STH" || l.mnem == "LDB" || l.mnem == "STB";
    };
    for (std::size_t i = 0; i < v.size(); i++) {
        long off; int size;
        if (!isStore(v[i].mnem) || !slotOf(v[i], off, size)) continue;
        const std::string R = v[i].ops[0];
        if (!sideOf(R)) continue;
        const char want = v[i].mnem[2];                     // the size letter: STW with LDW, STH with LDH, STB with LDB
        for (std::size_t k = i + 1; k < v.size(); k++) {
            const Line &l = v[k];
            if (!l.instr || l.verbatim || isBranch(l.mnem)) break;
            long o2; int s2;
            if (isLoad(l.mnem) && slotOf(l, o2, s2) && o2 == off && s2 == size && l.mnem[2] == want && (want == 'W')) {
                const std::string D = l.ops[1];
                if (sideOf(D) && D.find(':') == std::string::npos) {
                    Line mv = make("MV", R, D);
                    if (legalForm(mv)) { v[k] = mv; continue; }
                }
            }
            if (isStore(l.mnem)) {
                long o3 = 0;
                const std::string &m = l.ops.size() == 2 ? l.ops[1] : std::string();
                if (m.find("A15") != std::string::npos) {
                    if (!frameSlot(m, o3)) break;
                    if (o3 < off + size && off < o3 + accessSize(l.mnem)) break;
                }
            }
            std::vector<std::string> r, w;
            readsAndWrites(l, r, w);
            if (has(w, R)) break;
        }
    }
    // The stores no load reads.
    std::vector<std::pair<long, long> > loaded;
    for (std::size_t i = 0; i < v.size(); i++) {
        const Line &l = v[i];
        std::string text = l.raw;
        if (l.verbatim || !l.instr) {                       // a pipelined line: its text alone
            if (text.find("LD") != std::string::npos && text.find("A15") != std::string::npos) return;
            continue;
        }
        if (!isLoad(l.mnem) || l.ops.empty() || l.ops[0].find("A15") == std::string::npos) continue;
        long o = 0;
        if (!frameSlot(l.ops[0], o)) return;               // a frame load this cannot place: every slot may be read
        loaded.push_back(std::make_pair(o, o + accessSize(l.mnem)));
    }
    for (std::size_t i = 0; i < v.size(); i++) {
        long off; int size;
        if (!isStore(v[i].mnem) || !slotOf(v[i], off, size)) continue;
        bool read = false;
        for (std::size_t r = 0; r < loaded.size() && !read; r++) if (off < loaded[r].second && loaded[r].first < off + size) read = true;
        if (!read) v[i] = parse("");
    }
}

// **A register written again in the same straight run gives its first value a register of its own**: the allocator hands a
// run's short-lived values the same few registers, so that `LDW *A10, A4 ... LDW *+A10(4), A4` holds the second load until
// the first value's last reader has issued - seven independent loads of a biquad one after another. In a run of
// instructions with no label, branch, call or pipelined line between, a value written by a plain, unpredicated write and
// read only before the register's next plain write is renamed - its write and every reader - to a register of its side the
// calling convention lets it clobber (A16-A31, B16-B31, then A3-A9, B4-B9) that is dead through the stretch between the
// labels around the run - named by no line there, pipelined ones included, and live at none of its block boundaries - so
// that the scheduler sees the true dependences alone. A pair, a predicate register, a preserved one, MVKH and ADDK (which
// read their destination) and a stepped address keep their registers; a B register in an address keeps it too, as
// hoistInvariants'.
void renameTemporaries(std::vector<Line> &v) {
    std::vector<std::string> candidates[2];
    for (int side = 0; side < 2; side++) {
        const char c = side ? 'B' : 'A';
        for (int n = 16; n < 32; n++) candidates[side].push_back(std::string(1, c) + std::to_string(n));
        for (int n = side ? 4 : 3; n <= 9; n++) candidates[side].push_back(std::string(1, c) + std::to_string(n));
    }
    // The registers the function names nowhere are free everywhere.
    std::set<std::string> anywhere;
    for (std::size_t k = 0; k < v.size(); k++) {
        std::vector<std::string> regs;
        registersIn(v[k].raw, regs);
        anywhere.insert(regs.begin(), regs.end());
    }
    // And the registers free through the stretch [from, to): named nowhere in it, live at none of its lines' block
    // boundaries (a line whose liveness is unknown says all are live, so that this finds none there).
    auto freeIn = [&](std::size_t from, std::size_t to, std::vector<std::string> pool[2]) {
        std::set<std::string> named;
        std::uint64_t live = 0;
        for (std::size_t k = from; k < to; k++) {
            std::vector<std::string> regs;
            registersIn(v[k].raw, regs);
            named.insert(regs.begin(), regs.end());
            live |= v[k].liveIn | v[k].liveOut;
        }
        for (int side = 0; side < 2; side++) {
            pool[side].clear();
            for (std::size_t c = 0; c < candidates[side].size(); c++) {
                const std::string &r = candidates[side][c];
                if (!anywhere.count(r) || (!named.count(r) && !(live & bitOf(r)))) pool[side].push_back(r);
            }
        }
    };
    std::vector<std::string> pool[2];
    auto fixed = [](const std::string &r) -> bool {
        const int n = std::atoi(r.c_str() + 1);
        return n <= 2 || (n >= 10 && n <= 15) || r == "B3";
    };
    auto inPair = [](const Line &l, const std::string &r) -> bool {
        for (std::size_t o = 0; o < l.ops.size(); o++) {
            if (l.ops[o].find(':') == std::string::npos) continue;
            std::vector<std::string> regs;
            registersIn(l.ops[o], regs);
            if (has(regs, r)) return true;
        }
        return false;
    };
    // The stretch is found, and read for its pool, once for the runs in it: a run after another before the same label has
    // the same stretch and the same pool, unless a line of it was renamed since. Found and read for each run, a switch
    // of 16,384 labels - one stretch of 49,000 lines, a run to each test - was three minutes of reading.
    std::size_t from = 0, to = 0;
    bool renamedSince = false;
    std::size_t i = 0;
    while (i < v.size()) {
        if (!v[i].instr || v[i].verbatim || isBranch(v[i].mnem)) { i++; continue; }
        const std::size_t s = i;
        while (i < v.size() && v[i].instr && !v[i].verbatim && !isBranch(v[i].mnem)) i++;
        const std::size_t e = i;
        if (s >= to || renamedSince) {
            from = s; to = e;
            while (from > 0 && !isLabel(v[from - 1])) from--;
            while (to < v.size() && !isLabel(v[to])) to++;
            freeIn(from, to, pool);
            renamedSince = false;
        }
        if (pool[0].empty() && pool[1].empty()) continue;
        // A register of the pool is free again past the last line that reads the value it was given in this run.
        std::map<std::string, std::size_t> busy;
        std::size_t turn[2] = { 0, 0 };
        for (std::size_t d = s; d < e; d++) {
            const Line &l = v[d];
            if (!l.pred.empty() || l.mnem == "MVKH" || l.mnem == "ADDK" || l.ops.empty()) continue;
            std::vector<std::string> reads, writes;
            readsAndWrites(l, reads, writes);
            if (writes.size() != 1 || l.ops.back() != writes[0]) continue;
            const std::string R = writes[0];
            if (!sideOf(R) || fixed(R) || inPair(l, R)) continue;
            const int side = sideIndex(R);
            if (pool[side].empty()) continue;
            // The next plain write of R in this run; every reader of the value lies before it, or is it.
            std::size_t w = d + 1;
            bool ok = true;
            for (; w < e && ok; w++) {
                const Line &u = v[w];
                if (inPair(u, R)) { ok = false; break; }
                std::vector<std::string> rr, ww;
                readsAndWrites(u, rr, ww);
                if (side == 1 && has(rr, R))
                    for (std::size_t o = 0; o < u.ops.size(); o++) if (u.ops[o][0] == '*' && renamed(u.ops[o], R, "B31") != u.ops[o]) ok = false;
                if (has(ww, R)) break;
            }
            if (!ok || w >= e) continue;
            const Line &next = v[w];
            if (!next.pred.empty() || next.mnem == "MVKH" || next.mnem == "ADDK" || next.ops.back() != R) continue;
            std::vector<std::string> nr, nw;
            readsAndWrites(next, nr, nw);
            if (nw.size() != 1) continue;
            // A register of the pool not holding another renamed value at d, taken in turn so that the next is far off.
            std::string f;
            for (std::size_t t = 0; t < pool[side].size() && f.empty(); t++) {
                const std::string &c = pool[side][(turn[side] + t) % pool[side].size()];
                std::map<std::string, std::size_t>::const_iterator b = busy.find(c);
                if (b == busy.end() || b->second < d) { f = c; turn[side] = (turn[side] + t + 1) % pool[side].size(); }
            }
            if (f.empty()) continue;
            std::vector<std::string> ops = l.ops;
            ops.back() = f;
            v[d] = rebuilt(l.mnem, ops, l.pred);
            for (std::size_t k = d + 1; k <= w; k++) {
                std::vector<std::string> o2 = v[k].ops;
                const std::size_t last = k == w ? o2.size() - 1 : o2.size();
                for (std::size_t o = 0; o < last; o++) o2[o] = renamed(o2[o], R, f);
                if (k == w && o2.back()[0] == '*') o2.back() = renamed(o2.back(), R, f);
                std::string pred = v[k].pred.empty() ? v[k].pred : (v[k].pred[0] == '!' ? "!" + renamed(v[k].pred.substr(1), R, f) : renamed(v[k].pred, R, f));
                if (o2 != v[k].ops || pred != v[k].pred) v[k] = rebuilt(v[k].mnem, o2, pred);
            }
            busy[f] = w;
            renamedSince = true;
        }
    }
}

// **A loop that runs a known few times is written out that many times**: a rotated loop - its head a label the back branch
// alone names, its body straight - whose counter is set by `MVK c, iv` (or `ZERO iv`) on the straight way in, stepped
// once by `ADD 1, iv, iv`, and compared as `CMPGT K, iv, P` or `CMPLT iv, K, P` just before `[P] B head`, runs K - c
// times. From 1 to 8 turns, and 64 instructions written out at most, the loop becomes its body K - c times over, the
// compare once after the last so that P ends as it did, and the guard that skipped the loop - `[!P] B end` on the same
// compare of c - goes, as it can no longer be taken. The 4x4 matrix product the trial of 1.83 timed at 28 times TI's
// cycles is three such loops; written out, its turns' loads and products schedule side by side.
void unrollShortLoops(std::vector<Line> &v) {
    std::set<std::string> labels, named;
    for (std::size_t i = 0; i < v.size(); i++) {
        if (isLabel(v[i])) labels.insert(labelName(v[i]));
        for (std::size_t o = 0; o < v[i].ops.size(); o++) named.insert(v[i].ops[o]);
    }
    LabelIndex index;
    for (std::size_t i = 0; i < v.size(); i++) {
        if (!v[i].instr || v[i].verbatim || v[i].mnem != "B" || v[i].pred.empty() || v[i].pred[0] == '!' || !labels.count(v[i].ops[0])) continue;
        index.refresh(v);
        const std::size_t h = index.lastBefore(v[i].ops[0], i, i);
        if (h == i || h == 0 || index.uses(v[i].ops[0]) != 1 || i < h + 4) continue;
        const std::string P = v[i].pred;
        // The body: straight, the compare last, the step the only write of the counter.
        bool ok = true;
        for (std::size_t k = h + 1; k < i && ok; k++) if (!v[k].instr || v[k].verbatim || isBranch(v[k].mnem) || volatileAccess(v[k])) ok = false;
        if (!ok) continue;
        const Line &cmp = v[i - 1];
        std::string iv; long K = 0;
        if (cmp.ops.size() == 3 && cmp.ops[2] == P && cmp.pred.empty()) {
            if (cmp.mnem == "CMPGT" && isNumber(cmp.ops[0]) && sideOf(cmp.ops[1])) { K = std::atol(cmp.ops[0].c_str()); iv = cmp.ops[1]; }
            else if (cmp.mnem == "CMPLT" && isNumber(cmp.ops[1]) && sideOf(cmp.ops[0])) { K = std::atol(cmp.ops[1].c_str()); iv = cmp.ops[0]; }
        }
        if (iv.empty() || iv == P) continue;
        std::size_t steps = 0, stepAt = 0;
        for (std::size_t k = h + 1; k < i - 1 && ok; k++) {
            std::vector<std::string> r, w;
            readsAndWrites(v[k], r, w);
            if (!has(w, iv)) continue;
            const Line &l = v[k];
            if (l.mnem == "ADD" && l.pred.empty() && l.ops.size() == 3 && l.ops[2] == iv && ((l.ops[0] == "1" && l.ops[1] == iv) || (l.ops[1] == "1" && l.ops[0] == iv))) { steps++; stepAt = k; }
            else ok = false;
        }
        if (!ok || steps != 1) continue;
        // The counter's value on the way in: its last write above the head, over straight lines and the guard alone.
        long c = 0; bool known = false; std::size_t guard = 0, setAt = 0;
        for (std::size_t k = h; k-- > 0;) {
            const Line &l = v[k];
            if (!l.instr || l.verbatim) break;
            if (isBranch(l.mnem)) {
                if (guard == 0 && l.mnem == "B" && l.pred == "!" + P && i + 1 < v.size() && isLabel(v[i + 1]) && l.ops[0] == labelName(v[i + 1])) { guard = k; continue; }
                break;
            }
            std::vector<std::string> r, w;
            readsAndWrites(l, r, w);
            if (!has(w, iv)) continue;
            if (!l.pred.empty()) break;
            if (l.mnem == "MVK" && l.ops.size() == 2 && isNumber(l.ops[0])) { c = std::atol(l.ops[0].c_str()); known = true; }
            else if (l.mnem == "ZERO" && l.ops.size() == 1) { c = 0; known = true; }
            setAt = k;
            break;
        }
        if (!known) continue;
        const long turns = K - c;
        const std::size_t size = i - 1 - (h + 1);
        if (turns < 1 || turns > 8 || size * static_cast<std::size_t>(turns) > 64) continue;
        // The guard, where it reads the compare of the counter's entry value with K: never taken now.
        bool dropGuard = false;
        if (guard) {
            for (std::size_t k = guard; k-- > 0;) {
                const Line &l = v[k];
                std::vector<std::string> r, w;
                readsAndWrites(l, r, w);
                if (!has(w, P)) continue;
                // The guard's compare reads the counter as set: after the write that set it, the same form as the loop's.
                dropGuard = k > setAt && l.ops.size() == 3 && l.pred.empty() && l.ops[2] == P &&
                            ((l.mnem == cmp.mnem && l.ops[0] == cmp.ops[0] && l.ops[1] == cmp.ops[1]));
                break;
            }
        }
        // The loop's exit label goes with the guard where the guard was all that named it, so that a loop around this
        // one sees a straight body.
        const bool dropEnd = dropGuard && i + 1 < v.size() && isLabel(v[i + 1]) && index.uses(labelName(v[i + 1])) == 1;
        std::vector<Line> out;
        for (long t = 0; t < turns; t++)
            for (std::size_t k = h + 1; k < i - 1; k++) out.push_back(v[k]);
        out.push_back(cmp);
        if (std::getenv("CPP11_UNROLL")) std::fprintf(stderr, "unroll %s: %ld turns of %zu (iv %s from %ld to %ld)%s\n", v[i].ops[0].c_str(), turns, size, iv.c_str(), c, K, dropGuard ? ", guard dropped" : "");
        (void)stepAt;
        std::vector<Line> rebuiltText(v.begin(), v.begin() + static_cast<long>(h));
        if (dropGuard) rebuiltText.erase(rebuiltText.begin() + static_cast<long>(guard));
        rebuiltText.insert(rebuiltText.end(), out.begin(), out.end());
        const std::size_t resume = rebuiltText.size();
        rebuiltText.insert(rebuiltText.end(), v.begin() + static_cast<long>(i) + (dropEnd ? 2 : 1), v.end());
        v.swap(rebuiltText);
        i = resume - 1;
        labels.erase(labelName(rebuiltText[h]));
    }
}

// **The local object each access lies in** (kObjectMark, cpp11 1.88): a register holds an object's address from the
// marked `SUB/SUBAW A15!o..` that formed it, through a copy, an add of a register that holds none (an index - C's
// arithmetic leaves an object only to its end), a constant step and its access's own `*R++`; anything else written to
// it, a call, or ways in that disagree, and it holds none. Forward over the text to a fixed point: a label takes what
// every branch to it and the line before agree on, and one no branch here names (a landing pad, a return) takes nothing
// but a call's fall-through. The answer is per line: the object of a load's or store's address, size 0 for none.
std::vector<std::pair<long, long> > accessObjects(const std::vector<Line> &v, const std::set<std::string> &labels) {
    typedef std::map<std::string, std::string> Tags;           // register -> "off_size"
    const std::size_t n = v.size();
    std::vector<std::pair<long, long> > out(n, std::make_pair(0L, 0L));
    bool any = false;
    long o0, s0;
    for (std::size_t i = 0; i < n && !any; i++) for (std::size_t k = 0; k < v[i].ops.size(); k++) if (objectMarked(v[i].ops[k], o0, s0)) any = true;
    if (!any || skipped("objects")) return out;
    std::set<std::string> branchedTo;
    for (std::size_t i = 0; i < n; i++) if (v[i].instr && v[i].mnem == "B" && !v[i].ops.empty() && labels.count(v[i].ops[0])) branchedTo.insert(v[i].ops[0]);
    auto meet = [](const Tags &a, const Tags &b) { Tags r; for (Tags::const_iterator it = a.begin(); it != a.end(); ++it) { Tags::const_iterator f = b.find(it->first); if (f != b.end() && f->second == it->second) r.insert(*it); } return r; };
    std::map<std::string, Tags> incoming;                       // absent: no branch seen yet (the optimistic start)
    std::vector<std::pair<long, long> > found(n, std::make_pair(0L, 0L));
    bool stable = false;
    for (int round = 0; round < 24 && !stable; round++) {
        std::map<std::string, Tags> was = incoming;
        Tags s;
        bool live = true;                                       // the line before falls into this one
        for (std::size_t i = 0; i < n; i++) {
            const Line &l = v[i];
            // A pipelined loop's packed lines: what they write holds nothing after, and their labels take nothing.
            if (l.verbatim) {
                std::string raw = l.raw;
                if (packetMember(raw)) raw = raw.substr(2);
                const Line p = parse(raw);
                if (!p.instr) { if (!raw.empty() && raw[0] != '\t') { s.clear(); live = true; } continue; }
                std::vector<std::string> reads, writes;
                readsAndWrites(p, reads, writes);
                if (isBranch(p.mnem)) { s.clear(); if (p.pred.empty()) live = false; continue; }
                for (std::size_t w = 0; w < writes.size(); w++) s.erase(writes[w]);
                continue;
            }
            if (isLabel(l)) {
                const std::string name = labelName(l);
                const bool prevCall = i > 0 && v[i - 1].instr && v[i - 1].mnem == "CALLP";
                if (!branchedTo.count(name) && !prevCall) { s.clear(); live = true; continue; }
                std::map<std::string, Tags>::const_iterator in = incoming.find(name);
                if (!live) s = in != incoming.end() ? in->second : Tags();
                else if (in != incoming.end()) s = meet(s, in->second);
                live = true;
                continue;
            }
            if (!l.instr || !live) continue;
            if (isLoad(l.mnem) || isStore(l.mnem)) {
                found[i] = std::make_pair(0L, 0L);
                const std::string &mem = isStore(l.mnem) ? (l.ops.size() > 1 ? l.ops[1] : std::string()) : (l.ops.empty() ? std::string() : l.ops[0]);
                std::vector<std::string> base;
                if (!mem.empty() && mem[0] == '*') registersIn(mem, base);
                Tags::const_iterator t = base.empty() ? s.end() : s.find(base[0]);
                if (t != s.end()) { long off = 0, size = 0; if (objectMarked("A15!o" + t->second, off, size)) found[i] = std::make_pair(off, size); }
            }
            if (isBranch(l.mnem)) {
                if (isCall(l, labels)) {
                    for (Tags::iterator it = s.begin(); it != s.end();) { const int k = std::atoi(it->first.c_str() + 1); if (k >= 10 && k <= 15) ++it; else s.erase(it++); }
                    if (l.mnem == "B" && l.pred.empty()) live = false;   // the return comes to a label no branch names
                    continue;
                }
                if (!l.ops.empty() && labels.count(l.ops[0])) {
                    std::map<std::string, Tags>::iterator in = incoming.find(l.ops[0]);
                    if (in == incoming.end()) incoming[l.ops[0]] = s; else in->second = meet(in->second, s);
                }
                if (l.pred.empty()) live = false;
                continue;
            }
            std::vector<std::string> reads, writes;
            readsAndWrites(l, reads, writes);
            if (writes.empty()) continue;
            auto tagOf = [&](const std::string &op) -> std::string { Tags::const_iterator t = s.find(op); return t == s.end() ? std::string() : t->second; };
            std::string made;
            const std::vector<std::string> &p = l.ops;
            const std::string &m = l.mnem;
            long off = 0, size = 0;
            if ((m == "SUB" || m == "SUBAW") && p.size() == 3 && objectMarked(p[0], off, size)) made = std::to_string(off) + "_" + std::to_string(size);
            else if (m == "MV" && p.size() == 2) made = tagOf(p[0]);
            else if (m == "ADDK" && p.size() == 2) made = tagOf(p[1]);
            else if (p.size() == 3 && (m == "ADD" || m == "SUB" || startsWith(m, "ADDA") || startsWith(m, "SUBA"))) {
                const std::string ta = tagOf(p[0]), tb = tagOf(p[1]);
                if (!ta.empty() && tb.empty()) made = ta;
                else if (m == "ADD" && ta.empty() && !tb.empty()) made = tb;
            }
            for (std::size_t w = 0; w < writes.size(); w++) {
                long by;
                const bool stepped = steppedRegister(l, by) == writes[w];        // `*R++`: R stays in its object
                if (stepped) continue;
                const bool dest = w + 1 == writes.size() && writes.size() == 1 && !p.empty() && p.back() == writes[w];
                const std::string nt = dest ? made : std::string();
                if (!l.pred.empty()) { if (tagOf(writes[w]) != nt) s.erase(writes[w]); continue; }   // the old value or the new
                if (nt.empty()) s.erase(writes[w]); else s[writes[w]] = nt;
            }
        }
        stable = incoming == was;
        if (stable) out = found;
    }
    return out;
}

// **Whether a register holds a known constant where line `at` begins** (cpp11 1.89): forward over the text as
// accessObjects goes, for the one register - set by an unpredicated `MVK k, X`, lost at any other write of X, at a call
// if a call may clobber it, and where an unconditional branch is followed by a label no branch here names; a label
// takes the constant every way in agrees on. A stride hoisted out of the loops around a loop is `MVK 28, B4` three
// labels up, and the pipeliner asks for it here.
bool constantAt(const std::vector<Line> &v, std::size_t at, const std::string &X, long &k) {
    if (!sideOf(X) || at >= v.size()) return false;
    std::set<std::string> labels, branchedTo;
    for (std::size_t i = 0; i < v.size(); i++) if (isLabel(v[i]) && !v[i].verbatim) labels.insert(labelName(v[i]));
    for (std::size_t i = 0; i < v.size(); i++) if (v[i].instr && v[i].mnem == "B" && !v[i].ops.empty() && labels.count(v[i].ops[0])) branchedTo.insert(v[i].ops[0]);
    const int num = std::atoi(X.c_str() + 1);
    const bool preserved = num >= 10 && num <= 15;
    struct State { bool known = false; long k = 0; };
    auto meet = [](const State &a, const State &b) { State r; r.known = a.known && b.known && a.k == b.k; r.k = a.k; return r; };
    std::map<std::string, State> incoming;                  // absent: no branch seen yet
    State found;
    for (int round = 0; round < 16; round++) {
        const std::map<std::string, State> was = incoming;
        auto same = [&]() {
            if (was.size() != incoming.size()) return false;
            for (std::map<std::string, State>::const_iterator it = incoming.begin(); it != incoming.end(); ++it) {
                std::map<std::string, State>::const_iterator o = was.find(it->first);
                if (o == was.end() || o->second.known != it->second.known || (it->second.known && o->second.k != it->second.k)) return false;
            }
            return true;
        };
        State s;
        bool live = true;
        found = State();
        for (std::size_t i = 0; i < v.size(); i++) {
            if (i == at) found = live ? s : State();
            const Line &l = v[i];
            if (l.verbatim) {
                std::string raw = l.raw;
                if (packetMember(raw)) raw = raw.substr(2);
                const Line p = parse(raw);
                if (!p.instr) { if (!raw.empty() && raw[0] != '\t') { s = State(); live = true; } continue; }
                std::vector<std::string> reads, writes;
                readsAndWrites(p, reads, writes);
                if (isBranch(p.mnem) || has(writes, X)) s = State();
                if (isBranch(p.mnem) && p.pred.empty()) live = false;
                continue;
            }
            if (isLabel(l)) {
                const std::string name = labelName(l);
                const bool prevCall = i > 0 && v[i - 1].instr && v[i - 1].mnem == "CALLP";
                if (!branchedTo.count(name) && !prevCall) {
                    if (!live) s = State();                 // entered from nowhere this text shows: anything may come
                    live = true;
                    continue;
                }
                std::map<std::string, State>::const_iterator in = incoming.find(name);
                if (!live) s = in != incoming.end() ? in->second : State();
                else if (in != incoming.end()) s = meet(s, in->second);
                live = true;
                continue;
            }
            if (!l.instr) { s = State(); continue; }
            if (!live) continue;
            if (isBranch(l.mnem)) {
                if (isCall(l, labels)) {
                    if (!preserved) s = State();
                    if (l.mnem == "B" && l.pred.empty()) live = false;
                    continue;
                }
                if (!l.ops.empty() && labels.count(l.ops[0])) {
                    std::map<std::string, State>::iterator in = incoming.find(l.ops[0]);
                    if (in == incoming.end()) incoming[l.ops[0]] = s; else in->second = meet(in->second, s);
                }
                if (l.pred.empty()) live = false;
                continue;
            }
            std::vector<std::string> reads, writes;
            readsAndWrites(l, reads, writes);
            if (!has(writes, X)) continue;
            s = State();
            if (l.mnem == "MVK" && l.pred.empty() && l.ops.size() == 2 && isNumber(l.ops[0]) && l.ops[1] == X) {
                const long c = std::atol(l.ops[0].c_str());
                if (c >= -32768 && c <= 32767) { s.known = true; s.k = c; }
            }
        }
        if (same()) { k = found.k; return found.known; }
    }
    return false;
}

std::string schedule(const std::vector<Line> &v) {
    std::set<std::string> labels, named;
    for (std::size_t i = 0; i < v.size(); i++) {
        if (isLabel(v[i])) labels.insert(labelName(v[i]));
        for (std::size_t o = 0; o < v[i].ops.size(); o++) named.insert(v[i].ops[o]);
    }
    const std::vector<std::pair<long, long> > objects = accessObjects(v, labels);
    std::ostringstream out;
    std::vector<Node> block;
    std::vector<Pending> pend;
    // A label is fallen into with the block's late writes in flight; anything else waits for them to land.
    auto flush = [&](bool carry) {
        if (!block.empty()) pend = scheduleBlock(block, out, pend, carry);
        else if (!carry) {
            int wait = 0;
            for (std::size_t p = 0; p < pend.size(); p++) wait = std::max(wait, pend[p].lands);
            while (wait > 0) { out << "\tNOP\t" << std::min(wait, 9) << "\n"; wait -= std::min(wait, 9); }
            pend.clear();
        }
        block.clear();
    };
    for (std::size_t i = 0; i < v.size(); i++) {
        if (isLabel(v[i]) && passThrough(v[i], named)) { out << v[i].raw << "\n"; continue; }
        if (v[i].verbatim) { flush(false); out << v[i].raw << "\n"; continue; }
        if (!v[i].instr) { flush(isLabel(v[i])); out << v[i].raw << "\n"; continue; }
        block.push_back(makeNode(v[i], labels));
        if (block.back().mem) { block.back().objOff = objects[i].first; block.back().objSize = objects[i].second; }
        if (isBranch(v[i].mnem)) flush(true);
    }
    flush(false);
    return out.str();
}

// **A call is one CALLP**: `MVKL r, B3; MVKH r, B3; B f` with r the label after the branch is
// `CALLP f, B3`, which sets B3 itself and carries the five NOPs - one word for four, two cycles
// fewer. A call through a register keeps the branch.
void foldCalls(std::vector<Line> &v) {
    std::vector<Line> out;
    for (std::size_t i = 0; i < v.size(); i++) {
        if (i + 3 < v.size() && v[i].mnem == "MVKL" && v[i + 1].mnem == "MVKH" && v[i + 2].mnem == "B" &&
            v[i].pred.empty() && v[i + 1].pred.empty() && v[i + 2].pred.empty() &&
            v[i].ops.size() == 2 && v[i + 1].ops.size() == 2 && v[i].ops[1] == "B3" && v[i + 1].ops[1] == "B3" &&
            v[i].ops[0] == v[i + 1].ops[0] && isLabel(v[i + 3]) && labelName(v[i + 3]) == v[i].ops[0] &&
            !v[i + 2].ops.empty() && !sideOf(v[i + 2].ops[0])) {
            out.push_back(make("CALLP", v[i + 2].ops[0], "B3"));
            i += 2;
            continue;
        }
        out.push_back(v[i]);
    }
    v.swap(out);
}

// **A branch and the NOPs after it are one BNOP**: a packet holding `B x` followed by `NOP n`
// is that packet with `BNOP x, min(n, 5)`. A label is folded only where the text is short
// enough for BNOP's reach (PCR_S12, +-8 KB), a register only on the B side.
std::string foldBranchNops(const std::string &text, bool near) {
    std::vector<std::string> lines;
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line)) lines.push_back(line);
    // A branch to another function - a call written out (c90 1.31) - is no BNOP: its 12 bits reach 8 KB, and where the
    // function lies is the linker's to say. Only a label of this text is folded.
    std::set<std::string> here;
    for (std::size_t i = 0; i < lines.size(); i++)
        if (!lines[i].empty() && lines[i][0] != '\t' && lines[i][0] != '|' && lines[i].find(':') != std::string::npos) here.insert(lines[i].substr(0, lines[i].find(':')));
    for (std::size_t i = 0; i < lines.size(); i++) {
        bool member = packetMember(lines[i]);
        Line l = parse(member ? lines[i].substr(2) : lines[i]);
        if (!l.instr || l.mnem != "B" || l.ops.size() != 1) continue;
        if (sideOf(l.ops[0]) && sideOf(l.ops[0]) != 'B') continue;
        const bool far = !sideOf(l.ops[0]) && !here.count(l.ops[0]);       // it keeps its NOPs, and takes its side below
        std::size_t j = i + 1;
        while (j < lines.size() && packetMember(lines[j])) j++;
        // The side is named: an unnamed BNOP asks for .S1 first where B asks for .S2, and an
        // assembler moves one instruction at most to make room. .S2 where the packet allows it.
        std::string unit = ".S2";
        if (!sideOf(l.ops[0])) {
            std::size_t first = i;
            while (first > 0 && packetMember(lines[first])) first--;
            std::vector<Node> nodes;
            std::set<std::string> none;
            for (std::size_t m = first; m < j; m++) nodes.push_back(makeNode(parse(packetMember(lines[m]) ? lines[m].substr(2) : lines[m]), none));
            std::vector<const Node *> members;
            for (std::size_t m = 0; m < nodes.size(); m++) { if (m + first == i) nodes[m].side = 1; members.push_back(&nodes[m]); }
            bool taken[2][4] = { { false, false, false, false }, { false, false, false, false } };
            if (!assignUnits(members, 0, taken)) unit = ".S1";
        }
        const std::string pred = l.pred.empty() ? std::string() : "[" + l.pred + "]\t";
        Line nop = j < lines.size() ? parse(lines[j]) : Line();
        const int n = nop.instr && nop.mnem == "NOP" && nop.ops.size() == 1 && nop.pred.empty() ? std::atoi(nop.ops[0].c_str()) : 0, k = std::min(n, 5);
        if (k <= 0 || far || (!sideOf(l.ops[0]) && !near)) {
            // No NOP to fold, or past BNOP's reach: a label branch sharing its packet still takes the side the packet leaves it.
            if (!sideOf(l.ops[0]) && (member || (i + 1 < lines.size() && packetMember(lines[i + 1])))) lines[i] = (member ? "||" : "") + ("\t" + pred + "B\t" + unit + "\t" + l.ops[0]);
            continue;
        }
        std::string raw = "\t" + pred + "BNOP\t" + unit + "\t" + l.ops[0] + ", " + std::to_string(k);
        lines[i] = (member ? "||" : "") + raw;
        if (n > k) lines[j] = "\tNOP\t" + std::to_string(n - k);
        else lines.erase(lines.begin() + static_cast<long>(j));
    }
    std::string out;
    for (std::size_t i = 0; i < lines.size(); i++) out += lines[i] + "\n";
    return out;
}

}   // namespace c6x

using namespace c6x;

// CPP11_C6XSKIP names passes (comma-separated) to leave out, for bisecting a wrong answer to its pass.
bool skipped(const char *pass) {
    const char *e = std::getenv("CPP11_C6XSKIP");
    return e != nullptr && (std::string(",") + e + ",").find(std::string(",") + pass + ",") != std::string::npos;
}

// A result nothing reads - a copy, an address, a constant made and then overwritten - is not made; a load
// stays, every read of an object being a read here, and so does anything that writes memory or a pair.
bool removeDead(std::vector<Line> &v) {
    LivenessHeld held(v, "removeDead");   // What it removes is dead.
    bool changed = false;
    for (std::size_t i = 0; i < v.size(); i++) {
        const Line &l = v[i];
        if (!l.instr || !l.pred.empty() || isBranch(l.mnem) || isStore(l.mnem) || isLoad(l.mnem) || l.ops.empty()) continue;
        std::vector<std::string> reads, writes;
        readsAndWrites(l, reads, writes);
        if (writes.size() != 1 || l.ops.back().find(':') != std::string::npos || l.ops.back()[0] == '*') continue;
        const std::string &d = writes[0];
        if (d == "A15" || d == "B15" || d == "B14" || d == "B3" || !deadAfter(v, i, d)) continue;
        v.erase(v.begin() + static_cast<long>(i));
        i--;
        changed = true;
    }
    return changed;
}

// The copy, constant and predicate folds, to a fixed point.
// **A product of two constants is the constant** (cpp11 1.89): `MVK 0, A11 ... MVK 28, B4; MPY32 A11, B4, A17` - the
// first address of a base steppedBases made a pointer, formed from the counter's start - is `MVK 0, A17`, and the four
// cycles of the multiply go from every entry to the loop. On the straight path: a register holds a constant from its
// unpredicated MVK until it is written again; a label, a call or anything that is no instruction forgets them all.
bool foldProducts(std::vector<Line> &v) {
    bool changed = false;
    std::map<std::string, long> known;
    for (std::size_t i = 0; i < v.size(); i++) {
        const Line &l = v[i];
        if (!l.instr) { known.clear(); continue; }
        if (isBranch(l.mnem)) { if (l.mnem == "CALLP" || l.pred.empty() || (!l.ops.empty() && sideOf(l.ops[0]))) known.clear(); continue; }
        if (l.mnem == "MPY32" && l.pred.empty() && l.ops.size() == 3 && sideOf(l.ops[2])) {
            long a = 0, b = 0;
            auto value = [&](const std::string &op, long &out) -> bool {
                if (isNumber(op)) { out = std::atol(op.c_str()); return true; }
                std::map<std::string, long>::const_iterator it = known.find(op);
                if (it == known.end()) return false;
                out = it->second;
                return true;
            };
            if (value(l.ops[0], a) && value(l.ops[1], b)) {
                const long long p = static_cast<long long>(a) * b;
                if (p >= -32768 && p <= 32767) { v[i] = make("MVK", std::to_string(p), l.ops[2]); changed = true; }
            }
        }
        const Line &now = v[i];
        std::vector<std::string> reads, writes;
        readsAndWrites(now, reads, writes);
        for (std::size_t w = 0; w < writes.size(); w++) known.erase(writes[w]);
        if (now.mnem == "MVK" && now.pred.empty() && now.ops.size() == 2 && isNumber(now.ops[0]) && sideOf(now.ops[1])) {
            const long k = std::atol(now.ops[0].c_str());
            if (k >= -32768 && k <= 32767) known[now.ops[1]] = k;
        }
    }
    return changed;
}

void rounds(std::vector<Line> &lines) {
    for (int round = 0; round < 8; round++) {
        computeLiveness(lines);
        bool changed = !skipped("products") && foldProducts(lines);
        computeLiveness(lines);
        changed = forwardMoves(lines) || changed;
        computeLiveness(lines);
        changed = (!skipped("pairmv") && forwardPairMoves(lines)) || changed;
        computeLiveness(lines);
        changed = forwardConstants(lines) || changed;
        computeLiveness(lines);
        changed = flipPredicates(lines) || changed;
        computeLiveness(lines);
        changed = (!skipped("dead") && removeDead(lines)) || changed;
        if (!changed) break;
    }
}

namespace {
// The text as the assembler is to read it: the volatile marks off.
std::string unmarked(std::string text) { return withoutMarks(text); }
std::size_t volatileCount(const std::vector<Line> &v) {
    std::size_t n = 0;
    for (std::size_t i = 0; i < v.size(); i++) if (volatileAccess(v[i])) n++;
    return n;
}
}

const char *c6xPrivateMark() { return c6x::kPrivateMark; }
const char *c6xObjectMark() { return c6x::kObjectMark; }

std::string c6xMarkVolatile(const std::string &text, std::size_t from) {
    if (from >= text.size()) return text;
    std::string out = text.substr(0, from);
    std::size_t at = from;
    while (at < text.size()) {
        std::size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(at, end - at);
        at = end < text.size() ? end + 1 : end;
        const Line l = parse(line);
        if (l.instr && (isLoad(l.mnem) || isStore(l.mnem)) && l.ops.size() == 2 && !volatileAccess(l)) {
            const std::size_t m = isStore(l.mnem) ? 1 : 0;
            std::vector<std::string> base;
            if (l.ops[m][0] == '*') registersIn(l.ops[m], base);
            if (!base.empty() && !has(base, "B15")) {
                std::vector<std::string> ops = l.ops;
                ops[m] += kVolatileMark;
                line = rebuilt(l.mnem, ops, l.pred).raw;
            }
        }
        out += line;
        if (end < text.size()) out += '\n';
    }
    return out;
}

std::string c6xSchedule(const std::string &text, int level, bool *volatileLost, int result) {
    if (volatileLost) *volatileLost = false;
    struct Result {     // for this text alone
        explicit Result(int words) { c6x::exitResult = words <= 0 ? 0 : words == 1 ? (1ull << 4) : (1ull << 4) | (1ull << 5); }
        ~Result() { c6x::exitResult = (1ull << 4) | (1ull << 5); }
    } resultHeld(skipped("result") ? 2 : result);
    if (level <= 0) return unmarked(text);
    std::vector<Line> lines;
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line)) {
        Line l = parse(line);
        if (l.mnem != "NOP") lines.push_back(l);    // the -O0 padding, re-derived by the scheduler
    }
    const std::size_t volatileIn = volatileCount(lines);
    // CPP11_C6XTRACE=2: the text at each stage of the early passes too
    auto trace = [&](const char *stage) {
        if (!std::getenv("CPP11_C6XTRACE") || std::atoi(std::getenv("CPP11_C6XTRACE")) < 2) return;
        std::fprintf(stderr, "--- %s\n", stage);
        for (std::size_t i = 0; i < lines.size(); i++) std::fprintf(stderr, "%s\n", lines[i].raw.c_str());
    };
    trace("as the backend wrote it");
    foldCalls(lines);
    foldMvk(lines);
    computeLiveness(lines);
    foldFrame(lines);
    foldPushPop(lines);
    trace("after foldPushPop");
    if (!skipped("thread")) threadPredicates(lines);
    if (!skipped("labels")) dropUnnamedLabels(lines);
    rounds(lines);
    trace("after rounds");
    if (!skipped("casearms") && predicateCaseArms(lines)) { dropDeadLabels(lines); tidyJumps(lines); rounds(lines); }
    if (!skipped("arms") && predicateArms(lines, level >= 2)) rounds(lines);
    rotateLoops(lines);
    tidyJumps(lines);
    if (!skipped("labels")) dropUnnamedLabels(lines);
    if (!skipped("arms") && !skipped("arms2") && predicateArms(lines, level >= 2)) { tidyJumps(lines); if (!skipped("labels")) dropUnnamedLabels(lines); rounds(lines); }
    if (!skipped("retaddr")) hoistReturnAddress(lines);
    if (!skipped("entry")) reuseEntryLoads(lines);
    if (level >= 2) {
        hoistInvariants(lines);
        trace("after hoistInvariants");
        // After the invariants are out: a body is counted as what it does each turn. What an inner loop hoisted into the
        // body of the loop around it is invariant there too once the inner one is written out, so the two go twice.
        if (!skipped("unroll")) {
            for (int round = 0; round < 2; round++) {
                const std::size_t before = lines.size();
                unrollShortLoops(lines);
                computeLiveness(lines);
                if (lines.size() == before) break;
                hoistInvariants(lines);
            }
        }
        // Registers the allocator gave several short-lived values each get one per value first, so that the loop passes
        // below see a base or a counter written once.
        trace("after unrolling");
        if (!skipped("rename0")) { computeLiveness(lines); renameTemporaries(lines); computeLiveness(lines); }
        trace("after rename0");
        if (!skipped("induct")) inductionPointers(lines);
        trace("after inductionPointers");
        if (!skipped("bases")) steppedBases(lines);
        trace("after steppedBases");
        if (!skipped("fill")) widenFills(lines);
        // What the loop passes left dead goes, and an address formed by an ADD for one access becomes its offset, before
        // the pipeliner counts the body: a biquad stage's seven `ADD A10, k, X` and the MPY32 steppedBases replaced
        // took .L, .S, .D and .M slots of every turn.
        if (!skipped("prepipe")) { if (!skipped("slots")) forwardPrivateSlots(lines); lines.erase(std::remove_if(lines.begin(), lines.end(), [](const Line &l) { return !l.instr && !l.verbatim && l.raw.empty(); }), lines.end()); rounds(lines); computeLiveness(lines); foldAddressing(lines); computeLiveness(lines); }
        trace("before pipelineLoops");
        pipelineLoops(lines);
        if (!skipped("pairs")) hoistConstantPairs(lines);
        trace("after pipelineLoops");
    }
    // After the loops are made: a value numbered across a pipelined kernel would lengthen the spans it schedules.
    computeLiveness(lines);
    if (!skipped("vn")) numberValues(lines);
    if (std::getenv("CPP11_C6XTRACE")) { std::fprintf(stderr, "--- after numberValues\n"); for (std::size_t i = 0; i < lines.size(); i++) std::fprintf(stderr, "%s\n", lines[i].raw.c_str()); }
    rounds(lines);
    computeLiveness(lines);
    foldAddressing(lines);
    if (level >= 2 && !skipped("rename")) { computeLiveness(lines); renameTemporaries(lines); computeLiveness(lines); }
    // **No pass may drop a volatile access or merge two** (a loop turned round copies its test, so there may be more):
    // fewer here than came in is a pass that did, and the function is not to be trusted to this text.
    if (volatileCount(lines) < volatileIn || std::getenv("CPP11_C6XVOLLOSE")) { if (volatileLost) *volatileLost = volatileIn > 0; }
    if (std::getenv("CPP11_C6XTRACE")) { std::fprintf(stderr, "--- before schedule\n"); for (std::size_t i = 0; i < lines.size(); i++) std::fprintf(stderr, "%s\n", lines[i].raw.c_str()); }
    if (!skipped("early") && returnEarly(lines)) { computeLiveness(lines); removeDead(lines); computeLiveness(lines); }
    if (!skipped("unfold")) { unfoldCalls(lines); computeLiveness(lines); }
    if (!skipped("overlap")) overlapTests(lines);
    std::string text2 = unmarked(schedule(lines));
    std::size_t words = 0;
    for (std::size_t i = 0; i < text2.size(); i++) if (text2[i] == '\n') words++;
    return foldBranchNops(text2, words * 4 + 512 < 8192);
}
