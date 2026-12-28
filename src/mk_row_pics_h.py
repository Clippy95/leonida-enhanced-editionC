# mk_row_pics_h.py <out.h>: rowpics/<row>/<setting>.jpg as C arrays and the table ROW_JPGS[row][setting] (row_pics.c), rows in the order of
# port/tabrows.py PICTURES. A setting without a file shows no picture. Anything there that no setting would show stops the build.
import struct
import sys
from pathlib import Path
sys.path.insert(0, 'port')
import tabrows
SIZE = (512, 288)                                # row_pics.h RP_W, RP_H


def size(b):
    """Width and height of a JPEG"""
    at = 2
    while b[at] == 0xFF:
        n = struct.unpack_from('>H', b, at + 2)[0]
        if b[at + 1] in (0xC0, 0xC1, 0xC2):
            return struct.unpack_from('>HH', b, at + 5)[::-1]
        at += 2 + n
    raise SystemExit('no JPEG')


most = {key: maxv for _, key, *_, maxv in tabrows.ROWS} | {'vip_color_filter': tabrows.MORE[tabrows.joaat('vip_color_filter')]}
rows, total = {k.removeprefix('vip_'): most[k] or 1 for k in tabrows.PICTURES}, 0
known = {f'rowpics/{row}/{i}.jpg' for row, n in rows.items() for i in range(n + 1)}
strange = {p.as_posix() for p in Path('rowpics').rglob('*') if p.is_file()} - known
if strange:
    raise SystemExit(f'no setting shows {", ".join(sorted(strange))}')
with open(sys.argv[1], 'w', newline='\n') as f:
    table = []
    for row, n in rows.items():
        line = []
        for i in range(n + 1):
            p = Path(f'rowpics/{row}/{i}.jpg')
            if not p.is_file():
                line.append('{ 0, 0 }')
                continue
            b = p.read_bytes()
            if size(b) != SIZE:
                raise SystemExit(f'{p} is not {SIZE[0]} x {SIZE[1]}')
            f.write(f'static const uint8_t JPG_{row}_{i}[] = {{{",".join(map(str, b))}}};\n')
            line.append(f'{{ JPG_{row}_{i}, {len(b)} }}')
            total += len(b)
        table.append(f'    {{ {", ".join(line)} }},\n')
    f.write(f'static const struct row_jpg ROW_JPGS[{len(rows)}][{max(rows.values()) + 1}] = {{\n{"".join(table)}}};\n')
print(f'{sum(s.count("JPG_") for s in table)} pictures for {len(rows)} rows, {total // 1024} KB')
