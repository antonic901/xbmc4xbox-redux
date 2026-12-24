import importlib._bootstrap_external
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
                info = zipfile.ZipInfo(name + 'c', entry.date_time)
                # zipimport skips the timestamp check for bytecode-only archives.
                data = importlib._bootstrap_external._code_to_timestamp_pyc(code, source_size=entry.file_size)
                del code
                dst.writestr(info, data, entry.compress_type)
                del data


def main():
    folder = xbmcvfs.translatePath("special://xbmc/system/python")
    source = os.path.join(folder, "python315.zlib")
    target = os.path.join(folder, "python315-precompiled.zlib")
    precompile(source, target)



if __name__ == "__main__":
    if (sys.version_info[:3] != (3, 15, 3) or sys.flags.optimize != 1 or
            importlib.util.MAGIC_NUMBER != b'\x52\x0e\r\n'):
        xbmc.log("Precompilation requires Python 3.15.3 with optimization level 1.")
    else:
        main()
