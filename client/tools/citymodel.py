"""Smaller copies of a building model (WMO version 17), made from the client's own files for a thing seen from afar.
Every length is multiplied; lights, small objects and water are left out. Faces, textures and colours stay as they are.
Anything that does not look exactly as expected stops the work before a single file of the game is touched."""
import math, struct
from collections import defaultdict
from mpq import MPQError

ROOT = {'MVER', 'MOHD', 'MOTX', 'MOMT', 'MOGN', 'MOGI', 'MOSB', 'MOPV', 'MOPT', 'MOPR', 'MOVV', 'MOVB', 'MOLT', 'MODS', 'MODN', 'MODD', 'MFOG', 'MCVP'}
GROUP = {'MOPY', 'MOVI', 'MOVT', 'MONR', 'MOTV', 'MOBA', 'MOLR', 'MODR', 'MOBN', 'MOBR', 'MOCV', 'MLIQ', 'MORI', 'MORB'}
LIGHTS, OBJECTS, WATER = 0x200, 0x800, 0x1000        # what a group says it has


def need(ok, what):
    if not ok: raise MPQError('City model: ' + what + '; nothing was changed')


def chunks(raw, known):
    out = []; p = 0
    while p < len(raw):
        need(p + 8 <= len(raw), 'cut off'); tag = raw[p:p + 4][::-1].decode('latin1'); n = struct.unpack_from('<I', raw, p + 4)[0]
        need(tag in known, 'unknown part ' + repr(tag)); need(p + 8 + n <= len(raw), tag + ' runs over the end')
        out.append([tag, raw[p + 8:p + 8 + n]]); p += 8 + n
    return out


def join(parts): return b''.join(t[::-1].encode() + struct.pack('<I', len(b)) + b for t, b in parts)
def floats(b, s): return struct.pack(f'<{len(b) // 4}f', *(v * s for v in struct.unpack(f'<{len(b) // 4}f', b)))


def records(b, size, fields, s, tag):
    """Multiply some floats of every record: fields = [(offset, how many)]."""
    need(len(b) % size == 0, tag + ' has an odd size'); out = bytearray(b)
    for i in range(0, len(b), size):
        for o, n in fields: out[i + o:i + o + 4 * n] = floats(b[i + o:i + o + 4 * n], s)
    return bytes(out)


def header(raw):
    parts = chunks(raw, ROOT); d = dict(parts); need(len(d) == len(parts), 'a part occurs twice')
    need(d.get('MVER') == struct.pack('<I', 17) and len(d.get('MOHD', b'')) == 64, 'header not recognised')
    n = struct.unpack_from('<7I', d['MOHD']); box = struct.unpack_from('<6f', d['MOHD'], 36)
    size = [box[i + 3] - box[i] for i in range(3)]
    need(all(math.isfinite(v) for v in box) and all(1 < v < 5000 for v in size), 'size not plausible')
    need(len(d['MOGI']) == 32 * n[1] and len(d['MOMT']) == 64 * n[0] and n[1] >= 1 and len(d['MODS']) >= 32, 'lists do not match the header')
    return parts, n, box


def small_root(raw, s):
    parts, n, box = header(raw); out = []
    for t, b in parts:
        if t == 'MOHD':
            h = bytearray(b); struct.pack_into('<4I', h, 12, 0, 0, 0, 1)                  # no lights, no objects, one empty set of them
            h[36:60] = floats(b[36:60], s); b = bytes(h)
        elif t == 'MOGI':
            b = bytearray(records(b, 32, [(4, 6)], s, t))
            for i in range(0, len(b), 32): struct.pack_into('<I', b, i, struct.unpack_from('<I', b, i)[0] & ~(LIGHTS | OBJECTS | WATER))
            b = bytes(b)
        elif t in ('MOPV', 'MOVV'): b = records(b, 12, [(0, 3)], s, t)
        elif t == 'MOPT': b = records(b, 20, [(16, 1)], s, t)                            # a plane: its normal stays, its distance shrinks
        elif t == 'MCVP': b = records(b, 16, [(12, 1)], s, t)
        elif t == 'MFOG': b = records(b, 48, [(4, 5), (24, 1), (36, 1)], s, t)
        elif t in ('MOLT', 'MODN', 'MODD'): b = b''
        elif t == 'MODS': b = b[:20] + bytes(12)
        out.append([t, b])
    return join(out)


