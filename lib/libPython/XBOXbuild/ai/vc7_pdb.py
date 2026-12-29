"""Translate the Clang/LLD x86 CPython PDB for the VC7 debugger.

The MSF, DBI and CodeView layouts used here are specific to this build.
See https://llvm.org/docs/PDB/index.html and the VC7 cvinfo.h definitions.
"""

import argparse
from collections import defaultdict
import hashlib
from pathlib import Path
from struct import pack, pack_into, unpack_from

from vc7_frames import convert_frames
from vc7_types import convert_types


MAGIC = b'Microsoft C/C++ MSF 7.00\r\n\x1aDS\0\0\0'
PAGE = 4096


def align(n):
    return (n + 3) & ~3


def padded(data):
    return data + b'\0' * (-len(data) % 4)


def read_msf(data):
    """Read LLD's MSF 7 directory and streams, which may span disjoint pages."""
    page, _, count, size, _, block_map = unpack_from('<6I', data, 32)
    if (not data.startswith(MAGIC) or page != PAGE or count * PAGE != len(data)
            or size > PAGE * PAGE // 4):
        raise ValueError('Expected an LLD MSF 7 PDB with 4 KiB pages')

    def read_blocks(index, pos, length):
        n = (length + PAGE - 1) // PAGE
        blocks = unpack_from(f'<{n}I', index, pos)
        stream = bytearray()
        for b in blocks:
            if b >= count:
                raise ValueError('Invalid MSF page number')
            stream.extend(data[b*PAGE:(b+1)*PAGE])
        del stream[length:]
        return stream, pos + 4*n

    directory, _ = read_blocks(data, block_map * PAGE, size)
    n, = unpack_from('<I', directory)
    pos = 4 + n*4
    streams = []
    for length in unpack_from(f'<{n}I', directory, 4):
        if length == 0xffffffff:
            raise ValueError('Unexpected absent MSF stream')
        stream, pos = read_blocks(directory, pos, length)
        streams.append(stream)
    if pos != size:
        raise ValueError('Invalid stream directory')
    return streams


def write_msf(streams):
    """Pack streams, directory and its block map, reserving both free page maps."""
    # Superblock, two free page maps and one directory block map.
    data = bytearray(4 * PAGE)

    def append_blocks(stream):
        blocks = bytearray()
        for off in range(0, len(stream), PAGE):
            if len(data) // PAGE % PAGE == 1:
                data.extend(bytes(2 * PAGE))
            blocks.extend(pack('<I', len(data) // PAGE))
            data.extend(stream[off:off+PAGE].ljust(PAGE, b'\0'))
        return blocks

    directory = bytearray(pack(f'<{1+len(streams)}I', len(streams), *map(len, streams)))
    for stream in streams:
        directory.extend(append_blocks(stream))
    block_map = append_blocks(directory)
    count = len(data) // PAGE
    if len(block_map) > PAGE or count > PAGE * 8:
        raise ValueError('PDB exceeds the supported 128 MiB MSF layout')
    data[:32] = MAGIC
    pack_into('<6I', data, 32, PAGE, 1, count, len(directory), 0, 3)
    data[3*PAGE:3*PAGE+len(block_map)] = block_map
    # All pages below count are in use. A one bit denotes a free page.
    for pos in (PAGE, 2*PAGE):
        data[pos+count//8:pos+PAGE] = b'\xff' * (PAGE - count//8)
        if count < PAGE * 8:
            data[pos+count//8] = (0xff << (count % 8)) & 0xff
    return data


def records(data, start=0):
    while start < len(data):
        size, kind = unpack_from('<HH', data, start)
        end = start + 2 + size
        if size < 2 or end > len(data):
            raise ValueError('Invalid CodeView record')
        yield start, kind, data[start:end]
        start = end


def modules(dbi):
    size, = unpack_from('<I', dbi, 24)
    pos = 64
    while pos < 64 + size:
        yield pos, unpack_from('<HIIIH', dbi, pos + 34)
        pos = align(dbi.index(0, dbi.index(0, pos + 64) + 1) + 1)
    if pos != 64 + size:
        raise ValueError('Inconsistent DBI module list')


def subsections(c13):
    pos = 0
    while pos < len(c13):
        kind, size = unpack_from('<II', c13, pos)
        yield kind, c13[pos+8:pos+8+size]
        pos += 8 + align(size)


class Sources:
    """Give C11, DBI and the source ZIP the same Windows paths."""

    def __init__(self, roots):
        self.roots = roots
        self.files = {}
        self.checksums = {}

    def translate(self, name, checksum=None):
        # CMake can record include paths such as XBOXbuild/../python/Include.
        path = Path(name.decode()).resolve()
        for root, prefix in self.roots:
            try:
                relative = path.relative_to(root)
            except ValueError:
                continue
            member = (Path(prefix) / relative).as_posix()
            if '..' in relative.parts or self.files.setdefault(member, path) != path:
                raise ValueError(f'Invalid or conflicting source path {path}')
            if checksum is not None:
                if member not in self.checksums:
                    self.checksums[member] = hashlib.md5(path.read_bytes()).digest()
                if self.checksums[member] != checksum:
                    raise ValueError(f'Source changed since compilation: {path}')
            return b'C:\\python315\\' + member.replace('/', '\\').encode()
        raise ValueError(f'Unmapped source path {path}')

    def update_dbi(self, dbi):
        mods, contributions, sections, size = unpack_from('<4I', dbi, 24)
        start = 64 + mods + contributions + sections
        info = dbi[start:start+size]
        count, = unpack_from('<H', info)
        # VC7 uses the total number of file references and each module's
        # starting index in that array for source -> address lookup. LLD
        # writes the unique file count and sequential module IDs instead.
        nfiles = 0
        for i, n in enumerate(unpack_from(f'<{count}H', info, 4 + 2*count)):
            pack_into('<H', info, 4+2*i, nfiles)
            nfiles += n
        pack_into('<H', info, 2, nfiles)
        first = 4 + 4*count
        end = first + 4*nfiles
        names = bytearray()
        offsets = {}
        for pos in range(first, end, 4):
            offset, = unpack_from('<I', info, pos)
            if offset not in offsets:
                src = end + offset
                name = bytes(info[src:info.index(0, src)])
                offsets[offset] = len(names)
                names.extend(self.translate(name) + b'\0')
            pack_into('<I', info, pos, offsets[offset])
        rewritten = info[:end] + padded(names)
        pack_into('<I', dbi, 36, len(rewritten))
        dbi[start:start+size] = rewritten


def source_lines(data, names, sources):
    """Split C13 functions into contiguous runs by file, including #include code."""
    files = {}
    chunks = []
    for kind, block in subsections(data):
        if kind == 0xf4:  # DEBUG_S_FILECHKSMS
            pos = 0
            while pos < len(block):
                offset, size, algorithm = unpack_from('<IBB', block, pos)
                if (size, algorithm) != (16, 1):
                    raise ValueError('Expected Clang source MD5 records')
                name = names[offset:names.index(0, offset)]
                files[pos] = sources.translate(name, block[pos+6:pos+6+size])
                pos += align(6 + size)
        elif kind == 0xf2:  # DEBUG_S_LINES
            chunks.append(block)
        elif kind != 0xf6:  # DEBUG_S_INLINEELINES, unavailable in VC7
            raise ValueError(f'Unexpected CodeView subsection {kind:#x}')

    runs = []
    starts = {}
    for block in chunks:
        base, section, flags, size = unpack_from('<IHHI', block)
        if section != 1 or flags:
            raise ValueError('Expected unoptimized .text lines without columns')
        pos = 12
        lines = []
        while pos < len(block):
            fid, count, nbytes = unpack_from('<III', block, pos)
            if nbytes != 12 + count*8 or pos+nbytes > len(block):
                raise ValueError('Invalid C13 source lines')
            for row in range(pos+12, pos+nbytes, 8):
                off, line = unpack_from('<II', block, row)
                line &= 0xffffff
                if off >= size or not 0 < line <= 65535:
                    raise ValueError('Source line outside VC7 range')
                lines.append((base+off, line, files[fid]))
            pos += nbytes
        lines.sort()
        if not lines or lines[0][0] != base:
            raise ValueError('Missing entry line')
        # Clang emits the opening brace followed by the first statement.
        # The latter is where VC7 should stop when stepping into a call.
        starts[section, base] = lines[1][0] - base if len(lines) > 1 else 0
        for address, line, filename in lines:
            if not runs or runs[-1][0] != filename or address == base:
                if address != base:
                    runs[-1][1] = address - 1
                runs.append([filename, base+size-1, []])
            runs[-1][2].append((address, line))
    return runs, starts


def c11_lines(runs):
    """Encode a VC7 OMFSourceModule with offsets relative to the module."""
    if not runs:
        return b''
    by_file = defaultdict(list)
    previous = None
    for filename, end, lines in sorted(runs, key=lambda run: run[2][0][0]):
        if filename == previous:
            by_file[filename][-1][0] = end
            by_file[filename][-1][1].extend(lines)
        else:
            by_file[filename].append([end, lines])
            previous = filename
    # One code section. Each file can contribute several disjoint ranges.
    count = len(by_file)
    out = bytearray(4 + 4*count)
    pack_into('<HH', out, 0, count, 1)
    out += pack('<IIH2x', min(r[2][0][0] for r in runs), max(r[1] for r in runs), 1)
    for i, (name, ranges) in enumerate(by_file.items()):
        pack_into('<I', out, 4 + 4*i, len(out))
        out += pack('<HH', len(ranges), 0)
        offsets = len(out)
        out += bytes(4 * len(ranges))
        for end, lines in ranges:
            out += pack('<II', lines[0][0], end)
        out += padded(name + b'\0')
        for j, (_, lines) in enumerate(ranges):
            pack_into('<I', out, offsets + 4*j, len(out))
            n = len(lines)
            addresses, numbers = zip(*lines)
            out += pack('<HH', 1, n)
            out += pack(f'<{n}I', *addresses)
            out += padded(pack(f'<{n}H', *numbers))
    return out


def proc_key(rec):
    offset, section = unpack_from('<IH', rec, 32)
    return section, offset


def frame_records(streams):
    frames = {}
    for _, (index, n, _, c13, _) in modules(streams[3]):
        if not c13:
            continue
        for _, kind, rec in records(streams[index][:n], 4):
            if kind in (0x110f, 0x1110):  # S_LPROC32, S_GPROC32
                key = proc_key(rec)
            elif kind == 0x1012:  # S_FRAMEPROC
                frames[key] = rec
    return frames


def symbol(kind, data):
    body = padded(data)
    return pack('<HH', len(body)+2, kind) + body


def local_symbol(rec, locations, allocation):
    """Lower a single stack location, possibly split over several code ranges."""
    kind, loc = locations[0]
    if kind == 0x1177:  # A location behind a pointer has no VC7 equivalent.
        return b''
    arg = rec[8] & 1
    if kind == 0x1142:  # S_DEFRANGE_FRAMEPOINTER_REL
        offset, = unpack_from('<i', loc, 4)
        use_esp = allocation is not None and not arg
    elif kind == 0x1145 and unpack_from('<H', loc, 4)[0] == 30006:
        # S_DEFRANGE_REGISTER_REL referencing CV_ALLREG_VFRAME.
        offset, = unpack_from('<i', loc, 8)
        use_esp = True
    else:
        raise ValueError(f'Unsupported variable location {kind:#x}')
    prefix = 8 if kind == 0x1142 else 12
    if any(k != kind or r[4:prefix] != loc[4:prefix] for k, r in locations):
        raise ValueError('Variable changes location within a function')
    name = rec[10:rec.index(0, 10) + 1]
    if use_esp:  # S_REGREL32, CV_REG_ESP
        return symbol(0x1111, pack('<i', offset + allocation) + rec[4:8] + pack('<H', 21) + name)
    return symbol(0x110b, pack('<i', offset) + rec[4:8] + name)  # S_BPREL32


def convert_symbols(data, starts, aligned, references):
    out = data[:4]
    scopes = []
    inline = 0
    seq = list(records(data, 4))
    i = 0
    while i < len(seq):
        pos, kind, rec = seq[i]
        i += 1
        # VC7 cannot represent inline sites. Keep the enclosing function and
        # its lines, without exposing the inline callee's variables as locals.
        if kind == 0x114d:
            inline += 1
        elif kind == 0x114e:
            inline -= 1
        elif inline:
            continue
        elif kind == 0x113c:  # S_COMPILE3 -> S_COMPILE2 without QFE fields
            out += symbol(0x1116, rec[4:16] + rec[18:24] + rec[26:] + b'\0')
        elif kind in (0x110f, 0x1110, 0x1103):  # procedures and lexical blocks
            if kind != 0x1103:
                key = proc_key(rec)
                references[pos] = len(out)
                length, = unpack_from('<I', rec, 16)
                pack_into('<II', rec, 20, starts[key], length)
                rec[38] = 1  # HasFP
            pack_into('<I', rec, 4, scopes[-1] if scopes else 0)
            scopes.append(len(out))
            out += rec
        elif kind == 6:  # S_END
            pack_into('<I', out, scopes.pop() + 8, len(out))
            out += rec
        elif kind == 0x113e:  # S_LOCAL
            locations = []
            while i < len(seq) and seq[i][1] in (0x1142, 0x1145, 0x1177):
                locations.append(seq[i][1:])
                i += 1
            if locations:
                out += local_symbol(rec, locations, aligned.get(key))
        elif kind in (0x1101, 0x1105, 0x1108, 0x110c, 0x110d, 0x1116):
            out += rec  # object name, label, UDT, static and global data
        elif kind not in (0x1012, 0x114c, 0x1159, 0x1168):
            raise ValueError(f'Unexpected symbol {kind:#x}')
    if inline or scopes:
        raise ValueError('Unclosed CodeView scope')
    return out


def convert(data, sources):
    streams = read_msf(data)
    convert_types(streams)
    frames = frame_records(streams)
    aligned = convert_frames(streams, frames)
    names, = (s[12:] for s in streams if s.startswith(pack('<II', 0xeffeeffe, 1)))
    dbi = streams[3]
    refs = {}
    nlines = 0
    for imod, (pos, (index, n, c11, c13, _)) in enumerate(modules(dbi), 1):
        if not c13:
            continue
        if c11:
            raise ValueError('Mixed C11 and C13 lines')
        mod = streams[index]
        runs, starts = source_lines(mod[n:n+c13], names, sources)
        nlines += sum(len(run[2]) for run in runs)
        lines = c11_lines(runs)
        refs[imod] = {}
        symbols = convert_symbols(mod[:n], starts, aligned, refs[imod])
        streams[index] = symbols + lines + mod[n+c13:]
        pack_into('<III', dbi, pos+36, len(symbols), len(lines), 0)

    # Keep record sizes in the global stream and its hash tables unchanged.
    # S_PROCREF and S_LPROCREF offsets point into the resized module streams.
    globals_index, = unpack_from('<H', dbi, 20)
    globals_data = streams[globals_index]
    for pos, kind, rec in records(globals_data):
        if kind in (0x1125, 0x1127):
            old, imod = unpack_from('<IH', rec, 8)
            if imod in refs:
                pack_into('<I', globals_data, pos+8, refs[imod][old])
    sources.update_dbi(dbi)

    # The converted records no longer use the IPI stream and VC140 extension.
    if streams[1][-4:] != pack('<I', 20140508):
        raise ValueError('Expected an LLVM PDB with VC140 feature marker')
    del streams[1][-4:]
    ipi_hash, = unpack_from('<H', streams[4], 20)
    streams[4] = streams[ipi_hash] = b''
    print(f'VC7 symbols for {len(frames)} functions, {nlines} lines, {len(sources.files)} source files')
    return write_msf(streams)


def convert_pdb(raw, output, zig_libc, zlib):
    root = Path(__file__).resolve().parent.parent
    sources = Sources([(root.parent / 'python', ''), (root / 'compat', 'compat'),
                       (zlib.resolve(), 'zlib'), (zig_libc.resolve(), 'zig')])
    converted = convert(raw.read_bytes(), sources)
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_bytes(converted)
    return sources.files


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('raw', type=Path, help='original LLD python315.pdb')
    parser.add_argument('output', type=Path, help='destination VC7 PDB')
    parser.add_argument('--zig-libc', type=Path, default=Path('/usr/lib/zig/libc'))
    parser.add_argument('--zlib', type=Path, default=Path(__file__).resolve().parents[3] / 'zlib/zlib')
    args = parser.parse_args()
    if args.raw.resolve() == args.output.resolve():
        parser.error('Use a separate output path to retain the original PDB')
    convert_pdb(args.raw, args.output, args.zig_libc, args.zlib)
