// game.cpp -- ALONE IN THE HOUSE.
//
// Four houses, one occupant.  Each house is a room-escape whose answer is in
// the house itself, and each house can be slept in: shut your eyes on the bed
// long enough and you are in the same rooms asleep, where other things are
// true.  There is no HUD: the only things drawn over the world are the object
// in your hand (held up to the camera), the tin you keep things in (you look
// down into it), and the TAB pause card.
//
// The puzzles themselves are data: assets/levels/levelN.pzl (see script.h).
#include "game.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <windows.h>

_LIT8(KSaveLocal, "save.dat");

// Where the save lives: beside the game when that folder is writable,
// otherwise in the per-user data folder (e.g. when installed under Program Files).
static const TDesC8& SaveFileName(RFs& aFs)
    {
    UNUSED(aFs);
    static TBuf8<400> name;
    static TBool decided = EFalse;
    if (decided) return name;
    decided = ETrue;
    name.Copy(KSaveLocal);
    _LIT8(KProbe, "save.probe");
    TBuf8<600> probe; RFs::FullName(probe, KProbe);
    FILE* f = fopen(probe.PtrZ(), "wb");
    if (f) { fclose(f); remove(probe.PtrZ()); return name; }
    const char* base = getenv("APPDATA");
    if (base) { name.Copy(base); name.Append("\\AloneInTheHouse"); CreateDirectoryA(name.PtrZ(), 0); name.Append("\\save.dat"); }
    return name;
    }
#define KSaveFile SaveFileName(iFs)
_LIT8(KInspectDir, "assets/inspect/");
_LIT8(KCutDir, "assets/cut/");
_LIT8(KTin, "tin");
_LIT8(KWalkView, "walk");
_LIT8(KTorch, "torch");

const TReal32 KEye = 1.58f;
const TReal32 KRadius = 0.22f;
const TInt KTitleW = 960, KTitleH = 720;
const TInt KBeamRadius = 46;

static TBool ParseIntDes(const TDesC8& aDes, TInt& aValue)
    {
    TLex8 l(aDes);
    return l.Val(aValue) == KErrNone;
    }
static TBool ParseRealDes(const TDesC8& aDes, TReal32& aValue)
    {
    TLex8 l(aDes);
    return l.Val(aValue) == KErrNone;
    }

// =====================================================================  CInspectView
CInspectView* CInspectView::NewL(RFs& aFs, const TDesC8& aName, const TDesC8& aColour, const TPalette& aPal)
    {
    CInspectView* self = new (ELeave) CInspectView;
    CleanupStack::PushL(self);
    self->ConstructL(aFs, aName, aColour, aPal);
    CleanupStack::Pop(1);
    return self;
    }

CInspectView::~CInspectView() { iBg.Close(); iDepth.Close(); iHots.Close(); }

void CInspectView::ConstructL(RFs& aFs, const TDesC8& aName, const TDesC8& aColour, const TPalette& aPal)
    {
    iName.Copy(aName); iColour.Copy(aColour);
    TBuf8<96> p(KInspectDir); p.Append(aColour); p.Append(".aif");
    iBg.LoadL(aFs, p, aPal);
    p.Copy(KInspectDir); p.Append(aName); p.Append("_z.aif");
    iDepth.LoadL(aFs, p, aPal);
    p.Copy(KInspectDir); p.Append(aName); p.Append(".hot");
    if (aFs.IsValid(p))
        {
        HBufC8* buf = RFile::ReadAllLC(aFs, p);
        TLex8 lex(*buf);
        while (!lex.Eos())
            {
            TPtrC8 n = lex.NextToken();
            if (n.Length() == 0) break;
            THot h; h.iName.Copy(n.Left(16));
            User::LeaveIfError(lex.Val(h.iX0)); User::LeaveIfError(lex.Val(h.iY0));
            User::LeaveIfError(lex.Val(h.iX1)); User::LeaveIfError(lex.Val(h.iY1));
            iHots.AppendL(h);
            }
        CleanupStack::PopAndDestroy(1);
        }
    }

inline TReal32 CInspectView::Disp(TInt aX, TInt aY) const
    {
    aX = Clamp(aX, 0, iDepth.iW - 1); aY = Clamp(aY, 0, iDepth.iH - 1);
    return (iDepth.iPix[aY * iDepth.iW + aX] & 255) / 255.0f;
    }

void CInspectView::Draw(CRasterizer& aR, TReal32 aOx, TReal32 aOy) const
    {
    // backward warp with two fixed-point iterations: each output pixel asks
    // "which source pixel, pushed by its own nearness, lands on me?"
    TUint32* dst = aR.Pixels();
    for (TInt y = 0; y < KScreenH; y++)
        for (TInt x = 0; x < KScreenW; x++)
            {
            TReal32 sx = (TReal32)x, sy = (TReal32)y;
            for (TInt k = 0; k < 2; k++)
                {
                TReal32 d = Disp((TInt)sx, (TInt)sy);
                sx = x - aOx * d; sy = y - aOy * d;
                }
            TInt ix = Clamp((TInt)sx, 0, iBg.iW - 1), iy = Clamp((TInt)sy, 0, iBg.iH - 1);
            dst[y * KScreenW + x] = iBg.iPix[iy * iBg.iW + ix];
            }
    }

const THot* CInspectView::FindHot(const TDesC8& aName) const
    {
    for (TInt i = 0; i < iHots.Count(); i++) if (iHots[i].iName == aName) return &iHots[i];
    return 0;
    }

void CInspectView::DrawOverlay(CRasterizer& aR, const TDesC8& aHot, const RImage& aImg, TReal32 aOx, TReal32 aOy) const
    {
    const THot* h = FindHot(aHot);
    if (!h || !aImg.iPix) return;
    TReal32 d = Disp((h->iX0 + h->iX1) / 2, (h->iY0 + h->iY1) / 2);
    aR.BlitScaled(aImg, h->iX0 + (TInt)(aOx * d), h->iY0 + (TInt)(aOy * d), h->iX1 - h->iX0 + 1, h->iY1 - h->iY0 + 1);
    }

const THot* CInspectView::HitTest(TInt aX, TInt aY, TReal32 aOx, TReal32 aOy) const
    {
    TReal32 sx = (TReal32)aX, sy = (TReal32)aY;
    for (TInt k = 0; k < 2; k++) { TReal32 d = Disp((TInt)sx, (TInt)sy); sx = aX - aOx * d; sy = aY - aOy * d; }
    const THot* best = 0;
    TInt bestArea = KMaxTInt;
    for (TInt i = 0; i < iHots.Count(); i++)
        {
        const THot& h = iHots[i];
        if (h.iName.Length() && h.iName[0] == '_') continue;     // overlay anchor, not a control
        if (sx >= h.iX0 && sx <= h.iX1 && sy >= h.iY0 && sy <= h.iY1)
            {
            TInt a = (h.iX1 - h.iX0) * (h.iY1 - h.iY0);
            if (a < bestArea) { bestArea = a; best = &h; }     // smallest wins (a dial on a door)
            }
        }
    return best;
    }

// =====================================================================  CCutscene
CCutscene* CCutscene::NewL(RFs& aFs, const TDesC8& aName, const TPalette& aPal)
    {
    CCutscene* self = new (ELeave) CCutscene;
    CleanupStack::PushL(self);
    self->ConstructL(aFs, aName, aPal);
    CleanupStack::Pop(1);
    return self;
    }

CCutscene::~CCutscene()
    {
    for (TInt i = 0; i < iFrames.Count(); i++) iFrames[i].Close();
    iFrames.Close();
    }

void CCutscene::ConstructL(RFs& aFs, const TDesC8& aName, const TPalette& aPal)
    {
    TBuf8<96> p(KCutDir); p.Append(aName); p.Append("/info.txt");
    HBufC8* buf = RFile::ReadAllLC(aFs, p);
    TLex8 lex(*buf);
    TInt frames = 0;
    iFps = 12;
    _LIT8(KFrames, "frames"); _LIT8(KFps, "fps"); _LIT8(KHold, "hold"); _LIT8(KMusic, "music"); _LIT8(KSfx, "sfx");
    while (!lex.Eos())
        {
        TPtrC8 k = lex.NextToken();
        if (k.Length() == 0) break;
        if (k == KFrames) User::LeaveIfError(lex.Val(frames));
        else if (k == KFps) User::LeaveIfError(lex.Val(iFps));
        else if (k == KHold) User::LeaveIfError(lex.Val(iHoldLastMs));
        else if (k == KMusic) iMusic.Copy(lex.NextToken());
        else if (k == KSfx) iSfx.Copy(lex.NextToken());
        }
    CleanupStack::PopAndDestroy(1);
    if (frames <= 0) User::Leave(KErrCorrupt);
    iFrames.ReserveL(frames);
    for (TInt i = 0; i < frames; i++)
        {
        p.Copy(KCutDir); p.Append(aName); p.Append('/'); p.AppendNumFixedWidth(i, 3); p.Append(".aif");
        RImage img;
        img.LoadL(aFs, p, aPal);
        iFrames.AppendL(img);
        }
    }