def small_group(raw, s):
    top = chunks(raw, {'MVER', 'MOGP'}); need([t for t, _ in top] == ['MVER', 'MOGP'] and top[0][1] == struct.pack('<I', 17) and len(top[1][1]) > 68, 'group not recognised')
    body = top[1][1]; h = bytearray(body[:68]); parts = chunks(body[68:], GROUP); d = defaultdict(bytes, parts)
    flags = struct.unpack_from('<I', h, 8)[0]; vertices = len(d['MOVT']) // 12
    need(len(d['MOVI']) == len(d['MOPY']) * 3 and len(d['MONR']) in (0, len(d['MOVT'])), 'group lists do not match')
    need(not d['MOVI'] or max(struct.unpack(f"<{len(d['MOVI']) // 2}H", d['MOVI'])) < vertices, 'a face names a point that is not there')
    h[12:36] = floats(body[12:36], s); water = 'MLIQ' in d
    struct.pack_into('<I', h, 8, flags & ~(LIGHTS | OBJECTS | WATER))
    if water or flags & WATER: struct.pack_into('<I', h, 52, 15)                           # "none", as in Blizzard's dry groups
    out = []
    for t, b in parts:
        if t in ('MOLR', 'MODR', 'MLIQ'): continue
        if t == 'MOVT': b = records(b, 12, [(0, 3)], s, t)
        elif t == 'MOBN': b = records(b, 16, [(12, 1)], s, t)
        elif t == 'MOBA':
            need(len(b) % 24 == 0, 'MOBA has an odd size'); c = bytearray(b)
            for i in range(0, len(b), 24):
                v = struct.unpack_from('<6h', b, i)
                struct.pack_into('<6h', c, i, *([math.floor(x * s) for x in v[:3]] + [math.ceil(x * s) for x in v[3:]]))
            b = bytes(c)
        out.append([t, b])
    return join([top[0], ['MOGP', bytes(h) + join(out)]])


def check(raw_root, raw_groups, root, groups, s):
    """Read the copy back with fresh eyes and hold it against the original."""
    _, n, box = header(raw_root); _, m, small = header(root)
    need(m[:3] == n[:3] and m[3:] == (0, 0, 0, 1) and len(groups) == n[1] == len(raw_groups), 'copy: header wrong')
    need(all(abs(a * s - b) < 0.01 for a, b in zip(box, small)), 'copy: size wrong')
    info = dict(header(root)[0])['MOGI']; faces = 0; out = 0; low = [1e9] * 3; high = [-1e9] * 3
    for i, (a, b) in enumerate(zip(raw_groups, groups)):
        x, y = chunks(a, {'MVER', 'MOGP'})[1][1], chunks(b, {'MVER', 'MOGP'})[1][1]; dx, dy = defaultdict(bytes, chunks(x[68:], GROUP)), defaultdict(bytes, chunks(y[68:], GROUP))
        for t in ('MOPY', 'MOVI', 'MONR', 'MOTV', 'MOBR', 'MOCV'): need(dx.get(t) == dy.get(t), f'copy: {t} of group {i} changed')
        p, q = (struct.unpack(f"<{len(e['MOVT']) // 4}f", e['MOVT']) for e in (dx, dy))
        need(len(p) == len(q) and all(abs(u * s - v) < 0.01 for u, v in zip(p, q)), f'copy: points of group {i} wrong')
        need(struct.unpack_from('<I', y, 8)[0] & (LIGHTS | OBJECTS | WATER) == 0 and struct.unpack_from('<I', info, 32 * i)[0] & (LIGHTS | OBJECTS | WATER) == 0, 'copy: flags wrong')
        faces += len(dy['MOPY']) // 2; out += bool(struct.unpack_from('<I', y, 8)[0] & 8)
        for k in range(3):
            if q: low[k] = min(low[k], min(q[k::3])); high[k] = max(high[k], max(q[k::3]))
    need(all(1 < high[k] - low[k] < 1.5 * (small[k + 3] - small[k]) + 1 for k in range(3)), 'its points do not fit its size')
    return {'box': [round(v, 2) for v in small], 'true_box': [round(v, 2) for v in low + high], 'groups': len(groups), 'outside_groups': out, 'faces': faces}


def layout(raw):
    """What a group file is made of, for the report when something is wrong."""
    out = []; p = 12 + 8 + 68
    while p + 8 <= len(raw) and len(out) < 16:
        n = struct.unpack_from('<I', raw, p + 4)[0]; out.append(raw[p:p + 4][::-1].decode('latin1') + ':' + str(n)); p += 8 + n
    return ' '.join(out) + f' end {p}/{len(raw)}'


def all_groups(groups, s):
    out = []
    for i, x in enumerate(groups):
        try: out.append(small_group(x, s))
        except (MPQError, struct.error) as e: raise MPQError(f'{e} (part {i}: {layout(x)})') from None
    return out


def copies(root, groups, name, scales):
    """{archive path: bytes}, {scale: facts}. `name` is like World\\\\wmo\\\\Ashes\\\\AshesCity%s.wmo"""
    files = {}; facts = {}
    for letter, s in scales:
        r = small_root(root, s); g = all_groups(groups, s); facts[letter] = dict(check(root, groups, r, g, s), scale=s)
        path = name % letter; files[path] = r
        for i, x in enumerate(g): files[path[:-4] + '_%03d.wmo' % i] = x
    return files, facts
