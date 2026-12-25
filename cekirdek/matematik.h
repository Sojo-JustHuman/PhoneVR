// Avuç çekirdeği: küçük matematik kitaplığı. Hiçbir platforma bağlı değildir.
#pragma once
#include <cmath>

struct V3 {
    float x = 0, y = 0, z = 0;
};
inline V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V3 operator*(V3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline float nokta(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 capraz(V3 a, V3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline float boy(V3 a) { return std::sqrt(nokta(a, a)); }
inline V3 birim(V3 a) {
    float l = boy(a);
    return l > 1e-9f ? a * (1.0f / l) : V3{0, 0, 0};
}
inline float sikistir(float v, float alt, float ust) { return v < alt ? alt : v > ust ? ust : v; }

// Dönüş (birim kuaterniyon)
struct Q {
    float x = 0, y = 0, z = 0, w = 1;
};
inline Q operator*(Q a, Q b) {
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
            a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
            a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
            a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}
inline Q tersi(Q q) { return {-q.x, -q.y, -q.z, q.w}; }
inline Q birim(Q q) {
    float l = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    return {q.x / l, q.y / l, q.z / l, q.w / l};
}
inline V3 dondur(Q q, V3 v) {
    V3 r{q.x, q.y, q.z};
    V3 t = capraz(r, v) * 2.0f;
    return v + t * q.w + capraz(r, t);
}
// Eksen*açı (radyan) vektöründen dönüş
inline Q donusten(V3 v) {
    float a = boy(v);
    if (a < 1e-8f) return {v.x * 0.5f, v.y * 0.5f, v.z * 0.5f, 1};
    float s = std::sin(a * 0.5f) / a;
    return {v.x * s, v.y * s, v.z * s, std::cos(a * 0.5f)};
}
// a yönünü b yönüne götüren en kısa dönüş (ikisi de birim)
inline Q ikiYon(V3 a, V3 b) {
    float d = nokta(a, b);
    if (d < -0.9999f) {
        V3 e = birim(capraz(std::fabs(a.x) < 0.8f ? V3{1, 0, 0} : V3{0, 1, 0}, a));
        return {e.x, e.y, e.z, 0};
    }
    V3 c = capraz(a, b);
    return birim(Q{c.x, c.y, c.z, 1 + d});
}

// Sütun öncelikli 4x4 matris (OpenGL düzeni)
struct M4 {
    float m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
};
inline M4 operator*(const M4 &a, const M4 &b) {
    M4 r;
    for (int c = 0; c < 4; c++)
        for (int s = 0; s < 4; s++) {
            float t = 0;
            for (int k = 0; k < 4; k++) t += a.m[k * 4 + s] * b.m[c * 4 + k];
            r.m[c * 4 + s] = t;
        }
    return r;
}
// Kenarların tanjantlarıyla (hepsi pozitif) bakış hacmi
inline M4 bakisHacmi(float sol, float sag, float alt, float ust, float yakin, float uzak) {
    M4 r;
    for (float &f : r.m) f = 0;
    r.m[0] = 2 / (sol + sag);
    r.m[5] = 2 / (alt + ust);
    r.m[8] = (sag - sol) / (sol + sag);
    r.m[9] = (ust - alt) / (alt + ust);
    r.m[10] = -(uzak + yakin) / (uzak - yakin);
    r.m[11] = -1;
    r.m[14] = -2 * uzak * yakin / (uzak - yakin);
    return r;
}
// Kameranın dünyadaki yeri ve yönünden görüş matrisi
inline M4 gorus(Q yon, V3 yer) {
    Q t = tersi(yon);
    V3 x = dondur(t, {1, 0, 0}), y = dondur(t, {0, 1, 0}), z = dondur(t, {0, 0, 1});
    V3 p = dondur(t, yer) * -1.0f;
    M4 r;
    float d[16] = {x.x, x.y, x.z, 0, y.x, y.y, y.z, 0, z.x, z.y, z.z, 0, p.x, p.y, p.z, 1};
    for (int i = 0; i < 16; i++) r.m[i] = d[i];
    return r;
}
