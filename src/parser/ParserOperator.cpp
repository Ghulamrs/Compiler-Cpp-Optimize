// The parser: the operator ladder. One function per precedence level, from the
// cast expression up to the comma in the order [expr] gives them, plus the
// compound assignments and the increments written in terms of them.
#include "Parser.h"
#include "ParserInternal.h"
#include "../Mangle.h"
#include "../Source.h"

#include <climits>
#include <cstring>

// Whether a token can begin the operand of a cast: a name, a literal, a prefix
// operator or a bracket. `.`, `->`, a binary-only operator or a closer cannot.
static bool beginsOperand(const Token &t) {
    if (t.kind != TokenKind::Punct) return true;
    static const char *const starts[] = { "(", "+", "-", "!", "~", "*", "&", "++", "--", "::", "[" };
    for (const char *s : starts)
        if (t.is(s)) return true;
    return false;
}

// Whether the type-id just read ended `T()` - a function type, which the declarator
// answers as T. `int (*)()` ends with its own `)` before the `()` and is not one.
bool Parser::endsInEmptyCall() const {
    return at_ >= 3 && tokens_[at_ - 1].is(")") && tokens_[at_ - 2].is("(") &&
           !tokens_[at_ - 3].is(")");
}

// Answers with at_ where it was. A refusal that names a feature is an answer and is
// reported; any other failure only says this parenthesis does not hold a type-id.
bool Parser::parenHoldsTypeId() {
    const std::size_t save = at_;
    at_++;
    bool typeId = false;
    if (atTypeName()) {
        try {
            Trial trial(this);
            StorageClass psc;
            const Type *pt = specifiers(&psc);
            AbstractDeclarator noName(this);                 // `(int *restrict)p`: restrict is no name here
            const Declared d = declarator(pt, true);
            const Type *dt = d.type;
            // **`(T())` is a type-id only where a cast could follow** - [dcl.ambig.res]/2 as clang
            // reads it: `(S()).k` is a temporary, `(int()) + 1` an ill-formed cast, the tokens saying
            // `T()` was a function type; and a type-id names nothing, so `(T(x))` is a temporary.
            typeId = peek().is(")") && d.name.empty() &&
                     (!(dt->isFunction() || endsInEmptyCall()) || beginsOperand(peekAt(1)));
        } catch (const SubstitutionFailure &f) {
            if (f.unsupported) src_.fail(f.pos, f.why);
            typeId = false;
        }
    }
    at_ = save;
    return typeId;
}

// **`(D *)pb`, `(D &)*pb` and `DP(pb)`, B a base of D, are static_cast's downcast** ([expr.cast]/4 tries static_cast
// before reinterpret_cast, and [expr.type.conv]/1 makes T(x) the cast (T)x; [expr.static.cast]/2 and /11): the pointer
// walks back by the base's offset, as static_cast<D *> does. convert() knows only derived-to-base, so a C cast left the
// B subobject's address unchanged (2.2, Fable 5.2's review of 2026-12-15). Null when it is no downcast, v untouched.
ExprPtr Parser::cCastDowncast(ExprPtr &v, const Type *to, std::size_t pos) {
    if (v->type() == nullptr || to->isRValueReference()) return ExprPtr();
    {
        const bool toPtr = to->isPointer() && v->type()->isPointer();
        const bool toRef = to->isReference() && isGlvalue(*v);
        const Type *dPointee = toPtr ? to->pointee() : toRef ? to->pointee() : nullptr;
        const Type *bPointee = toPtr ? v->type()->pointee() : toRef ? v->type() : nullptr;
        if (dPointee != nullptr && bPointee != nullptr &&
            dPointee->unqualified()->isStructOrUnion() && bPointee->unqualified()->isStructOrUnion() &&
            dPointee->unqualified() != bPointee->unqualified()) {
            bool viaVirtual = false;
            const int off = downcastOffset(dPointee, bPointee, &viaVirtual);
            if (viaVirtual)
                src_.fail(pos, "a cast of a '" + v->type()->describe() + "' to '" + to->describe() +
                                   "' - the base is a virtual base, whose offset is not a constant; "
                                   "'dynamic_cast' is the cast that asks the object");
            if (off >= 0) {
                if (toPtr) {
                    ExprPtr r = downcastPointer(decay(std::move(v)), to, off);
                    r->setDeclCategory(Expr::Category::Prvalue);
                    return r;
                }
                ExprPtr addr(new Unary('&', std::move(v)));
                addr->setType(types_.pointerTo(bPointee));
                ExprPtr moved = downcastPointer(std::move(addr), types_.pointerTo(dPointee), off);
                ExprPtr obj(new Unary('*', std::move(moved)));
                obj->setType(dPointee);
                return obj;
            }
        }
    }
    return ExprPtr();
}

ExprPtr Parser::castExpr() {
    // **`(T(2.5) == ...)` is not a cast to a function type**, and `(S::m) + 1` no cast at all.
    if (peek().is("(") && parenHoldsTypeId()) {
        const std::size_t openPos = peek().pos;
        at_++;
        StorageClass sc;
        const Type *to = specifiers(&sc);
        to = typeIdDeclarator(to);
        if (to->isFunction() || endsInEmptyCall())
            src_.fail(openPos, "a cast to a function type is ill-formed - [expr.cast]/4 has "
                               "no conversion to one; cast to a pointer to function");
        expect(")");
        ExprPtr v;
        { OverloadTarget hold(*this, to); v = decay(castExpr()); }
        if (to->isVoid()) return ExprPtr(new Cast(to, std::move(v)));
        refuseUnrelatedClassCast(*v, to, openPos, "a cast");
        if (ExprPtr down = cCastDowncast(v, to, openPos)) return down;
        // **`(const V &)q` and `(int &)k` name an lvalue of the referent**, [expr.cast]/4 - built on
        // addresses, which carries a base's offset, so the result is an operand, not a reference-typed value.
        if (to->isReference() && !to->isRValueReference() && v->type() != nullptr &&
            !v->type()->isFunction() && !to->pointee()->isFunction() && isGlvalue(*v) &&
            to->pointee()->isStructOrUnion() == v->type()->unqualified()->isStructOrUnion()) {
            const Type *ref = to->pointee();
            const Type *from = v->type();
            ExprPtr at(new Unary('&', std::move(v)));
            at->setType(types_.pointerTo(from));
            at = convert(std::move(at), types_.pointerTo(ref), true);
            ExprPtr r(new Unary('*', std::move(at)));
            r->setType(ref);
            return r;
        }
        ExprPtr r = castToOwnClass(v, to, openPos);
        if (r == nullptr) r = convert(std::move(v), to, true);   // a cast allows explicit
        if (!to->isReference()) r->setDeclCategory(Expr::Category::Prvalue);
        return r;
    }
    return unary();
}

// `&S::f` - the pair the ABI keeps, built into a slot of this frame: the
// function's address, and on Itanium a `this` adjustment which is zero for every
// case here. Shaped as classTemporary's is, a dereference of a comma.
ExprPtr Parser::boundMemberPointer(const Type *cls, const Signature &f,
                                   std::size_t pos, long long vtableCode,
                                   const std::string &code) {
    const Type *fn = types_.functionType(f.returns, f.params, f.variadic, f.refThis,
                                         thisCvOf(f));
    const Type *mp = types_.memberFunctionPointerTo(cls, fn, target_);
    const int slot = allocateFrameSlot(mp);
    const Type *word = types_.pointerTo(types_.get(Kind::Void));

    ExprPtr asWord;
    if (vtableCode != 0) {
        // The slot's offset with the low bit set, which is what the call
        // tests for; no function is named at all.
        asWord.reset(new Num(vtableCode));
        asWord->setType(ptrdiffType());
        ExprPtr made(new Cast(word, std::move(asWord)));
        made->setType(word);
        asWord = std::move(made);
    } else {
        Var *fnVar = Var::global(f.name);
        fnVar->setSymbol(code.empty() ? f.symbol : code);
        ExprPtr target(fnVar);
        target->setType(fn);
        ExprPtr addr(new Unary('&', std::move(target)));
        addr->setType(types_.pointerTo(fn));
        asWord.reset(new Cast(word, std::move(addr)));
        asWord->setType(word);
    }

    ExprPtr obj(Var::local("$mfp", slot));
    obj->setType(mp);
    const Member *fnSlot = mp->findMember("$fn");
    ExprPtr dst(new MemberAccess(std::move(obj), "$fn", fnSlot->offset, 0, 0));
    dst->setType(word);
    ExprPtr store(new Assign(std::move(dst), std::move(asWord)));
    store->setType(word);

    ExprPtr chain = std::move(store);
    // The adjustment, and Microsoft's vbtable index: zero, for a member of
    // the class itself, which is every `&S::f` this reads.
    static const char *const zeroed[] = { "$adj", "$vbi" };
    for (std::size_t zi = 0; zi < 2; zi++) {
        const Member *adj = mp->findMember(zeroed[zi]);
        if (adj == nullptr) continue;
        ExprPtr self(Var::local("$mfp", slot));
        self->setType(mp);
        ExprPtr zeroAt(new MemberAccess(std::move(self), zeroed[zi], adj->offset,
                                        0, 0));
        zeroAt->setType(adj->type);
        ExprPtr zero(new Num(0LL));
        zero->setType(adj->type);
        ExprPtr put(new Assign(std::move(zeroAt), std::move(zero)));
        put->setType(adj->type);
        ExprPtr both(new Comma(std::move(chain), std::move(put)));
        both->setType(adj->type);
        chain = std::move(both);
    }

    ExprPtr whole(Var::local("$mfp", slot));
    whole->setType(mp);
    ExprPtr at(new Unary('&', std::move(whole)));
    at->setType(types_.pointerTo(mp));
    ExprPtr seq(new Comma(std::move(chain), std::move(at)));
    seq->setType(types_.pointerTo(mp));
    ExprPtr made(new Unary('*', std::move(seq)));
    made->setType(mp);
    // A value, though it lives in a slot - [expr.unary.op]/3: `decltype(&S::f)` is the pointer, not a reference.
    made->setDeclCategory(Expr::Category::Prvalue);
    (void)pos;
    return made;
}

