#!/usr/bin/env python3
# FCP PRECISION · cerca nei progetti REAPER le coppie mix -> master per l'apprendimento.
# Un progetto e' "di mastering" se sulla traccia master o su una traccia c'e' un limitatore/maximizer.
# Mix = il file audio degli item (se e' uno solo, o il piu' lungo tra pochi); master = l'ultimo render (RENDER_FILE).
# Legge solo i .RPP (testo): non apre l'audio. Uscita: JSON con le coppie trovate e quelle scartate (con il motivo).
# uso: python3 -I tools/reaper-pairs.py <cartella> [<cartella> ...] > models/reaper-pairs.json
import json, os, re, sys

LIMITERS = re.compile(r'ozone|l1\+|l2 |l3 |ultramaximizer|x-limit|pro-l|maximizer|limiter|elevate|invisible limiter|clipper', re.I)
AUDIO = ('.wav', '.aif', '.aiff', '.flac', '.mp3', '.m4a', '.caf')

def scan(path):
    txt = open(path, encoding='utf-8', errors='replace').read()
    proj = os.path.dirname(path)
    fx = re.findall(r'<(?:VST|AU|JS|CLAP)\s+"([^"]+)"', txt)
    lims = sorted({f for f in fx if LIMITERS.search(f)})
    files = []
    for m in re.finditer(r'^\s*FILE\s+"?([^"\n]+?)"?\s*(?:\d+)?\s*$', txt, re.M):
        f = m.group(1)
        if not f.lower().endswith(AUDIO): continue
        p = f if os.path.isabs(f) else os.path.join(proj, f)
        if p not in files: files.append(p)
    rf = re.search(r'^\s*RENDER_FILE\s+"?([^"\n]*?)"?\s*$', txt, re.M)
    rp = re.search(r'^\s*RENDER_PATTERN\s+"?([^"\n]*?)"?\s*$', txt, re.M)
    render = rf.group(1) if rf else ''
    if render and not render.lower().endswith(AUDIO):
        base = os.path.splitext(os.path.basename(path))[0]
        pat = (rp.group(1) if rp else '') or '$project'
        name = pat.replace('$project', base)
        d = render if os.path.isabs(render) else os.path.join(proj, render)
        cands = [os.path.join(d, name + e) for e in AUDIO]
        render = next((c for c in cands if os.path.exists(c)), cands[0])
    elif render and not os.path.isabs(render):
        render = os.path.join(proj, render)
    return {'project': path, 'limiters': lims, 'mixes': files, 'master': render}

def main(dirs):
    pairs, skipped = [], []
    for d in dirs:
        for root, _, names in os.walk(os.path.expanduser(d)):
            if '/Backups' in root or '/.Trash' in root: continue
            for n in names:
                if not n.lower().endswith('.rpp'): continue
                r = scan(os.path.join(root, n))
                why = None
                if not r['limiters']: why = 'no limiter: not a mastering project'
                elif not r['master'] or not os.path.exists(r['master']): why = 'rendered master not found'
                else:
                    mixes = [m for m in r['mixes'] if os.path.exists(m) and os.path.abspath(m) != os.path.abspath(r['master'])]
                    if not mixes: why = 'mix file not found'
                    elif len(mixes) > 3: why = f'{len(mixes)} audio files: a mix session, not a master'
                    else:
                        r['mix'] = max(mixes, key=os.path.getsize)
                        pairs.append(r); continue
                skipped.append({'project': r['project'], 'why': why})
    json.dump({'pairs': pairs, 'skipped': skipped}, sys.stdout, indent=1, ensure_ascii=False)
    print(f'\n{len(pairs)} pairs, {len(skipped)} skipped', file=sys.stderr)

if __name__ == '__main__':
    main(sys.argv[1:] or ['~/Desktop', '~/Documents', '~/Downloads', '~/Music'])
