"""Check the packaged VC7 breakpoint locations without installing Visual Studio."""

from pathlib import Path
import re
from struct import unpack_from
import sys
from zipfile import ZipFile

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from vc7_pdb import modules, read_msf, records


def source_rows(lines):
    """Decode the VC7 C11 tables independently of the C13 conversion."""
    files, sections = unpack_from('<HH', lines)
    assert sections == 1
    for pos in unpack_from(f'<{files}I', lines, 4):
        n, = unpack_from('<H', lines, pos)
        start = pos + 4 + n * 12
        path = lines[start:lines.index(0, start)].decode()
        for table in unpack_from(f'<{n}I', lines, pos+4):
            section, count = unpack_from('<HH', lines, table)
            assert section == 1
            offsets = unpack_from(f'<{count}I', lines, table+4)
            numbers = unpack_from(f'<{count}H', lines, table+4+4*count)
            for address, number in zip(offsets, numbers):
                yield address, (path, number)


def verify(package):
    with ZipFile(package) as archive:
        assert archive.testzip() is None
        dll = archive.read('python315.dll')
        streams = read_msf(archive.read('python315.pdb'))
        link_map = archive.read('python315.map')
        addresses = {name: int(offset, 16) for offset, name in
                     re.findall(rb' 0001:([0-9a-fA-F]+) +_(Py\w+) ', link_map)}
        sources = {r'C:\python315' + '\\' + name.replace('/', '\\') for name in archive.namelist()}

    # RSDS contains the PDB's GUID, age and Windows search path in that order.
    info = streams[1]
    assert b'RSDS' + info[12:28] + info[8:12] + b'C:\\python315\\python315.pdb\0' in dll
    assert unpack_from('<I', streams[2])[0] == 19990903
    dbi = streams[3]
    start = 64 + sum(unpack_from('<3I', dbi, 24))
    count, total = unpack_from('<HH', dbi, start)
    # Legacy source breakpoints need cumulative file indices, even for modules
    # that include files also present in other modules.
    used = 0
    for i, n in enumerate(unpack_from(f'<{count}H', dbi, start + 4 + 2*count)):
        assert unpack_from('<H', dbi, start + 4 + 2*i)[0] == used
        used += n
    assert used == total

    checks = {
        b'Py_GetVersion': ('getversion.c', 29, None),
        b'PyConfig_InitIsolatedConfig': ('initconfig.c', 1273, 8),
        # A hidden PyStatus return buffer occupies the first stack slot.
        b'Py_InitializeFromConfig': ('pylifecycle.c', 1618, 12),
    }
    for _, (index, size, c11, c13, _) in modules(dbi):
        assert not c13
        if not c11:
            continue
        mod = streams[index]
        rows = dict(source_rows(mod[size:size+c11]))
        assert all(path in sources for path, _ in rows.values())
        for pos, kind, rec in records(mod[:size], 4):
            if kind != 0x1110:
                continue
            name = bytes(rec[39:rec.index(0, 39)])
            if name not in checks:
                continue
            file, line, config = checks.pop(name)
            offset, = unpack_from('<I', rec, 32)
            step, = unpack_from('<I', rec, 20)
            assert addresses[name] == offset
            assert rows[offset + step] == ('C:\\python315\\Python\\' + file, line)
            if config:
                end, = unpack_from('<I', rec, 8)
                args = {bytes(local[12:local.index(0, 12)]): unpack_from('<i', local, 4)[0]
                        for _, k, local in records(mod[:end], pos+len(rec)) if k == 0x110b}
                assert args[b'config'] == config
    assert not checks, checks
    print('PASS: VC7 source package, step-in addresses and config arguments')


if __name__ == '__main__':
    verify(sys.argv[1])
