#include "X86_64Linux.h"
#include "CodeView.h"

#include "../Mangle.h"
#include "../Source.h"
#include "../optimizer/OptDeclines.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ostream>
#include <sstream>

int LinuxX86_64Target::sizeOf(Kind k) const {
    switch (k) {
    case Kind::Void:                                   return 1;
    case Kind::Bool:                                       return 1;
    case Kind::Char: case Kind::SChar: case Kind::UChar:   return 1;
    case Kind::Short: case Kind::UShort:                   return 2;
    case Kind::WChar:                                      return sizeOf(wcharType());
    case Kind::Char16:                                     return 2;
    case Kind::Char32:                                     return 4;
    case Kind::Int: case Kind::UInt:                       return 4;
    case Kind::Long: case Kind::ULong:                     return 8;
    case Kind::LongLong: case Kind::ULongLong:             return 8;
    case Kind::Float:                                      return 4;
    case Kind::Double:                                     return 8;

    case Kind::LongDouble:                                 return 16;
    case Kind::Pointer: case Kind::NullPtr:                                    return 8;
    default:
        std::fprintf(stderr, "target: no size for this type yet\n");
        compileFailed();
    }
}

int LinuxX86_64Target::alignOf(Kind k) const { return sizeOf(k); }

static void classifyInto(const Type *t, int base, std::vector<bool> &sse,
                         std::vector<bool> &reached, const Target &target) {
    if (t->isStructOrUnion()) {
        for (const Member &m : t->members())
            classifyInto(m.type, base + m.offset, sse, reached, target);
        return;
    }
    if (t->isArray()) {
        int step = t->pointee()->size(target);
        for (long long i = 0; i < t->length(); i++)
            classifyInto(t->pointee(), base + static_cast<int>(i) * step, sse,
                         reached, target);
        return;
    }

    int from = base / 8;
    int to = (base + t->size(target) - 1) / 8;
    for (int i = from; i <= to && i < static_cast<int>(sse.size()); i++) {
        reached[i] = true;
        if (!t->isFloating()) sse[i] = false;
    }
}

std::vector<bool> classifyEightbytes(const Type *t, const Target &target) {
    int size = t->size(target);
    const std::size_t lanes = static_cast<std::size_t>((size + 7) / 8);
    std::vector<bool> sse(lanes, true);
    std::vector<bool> reached(lanes, false);
    classifyInto(t, 0, sse, reached, target);

    // **A class with no data members takes no register at all.** SysV calls an
    // eightbyte nothing reaches NO_CLASS and clang bears it out; an empty lane
    // list says so. Before this it went in xmm0 and segfaulted on Linux alone.
    bool any = false;
    for (std::size_t i = 0; i < lanes; i++) if (reached[i]) any = true;
    if (!any) return std::vector<bool>();

    for (std::size_t i = 0; i < lanes; i++)
        if (!reached[i]) sse[i] = false;
    return sse;
}

static const char *const kArgRegs[] = { "%rdi", "%rsi", "%rdx", "%rcx", "%r8", "%r9" };
static const char *const kSseRegs[] = { "%xmm0", "%xmm1", "%xmm2", "%xmm3",
                                        "%xmm4", "%xmm5", "%xmm6", "%xmm7" };
static const char *const kPreserved[] = { "%rbx", "%rbp", "%rsp", "%r12", "%r13", "%r14", "%r15" };

// System V AMD64. Each field is set by name; what is left out keeps the default
// in Abi.h, which is the answer this ABI gives - positional false, no shadow
// space, no by-reference aggregates, no homogeneous float rule.
static Abi sysV() {
    Abi a;
    a.intRegs = kArgRegs;               a.intCount = 6;
    a.sseRegs = kSseRegs;               a.sseCount = 8;
    a.structReturnLimit = 16;
    a.variadicSseCountInAl = true;
    a.scratch = "%rdi";                 a.scratch32 = "%edi";
    a.preservedRegs = kPreserved;       a.preservedCount = 7;
    a.elfSymbolAttributes = true;
    return a;
}

static const Abi kSysVAbi = sysV();

const Abi &X86_64LinuxBackend::abi() const { return kSysVAbi; }

static const char *const kLinuxMacros[] = {
    "__x86_64__=1", "__x86_64=1", "__amd64__=1", "__amd64=1",
    "__linux__=1", "__linux=1", "__unix__=1", "__unix=1",
    "__ELF__=1", "__LP64__=1", "_LP64=1", nullptr,
};
const char *const *X86_64LinuxBackend::identityMacros() const { return kLinuxMacros; }

void X86_64Linux::push() {
    if (tempsInSlots()) {
        a_->ins("mov", reg("%rax"), tempSlot(tempDepth_++));
        if (tempDepth_ > tempHigh_) tempHigh_ = tempDepth_;
        return;
    }
    pushArg();
}
void X86_64Linux::pop(const char *into) {
    if (tempsInSlots()) { a_->ins("mov", tempSlot(--tempDepth_), reg(into)); return; }
    a_->ins("pop", reg(into));
    depth_--;
}
void X86_64Linux::pushArg() { a_->ins("push", reg("%rax")); depth_++; }

void X86_64Linux::pushF() {
    if (tempsInSlots()) {
        a_->ins("movsd", reg("%xmm0"), tempSlot(tempDepth_++));
        if (tempDepth_ > tempHigh_) tempHigh_ = tempDepth_;
        return;
    }
    pushFArg();
}
void X86_64Linux::popF(const char *into) {
    if (tempsInSlots()) { a_->ins("movsd", tempSlot(--tempDepth_), reg(into)); return; }
    a_->ins("movsd", mem("%rsp"), reg(into));
    a_->ins("add", immText("8"), reg("%rsp"));
    depth_--;
}
void X86_64Linux::pushFArg() {
    a_->ins("sub", immText("8"), reg("%rsp"));
    a_->ins("movsd", reg("%xmm0"), mem("%rsp"));
    depth_++;
}

void X86_64Linux::pushX87() {
    a_->ins("sub", immText("16"), reg("%rsp"));
    a_->ins("fstpt", mem("%rsp"));
    depth_ += 2;
}
void X86_64Linux::popX87() {
    a_->ins("fldt", mem("%rsp"));
    a_->ins("add", immText("16"), reg("%rsp"));
    depth_ -= 2;
}

Kind X86_64Linux::genKind(const Type *t) const {
    if (t->kind() == Kind::LongDouble && !isX87(t)) return Kind::Double;
    return t->kind();
}

const char *X86_64Linux::acc(const Type *t) const {
    return t->size(target_) == 8 ? "%rax" : "%eax";
}
const char *X86_64Linux::rhs(const Type *t) const {
    return t->size(target_) == 8 ? abi_.scratch : abi_.scratch32;
}

static bool msInRegister(int size) {
    return size == 1 || size == 2 || size == 4 || size == 8;
}

static const char *narrower(const char *reg64, int bytes) {
    struct Row { const char *r64, *r32, *r16, *r8; };
    static const Row rows[] = {
        { "%rax", "%eax",  "%ax",   "%al"   },
        { "%rdx", "%edx",  "%dx",   "%dl"   },
        { "%rcx", "%ecx",  "%cx",   "%cl"   },
        { "%r11", "%r11d", "%r11w", "%r11b" },
    };
    for (const Row &row : rows) {
        if (std::strcmp(reg64, row.r64) != 0) continue;
        return bytes >= 4 ? row.r32 : bytes >= 2 ? row.r16 : row.r8;
    }
    return reg64;
}

// An operand `k` bytes further on: the frame's base is rbp or, realigned, rbx - see frameSlot.
static Op further(Op at, long long k) { at.disp += k; at.hasDisp = true; return at; }

void X86_64Linux::storeTailFromReg(const char *reg64, long long off,
                                   const char *base, int left) {
    const Op at = std::strcmp(base, "%rbp") == 0 ? frameSlot(off) : mem(off, base);
    int done = 0, shifted = 0;
    auto bring = [&](int want) {
        if (want == shifted) return;
        a_->ins("shr", imm((want - shifted) * 8), reg(reg64));
        shifted = want;
    };
    if (left - done >= 4) {
        a_->ins("movl", reg(narrower(reg64, 4)), further(at, done));
        done += 4;
    }
    if (left - done >= 2) {
        bring(done);
        a_->ins("movw", reg(narrower(reg64, 2)), further(at, done));
        done += 2;
    }
    if (left - done >= 1) {
        bring(done);
        a_->ins("movb", reg(narrower(reg64, 1)), further(at, done));
    }
}

void X86_64Linux::copyTailMem(long long from, long long to, int left) {
    const Op src = frameSlot(from), dst = frameSlot(to);
    int done = 0;
    if (left - done >= 4) {
        a_->ins("movl", further(src, done), reg("%eax"));
        a_->ins("movl", reg("%eax"), further(dst, done));
        done += 4;
    }
    if (left - done >= 2) {
        a_->ins("movzwl", further(src, done), reg("%eax"));
        a_->ins("movw", reg("%ax"), further(dst, done));
        done += 2;
    }
    if (left - done >= 1) {
        a_->ins("movzbl", further(src, done), reg("%eax"));
        a_->ins("movb", reg("%al"), further(dst, done));
    }
}

// **Built with no scratch at all, one byte at a time from the top down.** The
// obvious way round needs a second register, a 32-bit write zeroing the upper
// half of its destination; going downwards an 8-bit write leaves the rest alone.
void X86_64Linux::loadTailToReg(const char *reg64, long long off,
                                const char *base, int left) {
    a_->ins("movzbl", mem(off + left - 1, base), reg(narrower(reg64, 4)));
    for (int i = left - 2; i >= 0; i--) {
        a_->ins("shl", imm(8), reg(reg64));
        a_->ins("orb", mem(off + i, base), reg(narrower(reg64, 1)));
    }
}

void X86_64Linux::msAggregateToRax(const Type *t, int slot) {
    int size = t->size(target_);
    if (msInRegister(size)) {
        if (size == 8)      a_->ins("mov", mem("%rax"), reg("%rax"));
        else if (size == 4) a_->ins("movl", mem("%rax"), reg("%eax"));
        else if (size == 2) a_->ins("movzwl", mem("%rax"), reg("%eax"));
        else                a_->ins("movzbl", mem("%rax"), reg("%eax"));
        return;
    }
    msCopyToSlot(t, slot, "%rax");
    a_->ins("lea", local(slot), reg("%rax"));
}

void X86_64Linux::msCopyToSlot(const Type *t, int slot, const char *from) {
    int size = t->size(target_);
    int off = 0;
    while (size - off >= 8) {
        a_->ins("mov", mem(off, from), reg("%r11"));
        a_->ins("mov", reg("%r11"), frameSlot(off - slot));
        off += 8;
    }
    while (size - off >= 4) {
        a_->ins("movl", mem(off, from), reg("%r11d"));
        a_->ins("movl", reg("%r11d"), frameSlot(off - slot));
        off += 4;
    }
    while (size - off >= 2) {
        a_->ins("movzwl", mem(off, from), reg("%r11d"));
        a_->ins("movw", reg("%r11w"), frameSlot(off - slot));
        off += 2;
    }
    while (size - off >= 1) {
        a_->ins("movzbl", mem(off, from), reg("%r11d"));
        a_->ins("movb", reg("%r11b"), frameSlot(off - slot));
        off += 1;
    }
}

void X86_64Linux::unsupported(const char *what) {
    std::fprintf(stderr, "codegen: %s is not supported yet by the %s backend\n",
                 what, target_.name());
    compileFailed();
}

int X86_64Linux::takeSlot(bool sse, int &ints, int &sses) const {
    int taken = sse ? sses : ints;
    if (abi_.positional) { ints++; sses++; }
    else if (sse)        sses++;
    else                 ints++;
    return taken;
}

void X86_64Linux::canonicalise(const Type *t) {
    int sz = t->size(target_);
    bool sign = t->isSigned(target_);
    if (sz == 1) a_->ins(sign ? "movsbq" : "movzbq", reg("%al"), reg("%rax"));
    else if (sz == 2) a_->ins(sign ? "movswq" : "movzwq", reg("%ax"), reg("%rax"));
    else if (sz == 4) { if (sign) a_->ins("movslq", reg("%eax"), reg("%rax")); else a_->ins("mov", reg("%eax"), reg("%eax")); }
}

void X86_64Linux::genAddr(const Expr &e) {
    if (const Var *v = dynamic_cast<const Var *>(&e)) {
        if (v->isLocal()) a_->ins("lea", local(v->offset()), reg("%rax"));
        else if (v->isThreadLocal()) tlsAddress(*v);
        else if (target_.microsoftNames() || definedHere_.count(v->symbol()) != 0)
            a_->ins("lea", rip(v->symbol()), reg("%rax"));
        else {
            // A symbol from another object may be in a shared library, and a PIE cannot reach it by PC32.
            const std::string got = v->symbol() + "@GOTPCREL";
            a_->ins("mov", rip(got), reg("%rax"));
        }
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
        if (m->offset() != 0) a_->ins("add", imm(m->offset()), reg("%rax"));
        return;
    }
    if (const StrLit *s = dynamic_cast<const StrLit *>(&e)) {
        a_->ins("lea", rip(s->label()), reg("%rax"));
        return;
    }
    if (const Call *c = dynamic_cast<const Call *>(&e)) {
        if (c->type()->isStructOrUnion()) { c->accept(*this); return; }
    }
    if (const Conditional *q = dynamic_cast<const Conditional *>(&e)) {
        if (q->type()->isStructOrUnion()) { q->accept(*this); return; }
    }
    // **A constructed temporary is a Comma, and it has an address.**
    if (const Comma *c = dynamic_cast<const Comma *>(&e)) {
        c->left().accept(*this);
        genAddr(c->right());
        return;
    }
    std::fprintf(stderr, "codegen: this has no address\n");
    compileFailed();
}

void X86_64Linux::load(const Type *t) {
    if (t->isArray() || t->isStructOrUnion()) return;

    if (isX87(t))                    { a_->ins("fldt", mem("%rax")); return; }
    if (genKind(t) == Kind::Float)   { a_->ins("movss", mem("%rax"), reg("%xmm0")); return; }
    if (genKind(t) == Kind::Double)  { a_->ins("movsd", mem("%rax"), reg("%xmm0")); return; }

    int sz = t->size(target_);
    bool sign = t->isSigned(target_);
    if (sz == 1)      a_->ins(sign ? "movsbq" : "movzbq", mem("%rax"), reg("%rax"));
    else if (sz == 2) a_->ins(sign ? "movswq" : "movzwq", mem("%rax"), reg("%rax"));
    else if (sz == 4) if (sign) a_->ins("movslq", mem("%rax"), reg("%rax")); else a_->ins("movl", mem("%rax"), reg("%eax"));
    else              a_->ins("movq", mem("%rax"), reg("%rax"));
}

void X86_64Linux::store(const Type *t) {
    const char *at = abi_.scratch;
    if (isX87(t))                   { a_->ins("fstpt", mem(at)); return; }
    if (genKind(t) == Kind::Float)  { a_->ins("movss", reg("%xmm0"), mem(at)); return; }
    if (genKind(t) == Kind::Double) { a_->ins("movsd", reg("%xmm0"), mem(at)); return; }

    switch (t->size(target_)) {
    case 1: a_->ins("movb", reg("%al"), mem(at)); return;
    case 2: a_->ins("movw", reg("%ax"), mem(at)); return;
    case 4: a_->ins("movl", reg("%eax"), mem(at)); return;
    default: a_->ins("movq", reg("%rax"), mem(at)); return;
    }
}

void X86_64Linux::storeAt(const Type *t, int offset) {
    if (isX87(t))                   { a_->ins("fstpt", local(offset)); return; }
    if (genKind(t) == Kind::Float)  { a_->ins("movss", reg("%xmm0"), local(offset)); return; }
    if (genKind(t) == Kind::Double) { a_->ins("movsd", reg("%xmm0"), local(offset)); return; }
    switch (t->size(target_)) {
    case 1: a_->ins("movb", reg("%al"), local(offset)); return;
    case 2: a_->ins("movw", reg("%ax"), local(offset)); return;
    case 4: a_->ins("movl", reg("%eax"), local(offset)); return;
    default: a_->ins("movq", reg("%rax"), local(offset)); return;
    }
}

void X86_64Linux::loadX87Const(long double v) {
    unsigned long long lo = 0;
    unsigned int hi = 0;
    x87Parts(v, &lo, &hi);

    a_->ins("sub", immText("16"), reg("%rsp"));
    a_->ins("movabs", imm(lo), reg("%rax"));
    a_->ins("mov", reg("%rax"), mem("%rsp"));
    a_->ins("movw", imm(hi), mem(8, "%rsp"));
    a_->ins("fldt", mem("%rsp"));
    a_->ins("add", immText("16"), reg("%rsp"));
}

