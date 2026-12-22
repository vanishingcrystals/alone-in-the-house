// platform_win32.cpp -- Win32 GDI window + waveOut audio.  No DLLs beyond
// what every Windows ships: user32, gdi32, winmm.
#include "platform.h"
#include <windows.h>
#include <mmsystem.h>

const TInt KWaveBlocks = 4;
const TInt KWaveFrames = 1024;

NONSHARABLE_CLASS(CPlatformWin32) : public CPlatform
    {
public:
    static CPlatformWin32* NewL(const char* aTitle, TInt aW, TInt aH);
    ~CPlatformWin32();
    void PumpEvents(MInputObserver& aObserver);
    void Present(const TUint32* aPixels, TInt aW, TInt aH);
    void SetCursor(TCursorShape aShape);
    void ToggleFullscreen();
    void PumpAudio(MAudioSource& aSource);
    void Sleep(TInt aMs) { ::Sleep(aMs); }
    TBool KeyDown(TAithKey aKey) const { return iKeys[aKey]; }
    static LRESULT CALLBACK WndProc(HWND aWnd, UINT aMsg, WPARAM aW, LPARAM aL);
private:
    void ConstructL(const char* aTitle, TInt aW, TInt aH);
    void MapPointer(TInt aWx, TInt aWy, TInt& aX, TInt& aY) const;
    static TAithKey MapKey(WPARAM aVk);
    void Dispatch(UINT aMsg, WPARAM aW, LPARAM aL);
private:
    HWND iWnd;
    HCURSOR iCurArrow, iCurHand, iCurLook;
    TCursorShape iShape;
    TBool iKeys[EKeyCount];
    MInputObserver* iObs;
    TInt iFbW, iFbH;
    TInt iLastX, iLastY;
    RECT iDst;
    TBool iFull;
    WINDOWPLACEMENT iPlace;
    HWAVEOUT iWave;
    WAVEHDR iHdr[KWaveBlocks];
    TInt16* iBlock[KWaveBlocks];
    };

static CPlatformWin32* gWin = 0;

CPlatform* CPlatform::NewL(const char* aTitle, TInt aW, TInt aH) { return CPlatformWin32::NewL(aTitle, aW, aH); }

CPlatformWin32* CPlatformWin32::NewL(const char* aTitle, TInt aW, TInt aH)
    {
    CPlatformWin32* self = new (ELeave) CPlatformWin32;
    CleanupStack::PushL(self);
    self->ConstructL(aTitle, aW, aH);
    CleanupStack::Pop(1);
    return self;
    }