TBool CCutscene::Draw(CRasterizer& aR, TUint32 aElapsedMs) const
    {
    TInt f = (TInt)(aElapsedMs * iFps / 1000);
    TBool more = ETrue;
    if (f >= iFrames.Count())
        {
        f = iFrames.Count() - 1;
        if ((TInt)aElapsedMs > iFrames.Count() * 1000 / iFps + iHoldLastMs) more = EFalse;
        }
    aR.Blit(iFrames[f], 0, 0);
    return more;
    }

// =====================================================================  CGame
CGame* CGame::NewL(CPlatform& aPlatform, RFs& aFs)
    {
    CGame* self = new (ELeave) CGame(aPlatform, aFs);
    CleanupStack::PushL(self);
    self->ConstructL();
    CleanupStack::Pop(1);
    return self;
    }

CGame::~CGame()
    {
    delete iLevel; delete iInspect; delete iCut; delete iPuzzle;
    delete iRaster; delete iAudio;
    iCloud.Close(); iBubble[0].Close(); iBubble[1].Close(); iBubble[2].Close();
    iTitle.Close(); iTitleFb.Close(); iIcon.Close(); iIconLit.Close(); iPause.Close(); iPauseSaved.Close(); iPhosphene.Close();
    for (TInt i = 0; i < iOverlays.Count(); i++) iOverlays[i].Close();
    for (TInt i = 0; i < iItemImg.Count(); i++) iItemImg[i].Close();
    iOverlays.Close(); iOverlayNames.Close(); iPauseHots.Close(); iItemImg.Close(); iItemNames.Close();
    User::Free(iPal.iLutRgb);
    }

TBool CGame::ImageL(RImage& aImg, const char* aPath)
    {
    TBuf8<96> p; p.Copy(aPath);
    aImg.LoadL(iFs, p, iPal);
    return ETrue;
    }

void CGame::ConstructL()
    {
    _LIT8(KPal, "assets/palette/nes.pal");
    iPal.LoadL(iFs, KPal);
    iRaster = CRasterizer::NewL(iPal);
    iAudio = CAudioMixer::NewL(iFs);
    _LIT8(KTitle, "assets/ui/title.rgb");
    iTitle.LoadRgbL(iFs, KTitle);
    iTitleFb.CreateL(KTitleW, KTitleH);
    ImageL(iIcon, "assets/ui/house_icon.aif");
    ImageL(iIconLit, "assets/ui/house_icon_lit.aif");
    ImageL(iCloud, "assets/ui/menu_cloud.aif");
    ImageL(iBubble[0], "assets/ui/menu_bubble0.aif");
    ImageL(iBubble[1], "assets/ui/menu_bubble1.aif");
    ImageL(iBubble[2], "assets/ui/menu_bubble2.aif");
    ImageL(iPause, "assets/ui/pause.aif");
    ImageL(iPauseSaved, "assets/ui/pause_saved.aif");
    ImageL(iPhosphene, "assets/ui/phosphene.aif");
    _LIT8(KPauseHot, "assets/ui/pause.hot");
    HBufC8* buf = RFile::ReadAllLC(iFs, KPauseHot);
    TLex8 lex(*buf);
    while (!lex.Eos())
        {
        TPtrC8 n = lex.NextToken();
        if (n.Length() == 0) break;
        THot h; h.iName.Copy(n.Left(16));
        User::LeaveIfError(lex.Val(h.iX0)); User::LeaveIfError(lex.Val(h.iY0));
        User::LeaveIfError(lex.Val(h.iX1)); User::LeaveIfError(lex.Val(h.iY1));
        iPauseHots.AppendL(h);
        }
    CleanupStack::PopAndDestroy(1);
    iOverlays.ReserveL(160); iOverlayNames.ReserveL(160);
    iHeld = -1;
    iMode = EModeTitle;
    // every visit draws its own codes
    srand((unsigned)time(0) ^ (unsigned)User::NTickCount());
    TRAP_IGNORE(iAudio->PlayMusicL(TPtrC8((const TUint8*)"title", 5), ETrue, 1500));
    iFade = 1.0f; iFadeDir = -1; iFadeSpeed = 1.0f / 1200; iFadeColour = Rgb(0, 0, 0);
    }

const RImage& CGame::Overlay(const TDesC8& aName)
    {
    for (TInt i = 0; i < iOverlayNames.Count(); i++) if (iOverlayNames[i] == aName) return iOverlays[i];
    if (iOverlays.Count() >= 160)
        {
        // a long session can touch more overlays than the cache holds: start again
        for (TInt i = 0; i < iOverlays.Count(); i++) iOverlays[i].Close();
        iOverlays.Reset(); iOverlayNames.Reset();
        }
    RImage img;
    TBuf8<96> p(KInspectDir); p.Append(aName); p.Append(".aif");
    TRAPD(err, img.LoadL(iFs, p, iPal));
    if (err != KErrNone) { img.Close(); }          // a missing overlay is cached as empty, not retried
    TBuf8<24> n; n.Copy(aName.Left(24));
    iOverlays.Append(img);
    iOverlayNames.Append(n);
    return iOverlays[iOverlays.Count() - 1];
    }

const RImage& CGame::ItemImage(const TDesC8& aItem)
    {
    for (TInt i = 0; i < iItemNames.Count(); i++) if (iItemNames[i] == aItem) return iItemImg[i];
    RImage img;
    TBuf8<96> p; p.Copy("assets/ui/item_"); p.Append(aItem); p.Append(".aif");
    TRAPD(err, img.LoadL(iFs, p, iPal));
    if (err != KErrNone) img.Close();
    TBuf8<16> n; n.Copy(aItem.Left(16));
    iItemImg.Append(img); iItemNames.Append(n);
    return iItemImg[iItemImg.Count() - 1];
    }

void CGame::Sfx(const TDesC8& aName, TReal32 aVol, TReal32 aPitch)
    {
    TRAP_IGNORE(iAudio->PlaySfxL(aName, aVol, aPitch));     // a missing sound must never stop the game
    }

void CGame::Sfx(const char* aName, TReal32 aVol, TReal32 aPitch)
    {
    TBuf8<32> n; n.Copy(aName);
    Sfx(n, aVol, aPitch);
    }

void CGame::LevelMusic(TDes8& aOut) const
    {
    aOut.Copy(iDream ? "dream" : "level");
    aOut.AppendNum(iLevelNo);
    }

// ------------------------------------------------------------------ MPuzzleEnv
TInt CGame::PocketIndex(const TDesC8& aItem) const
    {
    for (TInt i = 0; i < iPocketCount; i++) if (iPocket[i] == aItem) return i;
    return KErrNotFound;
    }

TBool CGame::EnvHeld(const TDesC8& aItem) const
    {
    _LIT8(KNone, "none");
    if (aItem == KNone) return iHeld < 0;
    return iHeld >= 0 && iPocket[iHeld] == aItem;
    }

TBool CGame::EnvHas(const TDesC8& aItem) const { return PocketIndex(aItem) >= 0; }

TBool CGame::EnvPseudo(const TDesC8& aName, TInt& aValue) const
    {
    _LIT8(KHotn, "hotn"); _LIT8(KNow, "now"); _LIT8(KBeat, "beat"); _LIT8(KFloorV, "floor"); _LIT8(KItems, "items");
    _LIT8(KFrame, "frame");
    if (aName == KHotn)
        {
        // trailing digits of the clicked hotspot: dial2 -> 2, b10 -> 10
        TInt i = iHot.Length();
        while (i > 0 && iHot[i - 1] >= '0' && iHot[i - 1] <= '9') i--;
        aValue = 0;
        for (TInt k = i; k < iHot.Length(); k++) aValue = aValue * 10 + (iHot[k] - '0');
        return ETrue;
        }
    if (aName == KNow) { aValue = iLevelMs / 1000; return ETrue; }
    if (aName == KBeat) { aValue = (TInt)((iTime / 650) % 6); return ETrue; }     // 0..3 notes, 4..5 rest
    if (aName == KFrame) { aValue = (TInt)((iTime / 110) % 3); return ETrue; }    // static/flicker
    if (aName == KFloorV) { aValue = iFloor; return ETrue; }
    if (aName == KItems) { aValue = iPocketCount; return ETrue; }
    return EFalse;
    }

