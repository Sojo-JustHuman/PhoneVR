// Bütün 6DoF zinciri uygulamadaki sırayla: sensörler -> baş takibi -> konum motoru (gecikmeli kare) -> ekranda gösterilen yer.
// hareket_dene <kayıt> <en çok ortalama hata cm> [yaz]
#include "../cekirdek/hareket.h"
#include "../cekirdek/kafa.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <vector>
static void karton(std::vector<uint8_t> &y) {      // görüntüye giren gözlük kenarı
    for (int j = 0; j < 480; j++) for (int i = 0; i < 640; i++) { bool ic = i > 90 + 14 * ((j / 37) % 3) && i < 600 - 11 * ((j / 29) % 4) && j < 440 - 9 * ((i / 41) % 3); if (!ic) y[size_t(j * 640 + i)] = uint8_t(70 + 60 * ((i / 23 + j / 31) & 1)); }
}
struct Kare { double t; V3 p; Q q; std::vector<uint8_t> y; };
int main(int n, char **a) {
    FILE *f = fopen(a[1], "rb"); float ay[2]; if (!f || fread(ay, 4, 2, f) != 2) return 1;
    KafaTakibi kafa; Hareket h; std::vector<Kare> bek; struct Ger { double t; V3 p; Q q; }; std::vector<Ger> g;
    auto env = [](const char *e, double v) { const char *z = getenv(e); return z ? atof(z) : v; };   // gerçek telefonda olabilecek hatalar
    const double SAAT = env("SAAT", 0), KESIK = env("KESIK", 1e9), IVME = env("IVME", 0); const bool KARTON = env("KARTON", 0) > 0;
    if (const char *u = getenv("UYUM")) {              // aynı bozuk telefonla önce uyum ölçümü (başka kayıttan)
        FILE *g = fopen(u, "rb"); float z[2]; if (!g || fread(z, 4, 2, g) != 2) return 1;
        UyumOlcer uo; uo.basla(640, 480, z[0] * float(env("ODAK", 1)), int(env("ACI", 90)), z[1], dondur(Q{0, 0, -.70710678f, .70710678f}, V3{0, .065f, -.155f}));
        char c; double t; V3 w, a, p; Q q; std::vector<uint8_t> y(640 * 480);
        while (fread(&c, 1, 1, g) == 1 && fread(&t, 8, 1, g) == 1) {
            if (c == 'I') { if (fread(&w, 12, 1, g) + fread(&a, 12, 1, g) != 2) break; uo.jiroskop(w, int64_t((t + 100) * 1e9)); continue; }
            if (fread(&p, 12, 1, g) + fread(&q, 16, 1, g) + fread(y.data(), y.size(), 1, g) != 3) break;
            if (KARTON) karton(y);
            if (uo.kare(y.data(), 640, int64_t((t + 100 + SAAT) * 1e9))) break;
        }
        if (!uo.sonuc().iyi) { printf("uyum bulunamadi\n"); return 3; }
        h.uyumVer(uo.sonuc()); fclose(g);
    }
    char c; double t, cizimT = 0, basT = -1; V3 w, am; double top = 0, tit = 0; int say = 0, titN = 0, ac = 0, boz = 0; float enk = 0; V3 g0, e1, e2; bool sifir = false; std::vector<float> hl;
    auto ns = [](double s) { return int64_t((s + 100) * 1e9); };
    KonumAyar k; k.odak = ay[0] * float(env("ODAK", 1)); k.satirSn = ay[1]; k.aci = int(env("ACI", 90)); k.kamera = kameraYonu(k.aci); k.kol = {.022f, .060f, -.005f};
    struct Bek { double t; V3 k; }; std::vector<Bek> tah;
    while (fread(&c, 1, 1, f) == 1 && fread(&t, 8, 1, f) == 1) {
        if (c == 'K') { Kare z; z.t = t; z.y.resize(640 * 480); if (fread(&z.p, 12, 1, f) + fread(&z.q, 16, 1, f) + fread(z.y.data(), z.y.size(), 1, f) != 3) break; g.push_back({t, z.p, z.q}); bek.push_back(std::move(z)); continue; }
        if (fread(&w, 12, 1, f) + fread(&am, 12, 1, f) != 2) break;
        am = am + V3{float(IVME), float(-IVME * .7), float(IVME * .5)};
        kafa.jiroskop(w, ns(t)); kafa.ivme(am, ns(t)); h.jiroskop(w, ns(t)); h.ivme(am, ns(t));
        if (!ac && t > .05) { ac = 1; h.olcum([](TelefonOlcumu &o) { o.kameraVar(true); if (getenv("GERCEK")) { o.basla(); return 0; } o.ac(getenv("HAFIF") != nullptr, 60); o.uyumBitti(true); return 0; }); basT = t; }
        if (!bek.empty() && t > bek[0].t + .06) {        // kare 60 ms sonra işlenmiş olur
            Kare z = std::move(bek[0]); bek.erase(bek.begin()); if (z.t > KESIK) continue;
            if (KARTON) karton(z.y);
            static int kn = 0; if (kn++ % int(env("ATLA", 1))) continue;          // loş ışık: seyrek kare
            if (double g = env("GURULTU", 0)) { static unsigned r = 1; for (uint8_t &p : z.y) { r = r * 1664525u + 1013904223u; float u = float(r >> 16) / 65536 + float((r >> 4) & 65535) / 65536 - 1; p = uint8_t(sikistir(float(p) * .6f + u * float(g) * 2.4f, 0, 255)); } }
            if (double g = env("OIS", 0)) {                                       // titreşim önleyici mercek görüntüyü kaydırıyor
                float sx = float(g * std::sin(z.t * 8.2)), sy = float(g * std::sin(z.t * 6.1 + 1)); std::vector<uint8_t> e = z.y;
                for (int j = 0; j < 480; j++) for (int i = 0; i < 640; i++) { float x = sikistir(float(i) + sx, 0, 638), y = sikistir(float(j) + sy, 0, 478); int X = int(x), Y = int(y); float a = x - float(X), b = y - float(Y); const uint8_t *q = &e[size_t(Y * 640 + X)]; z.y[size_t(j * 640 + i)] = uint8_t((q[0] * (1 - a) + q[1] * a) * (1 - b) + (q[640] * (1 - a) + q[641] * a) * b); }
            }
            z.t += SAAT;
            Hareket::An an{kafa.hamYon(ns(z.t)), kafa.yonZamanda(ns(z.t)), kafa.gozTelefon(), kafa.sapma()};
            if (float d = h.kare(z.y.data(), 640, ns(z.t), k, an, nullptr, 0)) kafa.yawKaydir(d);
        }
        if (ac && t >= cizimT) { cizimT = t + 1 / 60.; h.cizim(1 / 60.f); boz += h.bozukVar(); { static int eh = -1, es = -1, ed = -1; int hl2, se; h.olcum([&](TelefonOlcumu &o) { hl2 = o.hal(); se = o.sebep(); return 0; }); int du = h.durum(); if (getenv("GERCEK") && (hl2 != eh || se != es || du != ed)) printf("  %.1f sn: hal %d sebep %d durum %d\n", t, eh = hl2, es = se, ed = du); } tah.push_back({t + .03, h.kayma(.03f)}); }
    }
    if (const char *u = getenv("AVK")) { auto k = h.kayit(); FILE *g = fopen(u, "wb"); fwrite(k.data(), 1, k.size(), g); fclose(g); }
    // Gerçek boyun yolu ile karşılaştır (başlangıç: 1 sn)
    auto ger = [&](double z, V3 &o) { for (size_t i = 1; i < g.size(); i++) if (g[i].t >= z) { float u = float((z - g[i - 1].t) / (g[i].t - g[i - 1].t)); V3 pp[2]; for (size_t j = 0; j < 2; j++) { const Ger &q = g[i - 1 + j]; pp[j] = q.p + dondur(q.q * kafa.gozTelefon(), V3{0, .01f, .075f} - V3{0, .075f, -.08f}); } o = pp[0] * (1 - u) + pp[1] * u; return true; } return false; };
    for (const Bek &b : tah) {
        V3 r; if (b.t < basT + env("BASLA", 1.6) || !ger(b.t, r)) continue;
        if (!sifir) { sifir = true; g0 = r - b.k; }
        V3 e = b.k - (r - g0); float z = boy(e); top += z * z; say++; enk = std::max(enk, z); hl.push_back(z);
        if (say > 2) { V3 d = e - e1 * 2 + e2; tit += nokta(d, d); titN++; } e2 = e1; e1 = e;
        if (n > 3 && say % 20 == 0) printf("%5.2f gercek %6.3f %6.3f %6.3f gosterilen %6.3f %6.3f %6.3f hata %.1f cm\n", b.t, (r - g0).x, (r - g0).y, (r - g0).z, b.k.x, b.k.y, b.k.z, z * 100);
    }
    if (!say) return 1;
    std::sort(hl.begin(), hl.end()); double ort = std::sqrt(top / say) * 100;
    printf("%s: ekranda hata ortalama %.1f cm, %%95 %.1f cm, en cok %.1f cm, kare arasi titreme %.2f mm, bozulma %d\n", a[1], ort, hl[hl.size() * 95 / 100] * 100, enk * 100, std::sqrt(tit / titN) * 1000 / 2.45, boz);
    if (getenv("GERCEK") && h.olcum([](TelefonOlcumu &o) { return o.hal(); }) != TelefonOlcumu::ACIK) { printf("6DoF acik kalmadi\n"); return 4; }
    return ort < atof(a[2]) ? 0 : 2;
}
