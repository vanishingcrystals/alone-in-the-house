// level.cpp
#include "level.h"

_LIT8(KLevelDir, "assets/levels/level");
_LIT8(KTexDir, "assets/tex/");
_LIT8(KAifExt, ".aif");

CLevel* CLevel::NewL(RFs& aFs, TInt aLevel, const TPalette& aPal)
    {
    CLevel* self = new (ELeave) CLevel;
    CleanupStack::PushL(self);
    self->ConstructL(aFs, aLevel, aPal);
    CleanupStack::Pop(1);
    return self;
    }

CLevel::~CLevel()
    {
    for (TInt i = 0; i < iTex.Count(); i++) iTex[i].Close();
    iTex.Close(); iTexMap.Close(); iSwaps.Close();
    for (TInt f = 0; f < KMaxFloors; f++) iFloor[f].Close();
    }

TInt CLevel::FindGroup(const TDesC8& aName) const
    {
    if (aName.Length() == 1 && aName[0] == '-') return -1;
    for (TInt i = 0; i < iGroupCount; i++) if (iGroupName[i] == aName) return i;
    return KErrNotFound - 1;                      // -2: unknown, never hidden
    }

TInt CLevel::GroupId(const TDesC8& aName)
    {
    TInt g = FindGroup(aName);
    if (g >= 0 || g == -1) return g;
    if (iGroupCount >= KMaxGroups) User::Leave(KErrOverflow);
    iGroupName[iGroupCount].Copy(aName);
    return iGroupCount++;
    }

void CLevel::SetGroupVisible(const TDesC8& aName, TBool aVisible)
    {
    TInt g = FindGroup(aName);
    if (g >= 0) iHidden[g] = !aVisible;
    }

TBool CLevel::GroupVisible(const TDesC8& aName) const
    {
    TInt g = FindGroup(aName);
    return g < 0 || !iHidden[g];
    }

static TReal32 ReadReal(TLex8& aLex)
    {
    TReal32 v = 0;
    User::LeaveIfError(aLex.Val(v));
    return v;
    }
static TInt ReadInt(TLex8& aLex)
    {
    TInt v = 0;
    User::LeaveIfError(aLex.Val(v));
    return v;
    }

