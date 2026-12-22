// render.h -- CRasterizer: the software renderer.
#ifndef RENDER_H
#define RENDER_H
#include "e32base.h"
#include "aithmath.h"
#include "image.h"

const TInt KScreenW = 320;
const TInt KScreenH = 240;
const TInt KRampSteps = 11;          // DVZ_Tech_1's RAMP_SIZE: 11 light levels per colour

enum TTriFlags { ETriEmissive = 1, ETriAnimated = 4, ETriWater = 8, ETriClamp = 16 };

class TVertex
    {
public:
    TVec3 iPos;
    TReal32 iU, iV;
    TReal32 iL[3];                     // baked RGB light (PS1 Gouraud vertex colour)
    };

class TCamera
    {
public:
    void Set(const TVec3& aPos, TReal32 aYaw, TReal32 aPitch);
    TVec3 iPos, iFwd, iRight, iUp;
    TReal32 iYaw, iPitch;
    };

NONSHARABLE_CLASS(CRasterizer) : public CBase
    {
public:
    static CRasterizer* NewL(const TPalette& aPal);
    ~CRasterizer();
    void BeginFrame(TUint32 aClear);
    void SetCamera(const TCamera& aCam);
    void SetFog(TUint32 aColour, TReal32 aNear, TReal32 aFar);
    void SetGlobalLight(TReal32 aScale) { iGlobalLight = aScale; }
    void SetTint(TReal32 aR, TReal32 aG, TReal32 aB) { iTint[0] = aR; iTint[1] = aG; iTint[2] = aB; }
    void DrawTriangle(const TVertex* aV, const RImage& aTex, TInt aFlags);
    void DrawBillboard(const TVec3& aBase, TReal32 aW, TReal32 aH, const RImage& aTex);
    // screen-space helpers (no depth)
    void Blit(const RImage& aImg, TInt aX, TInt aY);
    void BlitScaled(const RImage& aImg, TInt aX, TInt aY, TInt aW, TInt aH);
    void Darken(TReal32 aAmount, TUint32 aTint);
    void Ripple(TUint32 aTimeMs, TReal32 aAmp);       // the house asleep: rows drift sideways
    void Torch(TBool aLit, TInt aCx, TInt aCy, TUint32 aTimeMs);   // unlit rooms: a beam or nothing
    void Quantise(TInt aStrength);                     // NES palette + 4x4 Bayer
    TBool ScreenRay(TInt aSx, TInt aSy, TVec3& aDir) const;
    inline TUint32* Pixels() { return iColour; }
    inline TReal32 Focal() const { return iFocal; }
private:
    CRasterizer(const TPalette& aPal) : iPal(aPal) {}
    void ConstructL();
    void RasterTri(const TReal32* aSx, const TReal32* aSy, const TReal32* aIz, const TReal32* aU, const TReal32* aV,
                   const TReal32* aL, const RImage& aTex, TInt aFlags);
    inline TUint32 Shade(TUint32 aTexel, TReal32 aLr, TReal32 aLg, TReal32 aLb, TReal32 aDepth, TInt aX, TInt aY) const;
private:
    const TPalette& iPal;
    TUint32* iColour;
    TReal32* iDepth;                   // 1/z, 0 = empty (DVZ: EMPTY_Z)
    TCamera iCam;
    TReal32 iFocal;
    TUint32 iFog;
    TReal32 iFogNear, iFogFar;
    TReal32 iGlobalLight;
    TReal32 iTint[3];
    };

#endif