// **The null pointer to a member function**: the same pair, every word zero - which both ABIs read
// as null - built as `&S::f` is, so that `nullptr` and the constant 0 reach a `void (S::*)()` by
// [conv.mem]/1 (1.27, 2026-10-21, review of 1.25, item 3: the declaration was refused).
ExprPtr Parser::nullMemberFunctionPointer(const Type *mp) {
    const int slot = allocateFrameSlot(mp);
    ExprPtr chain;
    static const char *const words[] = { "$fn", "$adj", "$vbi" };
    for (std::size_t wi = 0; wi < 3; wi++) {
        const Member *m = mp->findMember(words[wi]);
        if (m == nullptr) continue;
        ExprPtr self(Var::local("$mfp", slot));
        self->setType(mp);
        ExprPtr at(new MemberAccess(std::move(self), words[wi], m->offset, 0, 0));
        at->setType(m->type);
        ExprPtr zero(new Num(0LL));
        zero->setType(m->type);
        ExprPtr put(new Assign(std::move(at), std::move(zero)));
        put->setType(m->type);
        if (chain == nullptr) { chain = std::move(put); continue; }
        ExprPtr both(new Comma(std::move(chain), std::move(put)));
        both->setType(m->type);
        chain = std::move(both);
    }
    ExprPtr whole(Var::local("$mfp", slot));
    whole->setType(mp);
    ExprPtr at(new Unary('&', std::move(whole)));
    at->setType(types_.pointerTo(mp));
    ExprPtr seq(new Comma(std::move(chain), std::move(at)));
    seq->setType(types_.pointerTo(mp));
    ExprPtr made(new Unary('*', std::move(seq)));
    made->setType(mp);
    return made;
}

// [expr.mptr.oper]/6: a pointer to a `&` member is called on an lvalue alone, a `&&` one on an rvalue.
void Parser::refuseMemberPointerCategory(const Expr &mp, bool lvalue, std::size_t pos) const {
    const Type *t = mp.type()->unqualified();
    if (!t->isMemberFunctionPointer()) return;
    const RefQual ref = t->pointee()->refQualifier();
    if (ref == RefQual::None || (ref == RefQual::LValue) == lvalue) return;
    src_.fail(pos, "pointer-to-member function type '" + t->describe() + "' can only be called "
                   "on an " + (ref == RefQual::LValue ? "lvalue" : "rvalue"));
}

ExprPtr Parser::applyMemberPointer(ExprPtr addr, ExprPtr mp, std::size_t pos,
                                   bool constObject, bool volatileObject) {
    const Type *mpt = mp->type()->unqualified();
    // **[expr.mptr.oper]/3: the object is converted to the member pointer's
    // class first** - a `&B2::f` applied to a D whose B2 is not at 0 moves
    // `this` to that base before anything the pair or the offset says.
    if ((mpt->isMemberFunctionPointer() || mpt->isMemberPointer()) &&
        mpt->enclosing() != nullptr && addr->type()->isPointer()) {
        const Type *owner = mpt->enclosing()->unqualified();
        const Type *have = addr->type()->pointee();
        if (have->unqualified() != owner) {
            const Type *to = have->isConst() ? types_.withConst(owner) : owner;
            addr = convert(std::move(addr), types_.pointerTo(to));
        }
    }
    // A pointer to a member *function*: read the code pointer out of it and
    // leave the object's address for the call to pick up.
    if (mpt->isMemberFunctionPointer()) {
        // [over.match.funcs]/4 as a call through the pointer has it: a const object binds a const `this` only.
        if (volatileObject && !(mpt->pointee()->cvThis() & Type::kThisVolatile))
            src_.fail(pos, "'" + mpt->describe() + "' points at a non-volatile member function, and this "
                           "object is volatile - only a pointer to a volatile member function can be called on it");
        if (constObject && !(mpt->pointee()->cvThis() & Type::kThisConst))
            src_.fail(pos, "'" + mpt->describe() + "' points at a non-const member function, and this "
                           "object is const - only a pointer to a const member function, '" +
                           mpt->pointee()->returns()->describe() + " (" + mpt->enclosing()->tag() + "::*)" +
                           mpt->pointee()->parameterList() + " const', can be called on it");
        const Member *slot = mpt->findMember("$fn");
        const Type *fnPtr = types_.pointerTo(mpt->pointee());
        boundFn_ = mpt->pointee();
        boundAt_ = pos;
        if (target_.microsoftNames() && mpt->findMember("$adj") == nullptr) {
            // One code pointer, a vcall thunk standing in for a virtual one.
            ExprPtr held(new MemberAccess(std::move(mp), "$fn", slot->offset, 0, 0));
            held->setType(fnPtr);
            boundThis_ = std::move(addr);
            return held;
        }
        if (target_.microsoftNames()) {
            // cl's multiple and virtual forms carry a `this` adjustment after the
            // code pointer, and a cl caller may hand one that is not zero: the
            // pair is copied to a slot and the object moved by it, as Itanium's is.
            const Type *thisType = addr->type();
            const Type *chars = types_.pointerTo(types_.get(Kind::Char));
            const Member *adjSlot = mpt->findMember("$adj");
            const int pairSlot = allocateFrameSlot(mpt);
            const std::string pairName = ".mp" + std::to_string(refTemps_++);
            auto pair = [&]() { ExprPtr e(Var::local(pairName, pairSlot)); e->setType(mpt); return e; };
            ExprPtr keepPair(new Assign(pair(), std::move(mp)));
            keepPair->setType(mpt);
            ExprPtr adjRead(new MemberAccess(pair(), "$adj", adjSlot->offset, 0, 0));
            adjRead->setType(adjSlot->type);
            ExprPtr asChars(new Cast(chars, std::move(addr)));
            asChars->setType(chars);
            ExprPtr moved(new Binary(BinOp::Add, std::move(asChars), std::move(adjRead)));
            moved->setType(chars);
            ExprPtr self(new Cast(thisType, std::move(moved)));
            self->setType(thisType);
            ExprPtr code(new MemberAccess(pair(), "$fn", slot->offset, 0, 0));
            code->setType(fnPtr);
            ExprPtr callee(new Comma(std::move(keepPair), std::move(code)));
            callee->setType(fnPtr);
            boundThis_ = std::move(self);
            return callee;
        }
        // **Itanium decides at the call**: the pair copied to a slot, the
        // object moved by its adjustment, and a set low bit in the code word
        // means "vtable offset + 1", read through the vptr; clear, an address.
        const Type *thisType = addr->type();
        const Type *chars = types_.pointerTo(types_.get(Kind::Char));
        const Type *diff = ptrdiffType();
        const Member *adjSlot = mpt->findMember("$adj");
        const int pairSlot = allocateFrameSlot(mpt);
        const int thisSlot = allocateFrameSlot(chars);
        const std::string pairName = ".mp" + std::to_string(refTemps_++);
        const std::string thisName = ".mt" + std::to_string(refTemps_++);
        auto pair = [&]() { ExprPtr e(Var::local(pairName, pairSlot)); e->setType(mpt); return e; };
        auto pairField = [&](const Member *m) {
            ExprPtr e(new MemberAccess(pair(), m->name, m->offset, 0, 0));
            e->setType(m->type); return e;
        };
        auto movedThis = [&]() { ExprPtr e(Var::local(thisName, thisSlot)); e->setType(chars); return e; };

        ExprPtr keepPair(new Assign(pair(), std::move(mp)));
        keepPair->setType(mpt);
        ExprPtr asChars(new Cast(chars, std::move(addr)));
        asChars->setType(chars);
        ExprPtr moved(new Binary(BinOp::Add, std::move(asChars), pairField(adjSlot)));
        moved->setType(chars);
        ExprPtr keepThis(new Assign(movedThis(), std::move(moved)));
        keepThis->setType(chars);

        ExprPtr codeWord(new Cast(diff, pairField(slot)));
        codeWord->setType(diff);
        ExprPtr one(new Num(1LL));
        one->setType(diff);
        ExprPtr low(new Binary(BinOp::BitAnd, std::move(codeWord), std::move(one)));
        low->setType(diff);

        ExprPtr vptrAt(new Cast(types_.pointerTo(chars), movedThis()));
        vptrAt->setType(types_.pointerTo(chars));
        ExprPtr vptr(new Unary('*', std::move(vptrAt)));
        vptr->setType(chars);
        ExprPtr codeAgain(new Cast(diff, pairField(slot)));
        codeAgain->setType(diff);
        ExprPtr minusOne(new Num(-1LL));
        minusOne->setType(diff);
        ExprPtr offset(new Binary(BinOp::Add, std::move(codeAgain), std::move(minusOne)));
        offset->setType(diff);
        ExprPtr entryAt(new Binary(BinOp::Add, std::move(vptr), std::move(offset)));
        entryAt->setType(chars);
        ExprPtr entryPtr(new Cast(types_.pointerTo(fnPtr), std::move(entryAt)));
        entryPtr->setType(types_.pointerTo(fnPtr));
        ExprPtr fromTable(new Unary('*', std::move(entryPtr)));
        fromTable->setType(fnPtr);
        ExprPtr direct(new Cast(fnPtr, pairField(slot)));
        direct->setType(fnPtr);
        ExprPtr chosen(new Conditional(std::move(low), std::move(fromTable), std::move(direct)));
        chosen->setType(fnPtr);

        ExprPtr seq(new Comma(std::move(keepPair), std::move(keepThis)));
        seq->setType(chars);
        ExprPtr callee(new Comma(std::move(seq), std::move(chosen)));
        callee->setType(fnPtr);
        ExprPtr self(new Cast(thisType, movedThis()));
        self->setType(thisType);
        boundThis_ = std::move(self);
        return callee;
    }
    if (!mpt->isMemberPointer())
        src_.fail(pos, "the right of '.*' has to be a pointer to a member, and "
                       "this is '" + mp->type()->describe() + "'");
    const Type *member = mpt->pointee();
    const Type *bytes = types_.pointerTo(types_.get(Kind::Char));

    ExprPtr asBytes(new Cast(bytes, std::move(addr)));
    asBytes->setType(bytes);
    ExprPtr sum(new Binary(BinOp::Add, std::move(asBytes), std::move(mp)));
    sum->setType(bytes);
    const Type *to = types_.pointerTo(member);
    ExprPtr at(new Cast(to, std::move(sum)));
    at->setType(to);
    ExprPtr read(new Unary('*', std::move(at)));
    // **[expr.mptr.oper]/6: the result is const where the object is.** cxx1 handed back the
    // member's own type, so `(s.*p) = 3;` wrote through a `const S` with no diagnostic - the same
    // hole V-09 was on the ordinary member path, one operator over.
    read->setType(constObject && !member->isReference()
                      ? types_.withConst(member) : member);
    return read;
}