// ------------------------------------------------------------------ the tin
void CGame::TakeItem(const TDesC8& aItem)
    {
    TInt k = PocketIndex(aItem);
    if (k < 0)
        {
        if (iPocketCount >= KPockets) return;
        k = iPocketCount++;
        iPocket[k].Copy(aItem.Left(16));
        }
    iHeld = k;
    }

void CGame::LoseItem(const TDesC8& aItem)
    {
    TInt k = PocketIndex(aItem);
    if (k < 0) return;
    for (TInt i = k; i + 1 < iPocketCount; i++) iPocket[i] = iPocket[i + 1];
    iPocketCount--;
    if (iHeld == k) iHeld = -1;
    else if (iHeld > k) iHeld--;
    }

void CGame::CycleHeld(TInt aDir)
    {
    if (iPocketCount == 0) { iHeld = -1; return; }
    // -1 (empty hand) is one stop on the ring
    TInt n = iPocketCount + 1;
    TInt cur = iHeld + 1;
    cur = (cur + aDir + n) % n;
    iHeld = cur - 1;
    Sfx("pocket", 0.35f, 1.0f + 0.05f * cur);
    }

void CGame::OpenTinL()
    {
    if (iMode == EModeInspect && iView == KTin) return;
    if (iMode == EModeInspect) iTinReturn.Copy(iView); else iTinReturn.Zero();
    iView.Copy(KTin);
    RefreshInspectL();
    iMode = EModeInspect;
    Sfx("tin_open", 0.6f);
    }

void CGame::ClickTinL(const TDesC8& aHot)
    {
    if (aHot.Length() < 2 || aHot[0] != 's') return;
    TInt k = aHot[1] - '0';
    if (k < 0 || k >= KPockets) return;
    if (k >= iPocketCount) { if (iHeld >= 0) { iHeld = -1; Sfx("pocket", 0.4f, 0.9f); } return; }
    TBuf8<16> item(iPocket[k]);
    if (iHeld == k)
        {
        if (!FireL(ERuleOpen, item)) { iHeld = -1; Sfx("pocket", 0.4f, 0.9f); }
        return;
        }
    if (iHeld >= 0)
        {
        TBuf8<16> held(iPocket[iHeld]);
        if (FireL(ERuleCombine, held, item)) return;
        }
    iHeld = k;
    Sfx("pocket", 0.45f, 1.05f);
    }

// ------------------------------------------------------------------ rules
TBool CGame::FireL(TInt aKind, const TDesC8& aA, const TDesC8& aB, TInt aMs)
    {
    if (!iPuzzle) return EFalse;
    const TPzRule* r = iPuzzle->Find(aKind, aA, aB, aMs);
    if (!r) return EFalse;
    RunActionsL(r->iAct);
    return ETrue;
    }

void CGame::RunActionsL(const TDesC8& aActions)
    {
    if (++iActionDepth > 4) { iActionDepth--; return; }      // a view's "enter" opening another view, etc.
    TInt s = 0;
    for (TInt i = 0; i <= aActions.Length(); i++)
        if (i == aActions.Length() || aActions[i] == ';')
            {
            TPtrC8 a = aActions.Mid(s, i - s);
            s = i + 1;
            // trim
            TInt x = 0, y = a.Length();
            while (x < y && a[x] <= ' ') x++;
            while (y > x && a[y - 1] <= ' ') y--;
            if (y > x) RunActionL(a.Mid(x, y - x));
            }
    ApplyGroups();
    iActionDepth--;
    }

void CGame::RunActionL(const TDesC8& aAction)
    {
    TBuf8<160> e;
    iPuzzle->Expand(aAction, e);
    TLex8 lex(e);
    TPtrC8 cmd = lex.NextToken();
    TPtrC8 a1 = lex.NextToken(), a2 = lex.NextToken(), a3 = lex.NextToken();
    TInt v1 = 0, v2 = 0, v3 = 0;
    ParseIntDes(a1, v1); ParseIntDes(a2, v2); ParseIntDes(a3, v3);
    _LIT8(KSet, "set"); _LIT8(KAdd, "add"); _LIT8(KRand, "rand"); _LIT8(KShuffle, "shuffle"); _LIT8(KMark, "mark");
    _LIT8(KTake, "take"); _LIT8(KLose, "lose"); _LIT8(KHold, "hold"); _LIT8(KSfxCmd, "sfx"); _LIT8(KMusicCmd, "music");
    _LIT8(KStopMusic, "stopmusic"); _LIT8(KViewCmd, "view"); _LIT8(KNote, "note"); _LIT8(KClose, "close");
    _LIT8(KCut, "cut"); _LIT8(KNext, "next"); _LIT8(KEnding, "ending"); _LIT8(KDreamCmd, "dream");
    _LIT8(KStairs, "stairs"); _LIT8(KFloorCmd, "floor"); _LIT8(KWhite, "white"); _LIT8(KPutAway, "putaway");
    if (cmd == KSet) { TInt v = 0; if (!ParseIntDes(a2, v)) v = iPuzzle->Var(a2); iPuzzle->SetVarL(a1, v); }
    else if (cmd == KAdd)
        {
        TInt v = iPuzzle->Var(a1) + v2;
        if (v3 > 0) v = ((v % v3) + v3) % v3;
        iPuzzle->SetVarL(a1, v);
        }
    else if (cmd == KRand)
        {
        TInt lo = v2, hi = v3;
        if (hi < lo) hi = lo;
        iPuzzle->SetVarL(a1, lo + (TInt)(((TUint32)rand()) % (TUint32)(hi - lo + 1)));
        }
    else if (cmd == KShuffle)
        {
        // a random permutation of 0..n-1 over the named variables
        TBuf8<20> names[8]; TInt n = 0;
        TLex8 l2(e); l2.NextToken();
        for (;;) { TPtrC8 t = l2.NextToken(); if (t.Length() == 0 || n >= 8) break; names[n++].Copy(t.Left(20)); }
        TInt perm[8];
        for (TInt i = 0; i < n; i++) perm[i] = i;
        for (TInt i = n - 1; i > 0; i--) { TInt j = rand() % (i + 1); TInt t = perm[i]; perm[i] = perm[j]; perm[j] = t; }
        for (TInt i = 0; i < n; i++) iPuzzle->SetVarL(names[i], perm[i]);
        }
    else if (cmd == KMark) iPuzzle->SetVarL(a1, iLevelMs / 1000);
    else if (cmd == KTake) { TakeItem(a1); Sfx("pickup", 0.8f); }
    else if (cmd == KLose) LoseItem(a1);
    else if (cmd == KHold) { TInt k = PocketIndex(a1); if (k >= 0) iHeld = k; }
    else if (cmd == KPutAway) iHeld = -1;
    else if (cmd == KSfxCmd)
        {
        TReal32 vol = 0.8f, pitch = 1.0f;
        if (a2.Length()) ParseRealDes(a2, vol);
        if (a3.Length()) ParseRealDes(a3, pitch);
        Sfx(a1, vol, pitch);
        }
    else if (cmd == KMusicCmd) { iCustomMusic = ETrue; TRAP_IGNORE(iAudio->PlayMusicL(a1, a2.Length() ? v2 != 0 : ETrue, 500)); }
    else if (cmd == KStopMusic) iAudio->StopMusic(a1.Length() ? v1 : 1500);
    else if (cmd == KViewCmd || cmd == KNote)
        {
        TBuf8<24> v;
        if (cmd == KNote) { v.Copy("note"); v.Append(a1); } else v.Copy(a1);
        TRAPD(err, OpenInspectL(v));
        if (err != KErrNone) Sfx("click", 0.4f, 0.6f);
        }
    else if (cmd == KClose) { if (iMode == EModeInspect) CloseInspect(); }
    else if (cmd == KCut)
        {
        if (iMode == EModeInspect) CloseInspect();
        PlayCutsceneL(a1, EPendAfterCut);
        }
    else if (cmd == KNext)
        {
        TBool white = a1.Length() == 0 || a1 == KWhite;
        BeginFade(white ? Rgb(255, 255, 255) : Rgb(0, 0, 0), a2.Length() ? v2 : 2400, EPendNextLevel);
        }
    else if (cmd == KEnding)
        {
        iPendingName.Copy(a1.Left(24));
        BeginFade(Rgb(0, 0, 0), a2.Length() ? v2 : 2500, EPendEnding);
        iAudio->StopMusic(2400);
        }
    else if (cmd == KDreamCmd)
        {
        if ((v1 != 0) != iDream)
            {
            BeginFade(v1 ? Rgb(8, 6, 40) : Rgb(250, 248, 240), 1100, EPendDream, v1);
            Sfx(v1 ? "fall_asleep" : "wake_gasp", 0.8f);
            }
        }
    else if (cmd == KStairs || cmd == KFloorCmd)
        {
        TInt to = (cmd == KStairs) ? (iCurObj ? iCurObj->iTo : -1) : v1;
        if (to >= 0 && to < iLevel->iFloors)
            {
            if (iMode == EModeInspect) CloseInspect();
            Sfx("stairs", 0.8f);
            BeginFade(Rgb(0, 0, 0), 450, EPendFloor, to);
            }
        }
    }

