// level.h -- CLevel: one house, all of its floors.
#ifndef LEVEL_H
#define LEVEL_H
#include "e32base.h"
#include "f32file.h"
#include "aithmath.h"
#include "image.h"
#include "render.h"

const TInt KMaxGroups = 64;
const TInt KMaxFloors = 3;

class TTri { public: TVertex iV[3]; TInt iTex; TInt iGroup; TInt iFlags; };
class TSprite { public: TInt iTex; TVec3 iBase; TReal32 iW, iH; };
class TWallSeg { public: TReal32 iX0, iZ0, iX1, iZ1; TInt iGroup; };
class TSolid { public: TReal32 iX0, iZ0, iX1, iZ1; TInt iGroup; };
class TSwap { public: TInt iFrom, iTo; };
class TClickable { public: TBuf8<24> iId; TVec3 iMin, iMax; TReal32 iReach; TInt iTo; };

class TFloorData
    {
public:
    void Close() { iTris.Close(); iSprites.Close(); iWalls.Close(); iSolids.Close(); iObjs.Close(); }
    RArray<TTri> iTris;
    RArray<TSprite> iSprites;
    RArray<TWallSeg> iWalls;
    RArray<TSolid> iSolids;
    RArray<TClickable> iObjs;
    TReal32 iSpawnX, iSpawnZ, iSpawnYaw;
    };

NONSHARABLE_CLASS(CLevel) : public CBase
    {
public:
    static CLevel* NewL(RFs& aFs, TInt aLevel, const TPalette& aPal);
    ~CLevel();
    void Draw(CRasterizer& aR, TInt aFloor, TUint32 aTimeMs) const;
    void SetGroupVisible(const TDesC8& aName, TBool aVisible);
    void SetDream(TBool aDream);                 // swap wall/floor textures for their dream versions
    TBool GroupVisible(const TDesC8& aName) const;
    // collision: move a circle from aPos by aDelta, sliding along walls
    TVec3 Move(TInt aFloor, const TVec3& aPos, const TVec3& aDelta, TReal32 aRadius) const;
    // is a circle of aRadius at (aX, aZ) clear of every visible wall and solid?
    TBool IsFree(TInt aFloor, TReal32 aX, TReal32 aZ, TReal32 aRadius) const;
    // the nearest clear spot to aPos (spiral search); used whenever the game places the player
    TVec3 FindFreeSpot(TInt aFloor, const TVec3& aPos, TReal32 aRadius) const;
    // picking
    const TClickable* Pick(TInt aFloor, const TVec3& aOrg, const TVec3& aDir, TReal32& aT) const;
    TBool RayGeometry(TInt aFloor, const TVec3& aOrg, const TVec3& aDir, TReal32& aT, TVec3& aNormal) const;
    const TClickable* FindObj(TInt aFloor, const TDesC8& aId) const;
public:
    TInt iLevel;
    TInt iFloors;
    TInt iStartFloor;
    TReal32 iStorey;
    TUint32 iFog;
    TReal32 iFogNear, iFogFar;
    TFloorData iFloor[KMaxFloors];
    RArray<RImage> iTex;
    RArray<TInt> iTexMap;                        // indirection so the dream can swap textures
    RArray<TSwap> iSwaps;
private:
    void ConstructL(RFs& aFs, TInt aLevel, const TPalette& aPal);
    TInt GroupId(const TDesC8& aName);
    TInt FindGroup(const TDesC8& aName) const;
    TBool Hidden(TInt aGroup) const { return aGroup >= 0 && iHidden[aGroup]; }
private:
    TBuf8<24> iGroupName[KMaxGroups];
    TBool iHidden[KMaxGroups];
    TInt iGroupCount;
    };

// PPT engine Module3 intersect3D_RayTriangle, ported with its bugs fixed
// (it multiplied vector components instead of taking the cross product).
// Returns ETrue and the ray parameter in aT when the ray hits the triangle.
TBool RayTriangle(const TVec3& aOrg, const TVec3& aDir, const TVec3& aA, const TVec3& aB, const TVec3& aC, TReal32& aT);

#endif
