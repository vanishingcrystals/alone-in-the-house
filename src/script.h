// script.h -- CPuzzle: a house's puzzles as data (assets/levels/levelN.pzl).
//
// The game has a few hundred puzzle rules, so they live in a small
// line-oriented rule file that the engine interprets instead of in CGame.  The format is
// deliberately primitive (in the spirit of the Symbian resource files the
// rest of the engine imitates): one statement per line, fields split by '|'.
//
//   var    <name> <init>                       declare (vars also appear on first use)
//   view   <name>                              start an inspect view
//   bg     <template> | <cond>                 first matching background wins
//   ov     <hot> <template> | <cond>           overlays drawn on a hotspot (all matching)
//   on     <view> <hot> | <cond> | <actions>   click a hotspot  (hot may end in '*')
//   walk   <object> | <cond> | <actions>       click an object while walking
//   eyes   <view|walk> <ms> | <cond> | <actions>   eyes held shut that long
//   enter  <view> | <cond> | <actions>         an inspect view is opened
//   combine <a> <b> | <cond> | <actions>       hold a, click b in the tin
//   open   <item> | <cond> | <actions>         hold an item, click it in the tin
//   start  | <cond> | <actions>                a fresh visit to the house (all matching run)
//   tick   | <cond> | <actions>                every frame (all matching run)
//   group  <name> | <cond>                     a level mesh group is visible while cond holds
//   inactive <object> | <cond>                 object cannot be clicked while cond holds
//   dark   <floor> <x0> <z0> <x1> <z1> | <cond>    unlit region (the torch matters there)
//   dreamfog <r> <g> <b> <near> <far>          the house asleep
//   dreamtint <r> <g> <b>                      per-channel light scale in percent
//
// Conditions: space separated, all must hold.  name=v name!v name<v name>v;
// "held=item", "has=item"; a leading '~' compares the seconds elapsed since
// the variable was stamped with "mark".  Templates: $name is replaced by the
// value of the variable; $[seq$k] first expands the brackets and then reads
// the variable of that name (seq0, seq1, ...).
#ifndef SCRIPT_H
#define SCRIPT_H
#include "e32base.h"
#include "f32file.h"

enum TRuleKind { ERuleOn, ERuleWalk, ERuleEyes, ERuleEnter, ERuleCombine, ERuleOpen, ERuleStart, ERuleTick };

class TPzRule { public: TInt iKind; TPtrC8 iA, iB; TInt iMs; TPtrC8 iCond, iAct; };
class TPzLayer { public: TInt iView; TPtrC8 iHot, iTemplate, iCond; };
class TPzView { public: TPtrC8 iName; };
class TPzGroup { public: TPtrC8 iName, iCond; };
class TPzDark { public: TInt iFloor; TReal32 iX0, iZ0, iX1, iZ1; TPtrC8 iCond; };
class TPzVar { public: TBuf8<20> iName; TInt iValue; };

// what the rules can ask the game about (items, the clicked hotspot, time)
class MPuzzleEnv
    {
public:
    virtual TBool EnvHeld(const TDesC8& aItem) const = 0;
    virtual TBool EnvHas(const TDesC8& aItem) const = 0;
    virtual TBool EnvPseudo(const TDesC8& aName, TInt& aValue) const = 0;
    };

NONSHARABLE_CLASS(CPuzzle) : public CBase
    {
public:
    static CPuzzle* NewL(RFs& aFs, const TDesC8& aFile, const MPuzzleEnv& aEnv);
    ~CPuzzle();
    // variables
    TInt Var(const TDesC8& aName) const;
    void SetVarL(const TDesC8& aName, TInt aValue);
    TInt VarCount() const { return iVars.Count(); }
    const TPzVar& VarAt(TInt aIndex) const { return iVars[aIndex]; }
    void ResetVars();                                 // back to the declared initial values
    // evaluation
    void Expand(const TDesC8& aIn, TDes8& aOut) const;
    TBool Eval(const TDesC8& aCond) const;
    // rules
    const TPzRule* Find(TInt aKind, const TDesC8& aA, const TDesC8& aB, TInt aMs = -1) const;
    TInt RuleCount() const { return iRules.Count(); }
    const TPzRule& RuleAt(TInt aIndex) const { return iRules[aIndex]; }
    TBool HotMatches(const TDesC8& aPattern, const TDesC8& aHot) const;
    // views
    TInt FindView(const TDesC8& aName) const;
    TBool Background(TInt aView, TDes8& aOut) const;
    TInt LayerCount() const { return iLayers.Count(); }
    const TPzLayer& LayerAt(TInt aIndex) const { return iLayers[aIndex]; }
    // world state
    TInt GroupCount() const { return iGroups.Count(); }
    const TPzGroup& GroupAt(TInt aIndex) const { return iGroups[aIndex]; }
    TBool ObjectInactive(const TDesC8& aObj) const;
    TBool InDark(TInt aFloor, TReal32 aX, TReal32 aZ) const;
    TBool HasDreamFog() const { return iHasDreamFog; }
public:
    TInt iDreamFog[3]; TReal32 iDreamNear, iDreamFar;
    TInt iDreamTint[3];
private:
    CPuzzle(const MPuzzleEnv& aEnv) : iEnv(aEnv) {}
    void ConstructL(RFs& aFs, const TDesC8& aFile);
    void ParseLineL(const TPtrC8& aLine, TInt aLineNo);
    TInt FindVar(const TDesC8& aName) const;
    TBool EvalTerm(const TDesC8& aTerm) const;
    TInt Resolve(const TDesC8& aIn, TInt aPos, TInt& aValue) const;
    TInt Lookup(const TDesC8& aName) const;
private:
    const MPuzzleEnv& iEnv;
    HBufC8* iText;                                    // every TPtrC8 below points into this
    RArray<TPzRule> iRules;
    RArray<TPzView> iViews;
    RArray<TPzLayer> iLayers;
    RArray<TPzGroup> iGroups;
    RArray<TPzDark> iDark;
    RArray<TPzRule> iInactive;                        // iA = object, iCond
    RArray<TPzVar> iVars;
    RArray<TPzVar> iInit;
    TBool iHasDreamFog;
    };

#endif
