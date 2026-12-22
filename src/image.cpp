// image.cpp
#include "image.h"

void TPalette::LoadL(RFs& aFs, const TDesC8& aName)
    {
    HBufC8* buf = RFile::ReadAllLC(aFs, aName);
    TLex8 lex(*buf);
    iCount = 0;
    while (!lex.Eos() && iCount < 64)
        {
        lex.SkipSpace();
        if (lex.Eos()) break;
        TPtrC8 peek = lex.NextToken();
        if (peek.Length() && peek[0] == '#') { lex.SkipLine(); continue; }
        TInt r = 0, g = 0, b = 0;
        // first token already consumed: parse it by hand
        for (TInt i = 0; i < peek.Length(); i++) r = r * 10 + (peek[i] - '0');
        User::LeaveIfError(lex.Val(g));
        User::LeaveIfError(lex.Val(b));
        iEntry[iCount++] = Rgb(r, g, b);
        }
    CleanupStack::PopAndDestroy(1);
    if (iCount == 0) User::Leave(KErrCorrupt);
    BuildLut();
    }

void TPalette::BuildLut()
    {
    if (!iLutRgb) iLutRgb = static_cast<TUint32*>(User::AllocL(32768 * sizeof(TUint32)));
    for (TInt i = 0; i < 32768; i++)
        {
        TInt r = ((i >> 10) & 31) * 255 / 31, g = ((i >> 5) & 31) * 255 / 31, b = (i & 31) * 255 / 31;
        TInt best = 0, bd = KMaxTInt;
        for (TInt k = 0; k < iCount; k++)
            {
            TInt dr = r - RedOf(iEntry[k]), dg = g - GreenOf(iEntry[k]), db = b - BlueOf(iEntry[k]);
            TInt d = 3 * dr * dr + 4 * dg * dg + 2 * db * db;     // same weights as fbquant.bas
            if (d < bd) { bd = d; best = k; }
            }
        iLutRgb[i] = iEntry[best];
        }
    }

void RImage::CreateL(TInt aW, TInt aH)
    {
    Close();
    iPix = static_cast<TUint32*>(User::AllocZL(aW * aH * sizeof(TUint32)));
    iW = aW; iH = aH;
    }

void RImage::LoadL(RFs& aFs, const TDesC8& aName, const TPalette& aPal)
    {
    HBufC8* buf = RFile::ReadAllLC(aFs, aName);
    const TUint8* p = buf->Ptr();
    TInt n = buf->Length();
    if (n < 9 || p[0] != 'A' || p[1] != 'I' || p[2] != 'F' || p[3] != '1') User::Leave(KErrCorrupt);
    TInt w = p[4] | (p[5] << 8), h = p[6] | (p[7] << 8), kind = p[8];
    CreateL(w, h);
    iGrey = (kind == 2);
    TInt o = 0, total = w * h;
    for (TInt i = 9; i + 1 < n && o < total; i += 2)
        {
        TInt cnt = p[i]; TInt v = p[i + 1];
        TUint32 c;
        if (iGrey) c = Rgb(v, v, v);
        else c = (v == 255 || v >= aPal.iCount) ? KTransparent : aPal.iEntry[v];
        while (cnt-- > 0 && o < total) iPix[o++] = c;
        }
    CleanupStack::PopAndDestroy(1);
    if (o != total) User::Leave(KErrCorrupt);
    }

void RImage::LoadRgbL(RFs& aFs, const TDesC8& aName)
    {
    HBufC8* buf = RFile::ReadAllLC(aFs, aName);
    const TUint8* p = buf->Ptr();
    if (buf->Length() < 8 || p[0] != 'R' || p[1] != 'G' || p[2] != 'B' || p[3] != '1') User::Leave(KErrCorrupt);
    TInt w = p[4] | (p[5] << 8), h = p[6] | (p[7] << 8);
    if (buf->Length() < 8 + w * h * 3) User::Leave(KErrCorrupt);
    CreateL(w, h);
    for (TInt i = 0; i < w * h; i++) iPix[i] = Rgb(p[8 + i * 3], p[9 + i * 3], p[10 + i * 3]);
    CleanupStack::PopAndDestroy(1);
    }
