#include "Optimizer.h"

#include "OptDeclines.h"
#include "OptEffects.h"
#include "OptPipeline.h"

#include <algorithm>
#include <cassert>
#include <map>
#include <set>
#include <utility>

using opt::Entry;

Optimizer::Optimizer(Spelling &under, const Abi &abi, int level)
    : under_(under), costs_(opt::Costs::forLevel(level)), fn_(*costs_), pipeline_(opt::pipelineFor()) {
    fn_.convention = opt::conventionOf(abi);
}

void Optimizer::hold(Entry e) {
    current().stream.push_back(std::move(e));
    held_++;
}

void Optimizer::instruction(const std::string &m, int operands, const Op *a, const Op *b) {
    if (!inFunction_) {
        if (operands == 0) under_.ins(m);
        else if (operands == 1) under_.ins(m, *a);
        else under_.ins(m, *a, *b);
        return;
    }
    Entry e;
    e.ins.m = m;
    e.ins.operands = operands;
    if (a) e.ins.a = opt::Operand::from(*a);
    if (b) e.ins.b = opt::Operand::from(*b);
    if (argsPending_ && m == "call") { e.ins.args = args_; e.ins.exactArgs = true; }
    argsPending_ = false;
    if (inlining_)
        for (opt::Operand *o : {&e.ins.a, &e.ins.b})
            if (o->isMem() && o->reg.id == opt::RBP && o->disp > -kTempBase) {
                assert(o->disp < 0 && "an inlined callee reads only its own frame");
                o->disp -= inlineBase_;
                o->hasDisp = true;
            }
    hold(std::move(e));
}

void Optimizer::event(std::function<void(Spelling &)> call, bool debug) {
    if (!inFunction_) { call(under_); return; }
    Entry e;
    e.kind = Entry::Event;
    e.event = std::move(call);
    e.debug = debug;
    hold(std::move(e));
}

void Optimizer::ins(const std::string &m) { instruction(m, 0, nullptr, nullptr); }
void Optimizer::ins(const std::string &m, const Op &a) { instruction(m, 1, &a, nullptr); }
void Optimizer::ins(const std::string &m, const Op &a, const Op &b) { instruction(m, 2, &a, &b); }

void Optimizer::defLabel(const std::string &l) {
    if (!inFunction_) { under_.defLabel(l); return; }
    Entry e;
    e.kind = Entry::Label;
    e.label = l;
    hold(std::move(e));
}

// **Held as a label with a mark**: whether a call ends on it is known only
// once the passes are done, and the spelling judges that from what it is given.
void Optimizer::stateLabel(const std::string &l) {
    if (!inFunction_) { under_.stateLabel(l); return; }
    defLabel(l);
    current().stream.back().state = true;
}

void Optimizer::functionBegin(const std::string &name, bool exported, bool mergeable) {
    flush();
    under_.functionBegin(name, exported, mergeable);
    inFunction_ = true;
    fn_.name = name;
    fn_.whole = true;
    fn_.prologueAt = -1;
    fn_.inlineTop = 0;
    fn_.saves.clear();
    fn_.promoted = false;
    fn_.registerLocals.clear();
    places_.clear();
    lostStores_.clear();
    fn_.tempFrom = 0;
    fn_.tempBase = fn_.tempCount = 0;
    fn_.shared = opt::SharedSlots();
    inlining_ = false;
    indirect_ = false;
    outerBases_.clear();
    opaque_.clear();
}

// **A funclet is a function of its own to the passes**, run by the runtime
// over the parent's rbp frame: no register its prologue does not save, shared
// parent slots left alone; one begun inside another holds the outer aside.
void Optimizer::funcletBegin() {
    assert(inFunction_ && "a funclet outside a function");
    if (funclet_) outerFunclets_.push_back(std::move(funclet_));
    funclet_.reset(new opt::Function(*costs_));
    funclet_->name = fn_.name;
    funclet_->convention = fn_.convention;
    funclet_->whole = false;
    opt::noteDecline("funclet-no-frame-passes", fn_.name);
}

void Optimizer::funcletEnd() {
    assert(funclet_ && "no funclet is held");
    improve(*funclet_);
    fn_.shared.addAccessesOf(funclet_->stream);
    for (std::unique_ptr<opt::Function> &outer : outerFunclets_) outer->shared.addAccessesOf(funclet_->stream);
    funclets_.push_back(std::move(funclet_->stream));
    funclet_.reset();
    if (!outerFunclets_.empty()) {
        funclet_ = std::move(outerFunclets_.back());
        outerFunclets_.pop_back();
    }
}

