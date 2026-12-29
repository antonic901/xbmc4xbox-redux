#!/usr/bin/env python3
"""Cross-compile CPython 3.15.3 for Xbox and audit its imports."""

import argparse
import os
from pathlib import Path
import re
import shlex
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory
from xml.etree import ElementTree
from zipfile import ZIP_DEFLATED, ZipFile

AI = Path(__file__).resolve().parent
ROOT = AI.parent
SRC = ROOT.parent / "python"
PROJECT = SRC / "PCbuild/pythoncore.vcxproj"
COMPAT = ROOT / "compat"
OUT = AI / "BUILD" / "3.15.3"
NATIVE = OUT / "native"

TARGET = [
    "--target=i686-pc-windows-msvc", "-march=pentium3", "-mno-sse2",
    "-fms-compatibility-version=13.10",
]
CODEGEN = ["-g", "-gcodeview", "-fno-omit-frame-pointer", "-ffunction-sections", "-fdata-sections"]
# The Win32 headers shipped with Zig use GNU extensions. Keep the MSVC ABI.
WINDOWS = ["-fgnuc-version=4.2.1", "-D_X86_=1"]
CRT = [
    "-D_WIN32", "-DWIN32", "-D_DLL", "-D_MT", "-DNDEBUG",
    "-D_USE_32BIT_TIME_T", "-D__MSVCRT_VERSION__=0x0710", "-D__USE_MINGW_ANSI_STDIO=0",
]
CORE = CRT + ["-DPY_XBOX", "-D_WINDLL", "-D_PY_EMULATED_WIN_CV=1"]
LIBRARIES = [
    "vc7/lib/msvcrt.lib", "vc7/lib/oldnames.lib", "vc7/lib/kernel32.lib",
    "vc7_psdk/lib/advapi32.lib", "vc7_psdk/lib/ws2_32.lib", "vc7_psdk/lib/version.lib",
]
SDK_FILES = LIBRARIES + ["vc7_psdk/include/winver.h"]
LINK = [
    "/dll", "/machine:x86", "/nodefaultlib", "/safeseh:no", "/base:0x1e000000",
    "/fixed:no", "/dynamicbase:no", "/opt:ref", "/opt:noicf", "/debug:full",
    "/out:python315.dll", "/implib:python315.lib", "/pdb:python315.pdb", "/map:python315.map",
    "/timestamp:0", "/alternatename:__time32=_time", "/alternatename:__mktime32=_mktime",
    "/alternatename:__wstat32=__wstat", "/alternatename:__fstat32=__fstat",
    "/alternatename:_fstat32=__fstat",
    "/alternatename:___ms_vsnprintf=__vsnprintf",
    "/alternatename:_vsnprintf=__vsnprintf",
    # Keep the iterator sentinel's identity.
    "/export:_PyObject_NextNotImplemented",
]


def extract_sdk(image):
    """Read just the libraries and resource header used by this build."""
    if not shutil.which("7z"):
        raise ValueError("An LSDK image requires 7z")
    sdk = OUT / "lsdk"
    for name in SDK_FILES:
        path = sdk / name
        path.parent.mkdir(parents=True, exist_ok=True)
        data = subprocess.check_output(["7z", "e", "-so", "-ssc-", image, name])
        if not data:
            raise ValueError(f"Missing {name} in {image}")
        if not path.exists() or path.read_bytes() != data:
            path.write_bytes(data)
    return sdk


def run_logged(command, cwd, log_name, **kwargs):
    log = OUT / log_name
    with log.open("w") as stream:
        result = subprocess.run(command, cwd=cwd, stdout=stream, stderr=subprocess.STDOUT, **kwargs)
    if result.returncode:
        lines = log.read_text(errors="replace").splitlines()
        errors = [line for line in lines if "error:" in line]
        print("\n".join(errors[:10] or lines[-25:]), file=sys.stderr)
        raise SystemExit(f"{command[0]} failed. See {log}")


