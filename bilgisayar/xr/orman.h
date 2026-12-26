// Orman: elle itilerek gezilen ebelemece. Yalnızca oyunun kuralları ve hareketi; çizim ve VR burada yok, her yerde sınanabilir.
// El bir yüzeye değince orada kalır, kolun hareketi gövdeyi ters yöne iter. Tutununca (parmaklar birleşik) el ayrılmaz: tırmanılır.
#pragma once
#include "../../cekirdek/matematik.h"
#include <algorithm>
#include <cstdint>
#include <vector>
namespace orman {
struct Sekil { V3 a, b; float r; int tur; };                      // kapsül. tur: 0 gövde, 1 dal, 2 kaya, 3 kütük
struct Tabla { V3 m; float r, k; };                               // ağaç evi tabanı: yatık disk (k: yarı kalınlık)
const float ALAN = 16, GOZ = .48f, KOL = 2.f, EL_R = .06f;        // GOZ: oyundaki göz yüksekliği, KOL: kolun uzatılma katsayısı
struct Dunya {
    std::vector<Sekil> s; std::vector<Tabla> t;
    static uint32_t rast(uint32_t &h) { h ^= h << 13; h ^= h >> 17; h ^= h << 5; return h; }
    Dunya() {
        uint32_t h = 90210; auto u = [&](float a, float b) { return a + (b - a) * float(rast(h) % 10007) / 10007; };
        std::vector<V3> ag; for (int d = 0; d < 4000 && ag.size() < 17; d++) { float w = u(0, 6.2832f), q = u(2.6f, 14); V3 p{std::sin(w) * q, 0, -std::cos(w) * q}; bool ol = true; for (V3 o : ag) if (boy(o - p) < 3.3f) ol = false; if (ol) ag.push_back(p); }
        for (size_t i = 0; i < ag.size(); i++) {
            V3 p = ag[i], ust = p + V3{u(-.3f, .3f), u(4.6f, 6.4f), u(-.3f, .3f)}; float r = u(.24f, .38f); s.push_back({p - V3{0, .4f, 0}, ust, r, 0});
            if (i % 3 == 0) t.push_back({p + V3{0, u(1.7f, 2.5f), 0}, u(1.0f, 1.35f), .07f});
            for (int k = 0; k < 2; k++) { float w = u(0, 6.28f), y = u(1.2f, 3.2f); V3 b = p + V3{0, y, 0}; s.push_back({b, b + V3{std::sin(w) * u(1.0f, 1.5f), u(.2f, .5f), std::cos(w) * u(1.0f, 1.5f)}, .085f, 1}); }
        }
        for (int i = 0; i < 13; i++) { float w = u(0, 6.28f), q = u(3, 14.5f), r = u(.45f, 1.1f); V3 p{std::sin(w) * q, -r * .35f, std::cos(w) * q}; s.push_back({p, p, r, 2}); }
        for (int i = 0; i < 5; i++) { float w = u(0, 6.28f), q = u(4, 12), y = u(0, 6.28f); V3 p{std::sin(w) * q, .22f, std::cos(w) * q}, d{std::sin(y) * 1.2f, 0, std::cos(y) * 1.2f}; s.push_back({p - d, p + d, .24f, 3}); }
    }
    float uzak(V3 p) const {                                      // en yakın yüzeye uzaklık (içerideyse eksi)
        float e = std::fmin(p.y, ALAN - std::hypot(p.x, p.z));
        for (const Sekil &k : s) { V3 c = k.b - k.a, o = p - k.a; float l = nokta(c, c), m = l > 0 ? sikistir(nokta(o, c) / l, 0, 1) : 0; e = std::fmin(e, boy(o - c * m) - k.r); }
        for (const Tabla &k : t) { float x = std::hypot(p.x - k.m.x, p.z - k.m.z) - k.r, y = std::fabs(p.y - k.m.y) - k.k; e = std::fmin(e, std::fmin(std::fmax(x, y), 0.f) + std::hypot(std::fmax(x, 0.f), std::fmax(y, 0.f))); }
        return e;
    }
    V3 dik(V3 p) const { const float h = .004f; return birim(V3{uzak(p + V3{h, 0, 0}) - uzak(p - V3{h, 0, 0}), uzak(p + V3{0, h, 0}) - uzak(p - V3{0, h, 0}), uzak(p + V3{0, 0, h}) - uzak(p - V3{0, 0, h})}); }
    V3 cikar(V3 p, float r, V3 *n = nullptr) const { for (int i = 0; i < 4; i++) { float d = uzak(p); if (d >= r) break; V3 k = dik(p); if (boy(k) < .5f) k = {0, 1, 0}; if (n) *n = k; p = p + k * (r - d); } return p; }
};
struct Girdi { V3 bas; struct { bool var = false, tut = false; V3 p; } el[2]; float cx = 0, cy = 0; bool zipla = false; V3 ileri{0, 0, -1}; };   // VR odasının koordinatında
struct Canli { V3 p, v; float yon = 0, bekle = 0, plan = 0, hop = 0; V3 hedef; };
struct Oyun {
    Dunya d; V3 P; float yaw = 0;                                 // oyuncunun VR odası -> orman
    V3 v, it; struct El { bool var = false, tem = false, tut = false; V3 cap, n, p; } el[2]; V3 onceki[2]; bool oncekiVar[2] = {}; V3 oncekiBas; bool ilk = true;
    Canli c[3]; int ebe = -1; float dokunma = 12, sure = 0; int yakaladi = 0, yakalandi = 0; int ses = 0;      // ebe: -1 kimse, 0..2 canlılar, 3 oyuncu. ses: 1 dokunuş, 2 ebe oldun, 3 yakaladın
    uint32_t h = 12345;
    float rast(float a, float b) { return a + (b - a) * float(Dunya::rast(h) % 10007) / 10007; }
    Oyun() { for (int i = 0; i < 3; i++) { float w = 2.1f * float(i) - .15f, q = i ? 6.f : 2.6f; c[i].p = d.cikar({std::sin(w) * q, .3f, -std::cos(w) * q}, .24f); c[i].plan = 4; c[i].hedef = c[i].p; } }
    V3 cevir(V3 q) const { float s = std::sin(yaw), k = std::cos(yaw); return {q.x * k + q.z * s, q.y, -q.x * s + q.z * k}; }
    V3 dunya(V3 q) const { return P + cevir(q - V3{0, 1.5f - GOZ, 0}); }
    V3 basi(V3 bas) const { return dunya(bas); }
    void don(float a, V3 bas) { V3 o = dunya(bas); yaw += a; P = P + (o - dunya(bas)); }
    void adim(const Girdi &g, float dt) {
        dt = sikistir(dt, 0, .1f); if (ilk) { ilk = false; oncekiBas = g.bas; P = V3{} - V3{g.bas.x, 0, g.bas.z}; }
        int n = std::max(1, int(dt * 120 + .5f)); float h1 = dt / float(n); ses = 0;
        for (int i = 1; i <= n; i++) {                            // eller 30/sn gelir: arayı doldur, yüzeyi atlamasın
            float a = float(i) / float(n); Girdi k = g; k.bas = oncekiBas + (g.bas - oncekiBas) * a; for (int e = 0; e < 2; e++) if (g.el[e].var && oncekiVar[e]) k.el[e].p = onceki[e] + (g.el[e].p - onceki[e]) * a; oyuncu(k, h1); canlilar(k, h1);
        }
        oncekiBas = g.bas; for (int e = 0; e < 2; e++) { oncekiVar[e] = g.el[e].var; onceki[e] = g.el[e].p; } sure += dt;
    }
  private:
    void oyuncu(const Girdi &g, float dt) {
        V3 top; int say = 0; bool once = el[0].tem || el[0].tut || el[1].tem || el[1].tut, yer = false; V3 govde = dunya(g.bas);
        for (int i = 0; i < 2; i++) {
            El &e = el[i]; e.var = g.el[i].var; if (!e.var) { e.tem = e.tut = false; continue; }
            V3 T = govde + cevir((g.el[i].p - g.bas) * KOL); float u = d.uzak(T);
            if (!g.el[i].tut) e.tut = false; else if (!e.tut && (u < .16f || e.tem)) { if (!e.tem) { e.cap = d.cikar(T, EL_R); ses = 1; } e.tut = true; e.n = d.dik(e.cap); }
            if (!e.tut) { if (e.tem) { if (nokta(T - e.cap, e.n) > .035f) e.tem = false; } else if (u < EL_R) { e.tem = true; e.cap = d.cikar(T, EL_R, &e.n); if (!ses) ses = 1; } }
            if (e.tem && !e.tut && el[1 - i].tut) { e.cap = d.cikar(T, EL_R, &e.n); continue; }       // öteki el tutunuyorken bu el yüzeyde serbestçe kayar
            if (e.tem || e.tut) {
                V3 f = e.cap - T; if (!e.tut) { float k = nokta(f, e.n); if (k < 0) f = f - e.n * k; if (e.n.y > .5f) yer = true; } else yer = true;
                if (boy(f) > .6f) { e.tem = e.tut = false; e.p = T; continue; }          // gövde takıldı: el kaysın
                float b = boy(f); top = top + (b > .006f ? f * ((b - .006f) / b) : V3{}); say++;   // el takibinin titremesi gövdeyi sallamasın
            }
        }
        const bool simdi = say > 0;
        if (simdi) { V3 m = top * (1.f / float(say) * (1 - std::exp(-dt / .02f))); it = it + (m * (1 / dt) - it) * (1 - std::exp(-dt / .06f)); P = P + m; v = yer ? V3{} : v + V3{0, -2.f * dt, 0}; if (!yer) P = P + v * dt; }
        else {
            if (once) { float b = boy(it) * 1.3f; v = b < .7f ? V3{} : it * (1.3f * std::fmin(1.f, 6.5f / b)); } it = {};
            v.y -= 8 * dt; P = P + v * dt;
        }
        V3 y = cevir(birim(V3{g.ileri.x, 0, g.ileri.z})), sag{-y.z, 0, y.x}; P = P + (y * g.cy + sag * g.cx) * (2.2f * dt);          // oyun kolu ya da klavye
        // Gövde ve baş duvara girmesin
        const V3 GV{0, -.28f, 0}; V3 b0 = dunya(g.bas), nn{0, 0, 0}, g1 = d.cikar(b0 + GV, .18f, &nn); P = P + (g1 - (b0 + GV));
        V3 b1 = dunya(g.bas), n2{0, 0, 0}, g2 = d.cikar(b1, .13f, &n2); P = P + (g2 - b1);
        for (V3 q : {nn, n2}) if (boy(q) > .5f) { float k = nokta(v, q); if (k < 0) v = v - q * k; }
        if (nn.y > .6f) { float k = std::exp(-dt * 3); v.x *= k; v.z *= k; if (g.zipla) v.y = 4.2f; }
        for (int i = 0; i < 2; i++) if (el[i].var) el[i].p = el[i].tem || el[i].tut ? el[i].cap : d.cikar(dunya(g.bas) + cevir((g.el[i].p - g.bas) * KOL), EL_R);
    }
    void canlilar(const Girdi &g, float dt) {
        V3 ben = dunya(g.bas) + V3{0, -.2f, 0}; dokunma -= dt;
        if (ebe < 0 && dokunma < 0) { ebe = 0; c[0].bekle = 1.5f; }               // ilk 12 saniye alışma süresi
        for (int i = 0; i < 3; i++) {
            Canli &k = c[i]; k.bekle -= dt; k.plan -= dt; k.hop -= dt;
            V3 ek = ebe == 3 ? ben : ebe >= 0 ? c[ebe].p : V3{}; float hiz = 1.5f;
            if (ebe == i) {                                                       // en yakını kovala; hep oyuncuya yüklenmesin
                float en = boy(ben - k.p) * 1.25f; k.hedef = ben; for (int j = 0; j < 3; j++) if (j != i && boy(c[j].p - k.p) < en) { en = boy(c[j].p - k.p); k.hedef = c[j].p; } hiz = 2.5f;
            } else if (ebe >= 0 && boy(ek - k.p) < 5) { V3 f = k.p - ek; f.y = 0; f = birim(f); if (k.plan < 0) { k.plan = rast(.5f, 1.2f); k.yon = rast(-.9f, .9f); } float s = std::sin(k.yon), o = std::cos(k.yon); V3 q = k.p + V3{f.x * o + f.z * s, 0, -f.x * s + f.z * o} * 2; if (std::hypot(q.x, q.z) > ALAN - 1.5f) q = q * .3f; k.hedef = q; hiz = ebe == 3 ? 1.9f : 2.3f; }
            else if (k.plan < 0) { k.plan = rast(2, 5); float w = rast(0, 6.28f), q = rast(1, 12); k.hedef = {std::sin(w) * q, .2f, std::cos(w) * q}; }
            V3 nn{0, 0, 0}; k.v.y -= 8 * dt; k.p = k.p + k.v * dt; k.p = d.cikar(k.p, .24f, &nn); bool yerde = nn.y > .5f; if (boy(nn) > .5f) { float b = nokta(k.v, nn); if (b < 0) k.v = k.v - nn * b; }
            V3 f = k.hedef - k.p; float yatay = std::hypot(f.x, f.z);
            if (k.bekle > 0) { if (yerde) k.v = k.v * std::exp(-dt * 8); }
            else if (yerde && k.hop < 0 && yatay > .25f) { V3 y{f.x / yatay, 0, f.z / yatay}; k.v = y * hiz + V3{0, 1.7f, 0}; k.hop = .12f; }   // zıplaya zıplaya
            else if (boy(nn) > .5f && !yerde && nn.y > -.3f) { k.v.y = std::fmin(k.v.y + 22 * dt, 1.7f); }                                     // ağaca çarptı: tırmanıp aşsın
            else if (yerde) { float s = std::exp(-dt * 7); k.v.x *= s; k.v.z *= s; }
        }
        if (ebe < 0 || dokunma > 0) return;
        if (ebe == 3) { for (int i = 0; i < 3; i++) { bool ol = boy(c[i].p - ben) < .48f; for (const El &e : el) ol |= e.var && boy(c[i].p - e.p) < .40f; if (ol) { ebe = i; dokunma = 2; c[i].bekle = 3; yakaladi++; ses = 3; return; } } }
        else if (c[ebe].bekle <= 0) { V3 q = c[ebe].p; if (boy(q - ben) < .55f) { ebe = 3; dokunma = 1.5f; yakalandi++; ses = 2; return; } for (int j = 0; j < 3; j++) if (j != ebe && boy(q - c[j].p) < .55f) { ebe = j; c[j].bekle = 2.5f; dokunma = 1.5f; return; } }
    }
};
}
