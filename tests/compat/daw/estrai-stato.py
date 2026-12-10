#!/usr/bin/env python3
# FCP PRECISION: estrae gli stati salvati del plugin da un progetto di DAW e li confronta.
#   estrai-stato.py PROGETTO                 stampa gli stati trovati (JSON del plugin)
#   estrai-stato.py VECCHIO NUOVO            confronta: ogni parametro del vecchio deve avere lo stesso valore nel nuovo
# PROGETTO: pacchetto .logicx (ProjectData), .als di Ableton (XML gzip), .rpp di REAPER, o un file qualsiasi.
# Lo stato di PRECISION e' un JSON {"version":..,"params":{...},...}: nelle DAW sta in chiaro, in base64 o in esadecimale,
# spesso dentro una plist (AU ClassInfo, chiave "data").
import base64, binascii, glob, gzip, json, os, plistlib, re, sys

MARK = b'"hostBypass"'


def json_at(d, i):
    """JSON che inizia in d[i] ('{'), con le stringhe e gli escape rispettati"""
    depth, ins, esc = 0, False, False
    for j in range(i, len(d)):
        c = d[j]
        if ins:
            if esc: esc = False
            elif c == 0x5C: esc = True
            elif c == 0x22: ins = False
        elif c == 0x22: ins = True
        elif c == 0x7B: depth += 1
        elif c == 0x7D:
            depth -= 1
            if depth == 0:
                try: return json.loads(d[i:j + 1].decode('utf8'))
                except Exception: return None
    return None


def states_in(d, found):
    for m in re.finditer(re.escape(b'{"version":'), d):
        if MARK in d[m.start():m.start() + 80]:
            s = json_at(d, m.start())
            if s and 'params' in s: found.append(s)
    # plist XML (Logic, Ableton AU): chiave data in base64
    for m in re.finditer(rb'<\?xml', d):
        e = d.find(b'</plist>', m.start())
        if e < 0: continue
        try:
            p = plistlib.loads(d[m.start():e + 8])
        except Exception:
            continue
        for v in (p.values() if isinstance(p, dict) else []):
            if isinstance(v, bytes): states_in(v, found)
    # plist binarie
    for m in re.finditer(rb'bplist00', d):
        try:
            p = plistlib.loads(d[m.start():])
            for v in (p.values() if isinstance(p, dict) else []):
                if isinstance(v, bytes): states_in(v, found)
        except Exception:
            pass
    # base64 lunghi (REAPER) ed esadecimale (Ableton VST3 "Buffer")
    for m in re.finditer(rb'[A-Za-z0-9+/=\r\n\t ]{400,}', d):
        blob = re.sub(rb'\s', b'', m.group(0))
        try:
            x = base64.b64decode(blob + b'=' * (-len(blob) % 4), validate=False)
            if MARK in x: states_in(x, found)
        except Exception:
            pass
    for m in re.finditer(rb'[0-9A-Fa-f\s]{400,}', d):
        h = re.sub(rb'\s', b'', m.group(0))
        if len(h) % 2: h = h[:-1]
        try:
            x = binascii.unhexlify(h)
            if MARK in x: states_in(x, found)
        except Exception:
            pass


def load(path):
    if os.path.isdir(path):
        files = [f for f in glob.glob(os.path.join(path, '**', 'ProjectData'), recursive=True) if '/Autosave/' not in f]
    else:
        files = [path]
    found = []
    for f in files:
        d = open(f, 'rb').read()
        if d[:2] == b'\x1f\x8b': d = gzip.decompress(d)
        states_in(d, found)
    uniq, seen = [], set()
    for s in found:
        k = json.dumps(s, sort_keys=True)
        if k not in seen: seen.add(k); uniq.append(s)
    return uniq


def main():
    a = load(sys.argv[1])
    if len(sys.argv) < 3:
        for s in a:
            print('stato versione', s.get('version'), 'build', s.get('build', '1.5.x'), '·', len(s['params']), 'parametri')
        print(json.dumps(a, indent=1)[:4000])
        return 0
    b = load(sys.argv[2])
    print(f'vecchio: {len(a)} istanze, nuovo: {len(b)} istanze')
    bad = 0
    if len(a) != len(b):
        print('NUMERO DI ISTANZE DIVERSO'); bad += 1
    for k, (x, y) in enumerate(zip(a, b)):
        diff = [(p, v, y['params'].get(p)) for p, v in x['params'].items() if y['params'].get(p) is None or abs(y['params'][p] - v) > 1e-6 * max(1, abs(v))]
        new = [p for p in y['params'] if p not in x['params']]
        print(f'istanza {k + 1}: stato v{x.get("version")} -> v{y.get("version")} ({y.get("build", "?")}), '
              f'{len(x["params"]) - len(diff)}/{len(x["params"])} parametri identici, {len(new)} nuovi, '
              f'deessAlgo={y["params"].get("deessAlgo")}, ui {"uguale" if x.get("ui") == y.get("ui") or (x.get("ui") or "") in (y.get("ui") or "") else "cambiata"}')
        for p, v, w in diff[:20]: print(f'   DIVERSO {p}: {v} -> {w}')
        bad += len(diff)
        if y['params'].get('deessAlgo') not in (None, 0, 0.0):
            print('   ERRORE: deessAlgo di una sessione vecchia deve essere 0'); bad += 1
    print('PASS' if bad == 0 else f'FALLITO ({bad})')
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