def freeze(jobs):
    """Use this release's own bootstrap interpreter, never the system bytecode."""
    NATIVE.mkdir(parents=True, exist_ok=True)
    makefile = NATIVE / "Makefile"
    configure = SRC / "configure"
    if not makefile.exists() or configure.stat().st_mtime > makefile.stat().st_mtime:
        print("Configuring native freeze tools", flush=True)
        run_logged([configure, "--without-ensurepip", "--disable-test-modules"],
                   NATIVE, "configure.log", env=dict(os.environ, CC="clang", CFLAGS="-O0 -g0"))
    print("Generating frozen modules", flush=True)
    # Use the upstream list without regenerating anything in the source tree.
    run_logged(["make", f"-j{jobs}", "-f", "Makefile", "-f", "-",
                "PYTHON_FOR_FREEZE=./_bootstrap_python -B", "xbox-freeze"],
               NATIVE, "freeze.log", env=dict(os.environ, PYTHONDONTWRITEBYTECODE="1"),
               input=b"xbox-freeze: $(FROZEN_FILES_OUT) Python/frozen_modules/getpath.h\n")


def definitions(element):
    """Expand the Win32 Release properties used in pythoncore.vcxproj."""
    flags = []
    for node in element.findall("{*}PreprocessorDefinitions"):
        # Only the zlib and GIL-dependent settings apply to this Win32 build.
        if node.get("Condition") not in (None, "$(IncludeExternals)", "$(DisableGil) != 'true'"):
            continue
        for value in node.text.split(";"):
            value = value.strip()
            if not value or value == "%(PreprocessorDefinitions)":
                continue
            value = value.replace("$(SysWinVer)", "3.15-32").replace("$(PyDebugExt)", "")
            value = value.replace("$(PyVPath)", r"..\\..")
            value = value.replace("$(Py3DllName)", "python3").replace("$(Abi3tDllName)", "python3t")
            if "$(" in value:
                raise ValueError(f"Unresolved MSBuild property in {value}")
            flags.append("-D" + value)
    return flags


def project_sources(project, zlib):
    # Match the Xbox built-ins in PC/config.c and cmake/pythoncore.cmake.
    excluded = {
        "_winapi.c", "mmapmodule.c", "msvcrtmodule.c", "winreg.c",
        "_codecs_cn.c", "_codecs_hk.c", "_codecs_iso2022.c",
        "_codecs_jp.c", "_codecs_kr.c", "_codecs_tw.c",
    }
    common = definitions(project.find(".//{*}ItemDefinitionGroup/{*}ClCompile"))
    common += [
        "-I", SRC / "Include", "-I", SRC / "Include/internal", "-isystem", SRC / "PC",
        "-I", SRC / "Python", "-I", SRC / "Modules", "-I", zlib,
        "-I", SRC / "Modules/_hacl", "-I", SRC / "Modules/_hacl/include",
    ]
    # Put the native headers after PC/pyconfig.h on the target search path.
    special = {
        "getpath.c": ["-idirafter", NATIVE],
        "frozen.c": ["-iquote", NATIVE / "Python"],
    }
    for item in project.findall(".//{*}ClCompile[@Include]"):
        if item.get("Condition") == "'$(Platform)' == 'x64'":
            continue
        name = item.get("Include").replace("\\", "/")
        if name.startswith("../"):
            path = SRC / name[3:]
        else:
            raise ValueError(f"Unknown project source {name}")
        if path.name in excluded:
            continue
        flags = common + definitions(item) + special.get(path.name, [])
        yield path, CORE + flags

    # PCbuild links zlib-ng in compatibility mode. Use the repository's zlib
    # directly so the built-in zlib and binascii modules need no external DLL.
    for name in ("adler32", "compress", "crc32", "deflate", "infback", "inffast",
                 "inflate", "inftrees", "trees", "uncompr", "zutil"):
        yield zlib / f"{name}.c", CRT + ["-I", zlib]


def ninja_args(args):
    return shlex.join(map(str, args)).replace("$", "$$")


def ninja_path(path):
    return str(path).replace("$", "$$").replace(" ", "$ ").replace(":", "$:")


