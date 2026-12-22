// e32std.cpp -- implementation of the e32-lite user library.
#include "e32base.h"
#include "f32file.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <windows.h>

const TLeave ELeave = TLeave();

// ------------------------------------------------------------------ User
static TTrapFrame* gTrapTop = 0;

void TTrapHandler::Push(TTrapFrame& aFrame)
    {
    aFrame.iCleanupLevel = CleanupStack::Level();
    aFrame.iPrev = gTrapTop;
    gTrapTop = &aFrame;
    }
void TTrapHandler::Pop(TTrapFrame& aFrame) { gTrapTop = aFrame.iPrev; }
TTrapFrame* TTrapHandler::Top() { return gTrapTop; }

void User::Leave(TInt aReason)
    {
    TTrapFrame* f = gTrapTop;
    if (!f)
        User::Panic("USER-LEAVE-NO-TRAP", aReason);
    CleanupStack::UnwindTo(f->iCleanupLevel);
    if (aReason == KErrNone) aReason = KErrGeneral;   // a leave always carries an error
    longjmp(f->iJmp, aReason);
    }
void User::LeaveIfError(TInt aReason) { if (aReason < 0) User::Leave(aReason); }
TAny* User::LeaveIfNull(TAny* aPtr) { if (!aPtr) User::Leave(KErrNoMemory); return aPtr; }
void User::LeaveNoMemory() { User::Leave(KErrNoMemory); }
void User::Panic(const char* aCategory, TInt aReason)
    {
    fprintf(stderr, "PANIC %s %d\n", aCategory, aReason);
    char msg[160];
    _snprintf(msg, sizeof(msg), "%s %d", aCategory, aReason);
    MessageBoxA(0, msg, "ALONE IN THE HOUSE - panic", MB_OK | MB_ICONERROR);
    exit(3);
    }
TAny* User::Alloc(TInt aSize) { return malloc(aSize > 0 ? aSize : 1); }
TAny* User::AllocL(TInt aSize) { return User::LeaveIfNull(User::Alloc(aSize)); }
TAny* User::AllocZL(TInt aSize) { TAny* p = User::AllocL(aSize); memset(p, 0, aSize); return p; }
TAny* User::ReAlloc(TAny* aPtr, TInt aSize) { return realloc(aPtr, aSize > 0 ? aSize : 1); }
void User::Free(TAny* aPtr) { free(aPtr); }
void User::FillZ(TAny* aPtr, TInt aLength) { memset(aPtr, 0, aLength); }
void User::Copy(TAny* aTrg, const TAny* aSrc, TInt aLength) { memmove(aTrg, aSrc, aLength); }
void Mem::Fill(TAny* aTrg, TInt aLength, TUint8 aChar) { memset(aTrg, aChar, aLength); }
TInt Mem::Compare(const TUint8* aL, TInt aLL, const TUint8* aR, TInt aRL)
    {
    TInt n = Min(aLL, aRL);
    TInt c = memcmp(aL, aR, n);
    return c ? c : aLL - aRL;
    }

TUint32 User::NTickCount()
    {
    static LARGE_INTEGER freq, start;
    static TBool init = EFalse;
    if (!init) { QueryPerformanceFrequency(&freq); QueryPerformanceCounter(&start); init = ETrue; }
    LARGE_INTEGER now; QueryPerformanceCounter(&now);
    return (TUint32)((now.QuadPart - start.QuadPart) * 1000 / freq.QuadPart);
    }

// ------------------------------------------------------------------ CBase
CBase::CBase() {}
CBase::~CBase() {}
TAny* CBase::operator new(size_t aSize, TLeave)
    {
    TAny* p = User::AllocL((TInt)aSize);
    memset(p, 0, aSize);
    return p;
    }
TAny* CBase::operator new(size_t aSize) throw()
    {
    TAny* p = malloc(aSize);
    if (p) memset(p, 0, aSize);
    return p;
    }
void CBase::operator delete(TAny* aPtr) { free(aPtr); }

// ------------------------------------------------------------------ cleanup stack
const TInt KCleanupStackSize = 256;
static TCleanupItem* gCleanup = 0;
static TInt gCleanupLevel = 0;

static void DeleteCBase(TAny* aPtr) { delete static_cast<CBase*>(aPtr); }

