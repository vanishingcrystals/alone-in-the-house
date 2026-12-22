// e32def.h -- e32-lite: a small re-creation of the Symbian OS user library
// conventions.  The game is written the way Symbian C++ was written:
//
//   * no C++ exceptions, no RTTI, no STL (the build passes -fno-exceptions
//     -fno-rtti and never includes a standard container header)
//   * errors are "leaves" (User::Leave), caught by TRAP/TRAPD harnesses
//   * heap objects are C classes derived from CBase, built in two phases
//     (NewL / NewLC / ConstructL) and protected by the CleanupStack
//   * T classes are plain values, R classes own resource handles
//     (Open/Close), M classes are pure interfaces
//   * i = member, a = argument, K = constant, E = enum, L = may leave,
//     LC = leaves an object on the cleanup stack, D = deletes itself
//
// This is NOT the Symbian SDK.  It is an emulation written from scratch.
#ifndef E32DEF_H
#define E32DEF_H

#include <stddef.h>

typedef signed char        TInt8;
typedef unsigned char      TUint8;
typedef short int          TInt16;
typedef unsigned short int TUint16;
typedef int                TInt32;
typedef unsigned int       TUint32;
typedef long long          TInt64;
typedef unsigned long long TUint64;
typedef int                TInt;
typedef unsigned int       TUint;
typedef float              TReal32;
typedef double             TReal64;
typedef double             TReal;
typedef unsigned char      TText8;
typedef int                TBool;
typedef void               TAny;

enum TFalse { EFalse = 0 };
enum TTrue { ETrue = 1 };

// error codes (values follow the Symbian e32err.h numbering)
const TInt KErrNone = 0;
const TInt KErrNotFound = -1;
const TInt KErrGeneral = -2;
const TInt KErrNoMemory = -4;
const TInt KErrNotSupported = -5;
const TInt KErrArgument = -6;
const TInt KErrOverflow = -9;
const TInt KErrAlreadyExists = -11;
const TInt KErrPathNotFound = -12;
const TInt KErrCorrupt = -20;
const TInt KErrEof = -25;

const TInt KMaxTInt = 0x7FFFFFFF;
const TInt KMinTInt = (TInt)0x80000000;

#define __ASSERT_ALWAYS(c, p) do { if (!(c)) { p; } } while (0)
#ifdef _DEBUG
#define __ASSERT_DEBUG(c, p) __ASSERT_ALWAYS(c, p)
#else
#define __ASSERT_DEBUG(c, p) ((void)0)
#endif

#define IMPORT_C
#define EXPORT_C
#define NONSHARABLE_CLASS(x) class x
#define UNUSED(x) ((void)(x))

template <class T> inline T Min(T a, T b) { return a < b ? a : b; }
template <class T> inline T Max(T a, T b) { return a > b ? a : b; }
template <class T> inline T Abs(T a) { return a < 0 ? -a : a; }
template <class T> inline T Clamp(T a, T lo, T hi) { return a < lo ? lo : (a > hi ? hi : a); }

#endif