void CLevel::ConstructL(RFs& aFs, TInt aLevel, const TPalette& aPal)
    {
    iLevel = aLevel;
    TBuf8<64> name(KLevelDir);
    name.AppendNum(aLevel);
    name.Append(".lvl");
    HBufC8* buf = RFile::ReadAllLC(aFs, name);
    TLex8 lex(*buf);
    _LIT8(KMagic, "AITHLVL");
    if (lex.NextToken() != KMagic) User::Leave(KErrCorrupt);
    lex.SkipLine();
    TInt cur = 0;
    while (!lex.Eos())
        {
        TPtrC8 tok = lex.NextToken();
        if (tok.Length() == 0) break;
        TUint8 c0 = tok[0];
        if (tok.Length() == 1 && c0 == 'T')
            {
            TTri t;
            t.iTex = ReadInt(lex);
            t.iGroup = GroupId(lex.NextToken());
            t.iFlags = ReadInt(lex);
            for (TInt k = 0; k < 3; k++)
                {
                t.iV[k].iPos.iX = ReadReal(lex); t.iV[k].iPos.iY = ReadReal(lex); t.iV[k].iPos.iZ = ReadReal(lex);
                t.iV[k].iU = ReadReal(lex); t.iV[k].iV = ReadReal(lex);
                t.iV[k].iL[0] = ReadReal(lex); t.iV[k].iL[1] = ReadReal(lex); t.iV[k].iL[2] = ReadReal(lex);
                }
            // decal quads carry 0..1 UVs; clamp them so edges do not wrap
            TBool unit = ETrue;
            for (TInt k = 0; k < 3; k++)
                if (t.iV[k].iU < -0.001f || t.iV[k].iU > 1.001f || t.iV[k].iV < -0.001f || t.iV[k].iV > 1.001f) unit = EFalse;
            if (unit && (t.iFlags & ETriAnimated) == 0) t.iFlags |= ETriClamp;
            iFloor[cur].iTris.AppendL(t);
            continue;
            }
        _LIT8(KLevel, "LEVEL"); _LIT8(KStorey, "STOREY"); _LIT8(KFog, "FOG"); _LIT8(KStart, "START");
        _LIT8(KFloors, "FLOORS"); _LIT8(KTex, "TEX"); _LIT8(KHide, "HIDE"); _LIT8(KFloor, "FLOOR");
        _LIT8(KSpawn, "SPAWN"); _LIT8(KSprite, "SPRITE"); _LIT8(KWall, "WALL"); _LIT8(KSolidTok, "SOLID");
        _LIT8(KObj, "OBJ"); _LIT8(KEnd, "END"); _LIT8(KSwap, "SWAP");
        if (tok == KLevel) ReadInt(lex);
        else if (tok == KStorey) iStorey = ReadReal(lex);
        else if (tok == KFog)
            {
            TInt r = ReadInt(lex), g = ReadInt(lex), b = ReadInt(lex);
            iFog = Rgb(r, g, b);
            iFogNear = ReadReal(lex); iFogFar = ReadReal(lex);
            }
        else if (tok == KStart) iStartFloor = ReadInt(lex);
        else if (tok == KFloors) iFloors = Min(ReadInt(lex), KMaxFloors);
        else if (tok == KTex)
            {
            TInt idx = ReadInt(lex);
            TPtrC8 tn = lex.NextToken();
            if (idx != iTex.Count()) User::Leave(KErrCorrupt);
            TBuf8<96> path(KTexDir); path.Append(tn); path.Append(KAifExt);
            RImage img;
            img.LoadL(aFs, path, aPal);
            iTex.AppendL(img);
            iTexMap.AppendL(idx);
            }
        else if (tok == KSwap)
            {
            TSwap w; w.iFrom = ReadInt(lex); w.iTo = ReadInt(lex);
            iSwaps.AppendL(w);
            }
        else if (tok == KHide) { TInt g = GroupId(lex.NextToken()); if (g >= 0) iHidden[g] = ETrue; }
        else if (tok == KFloor) { cur = ReadInt(lex); if (cur < 0 || cur >= KMaxFloors) User::Leave(KErrCorrupt); }
        else if (tok == KSpawn) { iFloor[cur].iSpawnX = ReadReal(lex); iFloor[cur].iSpawnZ = ReadReal(lex); iFloor[cur].iSpawnYaw = ReadReal(lex); }
        else if (tok == KSprite)
            {
            TSprite s; s.iTex = ReadInt(lex);
            s.iBase.iX = ReadReal(lex); s.iBase.iY = ReadReal(lex); s.iBase.iZ = ReadReal(lex);
            s.iW = ReadReal(lex); s.iH = ReadReal(lex);
            iFloor[cur].iSprites.AppendL(s);
            }
        else if (tok == KWall)
            {
            TWallSeg w; w.iX0 = ReadReal(lex); w.iZ0 = ReadReal(lex); w.iX1 = ReadReal(lex); w.iZ1 = ReadReal(lex);
            w.iGroup = GroupId(lex.NextToken());
            iFloor[cur].iWalls.AppendL(w);
            }
        else if (tok == KSolidTok)
            {
            TSolid s; s.iX0 = ReadReal(lex); s.iZ0 = ReadReal(lex); s.iX1 = ReadReal(lex); s.iZ1 = ReadReal(lex);
            s.iGroup = GroupId(lex.NextToken());
            iFloor[cur].iSolids.AppendL(s);
            }
        else if (tok == KObj)
            {
            TClickable o;
            o.iId.Copy(lex.NextToken());
            o.iMin.iX = ReadReal(lex); o.iMin.iY = ReadReal(lex); o.iMin.iZ = ReadReal(lex);
            o.iMax.iX = ReadReal(lex); o.iMax.iY = ReadReal(lex); o.iMax.iZ = ReadReal(lex);
            o.iReach = ReadReal(lex); o.iTo = ReadInt(lex);
            iFloor[cur].iObjs.AppendL(o);
            }
        else if (tok == KEnd) break;
        else lex.SkipLine();
        }
    CleanupStack::PopAndDestroy(1);
    if (iFloors <= 0 || iTex.Count() == 0) User::Leave(KErrCorrupt);
    }

