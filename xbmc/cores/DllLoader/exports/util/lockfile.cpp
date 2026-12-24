#ifdef _XBOX
#include <xtl.h>
#include <map>
#include <vector>
#include <string>
#include "lockfile.h"

using namespace std;

struct lockregion
{
    ULONGLONG offset;
    ULONGLONG length;

    lockregion(DWORD offsetLow, DWORD offsetHigh, DWORD lengthLow, DWORD lengthHigh)
        : offset((ULONGLONG(offsetHigh) << 32) | offsetLow),
          length((ULONGLONG(lengthHigh) << 32) | lengthLow) {}

    bool overlaps(const lockregion& other) const
    {
        return offset <= other.offset ? other.offset - offset < length
                                      : offset - other.offset < other.length;
    }
};

struct stFileLock
{
    string filename;
    vector<lockregion> regions;
};

// Two SQLite connections can hold different handles on the same thread.
typedef map<HANDLE, stFileLock> LockMap;
static LockMap lockmap;

static struct LockMutex
{
    CRITICAL_SECTION cs;
    LockMutex() { InitializeCriticalSection(&cs); }
    ~LockMutex() { DeleteCriticalSection(&cs); }
} lockMutex;

struct LockGuard
{
    LockGuard() { EnterCriticalSection(&lockMutex.cs); }
    ~LockGuard() { LeaveCriticalSection(&lockMutex.cs); }
};

void AddLockMap(const char* zFileName, HANDLE hFile)
{
    LockGuard guard;
    stFileLock& file = lockmap[hFile];
    file.filename = zFileName;
    for (size_t i = 0; i < file.filename.size(); ++i)
        if (file.filename[i] == '/')
            file.filename[i] = '\\';
    file.regions.clear();
}

void RemoveLockMap(HANDLE hFile)
{
    LockGuard guard;
    lockmap.erase(hFile);
}

BOOL LockFileEx(
  HANDLE hFile,
  DWORD dwFlags,
  DWORD dwReserved,
  DWORD nNumberOfBytesToLockLow,
  DWORD nNumberOfBytesToLockHigh,
  LPOVERLAPPED lpOverlapped)
{
    // Function is unused if isNT() returns false
    return FALSE;
}

BOOL LockFile(
  HANDLE hFile,
  DWORD dwFileOffsetLow,
  DWORD dwFileOffsetHigh,
  DWORD nNumberOfBytesToLockLow,
  DWORD nNumberOfBytesToLockHigh
)
{
    LockGuard guard;
    LockMap::iterator owner = lockmap.find(hFile);
    if (owner == lockmap.end())
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    lockregion region(dwFileOffsetLow, dwFileOffsetHigh, nNumberOfBytesToLockLow, nNumberOfBytesToLockHigh);
    for (LockMap::const_iterator it = lockmap.begin(); it != lockmap.end(); ++it)
    {
        const stFileLock& file = it->second;
        if (file.regions.empty() || _stricmp(file.filename.c_str(), owner->second.filename.c_str()) != 0)
            continue;

        // A reader locks one byte inside the range an exclusive writer needs.
        for (size_t i = 0; i < file.regions.size(); ++i)
        {
            if (region.overlaps(file.regions[i]))
            {
                SetLastError(ERROR_LOCK_VIOLATION);
                return FALSE;
            }
        }
    }

    owner->second.regions.push_back(region);
    return TRUE;
}

BOOL UnlockFile(
  HANDLE hFile,
  DWORD dwFileOffsetLow,
  DWORD dwFileOffsetHigh,
  DWORD nNumberOfBytesToUnlockLow,
  DWORD nNumberOfBytesToUnlockHigh)
{
    LockGuard guard;
    LockMap::iterator owner = lockmap.find(hFile);
    if (owner == lockmap.end())
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    lockregion region(dwFileOffsetLow, dwFileOffsetHigh, nNumberOfBytesToUnlockLow, nNumberOfBytesToUnlockHigh);
    vector<lockregion>& regions = owner->second.regions;
    for (vector<lockregion>::iterator it = regions.begin(); it != regions.end(); ++it)
    {
        if (it->offset == region.offset && it->length == region.length)
        {
            regions.erase(it);
            return TRUE;
        }
    }

    SetLastError(ERROR_NOT_LOCKED);
    return FALSE;
}
#endif
