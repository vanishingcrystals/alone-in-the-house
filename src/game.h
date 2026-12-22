// game.h -- CGame: modes, the rule interpreter's host, the tin, the dream, save/load.
#ifndef GAME_H
#define GAME_H
#include "e32base.h"
#include "f32file.h"
#include "platform.h"
#include "render.h"
#include "level.h"
#include "audio.h"
#include "script.h"

class THot { public: TBuf8<16> iName; TInt iX0, iY0, iX1, iY1; };

// A pre-rendered close-up with a depth pass, warped a little for parallax.
// The colour image may be a dream variant (<name>_d) sharing depth and hotspots.
NONSHARABLE_CLASS(CInspectView) : public CBase
    {
public:
    static CInspectView* NewL(RFs& aFs, const TDesC8& aName, const TDesC8& aColour, const TPalette& aPal);
    ~CInspectView();
    void Draw(CRasterizer& aR, TReal32 aOx, TReal32 aOy) const;
    void DrawOverlay(CRasterizer& aR, const TDesC8& aHot, const RImage& aImg, TReal32 aOx, TReal32 aOy) const;
    const THot* HitTest(TInt aX, TInt aY, TReal32 aOx, TReal32 aOy) const;   // anchors ('_' names) never hit
    const THot* FindHot(const TDesC8& aName) const;
    TInt HotCount() const { return iHots.Count(); }
    const TDesC8& HotName(TInt aIndex) const { return iHots[aIndex].iName; }
    TBuf8<32> iName, iColour;
private:
    void ConstructL(RFs& aFs, const TDesC8& aName, const TDesC8& aColour, const TPalette& aPal);
    inline TReal32 Disp(TInt aX, TInt aY) const;
    RImage iBg, iDepth;
    RArray<THot> iHots;
    };

NONSHARABLE_CLASS(CCutscene) : public CBase
    {
public:
    static CCutscene* NewL(RFs& aFs, const TDesC8& aName, const TPalette& aPal);
    ~CCutscene();
    TBool Draw(CRasterizer& aR, TUint32 aElapsedMs) const;   // EFalse when finished
    TBuf8<32> iMusic, iSfx;
private:
    void ConstructL(RFs& aFs, const TDesC8& aName, const TPalette& aPal);
    RArray<RImage> iFrames;
    TInt iFps;
    TInt iHoldLastMs;
    };

enum TGameMode { EModeTitle, EModeCutscene, EModeWalk, EModeInspect };
enum TPending { EPendNone, EPendFloor, EPendNextLevel, EPendStartGame, EPendLoadGame, EPendAfterCut, EPendTitle,
                EPendExitInspect, EPendDream, EPendEnding };

const TInt KPockets = 8;                 // the tin has eight compartments
const TInt KMaxGlobals = 16;

