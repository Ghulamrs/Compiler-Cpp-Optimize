#pragma once

#include "Backend.h"
#include "Dwarf.h"

#include <cstddef>
#include <string>
#include <vector>

class Source;

// Whether a body reads or writes an lvalue of volatile type anywhere: such a function is written past
// the optimizer by every backend, and never walked in place in a caller's.
bool touchesVolatile(const Node &n);
// Whether a body calls `_alloca` (Call::isAlloca): its stack pointer moves while it runs, and it is never walked
// in place. And whether it catches anything: a catch resumes with the stack pointer at the frame's floor.
bool callsAlloca(const Node &n);
bool catchesHere(const Node &n);
// Whether a body holds an asm declaration (Call::isAsm, 1.96): a line of assembly no pass reads, so the function is
// written as at -O0 and is never walked in place in a caller's.
bool holdsAsm(const Node &n);
// Every call a body makes, a throw's __cxa_throw among them: what can let an exception out of it.
std::vector<const Call *> callsMade(const Node &n);
// What stands under every `&` in it.
std::vector<const Expr *> addressesTaken(const Node &n);

class Walker : public CodeGen {
public:
    // **What differs between the two Itanium tables, and it is only spelling.**
    // The bytes, the call-site rows, the action records and the reverse type
    // table were written out twice by hand; these five fields are the difference.
    struct LsdaSpelling {
        const char *label;        // ".L" on ELF, "L" on Mach-O
        const char *section;      // the directive this table is written into
        bool atomSymbol;          // Mach-O cuts sections at symbols, so it needs one
        const char *typePrefix;   // a type_info is reached through a local stub on
        const char *typeSuffix;   // ELF and through the GOT on Mach-O
    };

    void visit(const ExprStmt &n) override;
    void visit(const Block &n) override;
    void visit(const If &n) override;
    void visit(const While &n) override;
    void visit(const For &n) override;
    void visit(const DoWhile &n) override;
    void visit(const Switch &n) override;
    void visit(const Case &n) override;
    void visit(const Goto &n) override;
    void visit(const Label &n) override;
    void visit(const Conditional &n) override;
    // The value of `cond ? a : b`, by a branch; the C6000 selects between cheap arms instead.
    virtual void choose(const Expr &cond, const Expr &a, const Expr &b);
    // Says that only jumps name this label, so an optimizer may drop it when none does.
    virtual void onlyJumpedTo(const std::string &) {}
    // `*(c ? &a : &b)`, the lvalue `?:` of two scalars: the two lvalues it chooses between, or false.
    static bool chosenLvalues(const Unary &n, const Expr *&cond, const Expr *&a, const Expr *&b);
    // Such an lvalue read: the arm is read where it is chosen, and no address is formed. False: not one.
    bool readChosen(const Unary &n);
    void visit(const Comma &n) override;
    void visit(const Break &n) override;
    void visit(const FuncletLeave &n) override;
    void visit(const Continue &n) override;
    void visit(const Try &n) override;

    void setLineSource(const Source *s, const std::string &dir) override {
        lines_ = s;
        compDir_ = dir;
    }

    const std::vector<DwarfBlock> &blocks() const { return blocks_; }

protected:

    void msTryStatement(const Try &n);

    void markLine(const Stmt &n);

    void markLine(std::size_t pos);
    // Where a function's body opens: the first `{` outside parentheses from pos, which is the line cl names a function's entry by
    // (and cdb's step into stops on); pos itself where there is none before a `;`.
    std::size_t openingBrace(std::size_t pos) const;
    const Source *lineSource() const { return lines_; }
    const std::string &compDir() const { return compDir_; }
    virtual void emitLoc(int file, int line, int column) { (void)file; (void)line; (void)column; }
    // Whether a loop's branch back has a line of its own (2.8, the full-scale audit's D10): the body's closing
    // brace, or the loop's own line when the body is one statement - so the code after an `if`'s end label that
    // only goes back to the condition is not the `if` body's last line. The C6747's rows only.
    virtual bool marksBackEdge() const { return false; }
    void markBackEdge(const Stmt &body, std::size_t loopPos);

    virtual void defineLabel(const std::string &l) = 0;
    // Where a Microsoft frame's exception state changes; see Spelling::stateLabel.
    virtual void defineStateLabel(const std::string &l) { defineLabel(l); }
    // A lexical block's label under -g (Spelling::blockLabel).
    virtual void defineBlockLabel(const std::string &l) { defineLabel(l); }
    virtual void jump(const std::string &l) = 0;
    virtual void branchIfZero(const std::string &l) = 0;
    virtual void branchIfNotZero(const std::string &l) = 0;

