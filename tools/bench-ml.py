#!/usr/bin/env python3
# FCP PRECISION 1.6 · banco di prova del machine learning (agente 4B). Tutto in locale, nessun file esce dal Mac.
# Misura, sugli stessi dati e con lo stesso programma, gli algoritmi 1.5 e 1.6 (--ml-version) e il modello appreso.
#
#   python3 -I tools/bench-ml.py genre  [--versions 1.5,1.6]
#       riconoscimento del genere sui brani di build/ml-1.6/genre-labels.tsv: brano intero e spezzoni
#       (15 s / 30 s / 60 s all'inizio e a meta', come la cattura del plugin), matrice di confusione.
#   python3 -I tools/bench-ml.py model  [--models A.json,B.json] [--list build/ml-1.6/training-1.6.tsv]
#       modello appreso, leave-one-out sulle coppie: per ogni coppia si addestra senza di lei e si confronta il master
#       previsto con quello vero (distanza per gruppo di misure, in unita' delle misure).
#   python3 -I tools/bench-ml.py master [--versions 1.5,1.6] [--reference none|other|self] [--no-sep] [--limit N]
#       master automatico di ogni mix (allo stesso loudness del master vero) confrontato con il master vero:
#       spettro, cresta, ampiezza per banda, PLR, voce rispetto al beat (Demucs), calo della voce, sporcizia dell'808, tempo.
# Uscite in build/ml-1.6/ (JSON e riassunti .txt); i descrittori dei master veri restano in build/ml-1.6/cache/.
import json, os, subprocess, sys, tempfile, time, hashlib

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, '..')
P = os.environ.get('PRECISION_BIN') or os.path.join(ROOT, 'build', 'precision')
OUT = os.path.join(ROOT, 'build', 'ml-1.6')
CACHE = os.path.join(OUT, 'cache')
TMP = os.environ.get('TMPDIR') or tempfile.gettempdir()


def arg(name, default=None):
    a = sys.argv
    return a[a.index(name) + 1] if name in a and a.index(name) + 1 < len(a) else default


def run_json(cmd):
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode != 0:
        raise RuntimeError(' '.join(cmd[:3]) + ': ' + r.stderr.strip()[-300:])
    return json.loads(r.stdout)


def rows(path):
    return [l.rstrip('\n').split('\t') for l in open(path) if l.strip() and not l.startswith('#')]


# ---------------------------------------------------------------- genere
def bench_genre():
    versions = arg('--versions', '1.5,1.6').split(',')
    items = [(lab, f) for lab, f in rows(os.path.join(OUT, 'genre-labels.tsv')) if os.path.exists(f)]
    report = {}
    for v in versions:
        res = []
        for lab, f in items:
            full = run_json([P, 'genre', f, '--ml-version', v])
            dur = full['seconds']
            seg = [('full', full)]
            for L in (15, 30, 60):
                for where, st in (('start', 0.0), ('mid', max(0.0, dur / 2 - L / 2))):
                    if L + 5 > dur:
                        continue
                    seg.append((f'{L}s@{where}', run_json([P, 'genre', f, '--ml-version', v, '--start', f'{st:.1f}', '--dur', str(L)])))
            res.append({'label': lab, 'file': os.path.basename(f), 'segments': {k: g for k, g in seg}})
            print(f"[{v}] {lab:8s} {os.path.basename(f)[:44]:44s} " + ' '.join(g['style'][:4] for _, g in seg), flush=True)
        report[v] = res
    json.dump(report, open(os.path.join(OUT, 'genre-results.json'), 'w'), indent=1)
    lines = []
    for v in versions:
        lines += summarize_genre(v, report[v])
    txt = '\n'.join(lines)
    print(txt)
    open(os.path.join(OUT, 'genre-summary.txt'), 'w').write(txt + '\n')