void Optimizer::defer(std::function<void()> call) {
    event([call](Spelling &) { call(); });
}

void Optimizer::sharedSlot(long long disp, int size) { fn_.shared.add(disp, size); }

// **A callee walked in place keeps its frame below the caller's locals**, moved
// down by `base`, and its scalars are listed there once. The rest of a callee's
// frame is copied a word at a time, as a scalar is read: no scalar goes over it.
void Optimizer::inlineBegin(int base, int calleeFrame, const std::vector<opt::Local> &scalars) {
    if (inlining_) outerBases_.push_back(inlineBase_);
    inlining_ = true;
    inlineBase_ = base;
    fn_.inlineTop = std::max(fn_.inlineTop, base + ((calleeFrame + 15) & ~15));
    std::vector<opt::Local> moved;
    for (const opt::Local &l : scalars) moved.push_back(opt::Local{l.disp - base, l.size, l.floating});
    std::sort(moved.begin(), moved.end(),
              [](const opt::Local &x, const opt::Local &y) { return x.disp < y.disp; });
    long long at = -static_cast<long long>(base + calleeFrame);
    for (const opt::Local &m : moved) {
        if (m.disp > at) opaque_.push_back(opt::Local{at, static_cast<int>(m.disp - at)});
        at = std::max(at, m.disp + m.size);
    }
    if (-base > at) opaque_.push_back(opt::Local{at, static_cast<int>(-base - at)});
    auto opaque = [this](const opt::Local &l) {
        for (const opt::Local &o : opaque_)
            if (l.disp < o.disp + o.size && o.disp < l.disp + l.size) return true;
        return false;
    };
    fn_.locals.erase(std::remove_if(fn_.locals.begin(), fn_.locals.end(), opaque), fn_.locals.end());
    for (const opt::Local &m : moved) {
        bool listed = opaque(m);
        for (const opt::Local &have : fn_.locals)
            if (have.disp == m.disp && have.size == m.size && have.floating == m.floating) listed = true;
        if (!listed) fn_.locals.push_back(m);
    }
}

void Optimizer::inlineEnd() {
    if (outerBases_.empty()) { inlining_ = false; return; }
    inlineBase_ = outerBases_.back();
    outerBases_.pop_back();
}

void Optimizer::jumpOnly(const std::string &label) { fn_.jumpOnly.insert(label); }

void Optimizer::exceptionRegion(const std::string &begin, const std::string &end, const std::string &target) {
    fn_.regions.push_back(opt::Region{begin, end, target});
}

void Optimizer::functionEnd(const std::string &name) {
    flush();
    inFunction_ = false;
    under_.functionEnd(name);
}

void Optimizer::frame(std::vector<opt::Local> locals) { fn_.locals = std::move(locals); }

void Optimizer::temporaries(int count) {
    if (count == 0) return;
    const long long top = fn_.frameBase();
    for (Entry &e : fn_.stream) {
        if (e.kind != Entry::Ins) continue;
        for (opt::Operand *o : {&e.ins.a, &e.ins.b})
            if (o->isMem() && o->reg.id == opt::RBP && o->disp <= -kTempBase) o->disp += kTempBase - top;
    }
    for (int t = 0; t < count; ++t) fn_.locals.push_back(opt::Local{-(top + 8 * (t + 1)), 8});
    fn_.tempFrom = -(top + 8);
    fn_.tempBase = top;
    fn_.tempCount = count;
    fn_.inlineTop = static_cast<int>((top + 8 * count + 15) & ~15);
}

void Optimizer::callArguments(opt::RegSet regs) {
    argsPending_ = true;
    args_ = regs;
}

void Optimizer::returnsPair(bool pair) {
    fn_.convention.returned = opt::bit(opt::RAX) | opt::bit(opt::kXmm0);
    if (pair) fn_.convention.returned |= opt::bit(opt::RDX) | opt::bit(opt::kXmm0 + 1);
}

// **The passes, through the manager.** What ran here as hand-written loops is the pipeline in OptPipeline.cpp; the manager runs it, checks what each pass requires, and dumps after any pass CPP11_DUMP_MIR names.
void Optimizer::improve(opt::Function &fn) { manager_.run(*pipeline_, fn); }