// [expr.mptr.oper]: `.*` and `->*` bind tighter than a multiplication and
// looser than a cast, which is the level this sits at.
ExprPtr Parser::memberPointerExpr() {
    ExprPtr n = castExpr();
    for (;;) {
        std::size_t pos = peek().pos;
        if (consume(".*")) {
            const Type *of = n->type();
            if (!of->unqualified()->isStructOrUnion())
                src_.fail(pos, "the left of '.*' has to be an object of class "
                               "type, and this is '" + of->describe() + "'");
            const bool constObject = of->isConst();
            const bool volatileObject = of->isVolatile();
            const bool lvalue = objectIsLvalue(*n);
            ExprPtr addr(new Unary('&', std::move(n)));
            addr->setType(types_.pointerTo(of->unqualified()));
            ExprPtr mp = memberPointerExpr();
            refuseMemberPointerCategory(*mp, lvalue, pos);
            const bool dataMember = mp->type() != nullptr && mp->type()->isMemberPointer();
            n = applyMemberPointer(std::move(addr), std::move(mp), pos, constObject, volatileObject);
            // [expr.mptr.oper]/6 (CWG 1213): `E1.*E2` of a data member has E1's value category - an xvalue
            // for an object that is not an lvalue, so `decltype(S().*pm)` is `T &&`.
            if (!lvalue && dataMember && n->type() != nullptr && !n->type()->isFunction()) n->setXvalue();
            continue;
        }
        if (consume("->*")) {
            const Type *of = n->type();
            if (of->unqualified()->isStructOrUnion() || of->unqualified()->isEnumeration()) {
                ExprPtr right = castExpr();
                if (ExprPtr call = overloadedSpelled("->*", n, right, pos)) {
                    n = std::move(call);
                    continue;
                }
                src_.fail(pos, "'" + of->describe() + "' declares no 'operator->*' that takes '" +
                               right->type()->describe() + "', and the built-in '->*' wants a pointer to a class");
            }
            if (!of->isPointer() ||
                !of->pointee()->unqualified()->isStructOrUnion())
                src_.fail(pos, "the left of '->*' has to be a pointer to a "
                               "class, and this is '" + of->describe() + "'");
            const bool constPointee = of->pointee()->isConst();
            const bool volatilePointee = of->pointee()->isVolatile();
            n = applyMemberPointer(decay(std::move(n)), memberPointerExpr(), pos,
                                   constPointee, volatilePointee);
            continue;
        }
        return n;
    }
}

ExprPtr Parser::mul() {
    ExprPtr n = memberPointerExpr();
    for (;;) {
        std::size_t pos = peek().pos;
        if (consume("*"))      n = arithmetic(BinOp::Mul, std::move(n), memberPointerExpr(), pos);
        else if (consume("/")) n = arithmetic(BinOp::Div, std::move(n), memberPointerExpr(), pos);
        else if (consume("%")) n = arithmetic(BinOp::Mod, std::move(n), memberPointerExpr(), pos);
        else return n;
    }
}

ExprPtr Parser::add() {
    ExprPtr n = mul();
    for (;;) {
        std::size_t pos = peek().pos;
        if (consume("+"))      n = arithmetic(BinOp::Add, std::move(n), mul(), pos);
        else if (consume("-")) n = arithmetic(BinOp::Sub, std::move(n), mul(), pos);
        else return n;
    }
}

ExprPtr Parser::shift() {
    ExprPtr n = add();
    for (;;) {
        BinOp op;
        if (inTemplateArgs_ && peek().is(">>")) return n;
        std::size_t pos = peek().pos;
        if (consume("<<"))      op = BinOp::Shl;
        else if (consume(">>")) op = BinOp::Shr;
        else return n;

        if (n->type() != nullptr && n->type()->unqualified()->isStructOrUnion() &&
            atBareFunctionArgument(false, true)) {
            ExprPtr rhs;
            {
                OverloadTarget waits(*this, nullptr, true);
                rhs = add();
            }
            const Type *left = n->type();
            n = shiftOf(op, std::move(n), shiftedFunction(left, op, std::move(rhs)), pos);
            continue;
        }
        n = shiftOf(op, std::move(n), add(), pos);
    }
}

ExprPtr Parser::relational() {
    ExprPtr n = shift();
    for (;;) {
        // [temp.names]: a `>` inside a template argument list closes it. This
        // is the whole reason C++ makes `f<(a > b)>` need its parentheses,
        // and the parentheses are where the flag is cleared.
        if (inTemplateArgs_ && (peek().is(">") || peek().is(">>"))) return n;
        std::size_t pos = peek().pos;
        if (consume("<"))       n = comparison(BinOp::Lt, std::move(n), shift(), pos);
        else if (consume("<=")) n = comparison(BinOp::Le, std::move(n), shift(), pos);
        else if (consume(">"))  n = comparison(BinOp::Gt, std::move(n), shift(), pos);
        else if (consume(">=")) n = comparison(BinOp::Ge, std::move(n), shift(), pos);
        else return n;
    }
}

ExprPtr Parser::equality() {
    ExprPtr n = relational();
    for (;;) {
        std::size_t pos = peek().pos;
        if (consume("=="))      n = comparison(BinOp::Eq, std::move(n), relational(), pos);
        else if (consume("!=")) n = comparison(BinOp::Ne, std::move(n), relational(), pos);
        else return n;
    }
}

ExprPtr Parser::bitAnd() {
    ExprPtr n = equality();
    while (peek().is("&")) {
        std::size_t pos = peek().pos; at_++;
        n = arithmetic(BinOp::BitAnd, std::move(n), equality(), pos);
    }
    return n;
}

ExprPtr Parser::bitXor() {
    ExprPtr n = bitAnd();
    while (peek().is("^")) {
        std::size_t pos = peek().pos; at_++;
        n = arithmetic(BinOp::BitXor, std::move(n), bitAnd(), pos);
    }
    return n;
}

ExprPtr Parser::bitOr() {
    ExprPtr n = bitXor();
    while (peek().is("|")) {
        std::size_t pos = peek().pos; at_++;
        n = arithmetic(BinOp::BitOr, std::move(n), bitXor(), pos);
    }
    return n;
}

ExprPtr Parser::logicalAnd() {
    ExprPtr n = bitOr();
    while (peek().is("&&")) {
        std::size_t pos = peek().pos;
        at_++;
        const std::size_t before = pendingTemps_.size();
        ExprPtr r = bitOr();
        if (ExprPtr call = overloadedSpelled("&&", n, r, pos)) {
            n = std::move(call);
            continue;
        }
        r = decay(std::move(r));
        n = decay(std::move(n));
        n = contextualScalar(std::move(n), pos, "'&&'");
        r = contextualScalar(std::move(r), pos, "'&&'");
        r = markSkippableTemporaries(std::move(r), before,
                                     pendingTemps_.size());
        ExprPtr node(new Binary(BinOp::LAnd, std::move(n), std::move(r)));
        node->setType(types_.get(Kind::Bool));   // [expr.log.and]/1
        n = std::move(node);
    }
    return n;
}

ExprPtr Parser::logicalOr() {
    ExprPtr n = logicalAnd();
    while (peek().is("||")) {
        std::size_t pos = peek().pos;
        at_++;
        const std::size_t before = pendingTemps_.size();
        ExprPtr r = logicalAnd();
        if (ExprPtr call = overloadedSpelled("||", n, r, pos)) {
            n = std::move(call);
            continue;
        }
        r = decay(std::move(r));
        n = decay(std::move(n));
        n = contextualScalar(std::move(n), pos, "'||'");
        r = contextualScalar(std::move(r), pos, "'||'");
        r = markSkippableTemporaries(std::move(r), before,
                                     pendingTemps_.size());
        ExprPtr node(new Binary(BinOp::LOr, std::move(n), std::move(r)));
        node->setType(types_.get(Kind::Bool));   // [expr.log.or]/1
        n = std::move(node);
    }
    return n;
}

