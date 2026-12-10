# FCP PRECISION: prova di nullita' fra il render di una DAW (plugin ai valori predefiniti) e il motore
# (`precision master IN OUT --mode manual --bits 32`), canale per canale. Solo libreria standard.
# Uso: python3 confronta-render.py <cartella> <precision> <tag...> [--prefisso lat --set id=v ...]
#   nella cartella: in-N.wav (ingressi) e <prefisso>-<tag>-N.wav (render della DAW, prefisso predefinito "out");
#   scrive ref-<prefisso>-N.wav col motore (con gli stessi --set dati alla DAW).
# Esito per ogni file: canali, scarto (campioni) che allinea i due render, residuo massimo per canale in dBFS.
import struct, sys, os, subprocess, math, array

def read(path):
    d = open(path, 'rb').read(); pos = 12; fmt = None; data = None
    while pos + 8 <= len(d):
        cid = d[pos:pos + 4]; ln = struct.unpack('<I', d[pos + 4:pos + 8])[0]
        if cid == b'fmt ': fmt = d[pos + 8:pos + 8 + ln]
        if cid == b'data': data = d[pos + 8:pos + 8 + ln]
        pos += 8 + ln + (ln & 1)
    tag, n, fs, _, _, bits = struct.unpack('<HHIIHH', fmt[:16])
    if tag == 0xFFFE: tag = struct.unpack('<H', fmt[24:26])[0]
    assert tag == 3 and bits == 32, path + ': serve WAV 32 bit float'
    a = array.array('f'); a.frombytes(data[:len(data) // (4 * n) * 4 * n])
    return n, fs, [a[c::n] for c in range(n)]

def resid(x, y, off, a, b):
    m = 0.0
    for i in range(a, b):
        v = abs(x[i] - y[i + off])
        if v > m: m = v
    return m

def db(v): return -999.0 if v <= 0 else 20 * math.log10(v)

d, exe, rest = sys.argv[1], sys.argv[2], sys.argv[3:]
pre, sets, tags = 'out', [], []
while rest:
    a = rest.pop(0)
    if a == '--prefisso': pre = rest.pop(0)
    elif a == '--set': sets += ['--set', rest.pop(0)]
    else: tags.append(a)
fail = 0
for n in (2, 4, 6, 8, 12):
    ref = os.path.join(d, f'ref-{pre}-{n}.wav')
    if not os.path.exists(ref):
        r = subprocess.run([exe, 'master', os.path.join(d, f'in-{n}.wav'), ref, '--mode', 'manual', '--bits', '32'] + sets, capture_output=True, text=True)
        if r.returncode: print('NO motore', n, r.stderr.strip()[-200:]); fail += 1; continue
    rn, _, rc = read(ref)
    for t in tags:
        p = os.path.join(d, f'{pre}-{t}-{n}.wav')
        if not os.path.exists(p) and pre != 'out': continue
        if not os.path.exists(p): print('NO', t, n, 'manca il render'); fail += 1; continue
        on, _, oc = read(p)
        if on != rn: print('NO', t, n, f'canali {on} invece di {rn}'); fail += 1; continue
        L = min(len(rc[0]), len(oc[0])); a, b = 4800, L - 4800
        # scarto che allinea i due render (la DAW dovrebbe compensare la latenza: atteso 0)
        best = min(range(-1024, 1025), key=lambda o: resid(rc[0], oc[0], o, a, a + 2400) if 0 <= a + o and a + 2400 + o < L else 9)
        res = [db(resid(rc[c], oc[c], best, a, b - 1100)) for c in range(rn)]
        worst = max(res)
        ok = worst < -120
        if not ok: fail += 1
        print('OK ' if ok else 'NO ', t, f'{n:2d} canali', 'scarto', best, 'residuo max', f'{worst:.1f} dBFS', ' '.join(f'{v:.0f}' for v in res))
print('RISULTATO', 'OK' if fail == 0 else f'NO ({fail})')
sys.exit(1 if fail else 0)
