"""A made-up CDEMD0.EMS (no game data): N enemies, each a TIM and its EMD, and an executable with their table."""
import random, struct, sys
r = random.Random(7); N = 57
def tim():
    pal = b''.join(struct.pack('<H', r.randrange(65536)) for _ in range(512)); img = bytes(r.randrange(256) for _ in range(256*256))
    return struct.pack('<IIIHHHH', 0x10, 9, 12+len(pal), 0, 480, 256, 2) + pal + struct.pack('<IHHHH', 12+len(img), 0, 0, 128, 256) + img
def moves(bones):
    ks = 12 + (bones*9+1)//2; ks += ks & 1; keys = 60; nm = 8; edd = b''; body = b''
    for m in range(nm):
        f = r.randrange(10, 40); edd += struct.pack('<HH', f, 4*nm + len(body)); body += b''.join(struct.pack('<I', r.randrange(keys)) for _ in range(f))
    arm = 8 + 6*bones; kids = [[] for _ in range(bones)]
    for b in range(1, bones): kids[r.randrange(b)].append(b)
    table = b''; lst = b''
    for k in kids: table += struct.pack('<HH', len(k), 4*bones + len(lst)); lst += bytes(k)
    lst += b'\0' * (-len(lst) % 4); kf = arm + len(table) + len(lst)
    emr = struct.pack('<HHHH', arm, kf, bones, ks) + b''.join(struct.pack('<3h', *(r.randrange(-300, 300) for _ in range(3))) for _ in range(bones)) + table + lst
    return edd + body, emr + bytes(r.randrange(256) for _ in range(ks*keys))
def md1(parts):
    head = b''; data = b''; base = 56*parts
    for p in range(parts):
        for k in (3, 4):
            vc, fc = 24, 20; o = base + len(data)
            v = b''.join(struct.pack('<4h', *(r.randrange(-200, 200) for _ in range(3)), 0) for _ in range(vc)); nn = b''.join(struct.pack('<4h', *(r.randrange(-4096, 4096) for _ in range(3)), 0) for _ in range(vc))
            f = b''.join(struct.pack('<HH', r.randrange(vc), r.randrange(vc)) for _ in range(fc*k))
            t = b''
            for _ in range(fc):
                w = [0x7800 | r.randrange(2) << 6, 0x80 | r.randrange(2)] + [0]*(k-2)
                for j in range(k): t += struct.pack('<BBH', r.randrange(128), r.randrange(256), w[j])
            head += struct.pack('<7I', o, vc, o+len(v), vc, o+len(v)+len(nn), fc, o+len(v)+len(nn)+len(f)); data += v+nn+f+t
    return struct.pack('<III', 12+len(head)+len(data), 0, 2*parts) + head + data
pad = lambda b: b + b'\0' * (-len(b) % 2048)
ems = b''; exe = bytearray(r.randrange(256) for _ in range(800000)); T = 0x8000
exe[T:T+32*0x70] = bytes(32*0x70)
for i in range(N):
    bones = (15, 17, 22)[i % 3]; t = len(ems)//2048; ems += pad(tim()); e = len(ems)//2048
    secs = [b'\0'*8]
    for k in range(3): secs += list(moves(15 if k == 2 and i % 3 == 1 else bones))   # the player's clips keep her bones
    secs.append(md1(bones)); off = []; body = b'\0'*8
    for s in secs: off.append(len(body)); body += s + b'\0' * (-len(s) % 4)
    ems += pad(struct.pack('<I', len(body)) + body[4:] + struct.pack('<8I', *off))
    struct.pack_into('<8I', exe, T+32*i, 1, 1, 1, 1, t, 9, e, 9)
open(sys.argv[1], 'wb').write(ems); open(sys.argv[2], 'wb').write(exe); print(len(ems), 'bytes')