ExprPtr Parser::clonePure(const Expr &e) {
    if (const Num *n = dynamic_cast<const Num *>(&e)) {

        ExprPtr c(n->type() && n->type()->isFloating() ? new Num(n->dvalue())
                                                      : new Num(n->value()));
        c->setType(n->type());
        return c;
    }
    if (const Var *v = dynamic_cast<const Var *>(&e)) {
        Var *raw = v->isLocal() ? Var::local(v->name(), v->offset())
                                : Var::global(v->name());
        // **The copy carries the linker's name too.** A global's `name()` is what
        // the programmer wrote and `symbol()` what the object file says; the clone
        // kept only the first, so `++n` linked against a symbol nothing defines.
        raw->setSymbol(v->symbol());
        raw->setReadOnly(v->readOnly());
        raw->setNoAddress(v->noAddress());
        // And how it is reached: a thread_local's clone read the template, not the thread's copy.
        raw->setThreadLocal(v->isThreadLocal());
        raw->setViaWrapper(v->viaWrapper());
        ExprPtr c(raw);
        c->setType(v->type());
        return c;
    }
    if (const StrLit *s = dynamic_cast<const StrLit *>(&e)) {
        ExprPtr c(new StrLit(s->label(), s->text()));
        c->setType(s->type());
        return c;
    }
    if (const Cast *k = dynamic_cast<const Cast *>(&e)) {

        ExprPtr inner = clonePure(k->value());
        if (!inner) return nullptr;
        return ExprPtr(new Cast(k->type(), std::move(inner)));
    }
    if (const Unary *u = dynamic_cast<const Unary *>(&e)) {
        ExprPtr inner = clonePure(u->operand());
        if (!inner) return nullptr;
        ExprPtr c(new Unary(u->op(), std::move(inner)));
        c->setType(u->type());
        return c;
    }
    if (const Binary *b = dynamic_cast<const Binary *>(&e)) {
        ExprPtr l = clonePure(b->lhs());
        if (!l) return nullptr;
        ExprPtr r = clonePure(b->rhs());
        if (!r) return nullptr;
        ExprPtr c(new Binary(b->op(), std::move(l), std::move(r)));
        c->setType(b->type());
        return c;
    }
    if (const MemberAccess *m = dynamic_cast<const MemberAccess *>(&e)) {
        ExprPtr obj = clonePure(m->object());
        if (!obj) return nullptr;
        ExprPtr c(new MemberAccess(std::move(obj), m->name(), m->offset(),
                                   m->width(), m->bitOffset()));
        c->setType(m->type());
        return c;
    }
    return nullptr;
}

ExprPtr Parser::cloneLvalue(const Expr &e, std::size_t pos) {
    if (ExprPtr copy = clonePure(e)) return copy;
    src_.fail(pos, "the left of a compound assignment is read and then written, "
                   "so it is evaluated twice, and this one has an effect that "
                   "cannot happen twice - give the subscript or the call a name "
                   "first, or write it out as 'x = x op e'");
}

ExprPtr Parser::shiftOf(BinOp op, ExprPtr lhs, ExprPtr rhs, std::size_t pos) {
    if (ExprPtr call = overloadedBinary(op, lhs, rhs, pos)) return call;
    refuseScopedOperand(lhs->type(), rhs->type(), binOpSpelling(op), pos);
    const Type *lt = promote(lhs->type());
    const Type *rt = promote(rhs->type());
    ExprPtr n(new Binary(op, convert(std::move(lhs), lt),
                             convert(std::move(rhs), rt)));
    n->setType(lt);
    return n;
}

void Parser::requireAssignable(const Expr &e, std::size_t pos, const char *what) {
    {
        std::string creg;
        if (isCregisterRead(e, creg))
            src_.fail(pos, "'" + creg + "' is a control register: write it with = or with an operator and =, as in " + creg + " |= 1 - ++ and -- are not for it");
    }
    if (!isLvalue(e))
        src_.fail(pos, std::string(what) + " is not something that can be assigned to");
    if (e.type()->isArray())
        src_.fail(pos, "an array cannot be assigned to");
    if (const Var *v = dynamic_cast<const Var *>(&e))
        if (v->readOnly())
            src_.fail(pos, "'" + v->name() + "' is const and cannot be assigned to");
    // Reaching a const through a pointer or a member is the case the
    // read-only flag on the object cannot see: nothing here is a named
    // object, and the only record that it may not be written is its type.
    if (e.type()->isConst())
        src_.fail(pos, std::string(what) + " is '" + e.type()->describe() +
                       "', and a const cannot be assigned to");
}

ExprPtr Parser::compound(BinOp op, ExprPtr target, ExprPtr value, std::size_t pos) {
    // **A class's `@=` is a call on the object, which may be a prvalue** - [over.match.oper]/2:
    // `bitset(*this) <<= n` is the temporary's operator<<=, reached through its address as `=` reaches one.
    // Only the built-in operator wants an lvalue.
    if (!target->type()->unqualified()->isStructOrUnion()) {
        requireAssignable(*target, pos, "the left of a compound assignment");
    } else if (!isGlvalue(*target) && !target->type()->isConst()) {
        const Type *t = target->type();
        ExprPtr addr(new Unary('&', std::move(target)));
        addr->setType(types_.pointerTo(t));
        target.reset(new Unary('*', std::move(addr)));
        target->setType(t);
        target->setDeclCategory(Expr::Category::Prvalue);
    }
    const Type *to = target->type();

    // **`a += b` is not `a = a + b` when a is a class.** The rewrite below is
    // for a built-in operand; [over.match.oper] gives a class `operator+=`
    // alone, member or non-member, ranked as one set the way `a + b`'s are.
    const bool leftClass = to->unqualified()->isStructOrUnion();
    const bool rightClass = value->type()->unqualified()->isStructOrUnion();
    if (leftClass || rightClass) {
        const std::string name = std::string("operator") + binOpSpelling(op) + "=";
        switch (resolveOperator(name, *target, value.get(), pos)) {
        case OperatorChoice::Member: {
            std::vector<ExprPtr> args;
            args.push_back(std::move(value));
            const Type *objectType = target->type();
            return memberCallWith(std::move(target), objectType, name, pos,
                                  std::move(args));
        }
        case OperatorChoice::NonMember: {
            std::vector<ExprPtr> args;
            args.push_back(std::move(target));
            args.push_back(std::move(value));
            const Signature &sig = resolveChosenOperator(name, args, pos);
            return completeCall(name, sig.symbol, nullptr, sig.returns,
                                sig.params, sig.variadic, pos, std::move(args),
                                !sig.owner.empty());
        }
        case OperatorChoice::None:
            break;
        }
        // A class on the left has nowhere else to go: the built-in `@=` wants
        // an arithmetic lvalue, and a class is never one.
        if (leftClass)
            src_.fail(pos, "'" + to->unqualified()->describe() + "' declares no "
                           "'" + name + "' that takes this, and no non-member "
                           "one takes it either - a compound assignment on a "
                           "class is that operator alone: it is not rewritten "
                           "into '" + binOpSpelling(op) + "' and an assignment "
                           "the way it is for a built-in type");
        // **A class on the right reaches the built-in `@=` through its
        // conversion function**, [over.match.oper]/9 with [over.built]. Converted
        // here, so the rewrite below never goes looking for an `operator+`.
        const Type *rt = value->type();
        const Signature *conv = soleNumericConversion(rt);
        if (conv == nullptr)
            src_.fail(pos, "'" + to->describe() + "' cannot take '" +
                           rt->describe() + "' with '" + binOpSpelling(op) +
                           "=' - no '" + name + "' is declared for the pair, and "
                           "the built-in one would need the class to convert to "
                           "a number, which it does not");
        std::vector<ExprPtr> none;
        value = memberCallWith(std::move(value), rt, conv->name, pos,
                               std::move(none));
    }

    if (ExprPtr readBack = clonePure(*target)) {
        ExprPtr combined = (op == BinOp::Shl || op == BinOp::Shr)
            ? shiftOf(op, std::move(readBack), std::move(value), pos)
            : arithmetic(op, std::move(readBack), std::move(value), pos);
        ExprPtr node(new Assign(std::move(target), convert(std::move(combined), to)));
        node->setType(to);
        return node;
    }

    if (const MemberAccess *m = dynamic_cast<const MemberAccess *>(target.get()))
        if (m->isBitField())
            src_.fail(pos, "'" + m->name() + "' is a bit-field, so it has no "
                           "address to take - and the object it is reached "
                           "through has an effect that cannot happen twice; "
                           "give that object a name first");

    const Type *ptr = types_.pointerTo(to);
    int slot = allocateFrameSlot(ptr);

    const std::string hidden = "$compound";

    ExprPtr addr(new Unary('&', std::move(target)));
    addr->setType(ptr);
    ExprPtr slotVar(Var::local(hidden, slot));
    slotVar->setType(ptr);
    ExprPtr save(new Assign(std::move(slotVar), std::move(addr)));
    save->setType(ptr);

    ExprPtr through[2];
    for (int k = 0; k < 2; k++) {
        ExprPtr v(Var::local(hidden, slot));
        v->setType(ptr);
        ExprPtr d(new Unary('*', std::move(v)));
        d->setType(to);
        through[k] = std::move(d);
    }

    ExprPtr combined = (op == BinOp::Shl || op == BinOp::Shr)
        ? shiftOf(op, std::move(through[0]), std::move(value), pos)
        : arithmetic(op, std::move(through[0]), std::move(value), pos);
    ExprPtr store(new Assign(std::move(through[1]), convert(std::move(combined), to)));
    store->setType(to);

    ExprPtr node(new Comma(std::move(save), std::move(store)));
    node->setType(to);
    return node;
}

// **[expr.ass]/1 and [expr.pre.incr]/1: an assignment and a prefix `++` are lvalues that name their left
// operand**, so `(a = b) = c`, `(a += 1) += 2`, `++ ++a` and `(++a)++` go on with that operand (1.80: each was
// refused as "not something that can be assigned to"; a reference bound to one has named it again since
// before). The assignment an lvalue of that kind was made by, or null.
static const Assign *assignedBy(const Expr &e) {
    if (e.declCategory() != Expr::Category::Lvalue) return nullptr;
    if (const Assign *a = dynamic_cast<const Assign *>(&e)) return a;
    // what afterAssigned leaves: the earlier assignments, then the last one
    if (const Comma *c = dynamic_cast<const Comma *>(&e)) return dynamic_cast<const Assign *>(&c->right());
    return nullptr;
}

// Where `n` is such an lvalue and its operand can be named twice - it has no effects of its own - `n` becomes
// that operand named again, and what is returned is to be evaluated first. Null, and `n` as it was, otherwise.
// A bit-field target is taken too (2.5, C8: `(s.a = 3) = 9`, `++(++s.b)` were refused), but not for `&`, which
// asks for bitFieldToo false and so meets the bit-field's own refusal.
ExprPtr Parser::takeAssigned(ExprPtr &n, bool bitFieldToo) {
    const Assign *as = assignedBy(*n);
    if (as == nullptr) return nullptr;
    if (!bitFieldToo)
        if (const MemberAccess *m = dynamic_cast<const MemberAccess *>(&as->target()))
            if (m->isBitField()) return nullptr;
    ExprPtr again = clonePure(as->target());
    if (!again) return nullptr;
    ExprPtr first = std::move(n);
    n = std::move(again);
    return first;
}

