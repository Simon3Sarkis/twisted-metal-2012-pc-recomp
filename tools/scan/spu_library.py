"""The SPU programs inside Sony's SPURS libraries: python tools/scan/spu_library.py OUTDIR    (from exe/fw492/*.elf, written by tools/ppu/link_prx.py)
Two ELFs (the SPURS kernels) and raw modules. A raw module starts with four `ila $2` instructions, its signature, on a 128-byte boundary."""
import json, struct, sys
from pathlib import Path
out = Path(sys.argv[1]); out.mkdir(parents=True, exist_ok=True); R = Path(__file__).resolve().parents[2] / 'exe/fw492'; progs = []
NAMES = {(0, 0x20380): 'kernel1', (0, 0x20C00): 'kernel2', (0, 0x21480): 'service', (0, 0x23680): 'tasks', (0, 0x25500): 'tasks2_a', (0, 0x25B80): 'tasks2_b', (0, 0x26300): 'jobchain_a', (0, 0x2A180): 'jobchain_b', (1, 0x7200): 'jobqueue'}
for n, (lib, base) in enumerate((('libsre', 0x2000000), ('libspurs_jq', 0x2040000))):
    d = (R / f'{lib}.elf').read_bytes(); fs, = struct.unpack_from('>Q', d, 64 + 32); m = d[0x1000:0x1000 + fs]; W = lambda o: struct.unpack_from('>I', m, o)[0]; found = []; inside = 0
    for o in range(0, len(m) - 16, 128):
        if o < inside: continue
        if m[o:o + 7] == b'\x7fELF\1\2\1' and m[o + 19] == 23: found.append((o, 'elf')); h = o + W(o + 28); inside = max(o + W(h + 32 * i + 4) + W(h + 32 * i + 16) for i in range(m[o + 45]))
        elif all(W(o + 4 * k) & 0xFE00007F == 0x42000002 for k in range(4)): found.append((o, 'policy'))
    for k, (o, kind) in enumerate(found):
        end = found[k + 1][0] if k + 1 < len(found) else len(m)
        while end > o and W(end - 4) == 0: end -= 4
        b = m[o:end]; p = dict(kind=kind, name=NAMES[n, o], va=base + o, size=len(b), image=f'fw_{NAMES[n, o]}.{"elf" if kind == "elf" else "bin"}'); (out / p['image']).write_bytes(b)
        if kind == 'elf':
            h = struct.unpack_from('>HHIIIIIHHHHHH', b, 16); ph = [struct.unpack_from('>8I', b, h[4] + 32 * i) for i in range(h[9])]
            p.update(entry=h[3], loads=[dict(at=x[2], file=x[1], bytes=x[4], memory=x[5], code=bool(x[6] & 1)) for x in ph if x[0] == 1])
        progs.append(p); print(p['image'], hex(p['va']), hex(p['size']))
if len(progs) != len(NAMES): sys.exit('another number of programs than expected')
json.dump(dict(programs=progs), open(out / 'index.json', 'w'), indent=1)
