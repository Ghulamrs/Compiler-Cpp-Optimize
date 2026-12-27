#include "OptPasses.h"

#include "OptFunction.h"

#include <algorithm>
#include <map>
#include <set>

// **A floating local leaves its frame slot for an xmm register**, one value's life at a time. It runs on physical
// registers: a value takes one that nothing else needs while it lives, among those a call may overwrite; one alive
// across a call goes back to its slot for the call, where that costs less than the slot did.

namespace opt {

namespace {

bool xmm(const Operand &o) { return o.kind == Operand::Register && o.reg.id >= kXmm0 && o.reg.id < kRegs; }
bool gpr(const Operand &o) { return o.kind == Operand::Register && o.reg.id >= 0 && o.reg.id < kGprs; }
bool slotOf(const Operand &o) { return o.kind == Operand::Memory && o.reg.id == RBP && o.scale == 0; }

// How an instruction uses the frame slot it names: not at all as a register could, reading it, or writing it whole.
enum class Use { None, Read, Write };
Use useOf(const Instr &i, int size) {
    if (i.operands != 2) return Use::None;
    const bool wide = size == 8;
    const bool store = slotOf(i.b);
    if (i.m == (wide ? "movsd" : "movss")) return xmm(store ? i.a : i.b) ? (store ? Use::Write : Use::Read) : Use::None;
    if (wide ? isMovQ(i.m) : (i.m == "mov" || i.m == "movl")) {
        const Operand &r = store ? i.a : i.b;
        return gpr(r) && r.reg.width == size ? (store ? Use::Write : Use::Read) : Use::None;
    }
    if (store || !xmm(i.b)) return Use::None;
    static const std::set<std::string> doubles = {"addsd", "subsd", "mulsd", "divsd", "sqrtsd", "ucomisd", "comisd", "cvtsd2ss"};
    static const std::set<std::string> singles = {"addss", "subss", "mulss", "divss", "ucomiss", "comiss", "cvtss2sd"};
    return (wide ? doubles : singles).count(i.m) ? Use::Read : Use::None;
}

// **The floating locals no other access reaches**, and what each instruction does with one.
class FloatSlots {
public:
    explicit FloatSlots(Function &fn) : s_(fn.stream), f_(fn.flow), fn_(fn) { findCandidates(); }

protected:
    struct Access {
        int cand = -1;
        Use use = Use::None;
        int web = -1;
    };
    Stream &s_;
    Flow &f_;
    Function &fn_;
    std::vector<Local> cands_;
    std::vector<Access> at_;                        // per entry

    bool ins(int k) const { return s_[k].kind == Entry::Ins && !s_[k].dead; }
    int blocks() const { return static_cast<int>(f_.blocks.size()); }
    int count() const { return static_cast<int>(cands_.size()); }

private:
    // A jump this function cannot see the end of may lead anywhere in it.
    bool jumpsBlind() const {
        for (int k = 0; k < static_cast<int>(s_.size()); ++k)
            if (ins(k) && s_[k].ins.m == "jmp" && s_[k].ins.a.kind != Operand::Label) return true;
        return false;
    }

    // The walker's own temporaries hold anything: one only xmm registers name is a floating value.
    bool temporary(const Local &l) const { return fn_.tempFrom != 0 && l.disp <= fn_.tempFrom; }