// **A bit-field named by an lvalue that is not a member access** ([expr.cond]/4, [expr.comma], [expr.ass]/1):
// `c ? s.a : s.b`, `(s.d, s.a)`, `(s.a = 3)`. Each is an lvalue that has no address, so reading it is done arm by arm
// by value, and writing it is the write done to the arm that names it (2.5, C8; 2.4 said "codegen: 'a' is a
// bit-field and has no address", with no line).
bool designatesBitField(const Expr &e) {
    if (const MemberAccess *m = dynamic_cast<const MemberAccess *>(&e)) return m->isBitField();
    if (const Conditional *c = dynamic_cast<const Conditional *>(&e))
        return c->declCategory() == Expr::Category::Lvalue &&
               (designatesBitField(c->thenArm()) || designatesBitField(c->elseArm()));
    if (const Comma *c = dynamic_cast<const Comma *>(&e)) return designatesBitField(c->right());
    if (const Assign *a = dynamic_cast<const Assign *>(&e))
        return a->declCategory() == Expr::Category::Lvalue && designatesBitField(a->target());
    return false;
}

// An arm of a `?:` that is itself such an lvalue - a `?:` with a bit-field arm, or an assignment to a bit-field -
// which isLvalue, asking for something with an address, does not count (the review of WP2.3: `(c ? (d ? s.a : s.b)
// : s.a) = 2` was "not something that can be assigned to", where the same with ints compiled).
static bool bitFieldLvalue(const Expr &e) {
    if (dynamic_cast<const Conditional *>(&e) == nullptr && dynamic_cast<const Assign *>(&e) == nullptr) return false;
    return e.declCategory() == Expr::Category::Lvalue && designatesBitField(e);
}

ExprPtr Parser::throughBitField(ExprPtr target, const std::function<ExprPtr(ExprPtr)> &apply) {
    if (Conditional *c = dynamic_cast<Conditional *>(target.get()))
        if (c->declCategory() == Expr::Category::Lvalue) {
            ExprPtr cond = c->takeCond();
            ExprPtr a = throughBitField(c->takeThen(), apply);
            ExprPtr b = throughBitField(c->takeElse(), apply);
            const Type *t = a->type();
            const Expr::Category category = a->declCategory() == Expr::Category::Lvalue &&
                                             b->declCategory() == Expr::Category::Lvalue
                                           ? Expr::Category::Lvalue : Expr::Category::Natural;
            ExprPtr n(new Conditional(std::move(cond), std::move(a), std::move(b)));
            n->setType(t);
            n->setDeclCategory(category);
            return n;
        }
    if (Comma *c = dynamic_cast<Comma *>(target.get())) {
        ExprPtr left = c->takeLeft();
        ExprPtr right = throughBitField(c->takeRight(), apply);
        const Type *t = right->type();
        const Expr::Category category = right->declCategory();
        ExprPtr n(new Comma(std::move(left), std::move(right)));
        n->setType(t);
        n->setDeclCategory(category);
        return n;
    }
    return apply(std::move(target));
}

// `first`, then `r`: the value, type and category are r's.
ExprPtr Parser::afterAssigned(ExprPtr first, ExprPtr r) {
    if (!first) return r;
    const Type *t = r->type();
    const Expr::Category category = r->declCategory();
    ExprPtr both(new Comma(std::move(first), std::move(r)));
    both->setType(t);
    both->setDeclCategory(category);
    return both;
}

ExprPtr Parser::incDec(ExprPtr target, bool increment, bool prefix, std::size_t pos) {
    // `++(c ? s.a : s.b)` is `c ? ++s.a : ++s.b`, and `(s.d, s.a)++` is `(s.d, s.a++)` (2.5, C8)
    if ((dynamic_cast<const Conditional *>(target.get()) || dynamic_cast<const Comma *>(target.get())) &&
        designatesBitField(*target))
        return throughBitField(std::move(target), [&](ExprPtr arm) {
            // the prefix form is an lvalue ([expr.pre.incr]/1), so that `++(++(c ? s.a : s.b))` goes on (the review)
            ExprPtr r = incDec(std::move(arm), increment, prefix, pos);
            if (prefix && dynamic_cast<const Assign *>(r.get())) r->setDeclCategory(Expr::Category::Lvalue);
            return r;
        });
    if (ExprPtr first = takeAssigned(target)) {
        ExprPtr r = incDec(std::move(target), increment, prefix, pos);
        if (prefix && dynamic_cast<const Assign *>(r.get())) r->setDeclCategory(Expr::Category::Lvalue);
        return afterAssigned(std::move(first), std::move(r));
    }
    // **The dummy `int` is how the standard tells the two apart**, and it is a
    // real parameter: [over.inc] gives the postfix form an extra int and passes 0
    // in it, so postfix is the ordinary two-operand resolution and prefix the one.
    if (target->type()->unqualified()->isStructOrUnion()) {
        const char *spelling = increment ? "++" : "--";
        const std::string name = std::string("operator") + spelling;
        const Type *self = target->type();

        ExprPtr dummy;
        if (!prefix) {
            dummy.reset(new Num(0LL));
            dummy->setType(types_.intType());
        }
        switch (resolveOperator(name, *target, dummy.get(), pos)) {
        case OperatorChoice::Member: {
            std::vector<ExprPtr> args;
            if (!prefix) args.push_back(std::move(dummy));
            return memberCallWith(std::move(target), self, name, pos,
                                  std::move(args));
        }
        case OperatorChoice::NonMember: {
            std::vector<ExprPtr> args;
            args.push_back(std::move(target));
            if (!prefix) args.push_back(std::move(dummy));
            const Signature &sig = resolveChosenOperator(name, args, pos);
            applyDefaults(sig, args, pos);
            return completeCall(name, sig.symbol, nullptr, sig.returns,
                                sig.params, sig.variadic, pos, std::move(args),
                                !sig.owner.empty());
        }
        case OperatorChoice::None:
            src_.fail(pos, std::string("'") + spelling + "' needs a '" + name +
                           "' for '" + self->describe() + "', and there is none");
        }
    }

    // [expr.pre.incr]/2 and [expr.post.incr]/2: a bool may be incremented (deprecated) and never
    // decremented - `--b` was accepted (1.28, 2026-10-22, review of 1.25, neg75).
    if (!increment && target->type() != nullptr && target->type()->unqualified()->isBool())
        src_.fail(pos, std::string("'") + (prefix ? "--b" : "b--") + "' on a bool is ill-formed - "
                       "[expr.pre.incr]/2: a bool has no value below false to step to; assign "
                       "'false' instead");

    if (prefix) {
        ExprPtr one(new Num(1LL));
        one->setType(types_.intType());
        return compound(increment ? BinOp::Add : BinOp::Sub, std::move(target),
                        std::move(one), pos);
    }

    const char *what = increment ? "the operand of postfix '++'"
                                 : "the operand of postfix '--'";
    requireAssignable(*target, pos, what);
    const Type *t = target->type();
    refuseScopedOperand(t, nullptr, increment ? "++" : "--", pos);
    // std::nullptr_t is a scalar and is still not something to step: it has
    // one value, so there is no next one.
    if (!t->isScalar() || t->isNullPtr())
        src_.fail(pos, std::string(what) + " needs a number or a pointer, not '" +
                       t->describe() + "'");
    // A bit-field has no address to step through: its old value is kept in a slot, the new one
    // stored as `f.a = old + 1` stores it, and the slot is the result - [expr.post.incr]/1.
    if (const MemberAccess *m = dynamic_cast<const MemberAccess *>(target.get()))
        if (m->isBitField()) {
            ExprPtr readBack = clonePure(*target);
            if (readBack == nullptr)
                src_.fail(pos, "'" + m->name() + "' is a bit-field, so it has no address to take - "
                               "and the object it is reached through has an effect that cannot "
                               "happen twice; give that object a name first");
            const Type *held = t->unqualified();
            const int slot = allocateFrameSlot(held);
            const std::string old = ".pf" + std::to_string(refTemps_++);
            ExprPtr keep(Var::local(old, slot));
            keep->setType(held);
            ExprPtr save(new Assign(std::move(keep), std::move(readBack)));
            save->setType(held);
            ExprPtr was(Var::local(old, slot));
            was->setType(held);
            ExprPtr one(new Num(1LL));
            one->setType(types_.intType());
            ExprPtr stepped = arithmetic(increment ? BinOp::Add : BinOp::Sub, std::move(was), std::move(one), pos);
            ExprPtr store(new Assign(std::move(target), convert(std::move(stepped), t)));
            store->setType(t);
            ExprPtr result(Var::local(old, slot));
            result->setType(held);
            ExprPtr both(new Comma(std::move(save), std::move(store)));
            both->setType(t);
            ExprPtr all(new Comma(std::move(both), std::move(result)));
            all->setType(held);
            return all;
        }
    if (t->isPointer() && !t->pointee()->isComplete())
        src_.fail(pos, std::string(what) + " is '" + t->describe() +
                       "', and there is no size to step by");

    long long step = t->isPointer() ? t->pointee()->size(target_) : 1;
    ExprPtr n(new Postfix(std::move(target), increment, step));
    n->setType(t);
    return n;
}