TBool CGame::WalkActive(const TClickable& aObj) const
    {
    if (iPuzzle && iPuzzle->ObjectInactive(aObj.iId)) return EFalse;
    if (aObj.iTo >= 0) return ETrue;
    if (!iPuzzle) return EFalse;
    if (iPuzzle->Find(ERuleWalk, aObj.iId, KNullDesC8)) return ETrue;
    return iPuzzle->FindView(aObj.iId) >= 0;
    }

// ------------------------------------------------------------------ flow
void CGame::BeginFade(TUint32 aColour, TInt aMs, TPending aPending, TInt aArg)
    {
    iFadeColour = aColour; iFadeDir = 1; iFadeSpeed = 1.0f / Max(aMs, 1);
    iPending = aPending; iPendingArg = aArg;
    }

void CGame::KeepGlobals()
    {
    if (!iPuzzle) return;
    for (TInt i = 0; i < iPuzzle->VarCount(); i++)
        {
        const TPzVar& v = iPuzzle->VarAt(i);
        if (v.iName.Length() < 2 || v.iName[0] != 'g' || v.iName[1] != '_') continue;
        TInt k = 0;
        while (k < iGlobalCount && iGlobal[k].iName != v.iName) k++;
        if (k == iGlobalCount) { if (iGlobalCount >= KMaxGlobals) continue; iGlobalCount++; }
        iGlobal[k] = v;
        }
    }

void CGame::StartLevelL(TInt aLevel, TBool aFromSave)
    {
    KeepGlobals();
    delete iInspect; iInspect = 0;
    delete iLevel; iLevel = 0;
    delete iPuzzle; iPuzzle = 0;
    iLevel = CLevel::NewL(iFs, aLevel, iPal);
    TBuf8<40> pz; pz.Copy("assets/levels/level"); pz.AppendNum(aLevel); pz.Append(".pzl");
    iPuzzle = CPuzzle::NewL(iFs, pz, *this);
    iLevelNo = aLevel;
    for (TInt i = 0; i < iGlobalCount; i++) iPuzzle->SetVarL(iGlobal[i].iName, iGlobal[i].iValue);
    if (!aFromSave)
        {
        iPocketCount = 0; iHeld = -1;          // you wake with an empty tin
        iDream = EFalse; iLevelMs = 0;
        iFloor = iLevel->iStartFloor;
        const TFloorData& f = iLevel->iFloor[iFloor];
        iPos = TVec3(f.iSpawnX, KEye, f.iSpawnZ);
        iYaw = f.iSpawnYaw * KPi / 180.0f; iPitch = 0;
        for (TInt i = 0; i < iPuzzle->RuleCount(); i++)
            {
            const TPzRule& r = iPuzzle->RuleAt(i);
            if (r.iKind == ERuleStart && iPuzzle->Eval(r.iCond)) RunActionsL(r.iAct);
            }
        }
    if (iFloor < 0 || iFloor >= iLevel->iFloors) iFloor = iLevel->iStartFloor;
    ApplyGroups();
    ApplyDream();
    iPos = iLevel->FindFreeSpot(iFloor, iPos, KRadius + 0.02f);
    iPos.iY = KEye;
    iEyes = 0; iEyesClosedMs = 0; iEyesFired = EFalse;
    iWalkTo = EFalse; iLookDrag = EFalse;
    TBuf8<16> amb; amb.Copy("amb"); amb.AppendNum(aLevel);
    TRAP_IGNORE(iAudio->SetAmbienceL(amb, 0.22f));
    if (!aFromSave)
        {
        TBuf8<16> cut; cut.Copy("wake"); cut.AppendNum(aLevel);
        PlayCutsceneL(cut, EPendAfterCut);
        }
    else EnterWalkL();
    }

void CGame::ApplyGroups()
    {
    if (!iLevel || !iPuzzle) return;
    for (TInt i = 0; i < iPuzzle->GroupCount(); i++)
        {
        const TPzGroup& g = iPuzzle->GroupAt(i);
        iLevel->SetGroupVisible(g.iName, iPuzzle->Eval(g.iCond));
        }
    }

void CGame::ApplyDream()
    {
    if (!iLevel || !iPuzzle) return;
    iPuzzle->SetVarL(TPtrC8((const TUint8*)"dream", 5), iDream ? 1 : 0);
    iLevel->SetDream(iDream);
    if (iDream)
        {
        const TInt* t = iPuzzle->iDreamTint;
        iRaster->SetTint(t[0] / 100.0f, t[1] / 100.0f, t[2] / 100.0f);
        }
    else iRaster->SetTint(1, 1, 1);
    ApplyGroups();
    }

void CGame::PlayCutsceneL(const TDesC8& aName, TPending aAfter)
    {
    delete iCut; iCut = 0;
    TRAPD(err, iCut = CCutscene::NewL(iFs, aName, iPal));
    iCutAfter = aAfter;
    if (err != KErrNone) { iPending = aAfter; DoPendingL(); return; }   // missing film: skip it
    iMode = EModeCutscene;
    iCutStart = iTime;
    _LIT8(KDash, "-");
    if (iCut->iMusic.Length() && iCut->iMusic != KDash) TRAP_IGNORE(iAudio->PlayMusicL(iCut->iMusic, EFalse, 600));
    if (iCut->iSfx.Length() && iCut->iSfx != KDash) TRAP_IGNORE(iAudio->PlaySfxL(iCut->iSfx, 0.9f));
    iFade = 1.0f; iFadeDir = -1; iFadeSpeed = 1.0f / 700; iFadeColour = Rgb(0, 0, 0);
    }

void CGame::EnterWalkL()
    {
    iMode = EModeWalk;
    iCustomMusic = EFalse;
    TBuf8<16> m; LevelMusic(m);
    TRAP_IGNORE(iAudio->PlayMusicL(m, ETrue, 2500));
    }

void CGame::DoPendingL()
    {
    TPending p = iPending;
    iPending = EPendNone;
    switch (p)
        {
        case EPendFloor: ChangeFloorL(iPendingArg); break;
        case EPendNextLevel:
            if (iLevelNo >= 4) { PlayCutsceneL(TPtrC8((const TUint8*)"ending", 6), EPendTitle); }
            else StartLevelL(iLevelNo + 1, EFalse);
            break;
        case EPendEnding:
            delete iInspect; iInspect = 0;
            PlayCutsceneL(iPendingName, EPendTitle);
            break;
        case EPendDream:
            {
            if (iMode == EModeInspect) CloseInspect();
            iDream = iPendingArg != 0;
            ApplyDream();
            iEyes = 0; iEyesClosedMs = 0;
            if (!iCustomMusic || !iAudio->MusicPlaying())       // a song you started keeps playing into the dream
                {
                TBuf8<16> m; LevelMusic(m);
                TRAP_IGNORE(iAudio->PlayMusicL(m, ETrue, 1800));
                }
            iFadeSpeed = 1.0f / 1600;
            break;
            }
        case EPendStartGame: iGlobalCount = 0; StartLevelL(1, EFalse); break;
        case EPendLoadGame:
            if (!LoadL()) { iGlobalCount = 0; StartLevelL(1, EFalse); }
            break;
        case EPendAfterCut:
            delete iCut; iCut = 0;
            if (iCutAfter == EPendAfterCut) EnterWalkL();
            else { iPending = iCutAfter; iCutAfter = EPendNone; DoPendingL(); }
            break;
        case EPendTitle:
            delete iCut; iCut = 0;
            delete iInspect; iInspect = 0;
            delete iLevel; iLevel = 0;
            delete iPuzzle; iPuzzle = 0;
            iGlobalCount = 0; iPocketCount = 0; iHeld = -1; iDream = EFalse;
            iRaster->SetTint(1, 1, 1);
            iFs.Delete(KSaveFile);
            iMode = EModeTitle;
            TRAP_IGNORE(iAudio->SetAmbienceL(TPtrC8(), 0));
            TRAP_IGNORE(iAudio->PlayMusicL(TPtrC8((const TUint8*)"title", 5), ETrue, 1500));
            break;
        case EPendExitInspect: CloseInspect(); break;
        default: break;
        }
    }