NONSHARABLE_CLASS(CGame) : public CBase, public MInputObserver, public MPuzzleEnv
    {
public:
    static CGame* NewL(CPlatform& aPlatform, RFs& aFs);
    ~CGame();
    void TickL(TInt aDtMs);              // advance and draw one frame
    TBool QuitRequested() const { return iQuit; }
    // MInputObserver
    void HandleKey(TAithKey aKey, TBool aDown);
    void HandlePointer(TInt aX, TInt aY);
    void HandleButton(TInt aButton, TBool aDown, TInt aX, TInt aY);
    void HandleQuitRequest() { iQuit = ETrue; }
    // MPuzzleEnv
    TBool EnvHeld(const TDesC8& aItem) const;
    TBool EnvHas(const TDesC8& aItem) const;
    TBool EnvPseudo(const TDesC8& aName, TInt& aValue) const;
    CAudioMixer& Audio() { return *iAudio; }
private:
    CGame(CPlatform& aPlatform, RFs& aFs) : iPlatform(aPlatform), iFs(aFs) {}
    void ConstructL();
    // flow
    void StartLevelL(TInt aLevel, TBool aFromSave);
    void PlayCutsceneL(const TDesC8& aName, TPending aAfter);
    void EnterWalkL();
    void ApplyGroups();
    void ApplyDream();
    void OpenInspectL(const TDesC8& aView);
    void RefreshInspectL();
    void CloseInspect();
    void BeginFade(TUint32 aColour, TInt aMs, TPending aPending, TInt aArg = 0);
    void DoPendingL();
    void ChangeFloorL(TInt aFloor);
    void SaveL();
    TBool LoadL();
    void KeepGlobals();
    // rules
    void RunActionsL(const TDesC8& aActions);
    void RunActionL(const TDesC8& aAction);
    TBool FireL(TInt aKind, const TDesC8& aA, const TDesC8& aB = KNullDesC8, TInt aMs = -1);
    TBool WalkActive(const TClickable& aObj) const;
    // the tin
    TInt PocketIndex(const TDesC8& aItem) const;
    void TakeItem(const TDesC8& aItem);
    void LoseItem(const TDesC8& aItem);
    void CycleHeld(TInt aDir);
    void OpenTinL();
    void ClickTinL(const TDesC8& aHot);
    const RImage& ItemImage(const TDesC8& aItem);
    // per-mode
    void UpdateWalkL(TReal32 aDt);
    void DrawWalk();
    void DrawInspectL();
    void DrawHeld(TInt aX, TInt aY, TInt aSize);
    void DrawTitle();
    void DrawPause();
    void ClickWalkL(TInt aX, TInt aY);
    void ClickInspectL(const TDesC8& aHot);
    void ClickTitleL(TInt aX, TInt aY);
    void ClickPauseL(TInt aX, TInt aY);
    void Sfx(const TDesC8& aName, TReal32 aVol = 0.8f, TReal32 aPitch = 1.0f);
    void Sfx(const char* aName, TReal32 aVol = 0.8f, TReal32 aPitch = 1.0f);
    void EyesClosedL(TInt aMs);
    void InspectParallax(TReal32& aOx, TReal32& aOy) const;
    TBool ImageL(RImage& aImg, const char* aPath);
    const RImage& Overlay(const TDesC8& aName);
    void UpdateCursor();
    TBool InDarkNow() const;
    TBool HoldingTorch() const;
    void LevelMusic(TDes8& aOut) const;
private:
    CPlatform& iPlatform;
    RFs& iFs;
    TPalette iPal;
    CRasterizer* iRaster;
    CAudioMixer* iAudio;
    CLevel* iLevel;
    CPuzzle* iPuzzle;
    CInspectView* iInspect;
    CCutscene* iCut;
    RImage iTitle, iTitleFb, iIcon, iIconLit, iPause, iPauseSaved, iPhosphene, iEmpty;
    RImage iCloud, iBubble[3];
    RArray<THot> iPauseHots;
    RArray<RImage> iOverlays;
    RArray< TBuf8<24> > iOverlayNames;
    RArray<RImage> iItemImg;
    RArray< TBuf8<16> > iItemNames;
    // state
    TGameMode iMode;
    TBool iPaused, iSavedFlash, iQuit;
    TInt iLevelNo, iFloor;
    TVec3 iPos;
    TReal32 iYaw, iPitch, iBob, iStepAcc;
    TBuf8<16> iPocket[KPockets];
    TInt iPocketCount;
    TInt iHeld;                          // index into iPocket, -1 = empty hand
    TPzVar iGlobal[KMaxGlobals];          // g_* variables survive from house to house
    TInt iGlobalCount;
    TBuf8<16> iView;                     // current inspect view
    TBuf8<16> iTinReturn;                // the view to go back to when the tin is closed
    TBuf8<16> iHot;                      // hotspot being clicked (for $hotn)
    const TClickable* iCurObj;           // object being clicked (for "stairs")
    TInt iLevelMs;                       // time in this house (saved): rules use "now" in seconds
    TBool iDream;
    TBool iCustomMusic;                  // a rule started a song (lullaby, music box)
    // walking
    TBool iWalkTo;
    TVec3 iWalkTarget;
    TBool iLookDrag;
    TInt iDragX, iDragY;
    // input
    TInt iMouseX, iMouseY;
    // eyes
    TReal32 iEyes;
    TInt iEyesClosedMs;
    TBool iEyesFired;
    // fades
    TReal32 iFade, iFadeSpeed;
    TInt iFadeDir;
    TUint32 iFadeColour;
    TPending iPending;
    TInt iPendingArg;
    TBuf8<24> iPendingName;
    TPending iCutAfter;
    TUint32 iCutStart;
    TUint32 iTime;
    TBool iHoverIcon;
    TInt iActionDepth;
    TBool iLastWasHiRes;
    };

#endif