void CPlatformWin32::ConstructL(const char* aTitle, TInt aW, TInt aH)
    {
    gWin = this;
    HINSTANCE inst = GetModuleHandleA(0);
    WNDCLASSA wc;
    Mem::FillZ(&wc, sizeof(wc));
    wc.lpfnWndProc = WndProc;
    wc.hInstance = inst;
    wc.hIcon = LoadIconA(inst, MAKEINTRESOURCEA(1));
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    wc.lpszClassName = "AloneInTheHouse";
    iCurArrow = LoadCursor(0, IDC_ARROW);
    iCurHand = LoadCursor(0, IDC_HAND);
    iCurLook = LoadCursor(0, IDC_SIZEALL);
    wc.hCursor = 0;
    if (!RegisterClassA(&wc)) User::Leave(KErrGeneral);
    RECT r = { 0, 0, aW, aH };
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_THICKFRAME;
    AdjustWindowRect(&r, style, FALSE);
    iWnd = CreateWindowA("AloneInTheHouse", aTitle, style | WS_VISIBLE, CW_USEDEFAULT, CW_USEDEFAULT,
                         r.right - r.left, r.bottom - r.top, 0, 0, inst, 0);
    if (!iWnd) User::Leave(KErrGeneral);
    SetCursor(ECursorArrow);
    // audio
    WAVEFORMATEX fmt;
    Mem::FillZ(&fmt, sizeof(fmt));
    fmt.wFormatTag = WAVE_FORMAT_PCM; fmt.nChannels = 2; fmt.nSamplesPerSec = KAudioRate;
    fmt.wBitsPerSample = 16; fmt.nBlockAlign = 4; fmt.nAvgBytesPerSec = KAudioRate * 4;
    if (waveOutOpen(&iWave, WAVE_MAPPER, &fmt, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) iWave = 0;
    for (TInt i = 0; i < KWaveBlocks; i++)
        {
        iBlock[i] = static_cast<TInt16*>(User::AllocZL(KWaveFrames * 4));
        Mem::FillZ(&iHdr[i], sizeof(WAVEHDR));
        iHdr[i].lpData = reinterpret_cast<LPSTR>(iBlock[i]);
        iHdr[i].dwBufferLength = KWaveFrames * 4;
        iHdr[i].dwFlags = WHDR_DONE;
        if (iWave) waveOutPrepareHeader(iWave, &iHdr[i], sizeof(WAVEHDR));
        iHdr[i].dwFlags |= WHDR_DONE;
        }
    }

CPlatformWin32::~CPlatformWin32()
    {
    if (iWave)
        {
        waveOutReset(iWave);
        for (TInt i = 0; i < KWaveBlocks; i++) waveOutUnprepareHeader(iWave, &iHdr[i], sizeof(WAVEHDR));
        waveOutClose(iWave);
        }
    for (TInt i = 0; i < KWaveBlocks; i++) User::Free(iBlock[i]);
    if (iWnd) DestroyWindow(iWnd);
    gWin = 0;
    }

TAithKey CPlatformWin32::MapKey(WPARAM aVk)
    {
    switch (aVk)
        {
        case 'V': return EKeyV; case 'S': return EKeyS; case 'D': return EKeyD; case 'C': return EKeyC;
        case 'Q': return EKeyQ; case 'E': return EKeyE; case 'R': return EKeyR; case 'F': return EKeyF;
        case 'W': return EKeyW; case 'A': return EKeyA; case 'X': return EKeyX; case 'Z': return EKeyZ;
        case VK_LEFT: return EKeyLeft; case VK_RIGHT: return EKeyRight; case VK_UP: return EKeyUp; case VK_DOWN: return EKeyDown;
        case VK_SPACE: return EKeySpace; case VK_TAB: return EKeyTab; case VK_ESCAPE: return EKeyEscape;
        case VK_RETURN: return EKeyEnter; case VK_BACK: return EKeyBackspace; case VK_SHIFT: return EKeyShift;
        case VK_F11: return EKeyF11; case VK_F12: return EKeyF12;
        default: return EKeyNone;
        }
    }

void CPlatformWin32::MapPointer(TInt aWx, TInt aWy, TInt& aX, TInt& aY) const
    {
    TInt dw = Max(1, (TInt)(iDst.right - iDst.left)), dh = Max(1, (TInt)(iDst.bottom - iDst.top));
    aX = (aWx - iDst.left) * iFbW / dw;
    aY = (aWy - iDst.top) * iFbH / dh;
    }

void CPlatformWin32::Dispatch(UINT aMsg, WPARAM aW, LPARAM aL)
    {
    if (!iObs) return;
    TInt x = (TInt)(short)LOWORD(aL), y = (TInt)(short)HIWORD(aL), fx, fy;
    switch (aMsg)
        {
        case WM_KEYDOWN: case WM_SYSKEYDOWN:
            {
            if (aW == VK_RETURN && (GetKeyState(VK_MENU) & 0x8000)) { ToggleFullscreen(); return; }
            TAithKey k = MapKey(aW);
            if (k != EKeyNone) { TBool was = iKeys[k]; iKeys[k] = ETrue; if (!was) iObs->HandleKey(k, ETrue); }
            break;
            }
        case WM_KEYUP: case WM_SYSKEYUP:
            {
            TAithKey k = MapKey(aW);
            if (k != EKeyNone) { iKeys[k] = EFalse; iObs->HandleKey(k, EFalse); }
            break;
            }
        case WM_MOUSEMOVE: MapPointer(x, y, fx, fy); iLastX = fx; iLastY = fy; iObs->HandlePointer(fx, fy); break;
        case WM_LBUTTONDOWN: SetCapture(iWnd); MapPointer(x, y, fx, fy); iObs->HandleButton(0, ETrue, fx, fy); break;
        case WM_LBUTTONUP: ReleaseCapture(); MapPointer(x, y, fx, fy); iObs->HandleButton(0, EFalse, fx, fy); break;
        case WM_RBUTTONDOWN: MapPointer(x, y, fx, fy); iObs->HandleButton(1, ETrue, fx, fy); break;
        case WM_RBUTTONUP: MapPointer(x, y, fx, fy); iObs->HandleButton(1, EFalse, fx, fy); break;
        case WM_MOUSEWHEEL:
            {
            // wheel messages carry screen coordinates; the last pointer position is good enough
            TInt d = (TInt)(short)HIWORD(aW);
            if (d != 0) iObs->HandleButton(d > 0 ? 3 : 4, ETrue, iLastX, iLastY);
            break;
            }
        case WM_KILLFOCUS: for (TInt i = 0; i < EKeyCount; i++) if (iKeys[i]) { iKeys[i] = EFalse; iObs->HandleKey((TAithKey)i, EFalse); } break;
        default: break;
        }
    }

LRESULT CALLBACK CPlatformWin32::WndProc(HWND aWnd, UINT aMsg, WPARAM aW, LPARAM aL)
    {
    switch (aMsg)
        {
        case WM_CLOSE: if (gWin && gWin->iObs) gWin->iObs->HandleQuitRequest(); return 0;
        case WM_SETCURSOR:
            if (gWin && LOWORD(aL) == HTCLIENT)
                {
                HCURSOR c = gWin->iShape == ECursorHand ? gWin->iCurHand : (gWin->iShape == ECursorLook ? gWin->iCurLook :
                            (gWin->iShape == ECursorHidden ? 0 : gWin->iCurArrow));
                ::SetCursor(c);
                return TRUE;
                }
            break;
        case WM_ERASEBKGND: return 1;
        case WM_SYSCOMMAND: if ((aW & 0xFFF0) == SC_KEYMENU) return 0; break;   // Alt must not open the system menu
        default:
            if (gWin && aWnd == gWin->iWnd) gWin->Dispatch(aMsg, aW, aL);
            break;
        }
    return DefWindowProcA(aWnd, aMsg, aW, aL);
    }

void CPlatformWin32::PumpEvents(MInputObserver& aObserver)
    {
    iObs = &aObserver;
    MSG msg;
    while (PeekMessageA(&msg, 0, 0, 0, PM_REMOVE))
        {
        if (msg.message == WM_QUIT) { aObserver.HandleQuitRequest(); continue; }
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
        }
    }

void CPlatformWin32::Present(const TUint32* aPixels, TInt aW, TInt aH)
    {
    iFbW = aW; iFbH = aH;
    RECT cr; GetClientRect(iWnd, &cr);
    TInt cw = cr.right, ch = cr.bottom;
    // largest integer-ish fit that keeps 4:3, letterboxed in black
    TInt dw = cw, dh = cw * aH / aW;
    if (dh > ch) { dh = ch; dw = ch * aW / aH; }
    iDst.left = (cw - dw) / 2; iDst.top = (ch - dh) / 2; iDst.right = iDst.left + dw; iDst.bottom = iDst.top + dh;
    HDC dc = GetDC(iWnd);
    BITMAPINFO bi;
    Mem::FillZ(&bi, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = aW; bi.bmiHeader.biHeight = -aH;
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
    SetStretchBltMode(dc, COLORONCOLOR);       // nearest neighbour: the pixels stay square
    // black bars
    HBRUSH black = (HBRUSH)GetStockObject(BLACK_BRUSH);
    RECT b1 = { 0, 0, cw, iDst.top }, b2 = { 0, iDst.bottom, cw, ch }, b3 = { 0, 0, iDst.left, ch }, b4 = { iDst.right, 0, cw, ch };
    FillRect(dc, &b1, black); FillRect(dc, &b2, black); FillRect(dc, &b3, black); FillRect(dc, &b4, black);
    StretchDIBits(dc, iDst.left, iDst.top, dw, dh, 0, 0, aW, aH, aPixels, &bi, DIB_RGB_COLORS, SRCCOPY);
    ReleaseDC(iWnd, dc);
    }

void CPlatformWin32::SetCursor(TCursorShape aShape)
    {
    if (aShape == iShape) return;
    iShape = aShape;
    POINT p; GetCursorPos(&p);
    if (WindowFromPoint(p) == iWnd)
        ::SetCursor(aShape == ECursorHand ? iCurHand : (aShape == ECursorLook ? iCurLook : (aShape == ECursorHidden ? 0 : iCurArrow)));
    }

void CPlatformWin32::ToggleFullscreen()
    {
    DWORD style = GetWindowLongA(iWnd, GWL_STYLE);
    if (!iFull)
        {
        MONITORINFO mi; mi.cbSize = sizeof(mi);
        iPlace.length = sizeof(iPlace);
        if (GetWindowPlacement(iWnd, &iPlace) && GetMonitorInfoA(MonitorFromWindow(iWnd, MONITOR_DEFAULTTOPRIMARY), &mi))
            {
            SetWindowLongA(iWnd, GWL_STYLE, style & ~WS_OVERLAPPEDWINDOW);
            SetWindowPos(iWnd, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right - mi.rcMonitor.left,
                         mi.rcMonitor.bottom - mi.rcMonitor.top, SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
            iFull = ETrue;
            }
        }
    else
        {
        SetWindowLongA(iWnd, GWL_STYLE, style | WS_OVERLAPPEDWINDOW);
        SetWindowPlacement(iWnd, &iPlace);
        SetWindowPos(iWnd, 0, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        iFull = EFalse;
        }
    }

void CPlatformWin32::PumpAudio(MAudioSource& aSource)
    {
    if (!iWave) return;
    for (TInt i = 0; i < KWaveBlocks; i++)
        {
        if (iHdr[i].dwFlags & WHDR_DONE)
            {
            aSource.FillAudio(iBlock[i], KWaveFrames);
            iHdr[i].dwFlags &= ~WHDR_DONE;
            waveOutWrite(iWave, &iHdr[i], sizeof(WAVEHDR));
            }
        }
    }
