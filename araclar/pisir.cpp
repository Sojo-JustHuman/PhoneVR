// Işık pişirici: odadaki her noktaya ne kadar ışık düştüğünü ışın izleyerek hesaplar.
// Bilgisayarda bir kez çalışır; sonuçlar uygulamayla birlikte gelir:
//   isik.ham  ışık haritası        oda.ham  odanın köşeleri
// Geometri de dosyaya yazılır: farklı işlemciler ondalıkları farklı yuvarlar, telefonda
// yeniden hesaplansa ışık haritasındaki yerler kayardı.
// Üç kanal ayrı tutulur ki uygulama gündüz/akşam/gece arasında geçebilsin:
//   R = pencereden gelen gök ışığı,  G = lambalar,  B = şömine
// Kullanım: pisir <klasör> [örnek sayısı]
#include "../cekirdek/sahne.h"
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>

struct Ucgen { V3 a, e1, e2; int q; };
struct Dugum { V3 alt, ust; int ilk, n; };      // n>0 yaprak; değilse çocuklar ilk, ilk+1
static std::vector<Ucgen> U;
static std::vector<Dugum> B;
static Sahne S;
static std::vector<V3> N;
static std::vector<float> A;                     // gri yansıtma

static void kur(int d, int i0, int n) {
    V3 a{1e9f, 1e9f, 1e9f}, u{-1e9f, -1e9f, -1e9f};
    for (int i = i0; i < i0 + n; i++)
        for (V3 p : {U[i].a, U[i].a + U[i].e1, U[i].a + U[i].e2}) {
            a = {std::min(a.x, p.x), std::min(a.y, p.y), std::min(a.z, p.z)};
            u = {std::max(u.x, p.x), std::max(u.y, p.y), std::max(u.z, p.z)};
        }
    B[d].alt = a - V3{1e-5f, 1e-5f, 1e-5f}; B[d].ust = u + V3{1e-5f, 1e-5f, 1e-5f};
    if (n <= 4) { B[d].ilk = i0; B[d].n = n; return; }
    V3 g = u - a;
    int e = g.x > g.y && g.x > g.z ? 0 : g.y > g.z ? 1 : 2;
    auto m = [e](const Ucgen &t) { V3 c = t.a * 3 + t.e1 + t.e2; return e == 0 ? c.x : e == 1 ? c.y : c.z; };
    std::nth_element(U.begin() + i0, U.begin() + i0 + n / 2, U.begin() + i0 + n, [&](auto &p, auto &q) { return m(p) < m(q); });
    int c = int(B.size());
    B.push_back({}); B.push_back({});
    B[d].ilk = c; B[d].n = 0;
    kur(c, i0, n / 2); kur(c + 1, i0 + n / 2, n - n / 2);
}
// En yakın kesişim; golge ise ilk bulduğunda döner. Dönen: üçgenin dörtgeni ya da -1
static int izle(V3 o, V3 d, float &t, bool golge) {
    V3 i{1 / (d.x == 0 ? 1e-9f : d.x), 1 / (d.y == 0 ? 1e-9f : d.y), 1 / (d.z == 0 ? 1e-9f : d.z)};
    int y[48], n = 0, b = -1;
    y[n++] = 0;
    while (n) {
        const Dugum &D = B[y[--n]];
        float x0 = (D.alt.x - o.x) * i.x, x1 = (D.ust.x - o.x) * i.x, y0 = (D.alt.y - o.y) * i.y,
              y1 = (D.ust.y - o.y) * i.y, z0 = (D.alt.z - o.z) * i.z, z1 = (D.ust.z - o.z) * i.z;
        float g = std::max({std::min(x0, x1), std::min(y0, y1), std::min(z0, z1), 0.0f});
        float c = std::min({std::max(x0, x1), std::max(y0, y1), std::max(z0, z1), t});
        if (g > c) continue;
        if (!D.n) { y[n++] = D.ilk; y[n++] = D.ilk + 1; continue; }
        for (int k = D.ilk; k < D.ilk + D.n; k++) {
            const Ucgen &T = U[k];
            V3 p = capraz(d, T.e2);
            float dt = nokta(T.e1, p);
            if (std::fabs(dt) < 1e-12f) continue;
            float q = 1 / dt;
            V3 s = o - T.a;
            float u = nokta(s, p) * q;
            if (u < 0 || u > 1) continue;
            V3 r = capraz(s, T.e1);
            float v = nokta(d, r) * q;
            if (v < 0 || u + v > 1) continue;
            float w = nokta(T.e2, r) * q;
            if (w > 1e-4f && w < t) { t = w; b = T.q; if (golge) return b; }
        }
    }
    return b;
}
struct Rast {
    uint32_t s;
    float operator()() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (s >> 8) / 16777216.0f; }
};
static V3 kosinus(V3 n, Rast &r) {
    float a = 6.2831853f * r(), u = r(), k = std::sqrt(u);
    V3 t = birim(capraz(std::fabs(n.x) < .7f ? V3{1, 0, 0} : V3{0, 1, 0}, n)), b = capraz(n, t);
    return birim(t * (k * std::cos(a)) + b * (k * std::sin(a)) + n * std::sqrt(1 - u));
}
static float kaynak(V3 p, V3 n, V3 l, float yay, bool lamba, Rast &r) {
    V3 h = l + V3{(r() - .5f) * yay, (r() - .5f) * yay * .8f, (r() - .5f) * yay * .6f};
    V3 d = h - p;
    float m2 = nokta(d, d), m = std::sqrt(m2);
    d = d * (1 / m);
    float c = nokta(n, d);
    if (c <= 0) return 0;
    float t = m - .02f;
    if (izle(p, d, t, true) >= 0) return 0;
    float g = lamba ? (std::fabs(d.y) > .72f ? 1.0f : .42f) : 1.0f;      // abajur yanları süzer
    return g * c / std::max(m2, .03f);
}

