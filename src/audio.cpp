// audio.cpp
#include "audio.h"

_LIT8(KAudioDir, "assets/audio/");

static TInt Rd32(const TUint8* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | (p[3] << 24); }
static TInt Rd16(const TUint8* p) { return p[0] | (p[1] << 8); }

void RSample::LoadWavL(RFs& aFs, const TDesC8& aName)
    {
    HBufC8* buf = RFile::ReadAllLC(aFs, aName);
    const TUint8* p = buf->Ptr();
    TInt n = buf->Length();
    if (n < 44 || p[0] != 'R' || p[8] != 'W') User::Leave(KErrCorrupt);
    TInt pos = 12, channels = 0, bits = 0;
    const TUint8* data = 0; TInt dataLen = 0;
    while (pos + 8 <= n)
        {
        TInt len = Rd32(p + pos + 4);
        if (p[pos] == 'f' && p[pos + 1] == 'm' && p[pos + 2] == 't') { channels = Rd16(p + pos + 10); bits = Rd16(p + pos + 22); }
        else if (p[pos] == 'd' && p[pos + 1] == 'a' && p[pos + 2] == 't' && p[pos + 3] == 'a') { data = p + pos + 8; dataLen = Min(len, n - pos - 8); }
        pos += 8 + len + (len & 1);
        }
    if (!data || bits != 16 || channels < 1 || channels > 2) User::Leave(KErrNotSupported);
    iChannels = channels;
    iFrames = dataLen / (2 * channels);
    iData = static_cast<TInt16*>(User::AllocL(iFrames * channels * 2));
    Mem::Copy(iData, data, iFrames * channels * 2);
    CleanupStack::PopAndDestroy(1);
    }

CAudioMixer* CAudioMixer::NewL(RFs& aFs)
    {
    CAudioMixer* self = new (ELeave) CAudioMixer(aFs);
    return self;
    }

CAudioMixer::~CAudioMixer()
    {
    for (TInt i = 0; i < iCache.Count(); i++) iCache[i].Close();
    iCache.Close();
    iCacheNames.Close();
    }

RSample* CAudioMixer::CacheL(const TDesC8& aName)
    {
    for (TInt i = 0; i < iCacheNames.Count(); i++) if (iCacheNames[i] == aName) return &iCache[i];
    TBuf8<96> path(KAudioDir); path.Append(aName); path.Append(".wav");
    RSample s;
    s.LoadWavL(iFs, path);
    // pointers into iCache move when it grows: reserve generously up front
    if (iCache.Count() == 0) { iCache.ReserveL(64); iCacheNames.ReserveL(64); }
    if (iCache.Count() >= 64) { s.Close(); User::Leave(KErrOverflow); }
    iCache.AppendL(s);
    TBuf8<48> nm(aName);
    iCacheNames.AppendL(nm);
    return &iCache[iCache.Count() - 1];
    }

void CAudioMixer::PlayMusicL(const TDesC8& aName, TBool aLoop, TInt aFadeMs)
    {
    RSample* s = CacheL(aName);
    if (iMusic.iS == s) return;
    iMusicOld = iMusic; iMusicOldGain = iMusicGain;
    iOldFadeStep = aFadeMs > 0 ? iMusicOldGain / (aFadeMs * KAudioRate / 1000.0f) : 1.0f;
    iMusic.iS = s; iMusic.iPos = 0; iMusic.iStep = 1; iMusic.iVol = 1; iMusic.iLoop = aLoop;
    iMusicGain = aFadeMs > 0 ? 0 : 1;
    iMusicTarget = 1;
    iFadeStep = aFadeMs > 0 ? 1.0f / (aFadeMs * KAudioRate / 1000.0f) : 1.0f;
    }

void CAudioMixer::StopMusic(TInt aFadeMs)
    {
    iMusicTarget = 0;
    iFadeStep = aFadeMs > 0 ? 1.0f / (aFadeMs * KAudioRate / 1000.0f) : 1.0f;
    }