void X86_64Linux::visit(const Num &n) {
    if (!n.type()->isFloating()) {
        a_->ins("mov", imm(n.value()), reg("%rax"));
        return;
    }
    if (isX87(n.type())) { loadX87Const(n.dvalue()); return; }
    if (genKind(n.type()) == Kind::Float) {
        float f = static_cast<float>(n.dvalue());
        unsigned int bits;
        std::memcpy(&bits, &f, 4);
        a_->ins("mov", imm(bits), reg("%eax"));
        a_->ins("movd", reg("%eax"), reg("%xmm0"));
    } else {
        double d = n.dvalue();
        unsigned long long bits;
        std::memcpy(&bits, &d, 8);
        a_->ins("movabs", imm(bits), reg("%rax"));
        a_->ins("movq", reg("%rax"), reg("%xmm0"));
    }
}

void X86_64Linux::visit(const Var &n) {
    genAddr(n);
    load(n.type());
}

// **Measured from clang and cl.** ELF: the thread pointer at %fs:0 plus the object's offset, local-exec,
// for an object defined here with a constant initialiser, else its `_ZTW` wrapper. COFF: cl's walk,
// `_tls_index` into the array at gs:88, after the CRT's `__tls_guard` where the object may want initialising.
void X86_64Linux::tlsAddress(const Var &v) {
    if (!target_.microsoftNames()) {
        if (v.viaWrapper()) { runtimeCall(tlsWrapperName(v.symbol())); return; }
        a_->ins("mov", seg("%fs", 0), reg("%rax"));
        a_->ins("lea", tls(v.symbol(), "%rax"), reg("%rax"));
        return;
    }
    msTlsBlock();
    // The project's masm spells no SECTIONREL operand: the offset is read from its word, into r10.
    const bool spelled = plain_->tlsOperandsSpelled();
    if (v.viaWrapper()) {
        const std::string ready = label("tlsready", nextLabel());
        if (spelled) {
            a_->ins("cmpb", imm(0), tls("__tls_guard", "%rax"));
        } else {
            plain_->tlsOffsetWord("__tls_guard");
            a_->ins("movl", rip("$tlsoff$__tls_guard"), reg("%r10d"));
            a_->ins("add", reg("%rax"), reg("%r10"));
            a_->ins("cmpb", imm(0), mem(0, "%r10"));
        }
        a_->ins("jne", lbl(ready));
        runtimeCall("__dyn_tls_on_demand_init");
        msTlsBlock();
        a_->defLabel(ready);
    }
    if (spelled) {
        a_->ins("lea", tls(v.symbol(), "%rax"), reg("%rax"));
        return;
    }
    plain_->tlsOffsetWord(v.symbol());
    a_->ins("movl", rip("$tlsoff$" + v.symbol()), reg("%r10d"));
    a_->ins("add", reg("%r10"), reg("%rax"));
}

// A call with no argument, wherever in an expression it falls: rsp aligned, and the shadow space below it.
void X86_64Linux::runtimeCall(const std::string &name) {
    const bool atFloor = outgoing_ > 0 && floorDepth_ + depth_ == 0;
    const int shadowSlots = atFloor ? 0 : abi_.shadowBytes / 8;
    const int below = (((depth_ + shadowSlots) % 2 != 0) ? 8 : 0) + shadowSlots * 8;
    if (below > 0) a_->ins("sub", imm(below), reg("%rsp"));
    a_->ins("call", lbl(name));
    if (below > 0) a_->ins("add", imm(below), reg("%rsp"));
}

// Shifted and added rather than cl's `[rdx+rcx*8]`: the walker writes no indexed operand, the
// optimizer's webs rely on that, and fold-index makes the indexed form itself at -O2.
void X86_64Linux::msTlsBlock() {
    a_->ins("movl", rip("_tls_index"), reg("%eax"));
    a_->ins("mov", seg("%gs", 88), reg("%rcx"));
    a_->ins("shl", imm(3), reg("%rax"));
    a_->ins("add", reg("%rcx"), reg("%rax"));
    a_->ins("mov", mem("%rax"), reg("%rax"));
}

void X86_64Linux::visit(const StrLit &n) { genAddr(n); }

void X86_64Linux::visit(const MemberAccess &n) {
    if (n.isBitField()) {
        bitFieldUnitAddr(n);
        bitFieldExtract(n);
        return;
    }
    genAddr(n);
    load(n.type());
}

// From (%rax) to (scratch), which is left as it was; %rax and %rcx are not.
// **Where the levels part, as cl's /Os and /Ot do over a block move**: unrolled is nine bytes of code a word, `rep movsq` about fifteen
// for the whole block and slower to start, so the level that favours space takes it from three words up. rsi and rdi are the caller's on Windows, and pushed round it.
void X86_64Linux::copyBlock(int size) {
    const char *from = "%rax", *to = abi_.scratch;
    const int words = size / 8;
    const bool string = words >= 3 && optimizing() && optimizer_->copiesByString();
    bool save = false;
    int off = 0;
    if (string) {
        for (int i = 0; i < abi_.preservedCount; ++i)
            if (std::strcmp(abi_.preservedRegs[i], "%rsi") == 0) save = true;
        if (save) { a_->ins("push", reg("%rsi")); a_->ins("push", reg("%rdi")); }
        a_->ins("mov", reg(from), reg("%rsi"));
        if (std::strcmp(to, "%rdi") != 0) a_->ins("mov", reg(to), reg("%rdi"));
        a_->ins("movl", imm(words), reg("%ecx"));
        a_->ins("rep movsq");
        // The tail goes from where the string instruction stopped.
        from = "%rsi"; to = "%rdi";
        size -= 8 * words;
    }
    while (size - off >= 8) {
        a_->ins("mov", mem(off, from), reg("%rcx"));
        a_->ins("mov", reg("%rcx"), mem(off, to));
        off += 8;
    }
    while (size - off >= 4) {
        a_->ins("movl", mem(off, from), reg("%ecx"));
        a_->ins("movl", reg("%ecx"), mem(off, to));
        off += 4;
    }
    while (size - off >= 2) {
        a_->ins("movw", mem(off, from), reg("%cx"));
        a_->ins("movw", reg("%cx"), mem(off, to));
        off += 2;
    }
    while (size - off >= 1) {
        a_->ins("movb", mem(off, from), reg("%cl"));
        a_->ins("movb", reg("%cl"), mem(off, to));
        off += 1;
    }
    if (save) { a_->ins("pop", reg("%rdi")); a_->ins("pop", reg("%rsi")); }
    else if (string && std::strcmp(abi_.scratch, "%rdi") == 0) a_->ins("sub", imm(8 * words), reg("%rdi"));
}

void X86_64Linux::bitFieldUnitAddr(const MemberAccess &m) {
    genAddr(m.object());
    if (m.offset() != 0) a_->ins("add", imm(m.offset()), reg("%rax"));
}

void X86_64Linux::bitFieldExtract(const MemberAccess &m) {
    load(m.type());
    int left = 64 - m.bitOffset() - m.width();
    int right = 64 - m.width();
    if (left > 0) a_->ins("shl", imm(left), reg("%rax"));
    a_->ins(m.type()->isSigned(target_) ? "sar" : "shr", imm(right), reg("%rax"));
}

void X86_64Linux::bitFieldInsert(const MemberAccess &m) {
    unsigned long long ones = (m.width() == 64) ? ~0ULL : ((1ULL << m.width()) - 1);
    unsigned long long mask = ones << m.bitOffset();

    a_->ins("mov", reg("%rax"), reg("%rdx"));
    a_->ins("movabs", imm(ones), reg("%rcx"));
    a_->ins("and", reg("%rcx"), reg("%rdx"));
    if (m.bitOffset() != 0) a_->ins("shl", imm(m.bitOffset()), reg("%rdx"));

    a_->ins("push", reg("%rax"));
    a_->ins("mov", reg(abi_.scratch), reg("%rax"));
    load(m.type());
    a_->ins("movabs", imm(~mask), reg("%rcx"));
    a_->ins("and", reg("%rcx"), reg("%rax"));
    a_->ins("or", reg("%rdx"), reg("%rax"));
    store(m.type());
    a_->ins("pop", reg("%rax"));

    int right = 64 - m.width();
    a_->ins("shl", imm(right), reg("%rax"));
    a_->ins(m.type()->isSigned(target_) ? "sar" : "shr", imm(right), reg("%rax"));
}

void X86_64Linux::visit(const Assign &n) {
    const MemberAccess *bf = dynamic_cast<const MemberAccess *>(&n.target());
    if (bf != nullptr && !bf->isBitField()) bf = nullptr;

    n.value().accept(*this);
    bool x87 = isX87(n.type());
    bool inSse = !x87 && n.type()->isFloating();
    if (x87)          pushX87();
    else if (inSse)   pushF();
    else              push();

    if (bf) bitFieldUnitAddr(*bf);
    else    genAddr(n.target());
    a_->ins("mov", reg("%rax"), reg(abi_.scratch));

    if (x87)        popX87();
    else if (inSse) popF("%xmm0");
    else            pop("%rax");

    if (n.type()->isStructOrUnion()) {
        copyBlock(n.type()->size(target_));
        a_->ins("mov", reg(abi_.scratch), reg("%rax"));
        return;
    }
    if (bf) { bitFieldInsert(*bf); return; }

    store(n.type());
    if (!n.type()->isFloating()) canonicalise(n.type());
}

void X86_64Linux::visit(const Postfix &n) {
    genAddr(n.target());
    push();
    load(n.type());

    if (isX87(n.type())) {
        a_->ins("fld", reg("%st(0)"));
        a_->ins("fld1");

        a_->ins(n.increment() ? "faddp" : "fsubrp", reg("%st"), reg("%st(1)"));
        pop(abi_.scratch);
        store(n.type());
        return;
    }

    if (n.type()->isFloating()) {
        pushF();
        bool single = genKind(n.type()) == Kind::Float;
        if (single) {
            float one = 1.0f;
            unsigned int bits;
            std::memcpy(&bits, &one, sizeof bits);
            a_->ins("mov", imm(bits), reg("%eax"));
            a_->ins("movd", reg("%eax"), reg("%xmm1"));
            a_->ins(n.increment() ? "addss" : "subss", reg("%xmm1"), reg("%xmm0"));
        } else {
            double one = 1.0;
            unsigned long long bits;
            std::memcpy(&bits, &one, sizeof bits);
            a_->ins("movabs", imm(bits), reg("%rax"));
            a_->ins("movq", reg("%rax"), reg("%xmm1"));
            a_->ins(n.increment() ? "addsd" : "subsd", reg("%xmm1"), reg("%xmm0"));
        }
        popF("%xmm1");
        pop(abi_.scratch);
        store(n.type());
        a_->ins("movapd", reg("%xmm1"), reg("%xmm0"));
        return;
    }

    push();
    a_->ins(n.increment() ? "add" : "sub", imm(n.step()), reg("%rax"));
    pop("%rdx");
    pop(abi_.scratch);
    store(n.type());
    a_->ins("mov", reg("%rdx"), reg("%rax"));
}

void X86_64Linux::visit(const Unary &n) {
    if (n.op() == '&') { genAddr(n.operand()); return; }
    if (n.op() == '*') {
        if (readChosen(n)) return;
        n.operand().accept(*this);
        load(n.type());
        return;
    }

    n.operand().accept(*this);
    if (n.op() == '-' && isX87(n.type())) {
        a_->ins("fchs");
        return;
    }
    if (n.op() == '!' && isX87(n.operand().type())) {
        a_->ins("fldz");
        a_->ins("fucomip", reg("%st(1)"), reg("%st"));
        a_->ins("fstp", reg("%st(0)"));
        a_->ins("sete", reg("%al"));
        a_->ins("setnp", reg("%cl"));
        a_->ins("and", reg("%cl"), reg("%al"));
        a_->ins("movzbq", reg("%al"), reg("%rax"));
        return;
    }
    if (n.op() == '-' && n.type()->isFloating()) {

        if (genKind(n.type()) == Kind::Double) {
            a_->ins("movabs", imm(0x8000000000000000ULL), reg("%rax"));
            a_->ins("movq", reg("%rax"), reg("%xmm1"));
            a_->ins("xorpd", reg("%xmm1"), reg("%xmm0"));
        } else {
            a_->ins("mov", imm(0x80000000U), reg("%eax"));
            a_->ins("movd", reg("%eax"), reg("%xmm1"));
            a_->ins("xorps", reg("%xmm1"), reg("%xmm0"));
        }
    } else if (n.op() == '-') {
        a_->ins("neg", reg(acc(n.type())));
        canonicalise(n.type());
    } else if (n.op() == '!' && n.operand().type()->isFloating()) {
        bool isDouble = genKind(n.operand().type()) == Kind::Double;
        a_->ins("pxor", reg("%xmm1"), reg("%xmm1"));
        a_->ins(isDouble ? "ucomisd" : "ucomiss", reg("%xmm1"), reg("%xmm0"));

        a_->ins("sete", reg("%al"));
        a_->ins("setnp", reg("%cl"));
        a_->ins("and", reg("%cl"), reg("%al"));
        a_->ins("movzbq", reg("%al"), reg("%rax"));
    } else if (n.op() == '!') {
        a_->ins("cmp", immText("0"), reg("%rax"));
        a_->ins("sete", reg("%al"));
        a_->ins("movzbq", reg("%al"), reg("%rax"));
    }
}

void X86_64Linux::x87ToInt(const Type *to) {
    a_->ins("sub", immText("16"), reg("%rsp"));
    a_->ins("fnstcw", mem(12, "%rsp"));
    a_->ins("movzwl", mem(12, "%rsp"), reg("%eax"));
    a_->ins("or", immText("0x0c00"), reg("%eax"));
    a_->ins("mov", reg("%ax"), mem(10, "%rsp"));
    a_->ins("fldcw", mem(10, "%rsp"));
    a_->ins("fistpq", mem("%rsp"));
    a_->ins("fldcw", mem(12, "%rsp"));
    a_->ins("mov", mem("%rsp"), reg("%rax"));
    a_->ins("add", immText("16"), reg("%rsp"));
    canonicalise(to);
}

void X86_64Linux::intToX87(const Type *from) {
    bool wideUnsigned = from->size(target_) == 8 && !from->isSigned(target_);
    a_->ins("sub", immText("16"), reg("%rsp"));
    a_->ins("mov", reg("%rax"), mem("%rsp"));
    a_->ins("fildq", mem("%rsp"));
    if (wideUnsigned) {
        int id = nextLabel();

        a_->ins("cmp", immText("0"), reg("%rax"));
        a_->ins("jns", lbl(label("nofix", id)));
        a_->ins("movabs", imm(0x8000000000000000ULL), reg("%rax"));
        a_->ins("mov", reg("%rax"), mem("%rsp"));
        a_->ins("movw", imm((16383 + 64)), mem(8, "%rsp"));
        a_->ins("fldt", mem("%rsp"));
        a_->ins("faddp", reg("%st"), reg("%st(1)"));
        a_->defLabel(label("nofix", id));
    }
    a_->ins("add", immText("16"), reg("%rsp"));
}

void X86_64Linux::genConversion(const Type *from, const Type *to) {
    if (to->isVoid()) {

        if (isX87(from)) a_->ins("fstp", reg("%st(0)"));
        return;
    }

    bool fromF = from->isFloating(), toF = to->isFloating();

    if (!fromF && !toF) { canonicalise(to); return; }

    if (isX87(to) && !isX87(from)) {
        if (!fromF) { intToX87(from); return; }
        a_->ins("sub", immText("16"), reg("%rsp"));
        if (genKind(from) == Kind::Float) {
            a_->ins("movss", reg("%xmm0"), mem("%rsp"));
            a_->ins("flds", mem("%rsp"));
        } else {
            a_->ins("movsd", reg("%xmm0"), mem("%rsp"));
            a_->ins("fldl", mem("%rsp"));
        }
        a_->ins("add", immText("16"), reg("%rsp"));
        return;
    }
    if (isX87(from) && !isX87(to)) {
        if (!toF) { x87ToInt(to); return; }
        a_->ins("sub", immText("16"), reg("%rsp"));
        if (genKind(to) == Kind::Float) {
            a_->ins("fstps", mem("%rsp"));
            a_->ins("movss", mem("%rsp"), reg("%xmm0"));
        } else {
            a_->ins("fstpl", mem("%rsp"));
            a_->ins("movsd", mem("%rsp"), reg("%xmm0"));
        }
        a_->ins("add", immText("16"), reg("%rsp"));
        return;
    }
    if (isX87(from) && isX87(to)) return;

    if (fromF && toF) {
        if (genKind(from) == genKind(to)) return;
        if (genKind(to) == Kind::Double) a_->ins("cvtss2sd", reg("%xmm0"), reg("%xmm0"));
        else                             a_->ins("cvtsd2ss", reg("%xmm0"), reg("%xmm0"));
        return;
    }

    if (!fromF && toF) {
        const char *op = genKind(to) == Kind::Double ? "cvtsi2sdq" : "cvtsi2ssq";

        if (from->size(target_) == 8 && !from->isSigned(target_)) {
            int id = nextLabel();
            a_->ins("cmp", imm(0), reg("%rax"));
            a_->ins("jns", lbl(label("uns", id)));
            a_->ins("mov", reg("%rax"), reg("%rdx"));
            a_->ins("shr", imm(1), reg("%rdx"));
            a_->ins("and", imm(1), reg("%eax"));
            a_->ins("or", reg("%rax"), reg("%rdx"));
            a_->ins(op, reg("%rdx"), reg("%xmm0"));
            a_->ins(genKind(to) == Kind::Double ? "addsd" : "addss",
                    reg("%xmm0"), reg("%xmm0"));
            a_->ins("jmp", lbl(label("unsend", id)));
            a_->defLabel(label("uns", id));
            a_->ins(op, reg("%rax"), reg("%xmm0"));
            a_->defLabel(label("unsend", id));
            return;
        }
        a_->ins(op, reg("%rax"), reg("%xmm0"));
        return;
    }

    const char *op = genKind(from) == Kind::Double ? "cvttsd2si" : "cvttss2si";

    // **`cvttsd2si` is a *signed* conversion, and there is no unsigned one.** A
    // `double` at or above 2^63 returns the integer indefinite value, so subtract
    // 2^63 first, convert what is left and put the bit back. arm64 has `fcvtzu`.
    if (to->size(target_) == 8 && !to->isSigned(target_)) {
        const bool dbl = genKind(from) == Kind::Double;
        const int id = nextLabel();
        if (dbl) {
            a_->ins("movabs", imm(0x43E0000000000000ULL), reg("%rdx"));
            a_->ins("movq", reg("%rdx"), reg("%xmm1"));       // 2^63 as double
        } else {
            a_->ins("mov", imm(0x5F000000ULL), reg("%edx"));
            a_->ins("movd", reg("%edx"), reg("%xmm1"));       // 2^63 as float
        }
        a_->ins(dbl ? "ucomisd" : "ucomiss", reg("%xmm1"), reg("%xmm0"));
        a_->ins("jae", lbl(label("u64big", id)));
        a_->ins(op, reg("%xmm0"), reg("%rax"));
        a_->ins("jmp", lbl(label("u64end", id)));
        a_->defLabel(label("u64big", id));
        a_->ins(dbl ? "subsd" : "subss", reg("%xmm1"), reg("%xmm0"));
        a_->ins(op, reg("%xmm0"), reg("%rax"));
        a_->ins("movabs", imm(0x8000000000000000ULL), reg("%rdx"));
        a_->ins("xor", reg("%rdx"), reg("%rax"));
        a_->defLabel(label("u64end", id));
        return;
    }

    a_->ins(op, reg("%xmm0"), reg("%rax"));
    canonicalise(to);
}

