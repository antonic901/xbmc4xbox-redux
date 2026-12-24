"""Convert Clang x86 frame descriptions to the VC7 frame-pointer convention."""

import re
from struct import Struct, iter_unpack, pack, pack_into, unpack_from

from vc7_types import hash_v1


FRAME = Struct('<6IHHI')
FUNCTION_START = 4
# VC7 uses the saved EBP as the base of S_BPREL32 locals. Clang normally
# puts the return address slot (EBP + 4) in $T0, shifting them by one DWORD.
EBP_PROGRAM = (b'$T0 $ebp = $eip $T0 4 + ^ = $ebp $T0 ^ = $esp $T0 8 + = '
               b'$L $T0 .cbSavedRegs - = $P $T0 4 + .cbParams + =')


def program_id(names):
    """Reuse the VC7 CRT program, or append it without changing any string ID."""
    size, = unpack_from('<I', names, 8)
    pos = names.find(b'\0' + EBP_PROGRAM + b'\0', 12, 12 + size)
    if pos >= 0:
        return pos + 1 - 12

    # LLD's version 1 /names table uses open addressing and linear probing.
    slots, = unpack_from('<I', names, 12 + size)
    count, = unpack_from('<I', names, len(names) - 4)
    if count >= slots - 1 or len(names) != 20 + size + 4 * slots:
        raise ValueError('Invalid or full LLD string table')
    slot = hash_v1(EBP_PROGRAM) % slots
    for _ in range(slots):
        if not unpack_from('<I', names, 16 + size + 4 * slot)[0]:
            break
        slot = (slot + 1) % slots
    else:
        raise ValueError('No free V1 string table slot')
    pack_into('<I', names, 16 + size + 4 * slot, size)
    pack_into('<I', names, len(names) - 4, count + 1)
    names[12 + size:12 + size] = EBP_PROGRAM + b'\0'
    pack_into('<I', names, 8, size + len(EBP_PROGRAM) + 1)
    return size


def frame_groups(data):
    """Collect the overlapping prologue rows belonging to each function."""
    rows = []
    for row in FRAME.iter_unpack(data):
        if rows and row[-1] & FUNCTION_START:
            yield rows
            rows = []
        rows.append(row)
    if rows:
        yield rows


def convert_frames(streams, frames):
    """Replace Clang frame groups and return ESP adjustments for VFRAME locals."""
    dbi = streams[3]
    size, = unpack_from('<I', dbi, 48)
    if not 20 <= size <= len(dbi):
        raise ValueError('Missing DBI debug header')
    # DBI optional debug header entries 5 and 9 are SectionHdr and NewFPO.
    sections, fpo = unpack_from('<H6xH', dbi, len(dbi) - size + 10)
    if max(sections, fpo) >= len(streams):
        raise ValueError('Missing PE section or frame data')
    bases = [rva for rva, in iter_unpack('<12xI24x', streams[sections])]
    if any(not 1 <= section <= len(bases) for section, _ in frames):
        raise ValueError('Unexpected procedure section')
    by_rva = {bases[section - 1] + offset: (section, offset) for section, offset in frames}
    names, = (s for s in streams if s.startswith(pack('<II', 0xeffeeffe, 1)))
    program = program_id(names)
    output = bytearray()
    aligned = {}
    for rows in frame_groups(streams[fpo]):
        rva, length, _, params, stack, _, prologue, _, flags = rows[0]
        key = by_rva.pop(rva, None)
        if key is None:
            # Preserve all original rows for legacy CRT functions, including SEH.
            for row in rows:
                output += FRAME.pack(*row)
            continue

        total, _, _, saved = unpack_from('<4I', frames[key], 4)
        attributes, = unpack_from('<I', frames[key], 26)
        local_fp = (attributes >> 14) & 3
        param_fp = (attributes >> 16) & 3
        if (flags != FUNCTION_START or total < 4 or local_fp not in (1, 2)
                or param_fp != 2 or rows[-1][7] != saved + 4):
            raise ValueError(f'Unexpected x86 frame at RVA {rva:#x}')

        # S_FRAMEPROC includes the push of EBP in total, and counts the other
        # saved registers separately. In realigned functions Clang rounds up
        # the allocation and references locals relative to the resulting ESP.
        allocation = total - 4
        if local_fp == 1:  # CV_ALLREG_VFRAME
            pos = 12 + rows[-1][5]
            text = names[pos:names.index(0, pos)]
            match = re.match(rb'\$T1 \$ebp 4 \+ = \$T0 \$T1 (\d+) - (8|16) @ = ', text)
            if not match or int(match[1]) != saved + 4:
                raise ValueError(f'Unexpected stack alignment at RVA {rva:#x}')
            boundary = int(match[2])
            allocation = (allocation + boundary - 1) & -boundary
            aligned[key] = allocation
        output += FRAME.pack(rva, length, allocation, params, stack,
                             program, prologue, saved, flags)
    if by_rva:
        raise ValueError(f'No frame data for {len(by_rva)} Clang functions')
    streams[fpo] = output
    return aligned