// **The function, then its funclets**, the frame's final size having been
// written with the function's prologue - a funclet's operands are rendered
// against it.
void Optimizer::flush() {
    if (fn_.stream.empty()) return;
    if (fn_.prologueAt < 0) opt::noteDecline("no-prologue-no-frame-passes", fn_.name);
    improve(fn_);
    // A small leaf kept inside one 64-byte line, as a loop is (OptAlign.cpp); a funclet's code is elsewhere.
    if (indirect_ && fn_.whole && funclets_.empty() && costs().loopLine() > 0) {
        const int bytes = opt::leafBytes(fn_);
        if (bytes > 0 && bytes <= costs().loopLine()) under_.functionAlign(bytes);
    }
    if (tightLine_ > 0 && fn_.whole && funclets_.empty() && opt::alignTight(fn_, tightLine_)) under_.functionAlign(tightLine_);
    places_.clear();
    lostStores_.clear();
    if (describe_) placeRegisters(fn_);
    replay(fn_.stream);
    for (const opt::Stream &f : funclets_) replay(f);
    frameSize_ = fn_.size;
    funclets_.clear();
    fn_.stream.clear();
    fn_.regions.clear();       // written out with the labels they name
    fn_.props = opt::kPropPhysical;   // a new stream: the flow describes nothing yet
    fn_.prologueAt = -1;       // written out: from here on the frame is what it is
}

