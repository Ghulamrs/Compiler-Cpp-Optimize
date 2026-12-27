// **Loops taken two vectors a turn** at -O2: `for (; i < n; i++) a[i + c] = e;` and `s += e`, e over elements one
// apart and values the loop leaves alone, sixteen bytes an instruction (SSE2, which every x86-64 has). The loop as
// written follows and does the elements left over - and all of them where the count is short, or where a run-time test
// finds the elements stored overlapping what is read.

#include "X86_64Linux.h"

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace {

const Expr &bare(const Expr &e) {
    const Expr *p = &e;
    while (const Cast *c = dynamic_cast<const Cast *>(p)) p = &c->value();
    return *p;
}

bool constant(const Expr &e, long long &v) {
    const Num *n = dynamic_cast<const Num *>(&bare(e));
    if (n == nullptr || n->type() == nullptr || !n->type()->isInteger()) return false;
    v = n->value();
    return true;
}

// The same expression, written twice.
bool same(const Expr &a, const Expr &b) {
    if (&a == &b) return true;
    if (a.type() != b.type()) return false;
    if (const Num *x = dynamic_cast<const Num *>(&a)) {
        const Num *y = dynamic_cast<const Num *>(&b);
        return y != nullptr && x->value() == y->value() && x->dvalue() == y->dvalue();
    }
    if (const Var *x = dynamic_cast<const Var *>(&a)) {
        const Var *y = dynamic_cast<const Var *>(&b);
        return y != nullptr && x->isLocal() == y->isLocal() &&
               (x->isLocal() ? x->offset() == y->offset() : x->symbol() == y->symbol());
    }
    if (const Cast *x = dynamic_cast<const Cast *>(&a)) {
        const Cast *y = dynamic_cast<const Cast *>(&b);
        return y != nullptr && same(x->value(), y->value());
    }
    if (const Unary *x = dynamic_cast<const Unary *>(&a)) {
        const Unary *y = dynamic_cast<const Unary *>(&b);
        return y != nullptr && x->op() == y->op() && same(x->operand(), y->operand());
    }
    if (const Binary *x = dynamic_cast<const Binary *>(&a)) {
        const Binary *y = dynamic_cast<const Binary *>(&b);
        return y != nullptr && x->op() == y->op() && same(x->lhs(), y->lhs()) && same(x->rhs(), y->rhs());
    }
    if (const MemberAccess *x = dynamic_cast<const MemberAccess *>(&a)) {
        const MemberAccess *y = dynamic_cast<const MemberAccess *>(&b);
        return y != nullptr && x->offset() == y->offset() && same(x->object(), y->object());
    }
    return false;
}

// The variable whose storage an lvalue is part of, or null where a pointer says where it is.
const Var *objectOf(const Expr &lvalue) {
    const Expr *e = &lvalue;
    for (;;) {
        if (const MemberAccess *m = dynamic_cast<const MemberAccess *>(e)) { e = &m->object(); continue; }
        if (const Unary *u = dynamic_cast<const Unary *>(e)) {
            if (u->op() != '*') return nullptr;
            e = &u->operand();
            for (;;) {
                if (const Cast *c = dynamic_cast<const Cast *>(e)) { e = &c->value(); continue; }
                const Binary *b = dynamic_cast<const Binary *>(e);
                if (b == nullptr || (b->op() != BinOp::Add && b->op() != BinOp::Sub)) break;
                e = &b->lhs();
            }
            const Type *t = e->type();
            if (t == nullptr || !t->isArray()) return nullptr;
            continue;
        }
        return dynamic_cast<const Var *>(e);
    }
}

bool apart(const Expr &a, const Expr &b) {
    const Var *x = objectOf(a), *y = objectOf(b);
    if (x == nullptr || y == nullptr) return false;
    return x->isLocal() != y->isLocal() || (x->isLocal() ? x->offset() != y->offset() : x->symbol() != y->symbol());
}

// The one expression a function returns, where that is all it does.
const Expr *soleReturn(const Function &fn) {
    const Stmt *s = &fn.body();
    while (const Block *b = dynamic_cast<const Block *>(s)) {
        if (b->body().size() != 1) return nullptr;
        s = b->body()[0].get();
    }
    const Return *r = dynamic_cast<const Return *>(s);
    return r != nullptr && r->hasValue() ? &r->value() : nullptr;
}

}

class LoopVectorizer {
public:
    explicit LoopVectorizer(X86_64Linux &g) : g_(g), target_(g.target_), ms_(g.abi_.positional) {}
    bool plan(const For &n);
    void write();

private:
    // What a vector holds: four whole numbers of 32 bits, four floats, two doubles, or elements moved as they are.
    enum Lane { Word, Single, Double, Raw };
    // The arguments standing for the parameters of a function read in place, and what was read in place around it.
    struct Env { std::map<int, const Expr *> args; const Env *outer = nullptr; };
    struct Stream { const Expr *element; int size; bool sure; int temp; std::string reg; };
    struct Fixed { const Expr *value; int temp; std::string reg; };

    X86_64Linux &g_;
    const Target &target_;
    const bool ms_;
    Lane lane_ = Word;
    int lanes_ = 4;
    const Var *counter_ = nullptr;
    const Expr *limit_ = nullptr;
    bool inclusive_ = false;
    const Var *sum_ = nullptr;
    const Expr *value_ = nullptr;
    bool stores_ = false;
    std::vector<Stream> streams_;            // the one stored to first, where there is one
    std::vector<Fixed> fixed_;
    std::vector<const Expr *> cells_;        // memory read once, before the loop
    int temps_ = 0, arms_ = 0, inside_ = 0;
    bool emit_ = false;
    int shift_ = 0;

