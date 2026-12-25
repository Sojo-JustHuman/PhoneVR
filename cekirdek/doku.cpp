#include "doku.h"
#include "matematik.h"

namespace {
float karma(int x, int y, int t) {
    uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + uint32_t(t) * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return ((h ^ (h >> 16)) & 0xffffff) / 16777215.0f;
}
// Kendini tekrar eden değer gürültüsü: hücre sayısı p,q
float gur(float u, float v, int p, int q, int t) {
    u *= p; v *= q;
    int x = int(std::floor(u)), y = int(std::floor(v));
    float a = u - x, b = v - y;
    a = a * a * (3 - 2 * a); b = b * b * (3 - 2 * b);
    auto k = [&](int i, int j) { return karma(((x + i) % p + p) % p, ((y + j) % q + q) % q, t); };
    return (k(0, 0) * (1 - a) + k(1, 0) * a) * (1 - b) + (k(0, 1) * (1 - a) + k(1, 1) * a) * b;
}
float gur4(float u, float v, int p, int q, int t) {
    return gur(u, v, p, q, t) * .5f + gur(u, v, p * 2, q * 2, t + 1) * .27f + gur(u, v, p * 4, q * 4, t + 2) * .15f +
           gur(u, v, p * 8, q * 8, t + 3) * .08f;
}
float gecis(float a, float b, float x) { x = sikistir((x - a) / (b - a), 0, 1); return x * x * (3 - 2 * x); }
V3 karis(V3 a, V3 b, float t) { return a + (b - a) * t; }
V3 rk(uint32_t h) { return {(h >> 16 & 255) / 255.f, (h >> 8 & 255) / 255.f, (h & 255) / 255.f}; }
void yaz(uint8_t *p, V3 c) {
    p[0] = uint8_t(sikistir(c.x, 0, 1) * 255 + .5f);
    p[1] = uint8_t(sikistir(c.y, 0, 1) * 255 + .5f);
    p[2] = uint8_t(sikistir(c.z, 0, 1) * 255 + .5f);
}

V3 kilim(float u, float v) {
    // Anadolu kilimi: bordür + iç içe basamaklı baklavalar
    const V3 kirmizi = rk(0x9c3a2b), lacivert = rk(0x28415c), krem = rk(0xe8d9b8), hardal = rk(0xcf9437), yesil = rk(0x4d6b4a);
    float X = u * 26, Y = v * 17;                       // düğüm benzeri basamaklar için birim
    float kx = std::fmin(X, 26 - X), ky = std::fmin(Y, 17 - Y), k = std::fmin(kx, ky);
    if (k < .35f) return krem;
    if (k < .7f) return kirmizi * .8f;
    if (k < 2.1f) {                                       // zikzak bordür
        float boyun = kx < ky ? Y : X, z = std::fabs(std::fmod(boyun, 1.0f) - .5f) * 2;
        z = std::floor(z * 5) / 5;
        return (k - .7f) / 1.4f < z * .8f + .1f ? lacivert : hardal;
    }
    if (k < 2.45f) return krem;
    float ux = std::fmod(X - 2.45f, 7.033f) - 3.5167f, uy = Y - 8.5f;
    float b = std::floor(std::fabs(ux) * 5) / 5 / 3.4f + std::floor(std::fabs(uy) * 5) / 5 / 5.6f;
    if (b > 1) {                                          // aralardaki küçük motifler
        float c = std::fabs(std::fmod(X, 1.2f) - .6f) + std::fabs(std::fmod(Y, 1.2f) - .6f);
        return c < .2f ? hardal : kirmizi;
    }
    if (b > .86f) return krem;
    if (b > .66f) return lacivert;
    if (b > .54f) return hardal;
    if (b > .34f) return kirmizi;
    if (b > .22f) return krem;
    return yesil;
}
}

std::vector<uint8_t> malzemeDokulari() {
    std::vector<uint8_t> c(DOKU * DOKU * 3 * DOKU_KAT);
    for (int y = 0; y < DOKU; y++)
        for (int x = 0; x < DOKU; x++) {
            float u = (x + .5f) / DOKU, v = (y + .5f) / DOKU;
            auto p = [&](int k) { return &c[(k * DOKU * DOKU + y * DOKU + x) * 3]; };
            // düz sıva: çok hafif pütür
            float g = .95f + .05f * gur4(u, v, 8, 8, 1);
            yaz(p(0), {g, g, g});
            // parke: 1 m karede 7 sıra, uzunluk yönü u
            {
                int s = int(v * 7);
                float kv = v * 7 - s, ku = std::fmod(u + karma(s, 3, 5), 1.0f) * 1;
                float ton = .78f + .24f * karma(s, 0, 9), d = gur4(ku, v, 3, 90, 20 + s);
                float bos = gecis(0, .035f, std::fmin(kv, 1 - kv)) * gecis(0, .004f, std::fmin(ku, 1 - ku));
                yaz(p(1), V3{1, .97f, .92f} * (ton * (.78f + .32f * d) * (.45f + .55f * bos)));
            }
            // ahşap damarı: uzunluk yönü u
            {
                float e = gur(u, v, 2, 3, 40) * .06f, d = gur4(u, std::fmod(v + e + 1, 1.0f), 2, 40, 41);
                float h = .5f + .5f * std::sin((v + e) * 6.2831853f * 9 + gur(u, v, 3, 4, 47) * 5);
                yaz(p(2), V3{1, .97f, .93f} * (.72f + .22f * d + .1f * h));
            }
            // dokuma kumaş
            {
                float a = std::sin(u * 6.2831853f * 90), b = std::sin(v * 6.2831853f * 90);
                g = .86f + .07f * a * b + .1f * (gur4(u, v, 24, 24, 60) - .5f);
                yaz(p(3), {g, g, g});
            }
            yaz(p(4), kilim(u, v) * (.86f + .1f * std::sin(v * 6.2831853f * 130) * .5f + .12f * gur4(u, v, 40, 40, 70)));
            // tuğla: 1 m'de 4 x 12
            {
                float sy = v * 12; int s = int(sy);
                float sx = u * 4 + (s & 1) * .5f; int t = int(sx) % 4;
                float kx = sx - int(sx), ky = sy - s;
                float der = gecis(.02f, .05f, std::fmin(kx, 1 - kx)) * gecis(.06f, .14f, std::fmin(ky, 1 - ky));
                float ton = .72f + .36f * karma(t, s, 80), n = gur4(u, v, 30, 30, 81);
                yaz(p(5), karis(V3{.98f, 1.15f, 1.25f} * (.62f + .15f * n), V3{1, .96f, .93f} * (ton * (.82f + .3f * n)), der));
            }
        }
    return c;
}

