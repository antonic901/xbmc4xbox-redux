"""Rebuild the VC7 type index and hash stream for Clang's x86 C records."""

from struct import iter_unpack, pack, pack_into, unpack_from


def hash_v1(data):
    """The PDB V1 string hash, also used on complete binary type records."""
    h = 0
    end = len(data) & ~3
    for word, in iter_unpack('<I', data[:end]):
        h ^= word
    if len(data) & 2:
        h ^= unpack_from('<H', data, end)[0]
    if len(data) & 1:
        h ^= data[-1]
    h |= 0x20202020
    h ^= h >> 11
    return h ^ (h >> 16)


def type_key(kind, record):
    # VC7 looks up complete, unscoped user-defined types by name. Other
    # records, including forward declarations, hash all bytes with padding.
    if kind not in (0x1504, 0x1505, 0x1506, 0x1507):
        return record
    properties, = unpack_from('<H', record, 6)
    if properties & 0x180:  # forward reference or scoped definition
        return record
    if kind == 0x1507:  # LF_ENUM
        pos = 16
    else:
        # LF_UNION and LF_CLASS/LF_STRUCTURE have a variable-length size
        # before the name. Large x86 objects require LF_USHORT or LF_ULONG.
        pos = 12 if kind == 0x1506 else 20
        size, = unpack_from('<H', record, pos)
        pos += 2
        if size >= 0x8000:
            if size not in (0x8002, 0x8004):
                raise ValueError(f'Unexpected x86 type size encoding {size:#x}')
            pos += 2 if size == 0x8002 else 4
    name = record[pos:record.index(b'\0', pos)]
    return record if name == b'__unnamed' else name


def convert_types(streams):
    """Keep every type record and its index so all symbol references survive."""
    tpi = streams[2]
    version, header, first, limit, size, index = unpack_from('<5IH', tpi)
    if ((version, header, first) != (20040203, 56, 0x1000)
            or header + size != len(tpi) or not 4 < index < len(streams)):
        raise ValueError('Expected a complete LLD type stream with a hash stream')
    hashes = bytearray()
    offsets = bytearray()
    pos = header
    block = -1
    for ti in range(first, limit):
        if pos + 4 > len(tpi):
            raise ValueError('Missing CodeView type record')
        length, kind = unpack_from('<HH', tpi, pos)
        end = pos + length + 2
        if length < 2 or end > len(tpi) or end % 4:
            raise ValueError(f'Invalid CodeView type record {ti:#x}')
        # Index the first record starting in each 8 KiB block. A large
        # field list can span several blocks with no intervening starts.
        offset = pos - header
        if offset // 8192 != block:
            block = offset // 8192
            offsets += pack('<II', ti, offset)
        key = type_key(kind, tpi[pos:end])
        hashes += pack('<H', hash_v1(key) % 4096)
        pos = end
    if pos != len(tpi):
        raise ValueError('Inconsistent CodeView type count')

    streams[index] = hashes + offsets
    pack_into('<I', tpi, 0, 19990903)  # PdbTpiV70
    pack_into('<8I', tpi, 24, 2, 4096, 0, len(hashes), len(hashes), len(offsets),
              len(streams[index]), 0)