def compatibility_sources(libc, windows, loader_imports):
    if not loader_imports:
        yield COMPAT / "crt.c", ["-ffreestanding"]
        yield COMPAT / "win32.c", ["-ffreestanding", *windows]
    for name in ("paths", "legacy_math"):
        yield COMPAT / f"{name}.c", ["-ffreestanding"]
    for name in ("acosh", "asinh", "atanh", "erf", "expm1", "fma", "nextafter"):
        flags = ["-ffreestanding", "-I", COMPAT]
        if name == "acosh":
            flags.append("-Dacosh=musl_acosh")
        if name == "fma":
            # Use the Win32 math declarations and VC7's binary scaling function.
            flags += [*windows, "-D__CRT__NO_INLINE", "-Dfma=musl_fma", "-Dscalbn=ldexp",
                      "-Wno-shift-op-parentheses",
                      "-I", libc / "musl/src/internal", "-I", libc / "musl/arch/i386"]
        yield libc / f"musl/src/math/{name}.c", flags


def generate(args):
    project = ElementTree.parse(PROJECT)
    windows = WINDOWS + ["-isystem", args.zig_libc / "include/any-windows-any"]
    units = [(path, windows + flags) for path, flags in project_sources(project, args.zlib)]
    print(f"Building {len(units)} project files with {args.zlib}", flush=True)
    units.extend(compatibility_sources(args.zig_libc, windows, args.loader_imports))
    target = TARGET + ["-Oz"] + CODEGEN
    link = LINK.copy()
    if args.debug:
        # Keep Xodi's PyConfig layout and MSVCR71 imports. Py_DEBUG adds
        # fields to the host ABI. Disable optimization for source stepping.
        target = TARGET + ["-O0"] + CODEGEN + ["-gno-column-info"]
        units.append((COMPAT / "debug.c", ["-ffreestanding"] + windows + CRT))
        # XBDM reports .text by file offset. Keep it at the actual code RVA.
        link += ["/filealign:4096", r"/pdbaltpath:C:\python315\python315.pdb"]

    # FIELD3 encodes micro * 1000 + release level * 10 + serial for 3.15.3 final.
    rc = ["llvm-rc", "/C", "1252", "/I", "../Include", "/I", args.lsdk / "vc7_psdk/include",
          "/D", 'ORIGINAL_FILENAME="python315.dll"', "/D", "FIELD3=3150",
          "/fo", OUT / "python_nt.res", "python_nt.rc"]
    lines = [
        "rule cc",
        f"  command = clang {ninja_args(target)} -std=gnu11 $flags -MD -MF $out.d -c $in -o $out",
        "  depfile = $out.d",
        "  deps = gcc",
        "  description = Clang $in",
        "rule rc",
        f"  command = cd {ninja_args([SRC / 'PC'])} && {ninja_args(rc)}",
        "rule link",
        f"  command = lld-link {ninja_args(link)} $in",
        "  description = Linking python315.dll",
    ]
    objects = []
    for path, flags in units:
        if not path.is_file():
            raise FileNotFoundError(f"Missing build input {path}")
        obj = f"obj/{path.name}.obj"
        if obj in objects:
            raise ValueError(f"Duplicate object name {obj}")
        objects.append(obj)
        lines.extend([f"build {obj}: cc {ninja_path(path)}", f"  flags = {ninja_args(flags)}"])

    resources = [SRC / "PC/python_nt.rc", SRC / "PC/python_ver_rc.h", SRC / "PC/python.manifest",
                 SRC / "Include/patchlevel.h", args.lsdk / "vc7_psdk/include/winver.h"]
    lines.append("build python_nt.res: rc " + " ".join(map(ninja_path, resources)))
    inputs = objects + ["python_nt.res"]
    if args.loader_imports:
        inputs.extend(ninja_path(ROOT / "xbox" / name)
                      for name in ("kernel32.lib", "advapi32.lib", "msvcrt.lib"))
    inputs.extend(ninja_path(args.lsdk / p) for p in LIBRARIES)
    lines.append("build python315.dll python315.lib python315.pdb python315.map: link " +
                 " ".join(inputs))
    (OUT / "build.ninja").write_text("\n".join(lines) + "\n")


