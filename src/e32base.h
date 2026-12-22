// e32base.h -- e32-lite base classes: CBase, leaves and traps, the cleanup
// stack, thin-template arrays, 8-bit descriptors, TLex8 and active objects.
#ifndef E32BASE_H
#define E32BASE_H

#include "e32def.h"
#include <setjmp.h>

// ------------------------------------------------------------------ leaving
class TLeave {};
extern const TLeave ELeave;

class User
    {
public:
    static void Leave(TInt aReason);
    static void LeaveIfError(TInt aReason);
    static TAny* LeaveIfNull(TAny* aPtr);
    static void LeaveNoMemory();
    static void Panic(const char* aCategory, TInt aReason);
    static TAny* AllocL(TInt aSize);
    static TAny* AllocZL(TInt aSize);
    static TAny* Alloc(TInt aSize);
    static TAny* ReAlloc(TAny* aPtr, TInt aSize);
    static void Free(TAny* aPtr);
    static void FillZ(TAny* aPtr, TInt aLength);
    static void Copy(TAny* aTrg, const TAny* aSrc, TInt aLength);
    static TUint32 NTickCount();          // milliseconds since start
    };

class Mem
    {
public:
    static void Copy(TAny* aTrg, const TAny* aSrc, TInt aLength) { User::Copy(aTrg, aSrc, aLength); }
    static void FillZ(TAny* aTrg, TInt aLength) { User::FillZ(aTrg, aLength); }
    static void Fill(TAny* aTrg, TInt aLength, TUint8 aChar);
    static TInt Compare(const TUint8* aL, TInt aLL, const TUint8* aR, TInt aRL);
    };

// A trap frame.  TRAP pushes one, User::Leave longjmps to the innermost one
// after unwinding the cleanup stack down to the level recorded at entry.
struct TTrapFrame
    {
    jmp_buf iJmp;
    TInt iCleanupLevel;
    TTrapFrame* iPrev;
    };

class TTrapHandler
    {
public:
    static void Push(TTrapFrame& aFrame);
    static void Pop(TTrapFrame& aFrame);
    static TTrapFrame* Top();
    };

#define TRAP(_r, _s) \
    { TTrapFrame __tf; TTrapHandler::Push(__tf); \
      if ((_r = setjmp(__tf.iJmp)) == 0) { _s; _r = KErrNone; } \
      TTrapHandler::Pop(__tf); }
#define TRAPD(_r, _s) TInt _r; TRAP(_r, _s)
#define TRAP_IGNORE(_s) { TInt __ignore; TRAP(__ignore, _s); UNUSED(__ignore); }

// ------------------------------------------------------------------ CBase
class CBase
    {
public:
    virtual ~CBase();
    // C class objects are always zero-filled, like the Symbian heap allocator
    // guarantees for CBase-derived objects.
    TAny* operator new(size_t aSize, TLeave);
    TAny* operator new(size_t aSize) throw();
    void operator delete(TAny* aPtr);
protected:
    CBase();
private:
    CBase(const CBase&);
    CBase& operator=(const CBase&);
    };

// ------------------------------------------------------------------ cleanup stack
typedef void (*TCleanupOperation)(TAny*);

class TCleanupItem
    {
public:
    TCleanupItem(TCleanupOperation aOp, TAny* aPtr) : iOperation(aOp), iPtr(aPtr) {}
    TCleanupOperation iOperation;
    TAny* iPtr;
    };

class CleanupStack
    {
public:
    static void PushL(CBase* aPtr);
    static void PushL(TAny* aPtr);              // User::Free on cleanup
    static void PushL(TCleanupItem aItem);
    static void Pop();
    static void Pop(TInt aCount);
    static void PopAndDestroy();
    static void PopAndDestroy(TInt aCount);
    static TInt Level();
    static void UnwindTo(TInt aLevel);          // used by User::Leave
    };

template <class T> class CleanupClose
    {
public:
    static void PushL(T& aRef) { CleanupStack::PushL(TCleanupItem(&Close, &aRef)); }
private:
    static void Close(TAny* aPtr) { static_cast<T*>(aPtr)->Close(); }
    };
template <class T> inline void CleanupClosePushL(T& aRef) { CleanupClose<T>::PushL(aRef); }

// ------------------------------------------------------------------ arrays
// RArray<T> only holds T-class values (bitwise copyable), as on Symbian.
class RArrayBase
    {
protected:
    RArrayBase(TInt aEntrySize) : iEntries(0), iCount(0), iAlloc(0), iEntrySize(aEntrySize) {}
    TInt DoAppend(const TAny* aEntry);
    TAny* DoAt(TInt aIndex) const;
    void DoRemove(TInt aIndex);
    void DoClose();
    TInt DoReserve(TInt aCount);
    TUint8* iEntries;
    TInt iCount;
    TInt iAlloc;
    TInt iEntrySize;
    };

