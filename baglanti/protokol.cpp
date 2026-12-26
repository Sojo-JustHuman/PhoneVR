#include "protokol.h"
#include "../ucuncu/monocypher/monocypher.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#ifdef _WIN32
#include <windows.h>
#include <bcrypt.h>
#else
#include <cstdio>
#endif

namespace ag {
namespace {
enum : uint8_t { DUYURU = 1, SELAM, KARSILIK, ACIKLA, ARAMA, SIFRELI = 16 };
enum : uint8_t { VIDEO = 1, DURUM, GERI, ISTE, TAMKARE, HOSCA, POZ };
const uint8_t IMZA[4] = {'A', 'V', 'U', 'C'};
struct Yaz {
    Bayt b;
    template <class T> Yaz &operator()(T v) { for (size_t i = 0; i < sizeof(T); i++) b.push_back(uint8_t(uint64_t(v) >> (8 * i))); return *this; }
    Yaz &ham(const uint8_t *p, size_t n) { b.insert(b.end(), p, p + n); return *this; }
    Yaz &kesir(const float *f, int n) { for (int i = 0; i < n; i++) { uint32_t v; memcpy(&v, f + i, 4); (*this)(v); } return *this; }
    Yaz &metin(const std::string &s) { size_t n = std::min<size_t>(s.size(), 60); (*this)(uint8_t(n)); return ham(reinterpret_cast<const uint8_t *>(s.data()), n); }
};
struct Oku {
    const uint8_t *p; size_t n; bool ol = true;
    template <class T> T al() { if (n < sizeof(T)) { ol = false; return T(0); } uint64_t v = 0; for (size_t i = 0; i < sizeof(T); i++) v |= uint64_t(p[i]) << (8 * i); p += sizeof(T); n -= sizeof(T); return T(v); }
    bool ham(uint8_t *o, size_t k) { if (n < k) return ol = false; memcpy(o, p, k); p += k; n -= k; return true; }
    void kesir(float *f, int k) { for (int i = 0; i < k; i++) { uint32_t v = al<uint32_t>(); memcpy(f + i, &v, 4); if (!std::isfinite(f[i]) || std::fabs(f[i]) > 1000) { f[i] = 0; ol = false; } } }
    std::string metin() { size_t k = al<uint8_t>(); if (n < k) { ol = false; return {}; } std::string s(reinterpret_cast<const char *>(p), k); p += k; n -= k; for (char &c : s) if (uint8_t(c) < 32) c = ' '; return s; }
};
Yaz basla(uint8_t tur) { Yaz y; y.ham(IMZA, 4)(tur)(uint8_t(SURUM)); return y; }
bool basi(Oku &o, uint8_t &tur) { uint8_t i[4]; if (!o.ham(i, 4) || memcmp(i, IMZA, 4)) return false; tur = o.al<uint8_t>(); return o.al<uint8_t>() == SURUM && o.ol; }
void ozet(uint8_t *o, size_t n, std::initializer_list<std::pair<const uint8_t *, size_t>> l) {
    crypto_blake2b_ctx c; crypto_blake2b_init(&c, n); for (auto &x : l) crypto_blake2b_update(&c, x.first, x.second); crypto_blake2b_final(&c, o);
}
// Üç ortak sır: geçici-geçici (geçmişi korur), kalıcı-geçici ve geçici-kalıcı (iki tarafın da kim olduğunu kanıtlar)
void anahtarlar(const uint8_t *s1, const uint8_t *s2, const uint8_t *s3, const uint8_t *tel, const uint8_t *telG, const uint8_t *pc, const uint8_t *pcG, uint8_t t2p[32], uint8_t p2t[32], uint32_t &oturum, std::string &kod) {
    uint8_t o[64]; const uint8_t ad[] = "avuc-oturum-1";
    ozet(o, 64, {{ad, sizeof ad}, {s1, 32}, {s2, 32}, {s3, 32}, {tel, 32}, {telG, 32}, {pc, 32}, {pcG, 32}});
    memcpy(t2p, o, 32); memcpy(p2t, o + 32, 32); crypto_wipe(o, 64);
    uint8_t h[8]; const uint8_t ad2[] = "avuc-kod-1"; ozet(h, 8, {{ad2, sizeof ad2}, {tel, 32}, {telG, 32}, {pc, 32}, {pcG, 32}});
    oturum = uint32_t(h[0]) | uint32_t(h[1]) << 8 | uint32_t(h[2]) << 16 | uint32_t(h[3]) << 24;
    uint32_t v = (uint32_t(h[4]) | uint32_t(h[5]) << 8 | uint32_t(h[6]) << 16 | uint32_t(h[7]) << 24) % 10000; kod = std::to_string(10000 + v).substr(1);
}
}

void rastgele(uint8_t *p, size_t n) {
#ifdef _WIN32
    if (BCryptGenRandom(nullptr, p, ULONG(n), BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0) abort();
#else
    FILE *f = fopen("/dev/urandom", "rb"); if (!f || fread(p, 1, n, f) != n) abort();
    fclose(f);
#endif
}
Kimlik kimlikUret() { Kimlik k; rastgele(k.gizli, 32); crypto_x25519_public_key(k.acik, k.gizli); return k; }
std::string onaltilik(const uint8_t *p, size_t n) { std::string s; for (size_t i = 0; i < n; i++) { s += "0123456789abcdef"[p[i] >> 4]; s += "0123456789abcdef"[p[i] & 15]; } return s; }
bool onaltiliktan(const std::string &s, uint8_t *p, size_t n) {
    if (s.size() != n * 2) return false;
    auto d = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; };
    for (size_t i = 0; i < n; i++) { int a = d(s[i * 2]), b = d(s[i * 2 + 1]); if (a < 0 || b < 0) return false; p[i] = uint8_t(a << 4 | b); }
    return true;
}

Bayt Kanal::kapat(const Bayt &m) {
    Yaz y; y.ham(IMZA, 4)(uint8_t(SIFRELI))(oturum)(++sayac); size_t b = y.b.size(); y.b.resize(b + 16 + m.size());
    uint8_t n[24] = {}; memcpy(n, y.b.data() + 9, 8);
    crypto_aead_lock(y.b.data() + b + 16, y.b.data() + b, giden, n, y.b.data(), b, m.data(), m.size());
    return std::move(y.b);
}
bool Kanal::ac(const uint8_t *p, size_t n, Bayt &m) {
    if (!acik || n < 33) return false;
    Oku o{p + 5, n - 5}; if (o.al<uint32_t>() != oturum) return false;
    uint64_t s = o.al<uint64_t>(); if (!s || s + 4000 < enSon) return false;
    if (s <= enSon && (gorulen[(s / 64) % 64] >> (s % 64) & 1)) return false;       // tekrar yollanmış paket
    uint8_t nn[24] = {}; memcpy(nn, p + 9, 8); m.resize(n - 33);
    if (crypto_aead_unlock(m.data(), p + 17, gelen, nn, p, 17, p + 33, n - 33)) return false;
    if (s > enSon) { uint64_t a = enSon / 64 + 1, b = s / 64; if (b >= a) for (uint64_t i = std::max(a, b >= 63 ? b - 63 : 0); i <= b; i++) gorulen[i % 64] = 0; enSon = s; }
    gorulen[(s / 64) % 64] |= uint64_t(1) << (s % 64);
    return true;
}

Bayt duyuru(const Kimlik &k, const std::string &ad) { return basla(DUYURU).ham(k.acik, 32).metin(ad).b; }
bool duyuruOku(const uint8_t *p, size_t n, Duyuru &d) { Oku o{p, n}; uint8_t t; if (!basi(o, t) || t != DUYURU || !o.ham(d.acik, 32)) return false; d.ad = o.metin(); return o.ol; }
Bayt arama() { return basla(ARAMA).b; }
bool aramaMi(const uint8_t *p, size_t n) { Oku o{p, n}; uint8_t t; return basi(o, t) && t == ARAMA; }
bool selamMi(const uint8_t *p, size_t n) { Oku o{p, n}; uint8_t t; return basi(o, t) && t == SELAM; }

// ============================================================ Verici
Verici::Verici(const Kimlik &k, Yolla y) : kim_(k), yolla_(std::move(y)) {}
void Verici::sifreli(const Bayt &m) { Bayt b = k_.kapat(m); yolla_(b.data(), b.size()); }
void Verici::bitir() { durum_ = BOS; k_ = Kanal(); sira_.clear(); eski_.clear(); gir_ = {}; poz_ = {}; anahtar_ = true; }
void Verici::kapat() { if (k_.acik) sifreli(Yaz()(uint8_t(HOSCA)).b); bitir(); }
void Verici::izin(bool e) {
    if (durum_ != ONAY) return;
    if (e) { durum_ = BAGLI; hiz_ = std::min(12e6, ust_); kareNo_ = onay_ = 0; anahtar_ = true; sonDurum_ = 0; sonGeri_ = us_; }
    else { for (int i = 0; i < 3; i++) sifreli(Yaz()(uint8_t(DURUM))(uint8_t(2)).b); bitir(); }
}
void Verici::paket(const uint8_t *p, size_t n, uint64_t us) {
    us_ = us;
    if (n >= 5 && !memcmp(p, IMZA, 4) && p[4] == SIFRELI) {
        Bayt m; if (!k_.ac(p, n, m) || m.empty()) return;
        sonPaket_ = us; Oku o{m.data(), m.size()}; uint8_t t = o.al<uint8_t>();
        if (t == HOSCA) { bitir(); return; }
        if (durum_ != BAGLI) return;
        if (t == GERI) {
            uint32_t kare = o.al<uint32_t>(), yanki = o.al<uint32_t>(); uint16_t bekleme = o.al<uint16_t>(), kuy = o.al<uint16_t>(), kay = o.al<uint16_t>();
            Girdi g; g.x = o.al<uint16_t>(); g.y = o.al<uint16_t>(); g.dugme = o.al<uint8_t>(); g.var = o.al<uint8_t>() != 0; g.teker = o.al<int16_t>();
            uint32_t ag = o.al<uint32_t>(); if (!o.ol) return;
            ag_ = ag;
            gir_ = g; sonGeri_ = us; if (int32_t(kare - onay_) > 0) onay_ = kare;
            if (yanki) { float r = float(uint32_t(us) - yanki) / 1000 - float(bekleme) / 10; if (r >= 0 && r < 2000) rtt_ += (r - rtt_) * (rtt_ == 0 ? 1.f : .1f); }
            kuyruk_ += (float(kuy) / 10 - kuyruk_) * .5f; kayip_ += (float(kay) / 1000 - kayip_) * .2f;
            // Hız: sıra oluşuyorsa hemen indir, yol açıksa yavaşça çıkar
            if ((kuyruk_ > 12 || kayip_ > .08f) && us - sonDus_ > 150000) { hiz_ = std::max(alt_, hiz_ * (kuyruk_ > 40 ? .6 : .82)); sonDus_ = sonHiz_ = us; }
            else if ((giden_ > hiz_ * .5 || hiz_ < 10e6) && kuyruk_ < 8 && kayip_ < .03f && us - sonDus_ > 1500000 && us - sonHiz_ > 250000) { hiz_ = std::min(ust_, hiz_ * (hiz_ < 10e6 ? 1.12 : 1.04)); sonHiz_ = us; }
        } else if (t == ISTE) {
            uint32_t kare = o.al<uint32_t>(); int k = o.al<uint8_t>();
            for (const Giden &g : eski_) if (g.no == kare && us - g.us < 200000) for (int i = 0; i < k; i++) { uint16_t s = o.al<uint16_t>(); if (o.ol && s < g.p.size()) { Bayt y = g.p[s]; uint32_t z = uint32_t(us); memcpy(&y[10], &z, 4); y[9] |= 2; sifreli(y); } }
        } else if (t == POZ) {
            Poz p; p.no = o.al<uint32_t>(); p.yasMs = o.al<uint16_t>(); o.kesir(p.bas, 7); o.kesir(&p.fov[0][0], 8);
            for (PozEl &e : p.el) { e.var = o.al<uint8_t>() != 0; o.kesir(e.tutus, 7); o.kesir(e.isaret, 7); e.tetik = float(o.al<uint8_t>()) / 255; e.kavra = float(o.al<uint8_t>()) / 255; }
            if (o.ol && (int32_t(p.no - poz_.no) > 0 || !poz_.no)) poz_ = p;
        } else if (t == TAMKARE) { if (us - sonAnahtar_ > 120000) { anahtar_ = true; sonAnahtar_ = us; } }
        return;
    }
    Oku o{p, n}; uint8_t t; if (!basi(o, t)) return;
    if (t == SELAM) {
        uint8_t tel[32], ta[32]; if (!o.ham(tel, 32) || !o.ham(ta, 32)) return;
        std::string ad = o.metin(); if (!o.ol) return;
        if (durum_ == BAGLI && us - sonPaket_ < 3000000 && memcmp(tel, tel_, 32)) return;     // başkası kullanıyor
        if (durum_ == TANISMA && !memcmp(ta, taahhut_, 32)) { yolla_(basla(KARSILIK).ham(taahhut_, 8).ham(kim_.acik, 32).ham(gec_.acik, 32).b.data(), 6 + 72); return; }
        if (durum_ != BOS && !memcmp(ta, taahhut_, 32)) return;
        if (durum_ == ONAY && us - sonPaket_ < 3000000 && memcmp(tel, tel_, 32)) return;
        bitir(); memcpy(tel_, tel, 32); memcpy(taahhut_, ta, 32); ad_ = ad; gec_ = kimlikUret(); durum_ = TANISMA; sonPaket_ = us;
        Bayt b = basla(KARSILIK).ham(taahhut_, 8).ham(kim_.acik, 32).ham(gec_.acik, 32).b; yolla_(b.data(), b.size());
    } else if (t == ACIKLA && durum_ == TANISMA) {
        uint8_t telG[32], h[32], s1[32], s2[32], s3[32]; if (!o.ham(telG, 32)) return;
        ozet(h, 32, {{telG, 32}, {tel_, 32}}); if (crypto_verify32(h, taahhut_)) return;      // telefon anahtarını sonradan değiştiremez
        crypto_x25519(s1, gec_.gizli, telG); crypto_x25519(s2, gec_.gizli, tel_); crypto_x25519(s3, kim_.gizli, telG);
        k_ = Kanal(); anahtarlar(s1, s2, s3, tel_, telG, kim_.acik, gec_.acik, k_.gelen, k_.giden, k_.oturum, kod_); k_.acik = true;
        crypto_wipe(s1, 32); crypto_wipe(s2, 32); crypto_wipe(s3, 32); crypto_wipe(gec_.gizli, 32);
        durum_ = ONAY; sonPaket_ = us; sonDurum_ = 0;
    }
}
bool Verici::kareIste(uint64_t us) {
    if (durum_ != BAGLI || us - sonGeri_ > 700000) return false;
    if (!sira_.empty() && sira_.size() * PARCA * 8 > hiz_ * .035) return false;               // önceki kareler hâlâ çıkıyor
    if (kuyruk_ > 45) return kareNo_ - onay_ < 2;
    return kareNo_ - onay_ < 8 || (!eski_.empty() && us - eski_.back().us > 250000);
}
bool Verici::anahtarIste() { bool a = anahtar_; anahtar_ = false; return a; }
void Verici::kare(const uint8_t *v, size_t n, bool anahtar, uint64_t yak, uint64_t us, const KareOn *on) {
    if (durum_ != BAGLI || !n) return;
    Bayt ek; if (on) { Yaz y; y(on->pozNo).kesir(on->q, 4).kesir(&on->fov[0][0], 8); ek = std::move(y.b); ek.insert(ek.end(), v, v + n); v = ek.data(); n = ek.size(); }
    gidBayt_ += n; if (us - gidUs_ > 500000) { giden_ = double(gidBayt_) * 8e6 / double(us - gidUs_); gidBayt_ = 0; gidUs_ = us; }   // boş yolun hızı bilinemez: kullanılmayan hız artırılmaz
    if (anahtar) { sira_.clear(); sonAnahtar_ = us; }
    Giden g; g.no = ++kareNo_; g.us = us; size_t top = (n + PARCA - 1) / PARCA; if (top > 4000) return;
    for (size_t i = 0; i < top; i++) {
        Yaz y; y(uint8_t(VIDEO))(g.no)(uint16_t(i))(uint16_t(top))(uint8_t(uint8_t(anahtar) | (on ? 4 : 0)))(uint32_t(0))(uint32_t(yak))(im_.x)(im_.y)(uint8_t(im_.gorunur));
        y.ham(v + i * PARCA, std::min(PARCA, n - i * PARCA)); sira_.push_back(y.b); g.p.push_back(std::move(y.b));
    }
    eski_.push_back(std::move(g)); while (eski_.size() > 40) eski_.pop_front();
}
void Verici::tik(uint64_t us) {
    us_ = us;
    if (durum_ == BOS) return;
    if (us - sonPaket_ > (durum_ == TANISMA ? 5000000u : 4000000u)) { bitir(); return; }
    if (durum_ == TANISMA) return;
    if (us - sonDurum_ > (durum_ == BAGLI ? 15000u : 250000u) || (imYeni_ && us - sonDurum_ > 8000)) {
        // Bağlıyken hep küçük paketler akar: telefonun kablosuz kartı uyursa her paket 100 ms bekler
        sonDurum_ = us; imYeni_ = false; sifreli(Yaz()(uint8_t(DURUM))(uint8_t(durum_ == BAGLI ? 1 : 0))(uint16_t(en_))(uint16_t(boy_))(im_.x)(im_.y)(uint8_t(im_.gorunur))(uint32_t(us))(uint16_t(std::min(rtt_ * 10, 65000.f)))(uint8_t(oyun_)).b);
    }
    // Paketleri zamana yay: bir anda boşaltılan yüzlerce paketi kablosuz ağ düşürür
    double dt = krediUs_ ? std::min(double(us - krediUs_) * 1e-6, .01) : 0; krediUs_ = us;
    kredi_ = std::min(kredi_ + dt * std::max(hiz_ * 3, 30e6), 16 * PARCA * 8.);
    while (!sira_.empty() && kredi_ > 0) { Bayt &b = sira_.front(); uint32_t z = uint32_t(us); memcpy(&b[10], &z, 4); kredi_ -= double(b.size()) * 8; sifreli(b); sira_.pop_front(); }
}

// ============================================================ Alici
Alici::Alici(const Kimlik &k, const std::string &ad, Yolla y) : kim_(k), ad_(ad), yolla_(std::move(y)) {}
void Alici::sifreli(const Bayt &m) { Bayt b = k_.kapat(m); yolla_(b.data(), b.size()); }
void Alici::baglan(const uint8_t *pc, uint64_t us) {
    kapat(); memcpy(pc_, pc, 32); gec_ = kimlikUret(); durum_ = TANISMA; basla_ = us; sonSelam_ = 0; acikladi_ = false; sonPaket_ = us; kod_.clear();
    for (float &x : dilim_) x = 0;
    kare_.clear(); son_ = 0; anahtarBekle_ = true; baz_[0] = baz_[1] = INT64_MAX; kuyruk_ = kuyrukGos_ = 0; yanki_ = 0; en_ = boy_ = 0; oyun_ = false; im_ = {}; gelenSay_ = eksikSay_ = 0;
}
void Alici::kapat() { if (k_.acik) for (int i = 0; i < 2; i++) sifreli(Yaz()(uint8_t(HOSCA)).b); k_ = Kanal(); durum_ = BOS; kare_.clear(); }
void Alici::paket(const uint8_t *p, size_t n, uint64_t us) {
    if (n >= 5 && !memcmp(p, IMZA, 4) && p[4] == SIFRELI) {
        Bayt m; if (!k_.ac(p, n, m) || m.empty()) return;
        sonPaket_ = us; Oku o{m.data(), m.size()}; uint8_t t = o.al<uint8_t>();
        if (t == VIDEO) { if (durum_ == ONAY) durum_ = BAGLI; if (durum_ == BAGLI) video(m.data() + 1, m.size() - 1, us); }
        else if (t == DURUM) {
            uint8_t d = o.al<uint8_t>(); if (d == 2) { durum_ = REDDEDILDI; k_ = Kanal(); return; }
            if (d == 1 && durum_ != BAGLI) durum_ = BAGLI;
            int e = o.al<uint16_t>(), b = o.al<uint16_t>(); Imlec i; i.x = o.al<uint16_t>(); i.y = o.al<uint16_t>(); i.gorunur = o.al<uint8_t>() != 0; if (o.ol) { en_ = e; boy_ = b; im_ = i; uint32_t g = o.al<uint32_t>(); uint16_t r = o.al<uint16_t>(); if (o.ol) { olc(g, us); yanki_ = g; yankiUs_ = us; rtt_ = float(r) / 10; oyun_ = o.al<uint8_t>() != 0; } }
        } else if (t == HOSCA) { durum_ = KOPTU; k_ = Kanal(); }
        return;
    }
    Oku o{p, n}; uint8_t t; if (durum_ != TANISMA || acikladi_ || !basi(o, t) || t != KARSILIK) return;
    uint8_t h[32], y8[8], pc[32]; ozet(h, 32, {{gec_.acik, 32}, {kim_.acik, 32}});
    if (!o.ham(y8, 8) || memcmp(y8, h, 8) || !o.ham(pc, 32) || memcmp(pc, pc_, 32) || !o.ham(pcGec_, 32)) return;
    uint8_t s1[32], s2[32], s3[32]; crypto_x25519(s1, gec_.gizli, pcGec_); crypto_x25519(s2, kim_.gizli, pcGec_); crypto_x25519(s3, gec_.gizli, pc_);
    k_ = Kanal(); anahtarlar(s1, s2, s3, kim_.acik, gec_.acik, pc_, pcGec_, k_.giden, k_.gelen, k_.oturum, kod_); k_.acik = true;
    crypto_wipe(s1, 32); crypto_wipe(s2, 32); crypto_wipe(s3, 32); acikladi_ = true; durum_ = ONAY; sonPaket_ = us; sonSelam_ = 0;
}
void Alici::olc(uint32_t gon, uint64_t us) {
    // Ağda bekleme: yolculuk süresinin, son 10-20 saniyenin en kısasına göre fazlası (saat farkı sadeleşir)
    int64_t yol = int64_t(int32_t(uint32_t(us) - gon));
    if (us - bazUs_ > 10000000) { baz_[1] = baz_[0]; baz_[0] = INT64_MAX; bazUs_ = us; }
    baz_[0] = std::min(baz_[0], yol); float k = float(yol - std::min(baz_[0], baz_[1])) / 1000; kuyruk_ = pkt_++ ? std::min(kuyruk_, k) : k;
    // Son 200 ms'nin en küçüğü: arada hızlı gelen paket varsa yol açıktır, gecikenler yalnızca dalgalanmadır. Hepsi gecikiyorsa sıra vardır
    if (us - dilimUs_ > 50000) { for (int j = 3; j > 0; j--) dilim_[j] = dilim_[j - 1]; dilim_[0] = k; dilimUs_ = us; } else dilim_[0] = std::min(dilim_[0], k);
}
void Alici::pozYolla(const Poz &p) {
    if (durum_ != BAGLI) return;
    Yaz y; y(uint8_t(POZ))(p.no)(p.yasMs).kesir(p.bas, 7).kesir(&p.fov[0][0], 8);
    for (const PozEl &e : p.el) y(uint8_t(e.var)).kesir(e.tutus, 7).kesir(e.isaret, 7)(uint8_t(std::min(std::max(e.tetik, 0.f), 1.f) * 255))(uint8_t(std::min(std::max(e.kavra, 0.f), 1.f) * 255));
    sifreli(y.b);
}
void Alici::video(const uint8_t *p, size_t n, uint64_t us) {
    Oku o{p, n}; uint32_t no = o.al<uint32_t>(); uint16_t s = o.al<uint16_t>(), top = o.al<uint16_t>(); uint8_t b = o.al<uint8_t>(); uint32_t gon = o.al<uint32_t>(); o.al<uint32_t>();
    Imlec i; i.x = o.al<uint16_t>(); i.y = o.al<uint16_t>(); i.gorunur = o.al<uint8_t>() != 0; if (!o.ol || !top || s >= top || top > 4000) return;
    im_ = i; olcBayt_ += n; gelenSay_++;
    olc(gon, us);
    if (!(b & 2)) { yanki_ = gon; yankiUs_ = us; }
    if (no <= son_ && son_ - no < 100000) return;
    if (anahtarBekle_ && !(b & 1)) return;
    Gelen &g = kare_[no]; if (g.p.empty()) { g.p.resize(top); g.ilk = us; g.anahtar = b & 1; g.vr = (b & 4) != 0; } if (g.p.size() != top) return;
    if (g.p[s].empty() && o.n) { eksikSay_ += (b & 2) != 0; g.p[s].assign(o.p, o.p + o.n); g.var++; } g.son = us; g.enBuyuk = std::max(g.enBuyuk, int(s));
    ilerlet(us);
}
void Alici::ilerlet(uint64_t us) {
    for (;;) {
        // Tam kare tamamlandıysa ondan öncekilerin önemi yoktur
        auto sec = kare_.end(); for (auto i = kare_.begin(); i != kare_.end(); ++i) if (i->second.var == int(i->second.p.size()) && (i->second.anahtar || (!anahtarBekle_ && i->first == son_ + 1))) { sec = i; if (!i->second.anahtar) break; }
        if (sec == kare_.end()) return;
        Kare k; k.no = sec->first; k.anahtar = sec->second.anahtar; k.us = us; for (Bayt &b : sec->second.p) k.v.insert(k.v.end(), b.begin(), b.end());
        if (sec->second.vr) { Oku o{k.v.data(), k.v.size()}; k.on.pozNo = o.al<uint32_t>(); o.kesir(k.on.q, 4); o.kesir(&k.on.fov[0][0], 8); k.vr = o.ol; k.v.erase(k.v.begin(), k.v.begin() + std::min<long>(52, long(k.v.size()))); }
        son_ = k.no; anahtarBekle_ = false; kare_.erase(kare_.begin(), std::next(sec)); olcKare_++;
        if (kareGeldi) kareGeldi(std::move(k));
    }
}
void Alici::tik(uint64_t us) {
    if (durum_ == BOS || durum_ == REDDEDILDI || durum_ == KOPTU) return;
    if (durum_ == TANISMA) {
        if (us - basla_ > 6000000) { durum_ = KOPTU; return; }
        if (us - sonSelam_ > 250000) { sonSelam_ = us; uint8_t h[32]; ozet(h, 32, {{gec_.acik, 32}, {kim_.acik, 32}}); Bayt b = basla(SELAM).ham(kim_.acik, 32).ham(h, 32).metin(ad_).b; yolla_(b.data(), b.size()); }
        return;
    }
    if (us - sonPaket_ > 4000000) { durum_ = KOPTU; k_ = Kanal(); return; }
    if (durum_ == ONAY && us - sonSelam_ > 250000) { sonSelam_ = us; Bayt b = basla(ACIKLA).ham(gec_.acik, 32).b; yolla_(b.data(), b.size()); }
    // Eksik parçalar: arkası geldiği hâlde gelmeyen ya da kuyruğu kesilen
    const uint32_t enYeni = kare_.empty() ? son_ : kare_.rbegin()->first; bool vazgec = false;
    for (auto &c : kare_) {
        Gelen &g = c.second; int top = int(g.p.size()); if (g.var == top) continue;
        bool kuyrukKesik = c.first < enYeni || us - g.son > 9000; int sinir = kuyrukKesik ? top : g.enBuyuk;
        if (us - g.ilk > 90000 && us - g.son > 25000) vazgec = true;
        if (g.istekSay >= 5 || us - g.istek < uint64_t(g.istekSay ? 14000 : 0) || us - g.son < (kuyrukKesik ? 0u : 3000u)) continue;
        Yaz y; y(uint8_t(ISTE))(c.first)(uint8_t(0)); int k = 0; for (int i = 0; i < sinir && k < 200; i++) if (g.p[size_t(i)].empty()) { y(uint16_t(i)); k++; }
        if (k) { y.b[5] = uint8_t(k); sifreli(y.b); g.istek = us; g.istekSay++; }
    }
    // Arada hiç parçası gelmemiş kare
    if (!anahtarBekle_) for (uint32_t n = son_ + 1; n < enYeni && n < son_ + 12; n++) if (!kare_.count(n)) { auto s = kare_.upper_bound(n); if (s != kare_.end() && us - s->second.ilk > 20000) vazgec = true; }
    if (vazgec) { anahtarBekle_ = true; while (!kare_.empty() && !kare_.begin()->second.anahtar) kare_.erase(kare_.begin()); if (!kare_.empty() && us - kare_.begin()->second.ilk > 200000) kare_.clear(); }
    if (durum_ == BAGLI && anahtarBekle_ && kare_.empty() && us - sonAnahtarIstek_ > 100000) { sonAnahtarIstek_ = us; sifreli(Yaz()(uint8_t(TAMKARE)).b); }
    if (kare_.size() > 30) kare_.erase(kare_.begin());
    if (us - sonGeri_ > (girYeni_ ? 8000u : 30000u)) {
        const float dal = std::min(std::min(dilim_[0], dilim_[1]), std::min(dilim_[2], dilim_[3])); kuyruk_ = us - dilimUs_ > 300000 ? 0 : pkt_ >= 4 && kuyruk_ > 60 ? kuyruk_ : dal;
        float kay = gelenSay_ ? float(eksikSay_) / float(gelenSay_ + eksikSay_) : 0;
        sifreli(Yaz()(uint8_t(GERI))(son_)(yanki_)(uint16_t(std::min<uint64_t>(yanki_ ? (us - yankiUs_) / 100 : 0, 65000)))(uint16_t(std::min(kuyruk_ * 10, 65000.f)))(uint16_t(kay * 1000))(gir_.x)(gir_.y)(gir_.dugme)(uint8_t(gir_.var))(gir_.teker)(ag_).b);
        kuyrukGos_ += (kuyruk_ - kuyrukGos_) * .1f; kuyruk_ = 0; pkt_ = 0; gelenSay_ = eksikSay_ = 0; sonGeri_ = us; girYeni_ = false; yanki_ = 0;
    }
    if (us - olcUs_ > 1000000) { float s = float(us - olcUs_) * 1e-6f; mbit_ = float(olcBayt_) * 8e-6f / s; kareSn_ = int(float(olcKare_) / s + .5f); olcBayt_ = 0; olcKare_ = 0; olcUs_ = us; }
}
}