def verify(loader_imports):
    def report(name, *options):
        text = subprocess.check_output(["llvm-readobj", *options, "python315.dll"], cwd=OUT, text=True)
        (OUT / name).write_text(text)
        return text

    imports = report("imports.txt", "--file-headers", "--coff-imports", "--coff-tls-directory")
    exports = report("exports.txt", "--coff-exports")
    names = set(re.findall(r"^  Name: (\S+)", exports, re.M))
    required = {"Py_Version", "Py_GetVersion", "Py_Initialize", "Py_InitializeFromConfig",
                "Py_FinalizeEx", "Py_NewInterpreter", "Py_EndInterpreter", "PyRun_SimpleString",
                "_PyObject_NextNotImplemented", "Py_fopen"}
    if required - names:
        raise ValueError(f"Missing Python exports {sorted(required - names)}")
    # zlib is compiled into the core. Its initializer has internal visibility.
    if "_PyInit_zlib " not in (OUT / "python315.map").read_text():
        raise ValueError("The built-in zlib module is missing")
    if ("IMAGE_FILE_MACHINE_I386" not in imports or "IMAGE_FILE_DLL" not in imports or
            not re.search(r"BaseRelocationTableSize: 0x[1-9A-Fa-f]", imports)):
        raise ValueError("Expected a relocatable x86 DLL")
    if not re.search(r"TLSTableSize: 0x0$", imports, re.M):
        raise ValueError("Xodi requires a DLL without static PE thread-local storage")
    dlls = {s.lower() for s in re.findall(r"^  Name: (\S+)", imports, re.M)}
    required_dlls = {"msvcr71.dll"}
    if loader_imports:
        required_dlls.add("msvcrt.dll")
    allowed = required_dlls | {"kernel32.dll", "advapi32.dll", "ws2_32.dll", "version.dll"}
    if dlls - allowed or required_dlls - dlls:
        raise ValueError(f"Unexpected DLL dependencies {sorted(dlls)}")
    print(f"Verified {len(names)} exports and imports from {', '.join(sorted(dlls))}")
    audit = subprocess.check_output([sys.executable, AI / "audit.py",
                                     OUT / "imports.txt", OUT / "exports.txt"], text=True)
    (OUT / "loader-report.md").write_text(audit)
    print(OUT / "python315.dll")
    print(OUT / "loader-report.md")


def package_stdlib():
    """Create a deflated source ZIP readable by the target's built-in zipimport."""
    skip_dirs = {
        "__pycache__", "test", "tests", "unittest", "ensurepip", "venv", "idlelib",
        "tkinter", "turtledemo", "__phello__", "_pyrepl", "pydoc_data",
        "asyncio", "multiprocessing", "ctypes", "curses",
    }
    skip_files = {
        "__hello__.py", "this.py", "antigravity.py", "turtle.py",
        "_aix_support.py", "_android_support.py", "_apple_support.py",
        "_ios_support.py", "_osx_support.py", "_pyio.py",
        "concurrent/futures/process.py", "subprocess.py", "imaplib.py",
        "webbrowser.py", "pdb.py", "doctest.py", "pty.py", "tty.py",
        # xmlrpc.server imports pydoc, which needs _winapi through sysconfig.
        "pydoc.py", "xmlrpc/server.py",
        "compression/lzma.py", "lzma.py", "dbm/gnu.py", "dbm/ndbm.py",
    }
    lib = SRC / "Lib"
    archive = OUT / "python315.zlib"
    with TemporaryDirectory(dir=OUT) as temp:
        candidate = Path(temp) / archive.name
        with ZipFile(candidate, "w", ZIP_DEFLATED) as output:
            for source in sorted(lib.rglob("*.py")):
                name = source.relative_to(lib)
                if skip_dirs.intersection(name.parts):
                    continue
                member = name.as_posix()
                if member in skip_files or member.startswith(("compression/zstd/",
                                                              "profiling/sampling/")):
                    continue
                # The generated CJK codecs import the six _codecs_* modules omitted on Xbox.
                if name.parts[0] == "encodings" and b"import _codecs_" in source.read_bytes():
                    continue
                output.write(source, member)
        with ZipFile(candidate) as check:
            names = set(check.namelist())
            if not {"encodings/__init__.py", "encodings/utf_8.py", "json/__init__.py"} <= names:
                raise ValueError("Incomplete standard library archive")
            bad = check.testzip()
            if bad is not None:
                raise ValueError(f"Corrupt ZIP member: {bad}")
        candidate.replace(archive)
    print(f"{archive} ({len(names)} Python sources)")


