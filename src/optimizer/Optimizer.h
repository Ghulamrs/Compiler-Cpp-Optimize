#pragma once

// **-O1 and -O2, as a spelling in front of the spelling.** The walker writes a
// function as it always has; this holds it, improves it and hands it on.
// Outside a function every call passes straight through.

#include "OptFunction.h"
#include "OptPass.h"
#include "../backend/Spelling.h"

#include <cstddef>
#include <memory>

struct Abi;

namespace opt {

// **-g's answer for a local the allocator gave a register** (2.7, the full-scale audit's D7): the local by its slot's
// displacement, the register, and the stretches of code where the register holds it - each a pair of labels written
// into the stream, an address range of CodeView's S_DEFRANGE_REGISTER. None: the local is never there to be read
// (optimised away).
struct VarPlace {
    long long disp = 0;
    int reg = -1;
    std::vector<std::pair<std::string, std::string>> ranges;
};

}

class Optimizer final : public Spelling {
public:
    Optimizer(Spelling &under, const Abi &abi, int level);

    // **A funclet is held apart from the function it belongs to.** Between these two calls every
    // entry goes to the funclet's own stream, which is improved as a piece of its own when it ends and
    // written out after the function; the function's stream stays held, so the passes see it whole.
    void funcletBegin();
    void funcletEnd();
    // Run where it stands in the output: after everything held before it.
    void defer(std::function<void()> call);
    // A frame slot something outside the stream reads or writes - the runtime's scratch word - which no pass may take for its own.
    void sharedSlot(long long disp, int size);
    // The frame as the passes left the function last written out.
    int frameSize() const { return frameSize_; }
    // Grows with every entry held, never shrinks: Walker's measure of held code.
    std::size_t held() const { return held_; }
    // Whether the function being held returns in two registers, rax:rdx or xmm0:xmm1.
    void returnsPair(bool pair);
    // Whether the function's address is in some object's data - a vtable slot, a table of pointers - so a
    // small leaf is called out of line and kept inside one line (OptAlign.cpp); one called directly is inlined.
    void calledIndirectly(bool yes) { indirect_ = yes; }
    // -O1 on Windows: the line a function with a tight loop starts, see opt::alignTight.
    void keepTight(int line) { tightLine_ = line; }
    // The function's scalar locals, candidates for registers.
    void frame(std::vector<opt::Local> locals);
    // **The walker's temporaries are slots at -(kTempBase + 8(t + 1)) while it
    // walks**; told how many, this puts them below every frame, as more locals.
    static constexpr long long kTempBase = 1LL << 40;
    void temporaries(int count);
    // The registers the next call reads its arguments from, said just before it.
    void callArguments(opt::RegSet regs);
    // Around a callee walked in place of its call, at -O2.
    void inlineBegin(int base, int calleeFrame, const std::vector<opt::Local> &scalars);
    void inlineEnd();
    // A label the walker names only in jumps, which may go once nothing jumps to it.
    void jumpOnly(const std::string &label);
    // A call between the two labels that throws continues at the target.
    void exceptionRegion(const std::string &begin, const std::string &end, const std::string &target);
    int level() const { return costs_->level(); }
    const opt::Costs &costs() const { return *costs_; }
    // Whether this level copies a block with `rep movsq` rather than unrolled.
    bool copiesByString() const { return costs_->stringCopies(); }
    // **-g: where the function last written out keeps its locals in registers** (VarPlace), asked for before the
    // function begins; the labels the ranges name are written with its code, and -g adds no instruction.
    void describeRegisters(bool yes) { describe_ = yes; }
    const std::vector<opt::VarPlace> &registerPlaces() const { return places_; }
    // The frame displacements of the stores the passes took away: a slot there may hold an older value.
    const std::vector<long long> &lostStores() const { return lostStores_; }