std::vector<uint8_t> manzaraDokulari() {
    // Körfeze bakan bir ev: gök, güneş/ay, karşı kıyı tepeleri, deniz, yakında çamlar
    std::vector<uint8_t> c(MANZARA_EN * MANZARA_BOY * 3 * 3);
    struct Ton { V3 ust, ufuk, parilti, dag1, dag2, deniz, cam; };
    const Ton T[3] = {
        {rk(0x5b9bd0), rk(0xd9e9ee), rk(0xfff4d8), rk(0x9fb9c4), rk(0x6d8f8a), rk(0x5f9db3), rk(0x35583f)},
        {rk(0x3d4a78), rk(0xf2a765), rk(0xffd79a), rk(0x8a5f78), rk(0x54405f), rk(0x8d6a7c), rk(0x231f33)},
        {rk(0x070d1f), rk(0x1f2c4a), rk(0xe6ecf5), rk(0x16203a), rk(0x0f172b), rk(0x14203a), rk(0x060a14)}};
    for (int k = 0; k < 3; k++) {
        const Ton &t = T[k];
        float gx = k == 2 ? .60f : .47f, gy = k == 0 ? .92f : k == 1 ? .505f : .74f;      // güneş / ay
        for (int y = 0; y < MANZARA_BOY; y++)
            for (int x = 0; x < MANZARA_EN; x++) {
                float u = (x + .5f) / MANZARA_EN, v = (y + .5f) / MANZARA_BOY;      // v=0 alt
                const float UFUK = .42f;
                V3 r;
                float dx = (u - gx) * 2, dy = v - gy, m = std::sqrt(dx * dx + dy * dy);
                auto gok = [&](float vv) {
                    V3 g = karis(t.ufuk, t.ust, gecis(UFUK, k == 1 ? .95f : 1.0f, vv));
                    float bul = gur4(u, vv * 3.2f, 5, 9, 90 + k) * gecis(UFUK, .6f, vv);
                    g = karis(g, karis(t.ufuk, t.parilti, .4f), gecis(.5f, .78f, bul) * (k == 2 ? .10f : .5f));
                    return g;
                };
                if (v > UFUK) {
                    r = gok(v);
                    r = r + t.parilti * ((k == 2 ? .10f : .38f) * std::exp(-m * (k == 2 ? 14 : 7)));
                    if (k == 2 && karma(x, y, 7) > .9988f && v > .5f) r = r + V3{.75f, .8f, .9f} * karma(y, x, 8);
                    r = karis(r, t.parilti, gecis(k == 2 ? .024f : .034f, k == 2 ? .021f : .029f, m) * (k == 0 ? 0.f : 1.f));
                    float d1 = UFUK + .035f + .11f * gur4(u, .3f, 5, 1, 120), d2 = UFUK - .01f + .10f * gur4(u, .7f, 7, 1, 130);
                    if (v < d1) r = karis(t.dag1, t.ufuk, .35f * gecis(d1, UFUK, v));
                    if (v < d2) {
                        r = t.dag2;
                        // karşı kıyıda ışıklar
                        if (k > 0 && v < UFUK + .03f && karma(x / 2, y / 2, 11) > .986f) r = rk(0xffd48a) * (k == 2 ? .95f : .8f);
                    }
                } else {
                    float d = UFUK - v, dal = gur(u + v * .3f, d * 5, int(18), 60, 140);
                    r = karis(karis(t.ufuk, t.deniz, .55f), t.deniz * .7f, gecis(0, .3f, d));
                    r = r * (.94f + .12f * dal);
                    float yol = std::exp(-std::fabs(u - gx) * (k == 0 ? 8 : 16) / (.35f + d * 2.2f));
                    r = karis(r, t.parilti, yol * gecis(.42f, .72f, dal) * (k == 0 ? .35f : .7f));
                }
                // ön planda çam siluetleri
                for (int a = 0; a < 9; a++) {
                    float cx = .03f + a * .118f + karma(a, 1, 150) * .05f, h = .25f + .24f * karma(a, 2, 150);
                    if (a == 4 || a == 5) h *= .5f;
                    float yy = v / h;
                    if (yy > 1) continue;
                    float dis = std::fabs(u - cx) * 2 / h;
                    float kat = std::fmod(yy * 7, 1.0f), en = (1 - yy) * .21f + .055f * (1 - kat) * (1.1f - yy);
                    if (dis < en + .02f * gur(u, v, 160, 90, 151)) r = karis(t.cam, t.dag2, .25f * karma(a, 3, 150));
                }
                yaz(&c[(size_t(k) * MANZARA_BOY * MANZARA_EN + y * MANZARA_EN + x) * 3], r);
            }
    }
    return c;
}