def summarize_genre(v, res):
    out = [f'== ML {v}']
    styles = ['rap', 'neutral', 'electronic', 'ambient', 'classical']
    for scope in ('full', 'excerpts'):
        conf, ok, tot, severe, times = {}, 0, 0, 0, []
        for r in res:
            if r['label'] not in styles:
                continue
            for k, g in r['segments'].items():
                if (k == 'full') != (scope == 'full'):
                    continue
                conf.setdefault(r['label'], {}).setdefault(g['style'], 0)
                conf[r['label']][g['style']] += 1
                tot += 1
                ok += g['style'] == r['label']
                times.append(g['time'])
                # errore grave: un brano rap/pop trattato da ambient o classica (master 7-9 dB piu' basso, niente compressione)
                severe += r['label'] in ('rap', 'neutral', 'electronic') and g['style'] in ('ambient', 'classical')
        out.append(f'  {scope}: accuracy {ok}/{tot} = {100.0 * ok / max(1, tot):.1f} %, severe errors (rap/pop -> ambient/classical) {severe}, '
                   f'mean time {sum(times) / max(1, len(times)):.2f} s')
        for lab in styles:
            if lab in conf:
                out.append(f'    {lab:9s} -> ' + ', '.join(f'{k} {n}' for k, n in sorted(conf[lab].items(), key=lambda x: -x[1])))
    unl = [r for r in res if r['label'] not in styles]
    if unl:
        out.append('  unlabeled (full track): ' + '; '.join(f"{r['file'][:24]} {r['segments']['full']['style']}" for r in unl))
    return out


# ---------------------------------------------------------------- modello appreso (leave-one-out)
GROUPS = ('spec', 'crest', 'macro', 'width', 'global')


def group(name):
    g = name.split()[0]
    return g if g in GROUPS[:4] else 'global'


def bench_model():
    models_lists = arg('--lists', os.path.join(OUT, 'training-1.5.tsv') + ',' + os.path.join(OUT, 'training-1.6.tsv')).split(',')
    pairs = rows(os.path.join(OUT, 'pairs.tsv'))
    summary = []
    allres = {}
    os.makedirs(os.path.join(CACHE, 'learn'), exist_ok=True)
    for lst in models_lists:
        base = rows(lst)
        tag = os.path.basename(lst)
        errs = []
        for pl in pairs:
            _, mix, master, genre = pl[:4]
            keep = [r for r in base if not (r[0] == 'pair' and os.path.basename(r[2]) == os.path.basename(master))
                    and not (r[0] == 'ref' and os.path.basename(r[1]) == os.path.basename(master))]
            tl = os.path.join(TMP, 'loo.tsv')
            open(tl, 'w').write('\n'.join('\t'.join(r) for r in keep) + '\n')
            mod = os.path.join(TMP, 'loo.json')
            ver = '1.5' if '1.5' in tag else '1.6'  # riconoscimento del genere della stessa versione
            subprocess.run([P, 'learn', mod, '--list', tl, '--ml-version', ver], capture_output=True,
                           env=dict(os.environ, PRECISION_LEARN_CACHE=os.path.join(CACHE, 'learn')))
            real = describe(master)['features']
            pred = run_json([P, 'predict', mod, mix, '--style', genre, '--target', f"{real['integrated']:.2f}"])
            mixf = describe(mix)['features']
            e = {g: [] for g in GROUPS}
            e0 = {g: [] for g in GROUPS}
            for k, (mu, sg) in pred.items():
                if k == 'integrated':
                    continue
                e[group(k)].append((mu - real[k]) ** 2)
                e0[group(k)].append((mixf[k] - real[k]) ** 2)  # "nessun mastering": il mix com'e'
            row = {g: (sum(v) / len(v)) ** 0.5 for g, v in e.items() if v}
            row0 = {g: (sum(v) / len(v)) ** 0.5 for g, v in e0.items() if v}
            errs.append({'master': os.path.basename(master), 'genre': genre, 'model': row, 'mix': row0})
            print(f"[{tag}] {os.path.basename(master)[:30]:30s} " + ' '.join(f"{g} {row[g]:.2f}" for g in row), flush=True)
        allres[tag] = errs
        for sel in ('all', 'rap', 'neutral'):
            sub = [x for x in errs if sel == 'all' or x['genre'] == sel]
            if not sub:
                continue
            avg = {g: sum(x['model'][g] for x in sub) / len(sub) for g in GROUPS}
            summary.append(f'{tag} LOO {sel:7s} ({len(sub)} pairs): ' + ', '.join(f'{g} {avg[g]:.2f}' for g in GROUPS))
    sub = list(allres.values())[0]
    avg0 = {g: sum(x['mix'][g] for x in sub) / len(sub) for g in GROUPS}
    summary.append('reference: unmastered mix vs master: ' + ', '.join(f'{g} {avg0[g]:.2f}' for g in GROUPS))
    json.dump(allres, open(os.path.join(OUT, 'model-loo.json'), 'w'), indent=1)
    txt = '\n'.join(summary)
    print(txt)
    open(os.path.join(OUT, 'model-summary.txt'), 'w').write(txt + '\n')