template <class T> class RArray : public RArrayBase
    {
public:
    RArray() : RArrayBase(sizeof(T)) {}
    TInt Append(const T& aEntry) { return DoAppend(&aEntry); }
    void AppendL(const T& aEntry) { User::LeaveIfError(DoAppend(&aEntry)); }
    void ReserveL(TInt aCount) { User::LeaveIfError(DoReserve(aCount)); }
    T& operator[](TInt aIndex) { return *static_cast<T*>(DoAt(aIndex)); }
    const T& operator[](TInt aIndex) const { return *static_cast<const T*>(DoAt(aIndex)); }
    TInt Count() const { return iCount; }
    void Remove(TInt aIndex) { DoRemove(aIndex); }
    void Reset() { DoClose(); }
    void Close() { DoClose(); }
    };

template <class T> class RPointerArray : public RArrayBase
    {
public:
    RPointerArray() : RArrayBase(sizeof(T*)) {}
    TInt Append(const T* aPtr) { return DoAppend(&aPtr); }
    void AppendL(const T* aPtr) { User::LeaveIfError(DoAppend(&aPtr)); }
    T*& operator[](TInt aIndex) { return *static_cast<T**>(DoAt(aIndex)); }
    T* const& operator[](TInt aIndex) const { return *static_cast<T* const*>(DoAt(aIndex)); }
    TInt Count() const { return iCount; }
    void Close() { DoClose(); }
    void ResetAndDestroy()
        {
        for (TInt i = 0; i < iCount; i++) delete (*this)[i];
        DoClose();
        }
    };

// ------------------------------------------------------------------ descriptors (8 bit)
class TPtrC8;
// As on Symbian, a descriptor records its type: pointer descriptors hold an
// address, buffer descriptors (TBuf8) compute it from "this", so a TBuf8 can
// be copied bitwise (RArray does exactly that) without dangling.
class TDesC8
    {
public:
    enum TDesType { EPtrType = 0, EBufType = 1 };
    inline TInt Length() const { return iLength; }
    const TUint8* Ptr() const;
    inline const TUint8& operator[](TInt aIndex) const { return Ptr()[aIndex]; }
    TInt Compare(const TDesC8& aDes) const;
    TBool operator==(const TDesC8& aDes) const { return Compare(aDes) == 0; }
    TBool operator!=(const TDesC8& aDes) const { return Compare(aDes) != 0; }
    TInt Find(const TDesC8& aDes) const;
    TInt Locate(TUint8 aChar) const;
    TPtrC8 Left(TInt aLength) const;
    TPtrC8 Mid(TInt aPos) const;
    TPtrC8 Mid(TInt aPos, TInt aLength) const;
protected:
    TDesC8() : iLength(0), iType(EPtrType), iPtr(0) {}
    TDesC8(const TUint8* aPtr, TInt aLength) : iLength(aLength), iType(EPtrType), iPtr(aPtr) {}
    TInt iLength;
    TInt iType;
    const TUint8* iPtr;                       // only meaningful for EPtrType
    };

class TPtrC8 : public TDesC8
    {
public:
    TPtrC8() {}
    TPtrC8(const TUint8* aPtr, TInt aLength) : TDesC8(aPtr, aLength) {}
    TPtrC8(const TDesC8& aDes) : TDesC8(aDes.Ptr(), aDes.Length()) {}
    void Set(const TUint8* aPtr, TInt aLength) { iPtr = aPtr; iLength = aLength; }
    void Set(const TDesC8& aDes) { iPtr = aDes.Ptr(); iLength = aDes.Length(); }
    };

class TDes8 : public TDesC8
    {
public:
    inline TInt MaxLength() const { return iMaxLength; }
    inline TUint8* WPtr() const { return const_cast<TUint8*>(Ptr()); }
    void Zero() { iLength = 0; }
    void SetLength(TInt aLength);
    void Copy(const TDesC8& aDes);
    void Copy(const char* aZ);
    void Append(const TDesC8& aDes);
    void Append(const char* aZ);
    void Append(TUint8 aChar);
    void AppendNum(TInt aNum);
    void AppendNumFixedWidth(TInt aNum, TInt aWidth);
    const char* PtrZ();                       // NUL terminates in place
protected:
    TDes8(TUint8* aPtr, TInt aLength, TInt aMaxLength) : TDesC8(aPtr, aLength), iMaxLength(aMaxLength) {}
    TInt iMaxLength;
    };