void X86_64Linux::visit(const Cast &n) {
    n.value().accept(*this);
    genConversion(n.value().type(), n.type());
}

void X86_64Linux::genX87Binary(const Binary &n) {
    n.lhs().accept(*this);
    pushX87();
    n.rhs().accept(*this);
    a_->ins("fldt", mem("%rsp"));
    a_->ins("add", immText("16"), reg("%rsp"));
    depth_ -= 2;

    switch (n.op()) {
    case BinOp::Add: a_->ins("faddp", reg("%st"), reg("%st(1)")); return;
    case BinOp::Sub: a_->ins("fsubp", reg("%st"), reg("%st(1)")); return;
    case BinOp::Mul: a_->ins("fmulp", reg("%st"), reg("%st(1)")); return;
    case BinOp::Div: a_->ins("fdivp", reg("%st"), reg("%st(1)")); return;
    default: break;
    }

    const char *set = nullptr;
    bool swapped = false;
    switch (n.op()) {
    case BinOp::Eq: case BinOp::Ne: break;
    case BinOp::Lt: set = "seta";  swapped = true; break;
    case BinOp::Le: set = "setae"; swapped = true; break;
    case BinOp::Gt: set = "seta";  break;
    case BinOp::Ge: set = "setae"; break;
    default:
        std::fprintf(stderr, "codegen: that operator has no floating form\n");
        compileFailed();
    }

    if (swapped) a_->ins("fxch", reg("%st(1)"));
    a_->ins("fucomip", reg("%st(1)"), reg("%st"));
    a_->ins("fstp", reg("%st(0)"));

    if (n.op() == BinOp::Eq) {
        a_->ins("sete", reg("%al"));
        a_->ins("setnp", reg("%cl"));
        a_->ins("and", reg("%cl"), reg("%al"));
    } else if (n.op() == BinOp::Ne) {
        a_->ins("setne", reg("%al"));
        a_->ins("setp", reg("%cl"));
        a_->ins("or", reg("%cl"), reg("%al"));
    } else {
        a_->ins(set, reg("%al"));
    }
    a_->ins("movzbq", reg("%al"), reg("%rax"));
}

void X86_64Linux::genFloatBinary(const Binary &n) {
    const Type *t = n.lhs().type();
    if (isX87(t)) { genX87Binary(n); return; }
    bool isDouble = genKind(t) == Kind::Double;
    const char *sfx = isDouble ? "sd" : "ss";

    n.rhs().accept(*this);
    pushF();
    n.lhs().accept(*this);
    popF("%xmm1");

    switch (n.op()) {
    case BinOp::Add: a_->ins(std::string("add") + sfx, reg("%xmm1"), reg("%xmm0")); return;
    case BinOp::Sub: a_->ins(std::string("sub") + sfx, reg("%xmm1"), reg("%xmm0")); return;
    case BinOp::Mul: a_->ins(std::string("mul") + sfx, reg("%xmm1"), reg("%xmm0")); return;
    case BinOp::Div: a_->ins(std::string("div") + sfx, reg("%xmm1"), reg("%xmm0")); return;
    default: break;
    }

    const char *set = nullptr;
    bool swapped = false;
    switch (n.op()) {
    case BinOp::Eq: case BinOp::Ne: break;
    case BinOp::Lt: set = "seta";  swapped = true; break;
    case BinOp::Le: set = "setae"; swapped = true; break;
    case BinOp::Gt: set = "seta";  break;
    case BinOp::Ge: set = "setae"; break;
    default:
        std::fprintf(stderr, "codegen: that operator has no floating form\n");
        compileFailed();
    }

    if (swapped) a_->ins(std::string("ucomi") + sfx, reg("%xmm0"), reg("%xmm1"));
    else         a_->ins(std::string("ucomi") + sfx, reg("%xmm1"), reg("%xmm0"));

    if (n.op() == BinOp::Eq) {
        a_->ins("sete", reg("%al"));
        a_->ins("setnp", reg("%cl"));
        a_->ins("and", reg("%cl"), reg("%al"));
    } else if (n.op() == BinOp::Ne) {
        a_->ins("setne", reg("%al"));
        a_->ins("setp", reg("%cl"));
        a_->ins("or", reg("%cl"), reg("%al"));
    } else {
        a_->ins(set, reg("%al"));
    }
    a_->ins("movzbq", reg("%al"), reg("%rax"));
}

// The names GCC treats as returning twice (special_function_p), with one or two underscores in front or none, and
// the UCRT's _setjmpex; a call by pointer is not known for one. The idioms C90 7.6.2.1 allows put the call, or an
// assignment of it, straight under the comparison, so those two shapes and a cast of either are looked through.
static bool returnsTwiceName(const std::string &name) {
    std::size_t at = 0;
    while (at < 2 && at < name.size() && name[at] == '_') at++;
    static const char *const kNames[] = { "setjmp", "setjmpex", "sigsetjmp", "savectx", "vfork", "getcontext" };
    for (const char *k : kNames)
        if (name.compare(at, std::string::npos, k) == 0) return true;
    return false;
}

static bool returnsTwice(const Expr &e) {
    if (const Call *c = dynamic_cast<const Call *>(&e)) return c->callee() == nullptr && returnsTwiceName(c->name());
    if (const Assign *a = dynamic_cast<const Assign *>(&e)) return returnsTwice(a->value());
    if (const Cast *c = dynamic_cast<const Cast *>(&e)) return returnsTwice(c->value());
    return false;
}

void X86_64Linux::visit(const Binary &n) {
    if (n.op() == BinOp::LAnd || n.op() == BinOp::LOr) {
        int id = nextLabel();
        bool isAnd = n.op() == BinOp::LAnd;
        const char *shortJump = isAnd ? "je" : "jne";

        genTruth(n.lhs());
        a_->ins("cmp", immText("0"), reg("%rax"));
        a_->ins(shortJump, lbl(label("sc", id)));
        genTruth(n.rhs());
        a_->ins("cmp", immText("0"), reg("%rax"));
        a_->ins(shortJump, lbl(label("sc", id)));
        a_->ins("mov", imm((isAnd ? 1 : 0)), reg("%rax"));
        a_->ins("jmp", lbl(label("scend", id)));
        a_->defLabel(label("sc", id));
        a_->ins("mov", imm((isAnd ? 0 : 1)), reg("%rax"));
        a_->defLabel(label("scend", id));
        // Named by these jumps and nothing else, so droppable once threaded past.
        if (optimizing()) { optimizer_->jumpOnly(label("sc", id)); optimizer_->jumpOnly(label("scend", id)); }
        return;
    }

    if (n.lhs().type()->isFloating()) { genFloatBinary(n); return; }

    if (optimizing() && (n.op() == BinOp::Shl || n.op() == BinOp::Shr)) {
        const Expr *by = &n.rhs();
        while (const Cast *c = dynamic_cast<const Cast *>(by)) by = &c->value();
        const Num *count = dynamic_cast<const Num *>(by);
        const Type *t = n.lhs().type();
        if (count != nullptr && !by->type()->isFloating() && count->value() >= 0 && count->value() < 8 * t->size(target_)) {
            n.lhs().accept(*this);
            if (count->value() != 0)
                a_->ins(n.op() == BinOp::Shl ? "shl" : t->isSigned(target_) ? "sar" : "shr", imm(count->value()), reg(acc(t)));
            canonicalise(n.type());
            return;
        }
    }

    // **A function that returns twice is called with nothing parked** (c90's rule, its X86_64Linux.cpp). The right
    // operand is evaluated first and parked while the left is worked out; in `if ((r = setjmp(jb)) == 0)` the parked
    // 0 sat below rsp through setjmp's first return, was written over by the calls made since, and longjmp's second
    // return compared against rubbish - a C++ program longjmping out of a signal handler went round for ever where the
    // same C did not. The operand that calls setjmp is evaluated first, then the other, into the same registers.
    if (returnsTwice(n.lhs())) {
        n.lhs().accept(*this);
        push();
        n.rhs().accept(*this);
        a_->ins("mov", reg("%rax"), reg(abi_.scratch));
        pop("%rax");
    } else {
        n.rhs().accept(*this);
        push();
        n.lhs().accept(*this);
        pop(abi_.scratch);
    }

    const Type *t = n.lhs().type();
    const char *a = acc(t);
    const char *d = rhs(t);
    bool sign = t->isSigned(target_);
    bool wide = t->size(target_) == 8;

    switch (n.op()) {
    case BinOp::Add: a_->ins("add", reg(d), reg(a)); canonicalise(n.type()); return;
    case BinOp::Sub: a_->ins("sub", reg(d), reg(a)); canonicalise(n.type()); return;
    case BinOp::Mul: a_->ins("imul", reg(d), reg(a)); canonicalise(n.type()); return;
    case BinOp::BitAnd: a_->ins("and", reg(d), reg(a)); canonicalise(n.type()); return;
    case BinOp::BitOr:  a_->ins("or", reg(d), reg(a)); canonicalise(n.type()); return;
    case BinOp::BitXor: a_->ins("xor", reg(d), reg(a)); canonicalise(n.type()); return;

    case BinOp::Div:
    case BinOp::Mod:
        if (sign) { if (wide) a_->ins("cqo"); else a_->ins("cdq"); }
        else      a_->ins("xor", reg("%edx"), reg("%edx"));
        a_->ins(sign ? "idiv" : "div", reg(d));
        if (n.op() == BinOp::Mod) { if (wide) a_->ins("mov", reg("%rdx"), reg("%rax")); else a_->ins("mov", reg("%edx"), reg("%eax")); }
        canonicalise(n.type());
        return;

    case BinOp::Shl:
    case BinOp::Shr:
        a_->ins("mov", reg(abi_.scratch), reg("%rcx"));
        if (n.op() == BinOp::Shl) a_->ins("shl", reg("%cl"), reg(a));
        else                      a_->ins(sign ? "sar" : "shr", reg("%cl"), reg(a));
        canonicalise(n.type());
        return;

    default:
        break;
    }

    const char *set = nullptr;
    switch (n.op()) {
    case BinOp::Eq: set = "sete";  break;
    case BinOp::Ne: set = "setne"; break;
    case BinOp::Lt: set = sign ? "setl"  : "setb"; break;
    case BinOp::Le: set = sign ? "setle" : "setbe"; break;
    case BinOp::Gt: set = sign ? "setg"  : "seta"; break;
    case BinOp::Ge: set = sign ? "setge" : "setae"; break;
    default:
        std::fprintf(stderr, "codegen: unhandled binary operator\n");
        compileFailed();
    }
    a_->ins("cmp", reg(d), reg(a));
    a_->ins(set, reg("%al"));
    a_->ins("movzbq", reg("%al"), reg("%rax"));
}

// **One walk of the parameter list, for the caller and the callee alike.** Both
// used to make this decision by hand, in two loops that had to stay in step; the
// hidden-return-pointer bug A-01 was them agreeing wrongly on both sides at once.
X86_64Linux::Placement X86_64Linux::placeArguments(
        const std::vector<const Type *> &types, bool hasThis, bool sret) const {
    // Microsoft puts `this` before the hidden pointer and Itanium puts the
    // pointer before everything - so who has claimed a register by the time the
    // first written argument is placed is the whole of the difference.
    const bool msThisFirst = sret && abi_.positional && hasThis;
    int ints = (sret && !msThisFirst) ? 1 : 0;
    int sses = (sret && abi_.positional && !msThisFirst) ? 1 : 0;
    int words = 0;

    Placement out;
    out.args.reserve(types.size());
    for (std::size_t i = 0; i < types.size(); i++) {
        // The pointer takes the slot after `this`, so everything from the second
        // argument on starts one further along.
        if (msThisFirst && i == 1) { ints++; sses++; }
        const Type *t = types[i];
        ArgPlace p;

        if (abi_.aggregatesByReference && t->isStructOrUnion()) {
            p.inMemory = ints + 1 > abi_.intCount;
            if (p.inMemory) {
                p.stackOffset = words * 8;
                p.stackWords = 1;
                words += 1;
            } else {
                p.lanes.push_back(false);
                p.regs.push_back(takeSlot(false, ints, sses));
            }
            out.args.push_back(p);
            continue;
        }

        bool memory = isX87(t) || containsX87(t, target_) ||
                      (t->isStructOrUnion() &&
                       t->size(target_) > abi_.structReturnLimit);
        if (!memory) {
            if (t->isStructOrUnion()) p.lanes = classifyEightbytes(t, target_);
            else                      p.lanes.push_back(t->isFloating());
            int wantInt = 0, wantSse = 0;
            for (bool sse : p.lanes) { if (sse) wantSse++; else wantInt++; }
            memory = ints + wantInt > abi_.intCount ||
                     sses + wantSse > abi_.sseCount;
        }

        if (memory) {
            p.lanes.clear();
            p.inMemory = true;
            int size = (t->isStructOrUnion() || isX87(t)) ? t->size(target_) : 8;
            // An argument aligned to 16 starts on an even word, which the caller
            // buys with a pad underneath and the callee reads as an aligned
            // offset - the same rule, said from the two ends.
            if (t->align(target_) >= 16 && words % 2 != 0) {
                p.padBelow = true;
                words += 1;
            }
            p.stackOffset = words * 8;
            p.stackWords = (size + 7) / 8;
            words += p.stackWords;
        } else {
            for (bool sse : p.lanes) p.regs.push_back(takeSlot(sse, ints, sses));
        }
        out.args.push_back(p);
    }
    // With `this` alone the loop never reached the pointer's slot; it is still taken.
    if (msThisFirst && types.size() < 2) { ints++; sses++; }
    out.intsUsed = ints;
    out.ssesUsed = sses;
    out.stackWords = words;
    return out;
}

// The Microsoft size test serves free functions only: a class returned from a
// member function travels through the hidden pointer whatever its size, so
// `hasThis` decides first. The parser chose the same giving the sret slot.
bool X86_64Linux::returnsThroughPointer(const Call &n) const {
    const bool byRef = abi_.aggregatesByReference;
    return n.type()->isStructOrUnion() &&
           (n.type()->nonTrivialCopy() || n.type()->hasDestructor() ||
            containsX87(n.type(), target_) ||
            (byRef ? (n.hasThis() ||
                      !msInRegister(n.type()->size(target_)))
                   : n.type()->size(target_) > abi_.structReturnLimit));
}

X86_64Linux::Placement X86_64Linux::placeCall(const Call &n) const {
    std::vector<const Type *> types;
    types.reserve(n.args().size());
    for (const ExprPtr &arg : n.args()) types.push_back(arg->type());
    return placeArguments(types, n.hasThis(), returnsThroughPointer(n));
}