void CGame::ChangeFloorL(TInt aFloor)
    {
    TInt from = iFloor;
    iFloor = aFloor;
    const TFloorData& f = iLevel->iFloor[aFloor];
    TVec3 spawn(f.iSpawnX, KEye, f.iSpawnZ);
    iPos = spawn;
    iYaw = f.iSpawnYaw * KPi / 180.0f;
    // arrive beside the stair that leads back to where we came from
    for (TInt i = 0; i < f.iObjs.Count(); i++)
        {
        const TClickable& o = f.iObjs[i];
        if (o.iTo != from) continue;
        TVec3 c((o.iMin.iX + o.iMax.iX) * 0.5f, KEye, (o.iMin.iZ + o.iMax.iZ) * 0.5f);
        TVec3 d = spawn - c; d.iY = 0;
        TReal32 len = d.Length();
        if (len > 0.01f) d = d * (1.0f / len); else d = TVec3(0, 0, -1);
        TReal32 ext = Max(o.iMax.iX - o.iMin.iX, o.iMax.iZ - o.iMin.iZ) * 0.5f + 0.45f;
        TVec3 p = c + d * Min(ext, len);
        iPos = iLevel->FindFreeSpot(aFloor, p, KRadius + 0.02f);
        iYaw = atan2f(d.iX, d.iZ);
        break;
        }
    if (!iLevel->IsFree(aFloor, iPos.iX, iPos.iZ, KRadius)) iPos = iLevel->FindFreeSpot(aFloor, iPos, KRadius + 0.02f);
    iPos.iY = KEye;
    iWalkTo = EFalse;
    }

// ------------------------------------------------------------------ save / load
// AITHSAVE1: a header line, then the tin, then every variable by name.
void CGame::SaveL()
    {
    if (!iPuzzle) User::Leave(KErrNotSupported);
    RFile f;
    User::LeaveIfError(f.Replace(iFs, KSaveFile, EFileWrite));
    CleanupClosePushL(f);
    TBuf8<512> d;
    d.Copy("AITHSAVE1 ");
    d.AppendNum(iLevelNo); d.Append(' ');
    d.AppendNum(iFloor); d.Append(' ');
    d.AppendNum((TInt)(iPos.iX * 1000)); d.Append(' ');
    d.AppendNum((TInt)(iPos.iZ * 1000)); d.Append(' ');
    d.AppendNum((TInt)(iYaw * 1000)); d.Append(' ');
    d.AppendNum(iDream ? 1 : 0); d.Append(' ');
    d.AppendNum(iLevelMs); d.Append(' ');
    d.AppendNum(iHeld); d.Append('\n');
    d.Append("tin "); d.AppendNum(iPocketCount);
    for (TInt i = 0; i < iPocketCount; i++) { d.Append(' '); d.Append(iPocket[i]); }
    d.Append('\n');
    User::LeaveIfError(f.Write(d));
    d.Copy("vars "); d.AppendNum(iPuzzle->VarCount()); d.Append('\n');
    User::LeaveIfError(f.Write(d));
    for (TInt i = 0; i < iPuzzle->VarCount(); i++)
        {
        const TPzVar& v = iPuzzle->VarAt(i);
        d.Copy(v.iName); d.Append(' '); d.AppendNum(v.iValue); d.Append('\n');
        User::LeaveIfError(f.Write(d));
        }
    CleanupStack::PopAndDestroy(1);
    }

TBool CGame::LoadL()
    {
    if (!iFs.IsValid(KSaveFile)) return EFalse;
    HBufC8* buf = RFile::ReadAllLC(iFs, KSaveFile);
    TLex8 lex(*buf);
    _LIT8(KMagic, "AITHSAVE1");
    if (lex.NextToken() != KMagic) { CleanupStack::PopAndDestroy(1); return EFalse; }
    TInt lv = 1, fl = 0, x = 0, z = 0, yaw = 0, dream = 0, ms = 0, held = -1;
    User::LeaveIfError(lex.Val(lv)); User::LeaveIfError(lex.Val(fl));
    User::LeaveIfError(lex.Val(x)); User::LeaveIfError(lex.Val(z)); User::LeaveIfError(lex.Val(yaw));
    User::LeaveIfError(lex.Val(dream)); User::LeaveIfError(lex.Val(ms)); User::LeaveIfError(lex.Val(held));
    if (lv < 1 || lv > 4) { CleanupStack::PopAndDestroy(1); return EFalse; }
    lex.NextToken();                                        // "tin"
    TInt n = 0; User::LeaveIfError(lex.Val(n));
    iPocketCount = 0;
    for (TInt i = 0; i < n && i < KPockets; i++) { iPocket[i].Copy(lex.NextToken().Left(16)); iPocketCount++; }
    iHeld = (held >= -1 && held < iPocketCount) ? held : -1;
    iFloor = fl; iPos = TVec3(x / 1000.0f, KEye, z / 1000.0f); iYaw = yaw / 1000.0f; iPitch = 0;
    iDream = dream != 0; iLevelMs = ms;
    iGlobalCount = 0;
    StartLevelL(lv, ETrue);
    lex.NextToken();                                        // "vars"
    TInt nv = 0; User::LeaveIfError(lex.Val(nv));
    for (TInt i = 0; i < nv; i++)
        {
        TPtrC8 name = lex.NextToken(); TInt v = 0;
        if (name.Length() == 0 || lex.Val(v) != KErrNone) break;
        iPuzzle->SetVarL(name, v);
        }
    CleanupStack::PopAndDestroy(1);
    KeepGlobals();
    ApplyDream();
    return ETrue;
    }

// ------------------------------------------------------------------ inspect
void CGame::OpenInspectL(const TDesC8& aView)
    {
    TBuf8<16> old(iView);
    TGameMode oldMode = iMode;
    iView.Copy(aView.Left(16));
    TRAPD(err, RefreshInspectL());
    if (err != KErrNone) { iView.Copy(old); iMode = oldMode; User::Leave(err); }
    iMode = EModeInspect;
    iTinReturn.Zero();
    Sfx("look", 0.35f);
    FireL(ERuleEnter, iView);
    }

void CGame::RefreshInspectL()
    {
    TBuf8<40> bg;
    if (iView == KTin) bg.Copy("ui_tin");
    else
        {
        TInt v = iPuzzle ? iPuzzle->FindView(iView) : KErrNotFound;
        if (v < 0 || !iPuzzle->Background(v, bg)) User::Leave(KErrNotFound);
        }
    // the house asleep: a dream-lit render of the same close-up, when one exists
    TBuf8<40> colour(bg);
    if (iDream)
        {
        TBuf8<96> p(KInspectDir); p.Append(bg); p.Append("_d.aif");
        if (iFs.IsValid(p)) colour.Append("_d");
        }
    if (iInspect && iInspect->iName == bg && iInspect->iColour == colour) return;
    CInspectView* v = CInspectView::NewL(iFs, bg, colour, iPal);
    delete iInspect;
    iInspect = v;
    }

void CGame::CloseInspect()
    {
    if (iView == KTin && iTinReturn.Length())
        {
        // back to the close-up we looked away from, now with something in hand
        TBuf8<16> back(iTinReturn);
        iTinReturn.Zero();
        iView.Copy(back);
        TRAPD(err, RefreshInspectL());
        if (err == KErrNone) { Sfx("tin_close", 0.5f); return; }
        }
    delete iInspect; iInspect = 0;
    iMode = EModeWalk;
    iView.Zero();
    }

void CGame::InspectParallax(TReal32& aOx, TReal32& aOy) const
    {
    TReal32 t = iTime / 1000.0f;
    aOx = -(iMouseX - KScreenW / 2) / (TReal32)(KScreenW / 2) * 7.0f + sinf(t * 0.61f) * 1.3f;
    aOy = -(iMouseY - KScreenH / 2) / (TReal32)(KScreenH / 2) * 4.0f + sinf(t * 0.37f + 1.0f) * 0.9f;
    }

void CGame::ClickInspectL(const TDesC8& aHot)
    {
    iHot.Copy(aHot.Left(16));
    if (iView == KTin) ClickTinL(aHot);
    else if (!FireL(ERuleOn, iView, aHot)) Sfx("touch", 0.35f, 0.9f + (aHot.Length() % 5) * 0.04f);
    if (iMode == EModeInspect) RefreshInspectL();
    }

// ------------------------------------------------------------------ walking
TBool CGame::HoldingTorch() const { return EnvHeld(KTorch); }