# ---------------------------------------------------------------- master automatico contro master vero
def describe(path, mix=None, sep=False, cache=True):
    key = hashlib.sha1(f'{path}|{os.path.getsize(path)}|{os.path.getmtime(path)}|{mix}|{sep}'.encode()).hexdigest()[:16]
    cf = os.path.join(CACHE, key + '.json')
    if cache and os.path.exists(cf):
        return json.load(open(cf))
    cmd = [P, 'describe', path] + (['--mix', mix] if mix else []) + (['--sep'] if sep else [])
    d = run_json(cmd)
    if cache:
        os.makedirs(CACHE, exist_ok=True)
        json.dump(d, open(cf, 'w'))
    return d


def rms(xs):
    xs = [x for x in xs if x is not None]
    return (sum(x * x for x in xs) / len(xs)) ** 0.5 if xs else None


def compare(out, real):
    fo, fr = out['features'], real['features']
    spec = [k for k in fo if k.startswith('spec') and k != 'spec 16.1k']  # sopra 16 kHz i master compressi non contano
    m = {
        'spec': rms([fo[k] - fr[k] for k in spec]),
        'crest': rms([fo[k] - fr[k] for k in fo if k.startswith('crest')]),
        'width': rms([fo[k] - fr[k] for k in fo if k.startswith('width')]),
        'macro': rms([fo[k] - fr[k] for k in fo if k.startswith('macro')]),
        'loud': fo['integrated'] - fr['integrated'],
        'plr': fo['plr'] - fr['plr'],
        'psr': fo['psr'] - fr['psr'],
        'lra': fo['lra'] - fr['lra'],
    }
    po, pr = out['production'], real['production']
    for k in ('vocalToBeat', 'sibilance', 'lowEnd', 'brightness'):
        m[k] = (po[k] - pr[k]) if po.get(k) is not None and pr.get(k) is not None else None
    return m


