/* Compatibility for Win32 calls absent in the VC7 Platform SDK libraries.
   A missing optional kernel function must report failure to CPython.
   No dependency on a new system DLL at process attach. */
#define _WIN32_WINNT 0x0602
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <bcrypt.h>
#include <errno.h>
#include <io.h>
#include <limits.h>
#include <pathcch.h>
#include <processsnapshot.h>
#include <stddef.h>
#include <string.h>

/* MSVCR71 only has _chsize, which takes a signed 32-bit file size. */
static errno_t __cdecl compat_chsize_s(int fd, long long size)
{
    /* Wine's MSVCR71 can leave errno unchanged for an invalid descriptor. */
    if (fd < 0) {
        errno = EBADF;
        return errno;
    }
    if (size < 0 || size > LONG_MAX) {
        errno = size < 0 ? EINVAL : EFBIG;
        return errno;
    }
    return _chsize(fd, (long)size) == 0 ? 0 : errno;
}
__typeof__(&_chsize_s) import_chsize_s __asm__("__imp___chsize_s") = compat_chsize_s;

static FARPROC find_proc(const char *module, const char *name)
{
    HMODULE handle = GetModuleHandleA(module);
    return handle ? GetProcAddress(handle, name) : NULL;
}

#define FIND_PROC(module, fn) (__typeof__(&fn))find_proc(module, #fn)
#define KERNEL(fn) FIND_PROC("kernel32.dll", fn)
#define BIND(fn, n) __typeof__(&fn) import_##fn __asm__("__imp__" #fn "@" #n) = compat_##fn
#define TRY_OR_FAIL(fn, args, err)                \
    do {                                          \
        __typeof__(&fn) f = KERNEL(fn);           \
        if (f)                                    \
            return f args;                        \
        SetLastError(ERROR_CALL_NOT_IMPLEMENTED); \
        return err;                               \
    } while (0)

/* CPython falls back to the numeric error when there is no message table. */
static DWORD WINAPI compat_FormatMessageW(DWORD flags, LPCVOID source, DWORD id, DWORD language,
                                         LPWSTR buffer, DWORD size, va_list *args)
{
    TRY_OR_FAIL(FormatMessageW, (flags, source, id, language, buffer, size, args), 0);
}
BIND(FormatMessageW, 28);

/* CPython probes for optional APIs in DLLs with ASCII names. */
static HMODULE WINAPI compat_GetModuleHandleW(LPCWSTR name)
{
    char module[MAX_PATH];
    if (name && !WideCharToMultiByte(CP_UTF8, 0, name, -1, module, sizeof(module), NULL, NULL))
        return NULL;
    return GetModuleHandleA(name ? module : NULL);
}
BIND(GetModuleHandleW, 4);

/* Xodi has no per-process working directory. Resolve relative paths from
   its installation drive, using the same normalizer as CPython startup. */
static const WCHAR xbox_root[] = L"Q:\\";

static DWORD WINAPI compat_GetCurrentDirectoryW(DWORD capacity, LPWSTR out)
{
    if (!out || capacity < 4)
        return 4;
    memcpy(out, xbox_root, sizeof(xbox_root));
    return 3;
}
BIND(GetCurrentDirectoryW, 8);

static DWORD WINAPI compat_GetFullPathNameW(LPCWSTR name, DWORD capacity, LPWSTR out, LPWSTR *part)
{
    WCHAR path[MAX_PATH];
    if (!name || !*name) {
        SetLastError(ERROR_INVALID_NAME);
        return 0;
    }
    HRESULT hr = PathCchCombineEx(path, MAX_PATH, xbox_root, name, 0);
    if (FAILED(hr)) {
        SetLastError(HRESULT_CODE(hr));
        return 0;
    }
    DWORD n = 0, start = 0;
    for (; path[n]; n++) {
        if (path[n] == '\\')
            start = n + 1;
    }
    if (!out || capacity <= n)
        return n + 1;
    memcpy(out, path, (n + 1) * sizeof(WCHAR));
    if (part)
        *part = start == n ? NULL : out + start;
    return n;
}
BIND(GetFullPathNameW, 16);

static BOOL WINAPI compat_SetCurrentDirectoryW(LPCWSTR name)
{
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}
BIND(SetCurrentDirectoryW, 4);