TBool CGame::InDarkNow() const
    {
    return iPuzzle && iMode == EModeWalk && iPuzzle->InDark(iFloor, iPos.iX, iPos.iZ);
    }

void CGame::ClickWalkL(TInt aX, TInt aY)
    {
    if (InDarkNow())
        {
        // in an unlit room only what the beam is on can be found (the beam follows the pointer)
        if (!HoldingTorch()) { Sfx("fumble", 0.5f); return; }
        }
    TCamera cam; cam.Set(iPos, iYaw, iPitch);
    iRaster->SetCamera(cam);
    TVec3 dir;
    iRaster->ScreenRay(aX, aY, dir);
    TReal32 tObj = 1e9f, tGeo = 1e9f;
    TVec3 n;
    const TClickable* o = iLevel->Pick(iFloor, iPos, dir, tObj);
    TBool geo = iLevel->RayGeometry(iFloor, iPos, dir, tGeo, n);
    if (o && (!geo || tObj <= tGeo + 0.3f) && WalkActive(*o))
        {
        iWalkTo = EFalse;
        iCurObj = o;
        TBuf8<24> id(o->iId);
        if (FireL(ERuleWalk, id)) { iCurObj = 0; return; }
        iCurObj = 0;
        if (o->iTo >= 0)
            {
            Sfx("stairs", 0.8f);
            BeginFade(Rgb(0, 0, 0), 450, EPendFloor, o->iTo);
            return;
            }
        TRAPD(err, OpenInspectL(id));
        if (err != KErrNone) Sfx("click", 0.5f);
        return;
        }
    // click on the floor: walk there (point-and-click movement)
    if (geo && n.iY > 0.7f && tGeo < 9.0f)
        {
        TVec3 p = iPos + dir * tGeo;
        if (p.iY < 0.2f) { iWalkTo = ETrue; iWalkTarget = TVec3(p.iX, KEye, p.iZ); }
        }
    }

void CGame::UpdateWalkL(TReal32 aDt)
    {
    TReal32 speed = iPlatform.KeyDown(EKeyShift) ? 0.8f : 1.65f;
    TReal32 fwd = 0, side = 0;
    if (iPlatform.KeyDown(EKeyV) || iPlatform.KeyDown(EKeyUp)) fwd += 1;
    if (iPlatform.KeyDown(EKeyC) || iPlatform.KeyDown(EKeyDown)) fwd -= 1;
    if (iPlatform.KeyDown(EKeyS)) side -= 1;
    if (iPlatform.KeyDown(EKeyD)) side += 1;
    if (iPlatform.KeyDown(EKeyQ) || iPlatform.KeyDown(EKeyLeft)) iYaw -= 1.9f * aDt;
    if (iPlatform.KeyDown(EKeyE) || iPlatform.KeyDown(EKeyRight)) iYaw += 1.9f * aDt;
    if (iPlatform.KeyDown(EKeyR)) iPitch += 1.1f * aDt;
    if (iPlatform.KeyDown(EKeyF)) iPitch -= 1.1f * aDt;
    iPitch = Clamp(iPitch, -1.0f, 0.6f);
    TVec3 f(sinf(iYaw), 0, cosf(iYaw)), r(cosf(iYaw), 0, -sinf(iYaw));
    TVec3 move = f * fwd + r * side;
    if (fwd != 0 || side != 0) iWalkTo = EFalse;
    if (iWalkTo)
        {
        TVec3 d = iWalkTarget - iPos; d.iY = 0;
        TReal32 len = d.Length();
        if (len < 0.12f) iWalkTo = EFalse;
        else
            {
            move = d * (1.0f / len);
            TReal32 want = atan2f(d.iX, d.iZ), diff = want - iYaw;
            while (diff > KPi) diff -= 2 * KPi;
            while (diff < -KPi) diff += 2 * KPi;
            iYaw += diff * Min(1.0f, aDt * 2.5f);
            }
        }
    TReal32 ml = move.Length();
    if (ml > 0.01f)
        {
        move = move * (speed * aDt / Max(ml, 1.0f));
        TVec3 np = iLevel->Move(iFloor, iPos, move, KRadius);
        TReal32 moved = (np - iPos).Length();
        if (iWalkTo && moved < move.Length() * 0.2f) iWalkTo = EFalse;   // blocked
        iPos = np; iPos.iY = KEye;
        iBob += moved * 7.5f;
        iStepAcc += moved;
        if (iStepAcc > 0.62f)
            {
            iStepAcc = 0;
            TReal32 pitch = 0.92f + (iTime % 7) * 0.025f;
            Sfx((iLevelNo == 2 || iLevelNo == 4) ? "step_carpet" : "step_tile", 0.55f, iDream ? pitch * 0.8f : pitch);
            }
        }
    }

void CGame::DrawHeld(TInt aX, TInt aY, TInt aSize)
    {
    if (iHeld < 0) return;
    const RImage& img = ItemImage(iPocket[iHeld]);
    if (img.iPix) iRaster->BlitScaled(img, aX, aY, aSize, aSize);
    }

void CGame::DrawWalk()
    {
    TUint32 fog = iLevel->iFog;
    TReal32 fn = iLevel->iFogNear, ff = iLevel->iFogFar;
    if (iDream && iPuzzle && iPuzzle->HasDreamFog())
        {
        fog = Rgb(iPuzzle->iDreamFog[0], iPuzzle->iDreamFog[1], iPuzzle->iDreamFog[2]);
        fn = iPuzzle->iDreamNear; ff = iPuzzle->iDreamFar;
        }
    iRaster->BeginFrame(fog);
    iRaster->SetFog(fog, fn, ff);
    iRaster->SetGlobalLight(1.0f + 0.03f * sinf(iTime * 0.0011f) + (iLevelNo == 4 ? 0.04f * sinf(iTime * 0.0047f) : 0));
    TVec3 eye = iPos;
    eye.iY += sinf(iBob) * 0.018f + (iDream ? sinf(iTime * 0.0009f) * 0.025f : 0);
    TCamera cam; cam.Set(eye, iYaw, iPitch);
    iRaster->SetCamera(cam);
    iLevel->Draw(*iRaster, iFloor, iTime);
    if (InDarkNow()) iRaster->Torch(HoldingTorch(), iMouseX, iMouseY, iTime);
    if (iDream) iRaster->Ripple(iTime, 1.4f);
    // the object in your hand is in the world, held low and to the right
    TInt by = (TInt)(sinf(iBob * 0.5f) * 2.0f);
    DrawHeld(214, 150 + by, 96);
    }

void CGame::DrawInspectL()
    {
    TReal32 ox, oy;
    InspectParallax(ox, oy);
    iInspect->Draw(*iRaster, ox, oy);
    if (iView == KTin)
        {
        // the tin: everything you are carrying, in its compartments; the held thing is in your hand
        for (TInt k = 0; k < iPocketCount; k++)
            {
            if (k == iHeld) continue;
            TBuf8<4> hot; hot.Append('s'); hot.AppendNum(k);
            iInspect->DrawOverlay(*iRaster, hot, ItemImage(iPocket[k]), ox, oy);
            }
        TInt m = iPuzzle ? iPuzzle->Var(TPtrC8((const TUint8*)"g_marbles", 9)) : 0;
        if (m > 0)
            {
            TBuf8<24> n; n.Copy("ov_marbles_"); n.AppendNum(Min(m, 4));
            iInspect->DrawOverlay(*iRaster, TPtrC8((const TUint8*)"_marbles", 8), Overlay(n), ox, oy);
            }
        }
    else if (iPuzzle)
        {
        TInt v = iPuzzle->FindView(iView);
        for (TInt i = 0; i < iPuzzle->LayerCount(); i++)
            {
            const TPzLayer& l = iPuzzle->LayerAt(i);
            if (l.iView != v || l.iHot.Length() == 0) continue;
            if (!iPuzzle->Eval(l.iCond)) continue;
            TBuf8<48> n;
            iPuzzle->Expand(l.iTemplate, n);
            iInspect->DrawOverlay(*iRaster, l.iHot, Overlay(n), ox, oy);
            }
        }
    if (iDream) iRaster->Ripple(iTime, 0.7f);
    DrawHeld(236, 172, 80);
    }