def bench_master():
    versions = arg('--versions', '1.5,1.6').split(',')
    refmode = arg('--reference', 'none')
    sep = '--no-sep' not in sys.argv
    limit = int(arg('--limit', '99'))
    only = arg('--only')
    extra = arg('--extra', '')
    tag = arg('--tag', f'master-{refmode}')
    pairs = rows(os.path.join(OUT, 'pairs.tsv'))[:limit]
    if only:
        pairs = [p for p in pairs if only.lower() in p[2].lower()]
    res = {v: [] for v in versions}
    wav = os.path.join(TMP, 'bench-out.wav')
    js = os.path.join(TMP, 'bench-out.json')
    for i, pl in enumerate(pairs):
        _, mix, master, genre = pl[:4]
        real = describe(master, mix=mix, sep=sep)
        ref = None
        if refmode == 'self':
            ref = master
        elif refmode == 'other':  # il master di un altro brano dello stesso genere (come farebbe l'utente)
            same = [p for p in pairs if p[3] == genre and p[2] != master]
            ref = same[(i + 1) % len(same)][2] if same else None
        elif refmode == 'lossy':  # lo stesso, ma compresso in AAC 128k (come un riferimento scaricato)
            same = [p for p in pairs if p[3] == genre and p[2] != master]
            ref = lossy_copy(same[(i + 1) % len(same)][2]) if same else None
        for v in versions:
            cmd = [P, 'master', mix, wav, '--style', 'auto', '--target', f"{real['features']['integrated']:.1f}", '--ml-version', v, '--json', js]
            if ref:
                cmd += ['--reference', ref]
            if not sep:
                cmd += ['--no-sep']
            cmd += [x for x in extra.split(' ') if x]
            t0 = time.time()
            r = subprocess.run(cmd, capture_output=True, text=True)
            dt = time.time() - t0
            if r.returncode != 0:
                print(f'[{v}] FAILED {os.path.basename(mix)}: {r.stderr[-300:]}')
                continue
            info = json.load(open(js)).get('auto', {})
            out = describe(wav, mix=mix, sep=sep, cache=False)
            m = compare(out, real)
            m.update({'time': dt, 'style': info.get('style'), 'voiceDrop': info.get('voiceDucking'),
                      'dirtOut': out['distortion'][0], 'dirtReal': real['distortion'][0], 'master': os.path.basename(master), 'genre': genre})
            res[v].append(m)
            print(f"[{v}] {os.path.basename(master)[:26]:26s} style {m['style']:8s} spec {m['spec']:.2f} crest {m['crest']:.2f} width {m['width']:.2f} "
                  f"plr {m['plr']:+.2f} loud {m['loud']:+.2f} v2b {fmt(m['vocalToBeat'])} sib {fmt(m['sibilance'])} low {fmt(m['lowEnd'])} "
                  f"drop {fmt(m['voiceDrop'])} dirt {m['dirtOut']:.1f}/{m['dirtReal']:.1f} {dt:.0f}s", flush=True)
    json.dump(res, open(os.path.join(OUT, tag + '.json'), 'w'), indent=1)
    lines = [f'== {tag} (sep {sep})']
    for v in versions:
        lines += summarize_master(v, res[v])
    txt = '\n'.join(lines)
    print(txt)
    open(os.path.join(OUT, tag + '.txt'), 'w').write(txt + '\n')


def fmt(x):
    return '  -  ' if x is None else f'{x:+.2f}'


def summarize_master(v, res):
    out = []
    for sel in ('all', 'rap', 'neutral'):
        sub = [x for x in res if sel == 'all' or x['genre'] == sel]
        if not sub:
            continue
        def mean(k, absval=False):
            xs = [abs(x[k]) if absval else x[k] for x in sub if x.get(k) is not None]
            return sum(xs) / len(xs) if xs else float('nan')
        out.append(f'  ML {v} {sel:7s} n={len(sub):2d}: spec {mean("spec"):.2f} crest {mean("crest"):.2f} width {mean("width"):.2f} '
                   f'macro {mean("macro"):.2f} |plr| {mean("plr", True):.2f} |loud| {mean("loud", True):.2f} |v2b| {mean("vocalToBeat", True):.2f} '
                   f'|sib| {mean("sibilance", True):.2f} |lowEnd| {mean("lowEnd", True):.2f} |bright| {mean("brightness", True):.2f} '
                   f'drop {mean("voiceDrop"):.2f} dirt {mean("dirtOut"):.1f} (real {mean("dirtReal"):.1f}) time {mean("time"):.0f} s')
    return out


def lossy_copy(path):
    # banda tagliata (predefinito 14 kHz, passa-basso di ordine 8) come un mp3 a bassa qualita' o l'audio di un video
    os.makedirs(CACHE, exist_ok=True)
    key = hashlib.sha1(path.encode()).hexdigest()[:12]
    wav = os.path.join(CACHE, key + '-lp' + arg('--lossy-hz', '14000') + '.wav')
    if not os.path.exists(wav):
        subprocess.run([P, 'degrade', path, wav, arg('--lossy-hz', '14000')], check=True, capture_output=True)
    return wav


if __name__ == '__main__':
    if len(sys.argv) < 2 or sys.argv[1] not in ('genre', 'model', 'master'):
        print(__doc__ or 'uso: bench-ml.py genre|model|master [opzioni]')
        sys.exit(1)
    os.makedirs(OUT, exist_ok=True)
    {'genre': bench_genre, 'model': bench_model, 'master': bench_master}[sys.argv[1]]()