    std::string xmm(int k) const { return "%xmm" + std::to_string(k); }
    int sumReg() const { return temps_; }
    void ins(const char *m, const Op &a, const Op &b) { g_.a_->ins(m, a, b); }
    bool x87(const Type *t) const { return t->isX87(target_); }
    bool whole(const Type *t, int size) const { return t != nullptr && t->isInteger() && t->size(target_) == size; }
    bool laneType(const Type *t) const {
        if (t == nullptr) return false;
        if (lane_ == Word) return whole(t, 4);
        return t->isFloating() && !x87(t) && g_.genKind(t) == (lane_ == Single ? Kind::Float : Kind::Double);
    }
    bool taken(int offset) const { return g_.addressed().count(offset) != 0; }
    bool plainLocal(const Var *v) const {
        return v != nullptr && v->isLocal() && v->type() != nullptr && v->type()->isInteger() && !taken(v->offset());
    }

    bool place(const Expr &e, std::vector<const Expr *> &cells) const;
    bool fixed(const Expr &e, std::vector<const Expr *> &cells) const;
    bool linear(const Expr &e, long long &step, std::vector<const Expr *> &cells) const;
    bool keep(const std::vector<const Expr *> &cells);
    int stream(const Expr &e);
    int hold(const Expr &e);
    Op element(int k) const;
    bool raw(const Expr &e);
    bool expr(const Expr &e, int d, const Env *env);
    bool pair(const char *op, const Binary &b, int d, const Env *env);
    bool call(const Call &c, int d, const Env *env);
    bool pick(const Expr &cond, const Expr &a, const Expr &b, int d, const Env *env);
    static bool chooses(const Expr &e);
    bool times(const Binary &b, int d, const Env *env);
    bool counted(const For &n);
    bool body(const For &n);
    void turn(int shift);
    void spread(const std::string &x, int size);
    void slot(int temp, const std::string &into) { ins("mov", g_.tempSlot(temp), reg(into)); }
};

// An lvalue at the same address every turn.
bool LoopVectorizer::place(const Expr &e, std::vector<const Expr *> &cells) const {
    if (const Var *v = dynamic_cast<const Var *>(&e)) return !v->isThreadLocal();
    if (const Unary *u = dynamic_cast<const Unary *>(&e)) return u->op() == '*' && fixed(u->operand(), cells);
    if (const MemberAccess *m = dynamic_cast<const MemberAccess *>(&e)) return !m->isBitField() && place(m->object(), cells);
    return false;
}

// A value the loop does not change, whose working out cannot fail; the memory it reads is added to `cells`.
bool LoopVectorizer::fixed(const Expr &e, std::vector<const Expr *> &cells) const {
    const Type *t = e.type();
    if (t == nullptr || (t->isFloating() && x87(t))) return false;
    if (dynamic_cast<const Num *>(&e) != nullptr || dynamic_cast<const StrLit *>(&e) != nullptr) return true;
    if (const Cast *c = dynamic_cast<const Cast *>(&e)) return !t->isStructOrUnion() && fixed(c->value(), cells);
    if (const Binary *b = dynamic_cast<const Binary *>(&e)) {
        switch (b->op()) {
        case BinOp::Add: case BinOp::Sub: case BinOp::Mul: case BinOp::Shl: case BinOp::Shr:
        case BinOp::BitAnd: case BinOp::BitOr: case BinOp::BitXor:
            return fixed(b->lhs(), cells) && fixed(b->rhs(), cells);
        default: return false;
        }
    }
    const Unary *u = dynamic_cast<const Unary *>(&e);
    if (u != nullptr && u->op() != '*') {
        if (u->op() == '&') return place(u->operand(), cells);
        return (u->op() == '-' || u->op() == '~') && fixed(u->operand(), cells);
    }
    const Var *v = dynamic_cast<const Var *>(&e);
    if (v == nullptr && u == nullptr && dynamic_cast<const MemberAccess *>(&e) == nullptr) return false;
    if (t->isArray() || t->kind() == Kind::Function) return place(e, cells);
    if (!t->isInteger() && !t->isPointer() && !t->isFloating()) return false;
    if (v != nullptr && v->isLocal())
        return v->offset() != counter_->offset() && (sum_ == nullptr || v->offset() != sum_->offset()) && !taken(v->offset());
    if (!place(e, cells)) return false;
    cells.push_back(&e);
    return true;
}