// blit an NES-scale sprite onto the hi-res title frame at integer scale;
// aBlend 0..256 mixes with what is underneath (256 = opaque)
static void TitleBlit(TUint32* aFb, const RImage& aImg, TInt aX, TInt aY, TInt aScale, TInt aBlend)
    {
    for (TInt y = 0; y < aImg.iH * aScale; y++)
        {
        TInt fy = aY + y;
        if (fy < 0 || fy >= KTitleH) continue;
        for (TInt x = 0; x < aImg.iW * aScale; x++)
            {
            TInt fx = aX + x;
            if (fx < 0 || fx >= KTitleW) continue;
            TUint32 c = aImg.iPix[(y / aScale) * aImg.iW + x / aScale];
            if (!IsOpaque(c)) continue;
            TUint32& d = aFb[fy * KTitleW + fx];
            if (aBlend >= 256) { d = c; continue; }
            d = Rgb(RedOf(d) + (((RedOf(c) - RedOf(d)) * aBlend) >> 8), GreenOf(d) + (((GreenOf(c) - GreenOf(d)) * aBlend) >> 8),
                    BlueOf(d) + (((BlueOf(c) - BlueOf(d)) * aBlend) >> 8));
            }
        }
    }

// a slow column of bubbles: x, size index, rise speed (px/s), phase (px)
static const TInt KBubbles[12][4] = {
    { 140, 0, 22, 0 }, { 230, 2, 35, 130 }, { 300, 1, 27, 260 }, { 365, 2, 40, 60 }, { 610, 1, 25, 200 }, { 660, 2, 38, 330 },
    { 735, 0, 20, 90 }, { 815, 1, 30, 280 }, { 880, 2, 33, 170 }, { 95, 2, 42, 300 }, { 520, 2, 31, 350 }, { 430, 1, 24, 120 } };

void CGame::DrawTitle()
    {
    TUint32* fb = iTitleFb.iPix;
    TInt ox = (KTitleW - iTitle.iW) / 2, oy = (KTitleH - iTitle.iH) / 2;
    if (iTitle.iW < KTitleW || iTitle.iH < KTitleH)
        {
        TUint32 blue = iTitle.iPix[4 * iTitle.iW + 4];
        for (TInt i = 0; i < KTitleW * KTitleH; i++) fb[i] = blue;
        }
    for (TInt y = 0; y < iTitle.iH; y++)
        for (TInt x = 0; x < iTitle.iW; x++) fb[(y + oy) * KTitleW + x + ox] = iTitle.iPix[y * iTitle.iW + x];
    for (TInt i = 0; i < 12; i++)
        {
        const RImage& b = iBubble[KBubbles[i][1]];
        if (!b.iPix) continue;
        TInt travel = 380;
        TInt p = (TInt)((iTime / 1000.0f) * KBubbles[i][2] + KBubbles[i][3]) % travel;
        TInt y = 560 - p;
        TInt x = KBubbles[i][0] + (TInt)(sinf(iTime * 0.0011f + i * 1.7f) * 10.0f);
        TInt alpha = Clamp((y - 180) * 3, 0, 150);
        if (p < 30) alpha = alpha * p / 30;
        TitleBlit(fb, b, x, y, 3, alpha);
        }
    const RImage& ic = iHoverIcon ? iIconLit : iIcon;
    TInt s = 4, w = ic.iW * s, h = ic.iH * s;
    TInt bob = (TInt)(sinf(iTime * 0.0017f) * 3.0f);
    TInt x0 = (KTitleW - w) / 2, y0 = (KTitleH - h) / 2 + 40 + bob;
    TInt refTop = 540 + bob / 2;
    for (TInt r = 0; r < (h * 7) / 10; r += 2)
        {
        TInt fy = refTop + r;
        if (fy >= KTitleH) break;
        TInt srcRow = (h - 1 - (r * 10) / 7) / s;
        TInt shift = (TInt)(sinf(r * 0.22f + iTime * 0.0035f) * (2.0f + r * 0.03f));
        for (TInt x = 0; x < w; x++)
            {
            TUint32 c = ic.iPix[srcRow * ic.iW + x / s];
            if (!IsOpaque(c)) continue;
            TInt fx = x0 + x + shift;
            if (fx < 0 || fx >= KTitleW) continue;
            TUint32& d = fb[fy * KTitleW + fx];
            d = Rgb((RedOf(d) + RedOf(c)) >> 1, (GreenOf(d) + GreenOf(c)) >> 1, (BlueOf(d) * 3 + BlueOf(c)) >> 2);
            }
        }
    TitleBlit(fb, ic, x0, y0, s, 256);
    if (iCloud.iPix) TitleBlit(fb, iCloud, (KTitleW - iCloud.iW * 4) / 2, y0 + h - 34, 4, 256);
    }

void CGame::DrawPause()
    {
    iRaster->Darken(0.55f, Rgb(6, 4, 30));
    const RImage& p = iSavedFlash ? iPauseSaved : iPause;
    iRaster->Blit(p, (KScreenW - p.iW) / 2, (KScreenH - p.iH) / 2);
    }

void CGame::ClickTitleL(TInt aX, TInt aY)
    {
    UNUSED(aX); UNUSED(aY);
    if (!iHoverIcon) return;
    Sfx("title_click", 0.9f);
    TBool hasSave = iFs.IsValid(KSaveFile);
    BeginFade(Rgb(0, 0, 0), 1400, hasSave ? EPendLoadGame : EPendStartGame);
    iAudio->StopMusic(1300);
    }

void CGame::ClickPauseL(TInt aX, TInt aY)
    {
    TInt px = (KScreenW - iPause.iW) / 2, py = (KScreenH - iPause.iH) / 2;
    for (TInt i = 0; i < iPauseHots.Count(); i++)
        {
        const THot& h = iPauseHots[i];
        if (aX - px < h.iX0 || aX - px > h.iX1 || aY - py < h.iY0 || aY - py > h.iY1) continue;
        _LIT8(KSave, "save"); _LIT8(KQuit, "quit");
        if (h.iName == KSave)
            {
            TRAPD(err, SaveL());
            Sfx(err == KErrNone ? "saved" : "beep_bad", 0.8f);
            iSavedFlash = (err == KErrNone);
            }
        else if (h.iName == KQuit) iQuit = ETrue;
        }
    }

void CGame::EyesClosedL(TInt aMs)
    {
    if (iEyesFired || !iPuzzle) return;
    TBuf8<16> where;
    if (iMode == EModeInspect) where.Copy(iView);
    else if (iMode == EModeWalk) where.Copy(KWalkView);
    else return;
    if (FireL(ERuleEyes, where, KNullDesC8, aMs))
        {
        iEyesFired = ETrue;
        if (iMode == EModeInspect) RefreshInspectL();
        }
    }

void CGame::UpdateCursor()
    {
    TCursorShape c = ECursorArrow;
    if (iPaused)
        {
        TInt px = (KScreenW - iPause.iW) / 2, py = (KScreenH - iPause.iH) / 2;
        for (TInt i = 0; i < iPauseHots.Count(); i++)
            {
            const THot& h = iPauseHots[i];
            if (iMouseX - px >= h.iX0 && iMouseX - px <= h.iX1 && iMouseY - py >= h.iY0 && iMouseY - py <= h.iY1) c = ECursorHand;
            }
        }
    else if (iMode == EModeTitle) c = iHoverIcon ? ECursorHand : ECursorArrow;
    else if (iMode == EModeCutscene) c = ECursorHidden;
    else if (iMode == EModeInspect && iInspect)
        {
        TReal32 ox, oy; InspectParallax(ox, oy);
        if (iInspect->HitTest(iMouseX, iMouseY, ox, oy)) c = ECursorHand;
        }
    else if (iMode == EModeWalk && iLevel)
        {
        if (iLookDrag) c = ECursorLook;
        else if (!InDarkNow() || HoldingTorch())
            {
            TCamera cam; cam.Set(iPos, iYaw, iPitch);
            iRaster->SetCamera(cam);
            TVec3 dir; iRaster->ScreenRay(iMouseX, iMouseY, dir);
            TReal32 t;
            const TClickable* o = iLevel->Pick(iFloor, iPos, dir, t);
            if (o && WalkActive(*o))
                {
                TReal32 tg; TVec3 n;
                if (!iLevel->RayGeometry(iFloor, iPos, dir, tg, n) || t <= tg + 0.3f) c = ECursorHand;
                }
            }
        }
    iPlatform.SetCursor(c);
    }

