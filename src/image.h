// image.h -- palette and images (.aif container written by fbquant).
#ifndef IMAGE_H
#define IMAGE_H
#include "e32base.h"
#include "f32file.h"

const TUint32 KTransparent = 0x00FF00FFu;     // alpha 0
inline TUint32 Rgb(TInt r, TInt g, TInt b) { return 0xFF000000u | (r << 16) | (g << 8) | b; }
inline TInt RedOf(TUint32 c) { return (c >> 16) & 255; }
inline TInt GreenOf(TUint32 c) { return (c >> 8) & 255; }
inline TInt BlueOf(TUint32 c) { return c & 255; }
inline TBool IsOpaque(TUint32 c) { return (c >> 24) != 0; }

class TPalette
    {
public:
    void LoadL(RFs& aFs, const TDesC8& aName);
    void BuildLut();                                   // 32x32x32 -> nearest entry
    inline TUint32 Nearest(TInt r, TInt g, TInt b) const
        {
        return iLutRgb[((Clamp(r, 0, 255) >> 3) << 10) | ((Clamp(g, 0, 255) >> 3) << 5) | (Clamp(b, 0, 255) >> 3)];
        }
public:
    TUint32 iEntry[64];
    TInt iCount;
    TUint32* iLutRgb;                                  // owned, 32768 entries
    };

// R class: owns a pixel buffer, must be Close()d.
class RImage
    {
public:
    RImage() : iW(0), iH(0), iPix(0), iGrey(EFalse) {}
    void LoadL(RFs& aFs, const TDesC8& aName, const TPalette& aPal);
    void LoadRgbL(RFs& aFs, const TDesC8& aName);      // "RGB1" raw true-colour (title art)
    void CreateL(TInt aW, TInt aH);
    void Close() { User::Free(iPix); iPix = 0; iW = iH = 0; }
    inline TUint32 At(TInt x, TInt y) const { return iPix[y * iW + x]; }
public:
    TInt iW, iH;
    TUint32* iPix;
    TBool iGrey;
    };

#endif
