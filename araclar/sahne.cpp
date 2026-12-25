#include "../cekirdek/sahne.h"
#include <algorithm>
#include <numeric>

namespace {
struct Renk { uint8_t r, g, b; };
constexpr Renk rk(uint32_t h) { return {uint8_t(h >> 16), uint8_t(h >> 8), uint8_t(h)}; }

const Renk DUVAR = rk(0x6f7f6a), TAVAN = rk(0xe6dcc8), CEVIZ = rk(0x8a5a3a), KOYU = rk(0x5d3b27),
           KREM = rk(0xe9dcc3), KIREMIT = rk(0xb5573a), LACIVERT = rk(0x2f4a66), HARDAL = rk(0xd29a3c),
           YESIL = rk(0x3f6b4a), BAKIR = rk(0xc4754a), BEYAZ = rk(0xf2ece0), SIYAH = rk(0x2a2522);

struct Kurucu {
    Sahne s;
    uint32_t tohum = 12345;
    float rast() {
        tohum = tohum * 1664525u + 1013904223u;
        return (tohum >> 8) / 16777216.0f;
    }

    // p0 köşe, a ve b kenar vektörleri; normal = a x b
    void dort(V3 p, V3 a, V3 b, Renk r, Malzeme m, float ku = 0, float kv = 0, bool birimUv = false) {
        Dortgen q;
        q.p[0] = p; q.p[1] = p + a; q.p[2] = p + a + b; q.p[3] = p + b;
        float u = birimUv ? 1 : boy(a), v = birimUv ? 1 : boy(b);
        float t[4][2] = {{ku, kv}, {ku + u, kv}, {ku + u, kv + v}, {ku, kv + v}};
        for (int i = 0; i < 4; i++) { q.uv[i][0] = t[i][0]; q.uv[i][1] = t[i][1]; }
        q.renk[0] = r.r; q.renk[1] = r.g; q.renk[2] = r.b;
        q.malzeme = m;
        s.d.push_back(q);
    }
    // Dört serbest köşe (üçgen için iki köşe aynı olabilir)
    void serbest(V3 a, V3 b, V3 c, V3 e, Renk r, Malzeme m) {
        Dortgen q;
        q.p[0] = a; q.p[1] = b; q.p[2] = c; q.p[3] = e;
        float u = boy(b - a), v = boy(e - a);
        float t[4][2] = {{0, 0}, {u, 0}, {u, v}, {0, v}};
        for (int i = 0; i < 4; i++) { q.uv[i][0] = t[i][0]; q.uv[i][1] = t[i][1]; }
        q.renk[0] = r.r; q.renk[1] = r.g; q.renk[2] = r.b;
        q.malzeme = m;
        s.d.push_back(q);
    }