class TPtr8 : public TDes8
    {
public:
    TPtr8(TUint8* aPtr, TInt aLength, TInt aMaxLength) : TDes8(aPtr, aLength, aMaxLength) {}
    };

template <TInt S> class TBuf8 : public TDes8
    {
public:
    TBuf8() : TDes8(0, 0, S) { iType = EBufType; }
    TBuf8(const TDesC8& aDes) : TDes8(0, 0, S) { iType = EBufType; Copy(aDes); }
    TBuf8(const TBuf8<S>& aB) : TDes8(0, 0, S) { iType = EBufType; Copy(aB); }
    TBuf8<S>& operator=(const TDesC8& aDes) { Copy(aDes); return *this; }
    TBuf8<S>& operator=(const TBuf8<S>& aB) { Copy(aB); return *this; }
private:
    TUint8 iBuf[S + 1];                       // +1 so PtrZ() always fits; must follow the TDes8 header
    };

inline const TUint8* TDesC8::Ptr() const
    {
    return iType == EBufType ? reinterpret_cast<const TUint8*>(this) + sizeof(TDes8) : iPtr;
    }

class HBufC8 : public TDesC8
    {
public:
    static HBufC8* NewL(TInt aMaxLength);
    static HBufC8* NewLC(TInt aMaxLength);
    TPtr8 Des();
    TInt MaxLength() const { return iMax; }
    static void Destroy(TAny* aPtr) { User::Free(aPtr); }
    void SetLength(TInt aLength) { iLength = aLength; }   // keeps the header in step after Des() writes
private:
    HBufC8() {}
    TInt iMax;
    };

#define _LIT8(name, s) static const TPtrC8 name((const TUint8*)s, sizeof(s) - 1)
_LIT8(KNullDesC8, "");

// ------------------------------------------------------------------ TLex8
class TLex8
    {
public:
    TLex8() : iNext(0), iEnd(0), iMark(0) {}
    TLex8(const TDesC8& aDes) { Assign(aDes); }
    void Assign(const TDesC8& aDes) { iNext = aDes.Ptr(); iEnd = aDes.Ptr() + aDes.Length(); iMark = iNext; }
    TBool Eos() const { return iNext >= iEnd; }
    void SkipSpace();
    void SkipLine();
    TPtrC8 NextToken();
    TInt Val(TInt& aVal);
    TInt Val(TReal32& aVal);
private:
    const TUint8* iNext;
    const TUint8* iEnd;
    const TUint8* iMark;
    };

// ------------------------------------------------------------------ active objects
typedef TInt TRequestStatus;
const TInt KRequestPending = 0x80000001;

class CActive : public CBase
    {
public:
    enum TPriority { EPriorityIdle = -100, EPriorityLow = -20, EPriorityStandard = 0, EPriorityUserInput = 10, EPriorityHigh = 20 };
    ~CActive();
    void Cancel();
    TBool IsActive() const { return iActive; }
    TInt Priority() const { return iPriority; }
protected:
    CActive(TInt aPriority) : iPriority(aPriority) {}
    void SetActive() { iActive = ETrue; }
    virtual void RunL() = 0;
    virtual void DoCancel() = 0;
    virtual TInt RunError(TInt aError) { return aError; }
public:
    TRequestStatus iStatus;
private:
    friend class CActiveScheduler;
    TInt iPriority;
    TBool iActive;
    CActive* iLink;
    };

// The scheduler asks its host to wait for events (here: OS messages and the
// passage of time) and to complete any requests that became ready.
class MSchedulerWait
    {
public:
    virtual void WaitForAnyRequest() = 0;
    };

class CActiveScheduler : public CBase
    {
public:
    static void Install(CActiveScheduler* aScheduler);
    static CActiveScheduler* Current();
    static void Add(CActive* aActive);
    static void Remove(CActive* aActive);
    static void Start();
    static void Stop();
    void SetWait(MSchedulerWait* aWait) { iWait = aWait; }
    virtual void Error(TInt aError) const;
    ~CActiveScheduler();
private:
    CActive* iHead;
    MSchedulerWait* iWait;
    TInt iNestLevel;
    TBool iStopRequested;
    };

// One-shot timer request: completes iStatus after the given microseconds.
class CTimer : public CActive
    {
public:
    void After(TInt aMicroSeconds);
    static void CompleteDue(TUint32 aNowMs);      // called by the scheduler host
    ~CTimer();
protected:
    CTimer(TInt aPriority);
    void ConstructL();
    void DoCancel();
private:
    TUint32 iDueMs;
    TBool iArmed;
    CTimer* iNextTimer;
    };

#endif
