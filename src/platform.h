// platform.h -- the only place that knows about the host OS.
// Implemented in platform_win32.cpp (GDI + waveOut, no DLLs).
#ifndef PLATFORM_H
#define PLATFORM_H
#include "e32base.h"

enum TAithKey
    {
    EKeyNone = 0,
    EKeyV, EKeyS, EKeyD, EKeyC, EKeyQ, EKeyE, EKeyR, EKeyF, EKeyW, EKeyA,
    EKeyLeft, EKeyRight, EKeyUp, EKeyDown,
    EKeySpace, EKeyTab, EKeyEscape, EKeyEnter, EKeyBackspace, EKeyShift, EKeyF11, EKeyF12,
    EKeyX, EKeyZ,
    EKeyCount
    };

enum TCursorShape { ECursorArrow, ECursorHand, ECursorLook, ECursorHidden };

class MInputObserver
    {
public:
    virtual void HandleKey(TAithKey aKey, TBool aDown) = 0;
    virtual void HandlePointer(TInt aX, TInt aY) = 0;                // in framebuffer pixels
    virtual void HandleButton(TInt aButton, TBool aDown, TInt aX, TInt aY) = 0;   // 0 left, 1 right, 3/4 wheel up/down
    virtual void HandleQuitRequest() = 0;
    };

class MAudioSource
    {
public:
    // fill aFrames stereo frames (interleaved L R) at 22050 Hz
    virtual void FillAudio(TInt16* aBuffer, TInt aFrames) = 0;
    };

const TInt KAudioRate = 22050;

class CPlatform : public CBase
    {
public:
    static CPlatform* NewL(const char* aTitle, TInt aWindowW, TInt aWindowH);
    virtual void PumpEvents(MInputObserver& aObserver) = 0;
    virtual void Present(const TUint32* aPixels, TInt aW, TInt aH) = 0;
    virtual void SetCursor(TCursorShape aShape) = 0;
    virtual void ToggleFullscreen() = 0;
    virtual void PumpAudio(MAudioSource& aSource) = 0;
    virtual void Sleep(TInt aMs) = 0;
    virtual TBool KeyDown(TAithKey aKey) const = 0;
    };

#endif