void CLevel::Draw(CRasterizer& aR, TInt aFloor, TUint32 aTimeMs) const
    {
    const TFloorData& f = iFloor[aFloor];
    TInt frame = (aTimeMs / 125) & 7;        // 8 fps texture animation, like DVZ's water pattern
    // opaque first, water last (it is screen-door transparent and does not write depth)
    for (TInt pass = 0; pass < 2; pass++)
        for (TInt i = 0; i < f.iTris.Count(); i++)
            {
            const TTri& t = f.iTris[i];
            if (Hidden(t.iGroup)) continue;
            TBool water = (t.iFlags & ETriWater) != 0;
            if (water != (pass == 1)) continue;
            TInt base = iTexMap[t.iTex];
            TInt tex = base + ((t.iFlags & ETriAnimated) ? frame : 0);
            if (tex >= iTex.Count()) tex = base;
            aR.DrawTriangle(t.iV, iTex[tex], t.iFlags);
            }
    for (TInt i = 0; i < f.iSprites.Count(); i++)
        {
        const TSprite& s = f.iSprites[i];
        aR.DrawBillboard(s.iBase, s.iW, s.iH, iTex[iTexMap[s.iTex]]);
        }
    }

void CLevel::SetDream(TBool aDream)
    {
    for (TInt i = 0; i < iTexMap.Count(); i++) iTexMap[i] = i;
    if (!aDream) return;
    for (TInt i = 0; i < iSwaps.Count(); i++)
        if (iSwaps[i].iFrom < iTexMap.Count() && iSwaps[i].iTo < iTex.Count()) iTexMap[iSwaps[i].iFrom] = iSwaps[i].iTo;
    }

TVec3 CLevel::Move(TInt aFloor, const TVec3& aPos, const TVec3& aDelta, TReal32 aRadius) const
    {
    const TFloorData& f = iFloor[aFloor];
    TVec3 p = aPos + aDelta;
    for (TInt iter = 0; iter < 3; iter++)
        {
        for (TInt i = 0; i < f.iWalls.Count(); i++)
            {
            const TWallSeg& w = f.iWalls[i];
            if (Hidden(w.iGroup)) continue;
            TReal32 dx = w.iX1 - w.iX0, dz = w.iZ1 - w.iZ0;
            TReal32 len2 = dx * dx + dz * dz;
            TReal32 t = len2 > 0 ? ((p.iX - w.iX0) * dx + (p.iZ - w.iZ0) * dz) / len2 : 0;
            t = Clamp(t, 0.0f, 1.0f);
            TReal32 cx = w.iX0 + dx * t - p.iX, cz = w.iZ0 + dz * t - p.iZ;
            TReal32 d2 = cx * cx + cz * cz;
            if (d2 < aRadius * aRadius && d2 > 1e-10f)
                {
                TReal32 d = sqrtf(d2), push = aRadius - d;
                p.iX -= cx / d * push; p.iZ -= cz / d * push;
                }
            }
        for (TInt i = 0; i < f.iSolids.Count(); i++)
            {
            const TSolid& s = f.iSolids[i];
            if (Hidden(s.iGroup)) continue;
            TReal32 cx = Clamp(p.iX, s.iX0, s.iX1), cz = Clamp(p.iZ, s.iZ0, s.iZ1);
            TReal32 dx = p.iX - cx, dz = p.iZ - cz, d2 = dx * dx + dz * dz;
            if (d2 < aRadius * aRadius)
                {
                if (d2 > 1e-10f) { TReal32 d = sqrtf(d2); p.iX = cx + dx / d * aRadius; p.iZ = cz + dz / d * aRadius; }
                else
                    {
                    // centre is inside the rectangle: leave by the shortest way out
                    // (refusing the move would freeze anyone placed inside furniture)
                    TReal32 l = p.iX - s.iX0, r = s.iX1 - p.iX, b = p.iZ - s.iZ0, t = s.iZ1 - p.iZ;
                    TReal32 m = Min(Min(l, r), Min(b, t));
                    if (m == l) p.iX = s.iX0 - aRadius;
                    else if (m == r) p.iX = s.iX1 + aRadius;
                    else if (m == b) p.iZ = s.iZ0 - aRadius;
                    else p.iZ = s.iZ1 + aRadius;
                    }
                }
            }
        }
    return p;
    }