// **`_alloca(n)`, lowered where it stands** (docs\Runtime_Design.md 9.4). The frame is addressed from rbp and
// the epilogue takes rsp back from rbp, so the function's own slots do not move; what is addressed from rsp is the
// outgoing area at the floor - the shadow space and the stack arguments a call stores there, its size fixed before
// the body is walked - and the words this function has pushed below it, the values of an expression in progress
// and the arguments of a call being built. rsp moves down by n rounded to 16 (so the call alignment holds), the
// pushed words are copied down with it, and the block is the n bytes above them and a fresh outgoing area: its top
// is where the old outgoing area ended, which nothing reads once rsp has left it. Windows probes the pages first
// through __chkstk, as a frame of a page does (rax the size; only r10, r11 and the flags change), asked for a page
// more than the block: grt's and the UCRT's touch a page at a time and stop short of a last part-page, which a frame
// leaves to its next call's push but a run of small blocks nothing touches would not - the next call could then land
// past the guard page. So the lowest page touched is below the new rsp, as a frame's next push would be.
void X86_64Linux::genAlloca(const Call &n) {
    if (inFunclet_) unsupported("_alloca in a catch block or a cleanup");
    n.args()[0]->accept(*this);
    a_->ins("add", imm(15), reg("%rax"));
    a_->ins("and", imm(-16), reg("%rax"));
    if (target_.microsoftNames()) {
        a_->ins("add", imm(4096), reg("%rax"));
        if (optimizing()) optimizer_->callArguments(opt::bit(opt::RAX));
        a_->ins("call", lbl("__chkstk"));
        a_->ins("sub", imm(4096), reg("%rax"));
    }
    const int pushed = 8 * (floorDepth_ + depth_);
    if (pushed > 0) a_->ins("mov", reg("%rsp"), reg("%rcx"));
    a_->ins("sub", reg("%rax"), reg("%rsp"));
    for (int k = 0; k < pushed; k += 8) {
        a_->ins("mov", mem(k, "%rcx"), reg("%rdx"));
        a_->ins("mov", reg("%rdx"), mem(k, "%rsp"));
    }
    a_->ins("lea", mem(pushed + outgoing_, "%rsp"), reg("%rax"));
}

// **fabs is one `andpd`, sqrt one `sqrtsd`**, as gcc and cl write them: fabs clears the sign bit, which is all
// the library's does. sqrt keeps C's EDOM - only a NaN result, an argument below zero or a NaN, goes to the
// library's sqrt, which sets errno and answers the same NaN (Vincenty.c, 2026-12-20).
bool X86_64Linux::mathInPlace(const Call &n) {
    if (!optimizing() || n.callee() != nullptr || n.args().size() != 1) return false;
    const bool isFabs = n.symbol() == "fabs", isSqrt = n.symbol() == "sqrt";
    const bool isAbs = n.symbol() == "abs" || n.symbol() == "labs";
    if ((!isFabs && !isSqrt && !isAbs) || bodies_.count(n.symbol()) != 0) return false;
    const Type *a = n.args()[0]->type();
    // **abs and labs are four instructions, no branch**: the sign spread over a register, xored in and taken off.
    if (isAbs) {
        const int size = a->size(target_);
        if (!a->isInteger() || !a->isSigned(target_) || (size != 4 && size != 8) || n.type()->size(target_) != size)
            return false;
        n.args()[0]->accept(*this);
        const char *v = size == 8 ? "%rax" : "%eax", *s = size == 8 ? "%rcx" : "%ecx";
        a_->ins("mov", reg(v), reg(s));
        a_->ins("sar", imm(size * 8 - 1), reg(s));
        a_->ins("xor", reg(s), reg(v));
        a_->ins("sub", reg(s), reg(v));
        canonicalise(n.type());
        return true;
    }
    if (isX87(a) || isX87(n.type()) || genKind(a) != Kind::Double || genKind(n.type()) != Kind::Double)
        return false;
    n.args()[0]->accept(*this);
    if (isFabs) {
        a_->ins("movabs", imm(0x7fffffffffffffffLL), reg("%rax"));
        a_->ins("movq", reg("%rax"), reg("%xmm1"));
        a_->ins("andpd", reg("%xmm1"), reg("%xmm0"));
        return true;
    }
    const std::string done = label("sqrt", nextLabel());
    a_->ins("sqrtsd", reg("%xmm0"), reg("%xmm1"));
    a_->ins("ucomisd", reg("%xmm1"), reg("%xmm1"));
    a_->ins("jnp", lbl(done));
    // The call as visit(Call) places one with no stack argument: at the floor the outgoing area serves.
    const bool atFloor = outgoing_ > 0 && floorDepth_ + depth_ == 0;
    const int shadowSlots = atFloor ? 0 : abi_.shadowBytes / 8;
    const int below = (((depth_ + shadowSlots) % 2 != 0) ? 8 : 0) + shadowSlots * 8;
    if (below > 0) a_->ins("sub", imm(below), reg("%rsp"));
    a_->ins("mov", imm(0), reg("%rax"));
    optimizer_->callArguments(opt::bit(opt::parseReg("%xmm0").id));
    a_->ins("call", lbl(n.symbol()));
    if (below > 0) a_->ins("add", imm(below), reg("%rsp"));
    a_->ins("movapd", reg("%xmm0"), reg("%xmm1"));
    a_->defLabel(done);
    a_->ins("movapd", reg("%xmm1"), reg("%xmm0"));
    return true;
}

void X86_64Linux::visit(const Call &n) {
    if (n.isAlloca()) { genAlloca(n); return; }
    if (mathInPlace(n)) return;
    bool byRef = abi_.aggregatesByReference;
    bool sret = returnsThroughPointer(n);
    const bool msThisFirst = sret && abi_.positional && n.hasThis();

    const Placement plan = placeCall(n);
    const std::vector<ArgPlace> &place = plan.args;
    const int sses = plan.ssesUsed;
    const int stackSlots = plan.stackWords;

    // **At the floor, the call needs nothing of its own**: the prologue's outgoing area is at rsp and rsp is aligned, and a stack argument is stored into it where the callee will read it.
    // That last holds only if nothing evaluated after the store makes a call there that writes the same words - the arguments are evaluated from the last stack one down, then the callee, then the register ones, so only the first of those may.
    // Anywhere else - a value pushed above, a funclet's 32 bytes, a later argument that may call - it allocates as it always has.
    bool atFloor = outgoing_ > 0 && floorDepth_ + depth_ == 0;
    if (atFloor && stackSlots > 0) {
        atFloor = !inFunclet_ && outgoing_ >= abi_.shadowBytes + 8 * stackSlots;
        bool first = true;
        for (std::size_t i = n.args().size(); atFloor && i-- > 0; ) {
            if (!place[i].inMemory) continue;
            if (!first && mayWriteArea(*n.args()[i])) atFloor = false;
            first = false;
        }
        if (atFloor && n.callee() != nullptr && mayWriteArea(*n.callee())) atFloor = false;
        for (std::size_t i = 0; atFloor && i < n.args().size(); i++)
            if (!place[i].inMemory && mayWriteArea(*n.args()[i])) atFloor = false;
    }
    int shadowSlots = atFloor ? 0 : abi_.shadowBytes / 8;
    const int pushedSlots = atFloor ? 0 : stackSlots;

    int padSlots = ((depth_ + pushedSlots + shadowSlots) % 2 != 0) ? 1 : 0;
    if (padSlots) { a_->ins("sub", immText("8"), reg("%rsp")); depth_++; }

    for (std::size_t i = n.args().size(); i-- > 0; ) {
        if (!place[i].inMemory) continue;
        const Type *t = n.args()[i]->type();
        n.args()[i]->accept(*this);
        if (atFloor) {
            // Only a word reaches here: an aggregate travels by reference on
            // the one ABI with an outgoing area, and there is no x87 value.
            const Op at = mem(abi_.shadowBytes + place[i].stackOffset, "%rsp");
            if (byRef && t->isStructOrUnion()) msAggregateToRax(t, n.argSlot(i));
            if (!t->isStructOrUnion() && t->isFloating()) a_->ins("movsd", reg("%xmm0"), at);
            else a_->ins("mov", reg("%rax"), at);
            continue;
        }
        if (byRef && t->isStructOrUnion()) {
            msAggregateToRax(t, n.argSlot(i));
            pushArg();
            if (place[i].padBelow) { a_->ins("sub", immText("8"), reg("%rsp")); depth_++; }
            continue;
        }
        if (!t->isStructOrUnion()) {
            if (isX87(t))             pushX87();
            else if (t->isFloating()) pushFArg();
            else                      pushArg();
            if (place[i].padBelow) { a_->ins("sub", immText("8"), reg("%rsp")); depth_++; }
            continue;
        }
        int size = t->size(target_);
        int slots = (size + 7) / 8;
        a_->ins("mov", reg("%rax"), reg("%rcx"));
        for (int k = slots; k-- > 0; ) {
            int off = k * 8;
            int left = size - off;
            if (left >= 8) {
                a_->ins("mov", mem(off, "%rcx"), reg("%rax"));
                pushArg();
                continue;
            }
            // **A partial lane is pushed as a zeroed word and then filled.** %rcx
            // holds the source and the loop still needs it, and reading eight
            // bytes would read past the object; the live bytes need neither.
            a_->ins("push", immText("0"));
            depth_++;
            int done = 0;
            if (left - done >= 4) {
                a_->ins("movl", mem(off + done, "%rcx"), reg("%eax"));
                a_->ins("movl", reg("%eax"), mem(done, "%rsp"));
                done += 4;
            }
            if (left - done >= 2) {
                a_->ins("movzwl", mem(off + done, "%rcx"), reg("%eax"));
                a_->ins("movw", reg("%ax"), mem(done, "%rsp"));
                done += 2;
            }
            if (left - done >= 1) {
                a_->ins("movzbl", mem(off + done, "%rcx"), reg("%eax"));
                a_->ins("movb", reg("%al"), mem(done, "%rsp"));
            }
        }
        if (place[i].padBelow) { a_->ins("sub", immText("8"), reg("%rsp")); depth_++; }
    }

    if (n.callee() != nullptr) {
        n.callee()->accept(*this);
        push();
    }

    for (const ExprPtr &arg : n.args()) {
        if (place[static_cast<std::size_t>(&arg - &n.args()[0])].inMemory) continue;
        arg->accept(*this);
        if (arg->type()->isFloating()) pushF(); else push();
    }
    for (std::size_t i = n.args().size(); i-- > 0; ) {
        if (place[i].inMemory) continue;
        const Type *t = n.args()[i]->type();
        if (!t->isStructOrUnion()) {
            if (place[i].lanes[0]) {

                if (abi_.positional && n.isVariadic() &&
                    static_cast<int>(i) >= n.namedArgs())
                    a_->ins("mov", tempsInSlots() ? tempSlot(tempDepth_ - 1) : mem("%rsp"),
                            reg(abi_.intRegs[place[i].regs[0]]));
                popF(abi_.sseRegs[place[i].regs[0]]);
            } else {
                pop(abi_.intRegs[place[i].regs[0]]);
            }
            continue;
        }
        pop("%rax");
        if (byRef) {
            msAggregateToRax(t, n.argSlot(i));
            a_->ins("mov", reg("%rax"), reg(abi_.intRegs[place[i].regs[0]]));
            continue;
        }
        int size = t->size(target_);
        for (std::size_t k = 0; k < place[i].lanes.size(); k++) {
            int off = static_cast<int>(k) * 8;
            int left = size - off;
            if (place[i].lanes[k]) {
                a_->ins(left >= 8 ? "movsd" : "movss", mem(off, "%rax"), reg(abi_.sseRegs[place[i].regs[k]]));
            } else if (left >= 8) {
                a_->ins("mov", mem(off, "%rax"), reg(abi_.intRegs[place[i].regs[k]]));
            } else {

                // The sixth place a partial lane is moved, and the one an audit
                // of the other five missed: an aggregate small enough to travel
                // in registers, %rax its address and %r11 the accumulator.
                loadTailToReg("%r11", off, "%rax", left);
                a_->ins("mov", reg("%r11"), reg(abi_.intRegs[place[i].regs[k]]));
            }
        }
    }

    if (n.callee() != nullptr) pop("%r11");

    if (sret)
        a_->ins("lea", local(n.resultSlot()),
                reg(abi_.intRegs[msThisFirst ? 1 : 0]));

    if (const Function *body = inlineTarget(n, stackSlots)) {
        walkInPlace(*body);
        if (padSlots > 0) {
            a_->ins("add", imm(padSlots * 8), reg("%rsp"));
            depth_ -= padSlots;
        }
    } else {
        a_->ins("mov", imm(((n.isVariadic() && abi_.variadicSseCountInAl) ? sses : 0)), reg("%rax"));

        if (shadowSlots > 0) {
            a_->ins("sub", imm(abi_.shadowBytes), reg("%rsp"));
            depth_ += shadowSlots;
        }

        // **The call reads the registers the plan filled and no other**: the
        // optimizer need not keep the rest alive into it, nor copy into them.
        if (optimizing()) {
            opt::RegSet reads = (n.isVariadic() && abi_.variadicSseCountInAl) ? opt::bit(opt::RAX) : 0;
            for (int k = 0; k < plan.intsUsed && k < abi_.intCount; ++k) reads |= opt::bit(opt::parseReg(abi_.intRegs[k]).id);
            for (int k = 0; k < plan.ssesUsed && k < abi_.sseCount; ++k) reads |= opt::bit(opt::parseReg(abi_.sseRegs[k]).id);
            optimizer_->callArguments(reads);
        }
        if (n.callee() != nullptr) a_->ins("call", ind("%r11"));
        else                       a_->ins("call", lbl(n.symbol()));

        int unwind = pushedSlots + padSlots + shadowSlots;
        if (unwind > 0) {
            a_->ins("add", imm(unwind * 8), reg("%rsp"));
            depth_ -= unwind;
        }
    }

    if (sret) {
        a_->ins("lea", local(n.resultSlot()), reg("%rax"));
        return;
    }

    if (byRef && n.type()->isStructOrUnion()) {
        int size = n.type()->size(target_);
        int to = -n.resultSlot();
        if (size == 8)      a_->ins("mov", reg("%rax"), frameSlot(to));
        else if (size == 4) a_->ins("movl", reg("%eax"), frameSlot(to));
        else if (size == 2) a_->ins("movw", reg("%ax"), frameSlot(to));
        else                a_->ins("movb", reg("%al"), frameSlot(to));
        a_->ins("lea", frameSlot(to), reg("%rax"));
        return;
    }

    if (n.type()->isStructOrUnion()) {
        std::vector<bool> lanes = classifyEightbytes(n.type(), target_);
        int size = n.type()->size(target_);
        int base = n.resultSlot();
        const char *ret[2] = { "%rax", "%rdx" };
        const char *sret[2] = { "%xmm0", "%xmm1" };
        int nextInt = 0, nextSse = 0;
        for (std::size_t k = 0; k < lanes.size(); k++) {
            int off = static_cast<int>(k) * 8 - base;
            int left = size - static_cast<int>(k) * 8;
            if (lanes[k]) {
                a_->ins(left >= 8 ? "movsd" : "movss", reg(sret[nextSse++]), frameSlot(off));
            } else {
                const char *r = ret[nextInt++];
                if (left >= 8) a_->ins("mov", reg(r), frameSlot(off));
                else           storeTailFromReg(r, off, "%rbp", left);
            }
        }
        a_->ins("lea", local(base), reg("%rax"));
        return;
    }

    if (!n.type()->isVoid() && !n.type()->isFloating()) canonicalise(n.type());
}

void X86_64Linux::genTruth(const Expr &e) {
    e.accept(*this);
    if (isX87(e.type())) {
        a_->ins("fldz");
        a_->ins("fucomip", reg("%st(1)"), reg("%st"));
        a_->ins("fstp", reg("%st(0)"));
        a_->ins("setne", reg("%al"));
        a_->ins("setp", reg("%cl"));
        a_->ins("or", reg("%cl"), reg("%al"));
        a_->ins("movzbq", reg("%al"), reg("%rax"));
        return;
    }
    if (!e.type()->isFloating()) return;
    bool isDouble = genKind(e.type()) == Kind::Double;
    a_->ins("pxor", reg("%xmm1"), reg("%xmm1"));
    a_->ins(isDouble ? "ucomisd" : "ucomiss", reg("%xmm1"), reg("%xmm0"));

    a_->ins("setne", reg("%al"));
    a_->ins("setp", reg("%cl"));
    a_->ins("or", reg("%cl"), reg("%al"));
    a_->ins("movzbq", reg("%al"), reg("%rax"));
}