// **[expr]/13: the composite pointer type of two pointers**, or null where there is
// none - a void pointer beside an object pointer, a base beside a derived class,
// and otherwise the similar type with each level's const the union of both.
const Type *Parser::compositePointer(const Type *a, const Type *b) {
    a = a->unqualified();
    b = b->unqualified();
    if (!a->isPointer() || !b->isPointer()) return nullptr;
    const Type *pa = a->pointee(), *pb = b->pointee();
    const bool anyConst = pa->isConst() || pb->isConst();
    const Type *ua = pa->unqualified(), *ub = pb->unqualified();
    if (ua->isVoid() != ub->isVoid()) {
        const Type *other = ua->isVoid() ? ub : ua;
        if (other->isFunction()) return nullptr;
        const Type *v = ua->isVoid() ? ua : ub;
        return types_.pointerTo(anyConst ? types_.withConst(v) : v);
    }
    if (ua != ub && ua->isStructOrUnion() && ub->isStructOrUnion()) {
        const Type *base = publicBaseOffset(ua, ub) >= 0 ? ub
                         : publicBaseOffset(ub, ua) >= 0 ? ua : nullptr;
        if (base == nullptr) return nullptr;
        return types_.pointerTo(anyConst ? types_.withConst(base) : base);
    }
    // Similar types: walk the levels below the top in lockstep, recording const.
    std::vector<bool> ca, cb;
    const Type *x = a, *y = b;
    while (x->isPointer() && y->isPointer()) {
        x = x->pointee();
        y = y->pointee();
        ca.push_back(x->isConst());
        cb.push_back(y->isConst());
        x = x->unqualified();
        y = y->unqualified();
    }
    if (x != y) return nullptr;
    // Const added at a level is added at every level above it, the top excepted.
    std::vector<bool> c(ca.size());
    for (std::size_t i = 0; i < c.size(); i++) {
        c[i] = ca[i] || cb[i];
        if (c[i] != ca[i] || c[i] != cb[i])
            for (std::size_t k = 0; k < i; k++) c[k] = true;
    }
    const Type *t = x;
    for (std::size_t i = c.size(); i-- > 0;) {
        if (c[i]) t = types_.withConst(t);
        t = types_.pointerTo(t);
    }
    return t;
}

ExprPtr Parser::conditional() {
    ExprPtr cond = logicalOr();
    if (!peek().is("?")) return cond;

    std::size_t pos = peek().pos;
    at_++;
    cond = decay(std::move(cond));
    cond = contextualScalar(std::move(cond), pos, "the condition of '?:'");

    // **What each arm builds, only that arm may destroy.** The entries each
    // one adds are noted so the class path below can guard them.
    const std::size_t tempsBeforeA = pendingTemps_.size();
    const int throwsBeforeA = throwsSeen_;
    ExprPtr a = decay(expr());
    const std::size_t tempsAfterA = pendingTemps_.size();
    const int throwsAfterA = throwsSeen_;
    expect(":");
    // [expr.cond]/1: the third operand is an assignment-expression - `c ? x : y = 1` assigns to y, and
    // `c ? x : throw e` throws (1.27; it was read one level down, as C reads it).
    ExprPtr b = decay(assign());
    const std::size_t tempsAfterB = pendingTemps_.size();

    const Type *ta = a->type();
    const Type *tb = b->type();
    const Type *result = nullptr;

    // **What an arm built, only that arm destroys, whatever the `?:` gives** (1.81: only a class result guarded
    // its arms' temporaries, and `c ? m : atoi(s.substr(k).c_str())` destroyed a string that was never built,
    // and `c ? make().v : 2` the temporary twice where it was). A guard is set at the end of the arm, and the
    // full-expression's end destroys under it.
    auto guardArm = [&](ExprPtr arm, std::size_t from, std::size_t to) -> ExprPtr {
        if (arm->type() == nullptr || !arm->type()->isVoid()) return markSkippableTemporaries(std::move(arm), from, to);
        for (std::size_t k = from; k < to && k < pendingTemps_.size(); k++) {
            if (pendingTemps_[k].flag != 0 || destructorOf(pendingTemps_[k].type) == nullptr) continue;
            pendingTemps_[k].flag = guardFlag();
            ExprPtr mark(new Comma(std::move(arm), setGuard(pendingTemps_[k].flag, 1)));
            mark->setType(types_.get(Kind::Void));
            arm = std::move(mark);
        }
        return arm;
    };

    // **[expr.cond]/2: a throw-expression arm takes the other arm's type**
    // (`b ? 7 : throw 1` is an int); a class-typed other arm would need its
    // temporary built by the arm, not done yet.
    {
        const bool aThrows = ta->isVoid() && throwsAfterA > throwsBeforeA;
        const bool bThrows = tb->isVoid() && throwsSeen_ > throwsAfterA;
        if (aThrows != bThrows) {
            const Type *other = (aThrows ? tb : ta)->unqualified();
            if (!other->isVoid()) {
                if (other->isStructOrUnion())
                    src_.fail(pos, "'?:' with a 'throw' arm and an arm of class type '" + other->describe() +
                                   "' is not supported yet - throw in a statement of its own, or give the "
                                   "class arm to a variable first");
                ExprPtr zero(new Num(0LL));
                zero->setType(other->isFloating() ? types_.doubleType() : types_.intType());
                if (other->isFloating()) zero.reset(new Num(0.0L)), zero->setType(types_.doubleType());
                zero = convert(std::move(zero), other);
                ExprPtr &thrower = aThrows ? a : b;
                ExprPtr never(new Comma(std::move(thrower), std::move(zero)));
                never->setType(other);
                thrower = std::move(never);
                ta = a->type();
                tb = b->type();
            }
        }
    }

    // **[expr.cond]/3, one class arm and one not**: the class converts by its
    // conversion function to the other's type, the answer (`t ? f : 1.0`
    // for an F with `operator double()`).
    if (ta->unqualified()->isStructOrUnion() != tb->unqualified()->isStructOrUnion()) {
        const bool classIsA = ta->unqualified()->isStructOrUnion();
        const Type *cls = classIsA ? ta : tb;
        const Type *other = (classIsA ? tb : ta)->unqualified();
        if (!other->isVoid() && conversionFunction(cls, other) != nullptr) {
            if (classIsA) a = convert(std::move(a), other); else b = convert(std::move(b), other);
            ta = a->type();
            tb = b->type();
        }
    }

    // **[expr.cond]/3: two lvalues, one of which binds directly to a reference to the other's type** -
    // the same type with less cv (`c ? x : cx`), or a class derived from the other's with no more cv
    // (`c ? derived : base`). That arm converts to an lvalue of the other's type and /4 makes the `?:` an
    // lvalue of it: no copy. 1.94 and before did it for a scalar and const alone; a class went to the
    // prvalue path below, which copies, and `const S &r = c ? s : cs;` bound a temporary destroyed at
    // the end of the full-expression (cppparse's back end, built by cpp11, wrote names from freed storage),
    // and `c ? derived : base` was refused.
    if (ta != tb && !ta->isVoid() && !tb->isVoid() && isLvalue(*a) && isLvalue(*b)) {
        auto bindsTo = [&](const Type *from, const Type *to) {
            if ((from->isConst() && !to->isConst()) || (from->isVolatile() && !to->isVolatile())) return false;
            const Type *uf = from->unqualified(), *ut = to->unqualified();
            if (uf == ut) return true;
            if (!uf->isStructOrUnion() || !ut->isStructOrUnion() || accessibleBaseOffset(uf, ut) < 0) return false;
            if (baseSubobjectCount(uf, ut) > 1)
                src_.fail(pos, "the arms of '?:' are '" + ta->describe() + "' and '" + tb->describe() + "', and '" +
                               ut->describe() + "' is an ambiguous base of '" + uf->describe() +
                               "' - it holds more than one, and the arm names none of them in particular ([expr.cond]/3)");
            return true;
        };
        const bool aToB = bindsTo(ta, tb), bToA = bindsTo(tb, ta);
        if (aToB != bToA) {
            const Type *target = aToB ? tb : ta;
            ExprPtr &moved = aToB ? a : b;
            if (moved->type()->unqualified() != target->unqualified()) moved = baseSubobject(std::move(moved), target);
            moved->setType(target);
            ta = a->type();
            tb = b->type();
        }
    }

    // **[expr.cond]/4: both arms glvalues of one type, and the `?:` is one
    // too.**
    if (ta == tb && (isLvalue(*a) || bitFieldLvalue(*a)) && (isLvalue(*b) || bitFieldLvalue(*b)) &&
        (designatesBitField(*a) || designatesBitField(*b))) {
        // An arm that names a bit-field has no address to choose (2.5, C8): the `?:` is read arm by arm by value,
        // and marked an lvalue, which an assignment or `++` takes apart and does to the arm that is chosen.
        a = guardArm(std::move(a), tempsBeforeA, tempsAfterA);
        b = guardArm(std::move(b), tempsAfterA, tempsAfterB);
        ExprPtr n(new Conditional(std::move(cond), std::move(a), std::move(b)));
        n->setType(ta);
        n->setDeclCategory(Expr::Category::Lvalue);
        return n;
    }
    if (ta == tb && isLvalue(*a) && isLvalue(*b)) {
        const Type *ptr = types_.pointerTo(ta);
        ExprPtr at(new Unary('&', std::move(a)));
        at->setType(ptr);
        ExprPtr bt(new Unary('&', std::move(b)));
        bt->setType(ptr);
        at = guardArm(std::move(at), tempsBeforeA, tempsAfterA);
        bt = guardArm(std::move(bt), tempsAfterA, tempsAfterB);
        ExprPtr which(new Conditional(std::move(cond), std::move(at),
                                      std::move(bt)));
        which->setType(ptr);
        ExprPtr n(new Unary('*', std::move(which)));
        n->setType(ta);
        return n;
    }

    if (ta->isArithmetic() && tb->isArithmetic()) {
        // [expr.cond]/6: two arms of one type give that type - a char and a character literal a char, an
        // enumeration that enumeration - and only two types the usual arithmetic conversions.
        const bool oneType = ta->unqualified() == tb->unqualified();
        result = oneType ? ta->unqualified() : usualArithmetic(ta, tb);
        a = convert(std::move(a), result);
        b = convert(std::move(b), result);
    } else if (ta->unqualified()->isStructOrUnion() ||
               tb->unqualified()->isStructOrUnion()) {
        // **[expr.cond]/3: each arm is tried as the target for the other**, and
        // exactly one must convert - asked before anything is built, because
        // both directions have to be known before either is taken.
        const Type *pa = ta->unqualified();
        const Type *pb = tb->unqualified();
        const Type *want = nullptr;
        if (pa == pb) {
            want = pa;  // one class, two cv: a prvalue, no constness
        } else {
            // [expr.cond]/3.3.1: two classes of which one is a base of the other - the derived converts to the
            // base where the base's cv is at least the derived's, and nothing else is tried: `c ? b : cd` for
            // a B and a const D is ill-formed (cl: C2446), where 1.94 copied cd into a B
            const bool related = pa->isStructOrUnion() && pb->isStructOrUnion() &&
                                 (accessibleBaseOffset(pa, pb) > -1 || accessibleBaseOffset(pb, pa) > -1);
            auto toBase = [&](const Type *from, const Type *to) {
                if (accessibleBaseOffset(from->unqualified(), to->unqualified()) > -1 &&
                    baseSubobjectCount(from->unqualified(), to->unqualified()) > 1)
                    src_.fail(pos, "the arms of '?:' are '" + ta->describe() + "' and '" + tb->describe() + "', and '" +
                                   to->unqualified()->describe() + "' is an ambiguous base of '" +
                                   from->unqualified()->describe() + "' ([expr.cond]/3)");
                return accessibleBaseOffset(from->unqualified(), to->unqualified()) > -1 &&
                       !(from->isConst() && !to->isConst()) && !(from->isVolatile() && !to->isVolatile());
            };
            const bool aToB = related ? toBase(ta, tb)
                                      : pb->isStructOrUnion() && convertingConstructor(pb, *a) != nullptr;
            const bool bToA = related ? toBase(tb, ta)
                                      : pa->isStructOrUnion() && convertingConstructor(pa, *b) != nullptr;
            if (aToB && !bToA) want = pb;
            else if (bToA && !aToB) want = pa;
            else
                src_.fail(pos, std::string("the arms of '?:' are '") +
                               ta->describe() + "' and '" + tb->describe() +
                               (aToB ? "', and each converts to the other, so "
                                       "neither is the answer"
                                     : "', and neither converts to the other"));
        }

        // **The answer needs storage of its own**, which is the whole of why
        // this was refused: a `Conditional` yields a value the backends move
        // as a scalar and a class has nowhere to be moved to.
        const int slot = allocateFrameSlot(want);
        int guard = 0;
        if (destructorOf(want) != nullptr) {
            guard = guardFlag();
            pendingTemps_.push_back(Temporary{ slot, want, guard });
        }
        ExprPtr armA = buildInto(want, slot, std::move(a), guard, pos);
        armA = markArmTemporaries(std::move(armA), tempsBeforeA, tempsAfterA);
        ExprPtr armB = buildInto(want, slot, std::move(b), guard, pos);
        armB = markArmTemporaries(std::move(armB), tempsAfterA, tempsAfterB);
        ExprPtr chosen(new Conditional(std::move(cond), std::move(armA),
                                       std::move(armB)));
        chosen->setType(types_.intType());

        ExprPtr again(Var::local("$cond", slot));
        again->setType(want);
        ExprPtr at(new Unary('&', std::move(again)));
        at->setType(types_.pointerTo(want));
        ExprPtr both(new Comma(std::move(chosen), std::move(at)));
        both->setType(types_.pointerTo(want));
        ExprPtr made(new Unary('*', std::move(both)));
        made->setType(want);
        // About to expire, like any other temporary: without the mark, passing
        // one by value would reach for the copy constructor.
        made->setXvalue();
        made->setDeclCategory(Expr::Category::Prvalue);
        return made;
    } else if (ta == tb) {
        result = ta;
    } else if (ta->unqualified() == tb->unqualified()) {
        // [expr.cond]/6: a non-class prvalue has no cv (`const char *`)
        result = ta->unqualified();
    } else if (ta->isPointer() && isNullConstant(*b)) {
        result = ta;
        b = convert(std::move(b), result);
    } else if (tb->isPointer() && isNullConstant(*a)) {
        result = tb;
        a = convert(std::move(a), result);
    } else if (const Type *both = compositePointer(ta, tb)) {
        // [expr.cond]/6: two pointers meet at their composite pointer type.
        result = both;
        a = convert(std::move(a), result);
        b = convert(std::move(b), result);
    } else {
        src_.fail(pos, "the arms of '?:' have incompatible types '" +
                       ta->describe() + "' and '" + tb->describe() + "'");
    }

    a = guardArm(std::move(a), tempsBeforeA, tempsAfterA);
    b = guardArm(std::move(b), tempsAfterA, tempsAfterB);
    ExprPtr n(new Conditional(std::move(cond), std::move(a), std::move(b)));
    n->setType(result);
    return n;
}

