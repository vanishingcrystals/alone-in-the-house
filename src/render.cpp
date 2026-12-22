// render.cpp -- CRasterizer.
//
// The triangle-soup scenes and yaw/pitch camera started from the PPTGames 3D
// Engine; the 11-step light ramps, banded fog and "empty" depth clear from
// DVZ_Tech_1 by O. Shumakov.
//
// PS1 side: 320x240, vertices snapped to whole pixels, affine texturing,
// screen-door transparency for water.  NES side: the frame is quantised to a
// 54-colour palette with a 4x4 Bayer matrix.
#include "render.h"
#include <string.h>

static const TInt KBayer[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
const TReal32 KNear = 0.06f;
const TReal32 KHFov = 74.0f;

void TCamera::Set(const TVec3& aPos, TReal32 aYaw, TReal32 aPitch)
    {
    iPos = aPos; iYaw = aYaw; iPitch = aPitch;
    TReal32 cy = cosf(aYaw), sy = sinf(aYaw), cp = cosf(aPitch), sp = sinf(aPitch);
    iFwd = TVec3(sy * cp, sp, cy * cp);
    iRight = TVec3(cy, 0, -sy);
    iUp = iFwd.Cross(iRight);
    }

CRasterizer* CRasterizer::NewL(const TPalette& aPal)
    {
    CRasterizer* self = new (ELeave) CRasterizer(aPal);
    CleanupStack::PushL(self);
    self->ConstructL();
    CleanupStack::Pop(1);
    return self;
    }

void CRasterizer::ConstructL()
    {
    iColour = static_cast<TUint32*>(User::AllocZL(KScreenW * KScreenH * sizeof(TUint32)));
    iDepth = static_cast<TReal32*>(User::AllocZL(KScreenW * KScreenH * sizeof(TReal32)));
    iFocal = (KScreenW * 0.5f) / tanf(KHFov * 0.5f * KPi / 180.0f);
    iFog = Rgb(0, 0, 0); iFogNear = 4; iFogFar = 20; iGlobalLight = 1.0f;
    iTint[0] = iTint[1] = iTint[2] = 1.0f;
    }

CRasterizer::~CRasterizer()
    {
    User::Free(iColour);
    User::Free(iDepth);
    }

void CRasterizer::BeginFrame(TUint32 aClear)
    {
    for (TInt i = 0; i < KScreenW * KScreenH; i++) { iColour[i] = aClear; iDepth[i] = 0.0f; }
    }

void CRasterizer::SetCamera(const TCamera& aCam) { iCam = aCam; }
void CRasterizer::SetFog(TUint32 aColour, TReal32 aNear, TReal32 aFar) { iFog = aColour; iFogNear = aNear; iFogFar = aFar; }

inline TUint32 CRasterizer::Shade(TUint32 aTexel, TReal32 aLr, TReal32 aLg, TReal32 aLb, TReal32 aDepth, TInt aX, TInt aY) const
    {
    // light: each channel quantised to the 11-step ramp, the Bayer cell nudging the threshold
    TReal32 t = (KBayer[((aY & 3) << 2) | (aX & 3)] + 0.5f) / 16.0f - 0.5f;
    const TReal32 k = (KRampSteps - 1), n = t * 0.9f + 0.5f;
    TReal32 qr = floorf(aLr * iGlobalLight * iTint[0] * k + n) / k;
    TReal32 qg = floorf(aLg * iGlobalLight * iTint[1] * k + n) / k;
    TReal32 qb = floorf(aLb * iGlobalLight * iTint[2] * k + n) / k;
    if (qr < 0) qr = 0;
    if (qg < 0) qg = 0;
    if (qb < 0) qb = 0;
    TInt r = (TInt)(RedOf(aTexel) * qr), g = (TInt)(GreenOf(aTexel) * qg), b = (TInt)(BlueOf(aTexel) * qb);
    // fog: in 8 bands, like DVZ's distance colour steps
    TReal32 f = (aDepth - iFogNear) / (iFogFar - iFogNear);
    if (f > 0)
        {
        f = floorf(Min(f, 1.0f) * 8.0f + t * 0.9f + 0.5f) / 8.0f;
        f = Clamp(f, 0.0f, 1.0f);
        r += (TInt)((RedOf(iFog) - r) * f); g += (TInt)((GreenOf(iFog) - g) * f); b += (TInt)((BlueOf(iFog) - b) * f);
        }
    return Rgb(Clamp(r, 0, 255), Clamp(g, 0, 255), Clamp(b, 0, 255));
    }

void CRasterizer::DrawTriangle(const TVertex* aV, const RImage& aTex, TInt aFlags)
    {
    // to view space
    TReal32 vx[4], vy[4], vz[4], vu[4], vv[4], vl[12];
    TInt behind = 0;
    for (TInt i = 0; i < 3; i++)
        {
        TVec3 d = aV[i].iPos - iCam.iPos;
        vx[i] = d.Dot(iCam.iRight); vy[i] = d.Dot(iCam.iUp); vz[i] = d.Dot(iCam.iFwd);
        vu[i] = aV[i].iU; vv[i] = aV[i].iV;
        for (TInt c = 0; c < 3; c++) vl[i * 3 + c] = (aFlags & ETriEmissive) ? 1.0f : aV[i].iL[c];
        if (vz[i] < KNear) behind++;
        }
    if (behind == 3) return;
    // trivial frustum reject (all three outside the same side plane)
    const TReal32 kx = (KScreenW * 0.5f + 2) / iFocal, ky = (KScreenH * 0.5f + 2) / iFocal;
    if (vx[0] > vz[0] * kx && vx[1] > vz[1] * kx && vx[2] > vz[2] * kx) return;
    if (vx[0] < -vz[0] * kx && vx[1] < -vz[1] * kx && vx[2] < -vz[2] * kx) return;
    if (vy[0] > vz[0] * ky && vy[1] > vz[1] * ky && vy[2] > vz[2] * ky) return;
    if (vy[0] < -vz[0] * ky && vy[1] < -vz[1] * ky && vy[2] < -vz[2] * ky) return;
    // near-plane clip (Sutherland-Hodgman against z = KNear) -> up to 4 vertices
    TReal32 cx[4], cy[4], cz[4], cu[4], cv[4], cl[12];
    TInt n = 0;
    for (TInt i = 0; i < 3; i++)
        {
        TInt j = (i + 1) % 3;
        TBool ini = vz[i] >= KNear, inj = vz[j] >= KNear;
        if (ini) { cx[n] = vx[i]; cy[n] = vy[i]; cz[n] = vz[i]; cu[n] = vu[i]; cv[n] = vv[i]; for (TInt c = 0; c < 3; c++) cl[n * 3 + c] = vl[i * 3 + c]; n++; }
        if (ini != inj)
            {
            TReal32 t = (KNear - vz[i]) / (vz[j] - vz[i]);
            cx[n] = Lerp(vx[i], vx[j], t); cy[n] = Lerp(vy[i], vy[j], t); cz[n] = KNear;
            cu[n] = Lerp(vu[i], vu[j], t); cv[n] = Lerp(vv[i], vv[j], t);
            for (TInt c = 0; c < 3; c++) cl[n * 3 + c] = Lerp(vl[i * 3 + c], vl[j * 3 + c], t);
            n++;
            }
        }
    if (n < 3) return;
    // project, snapping to whole pixels (PS1 GTE output was integer)
    TReal32 sx[4], sy[4], iz[4];
    for (TInt i = 0; i < n; i++)
        {
        TReal32 inv = 1.0f / cz[i];
        sx[i] = floorf(KScreenW * 0.5f + cx[i] * iFocal * inv + 0.5f);
        sy[i] = floorf(KScreenH * 0.5f - cy[i] * iFocal * inv + 0.5f);
        iz[i] = inv;
        }
    // back-face cull: front faces have negative signed area in y-down screen space
    TReal32 area = (sx[1] - sx[0]) * (sy[2] - sy[0]) - (sy[1] - sy[0]) * (sx[2] - sx[0]);
    if (area >= 0) return;
    for (TInt k = 1; k + 1 < n; k++)
        {
        TReal32 tx[3] = { sx[0], sx[k], sx[k + 1] }, ty[3] = { sy[0], sy[k], sy[k + 1] }, tz[3] = { iz[0], iz[k], iz[k + 1] };
        TReal32 tu[3] = { cu[0], cu[k], cu[k + 1] }, tv[3] = { cv[0], cv[k], cv[k + 1] };
        TReal32 tl[9];
        for (TInt c = 0; c < 3; c++) { tl[c] = cl[c]; tl[3 + c] = cl[k * 3 + c]; tl[6 + c] = cl[(k + 1) * 3 + c]; }
        RasterTri(tx, ty, tz, tu, tv, tl, aTex, aFlags);
        }
    }

void CRasterizer::RasterTri(const TReal32* aSx, const TReal32* aSy, const TReal32* aIz, const TReal32* aU, const TReal32* aV,
                            const TReal32* aL, const RImage& aTex, TInt aFlags)
    {
    TInt minx = (TInt)Min(aSx[0], Min(aSx[1], aSx[2])), maxx = (TInt)Max(aSx[0], Max(aSx[1], aSx[2]));
    TInt miny = (TInt)Min(aSy[0], Min(aSy[1], aSy[2])), maxy = (TInt)Max(aSy[0], Max(aSy[1], aSy[2]));
    minx = Max(minx, 0); miny = Max(miny, 0); maxx = Min(maxx, KScreenW - 1); maxy = Min(maxy, KScreenH - 1);
    if (minx > maxx || miny > maxy) return;
    TReal32 area = (aSx[1] - aSx[0]) * (aSy[2] - aSy[0]) - (aSy[1] - aSy[0]) * (aSx[2] - aSx[0]);
    if (area == 0) return;
    TReal32 inva = 1.0f / area;
    // edge function setup (pixel centres)
    TReal32 e0a = aSy[1] - aSy[2], e0b = aSx[2] - aSx[1];
    TReal32 e1a = aSy[2] - aSy[0], e1b = aSx[0] - aSx[2];
    TReal32 e2a = aSy[0] - aSy[1], e2b = aSx[1] - aSx[0];
    TReal32 px0 = minx + 0.5f, py0 = miny + 0.5f;
    TReal32 w0r = (px0 - aSx[1]) * e0a + (py0 - aSy[1]) * e0b;
    TReal32 w1r = (px0 - aSx[2]) * e1a + (py0 - aSy[2]) * e1b;
    TReal32 w2r = (px0 - aSx[0]) * e2a + (py0 - aSy[0]) * e2b;
    const TInt tw = aTex.iW, th = aTex.iH, mw = tw - 1, mh = th - 1;
    const TBool clamp = (aFlags & ETriClamp) != 0, water = (aFlags & ETriWater) != 0;
    for (TInt y = miny; y <= maxy; y++)
        {
        TReal32 w0 = w0r, w1 = w1r, w2 = w2r;
        TUint32* row = iColour + y * KScreenW;
        TReal32* drow = iDepth + y * KScreenW;
        for (TInt x = minx; x <= maxx; x++)
            {
            // area is negative for front faces, so inside means all edge values <= 0
            if (w0 <= 0 && w1 <= 0 && w2 <= 0)
                {
                TReal32 b0 = w0 * inva, b1 = w1 * inva, b2 = w2 * inva;
                TReal32 z = b0 * aIz[0] + b1 * aIz[1] + b2 * aIz[2];
                if (z > drow[x] && !(water && ((x + y) & 1)))
                    {
                    // affine (screen-linear) texture coordinates: the PS1 warp
                    TReal32 u = b0 * aU[0] + b1 * aU[1] + b2 * aU[2];
                    TReal32 v = b0 * aV[0] + b1 * aV[1] + b2 * aV[2];
                    TInt tx, ty;
                    if (clamp) { tx = Clamp((TInt)(u * tw), 0, mw); ty = Clamp((TInt)(v * th), 0, mh); }
                    else { tx = ((TInt)floorf(u * tw)) & mw; ty = ((TInt)floorf(v * th)) & mh; }
                    TUint32 t = aTex.iPix[ty * tw + tx];
                    if (IsOpaque(t))
                        {
                        TReal32 lr = b0 * aL[0] + b1 * aL[3] + b2 * aL[6];
                        TReal32 lg = b0 * aL[1] + b1 * aL[4] + b2 * aL[7];
                        TReal32 lb = b0 * aL[2] + b1 * aL[5] + b2 * aL[8];
                        row[x] = Shade(t, lr, lg, lb, 1.0f / z, x, y);
                        if (!water) drow[x] = z;
                        }
                    }
                }
            w0 += e0a; w1 += e1a; w2 += e2a;
            }
        w0r += e0b; w1r += e1b; w2r += e2b;
        }
    }

void CRasterizer::DrawBillboard(const TVec3& aBase, TReal32 aW, TReal32 aH, const RImage& aTex)
    {
    TVec3 d = aBase - iCam.iPos;
    TReal32 x = d.Dot(iCam.iRight), y = d.Dot(iCam.iUp), z = d.Dot(iCam.iFwd);
    if (z < 0.2f) return;
    TReal32 inv = 1.0f / z;
    // cylindrical billboard: vertical extent follows the camera's up vector projection
    TVec3 top = aBase + TVec3(0, aH, 0) - iCam.iPos;
    TReal32 ty = top.Dot(iCam.iUp), tz = top.Dot(iCam.iFwd);
    if (tz < 0.2f) return;
    TInt sx = (TInt)(KScreenW * 0.5f + x * iFocal * inv);
    TInt sy0 = (TInt)(KScreenH * 0.5f - y * iFocal * inv);
    TInt sy1 = (TInt)(KScreenH * 0.5f - ty * iFocal / tz);
    TInt hw = (TInt)(aW * 0.5f * iFocal * inv);
    TInt hgt = sy0 - sy1;
    if (hgt <= 0 || hw <= 0) return;
    for (TInt py = Max(sy1, 0); py < Min(sy0, KScreenH); py++)
        {
        TInt tyy = (py - sy1) * aTex.iH / hgt;
        for (TInt px = Max(sx - hw, 0); px < Min(sx + hw, KScreenW); px++)
            {
            TInt i = py * KScreenW + px;
            if (inv <= iDepth[i]) continue;
            TUint32 t = aTex.iPix[tyy * aTex.iW + (px - (sx - hw)) * aTex.iW / (2 * hw)];
            if (!IsOpaque(t)) continue;
            iColour[i] = Shade(t, 0.95f, 0.95f, 0.95f, z, px, py);
            iDepth[i] = inv;
            }
        }
    }

void CRasterizer::Blit(const RImage& aImg, TInt aX, TInt aY) { BlitScaled(aImg, aX, aY, aImg.iW, aImg.iH); }

void CRasterizer::BlitScaled(const RImage& aImg, TInt aX, TInt aY, TInt aW, TInt aH)
    {
    if (aW <= 0 || aH <= 0) return;
    for (TInt y = Max(aY, 0); y < Min(aY + aH, KScreenH); y++)
        {
        TInt sy = (y - aY) * aImg.iH / aH;
        for (TInt x = Max(aX, 0); x < Min(aX + aW, KScreenW); x++)
            {
            TUint32 c = aImg.iPix[sy * aImg.iW + (x - aX) * aImg.iW / aW];
            if (IsOpaque(c)) iColour[y * KScreenW + x] = c;
            }
        }
    }

void CRasterizer::Darken(TReal32 aAmount, TUint32 aTint)
    {
    aAmount = Clamp(aAmount, 0.0f, 1.0f);
    TInt a = (TInt)(aAmount * 256);
    for (TInt i = 0; i < KScreenW * KScreenH; i++)
        {
        TUint32 c = iColour[i];
        TInt r = RedOf(c) + (((RedOf(aTint) - RedOf(c)) * a) >> 8);
        TInt g = GreenOf(c) + (((GreenOf(aTint) - GreenOf(c)) * a) >> 8);
        TInt b = BlueOf(c) + (((BlueOf(aTint) - BlueOf(c)) * a) >> 8);
        iColour[i] = Rgb(r, g, b);
        }
    }

void CRasterizer::Ripple(TUint32 aTimeMs, TReal32 aAmp)
    {
    // LSD-style dream wobble: whole rows slide by a slow sine, in whole pixels (no filtering)
    TUint32 tmp[KScreenW];
    for (TInt y = 0; y < KScreenH; y++)
        {
        TInt s = (TInt)floorf(sinf(y * 0.085f + aTimeMs * 0.0021f) * aAmp + sinf(y * 0.023f - aTimeMs * 0.0007f) * aAmp * 0.6f + 0.5f);
        if (s == 0) continue;
        TUint32* row = iColour + y * KScreenW;
        for (TInt x = 0; x < KScreenW; x++) tmp[x] = row[Clamp(x - s, 0, KScreenW - 1)];
        Mem::Copy(row, tmp, sizeof(tmp));
        }
    }

void CRasterizer::Torch(TBool aLit, TInt aCx, TInt aCy, TUint32 aTimeMs)
    {
    // the beam of a cheap torch: a hard-ish disc with a dim halo; without it, near black
    TReal32 flick = 1.0f - 0.04f * (((aTimeMs / 70) * 2654435761u) >> 29) / 8.0f;
    TReal32 r0 = 44.0f * flick, r1 = 92.0f;
    for (TInt y = 0; y < KScreenH; y++)
        for (TInt x = 0; x < KScreenW; x++)
            {
            TReal32 k = 0.05f;
            if (aLit)
                {
                TReal32 dx = (TReal32)(x - aCx), dy = (TReal32)(y - aCy) * 1.15f;
                TReal32 d = sqrtf(dx * dx + dy * dy);
                if (d < r0) k = 1.0f;
                else if (d < r1) k = 0.05f + 0.95f * (1.0f - SmoothStep((d - r0) / (r1 - r0))) * 0.55f;
                }
            TUint32& c = iColour[y * KScreenW + x];
            // what the beam does not reach keeps a trace of blue: eyes adapting, not a void
            c = Rgb((TInt)(RedOf(c) * k), (TInt)(GreenOf(c) * k), Min(255, (TInt)(BlueOf(c) * k * 1.1f) + (k < 0.1f ? 3 : 0)));
            }
    }

void CRasterizer::Quantise(TInt aStrength)
    {
    for (TInt y = 0; y < KScreenH; y++)
        for (TInt x = 0; x < KScreenW; x++)
            {
            TUint32& c = iColour[y * KScreenW + x];
            TInt d = ((KBayer[((y & 3) << 2) | (x & 3)] * 2 + 1) - 16) * aStrength / 32;
            c = iPal.Nearest(RedOf(c) + d, GreenOf(c) + d, BlueOf(c) + d);
            }
    }

TBool CRasterizer::ScreenRay(TInt aSx, TInt aSy, TVec3& aDir) const
    {
    TReal32 dx = (aSx + 0.5f - KScreenW * 0.5f) / iFocal;
    TReal32 dy = -(aSy + 0.5f - KScreenH * 0.5f) / iFocal;
    aDir = (iCam.iFwd + iCam.iRight * dx + iCam.iUp * dy).Normalised();
    return ETrue;
    }