// `va_arg` of a class on SysV, %rax holding the va_list: past 16 bytes it is in the overflow area, as it is when the
// registers left will not take all of it. Otherwise its eightbytes are in the two save areas, a word of general
// registers and sixteen bytes of xmm at a time, and it is put back together in the frame.
void X86_64Linux::vaArgClass(const VaArg &n) {
    const Type *t = n.type();
    const int size = t->size(target_);
    const std::vector<bool> lanes = size > 16 ? std::vector<bool>() : classifyEightbytes(t, target_);
    if (size <= 16 && lanes.empty()) {         // a class with no data members took no register and no stack
        a_->ins("lea", local(n.slot()), reg("%rax"));
        return;
    }
    const int id = nextLabel();
    const std::string onStack = label("va.stack", id), done = label("va.done", id);
    if (!lanes.empty()) {
        int ints = 0, sses = 0;
        for (std::size_t e = 0; e < lanes.size(); e++) (lanes[e] ? sses : ints)++;
        if (ints > 0) {
            a_->ins("movl", mem("%rax"), reg("%ecx"));
            a_->ins("cmpl", imm(48 - 8 * ints), reg("%ecx"));
            a_->ins("ja", lbl(onStack));
        }
        if (sses > 0) {
            a_->ins("movl", mem(4, "%rax"), reg("%ecx"));
            a_->ins("cmpl", imm(176 - 16 * sses), reg("%ecx"));
            a_->ins("ja", lbl(onStack));
        }
        a_->ins("mov", mem(16, "%rax"), reg("%r8"));
        a_->ins("lea", local(n.slot()), reg("%r9"));
        for (std::size_t e = 0; e < lanes.size(); e++) {
            a_->ins("movl", lanes[e] ? mem(4, "%rax") : mem("%rax"), reg("%ecx"));
            a_->ins("add", reg("%r8"), reg("%rcx"));
            a_->ins("mov", mem("%rcx"), reg("%rdx"));
            a_->ins("mov", reg("%rdx"), mem(static_cast<int>(e) * 8, "%r9"));
            a_->ins("addl", imm(lanes[e] ? 16 : 8), lanes[e] ? mem(4, "%rax") : mem("%rax"));
        }
        a_->ins("mov", reg("%r9"), reg("%rax"));
        a_->ins("jmp", lbl(done));
        a_->defLabel(onStack);
    }
    a_->ins("mov", mem(8, "%rax"), reg("%rdx"));
    a_->ins("lea", mem((size + 7) / 8 * 8, "%rdx"), reg("%rcx"));
    a_->ins("mov", reg("%rcx"), mem(8, "%rax"));
    a_->ins("mov", reg("%rdx"), reg("%rax"));
    a_->defLabel(done);
}

void X86_64Linux::visit(const VaArg &n) {
    n.list().accept(*this);
    const Type *t = n.type();

    if (abi_.positional) {
        a_->ins("mov", mem("%rax"), reg("%rcx"));
        a_->ins("lea", mem(8, "%rcx"), reg("%rdx"));
        a_->ins("mov", reg("%rdx"), mem("%rax"));
        a_->ins("mov", reg("%rcx"), reg("%rax"));
        if (t->isStructOrUnion()) {
            // cl's rule for every argument: 1, 2, 4 or 8 bytes in the slot, anything else the address of a copy.
            const int size = t->size(target_);
            if (size != 1 && size != 2 && size != 4 && size != 8) a_->ins("mov", mem("%rax"), reg("%rax"));
            return;
        }
        load(t);
        return;
    }
    if (t->isStructOrUnion()) {
        vaArgClass(n);
        return;
    }

    if (isX87(t)) {
        a_->ins("mov", mem(8, "%rax"), reg("%rdx"));
        a_->ins("add", immText("15"), reg("%rdx"));
        a_->ins("and", immText("-16"), reg("%rdx"));
        a_->ins("lea", mem(16, "%rdx"), reg("%rcx"));
        a_->ins("mov", reg("%rcx"), mem(8, "%rax"));
        a_->ins("mov", reg("%rdx"), reg("%rax"));
        load(t);
        return;
    }

    bool sse = t->isFloating();
    int id = nextLabel();
    std::string onStack = label("va.stack", id);
    std::string done = label("va.done", id);

    a_->ins("movl", (sse ? mem(4, "%rax") : mem("%rax")), reg("%ecx"));
    a_->ins("cmpl", imm((sse ? 176 : 48)), reg("%ecx"));
    a_->ins("jae", lbl(onStack));

    a_->ins("mov", mem(16, "%rax"), reg("%rdx"));
    a_->ins("add", reg("%rcx"), reg("%rdx"));
    a_->ins("addl", imm((sse ? 16 : 8)), reg("%ecx"));
    a_->ins("movl", reg("%ecx"), (sse ? mem(4, "%rax") : mem("%rax")));
    a_->ins("jmp", lbl(done));

    a_->defLabel(onStack);
    a_->ins("mov", mem(8, "%rax"), reg("%rdx"));
    a_->ins("lea", mem(8, "%rdx"), reg("%rcx"));
    a_->ins("mov", reg("%rcx"), mem(8, "%rax"));

    a_->defLabel(done);
    a_->ins("mov", reg("%rdx"), reg("%rax"));
    load(t);
}

void X86_64Linux::visit(const VaStart &n) {
    n.list().accept(*this);
    if (abi_.positional) {
        a_->ins("lea", mem(varOverflow_, "%rbp"), reg("%rcx"));
        a_->ins("mov", reg("%rcx"), mem("%rax"));
        return;
    }
    a_->ins("movl", imm(varGp_), mem("%rax"));
    a_->ins("movl", imm(varFp_), mem(4, "%rax"));
    a_->ins("lea", mem(varOverflow_, "%rbp"), reg("%rcx"));
    a_->ins("mov", reg("%rcx"), mem(8, "%rax"));
    a_->ins("lea", local(regSave_), reg("%rcx"));
    a_->ins("mov", reg("%rcx"), mem(16, "%rax"));
}

void X86_64Linux::defineLabel(const std::string &l) { a_->defLabel(l); }
void X86_64Linux::defineStateLabel(const std::string &l) { a_->stateLabel(l); }
void X86_64Linux::defineBlockLabel(const std::string &l) { a_->blockLabel(l); }
void X86_64Linux::jump(const std::string &l) { a_->ins("jmp", lbl(l)); }
void X86_64Linux::branchIfZero(const std::string &l) {
    a_->ins("cmp", immText("0"), reg("%rax"));
    a_->ins("je", lbl(l));
}
void X86_64Linux::branchIfNotZero(const std::string &l) {
    a_->ins("cmp", immText("0"), reg("%rax"));
    a_->ins("jne", lbl(l));
}
void X86_64Linux::caseBranch(long long v, const std::string &l) {
    if (v >= -2147483648L && v <= 2147483647L) {
        a_->ins("cmp", imm(v), reg("%rax"));
    } else {
        a_->ins("movabs", imm(v), reg("%rdx"));
        a_->ins("cmp", reg("%rdx"), reg("%rax"));
    }
    a_->ins("je", lbl(l));
}

void X86_64Linux::visit(const Return &n) {
    markLine(n);
    if (!n.hasValue()) {
        a_->ins("jmp", lbl(returnLabel_));
        return;
    }
    n.value().accept(*this);

    if (sretSlot_ != 0) {
        a_->ins("mov", local(sretSlot_), reg(abi_.scratch));
        copyBlock(n.value().type()->size(target_));
        a_->ins("mov", local(sretSlot_), reg("%rax"));
        a_->ins("jmp", lbl(returnLabel_));
        return;
    }

    if (n.value().type()->isStructOrUnion()) {
        const Type *t = n.value().type();
        int size = t->size(target_);

        if (abi_.aggregatesByReference) {
            a_->ins("mov", reg("%rax"), reg("%rcx"));
            if (size == 8)      a_->ins("mov", mem("%rcx"), reg("%rax"));
            else if (size == 4) a_->ins("movl", mem("%rcx"), reg("%eax"));
            else if (size == 2) a_->ins("movzwl", mem("%rcx"), reg("%eax"));
            else                a_->ins("movzbl", mem("%rcx"), reg("%eax"));
            a_->ins("jmp", lbl(returnLabel_));
            return;
        }

        std::vector<bool> lanes = classifyEightbytes(t, target_);
        const char *ret[2] = { "%rax", "%rdx" };
        const char *sret[2] = { "%xmm0", "%xmm1" };
        int nextInt = 0, nextSse = 0;
        a_->ins("mov", reg("%rax"), reg("%rcx"));
        for (std::size_t k = 0; k < lanes.size(); k++) {
            int off = static_cast<int>(k) * 8;
            int left = size - off;
            if (lanes[k]) {
                a_->ins(left >= 8 ? "movsd" : "movss", mem(off, "%rcx"), reg(sret[nextSse++]));
            } else if (left >= 8) {
                a_->ins("mov", mem(off, "%rcx"), reg(ret[nextInt++]));
            } else {
                loadTailToReg(ret[nextInt++], off, "%rcx", left);
            }
        }
    }
    a_->ins("jmp", lbl(returnLabel_));
}

std::string X86_64Linux::label(const char *kind, int id) const {
    return labelPrefix_ + kind + "." + std::to_string(id);
}

// The SysV pair: %rax holds the exception object and %rdx the selector, and
// both go into frame slots the parser already knows the numbers of.
void X86_64Linux::exceptionRegion(const std::string &begin, const std::string &end, const std::string &target) {
    if (optimizing()) optimizer_->exceptionRegion(begin, end, target);
}

void X86_64Linux::landingPad(int pointerSlot, int selectorSlot) {
    a_->ins("mov", reg("%rax"), local(pointerSlot));
    a_->ins("movl", reg("%edx"), local(selectorSlot));
}
// Where a throw out of a cleanup pad lands: std::terminate, as clang's
// __clang_call_terminate does, jumped over on the way through.
std::string X86_64Linux::terminatePad(int id) {
    a_->ins("jmp", lbl(label("terminateskip", id)));
    a_->defLabel(label("terminate", id));
    a_->ins("call", lbl("_ZSt9terminatev"));
    a_->defLabel(label("terminateskip", id));
    return label("terminate", id);
}

// The same table the arm64 backend writes, in this assembler's spelling; the
// layout and every encoding byte are documented there. What differs is the
// section, the label prefix, and a type_info reached through a stub, not @GOT.
static const Walker::LsdaSpelling kElfLsda = {
    ".L", ".section .gcc_except_table,\"a\",@progbits", false, ".L", ".DW.stub"
};

void X86_64Linux::emitLsda(const std::string &symbol, bool mergeable) {
    std::string &o = out_;
    // A mergeable function's table joins its group: gcc's `.gcc_except_table.<sym>`.
    Walker::LsdaSpelling sp = kElfLsda;
    const std::string grouped = ".section .gcc_except_table." + symbol +
                                ",\"aG\",@progbits," + symbol + ",comdat";
    if (mergeable) sp.section = grouped.c_str();
    o += lsdaTable(sp, symbol, lsdaTypes_);

    // **The two objects an ELF table refers to indirectly.** The type table holds
    // offsets to *pointers*, since a direct reference to one in another shared
    // object needs a text relocation; the personality is a weak hidden comdat.
    for (std::size_t i = 0; i < lsdaTypes_.size(); i++) {
        if (lsdaTypes_[i].empty()) continue;
        bool had = false;
        for (std::size_t k = 0; k < lsdaStubs_.size(); k++)
            if (lsdaStubs_[k] == lsdaTypes_[i]) had = true;
        if (had) continue;
        lsdaStubs_.push_back(lsdaTypes_[i]);
        o += "  .data\n";
        o += "  .p2align 3\n";
        o += ".L" + lsdaTypes_[i] + ".DW.stub:\n";
        o += "  .quad " + lsdaTypes_[i] + "\n";
    }
    if (!lsdaPersonality_) {
        lsdaPersonality_ = true;
        o += "  .hidden DW.ref.__gxx_personality_v0\n";
        o += "  .weak DW.ref.__gxx_personality_v0\n";
        o += "  .section .data.DW.ref.__gxx_personality_v0,\"awG\","
             "@progbits,DW.ref.__gxx_personality_v0,comdat\n";
        o += "  .p2align 3\n";
        o += "  .type DW.ref.__gxx_personality_v0,@object\n";
        o += "  .size DW.ref.__gxx_personality_v0, 8\n";
        o += "DW.ref.__gxx_personality_v0:\n";
        o += "  .quad __gxx_personality_v0\n";
    }
    o += gnu_.currentText();   // the function's own section, for the labels -g adds after it
}

std::string X86_64Linux::userLabel(const std::string &name) const {
    return labelPrefix_ + "user." + name;
}

// **The GNU and COFF spellings only.** The MASM path has its own spelling and
// its own funclet cutting, and is written as it was.
void X86_64Linux::setOptimize(int level) {
    if (level <= 0 || optimizer_) return;
    plain_ = a_;
    optimizer_.reset(new Optimizer(*a_, abi_, level));
    // A line, as a loop is kept in one: nothing moves against the lines when what is in front of a function changes.
    if (optimizer_->costs().loopLine() > 0) plain_->functionBoundary(optimizer_->costs().loopLine());
    else if (plain_->packFunctions(64)) optimizer_->keepTight(64);
    if (optimizer_->costs().inlines()) inliner_.reset(new Inliner(optimizer_->costs()));
    a_ = optimizer_.get();
}

// -Os pads nothing.
void X86_64Linux::setOptimizeForSize(bool size) {
    if (size && optimizer_) optimizer_->keepTight(0);
}

void X86_64Linux::finishChunk() {
    chunks_.push_back(out_);
    out_.clear();
}

namespace { std::vector<const Call *> callsIn(const Node &n, std::vector<const Call *> *outer = nullptr, bool *tlsGuarded = nullptr); }

// A call with stack arguments writes them above the shadow space, and a callee
// walked in place may make any call at all.
bool X86_64Linux::mayWriteArea(const Expr &e) const {
    for (const Call *c : callsIn(e)) {
        if (c->isAlloca()) return true;
        const int words = placeCall(*c).stackWords;
        if (words > 0 || inlineTarget(*c, words) != nullptr) return true;
    }
    return false;
}

