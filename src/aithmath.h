// aithmath.h -- T-class vector maths.
#ifndef AITHMATH_H
#define AITHMATH_H
#include "e32def.h"
#include <math.h>

const TReal32 KPi = 3.14159265358979f;

class TVec3
    {
public:
    TVec3() : iX(0), iY(0), iZ(0) {}
    TVec3(TReal32 aX, TReal32 aY, TReal32 aZ) : iX(aX), iY(aY), iZ(aZ) {}
    TVec3 operator+(const TVec3& a) const { return TVec3(iX + a.iX, iY + a.iY, iZ + a.iZ); }
    TVec3 operator-(const TVec3& a) const { return TVec3(iX - a.iX, iY - a.iY, iZ - a.iZ); }
    TVec3 operator*(TReal32 s) const { return TVec3(iX * s, iY * s, iZ * s); }
    TReal32 Dot(const TVec3& a) const { return iX * a.iX + iY * a.iY + iZ * a.iZ; }
    // the PPT engine's ray/triangle code multiplied components here; this is the real cross product
    TVec3 Cross(const TVec3& a) const { return TVec3(iY * a.iZ - iZ * a.iY, iZ * a.iX - iX * a.iZ, iX * a.iY - iY * a.iX); }
    TReal32 Length() const { return sqrtf(Dot(*this)); }
    TVec3 Normalised() const { TReal32 l = Length(); return l > 1e-9f ? (*this) * (1.0f / l) : *this; }
public:
    TReal32 iX, iY, iZ;
    };

inline TReal32 Lerp(TReal32 a, TReal32 b, TReal32 t) { return a + (b - a) * t; }
inline TReal32 SmoothStep(TReal32 t) { t = Clamp(t, 0.0f, 1.0f); return t * t * (3 - 2 * t); }

#endif