def package_debug(args):
    from vc7_pdb import convert_pdb

    pdb = OUT / "vc7/python315.pdb"
    files = convert_pdb(OUT / "python315.pdb", pdb, args.zig_libc, args.zlib)
    files.update({
        "LICENSE": SRC / "LICENSE", "zlib/LICENSE": args.zlib / "LICENSE",
        "zig/musl/COPYRIGHT": args.zig_libc / "musl/COPYRIGHT",
        "zig/mingw/COPYING": args.zig_libc / "mingw/COPYING",
        "python315.pdb": pdb,
    })
    for extension in ("dll", "map", "zlib"):
        name = "python315." + extension
        files[name] = OUT / name
    archive = OUT / "python315-vc7.zip"
    with TemporaryDirectory(dir=OUT) as temp:
        candidate = Path(temp) / archive.name
        with ZipFile(candidate, "w", ZIP_DEFLATED) as output:
            for name, source in sorted(files.items()):
                output.write(source, name)
        candidate.replace(archive)
    print(archive)


def test_core(args):
    """Exercise the DLL as an embedding host without changing the user's Wine drives."""
    tests = AI / "tests"
    with TemporaryDirectory(dir=OUT) as temp:
        work = Path(temp)
        drive = work / "drive-q"
        runtime = drive / "system/python"
        addon = drive / "addons/smoke"
        runtime.mkdir(parents=True)
        addon.mkdir(parents=True)
        for name in ("python315.dll", "python315.zlib"):
            shutil.copyfile(OUT / name, runtime / name)
        # The isolated host ignores PYTHONPATH. Give only that executable
        # an explicit path to the archive, which has a nonstandard suffix.
        (runtime / "bindings._pth").write_text("python315.zlib\nimport site\n")
        shutil.copyfile(tests / "default.py", addon / "default.py")
        (addon / "sibling.py").write_text("value = 42\n")

        compile_flags = ["clang", *TARGET, "-Oz", *CODEGEN, *WINDOWS, *CRT,
                         "-I", SRC / "Include", "-isystem", SRC / "PC",
                         "-isystem", args.zig_libc / "include/any-windows-any"]
        link_flags = ["lld-link", "/machine:x86", "/nodefaultlib", "/safeseh:no",
                      "/stack:393216", "/subsystem:console"]
        libraries = [args.lsdk / p for p in LIBRARIES]
        subprocess.run([*compile_flags, "-std=gnu11", "-c", tests / "stack_limits.c",
                        "-o", "stack_limits.obj"], cwd=runtime, check=True)
        subprocess.run([*link_flags, "/out:stack_limits.exe", "stack_limits.obj",
                        OUT / "obj/win32.c.obj", OUT / "obj/paths.c.obj", *libraries],
                       cwd=runtime, check=True)

        subprocess.run([*compile_flags, "-std=gnu11", "-DPy_ENABLE_SHARED",
                        "-c", tests / "embed.c", "-o", "embed.obj"], cwd=runtime, check=True)
        subprocess.run([*link_flags, "/out:embed.exe", "embed.obj", OUT / "python315.lib", *libraries],
                       cwd=runtime, check=True)

        # Link Xodi's actual entry points without the CPython import library.
        xbmc = ROOT.parents[2] / "xbmc"
        # Zig's Win32 headers use constexpr. The VC7 CRT has only unsized delete.
        objects = []
        for source in (tests / "bindings.cpp", ROOT.parent / "XBPythonDll.cpp",
                       xbmc / "cores/DllLoader/LibraryLoader.cpp"):
            obj = source.stem + ".obj"
            subprocess.run([*compile_flags, "-std=c++14", "-fno-exceptions", "-fno-rtti",
                            "-fno-sized-deallocation", "-D_XBOX", "-D_XBMC",
                            "-I", ROOT.parents[1], "-I", xbmc,
                            "-c", source, "-o", obj], cwd=runtime, check=True)
            objects.append(obj)
        subprocess.run([*link_flags, "/out:bindings.exe", *objects, *libraries],
                       cwd=runtime, check=True)

        prefix = work / "wine"
        # Mirror the paths supplied by init_emu_environ() on Xbox.
        home = r"Q:\system\python"
        env = dict(HOME=str(work), PATH=os.environ["PATH"], WINEPREFIX=str(prefix),
                   WINEDEBUG="-all", XDG_RUNTIME_DIR=str(work), LANG="C.UTF-8",
                   WINEDLLOVERRIDES="mscoree,mshtml,winemenubuilder.exe,winedbg.exe,winevulkan=d",
                   PYTHONHOME=home, PYTHONPATH=rf"{home}\python315.zlib;{home}\DLLs;{home}\Lib")
        try:
            subprocess.run(["wine", "wineboot.exe", "-i"], env=env, cwd=work, check=True, timeout=90)
            (prefix / "dosdevices/q:").symlink_to(drive)
            for exe in ("stack_limits.exe", "embed.exe", "bindings.exe"):
                env["XODI_TEST_ISOLATED"] = "1" if exe == "bindings.exe" else "0"
                subprocess.run(["wine", f"./{exe}"], env=env, cwd=runtime, check=True, timeout=90)
        finally:
            subprocess.run(["wineserver", "-w"], env=env, timeout=30)


