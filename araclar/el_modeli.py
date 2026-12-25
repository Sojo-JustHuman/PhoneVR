"""El modelini (araclar/kaynak/el.glb, WebXR Input Profiles, MIT) uygulamanın okuduğu el.ham'a çevirir.
Modelin 25 eklemi, el motorunun 21 eklemiyle eşlenir. Çalıştır: python3 araclar/el_modeli.py"""
import json, struct, numpy as np
b = open('araclar/kaynak/el.glb', 'rb').read()
n = struct.unpack('<I', b[12:16])[0]; j = json.loads(b[20:20+n]); d = b[28+n:]
T = {5126: np.float32, 5123: np.uint16, 5121: np.uint8}; K = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4, 'MAT4': 16}
def al(i):
    a = j['accessors'][i]; v = j['bufferViews'][a['bufferView']]; o = v.get('byteOffset', 0) + a.get('byteOffset', 0)
    return np.frombuffer(d, T[a['componentType']], a['count'] * K[a['type']], o).reshape(a['count'], -1)
p = j['meshes'][0]['primitives'][0]; A = p['attributes']
P, N, J, W, I = al(A['POSITION']), al(A['NORMAL']), al(A['JOINTS_0']), al(A['WEIGHTS_0']), al(p['indices']).ravel()
ek = np.array([np.linalg.inv(m.reshape(4, 4).T)[:3, 3] for m in al(j['skins'][0]['inverseBindMatrices'])])   # 25 eklemin yeri
# Yüzeyi bir kez incelt (her üçgen 4 parça) ve yumuşat: yakından köşeli görünmesin
u, ters = np.unique(np.round(P, 6), axis=0, return_inverse=True); ters = ters.ravel()
G = np.zeros((len(u), 25)); s = np.zeros(len(u))
for v in range(len(P)): 
    for q in range(4): G[ters[v], J[v, q]] += W[v, q]
G /= G.sum(1, keepdims=True); F = ters[I].reshape(-1, 3); F = F[(F[:, 0] != F[:, 1]) & (F[:, 1] != F[:, 2]) & (F[:, 0] != F[:, 2])]
def incelt(V, G, F):                       # Loop alt bölmesi
    ken = {}
    for f in F:
        for a, c, o in ((0, 1, 2), (1, 2, 0), (2, 0, 1)): ken.setdefault(tuple(sorted((f[a], f[c]))), []).append(f[o])
    X = np.hstack([V, G]); yeni = []; no = {}; kom = [set() for _ in V]; sinir = [set() for _ in V]
    for (a, c), o in ken.items():
        kom[a].add(c); kom[c].add(a)
        if len(o) != 2: sinir[a].add(c); sinir[c].add(a)
        no[(a, c)] = len(V) + len(yeni); yeni.append((X[a] + X[c]) * .375 + (X[o[0]] + X[o[1]]) * .125 if len(o) == 2 else (X[a] + X[c]) * .5)
    E = X.copy()
    for v in range(len(V)):
        if sinir[v]: E[v] = X[v] * .75 + sum(X[c] for c in sinir[v]) * .25 / len(sinir[v]); continue
        k = len(kom[v]); be = 3 / 16 if k == 3 else 3 / (8 * k); E[v] = X[v] * (1 - k * be) + be * sum(X[c] for c in kom[v])
    F2 = []
    for a, c, e in F:
        x, y, z = (no[tuple(sorted(q))] for q in ((a, c), (c, e), (e, a))); F2 += [(a, x, z), (x, c, y), (z, y, e), (x, y, z)]
    X = np.vstack([E, yeni]); return X[:, :3], X[:, 3:], np.array(F2)
V, G, F = incelt(u.astype(float), G, F)
n = np.cross(V[F[:, 1]] - V[F[:, 0]], V[F[:, 2]] - V[F[:, 0]]); N = np.zeros_like(V)
for c in range(3): np.add.at(N, F[:, c], n)
N /= np.linalg.norm(N, axis=1, keepdims=True) + 1e-12
sira = np.argsort(-G, axis=1)[:, :4]; w = np.take_along_axis(G, sira, 1); w /= w.sum(1, keepdims=True)
w8 = np.round(w * 255).astype(int); w8[:, 0] += 255 - w8.sum(1)
print(len(V), 'nokta', len(F), 'üçgen; bilek-orta kök', np.linalg.norm(ek[11] - ek[0]), 'kutu', V.min(0), V.max(0)); print(ek.round(3))
o = struct.pack('<2i', len(V), len(F) * 3) + ek.astype('<f4').tobytes()
kos = np.zeros(len(V), dtype=[('p', '<f4', 3), ('n', '<f4', 3), ('j', 'u1', 4), ('w', 'u1', 4)]); kos['p'] = V; kos['n'] = N; kos['j'] = sira; kos['w'] = w8
open('varliklar/el.ham', 'wb').write(o + kos.tobytes() + F.astype('<u2').tobytes())
es = [0, 1, 2, 3, 4] + [x for f in range(4) for x in range(6 + f * 5, 10 + f * 5)]
with open('cekirdek/el_kemik.h', 'w') as f:
    f.write('// araclar/el_modeli.py üretir: el modelinin 21 eklemi (sağ el, metre). Kemik boyları buradan gelir.\n#pragma once\n#include "matematik.h"\nconst V3 EL_KEMIK[21] = {\n')
    for i in es: f.write('    {%.5ff, %.5ff, %.5ff},\n' % tuple(ek[i]))
    f.write('};\n')