    void ins(const std::string &m) override;
    void ins(const std::string &m, const Op &a) override;
    void ins(const std::string &m, const Op &a, const Op &b) override;
    void defLabel(const std::string &l) override;
    void stateLabel(const std::string &l) override;
    void blockLabel(const std::string &l) override;

    void functionBegin(const std::string &name, bool exported, bool mergeable) override;
    void prologue(int frameSize, const std::string &lsda, int outgoing, int realign) override;
    void functionEnd(const std::string &name) override;
    void finish() { flush(); }   // the function held written out now, for a caller about to write one past this optimizer

    void fileEntry(int n, const std::string &name) override;
    void location(int file, int line, int column) override;
    void funcletLinesBegin() override;
    void funcletLinesEnd() override;
    std::string locationDirective(int fn, int file, int line, int column) const override {
        return under_.locationDirective(fn, file, line, column);
    }
    void predefine(const std::vector<std::string> &names) override { under_.predefine(names); }
    void finishText(std::vector<std::string> &chunks) override { under_.finishText(chunks); }
    void preamble(std::ostream &o) override { under_.preamble(o); }
    void postamble(std::ostream &o) override { under_.postamble(o); }

    void globl(const std::string &name) override;
    void weakDefinition(const std::string &name) override;
    void textSection() override;
    void rodataSection() override;
    void dataSection() override;
    void bssSection() override;
    void tlsDataSection() override;
    void tlsBssSection() override;
    void tlsInitialiserEntry(const std::string &fn) override;
    void objectType(const std::string &name) override;
    void objectSize(const std::string &name, int size) override;
    void align(int n) override;
    void loopAlign(int bytes) override;
    void zero(int n) override;
    void dataInt(int size, long long v) override;
    void dataSym(const std::string &sym, long long off) override;
    void noteHasEh(bool yes) override;
    void flagExchange() override;
    void atomicHelper(const std::string &name) override;
    void initialiserEntry(const std::string &fn, bool dsoHandle) override;
    std::string labelText(const std::string &l) const override { return under_.labelText(l); }
    std::string codeLabelText(const std::string &prefix, const std::string &symbol) override {
        return under_.codeLabelText(prefix, symbol);
    }
    void dataBytes(const std::string &bytes) override;

private:
    Spelling &under_;
    // The level, as the costs its passes ask.
    std::unique_ptr<const opt::Costs> costs_;
    // **The function being held**, and what the walker has said of it so far;
    // the funclet being held, if one is; and the funclets done, each improved,
    // waiting to be written after the function.
    opt::Function fn_;
    std::unique_ptr<opt::Function> funclet_;
    std::vector<std::unique_ptr<opt::Function> > outerFunclets_;
    std::vector<opt::Stream> funclets_;
    int frameSize_ = 0;
    // The pipeline, built once per spelling, and the manager that runs it.
    std::unique_ptr<opt::Pass> pipeline_;
    opt::PassManager manager_;
    bool inFunction_ = false;
    std::size_t held_ = 0;
    bool inlining_ = false;
    bool indirect_ = false;
    int tightLine_ = 0;
    int inlineBase_ = 0;
    std::vector<int> outerBases_;       // the bases of the callees this one is walked inside
    // The bytes of inlined callees' frames that are not their scalars.
    std::vector<opt::Local> opaque_;
    bool argsPending_ = false;
    opt::RegSet args_ = 0;

    // Where an entry goes: the funclet being held, or the function.
    opt::Function &current() { return funclet_ ? *funclet_ : fn_; }
    void hold(opt::Entry e);
    void instruction(const std::string &m, int operands, const Op *a, const Op *b);
    // A call that is not an instruction: held in its place inside a function,
    // passed on at once outside one.
    void event(std::function<void(Spelling &)> call, bool debug = false);
    void improve(opt::Function &fn);
    void placeRegisters(opt::Function &fn);
    bool describe_ = false;
    int placeLabels_ = 0;
    std::vector<opt::VarPlace> places_;
    std::vector<long long> lostStores_;
    void flush();
    void replay(const opt::Stream &s);
};