// `fixed + step * counter`, in arithmetic that cannot wrap where the counter does not.
bool LoopVectorizer::linear(const Expr &e, long long &step, std::vector<const Expr *> &cells) const {
    std::vector<const Expr *> read;
    step = 0;
    if (fixed(e, read)) { cells.insert(cells.end(), read.begin(), read.end()); return true; }
    const Type *t = e.type();
    if (t == nullptr) return false;
    if (const Var *v = dynamic_cast<const Var *>(&e)) {
        step = 1;
        return v->isLocal() && v->offset() == counter_->offset();
    }
    if (!t->isInteger() && !t->isPointer()) return false;
    const int size = t->size(target_);
    if (const Cast *c = dynamic_cast<const Cast *>(&e)) {
        const Type *f = c->value().type();
        if (f == nullptr || (!f->isInteger() && !f->isPointer())) return false;
        const int from = f->size(target_);
        const Var *v = dynamic_cast<const Var *>(&c->value());
        const bool keeps = from == 8 ? size == 8
                                     : from == 4 && (f->isSigned(target_) ? size == 8 || (size == 4 && t->isSigned(target_))
                                                                          : size == 8 && v != nullptr);
        return keeps && linear(c->value(), step, cells);
    }
    const Binary *b = dynamic_cast<const Binary *>(&e);
    if (b == nullptr || (size != 8 && !(size == 4 && t->isSigned(target_)))) return false;
    long long l = 0, r = 0, k = 0;
    switch (b->op()) {
    case BinOp::Add: case BinOp::Sub:
        if (!linear(b->lhs(), l, cells) || !linear(b->rhs(), r, cells)) return false;
        step = b->op() == BinOp::Add ? l + r : l - r;
        return true;
    case BinOp::Mul: case BinOp::Shl:
        if (!constant(b->rhs(), k) || k < 0 || k > (b->op() == BinOp::Mul ? 1 << 20 : 20) || !linear(b->lhs(), l, cells)) return false;
        step = b->op() == BinOp::Mul ? l * k : l * (1LL << k);
        return step > -(1LL << 40) && step < (1LL << 40);
    default: return false;
    }
}

bool LoopVectorizer::keep(const std::vector<const Expr *> &cells) {
    if (!cells.empty() && arms_ > 0) return false;     // read only where the arm is taken
    for (const Expr *c : cells) {
        bool known = false;
        for (const Expr *k : cells_) known = known || same(*k, *c);
        if (!known) cells_.push_back(c);
    }
    return true;
}

// The number of the elements e is one of, or -1 where it is not one of any.
int LoopVectorizer::stream(const Expr &e) {
    const Unary *u = dynamic_cast<const Unary *>(&e);
    const Type *t = e.type();
    if (u == nullptr || u->op() != '*' || t == nullptr || !(t->isArithmetic() || t->isPointer()) || (t->isFloating() && x87(t))) return -1;
    for (std::size_t k = 0; k < streams_.size(); k++)
        if (same(*streams_[k].element, e)) {
            if (arms_ == 0) streams_[k].sure = true;
            return static_cast<int>(k);
        }
    if (emit_) return -1;
    std::vector<const Expr *> cells;
    long long step = 0;
    if (!linear(u->operand(), step, cells) || step != t->size(target_) || !keep(cells)) return -1;
    streams_.push_back(Stream{&e, t->size(target_), arms_ == 0, 0, std::string()});
    return static_cast<int>(streams_.size()) - 1;
}

// The number of the register a value the loop leaves alone is held in, or -1.
int LoopVectorizer::hold(const Expr &e) {
    for (std::size_t k = 0; k < fixed_.size(); k++) if (same(*fixed_[k].value, e)) return static_cast<int>(k);
    if (emit_) return -1;
    std::vector<const Expr *> cells;
    if (!fixed(e, cells) || !keep(cells)) return -1;
    fixed_.push_back(Fixed{&e, 0, std::string()});
    return static_cast<int>(fixed_.size()) - 1;
}

Op LoopVectorizer::element(int k) const {
    const Stream &s = streams_[k];
    return memIndexed(shift_ * s.size, shift_ != 0, Str(s.reg), "%rcx", s.size);
}

// Elements as they are, into xmm0: other elements of that size, or one value.
bool LoopVectorizer::raw(const Expr &e) {
    const int size = streams_[0].size;
    const Expr *p = &e;
    temps_ = std::max(temps_, 1);
    for (;;) {
        const Type *t = p->type();
        if (t == nullptr || !(t->isInteger() || t->isPointer()) || t->size(target_) < size) return false;
        if (t->size(target_) == size) {
            const int k = stream(*p);
            if (k >= 0) { if (emit_) ins("movdqu", element(k), reg("%xmm0")); return true; }
            const int h = hold(*p);
            if (h >= 0) { if (emit_) ins("movdqa", reg(fixed_[h].reg), reg("%xmm0")); return true; }
        }
        const Cast *c = dynamic_cast<const Cast *>(p);
        if (c == nullptr) return false;
        p = &c->value();
    }
}