TBool CLevel::IsFree(TInt aFloor, TReal32 aX, TReal32 aZ, TReal32 aRadius) const
    {
    const TFloorData& f = iFloor[aFloor];
    TReal32 r2 = aRadius * aRadius;
    for (TInt i = 0; i < f.iWalls.Count(); i++)
        {
        const TWallSeg& w = f.iWalls[i];
        if (Hidden(w.iGroup)) continue;
        TReal32 dx = w.iX1 - w.iX0, dz = w.iZ1 - w.iZ0, len2 = dx * dx + dz * dz;
        TReal32 t = len2 > 0 ? Clamp(((aX - w.iX0) * dx + (aZ - w.iZ0) * dz) / len2, 0.0f, 1.0f) : 0;
        TReal32 cx = w.iX0 + dx * t - aX, cz = w.iZ0 + dz * t - aZ;
        if (cx * cx + cz * cz < r2) return EFalse;
        }
    for (TInt i = 0; i < f.iSolids.Count(); i++)
        {
        const TSolid& s = f.iSolids[i];
        if (Hidden(s.iGroup)) continue;
        TReal32 cx = Clamp(aX, s.iX0, s.iX1) - aX, cz = Clamp(aZ, s.iZ0, s.iZ1) - aZ;
        if (cx * cx + cz * cz < r2) return EFalse;
        }
    return ETrue;
    }

TVec3 CLevel::FindFreeSpot(TInt aFloor, const TVec3& aPos, TReal32 aRadius) const
    {
    if (IsFree(aFloor, aPos.iX, aPos.iZ, aRadius)) return aPos;
    for (TInt ring = 1; ring <= 80; ring++)            // out to 4 m in 5 cm steps
        {
        TReal32 rr = ring * 0.05f;
        for (TInt k = 0; k < 32; k++)
            {
            TReal32 a = k * (2 * KPi / 32);
            TReal32 x = aPos.iX + cosf(a) * rr, z = aPos.iZ + sinf(a) * rr;
            if (IsFree(aFloor, x, z, aRadius)) return TVec3(x, aPos.iY, z);
            }
        }
    return aPos;
    }

TBool RayTriangle(const TVec3& aOrg, const TVec3& aDir, const TVec3& aA, const TVec3& aB, const TVec3& aC, TReal32& aT)
    {
    const TReal32 KSmall = 1e-8f;
    TVec3 u = aB - aA, v = aC - aA;
    TVec3 n = u.Cross(v);
    if (n.iX == 0 && n.iY == 0 && n.iZ == 0) return EFalse;   // degenerate
    TVec3 w0 = aOrg - aA;
    TReal32 a = -n.Dot(w0), b = n.Dot(aDir);
    if (Abs(b) < KSmall) return EFalse;                       // parallel
    TReal32 r = a / b;
    if (r < 0) return EFalse;                                  // behind the eye
    TVec3 I = aOrg + aDir * r;
    TReal32 uu = u.Dot(u), uv = u.Dot(v), vv = v.Dot(v);
    TVec3 w = I - aA;
    TReal32 wu = w.Dot(u), wv = w.Dot(v), D = uv * uv - uu * vv;
    TReal32 s = (uv * wv - vv * wu) / D;
    if (s < 0 || s > 1) return EFalse;
    TReal32 t = (uv * wu - uu * wv) / D;
    if (t < 0 || s + t > 1) return EFalse;
    aT = r;
    return ETrue;
    }