void CAudioMixer::SetAmbienceL(const TDesC8& aName, TReal32 aVolume)
    {
    if (aName.Length() == 0) { iAmb.iS = 0; return; }
    RSample* s = CacheL(aName);
    if (iAmb.iS != s) { iAmb.iS = s; iAmb.iPos = 0; }
    iAmb.iStep = 1; iAmb.iVol = aVolume; iAmb.iLoop = ETrue;
    }

void CAudioMixer::PlaySfxL(const TDesC8& aName, TReal32 aVolume, TReal32 aPitch)
    {
    RSample* s = CacheL(aName);
    TInt slot = 0;
    TReal32 best = -1;
    for (TInt i = 0; i < KSfxVoices; i++)
        {
        if (!iSfx[i].iS) { slot = i; break; }
        TReal32 prog = iSfx[i].iPos / Max(1, iSfx[i].iS->iFrames);
        if (prog > best) { best = prog; slot = i; }
        }
    TVoice& v = iSfx[slot];
    v.iS = s; v.iPos = 0; v.iStep = aPitch; v.iVol = aVolume; v.iLoop = EFalse;
    }

static inline void Sample(const RSample& aS, TReal32 aPos, TReal32& aL, TReal32& aR)
    {
    TInt i = (TInt)aPos;
    if (i >= aS.iFrames) { aL = aR = 0; return; }
    if (aS.iChannels == 2) { aL = aS.iData[i * 2]; aR = aS.iData[i * 2 + 1]; }
    else { aL = aR = aS.iData[i]; }
    }

void CAudioMixer::FillAudio(TInt16* aBuffer, TInt aFrames)
    {
    for (TInt f = 0; f < aFrames; f++)
        {
        TReal32 L = 0, R = 0, l, r;
        // music with fades
        if (iMusicGain < iMusicTarget) iMusicGain = Min(iMusicTarget, iMusicGain + iFadeStep);
        else if (iMusicGain > iMusicTarget) iMusicGain = Max(iMusicTarget, iMusicGain - iFadeStep);
        if (iMusic.iS)
            {
            Sample(*iMusic.iS, iMusic.iPos, l, r);
            L += l * iMusicGain * 0.85f; R += r * iMusicGain * 0.85f;
            iMusic.iPos += 1;
            if (iMusic.iPos >= iMusic.iS->iFrames) { if (iMusic.iLoop) iMusic.iPos = 0; else iMusic.iS = 0; }
            }
        if (iMusicOld.iS && iMusicOldGain > 0)
            {
            Sample(*iMusicOld.iS, iMusicOld.iPos, l, r);
            L += l * iMusicOldGain * 0.85f; R += r * iMusicOldGain * 0.85f;
            iMusicOld.iPos += 1;
            iMusicOldGain -= iOldFadeStep;
            if (iMusicOld.iPos >= iMusicOld.iS->iFrames || iMusicOldGain <= 0) iMusicOld.iS = 0;
            }
        if (iAmb.iS)
            {
            Sample(*iAmb.iS, iAmb.iPos, l, r);
            L += l * iAmb.iVol; R += r * iAmb.iVol;
            iAmb.iPos += 1;
            if (iAmb.iPos >= iAmb.iS->iFrames) iAmb.iPos = 0;
            }
        for (TInt i = 0; i < KSfxVoices; i++)
            {
            TVoice& v = iSfx[i];
            if (!v.iS) continue;
            Sample(*v.iS, v.iPos, l, r);
            L += l * v.iVol; R += r * v.iVol;
            v.iPos += v.iStep;
            if (v.iPos >= v.iS->iFrames) v.iS = 0;
            }
        // eyes closed: one-pole low-pass and a little quieter, as if under a blanket
        iMuffle += (iMuffleTarget - iMuffle) * 0.0004f;
        TReal32 a = 1.0f - iMuffle * 0.93f;
        iLpL += (L - iLpL) * a; iLpR += (R - iLpR) * a;
        TReal32 g = 1.0f - iMuffle * 0.35f;
        TInt oL = (TInt)(iLpL * g), oR = (TInt)(iLpR * g);
        aBuffer[f * 2] = (TInt16)Clamp(oL, -32767, 32767);
        aBuffer[f * 2 + 1] = (TInt16)Clamp(oR, -32767, 32767);
        }
    }