// **Where each local the allocator gave a register is in it, as the passes left the code** (2.7, the full-scale
// audit's D7). The register holds the local wherever it is live - some path still reads what is in it - provided
// nothing but the local's own writes (Instr::home) ever puts anything there: a call that only clobbers it, and the
// restore of a preserved register before the return, are let pass, since nothing reads it after them as the local.
// A register another value shares, or one a pass moved a write of the local out of (homeLost), is not described
// at all, and the debugger says the local is optimised away - never a value that is not the local's. Liveness is
// the flow's own, but the return reads no preserved register for this (the caller's value is not the local), and
// a stretch is closed every 4000 instructions, S_DEFRANGE_REGISTER's length being 16 bits of bytes.
void Optimizer::placeRegisters(opt::Function &fn) {
    using namespace opt;
    std::map<long long, int> regOf;
    for (const std::pair<long long, int> &p : fn.registerLocals) {
        std::map<long long, int>::iterator it = regOf.find(p.first);
        if (it == regOf.end()) regOf[p.first] = p.second;
        else if (it->second != p.second) it->second = -1;
    }
    Stream &s = fn.stream;
    // **A frame store a pass took away** (remove-dead-stores, mostly) leaves the slot holding what was there before:
    // a local whose slot it is, the walker says optimised away, rather than show that (`this = 0` at -O2, D7).
    for (const Entry &e : s)
        if (e.kind == Entry::Ins && e.dead && e.ins.operands == 2 && e.ins.b.isMem() && e.ins.b.reg.id == RBP &&
            e.ins.b.scale == 0 && (rolesOf(e.ins).b & kWrite))
            lostStores_.push_back(e.ins.b.disp);
    if (regOf.empty()) return;
    std::map<int, long long> saveOf;
    for (const SavedReg &sv : fn.saves) saveOf[parseReg(sv.reg).id] = sv.disp;
    RegSet mine = 0;
    std::vector<VarPlace> found;
    for (const std::pair<const long long, int> &rl : regOf) {
        VarPlace place;
        place.disp = rl.first;
        place.reg = rl.second;
        const int r = rl.second;
        bool alone = r >= 0 && r < kGprs && !frameReg(r);
        // **A copy into the local the passes took away** (`i++`: the sum made in a temporary the copy-coalescer gave
        // the local's register, then the copy back, dead): the write before it in its block is the local's own.
        std::set<int> adopted;
        for (int k = 0; alone && k < static_cast<int>(s.size()); ++k) {
            const Entry &e = s[k];
            if (e.kind != Entry::Ins || !e.dead || e.ins.home != rl.first || e.ins.homeLost || e.ins.operands != 2 ||
                !e.ins.a.isReg(r) || !e.ins.b.isReg(r))
                continue;
            for (int j = k - 1; j >= 0; --j) {
                if (s[j].kind == Entry::Label) break;
                if (s[j].kind != Entry::Ins || s[j].dead) continue;
                const Effects ej = effectsOf(s[j].ins, fn.convention);
                if (ej.control) break;
                if ((ej.writes | ej.partial) & bit(r)) { adopted.insert(j); break; }
            }
        }
        for (int k = 0; alone && k < static_cast<int>(s.size()); ++k) {
            const Entry &e = s[k];
            if (e.kind != Entry::Ins || adopted.count(k) != 0) continue;
            if (e.ins.home == rl.first && e.ins.homeLost) { alone = false; if (getenv("CPP11_TRACE_PLACES")) fprintf(stderr, "[place %s %lld: lost %d]\n", fn.name.c_str(), rl.first, k); break; }
            if (e.dead) continue;
            const Effects eff = effectsOf(e.ins, fn.convention);
            if (!((eff.writes | eff.partial) & bit(r)) || e.ins.home == rl.first) continue;
            if (opcodeOf(e.ins.m).kind == Opcode::Call && !(fn.convention.returned & bit(r))) continue;
            const std::map<int, long long>::const_iterator sv = saveOf.find(r);
            if (sv != saveOf.end() && e.ins.operands == 2 && e.ins.b.isReg(r) && e.ins.a.isMem() &&
                e.ins.a.reg.id == RBP && e.ins.a.disp == sv->second)
                continue;
            alone = false;
            if (getenv("CPP11_TRACE_PLACES")) fprintf(stderr, "[place %s %lld r%d: written by %d]\n", fn.name.c_str(), rl.first, r, k);
        }
        if (alone) mine |= bit(r);
        else place.reg = -1;
        found.push_back(place);
    }
    // Live-in at each instruction, for the registers that are some local's alone.
    std::vector<RegSet> liveIn(s.size(), 0);
    if (mine != 0) {
        const RegSet kept = mine & fn.convention.returned;
        FlowOf<Entry> g;
        g.build(s, [&](const Instr &i) {
            Effects e = effectsOf(i, fn.convention);
            if (opcodeOf(i.m).kind == Opcode::Ret) e.reads &= ~(mine & ~kept);
            return e;
        }, fn.regions);
        g.live(s);
        for (int b = 0; b < static_cast<int>(g.blocks.size()); ++b) {
            const Block &blk = g.blocks[b];
            Live live = blk.out;
            for (int k = blk.end - 1; k >= blk.begin; --k) {
                if (s[k].kind != Entry::Ins || s[k].dead) continue;
                g.joinPads(b, k, live);
                live.step(g.effects[k]);
                liveIn[k] = live.regs & mine;
            }
        }
    }
    // The stretches, as labels before the entries they start and end at.
    std::vector<std::pair<int, std::string>> labels;
    for (VarPlace &place : found) {
        if (place.reg >= 0) {
            const RegSet want = bit(place.reg);
            std::string open;
            int count = 0;
            for (int k = 0; k <= static_cast<int>(s.size()); ++k) {
                const bool end = k == static_cast<int>(s.size());
                if (!end && (s[k].kind != Entry::Ins || s[k].dead)) continue;
                const bool live = !end && (liveIn[k] & want) != 0;
                if (!open.empty() && (!live || ++count >= 4000)) {
                    const std::string close = ".Lvar." + std::to_string(++placeLabels_);
                    labels.push_back(std::make_pair(k, close));
                    place.ranges.push_back(std::make_pair(open, close));
                    open = live ? close : std::string();
                    count = 0;
                } else if (open.empty() && live) {
                    open = ".Lvar." + std::to_string(++placeLabels_);
                    labels.push_back(std::make_pair(k, open));
                    count = 0;
                }
            }
        }
        places_.push_back(place);
    }
    // In from the back, so each position is still the entry it was measured at.
    std::stable_sort(labels.begin(), labels.end(),
                     [](const std::pair<int, std::string> &x, const std::pair<int, std::string> &y) { return x.first > y.first; });
    for (const std::pair<int, std::string> &l : labels) {
        Entry e;
        e.kind = Entry::Event;
        const std::string name = l.second;
        e.event = [name](Spelling &sp) { sp.defLabel(name); };
        e.debug = true;
        s.insert(s.begin() + l.first, std::move(e));
    }
}