static BOOL WINAPI compat_SwitchToThread(void)
{
    Sleep(0);
    return FALSE;  // Sleep does not report whether another thread ran.
}
BIND(SwitchToThread, 0);

/* Xodi exposes the narrow find APIs. Only the fixed fields before cFileName
   have the same layout in both versions of WIN32_FIND_DATA. */
static BOOL widen_find_data(const WIN32_FIND_DATAA *data, WIN32_FIND_DATAW *wide)
{
    _Static_assert(offsetof(WIN32_FIND_DATAA, cFileName) == offsetof(WIN32_FIND_DATAW, cFileName),
                   "unexpected Win32 find data layout");
    memcpy(wide, data, offsetof(WIN32_FIND_DATAA, cFileName));
    wide->cAlternateFileName[0] = 0;
    return MultiByteToWideChar(CP_UTF8, 0, data->cFileName, -1, wide->cFileName, MAX_PATH) != 0;
}

static HANDLE WINAPI compat_FindFirstFileW(LPCWSTR pattern, LPWIN32_FIND_DATAW wide)
{
    WIN32_FIND_DATAA data;
    char name[MAX_PATH];
    if (!WideCharToMultiByte(CP_UTF8, 0, pattern, -1, name, sizeof(name), NULL, NULL))
        return INVALID_HANDLE_VALUE;
    HANDLE find = FindFirstFileA(name, &data);
    if (find != INVALID_HANDLE_VALUE && !widen_find_data(&data, wide)) {
        DWORD error = GetLastError();
        FindClose(find);
        SetLastError(error);
        return INVALID_HANDLE_VALUE;
    }
    return find;
}
BIND(FindFirstFileW, 8);

static BOOL WINAPI compat_FindNextFileW(HANDLE find, LPWIN32_FIND_DATAW wide)
{
    WIN32_FIND_DATAA data;
    return FindNextFileA(find, &data) && widen_find_data(&data, wide);
}
BIND(FindNextFileW, 8);

static BOOLEAN WINAPI compat_CreateSymbolicLinkW(LPCWSTR link, LPCWSTR target, DWORD flags)
{
    TRY_OR_FAIL(CreateSymbolicLinkW, (link, target, flags), FALSE);
}
BIND(CreateSymbolicLinkW, 12);

static DWORD WINAPI compat_GetFinalPathNameByHandleW(HANDLE file, LPWSTR name, DWORD size,
                                                     DWORD flags)
{
    TRY_OR_FAIL(GetFinalPathNameByHandleW, (file, name, size, flags), 0);
}
BIND(GetFinalPathNameByHandleW, 16);

static BOOL WINAPI compat_GetFileInformationByHandleEx(HANDLE file, FILE_INFO_BY_HANDLE_CLASS cls,
                                                       void *dest, DWORD size)
{
    TRY_OR_FAIL(GetFileInformationByHandleEx, (file, cls, dest, size), FALSE);
}
BIND(GetFileInformationByHandleEx, 16);

static BOOL WINAPI compat_SetFileInformationByHandle(HANDLE file, FILE_INFO_BY_HANDLE_CLASS cls,
                                                     void *data, DWORD size)
{
    TRY_OR_FAIL(SetFileInformationByHandle, (file, cls, data, size), FALSE);
}
BIND(SetFileInformationByHandle, 16);

static DLL_DIRECTORY_COOKIE WINAPI compat_AddDllDirectory(PCWSTR path)
{
    TRY_OR_FAIL(AddDllDirectory, (path), NULL);
}
BIND(AddDllDirectory, 4);

static BOOL WINAPI compat_RemoveDllDirectory(DLL_DIRECTORY_COOKIE cookie)
{
    TRY_OR_FAIL(RemoveDllDirectory, (cookie), FALSE);
}
BIND(RemoveDllDirectory, 4);

