# FCP PRECISION Suite: prova di nullita' fra il render di REAPER delle edizioni (tests/compat/daw/reaper-suite.lua) e il
# motore, canale per canale. Solo libreria standard.
#   python3 confronta-suite.py genera <cartella>
#       scrive in-2.wav (stereo) e in-6.wav (5.1, maschera 0x3F), 48 kHz, 32 bit float, 8 s di musica finta e forte
#   python3 confronta-suite.py confronta <cartella> <build/precision> <build/suite-info> <tag>=<chiave> ...
#       per ogni tag e N = 2, 6: <tag>-N.wav (render di REAPER) contro il motore: moduli con
#       `precision master in-N.wav ref-<chiave>-N.wav --mode manual --bits 32 --set ...` (tutti i moduli spenti, il suo
#       acceso, valori predefiniti); Meter e viste contro l'ingresso stesso (uscita identica, latenza 0).
# Esito: scarto (campioni) che allinea i due render (atteso 0: la DAW compensa la latenza) e residuo massimo in dBFS.
import struct, sys, os, subprocess, math, array, json

POWERS = ['eqOn', 'compOn', 'widthOn', 'msOn', 'limiterOn', 'deessOn', 'transOn', 'satOn', 'clipOn', 'glueOn', 'peqOn', 'colorOn']

def write(path, chans, fs, mask=0):
    n = len(chans); frames = len(chans[0])
    a = array.array('f', [0.0]) * (n * frames)
    for c in range(n): a[c::n] = array.array('f', chans[c])
    data = a.tobytes()
    if mask:
        fmt = struct.pack('<HHIIHHHHI16s', 0xFFFE, n, fs, fs * 4 * n, 4 * n, 32, 22, 32, mask,
                          b'\x03\x00\x00\x00\x00\x00\x10\x00\x80\x00\x00\xaa\x00\x38\x9b\x71')
    else:
        fmt = struct.pack('<HHIIHH', 3, n, fs, fs * 4 * n, 4 * n, 32)
    body = b'WAVE' + b'fmt ' + struct.pack('<I', len(fmt)) + fmt + b'data' + struct.pack('<I', len(data)) + data
    open(path, 'wb').write(b'RIFF' + struct.pack('<I', len(body)) + body)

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

def music(n, fs, secs):
    import random
    rnd = random.Random(7); N = int(fs * secs); out = []
    for c in range(n):
        x = [0.0] * N; lp = 0.0
        for i in range(N):
            t = i / fs; beat = (t + 0.05 * c) % 0.5
            kick = math.exp(-beat * 16) * math.sin(2 * math.pi * (50 + 80 * math.exp(-beat * 30)) * beat)
            lp += 0.2 * (rnd.gauss(0, 1) - lp)
            tone = 0.25 * math.sin(2 * math.pi * (110 + 73 * c) * t) + 0.1 * math.sin(2 * math.pi * (2500 + 900 * c) * t)
            ess = 0.15 * rnd.gauss(0, 1) if t % 1.0 < 0.12 else 0.0
            x[i] = (0.55 * kick + 0.15 * lp + tone + ess) * (0.9 + 0.1 * c) * (0.7 + 0.3 * math.sin(2 * math.pi * 0.25 * t))
        if c == 3 and n == 6: x = [v * 0.5 for v in x]  # LFE
        out.append(x)
    return out

def resid(x, y, off, a, b):
    m = 0.0
    for i in range(a, b):
        v = abs(x[i] - y[i + off])
        if v > m: m = v
    return m

def db(v): return -999.0 if v <= 0 else 20 * math.log10(v)

if sys.argv[1] == 'genera':
    d = sys.argv[2]; os.makedirs(d, exist_ok=True)
    write(os.path.join(d, 'in-2.wav'), music(2, 48000, 8), 48000)
    write(os.path.join(d, 'in-6.wav'), music(6, 48000, 8), 48000, 0x3F)
    print('scritti', d + '/in-2.wav', d + '/in-6.wav'); sys.exit(0)

d, exe, info = sys.argv[2], sys.argv[3], sys.argv[4]
eds = {e['key']: e for e in json.loads(subprocess.run([info, 'json'], capture_output=True, text=True).stdout)}
fail = 0
for arg in sys.argv[5:]:
    tag, key = arg.split('=')
    e = eds[key]
    for n in (2, 6):
        inp = os.path.join(d, f'in-{n}.wav')
        if e['kind'] == 'module':
            ref = os.path.join(d, f'ref-{key}-{n}.wav')
            if not os.path.exists(ref):
                sets = []
                for p in POWERS: sets += ['--set', p + '=' + ('1' if p == e['onParam'] else '0')]
                r = subprocess.run([exe, 'master', inp, ref, '--mode', 'manual', '--bits', '32'] + sets, capture_output=True, text=True)
                if r.returncode: print('NO motore', key, n, r.stderr.strip()[-300:]); fail += 1; continue
        else:
            ref = inp
        rn, _, rc = read(ref)
        p = os.path.join(d, f'{tag}-{n}.wav')
        if not os.path.exists(p): print('NO', tag, n, 'manca il render'); fail += 1; continue
        on, _, oc = read(p)
        if on != rn: print('NO', tag, n, f'canali {on} invece di {rn}'); fail += 1; continue
        L = min(len(rc[0]), len(oc[0])); a, b = 4800, L - 4800
        best = min(range(-1024, 1025), key=lambda o: resid(rc[0], oc[0], o, a, a + 2400) if 0 <= a + o and a + 2400 + o < L else 9)
        res = [db(resid(rc[c], oc[c], best, a, b - 1100)) for c in range(rn)]
        worst = max(res)
        # moduli: entro l'arrotondamento del float (motore e plugin sono binari diversi); Meter e viste: identici
        ok = best == 0 and (worst < -130 if e['kind'] == 'module' else worst == -999.0)
        if not ok: fail += 1
        print('OK ' if ok else 'NO ', f'{tag:16s}', f'{n:2d} canali', 'scarto', best, 'residuo max', f'{worst:.1f} dBFS', ' '.join(f'{v:.0f}' for v in res))
print('RISULTATO', 'OK' if fail == 0 else f'NO ({fail})')
sys.exit(1 if fail else 0)
