# FCP PRECISION · converte i pesi di YAMNet (Google, Apache 2.0) nel formato del motore (models/yamnet.fcpm).
# Serve una sola volta; richiede numpy e h5py (per esempio in un ambiente virtuale temporaneo).
# uso: python convert-yamnet.py yamnet.h5 yamnet_class_map.csv ../models
#   yamnet.h5:            https://storage.googleapis.com/audioset/yamnet.h5
#   yamnet_class_map.csv: https://github.com/tensorflow/models/tree/master/research/audioset/yamnet
# La normalizzazione (batch norm: centro si, scala no, epsilon 1e-4) viene fusa nei pesi:
#   uscita = relu(conv(x, w * s) + b), con s = 1 / sqrt(var + eps), b = beta - media * s.
# Formato .fcpm: "FCPM", u32 versione (1), u32 numero di tensori; per ogni tensore u32 lunghezza del nome, nome,
# u32 dimensioni, u32 per dimensione, float32 little endian.
import sys, struct, csv, os
import numpy as np, h5py
EPS = 1e-4
h5, cmap, out = sys.argv[1], sys.argv[2], sys.argv[3]
f = h5py.File(h5, 'r')
def g(path): return np.array(f[path], dtype=np.float32)
def bn(prefix):
    s = 1.0 / np.sqrt(g(f'{prefix}/moving_variance:0') + EPS)
    return s, g(f'{prefix}/beta:0') - g(f'{prefix}/moving_mean:0') * s
T = []
w = g('layer1/conv/layer1/conv/kernel:0')[:, :, 0, :]           # [3,3,32]
s, b = bn('layer1/conv/bn/layer1/conv/bn'); T += [('l1.w', w * s), ('l1.b', b)]
for i in range(2, 15):
    L = f'layer{i}'
    dw = g(f'{L}/depthwise_conv/{L}/depthwise_conv/depthwise_kernel:0')[:, :, :, 0]   # [3,3,C]
    s, b = bn(f'{L}/depthwise_conv/bn/{L}/depthwise_conv/bn'); T += [(f'l{i}.dw', dw * s), (f'l{i}.dwb', b)]
    pw = g(f'{L}/pointwise_conv/{L}/pointwise_conv/kernel:0')[0, 0]                   # [Cin,Cout]
    s, b = bn(f'{L}/pointwise_conv/bn/{L}/pointwise_conv/bn'); T += [(f'l{i}.pw', pw * s[None, :]), (f'l{i}.pwb', b)]
T += [('logits.w', g('logits/logits/kernel:0')), ('logits.b', g('logits/logits/bias:0'))]
os.makedirs(out, exist_ok=True)
with open(os.path.join(out, 'yamnet.fcpm'), 'wb') as o:
    o.write(b'FCPM' + struct.pack('<II', 1, len(T)))
    for name, a in T:
        a = np.ascontiguousarray(a, dtype='<f4'); n = name.encode()
        o.write(struct.pack('<I', len(n)) + n + struct.pack('<I', a.ndim) + struct.pack(f'<{a.ndim}I', *a.shape) + a.tobytes())
with open(cmap, newline='') as c, open(os.path.join(out, 'yamnet-classes.txt'), 'w') as o:
    rows = list(csv.reader(c))[1:]
    for r in rows: o.write(r[2] + '\n')
print('scritto', os.path.join(out, 'yamnet.fcpm'), sum(a.size for _, a in T), 'pesi,', len(rows), 'classi')
