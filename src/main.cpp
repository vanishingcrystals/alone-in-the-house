// main.cpp -- E32Main-style entry: install an active scheduler, add a frame
// ticker (CTimer), and let the scheduler run the game until it stops.
#include "e32base.h"
#include "f32file.h"
#include "platform.h"
#include "game.h"
#include <windows.h>

const TInt KFrameMicros = 1000000 / 30;           // 30 fps, like most PS1 titles

// Frame ticker: every completion runs one game frame and re-arms itself.
NONSHARABLE_CLASS(CFrameTicker) : public CTimer
    {
public:
    static CFrameTicker* NewL(CGame& aGame, CPlatform& aPlatform)
        {
        CFrameTicker* self = new (ELeave) CFrameTicker(aGame, aPlatform);
        CleanupStack::PushL(self);
        self->ConstructL();
        CleanupStack::Pop(1);
        return self;
        }
    void Start() { iLast = User::NTickCount(); After(KFrameMicros); }
private:
    CFrameTicker(CGame& aGame, CPlatform& aPlatform) : CTimer(EPriorityStandard), iGame(aGame), iPlatform(aPlatform) {}
    void ConstructL() { CTimer::ConstructL(); CActiveScheduler::Add(this); }
    void RunL()
        {
        TUint32 now = User::NTickCount();
        TInt dt = Clamp((TInt)(now - iLast), 1, 100);
        iLast = now;
        iGame.TickL(dt);
        iPlatform.PumpAudio(iGame.Audio());
        if (iGame.QuitRequested()) { CActiveScheduler::Stop(); return; }
        After(KFrameMicros);
        }
    TInt RunError(TInt aError)
        {
        // a frame that leaves is dropped; keep ticking (but a bad asset will show up in stderr)
        UNUSED(aError);
        After(KFrameMicros);
        return KErrNone;
        }
    CGame& iGame;
    CPlatform& iPlatform;
    TUint32 iLast;
    };

// The scheduler's wait: pump OS events and audio, complete due timers, sleep a little.
NONSHARABLE_CLASS(CHostWait) : public CBase, public MSchedulerWait
    {
public:
    CHostWait(CPlatform& aPlatform, CGame& aGame) : iPlatform(aPlatform), iGame(aGame) {}
    void WaitForAnyRequest()
        {
        for (;;)
            {
            iPlatform.PumpEvents(iGame);
            iPlatform.PumpAudio(iGame.Audio());
            if (iGame.QuitRequested()) { CActiveScheduler::Stop(); return; }
            TUint32 now = User::NTickCount();
            CTimer::CompleteDue(now);
            if (iTicked != now / 4) { iTicked = now / 4; return; }   // give the scheduler a look
            iPlatform.Sleep(1);
            }
        }
private:
    CPlatform& iPlatform;
    CGame& iGame;
    TUint32 iTicked;
    };

static void MainL(const char* aExePath)
    {
    RFs::SetRootL(aExePath);
    RFs fs;
    User::LeaveIfError(fs.Connect());
    CleanupClosePushL(fs);
    CActiveScheduler* sched = new (ELeave) CActiveScheduler;
    CleanupStack::PushL(sched);
    CActiveScheduler::Install(sched);
    CPlatform* platform = CPlatform::NewL("ALONE IN THE HOUSE", 960, 720);
    CleanupStack::PushL(platform);
    CGame* game = CGame::NewL(*platform, fs);
    CleanupStack::PushL(game);
    CHostWait* wait = new (ELeave) CHostWait(*platform, *game);
    CleanupStack::PushL(wait);
    sched->SetWait(wait);
    CFrameTicker* ticker = CFrameTicker::NewL(*game, *platform);
    CleanupStack::PushL(ticker);
    ticker->Start();
    CActiveScheduler::Start();
    CleanupStack::PopAndDestroy(6);         // ticker, wait, game, platform, scheduler, fs
    }

static TInt E32Main(const char* aExePath)
    {
    TRAPD(err, MainL(aExePath));
    if (err != KErrNone)
        {
        TBuf8<64> msg; msg.Copy("ALONE IN THE HOUSE stopped: error "); msg.AppendNum(err);
        User::Panic(reinterpret_cast<const char*>(msg.PtrZ()), err);
        }
    return err;
    }

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int)
    {
    char path[MAX_PATH];
    GetModuleFileNameA(0, path, MAX_PATH);
    return E32Main(path);
    }