def main():
    global OUT, NATIVE
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.ArgumentDefaultsHelpFormatter)
    parser.add_argument("-j", "--jobs", type=int, default=min(12, os.cpu_count() or 1),
                        help="parallel jobs for Make and Ninja")
    parser.add_argument("--lsdk", default=os.environ.get("LSDK", Path.home() / "lsdk"), type=Path,
                        help="LSDK image or mounted/extracted tree with lowercase paths")
    parser.add_argument("--zig-libc", default=os.environ.get("ZIG_LIBC", "/usr/lib/zig/libc"),
                        type=Path, help="Zig libc tree with Win32 headers and musl math sources")
    parser.add_argument("--zlib", default=ROOT.parents[1] / "zlib/zlib", type=Path,
                        help="zlib source directory")
    parser.add_argument("--stdlib", action="store_true", help="also build python315.zlib")
    parser.add_argument("--debug", action="store_true",
                        help="build an unoptimized Xbox DLL and package VC7 symbols and sources")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--stdlib-only", type=Path, metavar="DIR",
                      help="write python315.zlib to DIR without building the DLL")
    mode.add_argument("--loader-imports", action="store_true",
                      help="import Win32 and CRT compatibility functions from Xodi")
    mode.add_argument("--test", action="store_true", help="build the archive and run Wine tests")
    args = parser.parse_args()
    if args.stdlib_only is not None:
        OUT = args.stdlib_only
        OUT.mkdir(parents=True, exist_ok=True)
        package_stdlib()
        return
    if args.test and not (shutil.which("wine") and shutil.which("wineserver")):
        parser.error("--test needs Wine with 32-bit application support")
    if args.jobs < 1:
        parser.error("Use a positive job count")
    for name in ("lsdk", "zig_libc", "zlib"):
        setattr(args, name, getattr(args, name).expanduser().resolve())
    if args.debug:
        OUT = OUT / "debug"
        NATIVE = OUT / "native"
    if args.lsdk.is_file():
        args.lsdk = extract_sdk(args.lsdk)
    for tool in ("make", "clang", "ninja", "llvm-rc", "lld-link", "llvm-readobj"):
        if not shutil.which(tool):
            parser.error(f"Missing tool {tool}")
    if '"3.15.3"' not in (SRC / "Include/patchlevel.h").read_text():
        parser.error("Expected CPython 3.15.3")
    for path in [*(args.lsdk / f for f in SDK_FILES),
                 args.zig_libc / "include/any-windows-any/windows.h", args.zlib / "zlib.h"]:
        if not path.is_file():
            parser.error(f"Missing {path}")
    freeze(args.jobs)
    generate(args)
    run_logged(["ninja", "-j", str(args.jobs)], OUT, "build.log")
    verify(args.loader_imports)
    if args.debug or args.stdlib or args.test:
        package_stdlib()
    if args.debug:
        package_debug(args)
        if args.test:
            subprocess.run([sys.executable, "-B", AI / "tests/verify_vc7.py",
                            OUT / "python315-vc7.zip"], check=True)
    if args.test:
        test_core(args)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, subprocess.SubprocessError) as exc:
        sys.exit(str(exc))
