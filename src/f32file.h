// f32file.h -- e32-lite file server session and file handle (R classes).
#ifndef F32FILE_H
#define F32FILE_H
#include "e32base.h"

enum TFileMode { EFileRead = 0x0, EFileWrite = 0x200, EFileShareAny = 0x4 };

class RFs
    {
public:
    RFs() : iConnected(EFalse) {}
    TInt Connect();
    void Close() { iConnected = EFalse; }
    TInt Delete(const TDesC8& aName);
    TBool IsValid(const TDesC8& aName);        // does the file exist?
    // Resolves "assets/..." against the directory holding the executable.
    static void SetRootL(const char* aExePath);
    static void FullName(TDes8& aOut, const TDesC8& aRelative);
private:
    TBool iConnected;
    };

class RFile
    {
public:
    RFile() : iHandle(0) {}
    TInt Open(RFs& aFs, const TDesC8& aName, TUint aMode);
    TInt Replace(RFs& aFs, const TDesC8& aName, TUint aMode);
    TInt Read(TDes8& aDes);
    TInt Read(TDes8& aDes, TInt aLength);
    TInt Write(const TDesC8& aDes);
    TInt Size(TInt& aSize) const;
    void Close();
    // convenience used throughout the game: whole file into a new HBufC8 (LC)
    static HBufC8* ReadAllLC(RFs& aFs, const TDesC8& aName);
private:
    TAny* iHandle;
    };

#endif
