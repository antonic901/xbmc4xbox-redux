import importlib._bootstrap
import importlib.util
import os
import sys
import zipfile

import xbmcvfs

import xbmc


def precompile(source, target):
    with open(source, 'rb') as stream, zipfile.ZipFile(stream) as src:
        for entry in src.infolist():
            if not entry.filename.endswith('.py'):
                sys.exit('Expected a source archive. Unexpected entry: ' + entry.filename)

        with zipfile.ZipFile(target, 'w') as dst:
            for entry in src.infolist():
                name = entry.filename
                code = compile(src.read(entry), name, 'exec', dont_inherit=True)
                info = zipfile.ZipInfo(name + 'o', entry.date_time)
                # Use the same 12-byte header as Python 3.4's py_compile.
                # zipimport skips the timestamp check for bytecode-only archives.
                data = importlib._bootstrap._code_to_bytecode(code, source_size=entry.file_size)
                del code
                dst.writestr(info, data, entry.compress_type)
                del data


def main():
    folder = xbmcvfs.translatePath("special://xbmc/system/python")
    source = os.path.join(folder, "python315.zlib")
    target = os.path.join(folder, "python315-precompiled.zlib")
    precompile(source, target)



if __name__ == "__main__":
    if sys.version_info[:3] != (3, 4, 10) or sys.flags.optimize != 1 or importlib.util.MAGIC_NUMBER != b'\xee\x0c\r\n':
        xbmc.log("Failed to pre-compile Python headers.")
    else:
        main()
