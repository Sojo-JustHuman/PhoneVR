// Telefonun bağlantı sınıfı gerçek soketle: bulma, bağlanma, kareler, yetişemeyen çözücü, fare.
#include "../baglanti/soket.h"
#include "../cekirdek/bilgisayar.h"
#include <atomic>
#include <cstdio>
using namespace ag;
int main() {
    Kimlik kp = kimlikUret(), kt = kimlikUret(); std::atomic<bool> dur{false}; std::atomic<int> dugme{0}, yollanan{0}; int hata = 0;
    std::thread p([&] {
        Soket s; if (!s.ac(47822)) return; Adres tel; Verici v(kp, [&](const uint8_t *b, size_t n) { s.yolla(b, n, tel); }); uint8_t b[2048]; uint64_t sd = 0, sk = 0; Bayt duy = duyuru(kp, "DENEME");
        while (!dur) { s.bekle(1); uint64_t us = simdiUs(); Adres k; int n; while ((n = s.al(b, sizeof b, k)) > 0) { if (selamMi(b, size_t(n))) tel = k; v.paket(b, size_t(n), us); } v.tik(us); if (v.durum() == Verici::ONAY) v.izin(true); v.boyut(1920, 1080);
            if (v.durum() == Verici::BOS && us - sd > 200000) { sd = us; s.yolla(duy.data(), duy.size(), {htonl(INADDR_LOOPBACK), htons(47821)}); }
            if (v.durum() == Verici::BAGLI && us - sk > 16000 && v.kareIste(us)) { sk = us; bool a = v.anahtarIste(); Bayt f(a ? 60000 : 20000, uint8_t(yollanan)); v.kare(f.data(), f.size(), a, us, us); yollanan++; } dugme = v.girdi().dugme; }
    });
    Bilgisayar t; t.kapi = 47821; t.ac(kt, "Telefon"); auto bekle = [&](auto f, int ms) { for (int i = 0; i < ms / 10; i++) { if (f()) return true; std::this_thread::sleep_for(std::chrono::milliseconds(10)); } return false; };
    auto dene = [&](bool o, const char *a) { printf("%s  %s\n", o ? "tamam" : "HATA ", a); hata += !o; };
    dene(bekle([&] { return !t.liste().empty(); }, 3000) && t.liste()[0].ad == "DENEME", "bilgisayar agda bulundu"); t.baglan(t.liste()[0]);
    dene(bekle([&] { return t.bilgi().durum == Alici::BAGLI; }, 3000), "baglandi"); Alici::Kare f; int n = 0; bool ilk = false; for (int i = 0; i < 60; i++) if (t.kareAl(f, 100)) { if (!n) ilk = f.anahtar; n++; }
    dene(n > 50 && ilk && t.bilgi().en == 1920, "kareler sirayla geliyor, ilki tam kare"); Girdi g; g.var = true; g.dugme = 1; t.girdi(g); dene(bekle([&] { return dugme == 1; }, 500), "tiklama ulasti");
    std::this_thread::sleep_for(std::chrono::milliseconds(700)); bool an = false; for (int i = 0; i < 40 && !an; i++) if (t.kareAl(f, 100)) { an = f.anahtar; break; } dene(an, "cozucu takilinca birikmedi, tam kareyle tazelendi");
    t.kapat(); dene(bekle([&] { return dugme == 0; }, 500), "kapatinca dugme birakildi"); dur = true; p.join(); printf(hata ? "%d HATA\n" : "Hepsi tamam\n", hata); return hata;
}
