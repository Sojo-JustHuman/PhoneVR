// Çekirdeğin ekransız denenebilen kısımları. Derlemede her seferinde çalışır.
#include "../cekirdek/gozluk.h"
#include "../cekirdek/kafa.h"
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
    printf(hata ? "\n%d HATA\n" : "\nHepsi tamam\n", hata);
    return hata != 0;
}