    void findCandidates() {
        at_.resize(s_.size());
        if (jumpsBlind()) return;
        std::vector<Local> found;
        for (const Local &l : fn_.locals)
            if ((l.floating || temporary(l)) && (l.size == 4 || l.size == 8) && !fn_.shared.overlaps(l.disp, l.size)) found.push_back(l);
        if (found.empty()) return;
        std::vector<bool> ok(found.size(), true);
        for (std::size_t x = 0; x < found.size(); ++x)
            for (std::size_t y = 0; y < found.size(); ++y)
                if (x != y && found[x].disp < found[y].disp + found[y].size && found[y].disp < found[x].disp + found[x].size)
                    ok[x] = false;
        for (int k = 0; k < static_cast<int>(s_.size()); ++k) {
            if (!ins(k)) continue;
            const Instr &i = s_[k].ins;
            if (i.m == "call" && i.a.text.find("setjmp") != std::string::npos) return;
            for (const Operand *o : {&i.a, &i.b}) {
                if (o->isReg(RBP) && i.m != "pop" && !(i.m == "mov" && i.b.isReg(RSP))) return;
                if (o->indexed() && o->reg.id == RBP) { refuse(found, ok, o->disp, 1); continue; }
                if (!slotOf(*o)) continue;
                if (i.m == "lea") {
                    if (!i.b.isReg(RSP)) refuse(found, ok, o->disp, 1);
                    continue;
                }
                for (std::size_t c = 0; c < found.size(); ++c)
                    if (o->disp < found[c].disp + found[c].size && found[c].disp < o->disp + 16 &&
                        (o->disp != found[c].disp || useOf(i, found[c].size) == Use::None ||
                         (!found[c].floating && (gpr(i.a) || gpr(i.b)))) &&
                        !narrowerBelow(i, *o, found[c]))
                        ok[c] = false;
            }
        }
        for (std::size_t c = 0; c < found.size(); ++c) if (ok[c]) cands_.push_back(found[c]);
        for (int k = 0; k < static_cast<int>(s_.size()); ++k) {
            if (!ins(k)) continue;
            const Instr &i = s_[k].ins;
            const Operand *o = slotOf(i.a) ? &i.a : slotOf(i.b) ? &i.b : nullptr;
            for (int c = 0; o && i.m != "lea" && c < count(); ++c)
                if (cands_[c].disp == o->disp) at_[k] = Access{c, useOf(i, cands_[c].size), -1};
        }
    }
    static void refuse(const std::vector<Local> &found, std::vector<bool> &ok, long long disp, int width) {
        for (std::size_t c = 0; c < found.size(); ++c)
            if (disp < found[c].disp + found[c].size && found[c].disp < disp + width) ok[c] = false;
    }
    // Whether an access below a candidate is known to end before it.
    static bool narrowerBelow(const Instr &i, const Operand &o, const Local &l) {
        if (o.disp >= l.disp) return false;
        int width = 16;
        const Operand &other = &o == &i.a ? i.b : i.a;
        if (useOf(i, 8) != Use::None) width = 8;
        else if (useOf(i, 4) != Use::None || i.m == "movslq") width = 4;
        else if (gpr(other) && opcodeOf(i.m).has(Opcode::kRenamable)) width = other.reg.width;
        else if (i.m == "movl" || i.m == "addl" || i.m == "subl" || i.m == "cmpl") width = 4;
        else if (i.m == "movq" || i.m == "cmpq") width = 8;
        return o.disp + width <= l.disp;
    }
};

class FloatLocals : FloatSlots {
public:
    explicit FloatLocals(Function &fn) : FloatSlots(fn) {}

    bool run() {
        if (cands_.empty()) return false;
        solveLiveness();
        makeWebs();
        interfere();
        colour();
        return rewrite();
    }

private:
    struct Web {
        int cand = 0;
        RegSet forbid = 0;
        std::set<int> adj;
        std::map<int, long> wants;      // a register it is copied to or from, and how often
        long weight = 0;
        long callWeight = 0;
        std::vector<int> calls;         // those it is alive across
        int reg = -1;
    };

    std::vector<std::vector<bool>> liveIn_, liveOut_;
    std::vector<int> parent_;
    std::vector<std::vector<int>> inWeb_, outWeb_;  // per block, per candidate
    std::map<int, Web> webs_;
    bool dropped_ = false;

    void solveLiveness() {
        const std::vector<bool> none(cands_.size(), false);
        liveIn_.assign(f_.blocks.size(), none);
        liveOut_.assign(f_.blocks.size(), none);
        for (bool changed = true; changed;) {
            changed = false;
            for (int b = blocks() - 1; b >= 0; --b) {
                std::vector<bool> live = none;
                for (int e : f_.blocks[b].succs)
                    if (f_.edges[e].kind != Edge::Eh && f_.edges[e].to != Edge::kExit) join(live, liveIn_[f_.edges[e].to]);
                liveOut_[b] = live;
                for (int k = f_.blocks[b].end - 1; k >= f_.blocks[b].begin; --k) {
                    if (!ins(k)) continue;
                    joinPads(b, k, live);
                    if (at_[k].use != Use::None) live[at_[k].cand] = at_[k].use == Use::Read;
                }
                if (live != liveIn_[b]) { liveIn_[b] = live; changed = true; }
            }
        }
    }
    static void join(std::vector<bool> &to, const std::vector<bool> &from) {
        for (std::size_t c = 0; c < to.size(); ++c) if (from[c]) to[c] = true;
    }
    void joinPads(int b, int k, std::vector<bool> &live) const {
        for (int e : f_.blocks[b].succs)
            if (f_.edges[e].kind == Edge::Eh && f_.edges[e].at == k && f_.edges[e].to != Edge::kExit)
                join(live, liveIn_[f_.edges[e].to]);
    }