// Only used when os.getppid's NT query fails. PSS returns an error code directly.
DWORD WINAPI PssCaptureSnapshot(HANDLE process, PSS_CAPTURE_FLAGS flags, DWORD context, HPSS *out)
{
    __typeof__(&PssCaptureSnapshot) f = KERNEL(PssCaptureSnapshot);
    return f ? f(process, flags, context, out) : ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI PssQuerySnapshot(HPSS snapshot, PSS_QUERY_INFORMATION_CLASS cls, void *out, DWORD size)
{
    __typeof__(&PssQuerySnapshot) f = KERNEL(PssQuerySnapshot);
    return f ? f(snapshot, cls, out, size) : ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI PssFreeSnapshot(HANDLE process, HPSS snapshot)
{
    __typeof__(&PssFreeSnapshot) f = KERNEL(PssFreeSnapshot);
    return f ? f(process, snapshot) : ERROR_CALL_NOT_IMPLEMENTED;
}

static DWORD WINAPI compat_GetActiveProcessorCount(WORD group)
{
    __typeof__(&GetActiveProcessorCount) f = KERNEL(GetActiveProcessorCount);
    if (f)
        return f(group);
    if (group != 0 && group != ALL_PROCESSOR_GROUPS) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return 0;
    }
    SYSTEM_INFO sys;
    GetSystemInfo(&sys);
    return sys.dwNumberOfProcessors;
}
BIND(GetActiveProcessorCount, 4);

static void WINAPI compat_GetSystemTimePreciseAsFileTime(LPFILETIME time)
{
    __typeof__(&GetSystemTimePreciseAsFileTime) f = KERNEL(GetSystemTimePreciseAsFileTime);
    if (f)
        f(time);
    else
        GetSystemTimeAsFileTime(time);
}
BIND(GetSystemTimePreciseAsFileTime, 4);

static void WINAPI compat_GetCurrentThreadStackLimits(PULONG_PTR low, PULONG_PTR high)
{
    __typeof__(&GetCurrentThreadStackLimits) f = KERNEL(GetCurrentThreadStackLimits);
    if (f) {
        f(low, high);
        return;
    }
    // On older Windows the committed stack can grow. Use the allocation
    // base, not the current commit limit, for CPython's recursion guard.
    MEMORY_BASIC_INFORMATION info;
    if (VirtualQuery(&info, &info, sizeof(info)) == sizeof(info) && info.AllocationBase) {
        *low = (ULONG_PTR)info.AllocationBase;
        *high = (ULONG_PTR)info.BaseAddress + info.RegionSize;
        return;
    }

    // Xbox stacks are fixed kernel allocations outside VirtualQuery's range.
    // The KPCR starts with NT_TIB. Read the fields directly because Xodi
    // repurposes the Self pointer at FS:[0x18] for loaded DLLs.
    ULONG_PTR limit = __readfsdword(offsetof(NT_TIB, StackLimit));
    ULONG_PTR base = __readfsdword(offsetof(NT_TIB, StackBase));
    if (!limit || limit > (ULONG_PTR)&info || (ULONG_PTR)&info >= base) {
        // This API cannot report failure. Never guess at a recursion limit.
        OutputDebugStringW(L"Python: invalid thread stack bounds\n");
        __builtin_trap();
    }
    *low = limit;
    *high = base;
}
BIND(GetCurrentThreadStackLimits, 8);

static BOOL WINAPI compat_SetThreadStackGuarantee(PULONG size)
{
    __typeof__(&SetThreadStackGuarantee) f = KERNEL(SetThreadStackGuarantee);
    if (f)
        return f(size);
    // CPython only queries (input zero). There is no extra reserved guarantee.
    if (size && !*size)
        return TRUE;
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}
BIND(SetThreadStackGuarantee, 4);

NTSTATUS WINAPI BCryptGenRandom(BCRYPT_ALG_HANDLE provider, PUCHAR buffer, ULONG size, ULONG flags)
{
    __typeof__(&BCryptGenRandom) f = FIND_PROC("advapi32.dll", BCryptGenRandom);
    if (f)
        return f(provider, buffer, size, flags);

    /* Windows and Wine expose RtlGenRandom through advapi32. */
    typedef BOOLEAN (WINAPI *RtlGenRandomFn)(PVOID, ULONG);
    RtlGenRandomFn random = (RtlGenRandomFn)find_proc("advapi32.dll", "SystemFunction036");
    if (provider || flags != BCRYPT_USE_SYSTEM_PREFERRED_RNG || !random || !random(buffer, size))
        return (NTSTATUS)0xC0000001L; /* STATUS_UNSUCCESSFUL */
    return 0;
}
