import _locale
import encodings
import errno
import json
import math
import os
import shutil
import sys
import threading
import time
import zipfile

import sibling

home = r"Q:\system\python"
archive = home + r"\python315.zlib"
assert sys._is_gil_enabled() and not sys._jit.is_available()
assert math.fma(1.0 + 2.**-27, 1.0 - 2.**-27, -1.) == -2.**-54
assert math.copysign(1.0, -0.0) == -1.0 and math.signbit(-0.0)
assert math.isnan(math.nan) and math.isfinite(1.0) and not math.isfinite(math.inf)
assert sys.version_info[:3] == (3, 15, 3)
assert "_multibytecodec" in sys.builtin_module_names
assert {
    "_winapi", "mmap", "msvcrt", "winreg",
    "_codecs_cn", "_codecs_hk", "_codecs_iso2022", "_codecs_jp", "_codecs_kr", "_codecs_tw",
}.isdisjoint(sys.builtin_module_names)
isolated = int(os.environ["XODI_TEST_ISOLATED"])
assert sys.flags.isolated == sys.flags.ignore_environment == isolated
assert sys.flags.hash_randomization and not sys.dont_write_bytecode
assert len(os.urandom(32)) == 32
assert "site" in sys.modules

loader_paths = [archive, home + r"\DLLs", home + r"\Lib"]
assert os.environ["pythonhome"] == home
assert os.getenv("PYTHONPATH").split(";") == loader_paths
assert sys.prefix == sys.exec_prefix == home
assert sys.path[0] == r"Q:\addons\smoke"
if isolated:
    assert sys.path[1:] == [archive, home], sys.path
else:
    assert sys.path[1:4] == loader_paths, sys.path
os.environ["XODI_TEST_LONG"] = "keep"
os.environ["xodi_test"] = "first=value"
os.reload_environ()
assert os.environ["XODI_TEST"] == "first=value"
os.putenv("XODI_TEST", "updated")
os.reload_environ()
assert os.environ["xodi_test"] == "updated"
assert os.environ["XODI_TEST_LONG"] == "keep"
del os.environ["XODI_TEST_LONG"]
os.reload_environ()
assert "XODI_TEST_LONG" not in os.environ and os.environ["XODI_TEST"] == "updated"
del os.environ["XODI_TEST"]
os.reload_environ()
assert "XODI_TEST" not in os.environ

assert sys.stdin is None
for stream in (sys.stdout, sys.stderr):
    # Bootstrap printers write UTF-8 but expose no encoding. Wine may redirect them.
    assert stream.encoding is None
    assert os.device_encoding(stream.fileno()) is None
    assert stream.isatty() is os.isatty(stream.fileno())
assert _locale.getencoding() == "utf-8"
assert os.path.basename(sys.executable).lower() == ("bindings.exe" if isolated else "embed.exe")
assert encodings.__loader__.archive == json.__loader__.archive == zipfile.__loader__.archive == archive
assert os.path.normcase("A/B") == r"a\b"
assert shutil.which("missing.exe", path=sys.path[0]) is None
assert "sibling.py" in os.listdir(sys.path[0])
assert sibling.value == 42
assert os.path.isfile(sibling.__file__) and os.path.isdir(sys.path[0])
assert os.getcwd() == "Q:\\"
assert os.path.abspath("test.py") == r"Q:\test.py"
assert {"pipe", "get_blocking", "set_blocking"}.isdisjoint(vars(os))

# Exercise both the three-argument and two-argument _wopen calls.
wide_path = os.path.join(sys.path[0], "resize-\u03bb.bin")
fd = os.open(wide_path, os.O_WRONLY | os.O_BINARY | os.O_CREAT | os.O_TRUNC, 0o600)
try:
    assert os.write(fd, b"abcd") == 4
finally:
    os.close(fd)
for length, error in ((-1, errno.EINVAL), (1 << 31, errno.EFBIG), (1 << 32, errno.EFBIG)):
    try:
        os.truncate(wide_path, length)
    except OSError as exc:
        assert exc.errno == error and exc.filename == wide_path, exc
    else:
        raise AssertionError(f"Unexpectedly accepted truncate({wide_path!r}, {length})")
assert os.stat(wide_path).st_size == 4
os.truncate(wide_path, 2)
assert os.stat(wide_path).st_size == 2
os.remove(wide_path)

# Wine supplies native CRT descriptors here. The duplicate owns its own close.
fd = os.open(sibling.__file__, os.O_RDONLY | os.O_BINARY)
try:
    duplicate = os.dup(fd)
finally:
    os.close(fd)
try:
    assert not os.get_inheritable(duplicate)
    assert os.read(duplicate, 20) == b"value = 42\n"
finally:
    os.close(duplicate)
values = []
thread = threading.Thread(target=lambda: values.append(42))
thread.start()
thread.join()
assert values == [42]
with open(sibling.__file__, "rb") as source:
    assert source.isatty() is os.isatty(source.fileno())
    assert not os.get_inheritable(source.fileno())
    size = os.stat(sibling.__file__).st_size
    assert size == os.fstat(source.fileno()).st_size == len(source.read())
try:
    open(sibling.__file__ + ".missing", "rb")
except FileNotFoundError:
    pass
else:
    raise AssertionError("Missing file unexpectedly opened")

resize_path = os.path.join(sys.path[0], "resize.bin")
with open(resize_path, "w+b", buffering=0) as target:
    fd = target.fileno()
    target.write(b"abcd")
    assert target.truncate(2) == 2
    os.ftruncate(fd, 4)
    for descriptor, length, error in (
        (fd, -1, errno.EINVAL),
        (fd, 1 << 31, errno.EFBIG),
        (fd, 1 << 32, errno.EFBIG),
        (-1, 1, errno.EBADF),
    ):
        try:
            os.ftruncate(descriptor, length)
        except OSError as exc:
            assert exc.errno == error, exc
        else:
            raise AssertionError(f"Unexpectedly accepted ftruncate({descriptor}, {length})")
    target.seek(0)
    assert target.read() == b"ab\0\0"
os.truncate(resize_path, 1)
assert os.stat(resize_path).st_size == 1
os.remove(resize_path)

start = time.monotonic()
time.sleep(0)
time.sleep(0.02)
assert time.monotonic() - start >= 0.019
print(json.dumps({"xbox": True}))