    int find(int x) {
        while (parent_[x] != x) x = parent_[x] = parent_[parent_[x]];
        return x;
    }
    int make() {
        parent_.push_back(static_cast<int>(parent_.size()));
        return parent_.back();
    }
    void meet(const std::vector<int> &cur, int to) {
        for (int c = 0; c < count(); ++c)
            if (liveIn_[to][c]) parent_[find(cur[c])] = find(inWeb_[to][c]);
    }
    // **One web per value**: a write begins one, and those that meet at a block some path still reads are one.
    void makeWebs() {
        for (int b = 0; b < blocks(); ++b) {
            inWeb_.push_back(std::vector<int>());
            for (int c = 0; c < count(); ++c) inWeb_[b].push_back(make());
        }
        outWeb_.resize(f_.blocks.size());
        for (int b = 0; b < blocks(); ++b) {
            std::vector<int> cur = inWeb_[b];
            for (int k = f_.blocks[b].begin; k < f_.blocks[b].end; ++k) {
                if (!ins(k)) continue;
                for (int e : f_.blocks[b].succs)
                    if (f_.edges[e].kind == Edge::Eh && f_.edges[e].at == k && f_.edges[e].to != Edge::kExit)
                        meet(cur, f_.edges[e].to);
                Access &a = at_[k];
                if (a.use == Use::Write) cur[a.cand] = make();
                if (a.use != Use::None) a.web = cur[a.cand];
            }
            for (int e : f_.blocks[b].succs)
                if (f_.edges[e].kind != Edge::Eh && f_.edges[e].to != Edge::kExit) meet(cur, f_.edges[e].to);
            outWeb_[b] = cur;
        }
        for (int c = 0; c < count(); ++c)
            for (int b = 0; b < blocks(); ++b) {
                webs_[find(inWeb_[b][c])].cand = c;
                webs_[find(outWeb_[b][c])].cand = c;
            }
        for (Access &a : at_)
            if (a.use != Use::None) {
                a.web = find(a.web);
                webs_[a.web].cand = a.cand;
            }
    }