    // Eksenlere paralel kutu. yuzler: +x -x +y -y +z -z sırasıyla bit
    enum { XP = 1, XN = 2, YP = 4, YN = 8, ZP = 16, ZN = 32, HEPSI = 63 };
    void kutu(V3 a, V3 b, Renk r, Malzeme m, int yuz = HEPSI, bool uzunX = false) {
        V3 d = b - a;
        float ku = rast() * 3, kv = rast() * 3;
        if (yuz & XP) dort({b.x, a.y, b.z}, {0, 0, -d.z}, {0, d.y, 0}, r, m, ku, kv);
        if (yuz & XN) dort({a.x, a.y, a.z}, {0, 0, d.z}, {0, d.y, 0}, r, m, ku, kv);
        if (yuz & YP) {
            if (uzunX) dort({a.x, b.y, b.z}, {d.x, 0, 0}, {0, 0, -d.z}, r, m, ku, kv);
            else dort({b.x, b.y, b.z}, {0, 0, -d.z}, {-d.x, 0, 0}, r, m, ku, kv);
        }
        if (yuz & YN) dort({a.x, a.y, a.z}, {d.x, 0, 0}, {0, 0, d.z}, r, m, ku, kv);
        if (yuz & ZP) dort({a.x, a.y, b.z}, {d.x, 0, 0}, {0, d.y, 0}, r, m, ku, kv);
        if (yuz & ZN) dort({b.x, a.y, a.z}, {-d.x, 0, 0}, {0, d.y, 0}, r, m, ku, kv);
    }
    // Kenarları kırılmış, yumuşak görünen kutu (koltuk, yastık)
    void yumusak(V3 a, V3 b, float k, Renk r, Malzeme m) {
        V3 i = a + V3{k, k, k}, o = b - V3{k, k, k}, d = o - i;
        dort({b.x, i.y, o.z}, {0, 0, -d.z}, {0, d.y, 0}, r, m);
        dort({a.x, i.y, i.z}, {0, 0, d.z}, {0, d.y, 0}, r, m);
        dort({i.x, b.y, o.z}, {d.x, 0, 0}, {0, 0, -d.z}, r, m);
        dort({i.x, a.y, i.z}, {d.x, 0, 0}, {0, 0, d.z}, r, m);
        dort({i.x, i.y, b.z}, {d.x, 0, 0}, {0, d.y, 0}, r, m);
        dort({o.x, i.y, a.z}, {-d.x, 0, 0}, {0, d.y, 0}, r, m);
        // dikey dört kenar
        dort({o.x, i.y, b.z}, {k, 0, -k}, {0, d.y, 0}, r, m);
        dort({b.x, i.y, i.z}, {-k, 0, -k}, {0, d.y, 0}, r, m);
        dort({i.x, i.y, a.z}, {-k, 0, k}, {0, d.y, 0}, r, m);
        dort({a.x, i.y, o.z}, {k, 0, k}, {0, d.y, 0}, r, m);
        // üst dört kenar
        dort({i.x, o.y, b.z}, {d.x, 0, 0}, {0, k, -k}, r, m);
        dort({o.x, o.y, a.z}, {-d.x, 0, 0}, {0, k, k}, r, m);
        dort({b.x, o.y, o.z}, {0, 0, -d.z}, {-k, k, 0}, r, m);
        dort({a.x, o.y, i.z}, {0, 0, d.z}, {k, k, 0}, r, m);
        // üst köşeler
        auto kose = [&](V3 p, V3 q, V3 t) { serbest(p, q, t, t, r, m); };
        kose({o.x, o.y, b.z}, {b.x, o.y, o.z}, {o.x, b.y, o.z});
        kose({b.x, o.y, i.z}, {o.x, o.y, a.z}, {o.x, b.y, i.z});
        kose({i.x, o.y, a.z}, {a.x, o.y, i.z}, {i.x, b.y, i.z});
        kose({a.x, o.y, o.z}, {i.x, o.y, b.z}, {i.x, b.y, o.z});
    }
    // Koltuğa hafif yatık duran, ortası şişkin yastık
    void yastik(V3 m, float r, float kal, Renk c) {
        const int n = 6;
        auto nk = [&](int i, int j, float yon) {
            float u = 2.0f * i / n - 1, v = 2.0f * j / n - 1;
            float sis = std::sqrt(std::fmax(0, (1 - u * u) * (1 - v * v)));
            float ic = 1 - .07f * ((1 - v * v) * u * u + (1 - u * u) * v * v);    // kenarlar içe çekik
            V3 p{-yon * kal * std::sqrt(sis), v * r * ic, u * r * ic};
            float a = -.3f;
            return m + V3{p.x * std::cos(a) - p.y * std::sin(a), p.x * std::sin(a) + p.y * std::cos(a), p.z};
        };
        for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) {
            serbest(nk(i, j, 1), nk(i + 1, j, 1), nk(i + 1, j + 1, 1), nk(i, j + 1, 1), c, KUMAS);
            serbest(nk(i + 1, j, -1), nk(i, j, -1), nk(i, j + 1, -1), nk(i + 1, j + 1, -1), c, KUMAS);
        }
    }
    // Dik eksenli, n kenarlı gövde (r0 alt, r1 üst yarıçap)
    void silindir(V3 t, float h, float r0, float r1, int n, Renk r, Malzeme m, bool ust = true, bool alt = false) {
        for (int i = 0; i < n; i++) {
            float a = 6.2831853f * i / n, b = 6.2831853f * (i + 1) / n;
            V3 u{std::sin(a), 0, std::cos(a)}, w{std::sin(b), 0, std::cos(b)};
            V3 T = t + V3{0, h, 0};
            serbest(t + u * r0, t + w * r0, T + w * r1, T + u * r1, r, m);
            if (ust) serbest(T + u * r1, T + w * r1, T, T, r, m);
            if (alt) serbest(t + w * r0, t + u * r0, t, t, r, m);
        }
    }
};
}

