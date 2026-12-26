// Çekirdeğin ekransız denenebilen kısımları. Derlemede her seferinde çalışır.
#include "../cekirdek/el.h"
#include <random>
#include "../cekirdek/el_iskelet.h"
#include "../cekirdek/gozluk.h"
#include "../cekirdek/kafa.h"
#include "../cekirdek/olcum.h"
#include <cstdio>
#include <cstdlib>
#include <random>

static int hata = 0;
#define DENE(k, ...) do { bool ok_ = (k); printf("%s  ", ok_ ? "tamam" : "HATA "); printf(__VA_ARGS__); puts(""); if (!ok_) hata++; } while (0)
static float derece(float r) { return r * 57.29578f; }
static float aci(V3 a, V3 b) { return derece(std::acos(sikistir(nokta(birim(a), birim(b)), -1, 1))); }

// Gerçek kafa hareketinden sensör verisi üretir. goz: göz->dünya yönü
struct Sahte {
    KafaTakibi k;
    std::mt19937 r{7};
    int64_t t = 1000000000;
    V3 sapma{0.01f, -0.015f, 0.008f};
    bool ters = false;
    Q g2t() const { float s = std::sqrt(.5f); return ters ? Q{0, 0, s, s} : Q{0, 0, -s, s}; }
    float gur(float s) { return std::normal_distribution<float>(0, s)(r); }
    void adim(Q once, Q simdi, float dt) {
        Q a = once * tersi(g2t()), b = simdi * tersi(g2t());
        Q d = birim(tersi(a) * b);
        if (d.w < 0) d = {-d.x, -d.y, -d.z, -d.w};
        V3 w{d.x * 2 / dt, d.y * 2 / dt, d.z * 2 / dt};
        t += int64_t(dt * 1e9);
        V3 yukari = dondur(tersi(b), {0, 1, 0}) * 9.81f;
        k.ivme(yukari + V3{gur(.05f), gur(.05f), gur(.05f)}, t);
        k.jiroskop(w + sapma + V3{gur(.002f), gur(.002f), gur(.002f)}, t);
    }
};
static Q ypr(float y, float p, float r) { return donusten({0, y, 0}) * donusten({p, 0, 0}) * donusten({0, 0, r}); }