// ------------------------------------------------------------------ input
void CGame::HandleKey(TAithKey aKey, TBool aDown)
    {
    if (!aDown) return;
    if (aKey == EKeyF11) { iPlatform.ToggleFullscreen(); return; }
    if (aKey == EKeyTab && iMode != EModeTitle && iMode != EModeCutscene)
        {
        iPaused = !iPaused; iSavedFlash = EFalse;
        Sfx(iPaused ? "pause_in" : "pause_out", 0.6f);
        return;
        }
    if (iPaused) { if (aKey == EKeyEscape) iPaused = EFalse; return; }
    if (iFadeDir > 0) return;
    if ((iMode == EModeWalk || iMode == EModeInspect) && aKey == EKeyX)
        {
        if (iMode == EModeInspect && iView == KTin) CloseInspect();
        else TRAP_IGNORE(OpenTinL());
        return;
        }
    if ((iMode == EModeWalk || iMode == EModeInspect) && aKey == EKeyZ) { CycleHeld(1); return; }
    if (iMode == EModeInspect && (aKey == EKeyBackspace || aKey == EKeyEscape)) { CloseInspect(); Sfx("look", 0.25f, 0.8f); }
    if (iMode == EModeCutscene && (aKey == EKeyEnter || aKey == EKeyEscape) && iTime - iCutStart > 1500)
        { iPending = EPendAfterCut; TRAP_IGNORE(DoPendingL()); }
    }

void CGame::HandlePointer(TInt aX, TInt aY)
    {
    if (iMode == EModeWalk && iLookDrag && !iPaused)
        {
        iYaw += (aX - iDragX) * 0.012f;
        iPitch = Clamp(iPitch - (aY - iDragY) * 0.010f, -1.0f, 0.6f);
        iDragX = aX; iDragY = aY;
        }
    if (iMode == EModeTitle)
        {
        TInt w = iIcon.iW * 4, h = iIcon.iH * 4;
        TInt x0 = (KTitleW - w) / 2, y0 = (KTitleH - h) / 2 + 40;
        iHoverIcon = aX >= x0 && aX < x0 + w && aY >= y0 && aY < y0 + h;
        }
    iMouseX = aX; iMouseY = aY;
    }

void CGame::HandleButton(TInt aButton, TBool aDown, TInt aX, TInt aY)
    {
    HandlePointer(aX, aY);
    if (iFadeDir > 0) return;                          // ignore clicks during transitions
    if (aButton == 3 || aButton == 4)
        {
        if (!iPaused && (iMode == EModeWalk || iMode == EModeInspect)) CycleHeld(aButton == 3 ? -1 : 1);
        return;
        }
    if (aButton == 1)
        {
        if (iMode == EModeWalk && !iPaused) { iLookDrag = aDown; iDragX = aX; iDragY = aY; }
        if (aDown && iMode == EModeInspect && !iPaused) { CloseInspect(); Sfx("look", 0.25f, 0.8f); }
        return;
        }
    if (!aDown) return;
    TInt err = KErrNone;
    if (iPaused) { TRAP(err, ClickPauseL(aX, aY)); return; }
    switch (iMode)
        {
        case EModeTitle: TRAP(err, ClickTitleL(aX, aY)); break;
        case EModeWalk: TRAP(err, ClickWalkL(aX, aY)); break;
        case EModeInspect:
            if (iInspect)
                {
                TReal32 ox, oy; InspectParallax(ox, oy);
                const THot* h = iInspect->HitTest(aX, aY, ox, oy);
                if (h) { TBuf8<16> name(h->iName); TRAP(err, ClickInspectL(name)); }
                else if (iView != KTin)
                    {
                    // a page or photograph with nothing to press: any click puts it down
                    TBool controls = EFalse;
                    for (TInt i = 0; i < iInspect->HotCount() && !controls; i++)
                        {
                        const TDesC8& n = iInspect->HotName(i);
                        controls = n.Length() > 0 && n[0] != '_';
                        }
                    if (!controls) { CloseInspect(); Sfx("paper", 0.4f); }
                    }
                }
            break;
        case EModeCutscene:
            if (iTime - iCutStart > 1500) { iPending = EPendAfterCut; TRAP(err, DoPendingL()); }
            break;
        }
    if (err != KErrNone) Sfx("click", 0.4f, 0.6f);
    }

// ------------------------------------------------------------------ frame
void CGame::TickL(TInt aDtMs)
    {
    iTime += aDtMs;
    TReal32 dt = aDtMs / 1000.0f;
    if (iFadeDir != 0)
        {
        iFade += iFadeDir * iFadeSpeed * aDtMs;
        if (iFadeDir > 0 && iFade >= 1.0f)
            {
            iFade = 1.0f; iFadeDir = -1;
            iFadeSpeed = 1.0f / 900;
            if (iPending != EPendNone) DoPendingL();
            }
        else if (iFadeDir < 0 && iFade <= 0) { iFade = 0; iFadeDir = 0; }
        }
    TBool live = !iPaused && (iMode == EModeWalk || iMode == EModeInspect) && iPuzzle;
    if (live)
        {
        iLevelMs += aDtMs;
        if (iFadeDir <= 0)
            for (TInt i = 0; i < iPuzzle->RuleCount() && iPuzzle; i++)
                {
                const TPzRule& r = iPuzzle->RuleAt(i);
                if (r.iKind == ERuleTick && iPuzzle->Eval(r.iCond)) { RunActionsL(r.iAct); if (iMode == EModeInspect && iInspect) RefreshInspectL(); }
                }
        }
    // eyes (hold Space)
    TBool closing = iPlatform.KeyDown(EKeySpace) && !iPaused && (iMode == EModeWalk || iMode == EModeInspect);
    iEyes = Clamp(iEyes + (closing ? dt / 0.45f : -dt / 0.30f), 0.0f, 1.0f);
    if (closing && iEyes >= 1.0f)
        {
        iEyesClosedMs += aDtMs;
        if (iFadeDir == 0) EyesClosedL(iEyesClosedMs);
        }
    else if (!closing) { iEyesClosedMs = 0; iEyesFired = EFalse; }
    iAudio->SetMasterMuffle(iDream ? Max(iEyes, 0.3f) : iEyes);

    if (iMode == EModeTitle)
        {
        DrawTitle();
        if (iFade > 0)
            for (TInt i = 0; i < KTitleW * KTitleH; i++)
                {
                TUint32 c = iTitleFb.iPix[i];
                TInt a = (TInt)(iFade * 256);
                iTitleFb.iPix[i] = Rgb(RedOf(c) * (256 - a) >> 8, GreenOf(c) * (256 - a) >> 8, BlueOf(c) * (256 - a) >> 8);
                }
        UpdateCursor();
        iLastWasHiRes = ETrue;
        iPlatform.Present(iTitleFb.iPix, KTitleW, KTitleH);
        return;
        }

    if (iMode == EModeCutscene && iCut)
        {
        if (!iCut->Draw(*iRaster, iTime - iCutStart) && iPending == EPendNone && iFadeDir == 0)
            BeginFade(Rgb(0, 0, 0), 600, EPendAfterCut);
        }
    else if (iMode == EModeWalk && iLevel)
        {
        if (!iAudio->MusicPlaying() && iPending != EPendEnding) { iCustomMusic = EFalse; TBuf8<16> m; LevelMusic(m); TRAP_IGNORE(iAudio->PlayMusicL(m, ETrue, 4000)); }
        if (!iPaused && iFadeDir <= 0) UpdateWalkL(dt);
        DrawWalk();
        }
    else if (iMode == EModeInspect && iInspect) DrawInspectL();
    // closed eyes: dark, with the house from the title as an after-image
    if (iEyes > 0)
        {
        iRaster->Darken(iEyes, Rgb(2, 2, 10));
        if (iEyes >= 1.0f && iEyesClosedMs > 900 && iPhosphene.iPix)
            {
            TReal32 a = Min(1.0f, (iEyesClosedMs - 900) / 2500.0f) * 0.5f;
            TInt s = 3;
            TInt x0 = (KScreenW - iPhosphene.iW * s) / 2, y0 = (KScreenH - iPhosphene.iH * s) / 2;
            TUint32* px = iRaster->Pixels();
            for (TInt y = 0; y < iPhosphene.iH * s; y++)
                for (TInt x = 0; x < iPhosphene.iW * s; x++)
                    {
                    TUint32 c = iPhosphene.iPix[(y / s) * iPhosphene.iW + x / s];
                    if (!IsOpaque(c)) continue;
                    TUint32& d = px[(y0 + y) * KScreenW + x0 + x];
                    d = Rgb(RedOf(d) + (TInt)((RedOf(c) - RedOf(d)) * a), GreenOf(d) + (TInt)((GreenOf(c) - GreenOf(d)) * a),
                            BlueOf(d) + (TInt)((BlueOf(c) - BlueOf(d)) * a));
                    }
            }
        }
    if (iFade > 0) iRaster->Darken(iFade, iFadeColour);
    if (iPaused) DrawPause();
    iRaster->Quantise(14);
    UpdateCursor();
    iLastWasHiRes = EFalse;
    iPlatform.Present(iRaster->Pixels(), KScreenW, KScreenH);
    }