static void CleanupPush(TCleanupItem aItem)
    {
    if (!gCleanup)
        {
        gCleanup = static_cast<TCleanupItem*>(malloc(sizeof(TCleanupItem) * KCleanupStackSize));
        if (!gCleanup) User::Panic("E32USER-CBase", 66);
        }
    if (gCleanupLevel >= KCleanupStackSize)
        {
        // as on Symbian, the item is cleaned up before the leave so nothing leaks
        aItem.iOperation(aItem.iPtr);
        User::Leave(KErrNoMemory);
        }
    gCleanup[gCleanupLevel++] = aItem;
    }
void CleanupStack::PushL(CBase* aPtr) { CleanupPush(TCleanupItem(DeleteCBase, aPtr)); }
void CleanupStack::PushL(TAny* aPtr) { CleanupPush(TCleanupItem(User::Free, aPtr)); }
void CleanupStack::PushL(TCleanupItem aItem) { CleanupPush(aItem); }
void CleanupStack::Pop() { Pop(1); }
void CleanupStack::Pop(TInt aCount)
    {
    __ASSERT_ALWAYS(aCount <= gCleanupLevel, User::Panic("E32USER-CBase", 63));
    gCleanupLevel -= aCount;
    }
void CleanupStack::PopAndDestroy() { PopAndDestroy(1); }
void CleanupStack::PopAndDestroy(TInt aCount)
    {
    __ASSERT_ALWAYS(aCount <= gCleanupLevel, User::Panic("E32USER-CBase", 64));
    while (aCount-- > 0)
        {
        TCleanupItem& it = gCleanup[--gCleanupLevel];
        it.iOperation(it.iPtr);
        }
    }
TInt CleanupStack::Level() { return gCleanupLevel; }
void CleanupStack::UnwindTo(TInt aLevel)
    {
    while (gCleanupLevel > aLevel)
        {
        TCleanupItem& it = gCleanup[--gCleanupLevel];
        it.iOperation(it.iPtr);
        }
    }

// ------------------------------------------------------------------ RArray
TInt RArrayBase::DoReserve(TInt aCount)
    {
    if (aCount <= iAlloc) return KErrNone;
    TUint8* p = static_cast<TUint8*>(User::ReAlloc(iEntries, aCount * iEntrySize));
    if (!p) return KErrNoMemory;
    iEntries = p; iAlloc = aCount;
    return KErrNone;
    }
TInt RArrayBase::DoAppend(const TAny* aEntry)
    {
    if (iCount == iAlloc)
        {
        TInt err = DoReserve(iAlloc ? iAlloc * 2 : 8);
        if (err != KErrNone) return err;
        }
    memcpy(iEntries + iCount * iEntrySize, aEntry, iEntrySize);
    iCount++;
    return KErrNone;
    }
TAny* RArrayBase::DoAt(TInt aIndex) const
    {
    __ASSERT_ALWAYS(aIndex >= 0 && aIndex < iCount, User::Panic("USER-ARRAY", 130));
    return iEntries + aIndex * iEntrySize;
    }
void RArrayBase::DoRemove(TInt aIndex)
    {
    __ASSERT_ALWAYS(aIndex >= 0 && aIndex < iCount, User::Panic("USER-ARRAY", 130));
    memmove(iEntries + aIndex * iEntrySize, iEntries + (aIndex + 1) * iEntrySize, (iCount - aIndex - 1) * iEntrySize);
    iCount--;
    }
void RArrayBase::DoClose() { User::Free(iEntries); iEntries = 0; iCount = iAlloc = 0; }

// ------------------------------------------------------------------ descriptors
TInt TDesC8::Compare(const TDesC8& aDes) const { return Mem::Compare(Ptr(), iLength, aDes.Ptr(), aDes.Length()); }
TInt TDesC8::Find(const TDesC8& aDes) const
    {
    for (TInt i = 0; i + aDes.Length() <= iLength; i++)
        if (memcmp(Ptr() + i, aDes.Ptr(), aDes.Length()) == 0) return i;
    return KErrNotFound;
    }
TInt TDesC8::Locate(TUint8 aChar) const
    {
    for (TInt i = 0; i < iLength; i++) if (Ptr()[i] == aChar) return i;
    return KErrNotFound;
    }
