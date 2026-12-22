// script.cpp -- CPuzzle: parse and evaluate a house's rule file.
#include "script.h"

static TBool IsIdent(TUint8 c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'; }

static TPtrC8 Trim(const TDesC8& aDes)
    {
    TInt a = 0, b = aDes.Length();
    while (a < b && aDes[a] <= ' ') a++;
    while (b > a && aDes[b - 1] <= ' ') b--;
    return aDes.Mid(a, b - a);
    }

static TBool ParseInt(const TDesC8& aDes, TInt& aValue)
    {
    if (aDes.Length() == 0) return EFalse;
    TInt i = 0, sign = 1, v = 0;
    if (aDes[0] == '-') { sign = -1; i = 1; if (aDes.Length() == 1) return EFalse; }
    for (; i < aDes.Length(); i++)
        {
        if (aDes[i] < '0' || aDes[i] > '9') return EFalse;
        v = v * 10 + (aDes[i] - '0');
        }
    aValue = v * sign;
    return ETrue;
    }

CPuzzle* CPuzzle::NewL(RFs& aFs, const TDesC8& aFile, const MPuzzleEnv& aEnv)
    {
    CPuzzle* self = new (ELeave) CPuzzle(aEnv);
    CleanupStack::PushL(self);
    self->ConstructL(aFs, aFile);
    CleanupStack::Pop(1);
    return self;
    }

CPuzzle::~CPuzzle()
    {
    iRules.Close(); iViews.Close(); iLayers.Close(); iGroups.Close(); iDark.Close();
    iInactive.Close(); iVars.Close(); iInit.Close();
    User::Free(iText);
    }

void CPuzzle::ConstructL(RFs& aFs, const TDesC8& aFile)
    {
    iDreamTint[0] = iDreamTint[1] = iDreamTint[2] = 100;
    iText = RFile::ReadAllLC(aFs, aFile);
    CleanupStack::Pop(1);
    const TDesC8& t = *iText;
    TInt start = 0, line = 1;
    for (TInt i = 0; i <= t.Length(); i++)
        {
        if (i == t.Length() || t[i] == '\n')
            {
            ParseLineL(t.Mid(start, i - start), line);
            start = i + 1; line++;
            }
        }
    }

void CPuzzle::ParseLineL(const TPtrC8& aLine, TInt aLineNo)
    {
    UNUSED(aLineNo);
    TPtrC8 line = Trim(aLine);
    if (line.Length() == 0 || line[0] == '#') return;
    // split into up to three '|' fields
    TPtrC8 f[3]; TInt nf = 0, s = 0;
    for (TInt i = 0; i <= line.Length() && nf < 3; i++)
        if (i == line.Length() || (line[i] == '|' && nf < 2))
            { f[nf++] = Trim(line.Mid(s, i - s)); s = i + 1; }
    TLex8 lex(f[0]);
    TPtrC8 kw = lex.NextToken();
    _LIT8(KVar, "var"); _LIT8(KView, "view"); _LIT8(KBg, "bg"); _LIT8(KOv, "ov"); _LIT8(KOn, "on"); _LIT8(KWalk, "walk");
    _LIT8(KEyes, "eyes"); _LIT8(KEnter, "enter"); _LIT8(KCombine, "combine"); _LIT8(KOpen, "open"); _LIT8(KStart, "start");
    _LIT8(KTick, "tick"); _LIT8(KGroup, "group"); _LIT8(KInactive, "inactive"); _LIT8(KDark, "dark");
    _LIT8(KDreamFog, "dreamfog"); _LIT8(KDreamTint, "dreamtint"); _LIT8(KItem, "item");
    if (kw == KVar)
        {
        TPzVar v; v.iName.Copy(lex.NextToken().Left(20)); v.iValue = 0; lex.Val(v.iValue);
        TInt k = FindVar(v.iName);
        if (k >= 0) { iVars[k].iValue = v.iValue; }
        else iVars.AppendL(v);
        for (TInt i = 0; i < iInit.Count(); i++) if (iInit[i].iName == v.iName) { iInit[i].iValue = v.iValue; return; }
        iInit.AppendL(v);
        return;
        }
    if (kw == KItem) return;                            // documentation only
    if (kw == KView) { TPzView v; v.iName.Set(lex.NextToken()); iViews.AppendL(v); return; }
    if (kw == KBg || kw == KOv)
        {
        if (iViews.Count() == 0) User::Leave(KErrCorrupt);
        TPzLayer l; l.iView = iViews.Count() - 1;
        if (kw == KOv) l.iHot.Set(lex.NextToken());
        l.iTemplate.Set(lex.NextToken());
        l.iCond.Set(f[1]);
        iLayers.AppendL(l);
        return;
        }
    if (kw == KGroup) { TPzGroup g; g.iName.Set(lex.NextToken()); g.iCond.Set(f[1]); iGroups.AppendL(g); return; }
    if (kw == KInactive) { TPzRule r; r.iKind = -1; r.iA.Set(lex.NextToken()); r.iMs = 0; r.iCond.Set(f[1]); iInactive.AppendL(r); return; }
    if (kw == KDark)
        {
        TPzDark d; User::LeaveIfError(lex.Val(d.iFloor));
        User::LeaveIfError(lex.Val(d.iX0)); User::LeaveIfError(lex.Val(d.iZ0));
        User::LeaveIfError(lex.Val(d.iX1)); User::LeaveIfError(lex.Val(d.iZ1));
        d.iCond.Set(f[1]); iDark.AppendL(d); return;
        }
    if (kw == KDreamFog)
        {
        for (TInt k = 0; k < 3; k++) User::LeaveIfError(lex.Val(iDreamFog[k]));
        User::LeaveIfError(lex.Val(iDreamNear)); User::LeaveIfError(lex.Val(iDreamFar));
        iHasDreamFog = ETrue; return;
        }
    if (kw == KDreamTint) { for (TInt k = 0; k < 3; k++) User::LeaveIfError(lex.Val(iDreamTint[k])); return; }
    TPzRule r; r.iMs = 0;
    if (kw == KOn) { r.iKind = ERuleOn; r.iA.Set(lex.NextToken()); r.iB.Set(lex.NextToken()); }
    else if (kw == KWalk) { r.iKind = ERuleWalk; r.iA.Set(lex.NextToken()); }
    else if (kw == KEyes) { r.iKind = ERuleEyes; r.iA.Set(lex.NextToken()); User::LeaveIfError(lex.Val(r.iMs)); }
    else if (kw == KEnter) { r.iKind = ERuleEnter; r.iA.Set(lex.NextToken()); }
    else if (kw == KCombine) { r.iKind = ERuleCombine; r.iA.Set(lex.NextToken()); r.iB.Set(lex.NextToken()); }
    else if (kw == KOpen) { r.iKind = ERuleOpen; r.iA.Set(lex.NextToken()); }
    else if (kw == KStart) r.iKind = ERuleStart;
    else if (kw == KTick) r.iKind = ERuleTick;
    else User::Leave(KErrCorrupt);
    r.iCond.Set(f[1]); r.iAct.Set(f[2]);
    iRules.AppendL(r);
    }

// ------------------------------------------------------------------ variables
TInt CPuzzle::FindVar(const TDesC8& aName) const
    {
    for (TInt i = 0; i < iVars.Count(); i++) if (iVars[i].iName == aName) return i;
    return KErrNotFound;
    }

TInt CPuzzle::Var(const TDesC8& aName) const
    {
    TInt k = FindVar(aName);
    return k >= 0 ? iVars[k].iValue : 0;
    }

void CPuzzle::SetVarL(const TDesC8& aName, TInt aValue)
    {
    TInt k = FindVar(aName);
    if (k >= 0) { iVars[k].iValue = aValue; return; }
    TPzVar v; v.iName.Copy(aName.Left(20)); v.iValue = aValue;
    iVars.AppendL(v);
    }

void CPuzzle::ResetVars()
    {
    iVars.Reset();
    for (TInt i = 0; i < iInit.Count(); i++) iVars.Append(iInit[i]);
    }

TInt CPuzzle::Lookup(const TDesC8& aName) const
    {
    TInt k = FindVar(aName);
    if (k >= 0) return iVars[k].iValue;
    TInt v = 0;
    if (iEnv.EnvPseudo(aName, v)) return v;
    return 0;
    }

// aIn[aPos] == '$'; returns the index just past the reference
TInt CPuzzle::Resolve(const TDesC8& aIn, TInt aPos, TInt& aValue) const
    {
    TInt i = aPos + 1;
    TBuf8<40> name;
    if (i < aIn.Length() && aIn[i] == '[')
        {
        TInt depth = 1, j = i + 1;
        while (j < aIn.Length() && depth > 0) { if (aIn[j] == '[') depth++; else if (aIn[j] == ']') depth--; if (depth) j++; }
        TBuf8<40> inner;
        Expand(aIn.Mid(i + 1, j - i - 1), inner);
        name.Copy(inner);
        i = Min(j + 1, aIn.Length());
        }
    else
        {
        while (i < aIn.Length() && IsIdent(aIn[i]) && name.Length() < 40) { name.Append(aIn[i]); i++; }
        }
    aValue = Lookup(name);
    return i;
    }

void CPuzzle::Expand(const TDesC8& aIn, TDes8& aOut) const
    {
    aOut.Zero();
    TInt i = 0;
    while (i < aIn.Length())
        {
        if (aIn[i] == '$')
            {
            TInt v = 0;
            i = Resolve(aIn, i, v);
            if (aOut.Length() + 11 < aOut.MaxLength()) aOut.AppendNum(v);
            continue;
            }
        if (aOut.Length() < aOut.MaxLength()) aOut.Append(aIn[i]);
        i++;
        }
    }

// ------------------------------------------------------------------ conditions
TBool CPuzzle::EvalTerm(const TDesC8& aTerm) const
    {
    TInt op = -1;
    for (TInt i = 1; i < aTerm.Length(); i++)
        if (aTerm[i] == '=' || aTerm[i] == '!' || aTerm[i] == '<' || aTerm[i] == '>') { op = i; break; }
    if (op < 0) return Lookup(aTerm) != 0;            // bare name: true when non-zero
    TPtrC8 lhs = aTerm.Left(op), rhs = aTerm.Mid(op + 1);
    TUint8 o = aTerm[op];
    _LIT8(KHeld, "held"); _LIT8(KHas, "has");
    if (lhs == KHeld || lhs == KHas)
        {
        TBool r = (lhs == KHeld) ? iEnv.EnvHeld(rhs) : iEnv.EnvHas(rhs);
        return o == '!' ? !r : r;
        }
    TInt a = 0;
    if (lhs.Length() && lhs[0] == '~')
        {
        TInt now = 0; _LIT8(KNow, "now"); iEnv.EnvPseudo(KNow, now);
        a = now - Lookup(lhs.Mid(1));
        }
    else a = Lookup(lhs);
    TInt b = 0;
    if (!ParseInt(rhs, b)) b = Lookup(rhs);
    switch (o)
        {
        case '=': return a == b;
        case '!': return a != b;
        case '<': return a < b;
        default: return a > b;
        }
    }

TBool CPuzzle::Eval(const TDesC8& aCond) const
    {
    TBuf8<320> e;
    Expand(aCond, e);
    TInt i = 0;
    while (i < e.Length())
        {
        while (i < e.Length() && e[i] <= ' ') i++;
        TInt j = i;
        while (j < e.Length() && e[j] > ' ') j++;
        if (j > i && !EvalTerm(e.Mid(i, j - i))) return EFalse;
        i = j;
        }
    return ETrue;
    }

// ------------------------------------------------------------------ lookups
TBool CPuzzle::HotMatches(const TDesC8& aPattern, const TDesC8& aHot) const
    {
    TInt n = aPattern.Length();
    if (n > 0 && aPattern[n - 1] == '*') return aHot.Length() >= n - 1 && aHot.Left(n - 1) == aPattern.Left(n - 1);
    return aPattern == aHot;
    }

const TPzRule* CPuzzle::Find(TInt aKind, const TDesC8& aA, const TDesC8& aB, TInt aMs) const
    {
    for (TInt i = 0; i < iRules.Count(); i++)
        {
        const TPzRule& r = iRules[i];
        if (r.iKind != aKind) continue;
        TBool m = EFalse;
        switch (aKind)
            {
            case ERuleOn: m = r.iA == aA && HotMatches(r.iB, aB); break;
            case ERuleCombine: m = (r.iA == aA && r.iB == aB) || (r.iA == aB && r.iB == aA); break;
            case ERuleEyes: m = r.iA == aA && aMs >= r.iMs; break;
            case ERuleWalk: case ERuleEnter: case ERuleOpen: m = r.iA == aA; break;
            default: m = ETrue; break;
            }
        if (m && Eval(r.iCond)) return &r;
        }
    return 0;
    }

TInt CPuzzle::FindView(const TDesC8& aName) const
    {
    for (TInt i = 0; i < iViews.Count(); i++) if (iViews[i].iName == aName) return i;
    return KErrNotFound;
    }

TBool CPuzzle::Background(TInt aView, TDes8& aOut) const
    {
    for (TInt i = 0; i < iLayers.Count(); i++)
        {
        const TPzLayer& l = iLayers[i];
        if (l.iView != aView || l.iHot.Length()) continue;
        if (Eval(l.iCond)) { Expand(l.iTemplate, aOut); return ETrue; }
        }
    return EFalse;
    }

TBool CPuzzle::ObjectInactive(const TDesC8& aObj) const
    {
    for (TInt i = 0; i < iInactive.Count(); i++)
        if (iInactive[i].iA == aObj && Eval(iInactive[i].iCond)) return ETrue;
    return EFalse;
    }

TBool CPuzzle::InDark(TInt aFloor, TReal32 aX, TReal32 aZ) const
    {
    for (TInt i = 0; i < iDark.Count(); i++)
        {
        const TPzDark& d = iDark[i];
        if (d.iFloor == aFloor && aX >= d.iX0 && aX <= d.iX1 && aZ >= d.iZ0 && aZ <= d.iZ1 && Eval(d.iCond)) return ETrue;
        }
    return EFalse;
    }
