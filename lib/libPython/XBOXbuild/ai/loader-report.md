# Xbox loader audit for `python315.dll`

## DLL imports

Xodi's Xbox export tables lack **34 of 230** static imports.

| DLL | Xodi table | Imports | Missing |
| --- | --- | ---: | ---: |
| `advapi32.dll` | `export_advapi32` | 2 | 2 |
| `kernel32.dll` | `export_kernel32` | 84 | 25 |
| `msvcr71.dll` | `export_msvcrt` | 141 | 7 |
| `ws2_32.dll` | `export_ws2_32` | 3 | 0 |

The loader substitutes dummy functions for unresolved imports. A missing import may only affect specific code paths. This comparison checks names and ordinals. It cannot verify implementations, calling conventions or dynamic lookups.

### Missing from `advapi32.dll`

```text
ConvertStringSecurityDescriptorToSecurityDescriptorW
GetUserNameW
```

### Missing from `kernel32.dll`

```text
AddVectoredExceptionHandler
CreateDirectoryW
CreateFileW
CreateHardLinkW
DeleteFileW
FindFirstVolumeW
FindNextVolumeW
FindVolumeClose
GetDiskFreeSpaceExW
GetDriveTypeW
GetFileAttributesExW
GetLogicalDriveStringsW
GetVolumePathNameW
GetVolumePathNamesForVolumeNameW
LoadLibraryExW
LoadLibraryW
MoveFileExW
OpenProcess
OpenThread
RemoveDirectoryW
RemoveVectoredExceptionHandler
SetEnvironmentVariableW
SetFileAttributesW
SetFileTime
SystemTimeToTzSpecificLocalTime
```

### Missing from `msvcr71.dll`

```text
_cwait
_umask
_wexecv
_wexecve
_wspawnv
_wspawnve
_wsystem
```

## Xodi host bindings

**0 of 148** required exports are missing. The audit checks `Py_Version` and the symbols in `XBPythonDllSymbols.inc`.

`python_load_dll` resolves the symbols in `XBPythonDllSymbols.inc`. The export list cannot verify that the DLL version matches the Xodi headers.