int main(int n, char **a) {
    int ornek = n > 2 ? atoi(a[2]) : 128;
    S = odayiKur();
    for (size_t i = 0; i < S.d.size(); i++) {
        const Dortgen &q = S.d[i];
        V3 nn = birim(capraz(q.p[1] - q.p[0], q.p[3] - q.p[0]));
        if (boy(nn) < .5f) nn = birim(capraz(q.p[2] - q.p[1], q.p[0] - q.p[1]));
        N.push_back(nn);
        float g = (q.renk[0] * .3f + q.renk[1] * .59f + q.renk[2] * .11f) / 255;
        if (q.malzeme == KILIM) g = .5f;
        A.push_back(g * g * .9f);
        if (q.malzeme >= ISIKLI) continue;       // abajur ve manzara ışığı kesmez
        U.push_back({q.p[0], q.p[1] - q.p[0], q.p[2] - q.p[0], int(i)});
        U.push_back({q.p[0], q.p[2] - q.p[0], q.p[3] - q.p[0], int(i)});
    }
    B.reserve(U.size() * 2 + 8);
    B.push_back({});
    kur(0, 0, int(U.size()));

    std::vector<V3> H(HARITA * HARITA_BOY);
    std::atomic<size_t> sira{0};
    auto is = [&] {
        for (size_t i; (i = sira++) < S.d.size();) {
            const Dortgen &q = S.d[i];
            Rast r{uint32_t(i * 2654435761u + 1) | 1};
            for (int y = 0; y < q.iboy; y++)
                for (int x = 0; x < q.ien; x++) {
                    float u = sikistir(float(x) / (q.ien - 1), .01f, .99f), v = sikistir(float(y) / (q.iboy - 1), .01f, .99f);
                    V3 p0 = (q.p[0] * (1 - u) + q.p[1] * u) * (1 - v) + (q.p[3] * (1 - u) + q.p[2] * u) * v;
                    V3 T;
                    for (int k = 0; k < ornek; k++) {
                        V3 p = p0 + N[i] * .003f, nn = N[i];
                        float g = 1;
                        for (int s = 0; s < 4; s++) {
                            T.y += g * (kaynak(p, nn, S.lamba1, .16f, true, r) + kaynak(p, nn, S.lamba2, .16f, true, r));
                            T.z += g * kaynak(p, nn, S.ates, .4f, false, r);
                            V3 d = kosinus(nn, r);
                            float t = 1e9f;
                            int h = izle(p, d, t, false);
                            if (h < 0) { if (d.x < 0) T.x += g * (d.y > -.05f ? 1.0f : .35f); break; }
                            nn = nokta(N[h], d) > 0 ? N[h] * -1.0f : N[h];
                            p = p + d * t + nn * .003f;
                            g *= A[h];
                        }
                    }
                    H[(q.iy + y) * HARITA + q.ix + x] = T * (1.0f / ornek);
                }
            // hafif gürültü giderme (yalnızca kendi yüzeyi içinde)
            std::vector<V3> c(q.ien * q.iboy);
            for (int tur = 0; tur < 2; tur++) {
                for (int y = 0; y < q.iboy; y++) for (int x = 0; x < q.ien; x++) {
                    V3 t; float w = 0;
                    for (int j = -1; j <= 1; j++) for (int l = -1; l <= 1; l++) {
                        int X = x + l, Y = y + j;
                        if (X < 0 || Y < 0 || X >= q.ien || Y >= q.iboy) continue;
                        float k = (l ? 1.f : 2.f) * (j ? 1.f : 2.f);
                        t = t + H[(q.iy + Y) * HARITA + q.ix + X] * k; w += k;
                    }
                    c[y * q.ien + x] = t * (1 / w);
                }
                for (int y = 0; y < q.iboy; y++) for (int x = 0; x < q.ien; x++) H[(q.iy + y) * HARITA + q.ix + x] = c[y * q.ien + x];
            }
        }
    };
    std::vector<std::thread> t;
    for (unsigned i = 0; i < std::max(1u, std::thread::hardware_concurrency()); i++) t.emplace_back(is);
    for (auto &x : t) x.join();

    // karekök kodlama: karanlık bölgelerde bantlaşma olmasın
    std::vector<uint8_t> c;
    for (V3 v : H) for (auto [f, k] : {std::pair{v.x, 1.6f}, {v.y, .30f}, {v.z, .30f}})
        c.push_back(uint8_t(sikistir(std::sqrt(f * k), 0, 1) * 255 + .5f));
    std::string kl = a[1];
    FILE *f = fopen((kl + "/isik.ham").c_str(), "wb");
    fwrite(c.data(), 1, c.size(), f);
    fclose(f);
    std::vector<OdaKose> kose;
    for (const Dortgen &q : S.d)
        for (int i = 0; i < 4; i++) {
            int ku = i == 1 || i == 2, kv = i >= 2;
            kose.push_back({{q.p[i].x, q.p[i].y, q.p[i].z}, {q.renk[0], q.renk[1], q.renk[2], 255}, {q.uv[i][0], q.uv[i][1], float(q.malzeme)},
                            {(q.ix + .5f + ku * std::max(q.ien - 1, 0)) / HARITA, (q.iy + .5f + kv * std::max(q.iboy - 1, 0)) / HARITA_BOY}});
        }
    f = fopen((kl + "/oda.ham").c_str(), "wb");
    fwrite(kose.data(), sizeof(OdaKose), kose.size(), f);
    fclose(f);
    printf("%zu yuzey, %d ornek -> %s\n", S.d.size(), ornek, a[1]);
}