void Optimizer::replay(const opt::Stream &s) {
    for (const Entry &e : s) {
        if (e.dead) continue;
        switch (e.kind) {
        case Entry::Ins: {
            const opt::Instr &i = e.ins;
            if (i.operands == 0) under_.ins(i.m);
            else if (i.operands == 1) under_.ins(i.m, i.a.op());
            else under_.ins(i.m, i.a.op(), i.b.op());
            break;
        }
        case Entry::Label:
            if (e.state) under_.stateLabel(e.label);
            else under_.defLabel(e.label);
            break;
        case Entry::Event: e.event(under_); break;
        }
    }
}

// Everything else is an event: held where it stood, with its arguments copied.
void Optimizer::prologue(int frameSize, const std::string &lsda, int outgoing, int realign) {
    assert(realign == 0 && "a realigned frame is written past the optimizer");
    fn_.prologueAt = static_cast<int>(fn_.stream.size());
    fn_.frameSize = frameSize;
    fn_.lsda = lsda;
    fn_.outgoing = outgoing;
    event([=](Spelling &s) { s.prologue(frameSize, lsda, outgoing, realign); });
}
void Optimizer::fileEntry(int n, const std::string &name) {
    event([=](Spelling &s) { s.fileEntry(n, name); });
}
void Optimizer::location(int file, int line, int column) {
    event([=](Spelling &s) { s.location(file, line, column); }, true);
}
// **A lexical block's label is an event, not a label**: nothing jumps to it, and as a label it would end a block of the
// flow graph and keep a jump from being threaded through it - code -g alone would change.
void Optimizer::blockLabel(const std::string &l) {
    event([=](Spelling &s) { s.defLabel(l); }, true);
}
void Optimizer::funcletLinesBegin() { event([](Spelling &s) { s.funcletLinesBegin(); }, true); }
void Optimizer::funcletLinesEnd() { event([](Spelling &s) { s.funcletLinesEnd(); }, true); }
void Optimizer::globl(const std::string &name) { event([=](Spelling &s) { s.globl(name); }); }
void Optimizer::weakDefinition(const std::string &name) {
    event([=](Spelling &s) { s.weakDefinition(name); });
}
void Optimizer::textSection() { event([](Spelling &s) { s.textSection(); }); }
void Optimizer::rodataSection() { event([](Spelling &s) { s.rodataSection(); }); }
void Optimizer::dataSection() { event([](Spelling &s) { s.dataSection(); }); }
void Optimizer::bssSection() { event([](Spelling &s) { s.bssSection(); }); }
void Optimizer::tlsDataSection() { event([](Spelling &s) { s.tlsDataSection(); }); }
void Optimizer::tlsBssSection() { event([](Spelling &s) { s.tlsBssSection(); }); }
void Optimizer::tlsInitialiserEntry(const std::string &fn) {
    event([=](Spelling &s) { s.tlsInitialiserEntry(fn); });
}
void Optimizer::objectType(const std::string &name) {
    event([=](Spelling &s) { s.objectType(name); });
}
void Optimizer::objectSize(const std::string &name, int size) {
    event([=](Spelling &s) { s.objectSize(name, size); });
}
void Optimizer::align(int n) { event([=](Spelling &s) { s.align(n); }); }
void Optimizer::loopAlign(int bytes) { event([=](Spelling &s) { s.loopAlign(bytes); }); }
void Optimizer::zero(int n) { event([=](Spelling &s) { s.zero(n); }); }
void Optimizer::dataInt(int size, long long v) { event([=](Spelling &s) { s.dataInt(size, v); }); }
void Optimizer::dataSym(const std::string &sym, long long off) {
    event([=](Spelling &s) { s.dataSym(sym, off); });
}
void Optimizer::noteHasEh(bool yes) { event([=](Spelling &s) { s.noteHasEh(yes); }); }
void Optimizer::flagExchange() {
    event([](Spelling &s) { s.flagExchange(); });
}
void Optimizer::atomicHelper(const std::string &name) {
    event([=](Spelling &s) { s.atomicHelper(name); });
}

void Optimizer::initialiserEntry(const std::string &fn, bool dsoHandle) {
    event([=](Spelling &s) { s.initialiserEntry(fn, dsoHandle); });
}
void Optimizer::dataBytes(const std::string &bytes) {
    event([=](Spelling &s) { s.dataBytes(bytes); });
}