TBool CLevel::RayGeometry(TInt aFloor, const TVec3& aOrg, const TVec3& aDir, TReal32& aT, TVec3& aNormal) const
    {
    const TFloorData& f = iFloor[aFloor];
    TBool hit = EFalse;
    TReal32 best = 1e9f;
    for (TInt i = 0; i < f.iTris.Count(); i++)
        {
        const TTri& t = f.iTris[i];
        if (Hidden(t.iGroup) || (t.iFlags & ETriWater)) continue;
        TReal32 r;
        if (RayTriangle(aOrg, aDir, t.iV[0].iPos, t.iV[1].iPos, t.iV[2].iPos, r) && r < best)
            {
            best = r; hit = ETrue;
            aNormal = (t.iV[1].iPos - t.iV[0].iPos).Cross(t.iV[2].iPos - t.iV[0].iPos).Normalised();
            }
        }
    aT = best;
    if (hit && aNormal.Dot(aDir) > 0) aNormal = aNormal * -1.0f;
    return hit;
    }

const TClickable* CLevel::Pick(TInt aFloor, const TVec3& aOrg, const TVec3& aDir, TReal32& aT) const
    {
    const TFloorData& f = iFloor[aFloor];
    const TClickable* best = 0;
    TReal32 bt = 1e9f;
    for (TInt i = 0; i < f.iObjs.Count(); i++)
        {
        const TClickable& o = f.iObjs[i];
        // slab test
        TReal32 t0 = 0, t1 = 1e9f;
        const TReal32* mn = &o.iMin.iX; const TReal32* mx = &o.iMax.iX;
        const TReal32* org = &aOrg.iX; const TReal32* dir = &aDir.iX;
        TBool miss = EFalse;
        for (TInt k = 0; k < 3 && !miss; k++)
            {
            if (Abs(dir[k]) < 1e-9f) { if (org[k] < mn[k] || org[k] > mx[k]) miss = ETrue; continue; }
            TReal32 a = (mn[k] - org[k]) / dir[k], b = (mx[k] - org[k]) / dir[k];
            if (a > b) { TReal32 tmp = a; a = b; b = tmp; }
            t0 = Max(t0, a); t1 = Min(t1, b);
            if (t0 > t1) miss = ETrue;
            }
        if (miss || t0 > o.iReach) continue;
        // a small thing lying on a big one (a page on a bed) is inside the big one's box:
        // when one box holds the other, the smaller is what you meant
        if (best)
            {
            const TReal32 e = 0.12f;
            TBool oInBest = o.iMin.iX >= best->iMin.iX - e && o.iMax.iX <= best->iMax.iX + e && o.iMin.iY >= best->iMin.iY - e &&
                            o.iMax.iY <= best->iMax.iY + e && o.iMin.iZ >= best->iMin.iZ - e && o.iMax.iZ <= best->iMax.iZ + e;
            TBool bestInO = best->iMin.iX >= o.iMin.iX - e && best->iMax.iX <= o.iMax.iX + e && best->iMin.iY >= o.iMin.iY - e &&
                            best->iMax.iY <= o.iMax.iY + e && best->iMin.iZ >= o.iMin.iZ - e && best->iMax.iZ <= o.iMax.iZ + e;
            if (bestInO) continue;
            if (oInBest) { bt = t0; best = &o; continue; }
            }
        if (t0 < bt) { bt = t0; best = &o; }
        }
    aT = bt;
    return best;
    }

const TClickable* CLevel::FindObj(TInt aFloor, const TDesC8& aId) const
    {
    const TFloorData& f = iFloor[aFloor];
    for (TInt i = 0; i < f.iObjs.Count(); i++) if (f.iObjs[i].iId == aId) return &f.iObjs[i];
    return 0;
    }