Sahne odayiKur() {
    Kurucu k;
    const float X0 = -2.6f, X1 = 2.6f, Z0 = -3.0f, Z1 = 2.4f, H = 2.6f;
    typedef Kurucu K;

    // ---- kabuk
    k.dort({X0, 0, Z1}, {X1 - X0, 0, 0}, {0, 0, Z0 - Z1}, rk(0xa9754b), PARKE);
    k.dort({X0, H, Z0}, {X1 - X0, 0, 0}, {0, 0, Z1 - Z0}, TAVAN, DUZ);
    k.dort({X0, 0, Z0}, {X1 - X0, 0, 0}, {0, H, 0}, DUVAR, DUZ);
    k.dort({X1, 0, Z1}, {X0 - X1, 0, 0}, {0, H, 0}, DUVAR, DUZ);
    k.dort({X1, 0, Z0}, {0, 0, Z1 - Z0}, {0, H, 0}, DUVAR, DUZ);
    // sol duvar: pencere boşluğu etrafında dört parça
    const float P0 = -1.75f, P1 = 0.55f, PY0 = 0.62f, PY1 = 2.15f;
    auto sol = [&](float z0, float z1, float y0, float y1) {
        k.dort({X0, y0, z1}, {0, 0, z0 - z1}, {0, y1 - y0, 0}, DUVAR, DUZ);
    };
    sol(Z0, P0, 0, H); sol(P1, Z1, 0, H); sol(P0, P1, 0, PY0); sol(P0, P1, PY1, H);
    // pencere içi (duvar kalınlığı) ve doğramalar
    const float XD = X0 - 0.22f;
    k.dort({XD, PY0, P1}, {X0 - XD, 0, 0}, {0, 0, P0 - P1}, KREM, DUZ);
    k.dort({XD, PY1, P0}, {X0 - XD, 0, 0}, {0, 0, P1 - P0}, KREM, DUZ);
    k.dort({XD, PY0, P0}, {X0 - XD, 0, 0}, {0, PY1 - PY0, 0}, KREM, DUZ);
    k.dort({X0, PY0, P1}, {XD - X0, 0, 0}, {0, PY1 - PY0, 0}, KREM, DUZ);
    const float C = 0.03f;
    for (int i = 0; i <= 3; i++) {
        float z = P0 + (P1 - P0) * i / 3;
        k.kutu({XD - .02f, PY0, z - C}, {XD + .04f, PY1, z + C}, CEVIZ, AHSAP, K::XP | K::ZP | K::ZN);
    }
    for (float y : {PY0 + C, 1.62f, PY1 - C})
        k.kutu({XD - .02f, y - C, P0}, {XD + .035f, y + C, P1}, CEVIZ, AHSAP, K::XP | K::YP | K::YN);
    k.kutu({X0 - .2f, PY0 - .035f, P0 - .08f}, {X0 + .14f, PY0 + .005f, P1 + .08f}, CEVIZ, AHSAP);
    // perdeler ve korniş
    k.silindir({X0 + .1f, 2.26f, P0 - .4f}, 0.001f, .02f, .02f, 6, KOYU, DUZ);
    k.kutu({X0 + .08f, 2.25f, P0 - .42f}, {X0 + .11f, 2.28f, P1 + .42f}, KOYU, AHSAP);
    for (int y = 0; y < 2; y++) {
        float z = y ? P1 + .02f : P0 - .38f, adim = 0.045f;
        for (int i = 0; i < 8; i++) {
            float xa = X0 + (i % 2 ? .12f : .06f), xb = X0 + (i % 2 ? .06f : .12f);
            float za = z + i * adim, zb = za + adim;
            k.serbest({xb, .12f, zb}, {xa, .12f, za}, {xa, 2.25f, za}, {xb, 2.25f, zb}, rk(0xd9c7a2), KUMAS);
        }
    }
    // manzara: pencerenin çok gerisinde, böylece kafa oynayınca derinlik hissedilir
    k.dort({-14, -5.0f, 15}, {0, 0, -31}, {0, 15.5f, 0}, BEYAZ, MANZARA, 0, 0, true);

    // tavan kirişleri, süpürgelik
    for (int i = 0; i < 5; i++) {
        float z = Z0 + .55f + i * 1.08f;
        k.kutu({X0, H - .14f, z - .07f}, {X1, H, z + .07f}, KOYU, AHSAP, K::YN | K::ZP | K::ZN);
    }
    k.kutu({X0, 0, Z0}, {X1, .09f, Z0 + .02f}, KREM, DUZ, K::ZP | K::YP, true);
    k.kutu({X0, 0, Z1 - .02f}, {X1, .09f, Z1}, KREM, DUZ, K::ZN | K::YP, true);
    k.kutu({X0, 0, Z0}, {X0 + .02f, .09f, Z1}, KREM, DUZ, K::XP | K::YP);
    k.kutu({X1 - .02f, 0, Z0}, {X1, .09f, Z1}, KREM, DUZ, K::XN | K::YP);

    // ---- şömine (ön duvar, ortada)
    const float ZF = Z0 + .42f;
    k.kutu({-.82f, 0, Z0}, {-.46f, 1.05f, ZF}, rk(0xb9684a), TUGLA, K::XP | K::XN | K::ZP);
    k.kutu({.46f, 0, Z0}, {.82f, 1.05f, ZF}, rk(0xb9684a), TUGLA, K::XP | K::XN | K::ZP);
    k.kutu({-.46f, .78f, Z0}, {.46f, 1.05f, ZF}, rk(0xb9684a), TUGLA, K::ZP | K::YN);
    k.dort({-.46f, 0, Z0 + .03f}, {.92f, 0, 0}, {0, .78f, 0}, rk(0x4a3a34), TUGLA);
    k.kutu({-.9f, 0, ZF}, {.9f, .06f, ZF + .32f}, rk(0x8d857b), DUZ, K::XP | K::XN | K::YP | K::ZP, true);
    k.kutu({-.96f, 1.05f, Z0}, {.96f, 1.13f, ZF + .07f}, CEVIZ, AHSAP, K::HEPSI, true);
    k.kutu({-.72f, 1.13f, Z0}, {.72f, H, Z0 + .3f}, KREM, DUZ, K::XP | K::XN | K::ZP);
    // odunlar
    for (int i = 0; i < 3; i++) {
        float x = -.2f + i * .14f;
        k.kutu({x - .17f, .05f + (i == 1) * .09f, Z0 + .13f + i * .04f},
               {x + .19f, .14f + (i == 1) * .09f, Z0 + .22f + i * .04f}, rk(0x6b4a33), AHSAP);
    }
    // rafın üstü: mumlar, vazo
    k.silindir({-.8f, 1.13f, Z0 + .22f}, .16f, .028f, .028f, 8, BEYAZ, DUZ);
    k.silindir({-.7f, 1.13f, Z0 + .28f}, .1f, .028f, .028f, 8, BEYAZ, DUZ);
    k.silindir({.8f, 1.13f, Z0 + .24f}, .12f, .035f, .075f, 10, LACIVERT, DUZ, false);
    k.silindir({.8f, 1.25f, Z0 + .24f}, .1f, .075f, .03f, 10, LACIVERT, DUZ, false);

    // ---- kitaplıklar (şöminenin iki yanı)
    const Renk kitap[] = {KIREMIT, LACIVERT, HARDAL, YESIL, KREM, rk(0x7a3b3b), rk(0x8c8f7e), rk(0x3b3a44), rk(0xa8683f)};
    for (int y = 0; y < 2; y++) {
        float a = y ? 1.06f : -2.5f, b = y ? 2.5f : -1.06f, zf = Z0 + .3f;
        k.kutu({a, 0, Z0}, {a + .04f, 2.08f, zf}, CEVIZ, AHSAP);
        k.kutu({b - .04f, 0, Z0}, {b, 2.08f, zf}, CEVIZ, AHSAP);
        k.dort({a, 0, Z0 + .02f}, {b - a, 0, 0}, {0, 2.08f, 0}, KOYU, AHSAP);
        for (int r = 0; r <= 5; r++) {
            float yy = .08f + r * .39f;
            k.kutu({a + .04f, yy, Z0}, {b - .04f, yy + .035f, zf - .005f}, CEVIZ, AHSAP, K::YP | K::YN | K::ZP, true);
            if (r == 5) break;
            float x = a + .07f, son = b - .08f;
            float bosluk = a + .3f + k.rast() * .7f;     // her rafta bir nefes payı
            bool sus = false;
            while (x < son) {
                if (!sus && x > bosluk) {
                    sus = true;
                    float c = x + .13f;
                    if (c + .1f > son) break;
                    if ((r + y) % 3 == 0) k.silindir({c, yy + .035f, Z0 + .17f}, .15f, .06f, .04f, 10, BAKIR, DUZ, true);
                    else if ((r + y) % 3 == 1) {
                        k.silindir({c, yy + .035f, Z0 + .17f}, .1f, .05f, .065f, 8, KIREMIT, DUZ, true);
                        for (int f = 0; f < 7; f++) {
                            float t = f * .9f; V3 kk{c, yy + .13f, Z0 + .17f};
                            V3 yn{std::sin(t) * .09f, .08f + .02f * (f % 3), std::cos(t) * .07f}, en{std::cos(t) * .018f, 0, -std::sin(t) * .018f};
                            k.serbest(kk - en, kk + en, kk + yn + en * .3f, kk + yn - en * .3f, YESIL, DUZ);
                            k.serbest(kk + en, kk - en, kk + yn - en * .3f, kk + yn + en * .3f, YESIL, DUZ);
                        }
                    } else k.kutu({c - .07f, yy + .035f, Z0 + .1f}, {c + .07f, yy + .2f, Z0 + .13f}, KREM, DUZ);
                    x = c + .13f;
                    continue;
                }
                float en = .022f + k.rast() * .028f, h = .2f + k.rast() * .11f, der = .16f + k.rast() * .06f;
                if (x + en > son) break;
                k.kutu({x, yy + .035f, Z0 + .05f}, {x + en - .002f, yy + .035f + h, Z0 + .05f + der},
                       kitap[int(k.rast() * 8.99f)], DUZ, K::XP | K::XN | K::YP | K::ZP);
                x += en;
            }
        }
    }

    // ---- kilim, sehpa, çay
    k.dort({-1.3f, .012f, .35f}, {2.6f, 0, 0}, {0, 0, -1.7f}, BEYAZ, KILIM, 0, 0, true);
    k.kutu({-.42f, .36f, -1.2f}, {.42f, .4f, -.72f}, CEVIZ, AHSAP, K::HEPSI, true);
    for (float x : {-.38f, .33f}) for (float z : {-1.16f, -.81f})
        k.kutu({x, 0, z}, {x + .05f, .36f, z + .05f}, KOYU, AHSAP, K::XP | K::XN | K::ZP | K::ZN);
    k.silindir({.05f, .4f, -.98f}, .012f, .17f, .18f, 16, BAKIR, DUZ);          // tepsi
    k.silindir({.05f, .412f, -1.03f}, .1f, .075f, .06f, 12, BAKIR, DUZ);          // çaydanlık
    k.silindir({.05f, .512f, -1.03f}, .075f, .05f, .04f, 12, BAKIR, DUZ);
    k.silindir({.05f, .587f, -1.03f}, .02f, .012f, .012f, 6, SIYAH, DUZ);
    for (int i = 0; i < 2; i++) {
        V3 c{-.03f + i * .15f, .412f, -.89f};
        k.silindir(c, .006f, .042f, .046f, 12, BEYAZ, DUZ);
        k.silindir(c + V3{0, .006f, 0}, .028f, .02f, .015f, 10, rk(0xb8431c), DUZ, false);
        k.silindir(c + V3{0, .034f, 0}, .028f, .015f, .024f, 10, rk(0xb8431c), DUZ);
    }
    k.kutu({-.36f, .4f, -1.02f}, {-.18f, .425f, -.8f}, LACIVERT, DUZ);
    k.kutu({-.35f, .425f, -1.0f}, {-.19f, .445f, -.82f}, HARDAL, DUZ);

    // ---- sağ: koltuk, lamba, resimler
    const Renk KOLTUK = rk(0x9a4f38);
    k.yumusak({1.68f, .12f, -1.35f}, {2.5f, .44f, .75f}, .05f, KOLTUK, KUMAS);
    k.yumusak({2.28f, .3f, -1.35f}, {2.56f, .92f, .75f}, .07f, KOLTUK, KUMAS);
    k.yumusak({1.68f, .12f, -1.56f}, {2.54f, .64f, -1.34f}, .06f, KOLTUK, KUMAS);
    k.yumusak({1.68f, .12f, .74f}, {2.54f, .64f, .96f}, .06f, KOLTUK, KUMAS);
    k.yumusak({1.7f, .42f, -1.32f}, {2.3f, .54f, -.31f}, .045f, rk(0xa85a41), KUMAS);
    k.yumusak({1.7f, .42f, -.29f}, {2.3f, .54f, .72f}, .045f, rk(0xa85a41), KUMAS);
    k.yastik({2.2f, .73f, -1.05f}, .2f, .07f, HARDAL);
    k.yastik({2.2f, .73f, .42f}, .2f, .07f, LACIVERT);
    for (float z : {-1.5f, .85f}) k.kutu({1.75f, 0, z}, {1.81f, .12f, z + .06f}, KOYU, AHSAP);
    auto lamba = [&](float x, float z) {
        k.silindir({x, 0, z}, .03f, .15f, .14f, 14, KOYU, DUZ);
        k.silindir({x, .03f, z}, 1.4f, .014f, .014f, 6, KOYU, DUZ, false);
        k.silindir({x, 1.3f, z}, .3f, .2f, .13f, 16, rk(0xffd9a0), ISIKLI, false);
        return V3{x, 1.45f, z};
    };
    k.s.lamba1 = lamba(2.2f, -1.98f);
    k.s.lamba2 = lamba(-2.15f, 1.75f);
    k.s.ates = {0, .25f, Z0 + .22f};
    const Renk tuval[] = {LACIVERT, HARDAL, YESIL};
    for (int i = 0; i < 3; i++) {
        float z = -1.1f + i * .72f, y = 1.35f + (i == 1) * .06f;
        k.kutu({X1 - .035f, y, z}, {X1, y + .62f, z + .48f}, KOYU, AHSAP, K::XN | K::YP | K::YN | K::ZP | K::ZN);
        k.dort({X1 - .037f, y + .04f, z + .04f}, {0, 0, .4f}, {0, .54f, 0}, KREM, DUZ);
        k.dort({X1 - .039f, y + .1f, z + .09f}, {0, 0, .3f}, {0, .16f + .06f * i, 0}, tuval[i], DUZ);
        k.dort({X1 - .04f, y + .36f, z + .17f + .05f * i}, {0, 0, .11f}, {0, .11f, 0}, tuval[(i + 1) % 3], DUZ);
    }

    // ---- arka: kapı, büyük bitki, konsol
    k.kutu({.7f, 0, Z1 - .05f}, {1.65f, 2.12f, Z1}, KREM, DUZ, K::XP | K::XN | K::YP | K::ZN);
    k.kutu({.77f, .02f, Z1 - .07f}, {1.58f, 2.05f, Z1 - .04f}, CEVIZ, AHSAP, K::XP | K::XN | K::YP | K::ZN);
    for (int i = 0; i < 2; i++)
        k.kutu({.88f, .2f + i * .95f, Z1 - .085f}, {1.47f, .98f + i * .95f, Z1 - .07f}, KOYU, AHSAP, K::XP | K::XN | K::YP | K::YN | K::ZN);
    k.kutu({.82f, 1.02f, Z1 - .13f}, {.85f, 1.08f, Z1 - .07f}, HARDAL, DUZ);
    k.kutu({-1.6f, .72f, 1.98f}, {.2f, .77f, Z1}, CEVIZ, AHSAP, K::HEPSI, true);
    k.kutu({-1.55f, 0, 2.02f}, {.15f, .72f, Z1}, rk(0x7a4e33), AHSAP, K::XP | K::XN | K::ZN);
    for (int i = 0; i < 3; i++) {
        float x = -1.5f + i * .555f;
        k.kutu({x, .08f, 2.0f}, {x + .5f, .66f, 2.02f}, CEVIZ, AHSAP, K::XP | K::XN | K::YP | K::YN | K::ZN);
        k.kutu({x + .22f, .4f, 1.975f}, {x + .28f, .42f, 2.0f}, HARDAL, DUZ);
    }
    k.kutu({-1.2f, 1.15f, Z1 - .03f}, {-.2f, 1.85f, Z1}, HARDAL, AHSAP, K::XP | K::XN | K::YP | K::YN | K::ZN);
    k.dort({-.25f, 1.2f, Z1 - .033f}, {-.9f, 0, 0}, {0, .6f, 0}, rk(0x39525f), DUZ);
    k.dort({-.25f, 1.2f, Z1 - .035f}, {-.9f, 0, 0}, {0, .2f, 0}, rk(0x24434a), DUZ);
    k.dort({-.55f, 1.52f, Z1 - .036f}, {-.14f, 0, 0}, {0, .14f, 0}, rk(0xe8c37a), DUZ);
    // bitki
    k.silindir({2.15f, 0, 1.75f}, .36f, .15f, .21f, 14, KREM, DUZ);
    for (int i = 0; i < 16; i++) {
        float t = i * 2.4f, l = .55f + .4f * k.rast(), yat = .25f + .5f * k.rast(), en = .055f;
        V3 kk{2.15f, .36f, 1.75f}, dy{std::sin(t), 0, std::cos(t)}, yn{std::cos(t), 0, -std::sin(t)};
        V3 o = kk + dy * (yat * .35f) + V3{0, l * .75f, 0}, u = kk + dy * (yat * .8f) + V3{0, l, 0};
        for (int yz = 0; yz < 2; yz++) {
            V3 w = yn * (yz ? -1.0f : 1.0f);
            k.serbest(kk - w * .012f, kk + w * .012f, o + w * en, o - w * en, rk(0x4c7a45), DUZ);
            k.serbest(o - w * en, o + w * en, u, u, rk(0x5c8d50), DUZ);
        }
    }

    // ---- ışık haritasında yer dağıt (raf yöntemi)
    std::vector<int> sira(k.s.d.size());
    std::iota(sira.begin(), sira.end(), 0);
    for (Dortgen &q : k.s.d) {
        if (q.malzeme >= ISIKLI) continue;
        auto n = [](float m) { return std::max(2, std::min(400, int(std::ceil(m / PISIRME_ADIMI)) + 1)); };
        q.ien = n(std::max(boy(q.p[1] - q.p[0]), boy(q.p[2] - q.p[3])));
        q.iboy = n(std::max(boy(q.p[3] - q.p[0]), boy(q.p[2] - q.p[1])));
    }
    std::stable_sort(sira.begin(), sira.end(), [&](int a, int b) { return k.s.d[a].iboy > k.s.d[b].iboy; });
    int x = 0, y = 0, raf = 0;
    for (int i : sira) {
        Dortgen &q = k.s.d[i];
        if (!q.ien) continue;
        if (x + q.ien > HARITA) { x = 0; y += raf; raf = 0; }
        q.ix = x; q.iy = y;
        x += q.ien;
        raf = std::max(raf, q.iboy);
    }
    return k.s;
}