// e in every lane of xmm d, the registers above it free: false where the lanes cannot hold just what the loop as
// written would work out. The first walk, emit_ off, only asks.
bool LoopVectorizer::expr(const Expr &e, int d, const Env *env) {
    const Type *t = e.type();
    if (d > 10 || t == nullptr || !t->isArithmetic()) return false;
    temps_ = std::max(temps_, d + 1);
    const std::string x = xmm(d), x1 = xmm(d + 1);

    if (const Var *v = dynamic_cast<const Var *>(&e))
        if (env != nullptr && v->isLocal()) {
            const std::map<int, const Expr *>::const_iterator a = env->args.find(v->offset());
            return a != env->args.end() && expr(*a->second, d, env->outer);
        }
    if (env == nullptr || dynamic_cast<const Num *>(&e) != nullptr) {
        if (laneType(t)) {
            const int h = hold(e);
            if (h >= 0) { if (emit_) ins("movdqa", reg(fixed_[h].reg), reg(x)); return true; }
        }
        const int k = lane_ == Word ? (t->isInteger() && t->size(target_) <= 4 ? stream(e) : -1) : laneType(t) ? stream(e) : -1;
        if (k >= 0) {
            if (!emit_) return true;
            const int size = streams_[k].size;
            if (lane_ != Word) ins("movups", element(k), reg(x));
            else if (size == 4) ins("movdqu", element(k), reg(x));
            else {
                // widened as its type says: doubled into the upper half and shifted down
                if (size == 2) ins("movq", element(k), reg(x));
                else { ins("movd", element(k), reg(x)); ins("punpcklbw", reg(x), reg(x)); }
                ins("punpcklwd", reg(x), reg(x));
                ins(t->isSigned(target_) ? "psrad" : "psrld", imm(size == 2 ? 16 : 24), reg(x));
            }
            return true;
        }
    }
    if (const Call *c = dynamic_cast<const Call *>(&e)) return call(*c, d, env);
    if (!laneType(t)) return false;
    if (const Unary *u = dynamic_cast<const Unary *>(&e)) {
        const Expr *c = nullptr, *a = nullptr, *b = nullptr;
        if (X86_64Linux::chosenLvalues(*u, c, a, b)) return lane_ == Word && pick(*c, *a, *b, d, env);
        if (u->op() != '-' || !expr(u->operand(), d, env)) return false;
        temps_ = std::max(temps_, d + 2);
        if (!emit_) return true;
        if (lane_ == Word) {
            ins("pxor", reg(x1), reg(x1));
            ins("psubd", reg(x), reg(x1));
            ins("movdqa", reg(x1), reg(x));
        } else {
            ins("pcmpeqd", reg(x1), reg(x1));
            ins(lane_ == Single ? "pslld" : "psllq", imm(lane_ == Single ? 31 : 63), reg(x1));
            ins("pxor", reg(x1), reg(x));
        }
        return true;
    }
    if (const Conditional *q = dynamic_cast<const Conditional *>(&e)) return lane_ == Word && pick(q->cond(), q->thenArm(), q->elseArm(), d, env);
    if (const Cast *c = dynamic_cast<const Cast *>(&e)) {
        // int and unsigned are the same lanes; a narrower element came widened as its own type says
        const Type *f = c->value().type();
        if (f == nullptr) return false;
        if (lane_ != Word) return laneType(f) && expr(c->value(), d, env);
        return f->isInteger() && f->size(target_) <= 4 && expr(c->value(), d, env);
    }
    const Binary *b = dynamic_cast<const Binary *>(&e);
    if (b == nullptr) return false;
    if (lane_ != Word) {
        const bool s = lane_ == Single;
        switch (b->op()) {
        case BinOp::Add: return pair(s ? "addps" : "addpd", *b, d, env);
        case BinOp::Sub: return pair(s ? "subps" : "subpd", *b, d, env);
        case BinOp::Mul: return pair(s ? "mulps" : "mulpd", *b, d, env);
        case BinOp::Div: return pair(s ? "divps" : "divpd", *b, d, env);
        default: return false;
        }
    }
    switch (b->op()) {
    case BinOp::Add: return pair("paddd", *b, d, env);
    case BinOp::Sub: return pair("psubd", *b, d, env);
    case BinOp::BitAnd: return pair("pand", *b, d, env);
    case BinOp::BitOr: return pair("por", *b, d, env);
    case BinOp::BitXor: return pair("pxor", *b, d, env);
    case BinOp::Mul: return times(*b, d, env);
    case BinOp::Shl: case BinOp::Shr: {
        long long k = 0;
        const Type *l = b->lhs().type();
        if (!constant(b->rhs(), k) || k < 0 || k > 31 || !whole(l, 4) || !expr(b->lhs(), d, env)) return false;
        if (emit_ && k != 0) ins(b->op() == BinOp::Shl ? "pslld" : l->isSigned(target_) ? "psrad" : "psrld", imm(k), reg(x));
        return true;
    }
    default: return false;
    }
}

bool LoopVectorizer::pair(const char *op, const Binary &b, int d, const Env *env) {
    if (!laneType(b.lhs().type()) || !laneType(b.rhs().type()) || !expr(b.lhs(), d, env)) return false;
    // a value held in a register is used where it is
    if (env == nullptr || dynamic_cast<const Num *>(&b.rhs()) != nullptr) {
        const int h = hold(b.rhs());
        if (h >= 0) { if (emit_) ins(op, reg(fixed_[h].reg), reg(xmm(d))); return true; }
    }
    if (!expr(b.rhs(), d + 1, env)) return false;
    if (emit_) ins(op, reg(xmm(d + 1)), reg(xmm(d)));
    return true;
}

