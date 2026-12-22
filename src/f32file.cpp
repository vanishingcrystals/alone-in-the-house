// f32file.cpp -- RFs / RFile on top of C stdio.
#include "f32file.h"
#include <stdio.h>
#include <string.h>

static TBuf8<512> gRoot;

void RFs::SetRootL(const char* aExePath)
    {
    gRoot.Copy(aExePath);
    TInt cut = -1;
    for (TInt i = 0; i < gRoot.Length(); i++) if (gRoot[i] == '/' || gRoot[i] == '\\') cut = i;
    gRoot.SetLength(cut >= 0 ? cut + 1 : 0);
    }

void RFs::FullName(TDes8& aOut, const TDesC8& aRelative)
    {
    // absolute names ("/..." or "C:...") are used as they are
    TBool absolute = aRelative.Length() > 0 && (aRelative[0] == '/' || aRelative[0] == '\\' || (aRelative.Length() > 1 && aRelative[1] == ':'));
    if (absolute) { aOut.Copy(aRelative); return; }
    aOut.Copy(gRoot);
    aOut.Append(aRelative);
    }

TInt RFs::Connect() { iConnected = ETrue; return KErrNone; }

TInt RFs::Delete(const TDesC8& aName)
    {
    TBuf8<600> full; FullName(full, aName);
    return remove(full.PtrZ()) == 0 ? KErrNone : KErrNotFound;
    }

TBool RFs::IsValid(const TDesC8& aName)
    {
    TBuf8<600> full; FullName(full, aName);
    FILE* f = fopen(full.PtrZ(), "rb");
    if (!f) return EFalse;
    fclose(f);
    return ETrue;
    }

TInt RFile::Open(RFs& aFs, const TDesC8& aName, TUint aMode)
    {
    UNUSED(aFs);
    TBuf8<600> full; RFs::FullName(full, aName);
    FILE* f = fopen(full.PtrZ(), (aMode & EFileWrite) ? "r+b" : "rb");
    if (!f) return KErrNotFound;
    iHandle = f;
    return KErrNone;
    }

TInt RFile::Replace(RFs& aFs, const TDesC8& aName, TUint aMode)
    {
    UNUSED(aFs); UNUSED(aMode);
    TBuf8<600> full; RFs::FullName(full, aName);
    FILE* f = fopen(full.PtrZ(), "wb");
    if (!f) return KErrPathNotFound;
    iHandle = f;
    return KErrNone;
    }

TInt RFile::Read(TDes8& aDes) { return Read(aDes, aDes.MaxLength()); }
TInt RFile::Read(TDes8& aDes, TInt aLength)
    {
    if (!iHandle) return KErrGeneral;
    aLength = Min(aLength, aDes.MaxLength());
    size_t n = fread(aDes.WPtr(), 1, aLength, static_cast<FILE*>(iHandle));
    aDes.SetLength((TInt)n);
    return KErrNone;
    }

TInt RFile::Write(const TDesC8& aDes)
    {
    if (!iHandle) return KErrGeneral;
    size_t n = fwrite(aDes.Ptr(), 1, aDes.Length(), static_cast<FILE*>(iHandle));
    return n == (size_t)aDes.Length() ? KErrNone : KErrGeneral;
    }

TInt RFile::Size(TInt& aSize) const
    {
    if (!iHandle) return KErrGeneral;
    FILE* f = static_cast<FILE*>(iHandle);
    long cur = ftell(f);
    fseek(f, 0, SEEK_END);
    aSize = (TInt)ftell(f);
    fseek(f, cur, SEEK_SET);
    return KErrNone;
    }

void RFile::Close()
    {
    if (iHandle) fclose(static_cast<FILE*>(iHandle));
    iHandle = 0;
    }

HBufC8* RFile::ReadAllLC(RFs& aFs, const TDesC8& aName)
    {
    RFile file;
    User::LeaveIfError(file.Open(aFs, aName, EFileRead));
    CleanupClosePushL(file);
    TInt size = 0;
    User::LeaveIfError(file.Size(size));
    HBufC8* buf = HBufC8::NewL(size);
    CleanupStack::PushL(TCleanupItem(HBufC8::Destroy, buf));
    TPtr8 des = buf->Des();
    User::LeaveIfError(file.Read(des, size));
    buf->SetLength(des.Length());
    CleanupStack::Pop(1);                     // buf
    CleanupStack::PopAndDestroy(1);           // file
    CleanupStack::PushL(TCleanupItem(HBufC8::Destroy, buf));
    return buf;
    }