void X86_64Linux::emit(const Function &fn) {
    depth_ = 0;
    resetLabels();
    // Labels are built from the symbol rather than the name: two overloads
    // share a name and must not share a label.
    labelPrefix_ = ".L." + fn.symbol() + ".";
    returnLabel_ = ".L.return." + fn.symbol();

    // **A frame realigned for an over-aligned local** (Function::frameAlign, or a named local's own) is
    // written past the optimizer, whose passes address the frame from rbp and take rbx, and walks no
    // callee in place; a Windows funclet reaches the frame through the establisher, so that shape is refused.
    realign_ = fn.frameAlign() > 16 ? fn.frameAlign() : 0;
    for (const Local &l : fn.locals())
        if (l.staticName.empty() && l.type != nullptr) {
            const int a = l.align > objectAlign(l.type, target_) ? l.align : objectAlign(l.type, target_);
            if (a > 16 && a > realign_) realign_ = a;
        }
    if (realign_ > 0 && fn.hasLandingPads() && usesFunclets())
        unsupported("an over-aligned local in a function with a try or a local with a destructor");
    // **A Windows catch resumes with rsp at the establisher frame**, the floor before any `_alloca`, where the
    // next call would write over the blocks; an Itanium landing pad gets the call site's rsp back.
    if (usesFunclets() && callsAlloca(fn.body()) && catchesHere(fn.body()))
        unsupported("_alloca in a function with a catch");
    // **A function that reads or writes a volatile lvalue is written past the optimizer as well**, and
    // walks no callee in place: the passes do not ask the qualifier, and could keep a volatile read in a
    // register or drop it. The rest of the file keeps its -O (1.34 compiled the whole of it without).
    volatileHere_ = optimizer_ && touchesVolatile(fn.body());
    if ((realign_ > 0 || volatileHere_) && optimizing()) {
        optimizer_->finish();
        a_ = plain_;
        opt::noteDecline(realign_ > 0 ? "realigned-frame-no-optimizer" : "volatile-no-optimizer", fn.symbol());
    }

    a_->functionBegin(fn.symbol(), !fn.isStatic(), fn.isInline());
    // -g on Windows: where the passes keep each local in a register, for CodeView (2.7, D7)
    if (optimizing()) optimizer_->describeRegisters(lineSource() != nullptr && target_.microsoftNames());
    if (optimizing()) optimizer_->calledIndirectly(fromData_.count(fn.symbol()) != 0);
    if (optimizing())
        optimizer_->returnsPair(!abi_.aggregatesByReference && fn.returns()->isStructOrUnion() &&
                                fn.returns()->size(target_) > 8);
    if (fn.isInline()) a_->weakDefinition(fn.symbol());
    // A second name for the same code - see Function::alias. Emitted as a
    // label at the same address, which is what makes it the same function
    // rather than a second copy of it.
    if (!fn.alias().empty()) {
        if (!fn.isStatic() && !(fn.isInline() && a_->weakBindsGlobal())) a_->globl(fn.alias());
        if (fn.isInline()) a_->weakDefinition(fn.alias());
        a_->defLabel(fn.alias());
    }
    if (const Source *src = lineSource()) {
        Source::Place at = src->locate(fn.pos());
        DwarfFunction d;
        d.name = fn.displayName();
        d.begin = ".Lfunc.begin." + fn.symbol();
        d.end = ".Lfunc.end." + fn.symbol();
        d.file = at.file + 1;
        d.line = at.line;
        d.external = !fn.isStatic();
        d.returns = fn.returns();
        d.locals = &fn.locals();
        d.symbol = a_->labelText(fn.symbol());
        // A display name carries its scope and arguments already - `ns::biggest<int>`, `std::basic_string<char>::size`,
        // `geo::Pair::Pair` (1.29); a function without one - a namespaced free function - is qualified from its symbol.
        if (target_.microsoftNames() && !fn.hasDisplayName()) {
            const Type *self = nullptr;
            for (const Local &l : fn.locals())
                if (l.isParam && l.name == "this" && l.type->isPointer()) self = l.type->pointee();
            d.name = codeViewName(fn.symbol(), fn.name(), self);
        }
        // The spelling's own labels round the code - see CoffSpelling's and MasmSpelling's prologue
        // and functionEnd - as each spells a name: quoted for clang, bare for masm (1.29).
        d.prologEnd = a_->codeLabelText("$LNprolog$", fn.symbol());
        d.codeEnd = a_->codeLabelText("$LNend$", fn.symbol());
        d.plainSymbol = fn.symbol();
        d.mergeable = fn.isInline();
        dwarfFnAt_ = dwarfFns_.size();
        dwarfFns_.push_back(d);
        resetBlocks(fn.blocks());
        a_->blockLabel(d.begin);    // the debug records' alone: an event to the optimizer, as a block's label is
    } else if (fn.hasLandingPads() && !usesFunclets()) {
        // Call-site table origin, debug or not (not for a funclet target)
        a_->defLabel(".Lfunc.begin." + fn.symbol());
    }
    clearCallSites();
    clearMsTries();

    // **A frame cut into funclets cannot grow once its first funclet is out**,
    // so it reserves room for any callee it may walk in place from the start.
    current_ = &fn;
    inlineReserve_ = fn.hasLandingPads() && usesFunclets() && inlining() ? inliner_->largestFrame() : 0;
    frameSize_ = fn.frameSize() + inlineReserve_;
    fnSymbol_ = fn.symbol();
    fnMergeable_ = fn.isInline();
    // On Windows the entry is named by the `{` line, as cl names it - see openingBrace.
    markLine(target_.microsoftNames() ? openingBrace(fn.pos()) : fn.pos());
    if (optimizing()) optimizer_->frame(scalarsOf(fn));
    // The shadow space and the widest stack arguments of a call not inside another's operands, in 16s.
    // A nested call is evaluated with the outer one's values pushed, so it never finds the area; counting it
    // only made frames larger, and with them the displacements into the frame - 1.6 KB of .text at -O2, measured.
    outgoing_ = 0;
    if (abi_.shadowBytes > 0) {
        std::vector<const Call *> outer;
        bool tlsGuarded = false;
        const std::vector<const Call *> calls = callsIn(fn.body(), &outer, &tlsGuarded);
        int words = 0;
        for (const Call *c : outer) words = std::max(words, placeCall(*c).stackWords);
        if (!calls.empty() || tlsGuarded) outgoing_ = (abi_.shadowBytes + 8 * words + 15) & ~15;
    }
    floorDepth_ = 0;
    tempsAllowed_ = optimizing();
    tempDepth_ = tempHigh_ = 0;
    // The frame's top, rounded to the alignment, is what a realigned prologue allocates.
    top_ = frameSize_ + outgoing_;
    if (realign_ > 0) top_ = (top_ + realign_ - 1) / realign_ * realign_;
    a_->prologue(realign_ > 0 ? top_ - outgoing_ : frameSize_,
                 fn.hasLandingPads() ? ".Lexception." + fn.symbol()
                                     : std::string(),
                 outgoing_, realign_);

    receiveParameters(fn);
    // **-g: the parameters are where the records say from here** - S_GPROC32's DbgStart, where a debugger stops for a
    // function's first line (2.7, the full-scale audit's D6: a one-line function was stopped in at its entry, v = 0).
    // A block label, so -g still changes no instruction.
    if (lineSource() && target_.microsoftNames()) {
        dwarfFns_[dwarfFnAt_].bodyStart = ".Lfunc.body." + fn.symbol();
        a_->blockLabel(dwarfFns_[dwarfFnAt_].bodyStart);
    }

    walkBody(fn);
    if (optimizing()) optimizer_->temporaries(tempHigh_);
    // **rsp is restored *from rbp*, never by adding to itself.** Resuming after a catch it holds
    // whatever the runtime left, and adding the frame size landed on the unwind-help slot, so `ret`
    // took -2. The renderer adds the size; a realigned frame's rbx sits just under the saved rbp.
    if (localsAboveFrameBase()) {
        a_->ins("lea", mem(0, "%rbp"), reg("%rsp"));
    } else if (realign_ > 0) {
        a_->ins("lea", mem(-8, "%rbp"), reg("%rsp"));
    } else {
        a_->ins("mov", reg("%rbp"), reg("%rsp"));
    }
    if (realign_ > 0) a_->ins("pop", reg("%rbx"));
    a_->ins("pop", reg("%rbp"));
    a_->ins("ret");
    // Before .cfi_endproc, because the last call-site range measures to it.
    if (!lineSource() && !callSites().empty() && !usesFunclets())
        a_->defLabel(".Lfunc.end." + fn.symbol());
    // The tables are written below; tell the spelling whether there are any,
    // so its unwind info does not name a FuncInfo that never appears.
    if (target_.microsoftNames()) a_->noteHasEh(!msStates().empty() || fn.msUnwindHelp() != 0);
    const bool placed = optimizing();
    a_->functionEnd(fn.symbol());
    // The tables below measure slots from the frame as the passes left it.
    if (optimizing()) frameSize_ = optimizer_->frameSize();
    emitExceptionTables(fn);
    if (lineSource()) {
        a_->defLabel(".Lfunc.end." + fn.symbol());

        DwarfFunction &d = dwarfFns_[dwarfFnAt_];
        d.blocks = blocks();
        // The locals the passes left in registers - this function's own, not a callee's walked in place (2.7, D7).
        if (placed)
            for (const opt::VarPlace &p : optimizer_->registerPlaces())
                for (const Local &l : fn.locals())
                    if (l.staticName.empty() && -static_cast<long long>(l.offset) == p.disp) {
                        DwarfFunction::RegisterLocal r;
                        r.offset = l.offset;
                        r.reg = p.reg;
                        r.ranges = p.ranges;
                        d.registers.push_back(r);
                        break;
                    }
        // A local whose slot lost a store to the passes may hold an older value there: optimised away, not described.
        if (placed)
            for (const Local &l : fn.locals()) {
                if (!l.staticName.empty() || l.type == nullptr) continue;
                bool listed = false;
                for (const DwarfFunction::RegisterLocal &g : d.registers) listed = listed || g.offset == l.offset;
                const long long from = -static_cast<long long>(l.offset), to = from + l.type->size(target_);
                bool lost = false;
                for (long long at : optimizer_->lostStores()) lost = lost || (at >= from && at < to);
                if (listed || !lost) continue;
                DwarfFunction::RegisterLocal away;
                away.offset = l.offset;
                away.reg = -1;
                d.registers.push_back(away);
            }
        d.frameBias = frameSize_ + outgoing_;
        // The records measure from rbx, DWARF's register 3, up to the top of a realigned frame.
        if (realign_ > 0) { d.frameBaseReg = 3; d.frameBias = top_; }
        // Its funclets' records follow it and describe the same frame: the blocks, each funclet keeping
        // the ones walked inside it (CodeView.cpp), and the slots measured as the function's are (1.29).
        for (std::size_t i = dwarfFnAt_ + 1; i < dwarfFns_.size(); i++) {
            dwarfFns_[i].blocks = d.blocks;
            dwarfFns_[i].frameBias = d.frameBias;
            dwarfFns_[i].frameBaseReg = d.frameBaseReg;
            dwarfFns_[i].registers = d.registers;     // not there in a funclet: CodeView says optimised away
        }
    }
    if ((realign_ > 0 || volatileHere_) && optimizer_) a_ = optimizer_.get();
    realign_ = 0;

    if (depth_ != 0 || tempDepth_ != 0) {
        std::fprintf(stderr, "codegen: stack depth %d and %d temporaries at the end of %s\n",
                     depth_, tempDepth_, fn.name().c_str());
        compileFailed();
    }
    finishChunk();
}

// **Parameters into their slots**, for a function emitted whole or walked in place.
void X86_64Linux::receiveParameters(const Function &fn) {
    // The definition side of the same rule: for a member function on the
    // Microsoft ABI the hidden return pointer arrives in the *second* integer
    // register, `this` having taken the first.
    sretSlot_ = fn.sretSlot();
    const bool msThisFirst = sretSlot_ != 0 && abi_.positional && fn.hasThis();
    if (sretSlot_ != 0)
        a_->ins("mov", reg(abi_.intRegs[msThisFirst ? 1 : 0]), local(sretSlot_));

    regSave_ = fn.regSaveSlot();
    if (fn.isVariadic() && abi_.positional) {
        for (int i = 0; i < abi_.intCount; i++)
            a_->ins("mov", reg(abi_.intRegs[i]), mem((16 + i * 8), "%rbp"));
        regSave_ = 0;
    } else if (regSave_ != 0) {
        for (int i = 0; i < 6; i++)
            a_->ins("mov", reg(abi_.intRegs[i]), frameSlot(i * 8 - regSave_));
        std::string done = ".L.novec." + fn.symbol();
        a_->ins("testb", reg("%al"), reg("%al"));
        a_->ins("je", lbl(done));
        for (int i = 0; i < 8; i++)
            a_->ins("movaps", reg("%xmm" + std::to_string(i)), frameSlot(48 + i * 16 - regSave_));
        a_->defLabel(done);
    }

    const std::vector<Param> &ps = fn.params();
    // **The same walk the caller made, made once.** placeArguments answers
    // where each parameter is; what is left here is reading it out of there,
    // and the base is this side's.
    std::vector<const Type *> ptypes;
    ptypes.reserve(ps.size());
    for (std::size_t i = 0; i < ps.size(); i++) ptypes.push_back(ps[i].type);
    const Placement plan = placeArguments(ptypes, fn.hasThis(), sretSlot_ != 0);
    const int stackBase = 16 + abi_.shadowBytes;

    bool byRef = abi_.aggregatesByReference;
    for (std::size_t i = 0; i < ps.size(); i++) {
        const ArgPlace &pl = plan.args[i];
        const Type *pt = ps[i].type;
        if (byRef && pt->isStructOrUnion()) {
            bool inReg = !pl.inMemory;
            std::string src;
            if (inReg) {
                src = abi_.intRegs[pl.regs[0]];
            } else {
                a_->ins("mov", mem(stackBase + pl.stackOffset, "%rbp"), reg("%rax"));
                src = "%rax";
            }
            int size = pt->size(target_);
            int to = -ps[i].offset;
            if (msInRegister(size)) {
                if (src != "%rax") a_->ins("mov", reg(src), reg("%rax"));
                if (size == 8)      a_->ins("movq", reg("%rax"), frameSlot(to));
                else if (size == 4) a_->ins("movl", reg("%eax"), frameSlot(to));
                else if (size == 2) a_->ins("movw", reg("%ax"), frameSlot(to));
                else                a_->ins("movb", reg("%al"), frameSlot(to));
            } else {
                msCopyToSlot(pt, ps[i].offset, src.c_str());
            }
            continue;
        }
        if (pl.inMemory) {
            int size = pt->size(target_);
            int slots = pl.stackWords;
            for (int k = 0; k < slots; k++) {
                int from = stackBase + pl.stackOffset + k * 8;
                int to = k * 8 - ps[i].offset;
                int left = size - k * 8;
                if (left >= 8) {
                    a_->ins("mov", frameSlot(from), reg("%rax"));
                    a_->ins("movq", reg("%rax"), frameSlot(to));
                } else {
                    copyTailMem(from, to, left);
                }
            }
            continue;
        }

        if (ps[i].type->isStructOrUnion()) {
            int size = ps[i].type->size(target_);
            for (std::size_t k = 0; k < pl.lanes.size(); k++) {
                int off = static_cast<int>(k) * 8 - ps[i].offset;
                int left = size - static_cast<int>(k) * 8;
                if (pl.lanes[k]) {
                    a_->ins(left >= 8 ? "movsd" : "movss", reg(abi_.sseRegs[pl.regs[k]]), frameSlot(off));
                } else {
                    a_->ins("mov", reg(abi_.intRegs[pl.regs[k]]), reg("%rax"));
                    if (left >= 8) a_->ins("movq", reg("%rax"), frameSlot(off));
                    else           storeTailFromReg("%rax", off, "%rbp", left);
                }
            }
            continue;
        }
        if (ps[i].type->isFloating()) {
            a_->ins("movsd", reg(abi_.sseRegs[pl.regs[0]]), reg("%xmm0"));
        } else {
            a_->ins("mov", reg(abi_.intRegs[pl.regs[0]]), reg("%rax"));
        }
        storeAt(ps[i].type, ps[i].offset);
    }

    varGp_ = plan.intsUsed * 8;
    varFp_ = 48 + plan.ssesUsed * 16;
    varOverflow_ = abi_.positional ? 16 + plan.intsUsed * 8
                                   : stackBase + plan.stackWords * 8;
}

std::vector<opt::Local> X86_64Linux::scalarsOf(const Function &fn) const {
    std::vector<opt::Local> scalars;
    for (const Local &l : fn.locals())
        if (l.staticName.empty() && (l.type->isInteger() || l.type->isPointer() || l.type->isFloating()))
            scalars.push_back(opt::Local{-static_cast<long long>(l.offset), l.type->size(target_), l.type->isFloating()});
    return scalars;
}

namespace {

// **The calls a body or an expression makes**, which the outgoing area is sized by.
// A call this misses keeps its own allocation, so an incomplete answer costs bytes and
// never correctness; a handler's calls count, since a funclet is walked where its try is.
class CallScan final : public Visitor {
public:
    std::vector<const Call *> calls;
    std::vector<const Call *> outer;     // not inside another call's operands
    int inCall = 0;
    // A thread_local reached through the CRT's guard is a call to `__dyn_tls_on_demand_init` too.
    bool tlsGuarded = false;
    void visit(const Num &) override {}
    void visit(const Var &n) override {
        if (n.isThreadLocal() && n.viaWrapper()) tlsGuarded = true;
    }
    void visit(const StrLit &) override {}
    void visit(const Goto &) override {}
    void visit(const Break &) override {}
    void visit(const Continue &) override {}
    void visit(const FuncletLeave &) override {}
    void visit(const Call &n) override {
        calls.push_back(&n);
        if (inCall == 0) outer.push_back(&n);
        ++inCall;
        if (n.callee() != nullptr) n.callee()->accept(*this);
        for (const ExprPtr &a : n.args()) a->accept(*this);
        --inCall;
    }
    void visit(const VaStart &n) override { n.list().accept(*this); }
    void visit(const VaArg &n) override { n.list().accept(*this); }
    void visit(const Assign &n) override { n.target().accept(*this); n.value().accept(*this); }
    void visit(const Unary &n) override { n.operand().accept(*this); }
    void visit(const Binary &n) override { n.lhs().accept(*this); n.rhs().accept(*this); }
    void visit(const Postfix &n) override { n.target().accept(*this); }
    void visit(const Cast &n) override { n.value().accept(*this); }
    void visit(const Comma &n) override { n.left().accept(*this); n.right().accept(*this); }
    void visit(const Conditional &n) override {
        n.cond().accept(*this); n.thenArm().accept(*this); n.elseArm().accept(*this);
    }
    void visit(const MemberAccess &n) override { n.object().accept(*this); }
    void visit(const ExprStmt &n) override { n.expr().accept(*this); }
    void visit(const Return &n) override { if (n.hasValue()) n.value().accept(*this); }
    void visit(const Block &n) override { for (const StmtPtr &s : n.body()) s->accept(*this); }
    void visit(const If &n) override {
        n.cond().accept(*this); n.thenArm().accept(*this);
        if (n.elseArm() != nullptr) n.elseArm()->accept(*this);
    }
    void visit(const While &n) override { n.cond().accept(*this); n.body().accept(*this); }
    void visit(const DoWhile &n) override { n.body().accept(*this); n.cond().accept(*this); }
    void visit(const For &n) override {
        if (n.init() != nullptr) n.init()->accept(*this);
        if (n.cond() != nullptr) n.cond()->accept(*this);
        if (n.step() != nullptr) n.step()->accept(*this);
        n.body().accept(*this);
    }
    void visit(const Switch &n) override { n.cond().accept(*this); n.body().accept(*this); }
    void visit(const Case &n) override { n.body().accept(*this); }
    void visit(const Label &n) override { n.body().accept(*this); }
    void visit(const Try &n) override {
        for (const StmtPtr &s : n.body()) s->accept(*this);
        if (n.hasPad()) n.pad().accept(*this);
        if (n.cleanup() != nullptr) n.cleanup()->accept(*this);
        for (const MsHandler &h : n.handlers())
            if (h.body != nullptr) h.body->accept(*this);
    }
};

std::vector<const Call *> callsIn(const Node &n, std::vector<const Call *> *outer, bool *tlsGuarded) {
    CallScan scan;
    n.accept(scan);
    if (outer != nullptr) *outer = scan.outer;
    if (tlsGuarded != nullptr) *tlsGuarded = scan.tlsGuarded;
    return scan.calls;
}

}