    void clash(int w, const std::set<int> &live) {
        for (int v : live)
            if (v != w) { webs_[w].adj.insert(v); webs_[v].adj.insert(w); }
    }
    // sqrt's own test for an answer that is no number: the call after it is all but never made.
    bool cold(int b) const {
        if (b == 0) return false;
        bool roots = false;
        for (int k = f_.blocks[b].begin; k < f_.blocks[b].end; ++k)
            if (ins(k) && s_[k].ins.m == "call") roots = s_[k].ins.a.text == "sqrt";
        for (int k = f_.blocks[b - 1].end - 1; roots && k >= f_.blocks[b - 1].begin; --k)
            if (ins(k)) return s_[k].ins.m == "jnp";
        return false;
    }
    void interfere() {
        f_.live(s_);
        const Loops &loops = fn_.loops();
        for (int b = 0; b < blocks(); ++b) {
            Live regs = f_.blocks[b].out;
            std::set<int> live;
            for (int c = 0; c < count(); ++c) if (liveOut_[b][c]) live.insert(find(outWeb_[b][c]));
            for (int v : live) clash(v, live);
            const long w = cold(b) ? 0 : fn_.costs().loopWeight(loops.depthOf(b));
            for (int k = f_.blocks[b].end - 1; k >= f_.blocks[b].begin; --k) {
                if (!ins(k)) continue;
                f_.joinPads(b, k, regs);
                const Instr &i = s_[k].ins;
                const Effects &e = f_.effects[k];
                const Access &a = at_[k];
                const bool copies = i.m == "movsd" || i.m == "movss";
                const RegSet written = e.writes | e.partial;
                const bool call = i.m == "call";
                for (int v : live) {
                    webs_[v].forbid |= call ? bit(kXmm0) | bit(kXmm0 + 1) : written;
                    if (!call) continue;
                    webs_[v].calls.push_back(k);
                    webs_[v].callWeight += w;
                }
                padWebs(b, k, written, live);
                if (a.use == Use::Write && !live.count(a.web)) {
                    s_[k].dead = dropped_ = true;       // a value nobody reads
                    continue;
                }
                if (a.use == Use::Write) {
                    Web &web = webs_[a.web];
                    clash(a.web, live);
                    web.forbid |= regs.regs;
                    live.erase(a.web);
                    web.weight += w;
                    if (copies) web.wants[i.a.reg.id] += w;
                }
                regs.step(e);
                if (a.use == Use::Read) {
                    clash(a.web, live);
                    live.insert(a.web);
                    webs_[a.web].weight += w;
                    if (copies) webs_[a.web].wants[i.b.reg.id] += w;
                }
            }
            // A value no path wrote, and everything that comes into the block with it.
            for (int v : live) webs_[v].forbid |= regs.regs;
        }
    }
    // What a pad reads must come through the call in the register it was in.
    void padWebs(int b, int k, RegSet written, std::set<int> &live) {
        for (int e : f_.blocks[b].succs) {
            if (f_.edges[e].kind != Edge::Eh || f_.edges[e].at != k || f_.edges[e].to == Edge::kExit) continue;
            const int pad = f_.edges[e].to;
            for (int c = 0; c < count(); ++c)
                if (liveIn_[pad][c]) {
                    const int v = find(inWeb_[pad][c]);
                    webs_[v].forbid |= written;
                    live.insert(v);
                }
            for (int v : live) clash(v, live);
        }
    }
    void colour() {
        std::vector<int> order;
        for (const auto &w : webs_) if (w.second.weight > 2 * w.second.callWeight) order.push_back(w.first);
        std::stable_sort(order.begin(), order.end(), [this](int x, int y) { return webs_[x].weight > webs_[y].weight; });
        for (int id : order) {
            Web &w = webs_[id];
            RegSet taken = w.forbid | ~fn_.convention.clobbered;
            for (int v : w.adj) if (webs_[v].reg >= 0) taken |= bit(webs_[v].reg);
            long best = -1;
            for (int r = kRegs - 1; r >= kXmm0; --r) {
                if (taken & bit(r)) continue;
                const auto want = w.wants.find(r);
                const long gain = want == w.wants.end() ? 0 : want->second;
                if (gain >= best) { best = gain; w.reg = r; }
            }
        }
    }

    bool rewrite() {
        bool changed = dropped_;
        std::set<long long> moved;
        for (int k = 0; k < static_cast<int>(s_.size()); ++k) {
            const Access &a = at_[k];
            if (!ins(k) || a.use == Use::None || webs_[a.web].reg < 0) continue;
            Instr &i = s_[k].ins;
            (a.use == Use::Write ? i.b : i.a) = Operand::ofReg(webs_[a.web].reg, 16);
            if (i.m == "movsd" || i.m == "movss") {
                i.m = "movapd";
                if (i.a.reg.id == i.b.reg.id) s_[k].dead = true;
            } else if (gpr(i.a) || gpr(i.b)) {
                i.m = cands_[a.cand].size == 8 ? "movq" : "movd";
            }
            f_.effects[k] = effectsOf(i, fn_.convention);
            moved.insert(cands_[a.cand].disp);
            changed = true;
        }
        if (changed) f_.touch();
        keepAcrossCalls();
        // The debugger is told that the slot no longer holds the local.
        for (long long d : moved) fn_.registerLocals.push_back(std::make_pair(d, -1));
        return changed;
    }