// `x = {v}` and `x = {}` for a scalar x: the one value, narrowing refused as in any list, or zero.
ExprPtr Parser::scalarFromList(const Type *to, std::size_t pos) {
    Init in = parseInitialiser();
    if (in.items.empty()) {
        ExprPtr zero(new Num(0LL));
        zero->setType(types_.intType());
        return convert(std::move(zero), to->unqualified());
    }
    if (in.items.size() != 1 || in.items[0].isList)
        src_.fail(pos, "'" + to->describe() + "' is assigned one value, and this list has " +
                       std::to_string(in.items.size()) + " - [expr.ass]/9");
    checkNarrowing(to->unqualified(), *in.items[0].value, in.items[0].pos, "the left of '='");
    return decay(std::move(in.items[0].value));
}

ExprPtr Parser::assign() {
    // [expr.ass]/1: a throw-expression is an assignment-expression (1.27).
    if (peek().is("throw")) return throwExpression();
    ExprPtr n = conditional();
    {
        // a control register on the left: CSR |= 1 is the read, the operation and the write; IER = 0x12 the write alone
        static const struct { const char *tok; BinOp op; } kOps[] = {
            { "+=", BinOp::Add }, { "-=", BinOp::Sub }, { "*=", BinOp::Mul }, { "/=", BinOp::Div }, { "%=", BinOp::Mod },
            { "&=", BinOp::BitAnd }, { "|=", BinOp::BitOr }, { "^=", BinOp::BitXor }, { "<<=", BinOp::Shl }, { ">>=", BinOp::Shr } };
        std::string creg;
        if (isCregisterRead(*n, creg)) {
            for (const auto &c : kOps) {
                if (!peek().is(c.tok)) continue;
                std::size_t pos = peek().pos; at_++;
                ExprPtr value = decay(assign());
                ExprPtr combined = (c.op == BinOp::Shl || c.op == BinOp::Shr) ? shiftOf(c.op, std::move(n), std::move(value), pos)
                                                                              : arithmetic(c.op, std::move(n), std::move(value), pos);
                return cregisterWrite(creg, std::move(combined), pos);
            }
            if (peek().is("=")) {
                std::size_t pos = peek().pos; at_++;
                return cregisterWrite(creg, decay(assign()), pos);
            }
        }
    }
    static const char *const kAssigning[] = { "=", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "<<=", ">>=" };
    // **`(c ? s.a : s.b) = v` and `(s.d, s.a) += v`** (2.5, C8): the value is worked out once, into a slot, and
    // the assignment done to the arm, or the right operand, that names the bit-field - `c ? (s.a = t) : (s.b = t)`.
    if ((dynamic_cast<const Conditional *>(n.get()) || dynamic_cast<const Comma *>(n.get())) && designatesBitField(*n))
        for (const char *op : kAssigning)
            if (peek().is(op)) {
                const std::size_t pos = peek().pos;
                at_++;
                ExprPtr value = decay(assign());
                const Type *held = value->type()->unqualified();
                const int slot = allocateFrameSlot(held);
                const std::string name = ".bv" + std::to_string(refTemps_++);
                ExprPtr keep(Var::local(name, slot));
                keep->setType(held);
                ExprPtr save(new Assign(std::move(keep), std::move(value)));
                save->setType(held);
                static const struct { const char *tok; BinOp op; } kCompound[] = {
                    { "+=", BinOp::Add }, { "-=", BinOp::Sub }, { "*=", BinOp::Mul }, { "/=", BinOp::Div },
                    { "%=", BinOp::Mod }, { "&=", BinOp::BitAnd }, { "|=", BinOp::BitOr }, { "^=", BinOp::BitXor },
                    { "<<=", BinOp::Shl }, { ">>=", BinOp::Shr } };
                ExprPtr done = throughBitField(std::move(n), [&](ExprPtr arm) -> ExprPtr {
                    ExprPtr first = takeAssigned(arm);
                    ExprPtr v(Var::local(name, slot));
                    v->setType(held);
                    ExprPtr r;
                    for (const auto &c : kCompound)
                        if (std::strcmp(op, c.tok) == 0) r = compound(c.op, std::move(arm), std::move(v), pos);
                    if (!r) {
                        requireAssignable(*arm, pos, "the left of '='");
                        const Type *to = arm->type();
                        checkAssignable(*v, to, pos, "the left of '='");
                        r.reset(new Assign(std::move(arm), convert(std::move(v), to)));
                        r->setType(to);
                    }
                    if (dynamic_cast<const Assign *>(r.get())) r->setDeclCategory(Expr::Category::Lvalue);
                    return afterAssigned(std::move(first), std::move(r));
                });
                const Type *t = done->type();
                const Expr::Category category = done->declCategory();
                ExprPtr both(new Comma(std::move(save), std::move(done)));
                both->setType(t);
                both->setDeclCategory(category);
                return both;
            }
    for (const char *op : kAssigning)
        if (peek().is(op)) {
            if (ExprPtr first = takeAssigned(n)) return afterAssigned(std::move(first), assignFrom(std::move(n)));
            break;
        }
    return assignFrom(std::move(n));
}

