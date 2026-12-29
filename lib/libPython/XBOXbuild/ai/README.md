# CPython 3.15.3 runtime for Xbox

The CMake project lives in [XBOXbuild](../). Its build rules, compatibility
sources and import libraries are in [cmake](../cmake/), [compat](../compat/)
and [xbox](../xbox/). The `ai` directory contains the standalone build,
packaging tools, tests and reports.

## Build the DLL with CMake

From the repository root on Linux, configure once and build either or both
configurations. See [Build on Linux](#build-on-linux) for the dependencies.

```sh
cd lib/libPython/XBOXbuild
cmake -S . -B ai/BUILD/cmake -G "Ninja Multi-Config" -DLSDK="$HOME/lsdk"
cmake --build ai/BUILD/cmake --config Release
cmake --build ai/BUILD/cmake --config Debug
```

Each configuration writes `python315.dll`, `python315.lib`, `python315.pdb`
and `python315.map` under `ai/BUILD/cmake/Release/` or `ai/BUILD/cmake/Debug/`.
With a single-configuration generator such as Ninja, select
`-DCMAKE_BUILD_TYPE=Debug` or `-DCMAKE_BUILD_TYPE=Release`
at configure time. The outputs go directly into the chosen build directory.

[CMakeLists.txt](../CMakeLists.txt) sets the Clang target, compiler flags and
LLD link rules. It builds `pythoncore` before compiling any extension modules.

| File | Responsibility |
| --- | --- |
| [xboxruntime.cmake](../cmake/xboxruntime.cmake) | LSDK, VC7.1 runtime settings, Xbox compatibility code and musl math |
| [frozenmodules.cmake](../cmake/frozenmodules.cmake) | Native bootstrap tools and frozen module headers |
| [pythoncore.cmake](../cmake/pythoncore.cmake) | Core DLL, Windows resources, bundled zlib and explicit Win32 source list |
| [_socket.cmake](../cmake/_socket.cmake) | IPv4 sockets for the Xbox Winsock API |
| [unicodedata.cmake](../cmake/unicodedata.cmake) | Unicode data for the IDNA hostname codec |
| [_ssl.cmake](../cmake/_ssl.cmake) | TLS extension with statically linked OpenSSL 1.1.1w |

When updating [pythoncore.vcxproj](../../python/PCbuild/pythoncore.vcxproj),
update the `target_sources(pythoncore PRIVATE ...)` list in `pythoncore.cmake`.
Keep the exclusions in [build.py](build.py) and the Xbox built-ins in
[config.c](../../python/PC/config.c) in sync. Both Xbox builds omit `_winapi`,
`mmap`, `msvcrt`, `winreg` and the six CJK codec modules. They retain
`_multibytecodec`. Frozen importlib skips registry lookups without `winreg`,
and `shutil` uses its portable file copy path without `_winapi`.

The default build produces twelve extensions beside the core DLL.
`--target _ssl` builds `_socket`, `unicodedata` and `_ssl`. The other targets
are `_bz2`, `_decimal`, `_elementtree`, `_hashlib`, `_queue`, `_sqlite3`, `_zoneinfo`,
`pyexpat` and `select`. Building `_elementtree` also builds `pyexpat`.

The first build needs Perl, `wget`, `sha256sum`, `tar`, `unzip` and `patch`.
For an offline build, place `openssl-1.1.1w.tar.gz`, `bzip2-1.0.8.tar.gz` and
`sqlite-amalgamation-3150200.zip` in the CMake build directory.
`--target pythoncore` skips all three downloads.

[`_sqlite3`](../cmake/_sqlite3.cmake) links SQLite 3.15.2 into the extension.
It uses ANSI file APIs and rollback journals. WAL, memory mapping and
loadable SQLite extensions are disabled. Rebuild Xodi to enable file locking.
The DLL loader and Xodi's native SQLite share an in-process lock table.
Each handle owns its byte ranges. Overlapping locks on the same path conflict
even when both connections run on the same thread.

After the CMake build, run [install_python_libs.sh](../../install_python_libs.sh)
from the repository root to install Release into `system/python`. The optional
arguments select the build output directory and destination.

```sh
lib/libPython/install_python_libs.sh
lib/libPython/install_python_libs.sh lib/libPython/XBOXbuild/ai/BUILD/cmake/Debug /tmp/xodi-debug/system/python
```

The installer writes `python315.dll`, the source archive `python315.zlib`
and all twelve extensions under `DLLs/`. It also copies `zoneinfo/` when
CMake stages it from `/usr/share/zoneinfo` using `rsync`. Otherwise supply
the compiled IANA files in `Q:\system\python\zoneinfo`, preserving paths
such as `Europe/Belgrade`. Xodi sets `SSL_CERT_FILE` to the shared CA bundle
at `Q:\system\certs\cacert.pem`. OpenSSL 1.1.1 reached
[end of public support](https://openssl-library.org/post/2023-09-11-eol-111/) in 2023.

## Link against the Xbox DLL loader

By default, Python includes [win32.c](../compat/win32.c) and [crt.c](../compat/crt.c).
To import those functions from Xodi instead, run from `lib/libPython/XBOXbuild`
with a mounted or extracted LSDK tree.

```sh
cmake -S . -B ai/BUILD/loader -G "Ninja Multi-Config" -DXBOX_USE_LOADER_IMPORTS=ON
cmake --build ai/BUILD/loader --config Release
llvm-readobj --coff-imports ai/BUILD/loader/Release/python315.dll
```

The equivalent script command is `python3 ai/build.py --loader-imports`.
Keep the default build for Wine tests. The import libraries contain no
implementations, so Xodi must provide the functions at runtime. In particular,
the Xbox loader needs to export `BCryptGenRandom` from `advapi32.dll`.
Python passes four arguments to it. The `SystemFunction036` helper used
inside `win32.c` takes only two.

For a manual link, omit `win32.c.obj` and `crt.c.obj`. Pass
`xbox/kernel32.lib`, `xbox/advapi32.lib` and `xbox/msvcrt.lib`
to `lld-link` before the six SDK libraries. The SDK supplies
the other imports, including those from `MSVCR71.dll`. If you use
`llvm-link` to combine bitcode, pass the libraries at the final PE link.

To regenerate the x86 import libraries from their [definitions](../xbox/),
run these commands. The `-k` option preserves the stdcall byte counts for
the linker and removes them from the names Xodi resolves.

```sh
cd xbox
llvm-dlltool -m i386 -k -d kernel32.def -l kernel32.lib
llvm-dlltool -m i386 -k -d advapi32.def -l advapi32.lib
llvm-dlltool -m i386 -d msvcrt.def -l msvcrt.lib
```

## Standard library, packaging and tests

Use [build.py](build.py) from the repository root for the standard library,
VC7 symbol conversion, import reports and Wine tests. It builds its own DLL
under `lib/libPython/XBOXbuild/ai/BUILD/3.15.3/` and leaves the installed runtime
alone. To build the DLL and matching `python315.zlib`, run

```sh
python3 lib/libPython/XBOXbuild/ai/build.py --stdlib
```

Omit `--stdlib` for the DLL alone. Use `--test` to build both files and run
the [Wine checks](#verification). No separate extension DLLs are built.

**Before testing on Xbox**, regenerate the add-on bindings with
[`GenerateSWIGBindings.bat`](../../../../tools/codegenerator/GenerateSWIGBindings.bat)
or [`GenerateSWIGBindings.sh`](../../../../tools/codegenerator/GenerateSWIGBindings.sh),
then do a clean rebuild of Xodi with the 3.15 headers.
Copy both `python315.dll` and `python315.zlib` to `Q:\system\python\` on the
Xbox, or put them in `system/python/` before packaging.
Use the [Xbox compatibility check](#xbox-compatibility) to verify the
loaded Python version and module path.

## Debugging the Python DLL in Visual Studio 2003

From the repository root, build the Debug package with Clang, LLD and the
VC7 import libraries in the SDK image. This command also runs the Wine
tests. Omit `--test` to build without Wine.

```sh
python3 lib/libPython/XBOXbuild/ai/build.py --debug --test --lsdk "$HOME/lsdk.img"
```

The result is `lib/libPython/XBOXbuild/ai/BUILD/3.15.3/debug/python315-vc7.zip`.
It includes the unoptimized DLL, a VC7 PDB, a link map, the standard
library and the exact C sources and headers referenced by the line tables.

1. Stop debugging. Extract the ZIP directly into `C:\python315` on the
   Windows PC. Check for `C:\python315\python315.pdb` and
   `C:\python315\Python\getversion.c`.
2. Copy `python315.dll` and `python315.zlib` from that same ZIP to
   `Q:\system\python\` on the Xbox. Keep the PDB and sources on the PC.
3. Enable `ENABLE_SYMBOL_LOADING=1` in **Debug | Xbox** or uncomment
   `#define ENABLE_SYMBOL_LOADING 1` in
   [DllLoader.cpp](../../../../xbmc/cores/DllLoader/DllLoader.cpp). Rebuild
   Xodi with the 3.15 bindings. Keep `ENABLE_SYMBOL_UNLOADING` disabled.
4. In [XBPython.cpp](../../../../xbmc/interfaces/python/XBPython.cpp), set
   a breakpoint on the log statement containing `Py_GetVersion()` in
   `XBPython::OnScriptInitialized`. Launch with the debugger attached and
   start a Python add-on. This stops after the DLL has loaded and bound.
5. Check the Modules window for `python315.dll` and `Symbols loaded`.
   Open `C:\python315\Python\getversion.c` and set F9 on line 29,
   `_Py_InitVersion();`. Press F5, then F11 to enter `_Py_InitVersion`.
   Starting at the C breakpoint avoids stepping through Xodi's assembly
   jump wrappers. For a variable check, break in `Python\pylifecycle.c`
   at line 1618 in `Py_InitializeFromConfig`. For Xodi's `Py_Initialize()`
   call, `config->isolated` is still unset (`-1`) at entry.

These breakpoints step through CPython's C implementation. The debugger
does not interpret add-on `.py` files. Symbol registration stays opt-in
and requires an attached debugger. Xodi keeps registered modules resident,
so restart the debug session after replacing the DLL or symbols.

The Debug build uses `-O0`, CodeView, frame pointers and 4 KiB file
alignment for XBDM. It keeps `NDEBUG`, the MSVCR71 runtime and the host's
existing ABI. CPython's separate `Py_DEBUG` mode would add a field to
`PyConfig` that the Xodi binding layer does not allocate.
[debug.c](../compat/debug.c) supplies Win32 header helpers that Clang typically
inlines in Release. The Debug import audit is in `debug/loader-report.md`.
The Debug DLL exposes all 148 symbols checked by the audit. Xodi lacks
39 of its 232 Windows imports. The same 39 imports are missing in Release.
Wine supplies Windows imports, so its tests do not establish Xbox runtime
compatibility.

[vc7_pdb.py](vc7_pdb.py) converts the original LLD PDB in `debug/` to
`debug/vc7/python315.pdb`, which is the copy included in the ZIP. It keeps
the GUID and age, converts the type and source indexes, maps C13 lines to
VC7 C11 tables, and translates Clang's variable and frame records. It
checks the source checksums before packaging. VC7 cannot represent separate
inline call frames or every indirect local variable location. A breakpoint
in a header shared by several compilation units may bind to a nearby line.
Prefer a breakpoint in the calling C file in that case.

With `--debug --test`, [the package check](tests/verify_vc7.py) verifies
the DLL and PDB identifiers, packaged sources, link map, and the step-in
addresses and argument locations for the three startup functions above.
For a new build, always deploy the matching DLL and PDB. To repeat just the
conversion in the original source tree, run

```sh
cd lib/libPython/XBOXbuild/ai
python3 vc7_pdb.py BUILD/3.15.3/debug/python315.pdb BUILD/3.15.3/debug/vc7/python315.pdb
```

## Build on Linux

The default LSDK mount is `~/lsdk`. Pass `-DLSDK=/path/to/sdk` to CMake
or `--lsdk /path/to/sdk` to `build.py`. The script also accepts the
`LSDK` environment variable or an image path and uses 7-Zip to extract
the required files from an image under the build directory.
For a mounted or extracted tree, the following paths must resolve with
the indicated spelling on a case-sensitive filesystem.

| Directory | Files |
| --- | --- |
| `vc7/lib` | `msvcrt.lib`, `oldnames.lib`, `kernel32.lib` |
| `vc7_psdk/lib` | `advapi32.lib`, `ws2_32.lib`, `version.lib` |
| `vc7_psdk/include` | `winver.h` |

The CMake commands above need CMake 3.25+, Ninja, a native Linux C build
environment, GNU Make, `clang`, `llvm-rc` and `lld-link`. Clang uses the Win32
headers and selected musl math sources from Zig's libc tree. Override
`/usr/lib/zig/libc` with `-DZIG_LIBC=/path/to/libc` in CMake or the `ZIG_LIBC`
environment variable for `build.py`. CMake uses the repository's zlib.
The tested versions were Clang 23.1.7, Zig 0.17.1 and zlib 1.3.2.

`build.py` uses Python 3.8+ and `llvm-readobj` in place of CMake. To override
its paths or limit parallelism, run

```sh
python3 lib/libPython/XBOXbuild/ai/build.py --stdlib -j 8 --lsdk "$HOME/lsdk" \
  --zig-libc /usr/lib/zig/libc --zlib lib/zlib/zlib
```

Git ignores the script's output directory, `lib/libPython/XBOXbuild/ai/BUILD/3.15.3/`.
Move that directory aside for a clean rebuild. Make and Ninja reuse unchanged
inputs on subsequent runs.

| Output | Contents |
| --- | --- |
| `python315.dll` | 32-bit x86 DLL with base relocations, preferred base `0x1E000000` |
| `python315.zlib` | Deflated ZIP of Xbox standard library sources with `--stdlib`, `--test` or `--stdlib-only DIR` |
| `python315.lib` | Import library for a host using link-time binding |
| `python315.pdb`, `python315.map` | Debug information and link map |
| `imports.txt`, `exports.txt` | PE headers, TLS directory, static imports and exported symbols |
| `loader-report.md` | Fresh comparison against the current Xodi sources |
| `configure.log`, `freeze.log`, `build.log` | Native configuration, frozen headers and target build logs |

## Xbox runtime patches

The cross-build defines `PY_XBOX` for the [core project](../../python/PCbuild/pythoncore.vcxproj).
The Linux tools retain upstream startup, file and threading behavior.

- [Path initialization](../../python/Modules/getpath.c) uses CPython's
  standard Windows search rules. Xodi calls `Py_Initialize()` after
  [`init_emu_environ()`](../../../../xbmc/cores/DllLoader/exports/emu_msvcrt.cpp)
  sets `PYTHONHOME` to `Q:\system\python`. The loader's `PYTHONPATH` lists
  `python315.zlib`, `DLLs` and `Lib` in that directory, in that order.
  Xodi prepends the add-on directory later. CPython can warn about a missing
  standard library directory if neither `python315.zip` nor `Lib` exists,
  even when imports from `python315.zlib` work.
  Isolated hosts ignore the environment and must supply the archive path
  explicitly. The Wine test uses `bindings._pth` for this.
  Ordinary startup requests signal handlers and isolated startup skips
  them. Both modes import `site` and allow bytecode writes by default.
- [`os.environ`](../../python/Modules/posixmodule.c) reads UTF-8 keys and values
  from Xodi's `__p__environ` table. The [loader](../../../../xbmc/cores/DllLoader/exports/emu_msvcrt.cpp)
  converts `_wputenv` calls to UTF-8 and updates the same table. Use
  `os.reload_environ()` to pick up changes made outside the Python mapping.
- The installer and [build.py](build.py) share the same archive filter for
  [Lib](../../python/Lib). It skips tests, demos, desktop tools and modules
  that need unavailable native APIs, including `asyncio`, `multiprocessing`,
  `ctypes`, LZMA, Zstandard and the CJK codecs. Thread pools remain available.
  The build checks all archive CRCs. Xodi supplies `xbmc` and other built-in
  add-on modules.
- [File operations](../../python/Python/fileutils.c) use VC7 stat records with
  a 2 GiB minus one byte size limit. [`os.open` and `os.truncate`](../../python/Modules/posixmodule.c)
  use the standard Windows `_wopen` import. Xodi converts the path to UTF-8
  and delegates to `dll_open`. It rejects append, exclusive create and create
  without truncate with `ENOSYS`. Wine supplies its own `_wopen`.
- The [DLL loader](../../../../xbmc/cores/DllLoader/exports/emu_msvcrt.cpp)
  uses the XDK CRT for `_get_osfhandle`, `_open_osfhandle`, `_dup` and `_dup2`.
  Xodi reserves descriptors starting at 2048 for virtual `CFile` objects.
  These descriptors cannot be inherited. Handle lookup and `os.dup()` on
  an open virtual file fail with `ENOSYS`. `os.dup2()` accepts the same open
  descriptor as both arguments. Redirecting a virtual file or one of Xodi's
  standard streams returns `ENOSYS`. Xbox builds omit `os.pipe()`,
  `os.get_blocking()` and `os.set_blocking()`.
- Standard input is unavailable. The bootstrap printers write UTF-8 but
  report `None` for their encoding. Their `isatty()` result follows the CRT
  descriptor, so a terminal and redirected output can give different results.
- [Thread state](../../python/PC/dl_nt.c) uses three dynamically allocated TLS
  slots for the attached thread state, GIL state and import package context.
  The slots survive interpreter restarts and are freed at DLL detach.
  Verification rejects static PE TLS, which the Xbox loader does not initialize.
- [Time](../../python/Modules/timemodule.c) releases the GIL and uses `Sleep` or
  a timed event wait with a monotonic deadline. Path case normalization uses
  the Python fallback in `ntpath`. Windows version queries skip resource
  probing, and a failed random hash seed request can be retried.
- Xodi callers defined by `_XBOX` and `_XBMC` use local entry points and
  the release ABI. For VC7.1 the headers omit the atomic and mutex inlines
  that require `intrin.h` and use the older form of `__declspec(deprecated)`.
  The [buffer typemap](../../../../xbmc/interfaces/python/typemaps/python.buffer.intm)
  calls `PyBytes_Size` through the DLL because the inline size check in
  Debug would link directly to `PyLong_Type` and `PyBool_Type`.
  Xodi [binds](../../XBPythonDllSymbols.inc) `Py_fopen` directly to open scripts.
  The linker explicitly exports the iterator sentinel `_PyObject_NextNotImplemented`.

## Build choices

- CPython 3.15 uses frozen headers in place of the old `regen-deepfreeze`
  target. Its own native bootstrap tools generate `FROZEN_FILES_OUT` and
  `getpath.h` out of tree. The Win32 build uses `PC/pyconfig.h`.
- The target is `i686-pc-windows-msvc`, Pentium III, SSE2 disabled, with the
  GIL and CPython's semaphore-based condition variables. For `PY_XBOX`,
  [pyconfig.h](../../python/PC/pyconfig.h) keeps `WITH_PYMALLOC` enabled and
  leaves `WITH_MIMALLOC` undefined.
  JIT, tier 2, remote debugging and x64 vector sources are disabled.
- The repository's zlib sources supply the built-in `zlib` and `binascii`
  modules. The project normally links a separate zlib-ng library.
- [posixmodule.c](../../python/Modules/posixmodule.c) and [win32.c](../compat/win32.c)
  include `<processsnapshot.h>` directly. The lowercase spelling matches Zig's
  header on case-sensitive filesystems.
- Clang defines `__GNUC__` for Zig's Win32 headers. For `PY_XBOX`,
  [pyconfig.h](../../python/PC/pyconfig.h) skips the GCC compiler settings so
  `sys.version` reports Clang, the x86 target and the MSVC runtime version.
- For `PY_XBOX`, [pyconfig.h](../../python/PC/pyconfig.h) defines
  `HAVE_GCC_ASM_FOR_X87` to enable the x87 helpers in
  [pymath.c](../../python/Python/pymath.c).
  [pycore_pymath.h](../../python/Include/internal/pycore_pymath.h) uses these
  helpers to set 53-bit precision during float conversions and restore the
  previous settings afterward. VC7.1 lacks the MSVC helper `__control87_2`.
- `lld-link /nodefaultlib` links the six Microsoft libraries above. The DLL
  imports `MSVCR71.dll`. There is no UCRT, MinGW runtime or external zlib DLL.
  LLD warns about legacy CodeView records in some VC7.1 objects. Debug
  information for those CRT objects may be incomplete.

## Compatibility functions and stubs

This section describes the default build with the local compatibility code.

### Math functions

[legacy_math.c](../compat/legacy_math.c) implements `fmin` and `fmax` with NaN
and signed-zero handling, and `log2` with the x87 `FYL2X` instruction.
`fma` uses musl's software fused operation with 53-bit x87 precision,
restores the caller's mode and handles double rounding of tiny products with
zero addends. Only `fma.c` uses Zig's Win32 `<math.h>` among the musl sources.
The build maps its `scalbn` call to VC7.1's `ldexp` because both scale by
powers of two on x86.

### Windows APIs

[win32.c](../compat/win32.c) looks up these functions by name at runtime.
The table describes the behavior when the native entry point is unavailable.

| API | Fallback or limitation |
| --- | --- |
| `GetCurrentThreadStackLimits` | Uses `VirtualQuery` where available. For Xbox kernel stacks, reads the current thread's `StackLimit` and `StackBase` directly from `FS:[8]` and `FS:[4]`. Checks that the bounds contain the current frame before using them for recursion protection. |
| `SetThreadStackGuarantee` | Supports CPython's zero-size query with no extra guarantee. A request to change the size fails. |
| `GetSystemTimePreciseAsFileTime` | Calls `GetSystemTimeAsFileTime`. The actual clock can be coarser than Python reports. |
| `PssCaptureSnapshot`, `PssQuerySnapshot`, `PssFreeSnapshot` | Return `ERROR_CALL_NOT_IMPLEMENTED` if the process snapshot fallback for `os.getppid()` is unavailable. |
| `AddDllDirectory`, `RemoveDllDirectory` | Return a null cookie or false. The DLL search path stays unchanged. |
| `SetFileInformationByHandle` | Returns false. Handle-based metadata changes can fail. |

The failure stubs returning false or null set the Win32 last error to
`ERROR_CALL_NOT_IMPLEMENTED`. Snapshot calls return their status directly.

### Additional Xbox adapters

[win32.c](../compat/win32.c) implements `_chsize_s` using the SDK's `_chsize`.
The loader build uses `dll_chsize_s`. Both return zero on success or the
error number on failure. Negative lengths return `EINVAL` and lengths above
`LONG_MAX` return `EFBIG` before conversion to a signed 32-bit length.

[win32.c](../compat/win32.c) resolves `GetModuleHandleW` through Xodi's narrow
module lookup. `GetCurrentDirectoryW` reports `Q:\`, `GetFullPathNameW` resolves
ordinary paths against that root within `MAX_PATH`, and `SetCurrentDirectoryW`
fails with `ERROR_CALL_NOT_IMPLEMENTED`. `SwitchToThread` yields with
`Sleep(0)` and returns false because the scheduler does not report whether a
different thread ran.

### Existing compatibility layer

| Source | Functions and limits |
| --- | --- |
| [crt.c](../compat/crt.c) | `__acrt_iob_func`, `__sys_nerr`, `__sys_errlist`, `__timezone` and `__daylight` expose VC7.1 data. `_set_abort_behavior` reports the fixed diagnostic flag and sets `ENOSYS` for unsupported changes. |
| [crt.c](../compat/crt.c) | Implements `wcsnlen`, `wcscpy_s`, `wcscat_s`, `wcstok_s`, `_localtime32_s` and `_gmtime32_s`. Time uses 32-bit seconds. |
| [xboxruntime.cmake](../cmake/xboxruntime.cmake) and [build.py](build.py) | Linker aliases map the 32-bit time, mktime, wstat and fstat spellings to VC7.1 and the vsnprintf references to `_vsnprintf`. |
| [paths.c](../compat/paths.c) | `PathCchCombineEx` and `PathCchSkipRoot` handle ordinary drive and UNC paths. Device namespaces and extended-length paths are unsupported. |
| [legacy_math.c](../compat/legacy_math.c) and musl from Zig's libc tree | Provide `acosh`, `asinh`, `atanh`, `erf`, `erfc`, `expm1`, `nextafter`, `round`, `trunc`, `log1p`, `exp2` and `cbrt`. |
| [win32.c](../compat/win32.c) | `FindFirstFileW` and `FindNextFileW` use UTF-8 and narrow find functions with `MAX_PATH` buffers and no alternate filename. |
| [win32.c](../compat/win32.c) | `FormatMessageW`, `CreateSymbolicLinkW`, `GetFinalPathNameByHandleW` and `GetFileInformationByHandleEx` fail with `ERROR_CALL_NOT_IMPLEMENTED` if absent. |
| [win32.c](../compat/win32.c) | `GetActiveProcessorCount` uses `GetSystemInfo` for group 0 or all groups. |
| [win32.c](../compat/win32.c) | `BCryptGenRandom` supports only the system-preferred provider via `advapi32!SystemFunction036`. Lookup and provider failures propagate to Python. |

## Xbox compatibility

For a matching 3.15 XBE, put **both** files in `Q:\system\python\` and run
a small script that imports `sys`, `json` and `xbmc` and logs the Python version
and module path. An example is

```python
import json
import sys
import xbmc

xbmc.log(f"Python {sys.version} loaded {json.__file__}", xbmc.LOGINFO)
```

The [loader report](loader-report.md) lists 34 of 230 static imports missing
from Xodi's Xbox export tables for the default Release build. The DLL provides
all 148 Python symbols checked by the audit. `build.py` regenerates the report
under the output directory. Run `python3 lib/libPython/XBOXbuild/ai/audit.py` to
compare the saved PE reports with the loader sources again.

Runtime lookups fall outside the static import count. Xodi supplies
`SystemFunction036`. The log can show failed lookups
for `GetCurrentThreadStackLimits` and `SetThreadStackGuarantee` before the
DLL uses the fallbacks above. CPython also probes `kernelbase.dll` for
optional thread names. The current system tables lack
`GetThreadDescription`, `SetThreadDescription`, `NtQueryInformationProcess`
and `ShellExecuteW`.

## Verification

With Wine and 32-bit application support installed, run

```sh
python3 lib/libPython/XBOXbuild/ai/build.py --test
```

The tests create a temporary Wine prefix and private Q drive. The
private runtime uses only the built DLL and the source archive.
The [stack limits test](tests/stack_limits.c) disables native lookup and
simulates both a failed `VirtualQuery` and a null allocation base. It checks
the fallback against Wine's thread information block.
The [embedding test](tests/embed.c)
runs the [smoke script](tests/default.py) in the main interpreter and a
subinterpreter across two initialize/finalize cycles. It verifies compatibility
startup, environment reads, writes and deletions, ZIP imports, file access,
native descriptor duplication, the absence of pipe and blocking APIs,
resizing and overflow handling, sibling imports, threads, math and sleep.
The [binding test](tests/bindings.cpp) compiles Xodi's actual entry points
against the 3.15 headers without linking the Python import library. It checks
rejection of an incomplete symbol table and exercises two DLL load/unload
cycles with explicit isolated startup. Each cycle runs
[Hello World](../../python/Lib/__hello__.py) via
`PyRun_SimpleString`, runs the smoke script via `Py_fopen` and
`PyRun_FileExFlags`, and imports native test modules.

Wine supplies its loader, Windows services and CRT.
The tests do not exercise Xodi's Xbox PE loader, the generated
`xbmc` modules or a full add-on on hardware.
