#pragma once

#include "../Ast.h"
#include "../Type.h"

#include <string>
#include <vector>

struct DwarfBlock {
    int parent;
    std::string begin;
    std::string end;
    int funclet = 0;  // the block's funclet; 0 is the function's own
};

struct DwarfFunction {
    std::string name;
    std::string begin;
    std::string end;
    int file;
    int line;
    bool external;
    const Type *returns;
    const std::vector<Local> *locals;

    std::vector<DwarfBlock> blocks;

    // For CodeView (CodeView.h), and spelled as a table names them: the symbol,
    // the labels after the prologue and after the last instruction, whether the
    // code is a COMDAT, and the frame slot's displacement from RBP (rbp + bias - offset).
    std::string symbol;
    std::string prologEnd;
    std::string codeEnd;
    bool mergeable = false;
    int frameBias = 0;
    // A realigned frame's own base register, as DWARF numbers it (rbx is 3), with the records then
    // measured `frameBias - offset` up from it; -1 is the target's frame pointer and the plain `-offset`.
    int frameBaseReg = -1;
    int funclet = 0;  // which handler funclet: an S_LPROC32 of its own

    // CodeView's (2.7, the full-scale audit's D6 and D7). The label after the parameters are stored, S_GPROC32's
    // DbgStart (empty: prologEnd, a funclet's); the locals the optimizer keeps in a register, by Local::offset, each
    // with the label pairs where the register holds it (none: optimised away); and whether the function was walked in
    // place of a call somewhere in this file (the inliner's), which a debugger tells a breakpoint on its lines.
    struct RegisterLocal {
        int offset;
        int reg;                    // the optimizer's number: rax 0, rcx 1, rdx 2, rbx 3, rsp, rbp, rsi 6, rdi 7, r8 ...
        std::vector<std::pair<std::string, std::string>> ranges;
    };
    std::string bodyStart;
    std::vector<RegisterLocal> registers;
    std::string plainSymbol;
    bool inlined = false;
};

struct DwarfGlobal {
    std::string name;
    std::string symbol;
    const Type *type;
    bool external;
};

struct DwarfSpelling {
    const char *abbrev;
    const char *info;

    const char *line;

    bool offsetsAreLabels;
    int frameBaseReg;
    const char *symbolPrefix;
};

extern const DwarfSpelling kElfDwarf;
extern const DwarfSpelling kMachODwarf;

void writeDwarf(std::string &out, const DwarfSpelling &sp, const Target &target,
                const std::string &file, const std::string &compDir,
                const std::vector<DwarfFunction> &fns,
                const std::vector<DwarfGlobal> &globals);
