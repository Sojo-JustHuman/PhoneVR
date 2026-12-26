// Bağlantıyı taklit ağlarda sınar: yavaş, kayıplı, dalgalı ve arada donan kablosuz ağ. Gecikme birikiyor mu?
#include "../baglanti/protokol.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
using namespace ag;
struct Hat {                                    // sonsuz sıralı (gecikme biriktiren) kablosuz ağ
    double mbit; double gecikme, dalga, kayip; std::mt19937 r{5}; double bos = 0; uint64_t donBas = 0, donSon = 0; struct P { uint64_t us; Bayt b; }; std::deque<P> s; int uyku = 0; double sonPaket = 0, sonV = 0;
    void at(const uint8_t *p, size_t n, uint64_t us) {
        double t = std::max(double(us), bos); if (t >= double(donBas) && t < double(donSon)) t = double(donSon);
        bos = t + double(n + 60) * 8 / mbit; std::uniform_real_distribution<double> u(0, 1);
        if (u(r) < kayip) return;
        double v = bos + gecikme * 1000 + (uyku ? std::pow(u(r), 6) : u(r)) * dalga * 1000;
        if (uyku && double(us) - sonPaket > 25000) v = std::max(v, std::ceil(v / (uyku * 1000.)) * uyku * 1000.);   // uzun süre paket gelmezse telefonun kartı uyur, bir sonraki uyanışa kadar bekletir
        if (uyku) { v = std::max(v, sonV); sonV = v; }            // kablosuz ağ sırayı bozmaz, yalnızca geciktirir
        sonPaket = double(us); s.push_back({uint64_t(v), Bayt(p, p + n)});
    }
    template <class F> void al(uint64_t us, F f) { for (size_t i = 0; i < s.size();) if (s[i].us <= us) { Bayt b = std::move(s[i].b); s.erase(s.begin() + long(i)); f(b.data(), b.size()); } else if (++i > 200) break; }
};
struct Sonuc { double ort, p95, enk, mbit, hiz, rtt, k, ky; int kare; bool dogru; };
static Sonuc kos(double mbit, double gec, double dalga, double kayip, bool don, double sure, double mbitSonra = 0, int uyku = 0, bool durgun = false) {
    Kimlik kp = kimlikUret(), kt = kimlikUret(); uint64_t us = 1000000; Hat ileri{mbit, gec, dalga, kayip}, geri{50, gec, dalga, kayip};
    ileri.uyku = uyku; if (don) { ileri.donBas = 6000000; ileri.donSon = 6350000; }
    Verici v(kp, [&](const uint8_t *p, size_t n) { ileri.at(p, n, us); }); Alici a(kt, "Deneme", [&](const uint8_t *p, size_t n) { geri.at(p, n, us); });
    std::vector<double> g; std::map<uint32_t, std::pair<uint64_t, Bayt>> giden; uint32_t no = 0; bool dogru = true; size_t bayt = 0; std::mt19937 r(9);
    a.kareGeldi = [&](Alici::Kare &&k) { auto i = giden.find(k.no); if (i == giden.end() || i->second.second != k.v) { dogru = false; return; } if (us > 4000000) g.push_back(double(us - i->second.first) / 1000); bayt += k.v.size(); };
    a.baglan(kp.acik, us); uint64_t sonraki = 0; bool kod = false;
    for (; us < uint64_t((sure + 1) * 1e6); us += 500) {
        if (mbitSonra > 0 && us > uint64_t(sure * .5e6)) ileri.mbit = mbitSonra;
        ileri.al(us, [&](const uint8_t *p, size_t n) { a.paket(p, n, us); }); geri.al(us, [&](const uint8_t *p, size_t n) { v.paket(p, n, us); });
        v.tik(us); a.tik(us);
        if (v.durum() == Verici::ONAY) { if (a.kod() != v.kod() || v.kod().size() != 4) dogru = false; kod = true; v.izin(true); }
        if (v.durum() == Verici::BAGLI && us >= sonraki) {
            sonraki = us + (durgun && us < uint64_t(sure * .6e6) ? 300000 : 16666); if (!v.kareIste(us)) continue;
            bool an = v.anahtarIste(); size_t n = size_t(v.hiz() / 8. / 60 * (an ? 5 : .7 + .6 * double(r() % 1000) / 1000)) + 100;
            Bayt k(n); for (size_t i = 0; i < n; i += 97) k[i] = uint8_t(r()); giden[++no] = {us, k}; if (giden.size() > 400) giden.erase(giden.begin()); v.kare(k.data(), n, an, us, us);
        }
    }
    Sonuc s{}; s.kare = int(double(g.size()) / (sure - 3)); s.dogru = dogru && kod && a.durum() == Alici::BAGLI; if (g.empty()) return s;
    std::sort(g.begin(), g.end()); for (double x : g) s.ort += x; s.ort /= double(g.size()); s.p95 = g[g.size() * 95 / 100]; s.enk = g.back(); s.mbit = double(bayt) * 8e-6 / sure; s.hiz = v.hiz() * 1e-6; s.rtt = v.gecikmeMs(); s.k = v.kuyrukMs(); s.ky = v.kayip(); return s;
}
int main() {
    int hata = 0;
    struct { const char *ad; double m, g, d, k; bool don; double sonra; double s95, sEn; int kare; } T[] = {
        {"iyi ev agi", 150, 2, 2, 0, false, 0, 30, 90, 55}, {"kayipli %2", 80, 3, 4, .02, false, 0, 60, 200, 45}, {"kayipli %8", 60, 4, 6, .08, false, 0, 130, 400, 20},
        {"yavas 8 Mbit", 8, 3, 3, .002, false, 0, 90, 450, 40}, {"birden yavaslayan 60 -> 6", 60, 3, 3, .002, false, 6, 110, 900, 35}, {"0,35 sn donan ag", 80, 3, 3, .005, true, 0, 60, 500, 45}};
    for (auto &t : T) {
        Sonuc s = kos(t.m, t.g, t.d, t.k, t.don, 14, t.sonra); bool ol = s.dogru && s.p95 < t.s95 && s.enk < t.sEn && s.kare >= t.kare; hata += !ol;
        printf("%s  %-28s gecikme ort %.0f, %%95 %.0f, en cok %.0f ms, %d kare/sn, %.1f Mbit%s\n", ol ? "tamam" : "HATA ", t.ad, s.ort, s.p95, s.enk, s.kare, s.mbit, s.dogru ? "" : "  BOZUK VERI/ESLESME");
    }
    {   // Senin evindeki durum: dalgali ag, uyuyan kart, masaustu cogu zaman duruyor. Hiz en dusukte takili kalmamali
        Sonuc s = kos(60, 4, 45, .003, false, 16, 0, 100, true); bool ol = s.dogru && s.hiz > 8 && s.p95 < 130 && s.rtt < 90; hata += !ol;
        printf("%s  %-28s gecikme ort %.0f, %%95 %.0f, en cok %.0f ms, hiz %.1f Mbit, gidis donus %.0f ms\n", ol ? "tamam" : "HATA ", "dalgali + uyuyan kart", s.ort, s.p95, s.enk, s.hiz, s.rtt); if (getenv("AYR")) printf("   son: kuyruk %.0f kayip %.3f\n", s.k, s.ky);
    }
    // Guvenlik: bozuk, tekrar ve yabanci paketler
    Kimlik kp = kimlikUret(), kt = kimlikUret(); std::vector<Bayt> tv, vt; Verici v(kp, [&](const uint8_t *p, size_t n) { vt.push_back({p, p + n}); }); Alici a(kt, "T", [&](const uint8_t *p, size_t n) { tv.push_back({p, p + n}); });
    uint64_t us = 1000000; a.baglan(kp.acik, us); auto tasi = [&] { for (int i = 0; i < 8; i++) { us += 260000; a.tik(us); auto x = tv; tv.clear(); for (auto &b : x) v.paket(b.data(), b.size(), us); v.tik(us); auto y = vt; vt.clear(); for (auto &b : y) a.paket(b.data(), b.size(), us); } };
    tasi(); auto dene = [&](bool o, const char *ad) { printf("%s  %s\n", o ? "tamam" : "HATA ", ad); hata += !o; };
    dene(v.durum() == Verici::ONAY && a.durum() == Alici::ONAY && v.kod() == a.kod(), "eslesme: iki ekranda ayni kod, izin bekliyor");
    { Bayt k(500, 7); v.kare(k.data(), k.size(), true, us, us); v.tik(us); bool video = false; a.kareGeldi = [&](Alici::Kare &&) { video = true; }; tasi(); dene(!video && a.durum() == Alici::ONAY, "izin verilmeden goruntu gitmiyor"); }
    v.izin(true); tasi(); dene(a.durum() == Alici::BAGLI && v.durum() == Verici::BAGLI, "izinden sonra bagli");
    Girdi g; g.x = 1234; g.dugme = 1; g.var = true; a.girdi(g); us += 40000; tv.clear(); a.tik(us); Bayt p = tv.empty() ? Bayt(40) : tv[0], b = p; b[b.size() - 3] ^= 1; v.paket(b.data(), b.size(), us); bool boz = v.girdi().dugme == 0; v.paket(p.data(), p.size(), us); bool ol = v.girdi().dugme == 1 && v.girdi().x == 1234;
    dene(boz && ol, "degistirilmis paket reddedildi, dogrusu alindi");
    g.dugme = 0; a.girdi(g); us += 40000; tv.clear(); a.tik(us); for (auto &q : tv) v.paket(q.data(), q.size(), us); v.paket(p.data(), p.size(), us); dene(v.girdi().dugme == 0, "tekrar yollanan eski tiklama islenmedi");
    { Bayt s; Alici y(kimlikUret(), "Yabanci", [&](const uint8_t *q, size_t n) { s.assign(q, q + n); }); y.baglan(kp.acik, us); y.tik(us); v.paket(s.data(), s.size(), us); dene(v.durum() == Verici::BAGLI && v.telefonAdi() == "T", "bagliyken yabanci telefon araya giremedi"); }
    v.izin(true); a.kapat(); for (auto &q : tv) v.paket(q.data(), q.size(), us); dene(v.durum() == Verici::BOS, "kapatinca bilgisayar da birakti");
    printf(hata ? "\n%d HATA\n" : "\nHepsi tamam\n", hata); return hata;
}
