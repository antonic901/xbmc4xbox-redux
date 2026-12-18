import imp
import marshal
import os
import sys
import zipfile

import xbmcvfs

import xbmc


def precompile(source, target):
    # Python 2.7 zipimport ignores the timestamp when the ZIP has no source files.
    header = imp.get_magic() + b'\0' * 4
    with open(source, 'rb') as stream, zipfile.ZipFile(stream) as src:
        for entry in src.infolist():
            if not entry.filename.endswith('.py'):
                sys.exit('Expected a source archive. Unexpected entry: ' + entry.filename)

        with zipfile.ZipFile(target, 'w') as dst:
            for entry in src.infolist():
                name = entry.filename
                code = compile(src.read(entry), name, 'exec', dont_inherit=True)
                info = zipfile.ZipInfo(name + 'o', entry.date_time)
                dst.writestr(info, header + marshal.dumps(code), entry.compress_type)
                del code


def main():
    folder = xbmcvfs.translatePath("special://xbmc/system/python")
    source = os.path.join(folder, "python27.zlib")
    target = os.path.join(folder, "python27-precompiled.zlib")
    precompile(source, target)



if __name__ == "__main__":
    if sys.version_info[:3] != (2, 7, 18) or sys.flags.optimize != 1 or sys.maxunicode != 65535 or imp.get_magic() != '\x03\xf3\r\n':
        xbmc.log("Failed to pre-compile Python headers.")
    else:
        main()