// abs and fabs, and a function of the file that is one expression: that expression.
bool LoopVectorizer::call(const Call &c, int d, const Env *env) {
    if (c.callee() != nullptr || c.isVariadic() || !laneType(c.type())) return false;
    const std::string x = xmm(d), x1 = xmm(d + 1);
    const auto found = g_.bodies_.find(c.symbol());
    if (found == g_.bodies_.end()) {
        if (c.args().size() != 1 || !laneType(c.args()[0]->type())) return false;
        const bool isAbs = lane_ == Word && c.symbol() == "abs" && c.type()->isSigned(target_), isFabs = lane_ == Double && c.symbol() == "fabs";
        if ((!isAbs && !isFabs) || !expr(*c.args()[0], d, env)) return false;
        temps_ = std::max(temps_, d + 2);
        if (!emit_) return true;
        if (isAbs) {
            ins("movdqa", reg(x), reg(x1));
            ins("psrad", imm(31), reg(x1));
            ins("pxor", reg(x1), reg(x));
            ins("psubd", reg(x1), reg(x));
        } else {
            ins("pcmpeqd", reg(x1), reg(x1));
            ins("psrlq", imm(1), reg(x1));
            ins("pand", reg(x1), reg(x));
        }
        return true;
    }
    const Function &fn = *found->second;
    const Expr *result = soleReturn(fn);
    if (result == nullptr || inside_ > 8 || fn.isVariadic() || fn.params().size() != c.args().size() || !laneType(fn.returns()) ||
        !laneType(result->type()) || touchesVolatile(fn.body()))
        return false;
    Env inner;
    inner.outer = env;
    for (std::size_t k = 0; k < fn.params().size(); k++) {
        if (!laneType(fn.params()[k].type) || !laneType(c.args()[k]->type())) return false;
        inner.args[fn.params()[k].offset] = c.args()[k].get();
    }
    inside_++;
    const bool ok = expr(*result, d, &inner);
    inside_--;
    return ok;
}

bool LoopVectorizer::chooses(const Expr &e) {
    const Expr &x = bare(e), *c = nullptr, *a = nullptr, *b = nullptr;
    const Unary *u = dynamic_cast<const Unary *>(&x);
    return dynamic_cast<const Conditional *>(&x) != nullptr || (u != nullptr && X86_64Linux::chosenLvalues(*u, c, a, b));
}

// c ? a : b as (a & m) | (b & ~m), m the comparison in every bit of its lane.
bool LoopVectorizer::pick(const Expr &cond, const Expr &a, const Expr &b, int d, const Env *env) {
    const Binary *c = dynamic_cast<const Binary *>(&bare(cond));
    if (c == nullptr || !whole(c->lhs().type(), 4) || !whole(c->rhs().type(), 4)) return false;
    const Expr *first = &c->lhs(), *second = &c->rhs(), *yes = &a, *no = &b;
    switch (c->op()) {
    case BinOp::Gt: case BinOp::Eq: break;
    case BinOp::Lt: std::swap(first, second); break;
    case BinOp::Le: case BinOp::Ne: std::swap(yes, no); break;
    case BinOp::Ge: std::swap(first, second); std::swap(yes, no); break;
    default: return false;
    }
    const bool equality = c->op() == BinOp::Eq || c->op() == BinOp::Ne;
    // an unsigned comparison is a signed one of the two with their top bits turned over
    const bool over = !equality && !(c->lhs().type()->isSigned(target_) && c->rhs().type()->isSigned(target_));
    // an arm that chooses in its turn goes first, while the registers above it are free
    const Expr *deep = chooses(*no) ? no : chooses(*yes) ? yes : nullptr;
    const auto arm = [&](const Expr &e, int at) { arms_++; const bool ok = expr(e, at, env); arms_--; return ok; };
    if (deep != nullptr && !arm(*deep, d)) return false;
    const int m = deep != nullptr ? d + 1 : d;
    const std::string mask = xmm(m), x1 = xmm(m + 1), x2 = xmm(m + 2);

    if (!expr(*first, m, env)) return false;
    const int h = !over && (env == nullptr || dynamic_cast<const Num *>(second) != nullptr) ? hold(*second) : -1;
    if (h < 0 && !expr(*second, m + 1, env)) return false;
    temps_ = std::max(temps_, m + (over ? 3 : 2));
    if (emit_) {
        if (over) {
            ins("pcmpeqd", reg(x2), reg(x2));
            ins("pslld", imm(31), reg(x2));
            ins("pxor", reg(x2), reg(mask));
            ins("pxor", reg(x2), reg(x1));
        }
        ins(equality ? "pcmpeqd" : "pcmpgtd", reg(h >= 0 ? fixed_[h].reg : x1), reg(mask));
    }
    if (deep == nullptr) {
        if (!arm(*yes, m + 1)) return false;
        if (emit_) ins("pand", reg(mask), reg(x1));
        if (!arm(*no, m + 2)) return false;
        if (!emit_) return true;
        ins("pandn", reg(x2), reg(mask));
        ins("por", reg(x1), reg(mask));
        return true;
    }
    if (!arm(deep == no ? *yes : *no, m + 1)) return false;
    if (!emit_) return true;
    const std::string x = xmm(d);
    ins("pand", reg(mask), reg(deep == no ? x1 : x));
    ins("pandn", reg(deep == no ? x : x1), reg(mask));
    if (deep == no) ins("por", reg(x1), reg(mask));
    ins(deep == no ? "movdqa" : "por", reg(mask), reg(x));
    return true;
}