TPtrC8 TDesC8::Left(TInt aLength) const { return TPtrC8(Ptr(), Min(aLength, iLength)); }
TPtrC8 TDesC8::Mid(TInt aPos) const { return TPtrC8(Ptr() + aPos, iLength - aPos); }
TPtrC8 TDesC8::Mid(TInt aPos, TInt aLength) const { return TPtrC8(Ptr() + aPos, aLength); }

void TDes8::SetLength(TInt aLength)
    {
    __ASSERT_ALWAYS(aLength <= iMaxLength, User::Panic("USER", 23));
    iLength = aLength;
    }
void TDes8::Copy(const TDesC8& aDes)
    {
    __ASSERT_ALWAYS(aDes.Length() <= iMaxLength, User::Panic("USER", 11));
    memmove(WPtr(), aDes.Ptr(), aDes.Length());
    iLength = aDes.Length();
    }
void TDes8::Copy(const char* aZ) { Copy(TPtrC8((const TUint8*)aZ, (TInt)strlen(aZ))); }
void TDes8::Append(const TDesC8& aDes)
    {
    __ASSERT_ALWAYS(iLength + aDes.Length() <= iMaxLength, User::Panic("USER", 11));
    memmove(WPtr() + iLength, aDes.Ptr(), aDes.Length());
    iLength += aDes.Length();
    }
void TDes8::Append(const char* aZ) { Append(TPtrC8((const TUint8*)aZ, (TInt)strlen(aZ))); }
void TDes8::Append(TUint8 aChar)
    {
    __ASSERT_ALWAYS(iLength < iMaxLength, User::Panic("USER", 11));
    WPtr()[iLength++] = aChar;
    }
void TDes8::AppendNum(TInt aNum)
    {
    char tmp[16];
    snprintf(tmp, sizeof(tmp), "%d", aNum);
    Append(tmp);
    }
void TDes8::AppendNumFixedWidth(TInt aNum, TInt aWidth)
    {
    char tmp[24];
    snprintf(tmp, sizeof(tmp), "%0*d", aWidth, aNum);
    Append(tmp);
    }
const char* TDes8::PtrZ()
    {
    WPtr()[iLength] = 0;                      // every TDes8 here owns MaxLength()+1 bytes
    return reinterpret_cast<const char*>(Ptr());
    }

HBufC8* HBufC8::NewL(TInt aMaxLength)
    {
    HBufC8* b = static_cast<HBufC8*>(User::AllocL(sizeof(HBufC8) + aMaxLength + 1));
    b->iLength = 0;
    b->iMax = aMaxLength;
    b->iType = EPtrType;
    b->iPtr = reinterpret_cast<const TUint8*>(b + 1);
    return b;
    }
HBufC8* HBufC8::NewLC(TInt aMaxLength)
    {
    HBufC8* b = NewL(aMaxLength);
    CleanupStack::PushL(TCleanupItem(Destroy, b));
    return b;
    }
TPtr8 HBufC8::Des()
    {
    return TPtr8(const_cast<TUint8*>(Ptr()), iLength, iMax);
    }

// ------------------------------------------------------------------ TLex8
void TLex8::SkipSpace() { while (iNext < iEnd && *iNext <= ' ') iNext++; }
void TLex8::SkipLine() { while (iNext < iEnd && *iNext != '\n') iNext++; if (iNext < iEnd) iNext++; }
TPtrC8 TLex8::NextToken()
    {
    SkipSpace();
    iMark = iNext;
    while (iNext < iEnd && *iNext > ' ') iNext++;
    return TPtrC8(iMark, (TInt)(iNext - iMark));
    }
TInt TLex8::Val(TInt& aVal)
    {
    TPtrC8 t = NextToken();
    if (t.Length() == 0) return KErrEof;
    TBool neg = EFalse; TInt i = 0, v = 0;
    if (t[0] == '-') { neg = ETrue; i = 1; }
    for (; i < t.Length(); i++)
        {
        if (t[i] < '0' || t[i] > '9') return KErrCorrupt;
        v = v * 10 + (t[i] - '0');
        }
    aVal = neg ? -v : v;
    return KErrNone;
    }