// **A direct call to a function of this unit, walked in its place** where the site is safe -
// not itself inside a callee walked in place, nothing on the stack, a frame that fits the room
// a funclet-cut caller reserved - and the inliner's budgets say it is worth it.
const Function *X86_64Linux::inlineTarget(const Call &n, int stackSlots) const {
    if (!inliner_ || current_ == nullptr || n.callee() != nullptr) return nullptr;
    // A function written past the optimizer - realigned, or touching a volatile lvalue - walks none in place.
    if (!optimizing()) return nullptr;
    const auto it = bodies_.find(n.symbol());
    if (it == bodies_.end() || !inliner_->allows(n)) return nullptr;
    const Function &callee = *it->second;
    const std::string site = n.symbol() + " in " + current_->symbol();
    // A callee that touches a volatile lvalue is called, its body never optimized into the caller's.
    std::map<const Function *, bool>::const_iterator known = volatileBodies_.find(&callee);
    if (known == volatileBodies_.end())
        known = volatileBodies_.insert(std::make_pair(&callee, touchesVolatile(callee.body()))).first;
    if (known->second) { opt::noteDecline("inline-callee-volatile", site); return nullptr; }
    // A call inside a callee walked in place is walked in place too, six deep at most: the small members a
    // library is made of call one another, and one level left most of them calls (Compiler++ 146 -> 132 ms).
    if (inPlace_ >= 6) { opt::noteDecline("inline-site-inside-inlined-body", site); return nullptr; }
    if (std::find(inlineChain_.begin(), inlineChain_.end(), &callee) != inlineChain_.end()) {   // a recursive call, once
        opt::noteDecline("inline-site-recursive", site);
        return nullptr;
    }
    if (stackSlots != 0) { opt::noteDecline("inline-site-stack-arguments", site); return nullptr; }
    const bool reserved = current_->hasLandingPads() && usesFunclets();
    const int below = inPlace_ ? inlineAt_ + ((inlineFrame_ + 15) & ~15) - current_->frameSize() : 0;
    if (reserved && below + ((callee.frameSize() + 15) & ~15) > inlineReserve_) {
        opt::noteDecline("inline-site-frame-past-funclet-reserve", site);
        return nullptr;
    }
    return &callee;
}

// **-g changes no instruction** (1.63): a call is walked in place under -g as it is without, its body carrying the
// call's line and no line of its own (walkInPlace), so a Release library can have CodeView at no cost.
bool X86_64Linux::inlining() const { return inliner_ && realign_ == 0 && !volatileHere_; }

// The callee's walk borrows the caller's state for its own, and gives it
// back; its frame the optimizer moves below the caller's.
void X86_64Linux::walkInPlace(const Function &fn) {
    const int depth = depth_, sret = sretSlot_, regSave = regSave_;
    const int gp = varGp_, fp = varFp_, overflow = varOverflow_;
    const std::string ret = returnLabel_;
    floorDepth_ += depth;
    depth_ = 0;
    returnLabel_ = label("inline", nextLabel());
    optimizer_->jumpOnly(returnLabel_);
    const int at = inPlace_ ? inlineAt_ + ((inlineFrame_ + 15) & ~15) : current_->frameSize();
    const int outerAt = inlineAt_, outerFrame = inlineFrame_;
    inlineAt_ = at;
    inlineFrame_ = fn.frameSize();
    inPlace_++;
    inlineChain_.push_back(&fn);
    inlined_.insert(fn.symbol());
    // **The body walked in place is on the call's line**, under -g: no line of its own and none of its blocks,
    // whose numbers are the callee's scopes and not this function's - the walk -g leaves the code as it found it.
    const Source *lines = lineSource();
    const std::string dir = compDir();
    setLineSource(nullptr, dir);
    optimizer_->inlineBegin(at, fn.frameSize(), scalarsOf(fn));
    receiveParameters(fn);
    walkBody(fn);
    optimizer_->inlineEnd();
    setLineSource(lines, dir);
    inPlace_--;
    inlineChain_.pop_back();
    inlineAt_ = outerAt;
    inlineFrame_ = outerFrame;
    floorDepth_ -= depth;
    depth_ = depth;
    sretSlot_ = sret;
    regSave_ = regSave;
    varGp_ = gp;
    varFp_ = fp;
    varOverflow_ = overflow;
    returnLabel_ = ret;
}

// The body, the value a function that falls off its end returns, and the
// return label every `return` jumps to.
void X86_64Linux::walkBody(const Function &fn) {
    const std::vector<Param> &ps = fn.params();
    if (!inPlace_) storeUnwindHelpAtEntry(fn.body(), fn.msUnwindHelp());   // a body walked in place is not an entry
    fn.body().accept(*this);

    if (sretSlot_ != 0)                     a_->ins("mov", local(sretSlot_), reg("%rax"));
    else if (isX87(fn.returns()))           a_->ins("fldz");
    else if (fn.returns()->isFloating())    a_->ins("pxor", reg("%xmm0"), reg("%xmm0"));
    else                                    a_->ins("mov", immText("0"), reg("%rax"));
    a_->defLabel(returnLabel_);
    // **A Microsoft constructor or deleting destructor returns `this` in
    // RAX**, and cl's callers read it - `new V(4)` hands back the constructor's
    // RAX as it stands. Measured 2026-09-17; after the label, for every path.
    if (abi_.positional && fn.hasThis() && !ps.empty() &&
        (fn.symbol().compare(0, 3, "??0") == 0 ||
         fn.symbol().compare(0, 4, "??_G") == 0 ||
         fn.symbol().compare(0, 4, "??_E") == 0))
        a_->ins("mov", local(ps[0].offset), reg("%rax"));
}

// **A funclet is a slice of the ordinary output, lifted.** Walking the handler
// appends its code like any other, so remembering where that began and cutting
// back to it gives the body exactly - and the code generator knows none of it.
std::string X86_64Linux::beginFunclet(std::size_t pos, int number, bool cleanup) {
    if (optimizing()) optimizer_->funcletBegin();
    inFunclet_ = true;
    atOutput([this] { funcletMarks_.push_back(out_.size()); });
    if (!funcletSymbol_.empty()) outerFunclets_.push_back(std::make_pair(funcletSymbol_, funcletEntryLoc_));
    funcletSymbol_ = "$" + std::string(funcletKind_).substr(1) +
                     std::to_string(funcletIndex_++) + "$" + fnSymbol_;
    funcletDebugBegin(funcletSymbol_, pos, number, cleanup);
    return funcletSymbol_;
}

// **-g: the funclet is a procedure of its own, over the parent's frame** - cl's `` `f'::`1'::catch$0 ``,
// an S_LPROC32 with no type whose locals are the parent's (rbp is the parent's in a funclet) and whose
// blocks are the ones walked inside it; its lines are a table of its own, the spelling told so (1.29).
void X86_64Linux::funcletDebugBegin(const std::string &symbol, std::size_t pos, int number, bool cleanup) {
    funcletEntryLoc_.clear();
    if (!lineSource()) return;
    const DwarfFunction &parent = dwarfFns_[dwarfFnAt_];
    DwarfFunction d;
    d.name = "`" + parent.name + "'::`1'::" + (cleanup ? "dtor$" : "catch$") + std::to_string(number - 1);
    d.file = parent.file;
    d.line = parent.line;
    d.external = false;
    d.returns = parent.returns;
    d.locals = parent.locals;
    d.symbol = a_->labelText(symbol);
    d.prologEnd = a_->codeLabelText("$LNprolog$", symbol);
    d.codeEnd = a_->codeLabelText("$LNend$", symbol);
    d.mergeable = parent.mergeable;
    d.funclet = number;
    const int id = static_cast<int>(dwarfFns_.size());
    dwarfFns_.push_back(d);
    a_->funcletLinesBegin();
    // Its first instructions are the prologue, which the walk writes no location for: named by the
    // handler's own line, as cl names them, in the text closeFunclet puts before them.
    if (pos != 0) {
        const Source::Place at = lineSource()->locate(pos);
        funcletEntryLoc_ = a_->locationDirective(id, at.file + 1, at.line, at.column);
    }
}

void X86_64Linux::funcletDebugEnd() {
    if (lineSource()) a_->funcletLinesEnd();
}

void X86_64Linux::endCleanupFunclet() {
    closeFunclet(std::string());
    funcletKind_ = "$catch$";
}

// **The resume label goes through labelText like every table entry does.**
void X86_64Linux::endFunclet(const std::string &resume) {
    closeFunclet("  lea " + a_->labelText(resume) + "(%rip), %rax\n");
}

// An early exit: the continuation in rax, then the funclet's own epilogue,
// which closeFunclet labels. The jump leaves the stream, so nothing is dead.
void X86_64Linux::funcletLeave(const std::string &label) {
    a_->ins("lea", rip(label), reg("%rax"));
    a_->ins("jmp", lbl("$LNleave$" + funcletSymbol_));
}

// Write -2 into the runtime's scratch word: the personality routine reads it
// through the FuncInfo's dispUnwindHelp to know how far this frame had got.
void X86_64Linux::storeUnwindHelp(int slot) {
    if (optimizing()) optimizer_->sharedSlot(-slot, 8);
    a_->ins("movq", immText("-2"), local(slot));
}

// **The funclet's own frame, and the assembler writes its unwind data.**
void X86_64Linux::closeFunclet(const std::string &tail) {
    inFunclet_ = !outerFunclets_.empty();
    funcletDebugEnd();
    const std::string q = "\"" + funcletSymbol_ + "\"";
    const std::string b = "\"$LNbeg$" + funcletSymbol_ + "\"";
    const std::string e = "\"$LNend$" + funcletSymbol_ + "\"";
    const std::string pu = "\"$LNpush$" + funcletSymbol_ + "\"";
    const std::string pr = "\"$LNprolog$" + funcletSymbol_ + "\"";
    const std::string u = "\"$unwind$" + funcletSymbol_ + "\"";

    // **A funclet of a mergeable parent is mergeable with it.**
    const std::string assoc =
        fnMergeable_ ? ",associative," + a_->labelText(fnSymbol_) : std::string();

    // The text around the body: the head, then the body as written out, then the tail with the unwind data.
    std::string head, f;
    // **Not `.globl`.**
    head += "\n  .section .text$x,\"xr\"" + assoc + "\n";
    head += q + ":\n";
    head += b + ":\n";
    // -g: the prologue is on the `catch` line, as cl's funclet begins (1.29).
    head += funcletEntryLoc_;
    head += "  movq %rdx, 16(%rsp)\n";
    head += "  push %rbp\n";
    head += pu + ":\n";
    head += "  sub $32, %rsp\n";
    head += pr + ":\n";
    // rdx is the establisher frame, which on this target is exactly the parent's rbp - the two
    // became one thing when the frame pointer moved to the bottom of the allocation - so the
    // handler reaches the parent's locals with no adjustment.
    head += "  mov %rdx, %rbp\n";
    f += tail;
    f += "\"$LNleave$" + funcletSymbol_ + "\":\n";
    f += "  add $32, %rsp\n";
    f += "  pop %rbp\n";
    f += "  ret\n";
    f += e + ":\n";

    // **Written out rather than left to `.seh_*`**, for the reason
    // CoffSpelling::prologue records: the directives cannot carry handler data,
    // and a funclet's names the parent's FuncInfo. Two codes, no frame register.
    f += "  .section .xdata,\"dr\"" + assoc + "\n";
    f += "  .p2align 3\n";
    f += u + ":\n";
    f += "  .byte 0x19\n";
    f += "  .byte " + pr + "-" + b + "\n";
    f += "  .byte 2\n";
    f += "  .byte 0\n";
    // UWOP_ALLOC_SMALL for 32 bytes: 2 with (32/8 - 1) in the high nibble.
    f += "  .byte " + pr + "-" + b + "\n";
    f += "  .byte 0x32\n";
    f += "  .byte " + pu + "-" + b + "\n";
    f += "  .byte 0x50\n";
    f += "  .long __CxxFrameHandler3@IMGREL\n";
    // The funclet shares the parent's FuncInfo: one description of the try.
    f += "  .long \"$cppxdata$" + fnSymbol_ + "\"@IMGREL\n";
    f += "  .text\n";

    // **`.pdata$x`, so the funclets' entries sort after every function's**: an inline
    // function's COMDAT code lands after `.text`, and a funclet entry among the
    // functions' put its entry out of order - a throw from inside it found no handler.
    std::string pdata;
    pdata += "  .section .pdata$x,\"dr\"" + assoc + "\n";
    pdata += "  .p2align 2\n";
    pdata += "  .long " + b + "@IMGREL\n";
    pdata += "  .long " + e + "@IMGREL\n";
    pdata += "  .long " + u + "@IMGREL\n";
    // **The body is lifted out of the output where it was written**, which
    // with an optimizer in front is after the function it belongs to.
    atOutput([this, head, f, pdata] {
        std::string body = out_.substr(funcletMarks_.back());
        out_.resize(funcletMarks_.back());
        funcletMarks_.pop_back();
        // -g: the funclet's `.cv_func_id` is the first thing the walk wrote in it (funcletLinesBegin), and the
        // head's `.cv_loc` names that id, so the declaration goes before the head: the assembler takes a
        // location only of an id it has been told of.
        std::string declared;
        if (body.compare(0, 14, "  .cv_func_id ") == 0) {
            const std::size_t nl = body.find('\n');
            declared = body.substr(0, nl + 1);
            body.erase(0, nl + 1);
        }
        funclets_ += declared + head + body + f;
        funcletPdata_ += pdata;
    });
    if (optimizing()) optimizer_->funcletEnd();
    funcletSymbol_.clear();
    if (!outerFunclets_.empty()) {
        funcletSymbol_ = outerFunclets_.back().first;
        funcletEntryLoc_ = outerFunclets_.back().second;
        outerFunclets_.pop_back();
    }
}

// **The FH3 tables for a frame that only cleans up.**
void X86_64Linux::emitCoffEhTables(const Function &fn) {
    (void)fn;
    const std::string m = fnSymbol_;
    const std::vector<MsState> &states = msStates();
    const std::vector<MsTryBlock> &tries = msTryBlocks();

    std::string o;
    o += funclets_;
    funclets_.clear();
    funcletIndex_ = 0;

    o += "\n  .section .xdata,\"dr\"\n";
    o += "  .p2align 2\n";
    o += "\"$cppxdata$" + m + "\":\n";
    o += "  .long 0x19930522\n";
    o += "  .long " + std::to_string(states.size()) + "\n";
    o += states.empty() ? "  .long 0\n" : "  .long \"$stateUnwindMap$" + m + "\"@IMGREL\n";
    o += "  .long " + std::to_string(tries.size()) + "\n";
    if (tries.empty()) o += "  .long 0\n";
    else o += "  .long \"$tryMap$" + m + "\"@IMGREL\n";
    const std::vector<MsIpRow> ip = msIpTable();
    o += "  .long " + std::to_string(1 + ip.size()) + "\n";
    o += "  .long \"$ip2state$" + m + "\"@IMGREL\n";
    o += "  .long " + std::to_string(establisherOffset(msUnwindHelpSlot())) + "\n";
    o += "  .long 0\n";                     // no exception specification
    // EHFlags: compiled with /EHsc, and 4 for a noexcept function, which the runtime ends the program in.
    o += "  .long " + std::to_string(1 | (fn.isNoexcept() ? 4 : 0)) + "\n";

    // toState, then the action: a cleanup's funclet, or nothing.
    if (!states.empty()) o += "\"$stateUnwindMap$" + m + "\":\n";
    for (std::size_t k = 0; k < states.size(); k++) {
        o += "  .long " + std::to_string(states[k].toState) + "\n";
        if (states[k].action.empty()) o += "  .long 0\n";
        else o += "  .long " + a_->labelText(states[k].action) + "@IMGREL\n";
    }

    if (!tries.empty()) o += "\"$tryMap$" + m + "\":\n";
    for (std::size_t k = 0; k < tries.size(); k++) {
        o += "  .long " + std::to_string(tries[k].tryLow) + "\n";
        o += "  .long " + std::to_string(tries[k].tryHigh) + "\n";
        o += "  .long " + std::to_string(tries[k].catchHigh) + "\n";
        o += "  .long " + std::to_string(tries[k].handlers.size()) + "\n";
        o += "  .long \"$handlerMap$" + std::to_string(k) + "$" + m + "\"@IMGREL\n";
    }

    for (std::size_t k = 0; k < tries.size(); k++) {
        o += "\"$handlerMap$" + std::to_string(k) + "$" + m + "\":\n";
        for (std::size_t i = 0; i < tries[k].handlers.size(); i++) {
            const MsHandlerRow &h = tries[k].handlers[i];
            // 0x40 is HT_IsCatchAll and names no type; 0x08 is HT_IsReference,
            // which puts the object's address in the slot rather than a copy.
            o += "  .long ";
            o += h.descriptor.empty() ? "0x40\n"
                                      : std::to_string((h.byReference ? 8 : 0) |
                                                       (h.constPointer ? 1 : 0)) + "\n";
            if (h.descriptor.empty()) o += "  .long 0\n";
            else o += "  .long " + a_->labelText(h.descriptor) + "@IMGREL\n";
            o += "  .long " + std::to_string(h.objectSlot == 0
                                  ? 0 : establisherOffset(h.objectSlot)) + "\n";
            o += "  .long " + a_->labelText(h.funclet) + "@IMGREL\n";
            // dispFrame: the parent's saved frame pointer, [rsp+16]; cl 038H
            o += "  .long 56\n";
        }
    }

    // Where each state begins, in address order: the body's rows as walked,
    // then the funclets, each wholly inside its own handler state.
    o += "\"$ip2state$" + m + "\":\n";
    o += "  .long \"$LNbeg$" + m + "\"@IMGREL\n";
    o += "  .long -1\n";
    for (const MsIpRow &r : ip) {
        o += "  .long " + a_->labelText(r.label) + "@IMGREL\n";
        o += "  .long " + std::to_string(r.state) + "\n";
    }
    o += "  .text\n";
    out_ += o;
}