    virtual void caseBranch(long long v, const std::string &l) = 0;

    virtual void genTruth(const Expr &e) = 0;
    virtual std::string label(const char *kind, int id) const = 0;
    virtual std::string userLabel(const std::string &name) const = 0;

    virtual std::size_t emittedSize() = 0;

    // **What a backend has to be told about a landing pad, and no more.**
    virtual void landingPad(int pointerSlot, int selectorSlot) = 0;
    // A call between the two labels that throws continues at the target: the
    // pad, or where the function resumes after a handler ran as a funclet.
    virtual void exceptionRegion(const std::string &begin, const std::string &end, const std::string &target) {
        (void)begin; (void)end; (void)target;
    }

    // One row of the call-site table: a call between `begin` and `end` that
    // throws goes to `pad`, catching these types in this order. Collected and
    // not emitted, since the table follows the body and the rows are shared.
    struct CallSite {
        std::string begin;
        std::string end;
        std::string pad;
        std::vector<std::string> types;
        // Parallel to `types`: the selector index the parser gave each one.
        std::vector<int> indices;
        bool cleanup = false;   // a trailing action record with filter 0
        bool terminate = false; // a throw out of here ends the program: a pad's own code
        bool handsOver = false; // a pad in this region, or its own, goes on to another by a jump
        int at = 0;  // where it begins, in label (address) order: a sort key
    };

    // **A region open right now, and the segments of it already closed.**
    struct OpenRegion {
        std::string start;
        int at = 0;
        std::vector<CallSite> closed;
        // **What this region catches**, carried so a region nested inside it
        // can put these on the end of its own action chain.
        std::vector<std::string> types;
        std::vector<int> indices;
        bool innerHandsOver = false;
    };
    // **Rows are used in the order they are registered and never sorted.**
    void callSite(const std::string &begin, const std::string &end,
                  const std::string &pad,
                  const std::vector<std::string> &types,
                  const std::vector<int> &indices,
                  bool cleanup = false, int at = 0, bool handsOver = false) {
        CallSite s;
        s.begin = begin;
        s.end = end;
        s.pad = pad;
        s.types = types;
        s.indices = indices;
        s.cleanup = cleanup;
        s.at = at;
        s.handsOver = handsOver;
        callSites_.push_back(s);
    }

    // Open a region here, splitting whatever encloses it.
    void openRegion(const std::string &begin,
                    const std::vector<std::string> &types,
                    const std::vector<int> &indices);
    // Close it, hand back its segments, and reopen the enclosing one past
    // `resume` - which is the inner's end, so the enclosing still covers the
    // inner's landing pad and handler.
    std::vector<CallSite> closeRegion(const std::string &end,
                                      const std::string &resume, bool handsOver = false);
    const std::vector<CallSite> &callSites() const { return callSites_; }
    void clearCallSites() { callSites_.clear(); open_.clear(); labelOrder_ = 0; }

    // The whole table, as text, for a caller that knows where to put it. ELF's
    // stubs and its personality comdat are not here: they are that target's, and
    // they follow the table rather than living in it.
    std::string lsdaTable(const LsdaSpelling &sp, const std::string &symbol,
                          std::vector<std::string> &types) const;

    // **Does this target call handlers, or jump to them?**
    virtual bool usesFunclets() const { return false; }

    // **Does the table say a throw out of a cleanup pad terminates?** TI's does, with a scope over the pad.
    virtual bool terminateScopes() const { return false; }
    // The pad that scope lands on, where the table needs one: empty where its word does the ending, as TI's.
    virtual std::string terminatePad(int id) { (void)id; return std::string(); }

    // Write -2 into the runtime's scratch word.
    virtual void storeUnwindHelp(int slot) { (void)slot; }

    // FH3's scratch word set to -2 before the first call (see Walker.cpp)
    void storeUnwindHelpAtEntry(const Stmt &body, int frame = 0);

    // A cleanup funclet is opened the same way and closed differently.
    virtual void endCleanupFunclet() {}