int main() {
    const float dt = 0.005f, R = 0.0174533f;
    for (int ters = 0; ters < 2; ters++) {
        Sahte s;
        s.ters = ters;
        Q q = ypr(0.7f, 0, 0);
        for (int i = 0; i < 600; i++) s.adim(q, q, dt);
        s.k.ortala();
        DENE(s.k.ters() == bool(ters), "takilis yonu algilandi (ters=%d)", ters);
        V3 f = dondur(s.k.yon(0), {0, 0, -1});
        DENE(aci(f, {0, 0, -1}) < 1, "ortalayinca on tam karsida: %.2f derece", aci(f, {0, 0, -1}));
        Q e = q;
        for (int i = 1; i <= 200; i++) { Q n = ypr(0.7f - 40 * R * i / 200, 0, 0); s.adim(e, n, dt); e = n; }
        f = dondur(s.k.yon(0), {0, 0, -1});
        DENE(f.x > 0 && std::fabs(aci(f, {0, 0, -1}) - 40) < 1.5f, "saga 40 derece donus: %.1f", aci(f, {0, 0, -1}));
        for (int i = 1; i <= 200; i++) { Q n = ypr(0.7f - 40 * R, 30 * R * i / 200, 0); s.adim(e, n, dt); e = n; }
        f = dondur(s.k.yon(0), {0, 0, -1});
        DENE(std::fabs(derece(std::asin(f.y)) - 30) < 1.5f, "yukari 30 derece: %.1f", derece(std::asin(f.y)));
        for (int i = 0; i < 12000; i++) s.adim(e, e, dt);       // 1 dakika hareketsiz
        V3 g = dondur(s.k.yon(0), {0, 0, -1});
        DENE(aci(f, g) < 1.5f, "1 dakikada kayma: %.2f derece", aci(f, g));
    }
    {   // Tahmin: sabit hizla donerken 30 ms sonrasini bilmeli
        Sahte s; s.sapma = {}; Q e = ypr(0, 0, 0);
        for (int i = 0; i < 10; i++) s.adim(e, e, dt);
        for (int i = 1; i <= 100; i++) { Q n = ypr(120 * R * i * dt, 0, 0); s.adim(e, n, dt); e = n; }
        float a = aci(dondur(s.k.yon(0.03f), {0, 0, -1}), dondur(ypr(120 * R * (0.5f + 0.03f), 0, 0), {0, 0, -1}));
        DENE(a < 1, "120 derece/sn donuste 30 ms tahmin hatasi: %.2f derece", a);
    }
    {   // Mercek agi: merkez dogru yerde, iki goz ayna
        GozlukProfili g; EkranBilgisi e{2400, 1080, 0.1545f, 0.0695f};
        Gorus L = gozGorusu(g, e, 0), S = gozGorusu(g, e, 1);
        DENE(std::fabs(L.sol - S.sag) < 1e-5f && std::fabs(L.sag - S.sol) < 1e-5f, "iki goz birbirinin aynasi");
        float acik = derece(std::atan(L.sol) + std::atan(L.sag));
        DENE(acik > 70 && acik < 105, "yatay gorus %.0f derece", acik);
        std::vector<float> v; bozulmaAgi(g, e, 0, 40, v);
        float en = 9, u = 0, w = 0;
        for (size_t i = 0; i < v.size(); i += 4) {
            float d = std::hypot(v[i] * e.enM / 2 + g.mercekAraligi / 2, v[i + 1] * e.boyM / 2);
            if (d < en) { en = d; u = v[i + 2]; w = v[i + 3]; }
        }
        DENE(std::fabs(u - L.sol / (L.sol + L.sag)) < .03f && std::fabs(w - .5f) < .03f, "mercek merkezi goruntunun ortasinda");
    }
    {   // Kafa gecmisi: 100 ms onceki yon hatirlaniyor mu
        Sahte s; s.sapma = {}; Q e = ypr(0, 0, 0);
        for (int i = 0; i < 10; i++) s.adim(e, e, dt);
        for (int i = 1; i <= 100; i++) { Q n = ypr(90 * R * i * dt, 0, 0); s.adim(e, n, dt); e = n; }
        float a = aci(dondur(s.k.yonZamanda(s.t - 100000000), {0, 0, -1}), dondur(ypr(90 * R * .4f, 0, 0), {0, 0, -1}));
        DENE(a < 1, "100 ms onceki kafa yonu hatasi: %.2f derece", a);
    }
    {   // El: bilinen yerdeki sahte elin 3B konumu geri bulunuyor mu
        const float W = 640, H = 480, F = 480;
        std::vector<uint8_t> y(640 * 480, 90), c(320 * 240, 128);
        ElMotoru m; std::vector<float> g(224 * 224 * 3), kutu(2016 * 18), puan(2016, -9);
        V3 el[21], yer{.10f, -.05f, -.45f};
        for (int i = 0; i < 21; i++) { V3 k = EL_KEMIK[i] - EL_KEMIK[9]; el[i] = {k.z, -k.y, k.x}; }     // parmaklar yukari
        auto pik = [&](V3 p, float &x, float &q) { x = W / 2 + p.x / -p.z * F; q = H / 2 - p.y / -p.z * F; };
        float bx, by, ox, oy, mx, my; pik(yer, mx, my); pik(yer + el[0], bx, by); pik(yer + el[9], ox, oy);
        int capa = 24 * 24 * 2 + (int(my / 640 * 12 + 80.f / 640 * 12) * 12 + int(mx / 640 * 12)) * 6; puan[capa] = 5;
        float cx = (int(mx / 640 * 12) + .5f) / 12, cy = (int(my / 640 * 12 + 1.5f) + .5f) / 12; float *k = &kutu[capa * 18];
        auto ko = [&](int i, float x, float q) { k[i] = (x / 640 - cx) * 192; k[i + 1] = ((q + 80) / 640 - cy) * 192; };
        ko(0, mx, my); k[2] = k[3] = 80.f / 640 * 192; ko(4, bx, by); ko(8, ox, oy);
        int64_t t = 1; V3 son;
        for (int kare = 0; kare < 40; kare++) {
            m.kare({y.data(), c.data(), c.data(), 640, 480, 640, 320, 1, false, F, t += 33000000}); int is;
            while (m.isVar(is, g.data())) {
                if (is == AVUC_BUL) { m.sonuc(kutu.data(), puan.data(), nullptr, nullptr); continue; }
                float bol[4]; m.bolge(bol); float bc = std::cos(bol[3]), bs = std::sin(bol[3]); float e[63], d[63], v = .99f, sg = .9f;      // aci 0: el dik
                for (int i = 0; i < 21; i++) { float x, q; pik(yer + el[i], x, q); { float X = x - bol[0], Y = q - bol[1]; e[i * 3] = (X * bc + Y * bs) / bol[2] * 224 + 112; e[i * 3 + 1] = (-X * bs + Y * bc) / bol[2] * 224 + 112; } e[i * 3 + 2] = 0; d[i * 3] = el[i].x * bc - el[i].y * bs; d[i * 3 + 1] = -el[i].x * bs - el[i].y * bc; d[i * 3 + 2] = -el[i].z; }
                m.sonuc(e, &v, &sg, d);
            }
            if (!m.eller().empty()) son = m.eller()[0].p[9] - el[9];
        }
        DENE(m.eller().size() == 1 && m.eller()[0].sag, "sahte el bulundu ve sag el");
        // Model 15 kare boyunca "bu sol el" derse ve derinligi aynalarsa: el sag kalmali, parmaklar avuca kivrilmali
        bool hepSag = true; float enTers = 1;
        auto kivrim = [&](const El &h) { V3 n = birim(capraz(h.p[5] - h.p[0], h.p[17] - h.p[0])) * (h.sag ? 1.f : -1.f); float k = 0; for (int i : {5, 9, 13, 17}) k += nokta(h.p[i + 3] - h.p[i], n) / 4; return k; };
        for (int kare = 0; kare < 45; kare++) {
            m.kare({y.data(), c.data(), c.data(), 640, 480, 640, 320, 1, false, F, t += 33000000}); int is; bool yanlis = kare >= 15 && kare < 30;
            while (m.isVar(is, g.data())) {
                if (is == AVUC_BUL) { m.sonuc(kutu.data(), puan.data(), nullptr, nullptr); continue; }
                float bol[4]; m.bolge(bol); float bc = std::cos(bol[3]), bs = std::sin(bol[3]); float e[63], d[63], v = .99f, sg = yanlis ? .05f : .95f;
                V3 nn = birim(capraz(el[5] - el[0], el[17] - el[0]));
                for (int i = 0; i < 21; i++) { float x, q; V3 r = el[i]; if (i) r = r + nn * (.012f * ((i - 1) % 4)); pik(yer + el[i], x, q); { float X = x - bol[0], Y = q - bol[1]; e[i * 3] = (X * bc + Y * bs) / bol[2] * 224 + 112; e[i * 3 + 1] = (-X * bs + Y * bc) / bol[2] * 224 + 112; } e[i * 3 + 2] = 0; d[i * 3] = r.x * bc - r.y * bs; d[i * 3 + 1] = -r.x * bs - r.y * bc; d[i * 3 + 2] = yanlis ? r.z : -r.z; }
                m.sonuc(e, &v, &sg, d);
            }
            if (m.eller().empty()) hepSag = false; else { hepSag &= m.eller()[0].sag; if (kare > 12) enTers = std::fmin(enTers, kivrim(m.eller()[0])); }
        }
        DENE(hepSag && enTers > .015f, "avuc/ters karisikliginda el dogru kaldi (en az kivrim %.1f cm)", enTers * 100);
        DENE(boy(son - yer) < .01f, "elin 3B yeri hatasi: %.1f mm", boy(son - yer) * 1000);
    }
    {   // Parmak boyu uzakliktan bagimsiz mi: ayni noktalar yanlis derinlikle (0.6x - 1.6x) verilse de
        float en = 0;
        for (float o : {.6f, 1.f, 1.6f}) for (bool sag : {true, false}) {
            V3 g[21]; ElPoz p;
            for (int i = 0; i < 21; i++) { V3 k = EL_KEMIK[i] * o; g[i] = {sag ? k.x : -k.x, k.y, k.z * 1.4f - .4f}; }
            elKur(g, sag, p);
            for (int k : {1, 5, 9, 13, 17}) for (int i = 0; i < 3; i++) en = std::fmax(en, std::fabs(boy(p.p[k + i + 1] - p.p[k + i]) / boy(EL_KEMIK[k + i + 1] - EL_KEMIK[k + i]) - 1));
        }
        DENE(en < .001f, "parmak boyu her uzaklikta ayni (en cok %%%.2f fark)", en * 100);
    }
    {   // Telefon olcumu: hizli, sinirda, yavas, isinan telefon; karanlik oda; kamerasiz
        using T = TelefonOlcumu;
        // fps: 6DoF kapali/tam/hafif akicilik; ms: kare basina is; saniye boyunca calistir
        auto kos = [](T &o, float sn, float f0, float f1, float f2, float ms, float isik, int aday) {
            float t = 0, kt = 0, st = 0;
            while (t < sn) {
                bool ac = o.istek(); float f = !ac ? f0 : o.hafif() ? f2 : f1, d = 1 / f; t += d; kt += d; st += d;
                while (st > .005f) { st -= .005f; o.sensor(); }
                float ara = std::fmax(o.hafif() ? 1 / 15.f : 1 / 30.f, ms / 1000);
                while (kt > ara) { kt -= ara; if (ac) { o.kareGeldi(true); o.konum(ms, false, isik, aday); } }
                o.cizim(d);
                if (o.hal() == T::UYUM) o.uyumBitti(true);
                if (o.hal() == T::OLMADI) return;
            }
        };
        auto yeni = [] { T o; o.kameraVar(true); o.basla(); return o; };
        T a = yeni(); kos(a, 12, 60, 59, 60, 6, 90, 60); DENE(a.hal() == T::ACIK && !a.hafif(), "olcum: hizli telefon tam ayarla acildi");
        T b = yeni(); kos(b, 25, 60, 45, 58, 20, 90, 60); DENE(b.hal() == T::ACIK && b.hafif(), "olcum: sinirdaki telefon hafif ayarla acildi");
        T c = yeni(); kos(c, 30, 60, 35, 44, 60, 90, 60); DENE(c.hal() == T::OLMADI && c.sebep() == T::YAVAS, "olcum: yavas telefona olmaz dedi");
        T d = yeni(); kos(d, 40, 60, 60, 60, 6, 5, 60); DENE(d.hal() == T::OLMADI && d.sebep() == T::KARANLIK, "olcum: karanlik odada telefonu suclamadi");
        T e = yeni(); e.kameraVar(false); kos(e, 10, 60, 60, 60, 6, 90, 60); DENE(e.hal() == T::OLMADI && e.sebep() == T::KAMERA, "olcum: kamera yoksa soyledi");
        T g = yeni(); { for (int i = 0; i < 60 * 12; i++) { for (int j = 0; j < 4; j++) g.sensor(); if (g.hal() == T::UYUM) g.uyumBitti(true); if (g.istek() && i % 2) g.kareGeldi(false); g.cizim(1 / 60.f); } DENE(g.hal() == T::OLC, "olcum: motor beklerken telefon suclanmadi"); }
        T l = yeni(); { for (int i = 0; i < 60 * 45; i++) { for (int j = 0; j < 4; j++) l.sensor(); if (l.hal() == T::UYUM) l.uyumBitti(true); if (l.istek() && i % 4 == 0) { l.kareGeldi(true); l.konum(6, false, 30, 60); } l.cizim(1 / 60.f); } DENE(l.hal() == T::ACIK, "olcum: los isikta kamera 15 kare verse de telefon suclanmadi"); }
        kos(a, 35, 60, 40, 58, 6, 90, 60); DENE(a.hal() == T::ACIK && a.hafif(), "olcum: isininca once hafife indi");
        kos(a, 45, 60, 40, 35, 6, 90, 60); DENE(a.hal() == T::OLMADI && a.sebep() == T::ISINDI, "olcum: hafif de yetmeyince haber verdi");
    }
    {   // Kisiye ozel kural: bu kiside parmaklar degerken bile olculen aralik buyuk; hazir kural kacirir
        std::mt19937 r(3); std::normal_distribution<float> n(0, 1); std::vector<ElOrnek> a, b, c, d;
        for (int i = 0; i < 400; i++) { bool p = i / 20 % 2; ElOlcu o; o.v[0] = (p ? .22f : .62f) + .07f * n(r); o.v[1] = (p ? .52f : .95f) + .10f * n(r); o.v[2] = .3f + .15f * n(r); o.v[3] = (p ? .5f : .8f) + .15f * n(r); o.v[4] = .7f + .1f * n(r); o.v[5] = .8f + .1f * n(r); (i / 40 % 2 ? b : a).push_back({o, p}); }
        ElOgrenme s = elKuralOgren(a, b); ElKural g; bool ok = g.oku(s.kural.yaz().c_str()) && std::fabs(dengeliDogruluk(g, b) - s.yeni) < .02f;
        DENE(s.kabul && s.yeni > .95f && s.hazir < .7f && ok, "kisisel el kurali: hazir %%%.0f, ogrenilen %%%.0f", s.hazir * 100, s.yeni * 100);
        for (int i = 0; i < 400; i++) { ElOlcu o; for (float &v : o.v) v = .5f + .2f * n(r); (i % 2 ? d : c).push_back({o, i / 20 % 2 == 1}); }
        DENE(!elKuralOgren(c, d).kabul, "anlamsiz olcumden kural cikarmadi");
    }
    printf(hata ? "\n%d HATA\n" : "\nHepsi tamam\n", hata);
    return hata != 0;
}