bool LoopVectorizer::times(const Binary &b, int d, const Env *env) {
    const std::string x = xmm(d), x1 = xmm(d + 1), x2 = xmm(d + 2), x3 = xmm(d + 3);
    // two short elements: their words with a zero word above each, and pmaddwd's sum of products is the product
    int k[2] = { -1, -1 };
    for (int i = 0; i < 2 && env == nullptr; i++) {
        const Expr &s = bare(i == 0 ? b.lhs() : b.rhs());
        if (whole(s.type(), 2) && s.type()->isSigned(target_)) k[i] = stream(s);
    }
    if (k[0] >= 0 && k[1] >= 0) {
        temps_ = std::max(temps_, d + 3);
        if (!emit_) return true;
        ins("pxor", reg(x2), reg(x2));
        for (int i = 0; i < 2; i++) {
            ins("movq", element(k[i]), reg(i == 0 ? x : x1));
            ins("punpcklwd", reg(x2), reg(i == 0 ? x : x1));
        }
        ins("pmaddwd", reg(x1), reg(x));
        return true;
    }
    // the low 32 bits of each product, from the two 32 by 32 to 64 multiplications SSE2 has
    if (!whole(b.lhs().type(), 4) || !whole(b.rhs().type(), 4) || !expr(b.lhs(), d, env) || !expr(b.rhs(), d + 1, env)) return false;
    temps_ = std::max(temps_, d + 4);
    if (!emit_) return true;
    ins("movdqa", reg(x), reg(x2));
    ins("pmuludq", reg(x1), reg(x2));
    ins("psrlq", imm(32), reg(x));
    ins("psrlq", imm(32), reg(x1));
    ins("pmuludq", reg(x1), reg(x));
    ins("pcmpeqd", reg(x3), reg(x3));
    ins("psrlq", imm(32), reg(x3));
    ins("pand", reg(x3), reg(x2));
    ins("psllq", imm(32), reg(x));
    ins("por", reg(x2), reg(x));
    return true;
}

// `i < n`, `i <= n` or `i != n`, and `i++`: i a local of four or eight bytes nothing points at.
bool LoopVectorizer::counted(const For &n) {
    if (n.cond() == nullptr || n.step() == nullptr) return false;
    const Binary *c = dynamic_cast<const Binary *>(n.cond());
    if (c == nullptr) return false;
    const bool turned = c->op() == BinOp::Gt || c->op() == BinOp::Ge;
    const Expr &left = turned ? c->rhs() : c->lhs();
    limit_ = turned ? &c->lhs() : &c->rhs();
    counter_ = dynamic_cast<const Var *>(&left);
    if (!plainLocal(counter_)) return false;
    const int size = counter_->type()->size(target_);
    const Type *t = limit_->type();
    if ((size != 4 && size != 8) || !whole(t, size) || t->isSigned(target_) != counter_->type()->isSigned(target_)) return false;
    inclusive_ = c->op() == BinOp::Le || c->op() == BinOp::Ge;
    if (!inclusive_ && c->op() != BinOp::Lt && c->op() != BinOp::Gt && c->op() != BinOp::Ne) return false;
    if (inclusive_ && size == 8) return false;
    const Var *stepped = nullptr;
    if (const Postfix *p = dynamic_cast<const Postfix *>(&bare(*n.step()))) {
        if (!p->increment() || p->step() != 1) return false;
        stepped = dynamic_cast<const Var *>(&p->target());
    } else if (const Assign *a = dynamic_cast<const Assign *>(&bare(*n.step()))) {
        const Binary *s = dynamic_cast<const Binary *>(&bare(a->value()));
        long long one = 0;
        if (s == nullptr || s->op() != BinOp::Add || !constant(s->rhs(), one) || one != 1) return false;
        const Var *from = dynamic_cast<const Var *>(&bare(s->lhs()));
        if (from == nullptr || !from->isLocal() || from->offset() != counter_->offset()) return false;
        stepped = dynamic_cast<const Var *>(&a->target());
    }
    if (stepped == nullptr || !stepped->isLocal() || stepped->offset() != counter_->offset()) return false;
    return true;
}

// One assignment: to an element, or `s = s + e` of a local of 32 bits.
bool LoopVectorizer::body(const For &n) {
    const Stmt *s = &n.body();
    while (const Block *b = dynamic_cast<const Block *>(s)) {
        if (b->body().size() != 1) return false;
        s = b->body()[0].get();
    }
    const ExprStmt *es = dynamic_cast<const ExprStmt *>(s);
    const Assign *a = es != nullptr ? dynamic_cast<const Assign *>(&es->expr()) : nullptr;
    if (a == nullptr) return false;
    value_ = &a->value();
    if (const Var *v = dynamic_cast<const Var *>(&a->target())) {
        if (!plainLocal(v) || !whole(v->type(), 4) || v->offset() == counter_->offset()) return false;
        sum_ = v;
        const Expr *e = value_;
        for (const Cast *c; (c = dynamic_cast<const Cast *>(e)) != nullptr && whole(c->type(), 4) && whole(c->value().type(), 4);) e = &c->value();
        const Binary *b = dynamic_cast<const Binary *>(e);
        if (b == nullptr || b->op() != BinOp::Add || !whole(b->type(), 4)) return false;
        for (int side = 0; side < 2; side++) {
            const Expr *self = side == 0 ? &b->lhs() : &b->rhs();
            for (const Cast *c; (c = dynamic_cast<const Cast *>(self)) != nullptr && whole(c->type(), 4);) self = &c->value();
            const Var *w = dynamic_cast<const Var *>(self);
            if (w == nullptr || !w->isLocal() || w->offset() != v->offset()) continue;
            value_ = side == 0 ? &b->rhs() : &b->lhs();
            return expr(*value_, 0, nullptr);
        }
        return false;
    }
    if (stream(a->target()) != 0) return false;
    stores_ = true;
    const Type *t = a->target().type();
    if (t->isFloating()) lane_ = g_.genKind(t) == Kind::Float ? Single : Double;
    else if (!whole(t, 4)) lane_ = Raw;
    lanes_ = 16 / t->size(target_);
    return lane_ == Raw ? raw(*value_) : expr(*value_, 0, nullptr);
}