    void keepAcrossCalls() {
        struct Kept { long long disp; int size; int reg; };
        std::map<int, std::vector<Kept>> at;
        for (const auto &w : webs_)
            if (w.second.reg >= 0)
                for (int k : w.second.calls) at[k].push_back(Kept{cands_[w.second.cand].disp, cands_[w.second.cand].size, w.second.reg});
        if (at.empty()) return;
        Stream out;
        out.reserve(s_.size() + 2 * at.size());
        for (int k = 0; k < static_cast<int>(s_.size()); ++k) {
            const auto kept = at.find(k);
            const auto moves = [&](bool back) {
                if (kept == at.end()) return;
                for (const Kept &v : kept->second) {
                    const Operand slot = Operand::ofMem(RBP, v.disp), reg = Operand::ofReg(v.reg, 16);
                    Entry e;
                    e.ins = Instr{v.size == 8 ? "movsd" : "movss", back ? slot : reg, back ? reg : slot, 2};
                    out.push_back(e);
                }
            };
            moves(false);
            out.push_back(std::move(s_[k]));
            moves(true);
        }
        s_.swap(out);
    }
};

// **What each xmm register holds, followed forward through a block**: a copy's readers read what it was copied from,
// a local's slot or a constant already in a register is not fetched again.
class FloatValues : FloatSlots {
public:
    explicit FloatValues(Function &fn) : FloatSlots(fn), slot_(cands_.size()) {}

    bool run() {
        for (const Block &b : f_.blocks) follow(b);
        return changed_;
    }

private:
    struct Value {
        int id = 0;
        int size = 8;           // a float's bits above its four are nothing to read
    };
    Value reg_[kGprs];
    int since_[kGprs] = {};     // when the register was given its value
    std::vector<Value> slot_;
    std::map<int, long long> constant_;             // what a general register holds, where that is a constant
    std::map<long long, int> idOf_;
    int ids_ = 0;
    int clock_ = 0;
    bool changed_ = false;

    static int x(const Operand &o) { return o.reg.id - kXmm0; }
    Value fresh(int size = 8) {
        Value v;
        v.id = ++ids_;
        v.size = size;
        return v;
    }
    void give(int r, const Value &v) { reg_[r] = v; since_[r] = ++clock_; }
    // The register that has held the value longest, or -1.
    int holder(const Value &v) const {
        int best = -1;
        for (int r = 0; r < kGprs; ++r)
            if (reg_[r].id == v.id && (best < 0 || since_[r] < since_[best])) best = r;
        return best;
    }
    static bool readsFloat(const std::string &m) {
        const std::string end = m.size() > 2 ? m.substr(m.size() - 2) : m;
        return end == "ss" || end == "ps" || m == "movd" || m == "movapd" || m.compare(0, 5, "cvtss") == 0;
    }
    void rewrote(int k) { f_.effects[k] = effectsOf(s_[k].ins, fn_.convention); changed_ = true; }
    void copyFrom(int k, int from) {
        Instr &i = s_[k].ins;
        i.m = "movapd";
        i.a = Operand::ofReg(kXmm0 + from, 16);
        rewrote(k);
    }

    void follow(const Block &b) {
        for (int r = 0; r < kGprs; ++r) give(r, fresh());
        for (std::size_t c = 0; c < slot_.size(); ++c) slot_[c] = fresh(cands_[c].size);
        constant_.clear();
        idOf_.clear();
        for (int k = b.begin; k < b.end; ++k) if (ins(k)) step(k);
    }

