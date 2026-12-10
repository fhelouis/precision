#!/usr/bin/env python3
# FCP PRECISION · validazione "leave-one-out" del machine learning sulle coppie mix -> master dell'utente.
# Per ogni coppia: modello addestrato SENZA quella coppia; mastering del mix senza ML e con ML allo stesso loudness del master vero;
# distanza (dB) dal master vero su spettro (mezze ottave), cresta per banda e ampiezza stereo per banda.
# uso: python3 -I tools/validate-ml.py build/ml/training.tsv [max_coppie]
import os, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
P = os.path.join(HERE, '..', 'build', 'precision')

def feats(path):
    out = subprocess.run([P, 'features', path], capture_output=True, text=True).stdout
    return {l[:16].strip(): float(l[16:]) for l in out.splitlines() if l.strip()}

def dist(a, b):
    groups = {'spec': [], 'crest': [], 'width': []}
    for k in a:
        g = k.split()[0]
        if g in groups: groups[g].append((a[k] - b[k]) ** 2)
    return {g: (sum(v) / len(v)) ** 0.5 for g, v in groups.items() if v}

def main():
    lines = [l.rstrip('\n') for l in open(sys.argv[1]) if l.strip() and not l.startswith('#')]
    limit = int(sys.argv[2]) if len(sys.argv) > 2 else 99
    pairs = [l for l in lines if l.startswith('pair\t')][:limit]
    tmp = tempfile.mkdtemp(dir=os.environ.get('TMPDIR'))
    tot = {'stadi': [], 'ml': []}
    for i, pl in enumerate(pairs):
        _, mix, master = pl.split('\t')[:3]
        lst = os.path.join(tmp, 'loo.tsv'); mod = os.path.join(tmp, 'loo.json')
        open(lst, 'w').write('\n'.join(l for l in lines if l != pl) + '\n')
        subprocess.run([P, 'learn', mod, '--list', lst], capture_output=True)
        fm = feats(master)
        target = f"{fm['integrated']:.1f}"
        res = {}
        for name, extra in (('stadi', ['--no-ml']), ('ml', ['--model', mod])):
            o = os.path.join(tmp, f'{name}.wav')
            subprocess.run([P, 'master', mix, o, '--style', 'auto', '--target', target] + extra, capture_output=True)
            res[name] = dist(feats(o), fm)
            tot[name].append(res[name])
        s, m = res['stadi'], res['ml']
        print(f"[{i+1}/{len(pairs)}] {os.path.basename(master)}: stadi spec {s['spec']:.2f} cresta {s['crest']:.2f} stereo {s['width']:.2f}"
              f"  |  ML spec {m['spec']:.2f} cresta {m['crest']:.2f} stereo {m['width']:.2f}", flush=True)
    for name in tot:
        if tot[name]:
            avg = {g: sum(d[g] for d in tot[name]) / len(tot[name]) for g in ('spec', 'crest', 'width')}
            print(f"MEDIA {name}: spec {avg['spec']:.2f} dB, cresta {avg['crest']:.2f} dB, stereo {avg['width']:.2f} dB")

if __name__ == '__main__':
    main()
