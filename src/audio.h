// audio.h -- CAudioMixer: one music channel with cross-fade, a few sfx voices.
#ifndef AUDIO_H
#define AUDIO_H
#include "e32base.h"
#include "f32file.h"
#include "platform.h"

class RSample
    {
public:
    RSample() : iData(0), iFrames(0), iChannels(0) {}
    void LoadWavL(RFs& aFs, const TDesC8& aName);
    void Close() { User::Free(iData); iData = 0; iFrames = 0; }
    TInt16* iData;
    TInt iFrames;
    TInt iChannels;
    };

const TInt KSfxVoices = 6;

NONSHARABLE_CLASS(CAudioMixer) : public CBase, public MAudioSource
    {
public:
    static CAudioMixer* NewL(RFs& aFs);
    ~CAudioMixer();
    void PlayMusicL(const TDesC8& aName, TBool aLoop, TInt aFadeMs);
    void StopMusic(TInt aFadeMs);
    void PlaySfxL(const TDesC8& aName, TReal32 aVolume, TReal32 aPitch = 1.0f);
    void SetAmbienceL(const TDesC8& aName, TReal32 aVolume);
    void SetMasterMuffle(TReal32 aAmount) { iMuffleTarget = aAmount; }   // eyes closed -> muffled
    TBool MusicPlaying() const { return iMusic.iS != 0 && iMusicTarget > 0; }
    void FillAudio(TInt16* aBuffer, TInt aFrames);
private:
    CAudioMixer(RFs& aFs) : iFs(aFs) {}
    RSample* CacheL(const TDesC8& aName);
    class TVoice { public: RSample* iS; TReal32 iPos, iStep, iVol; TBool iLoop; };
private:
    RFs& iFs;
    RArray<RSample> iCache;
    RArray< TBuf8<48> > iCacheNames;
    TVoice iMusic, iMusicOld, iAmb;
    TReal32 iMusicGain, iMusicOldGain, iMusicTarget, iFadeStep, iOldFadeStep;
    TVoice iSfx[KSfxVoices];
    TReal32 iMuffle, iMuffleTarget, iLpL, iLpR;
    };

#endif