bool LoopVectorizer::plan(const For &n) {
    if (!counted(n) || !body(n)) return false;
    std::vector<const Expr *> cells;
    if (!fixed(*limit_, cells) || !keep(cells)) return false;
    long long last = 0, first = 0;
    const ExprStmt *init = dynamic_cast<const ExprStmt *>(n.init());
    const Assign *set = init != nullptr ? dynamic_cast<const Assign *>(&init->expr()) : nullptr;
    if (constant(*limit_, last) && set != nullptr && constant(set->value(), first) && last - first < 2 * lanes_) return false;

    for (const Stream &s : streams_) if (!s.sure) return false;
    if (stores_) {
        // an element of another size overlaps in ways one test does not see
        for (const Stream &s : streams_)
            if (s.size != streams_[0].size && !apart(*s.element, *streams_[0].element)) return false;
        std::vector<const Expr *> near;
        for (const Expr *c : cells_) if (!apart(*c, *streams_[0].element)) near.push_back(c);
        cells_ = near;
        if (cells_.size() > 4) return false;
    }
    const std::vector<std::string> free = ms_ ? std::vector<std::string>{"%r8", "%r9", "%r10", "%r11"}
                                              : std::vector<std::string>{"%r8", "%r9", "%r10", "%r11", "%rsi", "%rdi"};
    if (streams_.size() > free.size() || streams_.empty()) return false;
    for (std::size_t k = 0; k < streams_.size(); k++) streams_[k].reg = free[k];
    int next = temps_ + (sum_ != nullptr ? 1 : 0);
    if (next + static_cast<int>(fixed_.size()) > (ms_ ? 12 : 16)) return false;
    for (Fixed &f : fixed_) f.reg = xmm(next++);
    return true;
}

// The value in the low `size` bytes, in all sixteen.
void LoopVectorizer::spread(const std::string &x, int size) {
    if (size == 1) ins("punpcklbw", reg(x), reg(x));
    if (size <= 2) ins("punpcklwd", reg(x), reg(x));
    if (size <= 4) ins("punpckldq", reg(x), reg(x));
    ins("punpcklqdq", reg(x), reg(x));
}

void LoopVectorizer::turn(int shift) {
    shift_ = shift;
    if (lane_ == Raw) raw(*value_); else expr(*value_, 0, nullptr);
    if (sum_ != nullptr) ins("paddd", reg("%xmm0"), reg(xmm(sumReg())));
    else ins(lane_ == Single || lane_ == Double ? "movups" : "movdqu", reg("%xmm0"), element(0));
}