TInt TLex8::Val(TReal32& aVal)
    {
    TPtrC8 t = NextToken();
    if (t.Length() == 0 || t.Length() > 31) return KErrEof;
    // hand-rolled decimal parser: sign, integer part, fraction (no locale dependence)
    TInt i = 0; TBool neg = EFalse;
    if (t[0] == '-') { neg = ETrue; i++; } else if (t[0] == '+') i++;
    TReal v = 0.0, scale = 1.0; TBool frac = EFalse;
    for (; i < t.Length(); i++)
        {
        TUint8 c = t[i];
        if (c == '.') { frac = ETrue; continue; }
        if (c < '0' || c > '9') return KErrCorrupt;
        if (frac) { scale *= 0.1; v += (c - '0') * scale; }
        else v = v * 10.0 + (c - '0');
        }
    aVal = (TReal32)(neg ? -v : v);
    return KErrNone;
    }

// ------------------------------------------------------------------ active scheduler
static CActiveScheduler* gScheduler = 0;

CActive::~CActive() { if (iActive) Cancel(); CActiveScheduler::Remove(this); }
void CActive::Cancel()
    {
    if (!iActive) return;
    DoCancel();
    iActive = EFalse;
    }

void CActiveScheduler::Install(CActiveScheduler* aScheduler) { gScheduler = aScheduler; }
CActiveScheduler* CActiveScheduler::Current() { return gScheduler; }
CActiveScheduler::~CActiveScheduler() { if (gScheduler == this) gScheduler = 0; }
void CActiveScheduler::Add(CActive* aActive)
    {
    __ASSERT_ALWAYS(gScheduler, User::Panic("E32USER-CBase", 44));
    // keep the list ordered by priority, highest first
    CActive** pp = &gScheduler->iHead;
    while (*pp && (*pp)->iPriority >= aActive->iPriority) pp = &(*pp)->iLink;
    aActive->iLink = *pp;
    *pp = aActive;
    }
void CActiveScheduler::Remove(CActive* aActive)
    {
    if (!gScheduler) return;
    CActive** pp = &gScheduler->iHead;
    while (*pp) { if (*pp == aActive) { *pp = aActive->iLink; return; } pp = &(*pp)->iLink; }
    }
void CActiveScheduler::Error(TInt aError) const { User::Panic("E32USER-CBase 47 (unhandled leave)", aError); }
void CActiveScheduler::Stop() { if (gScheduler) gScheduler->iStopRequested = ETrue; }
void CActiveScheduler::Start()
    {
    CActiveScheduler* s = gScheduler;
    __ASSERT_ALWAYS(s && s->iWait, User::Panic("E32USER-CBase", 46));
    s->iNestLevel++;
    s->iStopRequested = EFalse;
    while (!s->iStopRequested)
        {
        s->iWait->WaitForAnyRequest();
        // run the highest priority completed request (one per wait, as on Symbian)
        for (CActive* a = s->iHead; a; a = a->iLink)
            {
            if (a->iActive && a->iStatus != KRequestPending)
                {
                a->iActive = EFalse;
                TRAPD(err, a->RunL());
                if (err != KErrNone)
                    {
                    TInt r = a->RunError(err);
                    if (r != KErrNone) s->Error(r);
                    }
                break;
                }
            }
        }
    s->iNestLevel--;
    }

// ------------------------------------------------------------------ CTimer
static CTimer* gTimers = 0;
CTimer::CTimer(TInt aPriority) : CActive(aPriority) {}
void CTimer::ConstructL() { iNextTimer = gTimers; gTimers = this; }
CTimer::~CTimer()
    {
    Cancel();
    CTimer** pp = &gTimers;
    while (*pp) { if (*pp == this) { *pp = iNextTimer; break; } pp = &(*pp)->iNextTimer; }
    }
void CTimer::After(TInt aMicroSeconds)
    {
    __ASSERT_ALWAYS(!IsActive(), User::Panic("TIMER", 15));
    iDueMs = User::NTickCount() + (TUint32)(aMicroSeconds / 1000);
    iArmed = ETrue;
    iStatus = KRequestPending;
    SetActive();
    }
void CTimer::DoCancel() { iArmed = EFalse; iStatus = -3; }
void CTimer::CompleteDue(TUint32 aNowMs)
    {
    for (CTimer* t = gTimers; t; t = t->iNextTimer)
        if (t->iArmed && (TInt)(aNowMs - t->iDueMs) >= 0) { t->iArmed = EFalse; t->iStatus = KErrNone; }
    }