    void step(int k) {
        Instr &i = s_[k].ins;
        const Access &a = at_[k];
        const Roles roles = rolesOf(i);
        for (Operand *o : {&i.a, &i.b}) {
            if (!xmm(*o) || (o == &i.a ? roles.a : roles.b) != kRead) continue;
            const Value &v = reg_[x(*o)];
            const int from = holder(v);
            if (from == x(*o) || (v.size == 4 && !readsFloat(i.m))) continue;
            o->reg.id = kXmm0 + from;
            rewrote(k);
        }
        const bool scalarCopy = i.operands == 2 && xmm(i.a) && xmm(i.b) && (i.m == "movapd" || i.m == "movsd" || i.m == "movss");
        if (scalarCopy) {
            const Value v = reg_[x(i.a)];
            if (v.id == reg_[x(i.b)].id) { s_[k].dead = changed_ = true; return; }
            if (i.m != "movapd") copyFrom(k, x(i.a));
            give(x(i.b), v);
            return;
        }
        if (a.use == Use::Write && xmm(i.a)) {
            if (slot_[a.cand].id == reg_[x(i.a)].id) { s_[k].dead = changed_ = true; return; }
            slot_[a.cand] = reg_[x(i.a)];
            slot_[a.cand].size = cands_[a.cand].size;
            return;
        }
        if (a.use == Use::Read && (i.m == "movsd" || i.m == "movss")) {
            const Value v = slot_[a.cand];
            const int from = holder(v), to = x(i.b);
            if (from == to) { s_[k].dead = changed_ = true; return; }
            if (from >= 0) copyFrom(k, from);
            give(to, v);
            return;
        }
        if (a.use == Use::Write) slot_[a.cand] = fresh(cands_[a.cand].size);
        const auto known = i.m == "movq" && gpr(i.a) && xmm(i.b) ? constant_.find(i.a.reg.id) : constant_.end();
        if (known != constant_.end()) {
            int &id = idOf_[known->second];
            Value v;
            v.id = id == 0 ? id = ++ids_ : id;
            const int from = holder(v), to = x(i.b);
            if (from == to) { s_[k].dead = changed_ = true; return; }
            if (from >= 0) copyFrom(k, from);
            give(to, v);
            return;
        }
        const Effects &e = f_.effects[k];
        const RegSet written = e.writes | e.partial;
        for (int r = 0; r < kGprs; ++r) {
            if (written & bit(r)) constant_.erase(r);
            if (written & bit(kXmm0 + r)) give(r, fresh());
        }
        if (i.operands == 2 && (i.m == "movabs" || isMovQ(i.m)) && gpr(i.b) && i.b.reg.width == 8 &&
            i.a.kind == Operand::Immediate && i.a.numeric)
            constant_[i.b.reg.id] = i.a.value;
    }
};

// **A value computed in one register and copied to its own at the end is computed there**: the copy's source is
// renamed back to the instruction that began it, where the copy's target is touched by nothing between.
bool floatsInPlace(Stream &s, Flow &f, const Convention &conv) {
    f.live(s);
    bool changed = false;
    for (std::size_t b = 0; b < f.blocks.size(); ++b) {
        const Block &blk = f.blocks[b];
        Live live = blk.out;
        for (int k = blk.end - 1; k >= blk.begin; --k) {
            if (s[k].kind != Entry::Ins || s[k].dead) continue;
            f.joinPads(static_cast<int>(b), k, live);
            const Instr &copy = s[k].ins;
            if (copy.m == "movapd" && xmm(copy.a) && xmm(copy.b) && copy.a.reg.id != copy.b.reg.id &&
                !(live.regs & bit(copy.a.reg.id))) {
                const int from = copy.a.reg.id, to = copy.b.reg.id;
                std::vector<int> named;
                int start = -1;
                for (int j = k - 1; j >= blk.begin && start < 0; --j) {
                    if (s[j].kind != Entry::Ins || s[j].dead) continue;
                    const Instr &i = s[j].ins;
                    const Effects &e = f.effects[j];
                    if (e.control || e.opaque) break;
                    const Opcode &op = opcodeOf(i.m);
                    const RegSet touched = e.reads | e.writes | e.partial;
                    const bool begins = (touched & bit(from)) && i.operands == 2 && i.b.isReg(from) && !i.a.isReg(from) &&
                                        (op.kind == Opcode::Move || i.m == "sqrtsd");
                    if ((touched & bit(to)) && !(begins && i.a.isReg(to))) break;
                    if (touched & bit(from)) named.push_back(j);
                    if (begins) start = j;
                }
                if (start >= 0) {
                    for (int j : named) {
                        for (Operand *o : {&s[j].ins.a, &s[j].ins.b}) if (o->isReg(from)) o->reg.id = to;
                        f.effects[j] = effectsOf(s[j].ins, conv);
                    }
                    if (s[start].ins.m == "movapd" && s[start].ins.a.isReg(to)) s[start].dead = true;
                    s[k].dead = changed = true;
                    continue;
                }
            }
            live.step(f.effects[k]);
        }
    }
    if (changed) f.touch();
    return changed;
}

}

bool floatLocals(Function &fn) { return FloatLocals(fn).run(); }

bool forwardFloats(Function &fn) {
    const bool forwarded = FloatValues(fn).run();
    if (forwarded) fn.flow.touch();
    return floatsInPlace(fn.stream, fn.flow, fn.convention) || forwarded;
}

}