// The rest of an assignment-expression, its left operand read.
ExprPtr Parser::assignFrom(ExprPtr n) {
    static const struct { const char *tok; BinOp op; } kCompound[] = {
        { "+=", BinOp::Add }, { "-=", BinOp::Sub }, { "*=", BinOp::Mul },
        { "/=", BinOp::Div }, { "%=", BinOp::Mod }, { "&=", BinOp::BitAnd },
        { "|=", BinOp::BitOr }, { "^=", BinOp::BitXor },
        { "<<=", BinOp::Shl }, { ">>=", BinOp::Shr },
    };
    for (const auto &c : kCompound) {
        if (peek().is(c.tok)) {
            std::size_t pos = peek().pos; at_++;
            // **[expr.ass]/9: `s += {'c', 'd'}`** - a class's operator takes the list as a braced argument,
            // and a scalar's `x += {v}` is `x += v` with the list's narrowing rule.
            if (peek().is("{")) {
                if (n->type()->unqualified()->isStructOrUnion()) {
                    std::vector<ExprPtr> args;
                    args.push_back(bracedPlaceholder(parseInitialiser()));
                    const Type *objectType = n->type();
                    return memberCallWith(std::move(n), objectType, std::string("operator") + c.tok, pos,
                                          std::move(args));
                }
                ExprPtr one = scalarFromList(n->type(), pos);
                ExprPtr r = compound(c.op, std::move(n), std::move(one), pos);
                if (dynamic_cast<const Assign *>(r.get())) r->setDeclCategory(Expr::Category::Lvalue);
                return r;
            }
            ExprPtr r = compound(c.op, std::move(n), decay(assign()), pos);
            if (dynamic_cast<const Assign *>(r.get())) r->setDeclCategory(Expr::Category::Lvalue);
            return r;
        }
    }

    if (!peek().is("=")) return n;
    std::size_t pos = peek().pos;
    at_++;

    // A class prvalue - `mk(x) = 5`, `std::tie(a, b) = t` - is assigned as any member function is called on it,
    // [over.match.oper]/2: through its address, as memberCallWith takes one, and marked a prvalue as a slot is.
    if (n->type()->unqualified()->isStructOrUnion() && !isGlvalue(*n) && !n->type()->isConst()) {
        const Type *t = n->type();
        ExprPtr addr(new Unary('&', std::move(n)));
        addr->setType(types_.pointerTo(t));
        n.reset(new Unary('*', std::move(addr)));
        n->setType(t);
        n->setDeclCategory(Expr::Category::Prvalue);
    }
    // [over.match.oper]/2: `=` on a class object is its operator=, which an xvalue calls as an lvalue does,
    // and a const one when it is a const member - `std::ignore`'s; a const class is refused below otherwise.
    if (!(n->type()->unqualified()->isStructOrUnion() && isGlvalue(*n)))
        requireAssignable(*n, pos, "the left of '='");

    const Type *to = n->type();
    ExprPtr value;
    // **[expr.ass]/9: `v = {1, 2, 3}`** - `v.operator=({1, 2, 3})` for a class with an assignment of its own,
    // a temporary made from the list for one without, and for a scalar the one value.
    if (peek().is("{")) {
        const Type *cls = to->unqualified();
        if (cls->isStructOrUnion() && overloadsOf(assignmentKey(cls->tag())) != nullptr) {
            std::vector<ExprPtr> args;
            args.push_back(bracedPlaceholder(parseInitialiser()));
            const Type *objectType = n->type();
            return memberCallWith(std::move(n), objectType, "operator=", pos, std::move(args));
        }
        if (cls->isStructOrUnion()) value = listTemporary(cls, pos);
        else value = scalarFromList(to, pos);
    } else {
        OverloadTarget hold(*this, to);
        value = decay(assign());
    }

    // **`t = 5` where the class declares an `operator=` that takes an int.**
    if (to->unqualified()->isStructOrUnion() && value->type() != nullptr &&
        value->type()->unqualified() != to->unqualified() &&
        resolveOperator("operator=", *n, value.get(), pos) ==
            OperatorChoice::Member) {
        std::vector<ExprPtr> args;
        args.push_back(std::move(value));
        const Type *objectType = n->type();
        return memberCallWith(std::move(n), objectType, "operator=", pos,
                              std::move(args));
    }

    if (to->unqualified()->isStructOrUnion() && to->isConst()) requireAssignable(*n, pos, "the left of '='");
    // The implicit copy assignment takes its operand through a converting constructor, [over.ics.user].
    if (to->unqualified()->isStructOrUnion() && value->type() != nullptr &&
        value->type()->unqualified() != to->unqualified() &&
        !(value->type()->unqualified()->isStructOrUnion() &&
          accessibleBaseOffset(value->type()->unqualified(), to->unqualified()) >= 0))
        if (ExprPtr made = userConversion(to->unqualified(), value, pos)) value = std::move(made);
    checkAssignable(*value, to, pos, "the left of '='");

    // **A class with a copy assignment of its own is assigned by calling it**,
    // not by moving its bytes - the one for the value's category, an lvalue
    // taking `const T &` and an xvalue or prvalue `T &&` (review A22).
    if (const Signature *op = copyAssignOf(to->unqualified())) {
        const std::vector<std::size_t> *set = overloadsOf(assignmentKey(to->unqualified()->tag()));
        if (set != nullptr) {
            const bool wantMove = !isLvalue(*value);
            for (std::size_t i = 0; i < set->size(); i++) {
                const Signature &cand = functions_[(*set)[i]];
                if (cand.params.empty()) continue;
                if (cand.params[0]->isReference() && cand.params[0]->isRValueReference() == wantMove) {
                    op = &cand;
                    break;
                }
            }
        }
        markUsed(op);
        if (!op->isNoexcept) mayThrow_++;
        const Type *selfPtr = types_.pointerTo(to->unqualified());
        ExprPtr addr(new Unary('&', std::move(n)));
        addr->setType(selfPtr);
        std::vector<ExprPtr> args;
        args.push_back(std::move(addr));
        args.push_back(std::move(value));
        std::vector<const Type *> ps;
        ps.push_back(selfPtr);
        ps.push_back(op->params[0]);
        ExprPtr call = completeCall(to->unqualified()->tag() + "::operator=",
                                    op->symbol, nullptr, selfPtr, ps, false, pos,
                                    std::move(args));
        // It answers `X &`, which is a pointer below the parser - so what the
        // expression yields is that pointer read back, and `(a = b).m` goes on
        // working the way it does for a written assignment.
        ExprPtr result(new Unary('*', std::move(call)));
        result->setType(to->unqualified());
        return result;
    }

    // **A class that declares a move constructor has no bytewise assignment to
    // fall back on**: [class.copy]/23 deletes the implicit copy assignment, and
    // the deletion is unconditional. An implicit move constructor deletes nothing.
    if (to->unqualified()->isStructOrUnion()) {
        const Signature *mv = moveConstructorOf(to->unqualified());
        if (mv != nullptr && !mv->implicit)
            src_.fail(pos, "'" + to->unqualified()->describe() + "' declares "
                           "a move constructor, so its copy assignment is "
                           "deleted and '=' cannot copy one - assign the "
                           "members themselves, or give the class a copy "
                           "assignment operator");
        // **[class.copy]/23 deletes it too for a reference member or a const one of a type that
        // is not a class**, and for a member of a class whose own implicit one is deleted so - the
        // bytes were copied and the const member overwritten (review of 1.30, A2).
        struct Held {
            static const Member *blocking(const Parser &p, const Type *cls, int depth) {
                if (depth > 32) return nullptr;
                for (const Member &m : cls->members()) {
                    if (m.type == nullptr) continue;
                    if (m.type->isReference()) return &m;
                    const Type *e = m.type;
                    while (e->isArray()) e = e->pointee();
                    const Type *ec = e->unqualified();
                    if (ec->isStructOrUnion()) {
                        if (!ec->tag().empty() && p.overloadsOf(ec->tag() + "::operator=") == nullptr &&
                            blocking(p, ec, depth + 1) != nullptr)
                            return &m;
                    } else if (e->isConst()) {
                        return &m;
                    }
                }
                return nullptr;
            }
        };
        if (const Member *m = Held::blocking(*this, to->unqualified(), 0))
            src_.fail(pos, "'" + to->unqualified()->describe() + "' has " +
                           (m->type->isReference() ? "a reference member '" : "a const member '") +
                           m->name + "', so its implicit copy assignment is deleted ([class.copy]/23) "
                           "and '=' cannot assign one - assign the other members themselves, or "
                           "give the class an assignment operator of its own");
        // **An empty class's implicit assignment copies nothing** ([class.copy]/28 assigns its members, and
        // it has none): its byte may be a member's, `struct H : Empty { long v; }` sharing v's address.
        bool nothing = emptyClass(to);
        for (const Type::BaseSpec &b : to->unqualified()->bases())
            nothing = nothing && !b.isVirtual && emptyClass(b.type);
        if (nothing) {
            const Type *self = to->unqualified();
            ExprPtr addr(new Unary('&', std::move(n)));
            addr->setType(types_.pointerTo(self));
            ExprPtr both(new Comma(std::move(value), std::move(addr)));
            both->setType(types_.pointerTo(self));
            ExprPtr result(new Unary('*', std::move(both)));
            result->setType(self);
            return result;
        }
    }
    ExprPtr node(new Assign(std::move(n), convert(std::move(value), to)));
    node->setType(to);
    node->setDeclCategory(Expr::Category::Lvalue);
    return node;
}

ExprPtr Parser::expr() {
    ExprPtr n = assign();
    while (peek().is(",")) {
        const std::size_t pos = peek().pos;
        at_++;
        ExprPtr right = assign();
        if (ExprPtr call = overloadedSpelled(",", n, right, pos)) {
            n = std::move(call);
            continue;
        }
        right = decay(std::move(right));
        const Type *t = right->type();
        ExprPtr c(new Comma(std::move(n), std::move(right)));
        c->setType(t);
        n = std::move(c);
    }
    return n;
}

