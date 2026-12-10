# FCP PRECISION · converte i pesi di HTDemucs (Meta, licenza MIT) nel formato del motore (models/demucs-vocals.fcpm).
# Serve una sola volta. Non usa torch ne' numpy e NON esegue il codice contenuto nel file .th:
# il pickle si legge con un unpickler ristretto che conosce solo la ricostruzione dei tensori e OrderedDict
# (ogni altra classe diventa un segnaposto inerte). Eseguire con:  python3 -I tools/convert-demucs.py
#   uso: python3 -I convert-demucs.py [pesi.th] [uscita.fcpm]
#   predefiniti: third_party/demucs/weights/04573f0d-f3cf25b2.th  ->  models/demucs-vocals.fcpm
#   04573f0d-f3cf25b2.th e' lo specialista "voce" di htdemucs_ft (sorgenti: drums, bass, other, vocals):
#   https://dl.fbaipublicfiles.com/demucs/hybrid_transformer/04573f0d-f3cf25b2.th
# Formato .fcpm versione 2: "FCPM", u32 versione (2), u32 numero di tensori; per ogni tensore
#   u32 lunghezza del nome, nome, u32 dimensioni, u32 per dimensione, u32 tipo (1 = float16), dati little endian.
# I parametri dell'architettura sono fissi nel motore (engine/src/Separate.cpp) e verificati qui sotto.
import sys, os, zipfile, pickle, collections, struct, hashlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
src = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'third_party/demucs/weights/04573f0d-f3cf25b2.th')
dst = sys.argv[2] if len(sys.argv) > 2 else os.path.join(ROOT, 'models/demucs-vocals.fcpm')


class Stub:
    def __init__(self, name): self.name = name
    def __call__(self, *a, **k): return Obj(self.name, a, k)
    def __repr__(self): return f'<{self.name}>'


class Obj:
    def __init__(self, name, a, k): self.name, self.a, self.k, self.st = name, a, k, None
    def __setstate__(self, st): self.st = st


class Tensor:
    def __init__(self, storage, offset, size, stride):
        self.storage, self.offset, self.size, self.stride = storage, offset, tuple(size), tuple(stride)


def rebuild_tensor_v2(storage, offset, size, stride, *rest): return Tensor(storage, offset, size, stride)


class SafeUnpickler(pickle.Unpickler):
    def find_class(self, mod, name):
        if mod == 'torch._utils' and name == '_rebuild_tensor_v2': return rebuild_tensor_v2
        if mod == 'collections' and name == 'OrderedDict': return collections.OrderedDict
        return Stub(f'{mod}.{name}')

    def persistent_load(self, pid):
        # ('storage', tipo, chiave, posizione, numero di elementi)
        return (str(pid[1]), str(pid[2]), int(pid[4]))


z = zipfile.ZipFile(src)
pk = [n for n in z.namelist() if n.endswith('/data.pkl')]
if len(pk) != 1: sys.exit('archivio torch non riconosciuto')
prefix = pk[0][:-len('data.pkl')]
obj = SafeUnpickler(z.open(pk[0])).load()
kw = obj['kwargs']
expect = dict(sources=['drums', 'bass', 'other', 'vocals'], audio_channels=2, samplerate=44100, channels=48, growth=2,
              nfft=4096, cac=True, depth=4, rewrite=True, freq_emb=0.2, emb_scale=10, kernel_size=8, stride=4,
              time_stride=2, context=1, context_enc=0, norm_starts=4, dconv_mode=3, dconv_depth=2, dconv_comp=8,
              bottom_channels=512, t_layers=5, t_hidden_scale=4.0, t_heads=8, t_layer_scale=True, t_gelu=True,
              t_emb='sin', t_max_period=10000.0, t_weight_pos_embed=1.0, t_norm_in=True, t_norm_in_group=False,
              t_group_norm=False, t_norm_first=True, t_norm_out=True, t_cross_first=False, wiener_iters=0,
              multi_freqs=[], t_sparse_self_attn=False, t_sparse_cross_attn=False)
for k, v in expect.items():
    if kw.get(k) != v: sys.exit(f'architettura diversa da quella supportata: {k} = {kw.get(k)!r} (atteso {v!r})')
seg = kw['segment']
segtxt = (seg.a[0] if len(seg.a) == 1 else f'{seg.a[0]}/{seg.a[1]}') if isinstance(seg, Obj) else repr(seg)
if segtxt != '39/5': sys.exit(f'segmento inatteso: {segtxt}')

state = obj['state']
out = []
for name, t in state.items():
    if not isinstance(t, Tensor): sys.exit(f'voce non tensore: {name}')
    stype, key, numel = t.storage
    if stype != '<torch.HalfStorage>' and 'HalfStorage' not in stype: sys.exit(f'{name}: tipo {stype} non gestito')
    # contiguita': il passo deve essere quello di un array row-major della forma indicata
    n, exp = 1, []
    for d in reversed(t.size):
        exp.insert(0, n)
        n *= d
    if t.size and tuple(exp) != t.stride and n > 1: sys.exit(f'{name}: tensore non contiguo {t.size} {t.stride}')
    raw = z.read(prefix + 'data/' + key)
    if len(raw) != numel * 2: sys.exit(f'{name}: dimensione dei dati inattesa')
    if (t.offset + n) > numel: sys.exit(f'{name}: fuori dai limiti della memoria')
    out.append((name, t.size, raw[t.offset * 2:(t.offset + n) * 2]))

os.makedirs(os.path.dirname(dst), exist_ok=True)
with open(dst, 'wb') as o:
    o.write(b'FCPM' + struct.pack('<II', 2, len(out)))
    for name, size, data in out:
        nb = name.encode()
        o.write(struct.pack('<I', len(nb)) + nb + struct.pack('<I', len(size)) + struct.pack(f'<{len(size)}I', *size))
        o.write(struct.pack('<I', 1) + data)
h = hashlib.sha256(open(dst, 'rb').read()).hexdigest()
print('scritto', dst, len(out), 'tensori,', sum(len(d) // 2 for _, _, d in out), 'pesi, sha256', h[:16])