    // Open a handler funclet and answer its symbol; close it naming the address in the parent to continue at, which a funclet returns in rax. Between the two the body is walked as if inline, the funclet setting rbp from the parent.
    // `pos` is where the handler is written (the `catch`), the line its entry is named by under -g; `number` counts the function's funclets from 1 (DwarfBlock::funclet); `cleanup` tells a destructor funclet from a catch (1.29).
    virtual std::string beginFunclet(std::size_t pos, int number, bool cleanup) { (void)pos; (void)number; (void)cleanup; return std::string(); }
    // The one door to beginFunclet: numbers the funclet and marks the blocks opened inside it as its.
    // A funclet opened inside another - a handler's own `try` or cleanup - hands it back when it leaves.
    std::string openFunclet(std::size_t pos, bool cleanup) {
        outerFunclets_.push_back(funcletNo_);
        funcletNo_ = ++funcletCount_;
        return beginFunclet(pos, funcletNo_, cleanup);
    }
    void leaveFunclet() {
        funcletsLifted_.push_back(funcletNo_);
        funcletNo_ = outerFunclets_.back();
        outerFunclets_.pop_back();
    }
    bool inFuncletBody() const { return funcletNo_ != 0; }
    // Leave the handler funclet early, the runtime continuing at `label`.
    virtual void funcletLeave(const std::string &label) { (void)label; }
    virtual void endFunclet(const std::string &resume) { (void)resume; }

    // One `try` as the Microsoft tables describe it: the range guarded, where
    // to continue after a handler, the frame slot the runtime scribbles in,
    // and one row per handler.
    struct MsHandlerRow {
        std::string descriptor;   // empty for catch (...)
        int objectSlot = 0;
        bool byReference = false;
        bool constPointer = false;
        std::string funclet;
    };
    // **The FH3 state tree, numbered in walking order as cl numbers it**: a
    // region's state has its enclosing region's as `toState`, a cleanup's runs
    // its funclet, and a try block spans the states its body and handlers own.
    struct MsState { int toState = -1; std::string action; };
    struct MsTryBlock {
        int tryLow = 0, tryHigh = 0, catchHigh = 0;
        std::vector<MsHandlerRow> handlers;
    };
    // `funclet` is the one whose code the label is in (0 the function's own); `entry` marks a funclet's
    // first row, whose label is its symbol.
    struct MsIpRow { std::string label; int state; int funclet = 0; bool entry = false; };
    const std::vector<MsState> &msStates() const { return msStates_; }
    const std::vector<MsTryBlock> &msTryBlocks() const { return msTryBlocks_; }
    // **The rows in address order**: the body's as walked, then each funclet's in the order it was
    // lifted out - an inner one before the handler it is written in.
    std::vector<MsIpRow> msIpTable() const;
    int msUnwindHelpSlot() const { return msUnwindHelpSlot_; }
    void clearMsTries() {
        msStates_.clear(); msTryBlocks_.clear(); msIpRows_.clear();
        msFuncletRows_.clear(); msCurState_ = -1; msUnwindHelpSlot_ = 0;
        funcletCount_ = funcletNo_ = 0;
        outerFunclets_.clear(); funcletsLifted_.clear();
    }

    void resetBlocks(const std::vector<int> &parents);
    // a body walked inside another (an inlined callee) numbers its blocks its own way: the caller's are set
    // aside meanwhile, so the callee's openBlock/closeBlock find none and leave them alone
    std::vector<DwarfBlock> takeBlocks() { std::vector<DwarfBlock> b; b.swap(blocks_); return b; }
    void putBlocks(std::vector<DwarfBlock> b) { blocks_.swap(b); }

    void openBlock(int scope);
    // `kept`: the range stays though no code is in it - a handler's scope, whose object is no parent's (2.7)
    void closeBlock(int scope, bool kept = false);

    int nextLabel() { return labels_++; }
    // Called with a `for`'s first clause written: a target may put a loop of its own in front, for the first elements.
    virtual void loopAhead(const For &n) { (void)n; }
    void resetLabels() { labels_ = 0; }
    struct JumpTargets { std::string brk; std::string cont; };
    std::vector<JumpTargets> jumps_;

private:
    int labels_ = 0;
    std::vector<CallSite> callSites_;
    std::vector<OpenRegion> open_;
    int labelOrder_ = 0;
    std::vector<MsState> msStates_;
    std::vector<MsTryBlock> msTryBlocks_;
    std::vector<MsIpRow> msIpRows_, msFuncletRows_;
    int msCurState_ = -1;
    int msUnwindHelpSlot_ = 0;
    // The funclets this function has opened, and the one being walked (0 outside any) - see openFunclet.
    int funcletCount_ = 0, funcletNo_ = 0;
    std::vector<int> outerFunclets_, funcletsLifted_;
    const Source *lines_ = nullptr;
    std::string compDir_;
    std::vector<DwarfBlock> blocks_;

    std::size_t notCode_ = 0;
    struct Mark { std::size_t size; std::size_t notCode; };
    std::vector<Mark> marks_;
};
