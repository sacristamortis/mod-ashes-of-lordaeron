#!/usr/bin/env python3
"""The Ashes of Lordaeron - add the flying city of one Alterac finale to client/patch-L.MPQ.

The city is a smaller copy (one third) of Blizzard's own Dalaran model, made from YOUR client's files, so no game asset
is shipped with the module. Run it once on a computer with the WoW 3.3.5a client and StormLib, then give the resulting
patch-L.MPQ to your players (or let each player run it). Without it everything works, but that finale shows no city.

    python3 add_city.py --data "/path/to/WoW/Data" --storm /path/to/libstorm.so

It reads the client, never writes to Blizzard's archives, keeps the old patch-L.MPQ as patch-L.MPQ.before-city, and
refuses to run twice. Needs Python 3.8+ and StormLib (https://github.com/ladislav-zezula/StormLib)."""
import argparse, json, math, shutil, struct, sys
from pathlib import Path
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import mpq, citymodel
from mpq import MPQError

OBJ = 'DBFilesClient\\GameObjectDisplayInfo.dbc'; WAY = 'DBFilesClient\\TransportAnimation.dbc'
SOURCE = 'World\\wmo\\Northrend\\Dalaran\\ND_Dalaran.wmo'


def need(ok, what):
    if not ok: raise MPQError(what + '; nothing was changed')


def objects_add(raw, rid, model, box):
    need(raw[:4] == b'WDBC', 'GameObjectDisplayInfo.dbc in patch-L is not readable')
    n, fc, rs, ss = struct.unpack_from('<4I', raw, 4); need(fc == 19 and rs == 76 and len(raw) == 20 + n * rs + ss, 'GameObjectDisplayInfo.dbc layout not recognised')
    body, strings = raw[20:20 + n * 76], raw[20 + n * 76:]
    need(rid not in {struct.unpack_from('<I', body, i * 76)[0] for i in range(n)}, f'patch-L already has appearance {rid} (the city was added before)')
    off = len(strings); strings += model.encode() + b'\0'
    body += struct.pack('<2I10I6fI', rid, off, *([0] * 10), *box, 0)
    return b'WDBC' + struct.pack('<4I', n + 1, 19, 76, len(strings)) + body + strings


def way_add(raw, entry, frames):
    need(raw[:4] == b'WDBC', 'TransportAnimation.dbc is not readable')
    n, fc, rs, ss = struct.unpack_from('<4I', raw, 4); need(fc == 7 and rs == 28 and len(raw) == 20 + n * 28 + ss and n >= 1000, 'TransportAnimation.dbc layout not recognised')
    rows = [raw[20 + i * 28:48 + i * 28] for i in range(n)]; tail = raw[20 + n * 28:]
    ent = lambda r: struct.unpack_from('<I', r, 4)[0]
    keep = [r for r in rows if ent(r) != entry]; top = max(struct.unpack_from('<I', r)[0] for r in keep)
    new = [struct.pack('<3I3fI', top + 1 + i, entry, t, 0.0, 0.0, z, 0) for i, (t, z) in enumerate(frames)]
    e = [ent(r) for r in keep]
    at = next((i for i, x in enumerate(e) if x > entry), len(keep)) if e == sorted(e) else len(keep)   # the client looks paths up in object order
    keep[at:at] = new
    return b'WDBC' + struct.pack('<4I', len(keep), 7, 28, len(tail)) + b''.join(keep) + tail


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0]); ap.add_argument('--data', required=True, type=Path, help='the WoW Data folder')
    ap.add_argument('--storm', required=True, type=Path, help='path to libstorm.so / StormLib.dll'); a = ap.parse_args()
    city = json.load(open(HERE / 'city.json')); data = a.data.resolve(); storm = mpq.Storm(a.storm)
    roots = mpq.archives(data); names = [p.name.lower() for p in roots]
    need('patch-l.mpq' in names, 'patch-L.MPQ is not in ' + str(data) + ' (copy the module\'s client/patch-L.MPQ there first)')
    target = roots[names.index('patch-l.mpq')]
    # read everything the way the client does
    opened = []
    for p in mpq.every_archive(data):
        try: opened.append((p, storm.open(p)))
        except MPQError: continue
    def find(name, skip=None):
        for p, h in opened:
            if p != skip and storm.has(h, name): return storm.read(h, name), p
        return None, None
    try:
        for p, h in opened:
            if p in roots[names.index('patch-l.mpq') + 1:] and (storm.has(h, WAY) or storm.has(h, OBJ)):
                need(False, p.name + ' outranks patch-L and has its own TransportAnimation.dbc or GameObjectDisplayInfo.dbc')
        h = dict(opened)[target]; existing = {n: storm.read(h, n) for n in mpq.listing(storm, h) if storm.has(h, n)}
        need(OBJ in existing, 'patch-L.MPQ has no GameObjectDisplayInfo.dbc (is it the module\'s patch?)')
        need(city['model'] not in existing, 'patch-L.MPQ already holds the city')
        root, where = find(SOURCE); need(root is not None, 'The client has no ' + SOURCE)
        groups = []
        i = 0
        while True:
            g, _ = find(SOURCE[:-4] + '_%03d.wmo' % i)
            if g is None: break
            groups.append(g); i += 1
        need(groups, 'The parts of the Dalaran model were not found')
        way, way_src = find(WAY, skip=target); need(way is not None, 'No TransportAnimation.dbc found in the client')
    finally:
        for _, h in opened: storm.close(h)
    files, facts = citymodel.copies(root, groups, city['model'][:-5] + '%s.wmo', [(city['model'][-5], city['scale'])])
    box = [round(v, 4) for v in facts[city['model'][-5]]['box']]
    out = dict(existing); out.update(files)
    out[OBJ] = objects_add(existing[OBJ], city['display'], city['model'], box)
    out[WAY] = way_add(existing.get(WAY) or way, city['object'], city['way'])
    new = target.with_name(target.name + '.new'); backup = target.with_name(target.name + '.before-city')
    need(not backup.exists(), backup.name + ' exists already (the city was added before)')
    if new.exists(): new.unlink()
    mpq.write_archive(storm, new, out)
    shutil.copy2(target, backup); new.replace(target)
    print(f'PASS: the city ({len(files)} files from {where.name}, path from {way_src.name}) is now in {target.name}; the old file is {backup.name}.')
    print('Delete the client Cache folder, and give this patch-L.MPQ to every player.')


if __name__ == '__main__':
    try: main()
    except MPQError as e: print('STOP:', e); sys.exit(1)