// **The five objects the Microsoft ABI wants per class with a vftable**, in
// GNU spelling.
void X86_64Linux::emitCoffClassRtti(const Program &program) {
    if (program.rtti.empty()) return;
    std::string &o = out_;

    // Every class named and every base its array lists, closed and deduplicated: a
    // base needs the full set of records even when nothing in this file names it.
    std::vector<const Type *> all;
    for (std::size_t i = 0; i < program.rtti.size(); i++) {
        int attributes = 0;
        for (const MicrosoftBaseClass &r : program.msRttiRowsOf(program.rtti[i], &attributes)) {
            bool had = false;
            for (std::size_t j = 0; j < all.size(); j++) if (all[j] == r.cls) had = true;
            if (!had) all.push_back(r.cls);
        }
    }

    std::set<std::string> bases;
    for (std::size_t i = 0; i < all.size(); i++) {
        MicrosoftRtti n;
        std::string why;
        if (!microsoftClassRttiNames(all[i], &n, &why)) continue;
        int attributes = 0;
        const std::vector<MicrosoftBaseClass> rows = program.msRttiRowsOf(all[i], &attributes);

        const std::string d = a_->labelText(n.descriptor);
        const std::string ar = a_->labelText(n.array);
        const std::string hi = a_->labelText(n.hierarchy);

        // **The descriptor is writable** - its spare word caches the undecorated name
        // __std_type_info_name makes - so `.data`, as cl and clang have it; the four
        // records below it are `.rdata$r`, and not `.data$r`.
        coffRecord(".data", d, 3, "dw");
        o += "  .quad \"??_7type_info@@6B@\"\n";
        o += "  .quad 0\n";
        o += "  .asciz \"" + n.decorated + "\"\n";
        msDescriptors_.insert(n.descriptor);

        // Where each class of the array sits inside this one, and what it is there: one record per
        // place and attributes, `??_R1BA@?0A@EA@I2@@8`, shared by every array that lists it.
        for (const MicrosoftBaseClass &r : rows) {
            if (!bases.insert(r.name).second) continue;
            MicrosoftRtti b;
            if (!microsoftClassRttiNames(r.cls, &b, &why)) continue;
            coffRecord(".rdata$r", a_->labelText(r.name), 2);
            o += "  .long " + a_->labelText(b.descriptor) + "@IMGREL\n";
            o += "  .long " + std::to_string(r.contained) + "\n";
            o += "  .long " + std::to_string(r.mdisp) + "\n";
            o += "  .long " + std::to_string(r.pdisp) + "\n";   // pdisp: -1 outside a virtual base
            o += "  .long " + std::to_string(r.vdisp) + "\n";
            o += "  .long " + std::to_string(r.attributes) + "\n";
            o += "  .long " + a_->labelText(b.hierarchy) + "@IMGREL\n";
        }

        coffRecord(".rdata$r", ar, 2);
        for (const MicrosoftBaseClass &r : rows) o += "  .long " + a_->labelText(r.name) + "@IMGREL\n";
        o += "  .long 0\n";

        coffRecord(".rdata$r", hi, 2);
        o += "  .long 0\n";
        o += "  .long " + std::to_string(attributes) + "\n";   // 1: a class here has two bases
        o += "  .long " + std::to_string(rows.size()) + "\n";
        o += "  .long " + ar + "@IMGREL\n";

        // The locator names itself, which is how the runtime recovers the image
        // base every other field is relative to. One per vftable, at its vfptr.
        std::vector<Program::MsLocator> locators;
        for (const Program::MsLocator &l : program.msLocators)
            if (l.cls == all[i]) locators.push_back(l);
        if (locators.empty()) locators.push_back(Program::MsLocator{ all[i], n.locator, 0 });
        for (const Program::MsLocator &l : locators) {
            const std::string lo = a_->labelText(l.name);
            coffRecord(".rdata$r", lo, 2);
            o += "  .long 1\n";
            o += "  .long " + std::to_string(l.offset) + "\n";   // the vfptr's offset in the object
            o += "  .long " + std::to_string(l.cdOffset) + "\n";
            o += "  .long " + d + "@IMGREL\n";
            o += "  .long " + hi + "@IMGREL\n";
            o += "  .long " + lo + "@IMGREL\n";
        }
        o += "  .text\n";
    }
}

void X86_64Linux::emitGlobal(const Global &g, Segment seg) {
    int size = g.type->size(target_);
    if (!g.isStatic && !(g.isInline && a_->weakBindsGlobal())) a_->globl(g.symbol);
    if (g.isInline) a_->weakDefinition(g.symbol);

    if (abi_.elfSymbolAttributes) {
        a_->objectType(g.symbol);
        a_->objectSize(g.symbol, size);
    }
    a_->align(g.align > objectAlign(g.type, target_) ? g.align : objectAlign(g.type, target_));
    // The word in front, where there is one: laid down after the alignment so
    // that it is the label - not the block - that ends up aligned, which is
    // what makes `vftable - 8` the locator the runtime reads.
    if (!g.prefixWord.empty()) a_->dataSym(g.prefixWord, 0);
    a_->defLabel(g.symbol);

    if (seg == Segment::Bss || seg == Segment::TlsBss) { a_->zero(size); return; }

    int at = 0;
    for (const GlobalPiece &p : g.init) {
        if (p.offset > at) a_->zero((p.offset - at));

        if (!p.symbol.empty()) {
            a_->dataSym(p.symbol, p.value);
            at = p.offset + p.size;
            continue;
        }

        switch (p.size) {
        case 1: a_->dataInt(1, p.value); break;
        case 2: a_->dataInt(2, p.value); break;
        case 4: a_->dataInt(4, p.value); break;
        default: a_->dataInt(8, p.value); break;
        }
        at = p.offset + p.size;
    }
    if (at < size) a_->zero((size - at));
}

void X86_64Linux::emitData(const Program &program) {
    bool rodataOpen = false;
    if (!program.strings.empty()) {
        a_->rodataSection();
        rodataOpen = true;

        for (const StringLit &s : program.strings) {
            a_->defLabel(s.label);
            a_->dataBytes(s.bytes);
        }
    }

    struct Bucket { Segment seg; bool alreadyOpen; };
    const Bucket order[] = {
        { Segment::Const, rodataOpen },

        { Segment::ConstRelocated, rodataOpen && !a_->hasRelro() },
        { Segment::Data,  false },
        { Segment::Bss,   false },
        { Segment::TlsData, false },
        { Segment::TlsBss, false },
    };
    for (const Bucket &b : order) {
        bool opened = b.alreadyOpen;
        for (const Global &g : program.globals) {
            if (segmentFor(g) != b.seg) continue;
            if (!opened) {
                if (b.seg == Segment::Const) a_->rodataSection();
                else if (b.seg == Segment::ConstRelocated) a_->relroSection();
                else if (b.seg == Segment::Data) a_->dataSection();
                else if (b.seg == Segment::Bss) a_->bssSection();
                else if (b.seg == Segment::TlsData) a_->tlsDataSection();
                else                             a_->tlsBssSection();
                opened = true;
            }
            emitGlobal(g, b.seg);
        }
    }
}

// **The `_ZTW` wrappers, as clang writes them**: one per external thread_local defined or reached here,
// hidden and weak in a COMDAT of its own (a `static` one's a local function); a defined object reached
// local-exec after its `_ZTH` where __tls_init builds it, another unit's initial-exec, its `_ZTH` weak.
void X86_64Linux::emitTlsWrappers(const Program &program) {
    std::string o, weak;
    for (const TlsWrapper &w : program.tlsWrappers) {
        const std::string name = tlsWrapperName(w.symbol), init = tlsInitName(w.symbol);
        if (w.internal) o += "  .text\n";
        else o += "  .section .text." + name + ",\"axG\",@progbits," + name + ",comdat\n  .hidden " + name +
                  "\n  .weak " + name + "\n";
        o += "  .p2align 4\n  .type " + name + ",@function\n" + name + ":\n  .cfi_startproc\n  push %rbp\n"
             "  .cfi_def_cfa_offset 16\n  .cfi_offset %rbp, -16\n  mov %rsp, %rbp\n  .cfi_def_cfa_register %rbp\n";
        if (w.definedHere) {
            if (w.dynamicInit) o += "  call " + init + "\n";
            o += "  mov %fs:0, %rax\n  lea " + w.symbol + "@TPOFF(%rax), %rax\n";
        } else {
            o += "  mov " + init + "@GOTPCREL(%rip), %rax\n  test %rax, %rax\n  je .L.ready." + name + "\n  call " +
                 init + "@PLT\n.L.ready." + name + ":\n  mov " + w.symbol + "@GOTTPOFF(%rip), %rcx\n  mov %fs:0, %rax\n"
                 "  add %rcx, %rax\n";
            weak += "  .weak " + init + "\n";
        }
        o += "  pop %rbp\n  .cfi_def_cfa %rsp, 8\n  ret\n  .cfi_endproc\n  .size " + name + ", .-" + name + "\n";
    }
    // The `_ZTH` aliases: `__tls_init` under the name the wrappers call, global for an external object.
    for (const TlsWrapper &w : program.tlsWrappers) {
        if (!w.definedHere || !w.dynamicInit) continue;
        const std::string init = tlsInitName(w.symbol);
        if (!w.internal) o += "  .globl " + init + "\n";
        o += "  .type " + init + ",@function\n" + init + " = " + program.tlsInitFunction + "\n";
    }
    out_ += o + weak;
}

// The four objects a Microsoft `throw` hands the runtime, spelled for GNU-as:
// the type descriptor, one catchable type, the array listing it, and the
// ThrowInfo itself.
void X86_64Linux::emitCoffThrowInfo(const Program &program) {
    if (program.msThrows.empty()) return;
    std::string &o = out_;
    std::set<std::string> catchables, arrays;

    for (std::size_t i = 0; i < program.msThrows.size(); i++) {
        const MicrosoftThrow &n = program.msThrows[i];
        for (std::size_t k = 0; k < n.catchables.size(); k++) {
            const MicrosoftThrow::Catchable &c = n.catchables[k];
            if (msDescriptors_.insert(c.descriptor).second) {
                coffRecord(".data", a_->labelText(c.descriptor), 3, "dw");
                o += "  .quad \"??_7type_info@@6B@\"\n";
                o += "  .quad 0\n";
                o += "  .asciz \"" + c.decorated + "\"\n";
            }
            if (!n.thrown || !catchables.insert(c.name).second) continue;
            coffRecord(".xdata$x", a_->labelText(c.name), 2);
            o += "  .long " + std::string(c.simple ? "1" : "0") + "\n";   // properties
            o += "  .long " + a_->labelText(c.descriptor) + "@IMGREL\n";
            o += "  .long " + std::to_string(c.mdisp) + "\n";          // mdisp
            o += "  .long -1\n";                                        // pdisp: no vbtable
            o += "  .long 0\n";                                         // vdisp
            o += "  .long " + std::to_string(c.size) + "\n";           // sizeOrOffset
            if (c.copyCtor.empty()) o += "  .long 0\n";                 // copyFunction
            else o += "  .long " + a_->labelText(c.copyCtor) + "@IMGREL\n";
        }
        if (!n.thrown) continue;
        const std::string ar = a_->labelText(n.array);
        // One array per name: two ThrowInfos - `int *` and `const int *` - share `_CTA2PEAH` (1.28).
        if (arrays.insert(n.array).second) {
            coffRecord(".xdata$x", ar, 2);
            o += "  .long " + std::to_string(n.catchables.size()) + "\n";
            for (std::size_t k = 0; k < n.catchables.size(); k++)
                o += "  .long " + a_->labelText(n.catchables[k].name) + "@IMGREL\n";
        }
        coffRecord(".xdata$x", a_->labelText(n.info), 2);
        o += "  .long " + std::string(n.isConst ? "1" : "0") + "\n";     // attributes
        if (n.destructor.empty()) o += "  .long 0\n";                   // pmfnUnwind
        else o += "  .long " + a_->labelText(n.destructor) + "@IMGREL\n";
        o += "  .long 0\n";                                             // pForwardCompat
        o += "  .long " + ar + "@IMGREL\n";
    }
}

// **Each record is a COMDAT of its own, and public**, as cl writes them: a plain `.rdata$r` is
// private to its object, so every unit that named a type kept a copy and the linker had nothing to fold on.
// `discard` is IMAGE_COMDAT_SELECT_ANY, the choice functionBegin makes for an inline function; the `.globl` is what lets one unit's copy stand for another's.
void X86_64Linux::coffRecord(const char *section, const std::string &label,
                             int p2align, const char *flags) {
    out_ += std::string("  .section ") + section + ",\"" + flags + "\",discard," + label + "\n";
    out_ += "  .globl " + label + "\n";
    out_ += "  .p2align " + std::to_string(p2align) + "\n";
    out_ += label + ":\n";
}

void X86_64Linux::run(const Program &program) {
    // The Microsoft RTTI records, where this generator serves that target.
    // The MASM path emits its own in the same place and for the same reason:
    // no other target has anything like them.
    if (target_.microsoftNames() && !emitsOwnRtti()) {
        emitCoffClassRtti(program);
        emitCoffThrowInfo(program);
    }

    std::vector<std::string> defined;
    for (const Function &fn : program.functions) defined.push_back(fn.symbol());
    for (const Global &g : program.globals) defined.push_back(g.symbol);
    for (const StringLit &s : program.strings) defined.push_back(s.label);
    a_->predefine(defined);
    definedHere_.clear();
    definedHere_.insert(defined.begin(), defined.end());
    fromData_.clear();
    for (const Global &g : program.globals)
        for (const GlobalPiece &p : g.init)
            if (!p.symbol.empty()) fromData_.insert(p.symbol);

    if (const Source *src = lineSource()) {
        const std::vector<std::string> &names = src->files();
        for (std::size_t i = 0; i < names.size(); i++)
            a_->fileEntry(static_cast<int>(i) + 1, target_.microsoftNames()
                                                       ? codeViewPath(compDir(), names[i]) : names[i]);
    }

    emitData(program);
    finishChunk();
    for (const Function &fn : program.functions) bodies_[fn.symbol()] = &fn;
    if (inliner_) inliner_->summarize(program);
    for (const Function &fn : program.functions) emit(fn);
    if (program.usesFlagExchange) {
        a_->flagExchange();
        finishChunk();
    }
    for (const std::string &helper : program.atomicHelpers) {
        a_->atomicHelper(helper);
        finishChunk();
    }
    if (!program.initFunction.empty()) {
        a_->initialiserEntry(program.initFunction, program.usesDsoHandle);
        finishChunk();
    }
    if (!program.tlsInitFunction.empty() && target_.microsoftNames()) {
        a_->tlsInitialiserEntry(program.tlsInitFunction);
        finishChunk();
    }
    if (!target_.microsoftNames() && !program.tlsWrappers.empty()) {
        atOutput([this, &program] { emitTlsWrappers(program); });
        finishChunk();
    }

    if (lineSource() != nullptr && writesDwarf()) {
        for (const Global &g : program.globals) {
            // A thread_local has no address the records could hold: not described yet.
            if (g.isThreadLocal) continue;
            DwarfGlobal dg;
            dg.name = g.name;
            dg.symbol = g.symbol;
            dg.type = g.type;
            dg.external = !g.isStatic;
            dwarfGlobals_.push_back(dg);
        }
        for (DwarfFunction &d : dwarfFns_) d.inlined = d.funclet == 0 && inlined_.count(d.plainSymbol) != 0;
        writeDebug(dwarfFns_, dwarfGlobals_);
        finishChunk();
    }

    a_->finishText(chunks_);
    a_->preamble(sink_);
    for (const std::string &chunk : chunks_) sink_ << chunk;
    // After every function, so the .pdata the linker sees is in address order.
    sink_ << funcletPdata_;
    a_->postamble(sink_);
}

// **Microsoft's tools read CodeView and nothing else**: link.exe drops DWARF from a COFF object.
// MasmCodeGen writes the same CodeView in GRIDE's masm's words (1.29).
void X86_64Linux::writeDebug(const std::vector<DwarfFunction> &fns,
                             const std::vector<DwarfGlobal> &globals) {
    // The object's name plain: S_OBJNAME's writer escapes it (it was escaped twice until 1.29).
    if (target_.microsoftNames())
        writeCodeView(out_, target_, CodeViewLanguage::Cpp,
                      codeViewPath(compDir(), lineSource()->files().front() + ".obj", false), fns, globals,
                      [this](const std::string &s) { return a_->labelText(s); });
    else
        writeDwarf(out_, kElfDwarf, target_, lineSource()->files().front(), compDir(), fns, globals);
}