void LoopVectorizer::write() {
    emit_ = true;
    const int id = g_.nextLabel();
    const std::string skip = g_.label("vecskip", id), loop = g_.label("vec", id), rest = g_.label("vecrest", id);
    g_.optimizer_->jumpOnly(skip);
    g_.optimizer_->jumpOnly(rest);
    const int temps = g_.tempDepth_;
    const Type *t = counter_->type();
    const bool wide = t->size(target_) == 8, isSigned = t->isSigned(target_);
    const Op counter = g_.local(counter_->offset());

    // rdx: the turns there are, or away where they are fewer than one of this loop's
    limit_->accept(g_);
    g_.canonicalise(limit_->type());
    if (wide) ins("mov", counter, reg("%rcx"));
    else if (isSigned) ins("movslq", counter, reg("%rcx"));
    else ins("movl", counter, reg("%ecx"));
    ins("cmp", reg("%rcx"), reg("%rax"));
    g_.a_->ins(wide && !isSigned ? "jbe" : inclusive_ ? "jl" : "jle", lbl(skip));
    ins("sub", reg("%rcx"), reg("%rax"));
    if (inclusive_) ins("add", imm(1), reg("%rax"));
    ins("cmp", imm(2 * lanes_), reg("%rax"));
    g_.a_->ins("jb", lbl(skip));
    const int turns = g_.tempDepth_;
    g_.push();

    // what each turn is measured from, worked out as the first turn would
    for (Stream &s : streams_) { g_.genAddr(*s.element); s.temp = g_.tempDepth_; g_.push(); }
    for (Fixed &f : fixed_) {
        f.value->accept(g_);
        f.temp = g_.tempDepth_;
        if (f.value->type()->isFloating()) g_.pushF(); else g_.push();
    }
    std::vector<int> cellTemps;
    if (stores_) for (const Expr *c : cells_) { g_.genAddr(*c); cellTemps.push_back(g_.tempDepth_); g_.push(); }

    for (const Stream &s : streams_) slot(s.temp, s.reg);
    slot(turns, "%rdx");
    if (stores_) {
        const Stream &to = streams_[0];
        // what is stored 1 to 15 bytes past what is read would be read back by the same vector
        for (std::size_t k = 1; k < streams_.size(); k++) {
            if (apart(*streams_[k].element, *to.element)) continue;
            ins("mov", reg(to.reg), reg("%rax"));
            ins("sub", reg(streams_[k].reg), reg("%rax"));
            ins("sub", imm(1), reg("%rax"));
            ins("cmp", imm(15), reg("%rax"));
            g_.a_->ins("jb", lbl(skip));
        }
        // and nothing read once may be stored to
        for (std::size_t k = 0; k < cells_.size(); k++) {
            const int size = cells_[k]->type()->size(target_);
            slot(cellTemps[k], "%rax");
            ins("sub", reg(to.reg), reg("%rax"));
            ins("add", imm(size - 1), reg("%rax"));
            ins("mov", reg("%rdx"), reg("%rcx"));
            for (int s = to.size; s > 1; s /= 2) ins("add", reg("%rcx"), reg("%rcx"));
            ins("add", imm(size - 1), reg("%rcx"));
            ins("cmp", reg("%rcx"), reg("%rax"));
            g_.a_->ins("jb", lbl(skip));
        }
    }
    // Microsoft's convention keeps xmm6 up for the caller: each this loop takes is put by in two halves
    std::vector<int> halves;
    const int used = temps_ + (sum_ != nullptr ? 1 : 0) + static_cast<int>(fixed_.size());
    for (int k = 6; ms_ && k < used; k++) {
        halves.push_back(g_.tempDepth_);
        ins("movdqa", reg(xmm(k)), reg("%xmm0"));
        g_.pushF();
        ins("psrldq", imm(8), reg("%xmm0"));
        g_.pushF();
    }
    for (const Fixed &f : fixed_) {
        const int size = f.value->type()->size(target_);
        if (f.value->type()->isFloating()) ins("movsd", g_.tempSlot(f.temp), reg(f.reg));
        else { slot(f.temp, "%rax"); ins("movq", reg("%rax"), reg(f.reg)); }
        spread(f.reg, size);
    }
    if (sum_ != nullptr) ins("pxor", reg(xmm(sumReg())), reg(xmm(sumReg())));

    ins("mov", reg("%rdx"), reg("%rax"));
    ins("and", imm(-2 * lanes_), reg("%rax"));
    ins("mov", imm(0), reg("%rcx"));
    g_.a_->defLabel(loop);
    turn(0);
    turn(lanes_);
    ins("add", imm(2 * lanes_), reg("%rcx"));
    ins("cmp", reg("%rax"), reg("%rcx"));
    g_.a_->ins("jb", lbl(loop));
    ins("sub", reg("%rcx"), reg("%rdx"));
    ins("cmp", imm(lanes_), reg("%rdx"));
    g_.a_->ins("jb", lbl(rest));
    turn(0);
    ins("add", imm(lanes_), reg("%rcx"));
    g_.a_->defLabel(rest);
    if (wide) ins("add", reg("%rcx"), counter); else ins("addl", reg("%ecx"), counter);
    if (sum_ != nullptr) {
        const std::string s = xmm(sumReg());
        for (int bytes = 8; bytes >= 4; bytes /= 2) {
            ins("movdqa", reg(s), reg("%xmm0"));
            ins("psrldq", imm(bytes), reg("%xmm0"));
            ins("paddd", reg("%xmm0"), reg(s));
        }
        ins("movd", reg(s), reg("%eax"));
        ins("addl", reg("%eax"), g_.local(sum_->offset()));
    }
    for (std::size_t k = 0; k < halves.size(); k++) {
        ins("movsd", g_.tempSlot(halves[k]), reg(xmm(6 + static_cast<int>(k))));
        ins("movsd", g_.tempSlot(halves[k] + 1), reg("%xmm0"));
        ins("punpcklqdq", reg("%xmm0"), reg(xmm(6 + static_cast<int>(k))));
    }
    g_.a_->defLabel(skip);
    g_.tempDepth_ = temps;
}

void X86_64Linux::loopAhead(const For &n) {
    if (!tempsInSlots() || optimizer_->costs().loopLine() == 0 || volatileHere_) return;
    if (holdsAsm((inlineChain_.empty() ? *current_ : *inlineChain_.back()).body())) return;
    LoopVectorizer v(*this);
    if (v.plan(n)) v.write();
}

namespace {

// The locals something other than their own name can reach: under an `&`, whatever is between.
class AddressScan {
public:
    std::set<int> offsets;
    void note(const Expr &e) {
        if (const Var *v = dynamic_cast<const Var *>(&e)) { if (v->isLocal()) offsets.insert(v->offset()); return; }
        if (const MemberAccess *m = dynamic_cast<const MemberAccess *>(&e)) { note(m->object()); return; }
        if (const Cast *c = dynamic_cast<const Cast *>(&e)) { note(c->value()); return; }
        if (const Comma *c = dynamic_cast<const Comma *>(&e)) { note(c->right()); return; }
        if (const Assign *a = dynamic_cast<const Assign *>(&e)) { note(a->target()); return; }
        if (const Postfix *p = dynamic_cast<const Postfix *>(&e)) { note(p->target()); return; }
        if (const Conditional *q = dynamic_cast<const Conditional *>(&e)) { note(q->thenArm()); note(q->elseArm()); }
    }
};

}

const std::set<int> &X86_64Linux::addressed() {
    const Function *fn = inlineChain_.empty() ? current_ : inlineChain_.back();
    const auto known = addressed_.find(fn);
    if (known != addressed_.end()) return known->second;
    AddressScan scan;
    for (const Expr *e : addressesTaken(fn->body())) scan.note(*e);
    return addressed_[fn] = scan.offsets;
}
