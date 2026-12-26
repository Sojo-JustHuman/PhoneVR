// Avuç bağlantısı: bilgisayar (Verici) ile telefon (Alici) arasındaki dil. İki taraf da bu dosyayı kullanır.
//
// Soket bilmez: gelen paket `paket()` ile verilir, gidecekler `yolla` ile çıkar, saat dışarıdan gelir.
// Böylece bozuk ve yavaş ağlar bilgisayarda taklit edilip sınanabilir (testler/ag_dene.cpp).
//
// Üç kural:
//  1. Görüntü ağda sıra beklemez: gecikme arttığı an kalite düşer, yetişmeyen kare hiç gönderilmez.
//  2. Kayıp paket hemen yeniden istenir; yetişmezse beklenmez, yeni bir tam kare istenir.
//  3. Her şey şifrelidir ve yalnızca bilgisayarda izin verilmiş telefon bağlanabilir.
#pragma once
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace ag {
const int KAPI = 47810;                 // UDP
const int SURUM = 1;
const size_t PARCA = 1150;              // bir paketteki görüntü verisi
typedef std::vector<uint8_t> Bayt;
typedef std::function<void(const uint8_t *, size_t)> Yolla;

struct Kimlik { uint8_t gizli[32], acik[32]; };             // cihazın kalıcı anahtarı
Kimlik kimlikUret();
void rastgele(uint8_t *, size_t);
std::string onaltilik(const uint8_t *, size_t);
bool onaltiliktan(const std::string &, uint8_t *, size_t);

// Şifreli kanal
struct Kanal {
    uint8_t giden[32], gelen[32]; uint32_t oturum = 0; uint64_t sayac = 0, enSon = 0; uint64_t gorulen[64] = {}; bool acik = false;
    Bayt kapat(const Bayt &);                               // şifrele
    bool ac(const uint8_t *, size_t, Bayt &);               // çöz; tekrar, bozuk ya da yabancı paketse false
};

struct Imlec { uint16_t x = 0, y = 0; bool gorunur = false; };              // 0..65535 ekran oranı
struct Girdi { uint16_t x = 0, y = 0; uint8_t dugme = 0; bool var = false; int16_t teker = 0; };   // dugme: 1 sol, 2 sağ; teker birikir

// VR oyunu: telefondan giden baş ve eller. Yer metre, yerden yükseklikle; dönüş x y z w; x sağ, y yukarı, -z ileri
struct PozEl { bool var = false; float tutus[7] = {}, isaret[7] = {}; float tetik = 0, kavra = 0; };
struct Poz { uint32_t no = 0; uint16_t yasMs = 0;      // yasMs: telefonda ölçülen baş -> ekran gecikmesi
    float bas[7] = {}, fov[2][4] = {}; PozEl el[2]; };
// Oyun karesinin başındaki bilgi: hangi baş konumuyla çizildi
struct KareOn { uint32_t pozNo = 0; float q[4] = {0, 0, 0, 1}, fov[2][4] = {}; };

// Bilgisayarın ağa duyurusu
Bayt duyuru(const Kimlik &, const std::string &ad);
struct Duyuru { uint8_t acik[32]; std::string ad; };
bool duyuruOku(const uint8_t *, size_t, Duyuru &);
Bayt arama();                                               // telefon: orada bilgisayar var mı?
bool aramaMi(const uint8_t *, size_t);
bool selamMi(const uint8_t *, size_t);                      // yeni bağlantı isteği mi

// ------------------------------------------------------------ bilgisayar tarafı
class Verici {
  public:
    enum Durum { BOS, TANISMA, ONAY, BAGLI };
    Verici(const Kimlik &, Yolla);
    void paket(const uint8_t *, size_t, uint64_t us);
    void tik(uint64_t us);                                  // ~1 ms'de bir: gönderim sırası, zaman aşımı
    Durum durum() const { return durum_; }
    // ONAY: kişiye sorulur, kod iki ekranda aynı olmalı
    const std::string &telefonAdi() const { return ad_; }
    std::string telefonAnahtari() const { return onaltilik(tel_, 32); }
    const std::string &kod() const { return kod_; }
    void izin(bool);
    // Görüntü
    bool kareIste(uint64_t us);                             // şimdi yeni kare sıkıştırılsın mı? (yetişmiyorsa hayır)
    bool anahtarIste();                                     // sıradaki kare tam kare olsun (bir kez true)
    int hiz() const { return int(hiz_); }                   // istenen bit/sn
    void hizSiniri(double alt, double ust) { alt_ = alt; ust_ = ust; }
    void kare(const uint8_t *, size_t, bool anahtar, uint64_t yakalamaUs, uint64_t us, const KareOn *on = nullptr);
    void oyun(bool o) { oyun_ = o; }                       // VR oyunu mu gidiyor, masaüstü mü
    const Poz &poz() const { return poz_; }
    void imlec(const Imlec &i) { if (i.x != im_.x || i.y != im_.y || i.gorunur != im_.gorunur) { im_ = i; imYeni_ = true; } }
    void boyut(int en, int boy) { en_ = en; boy_ = boy; }
    Girdi girdi() const { return gir_; }
    void kapat();
    float gecikmeMs() const { return rtt_; }
    float kuyrukMs() const { return kuyruk_; }
    float kayip() const { return kayip_; }
    uint32_t agBilgi() const { return ag_; }              // telefonun kablosuz bağı: MHz << 16 | Mbit
  private:
    struct Giden { uint32_t no; uint64_t us; std::vector<Bayt> p; };
    void sifreli(const Bayt &);
    void bitir();
    Kimlik kim_; Yolla yolla_; Durum durum_ = BOS; Kanal k_;
    uint8_t tel_[32], taahhut_[32]; Kimlik gec_; std::string ad_, kod_;
    uint64_t sonPaket_ = 0, sonDurum_ = 0, us_ = 0;
    int en_ = 0, boy_ = 0; Imlec im_; bool imYeni_ = false; Girdi gir_;
    uint32_t kareNo_ = 0, onay_ = 0; bool anahtar_ = true; uint64_t sonAnahtar_ = 0;
    std::deque<Giden> eski_; std::deque<Bayt> sira_; double kredi_ = 0; uint64_t krediUs_ = 0;
    double hiz_ = 12e6, alt_ = 1.5e6, ust_ = 30e6; double giden_ = 0; uint64_t gidUs_ = 0; size_t gidBayt_ = 0; uint64_t sonHiz_ = 0, sonDus_ = 0; float kuyruk_ = 0, rtt_ = 0, kayip_ = 0; uint64_t sonGeri_ = 0; uint32_t ag_ = 0; bool oyun_ = false; Poz poz_;
};

// ------------------------------------------------------------ telefon tarafı
class Alici {
  public:
    enum Durum { BOS, TANISMA, ONAY, BAGLI, REDDEDILDI, KOPTU };
    Alici(const Kimlik &, const std::string &ad, Yolla);
    void baglan(const uint8_t bilgisayar[32], uint64_t us);
    void paket(const uint8_t *, size_t, uint64_t us);
    void tik(uint64_t us);
    void kapat();
    Durum durum() const { return durum_; }
    const std::string &kod() const { return kod_; }
    struct Kare { Bayt v; bool anahtar; uint32_t no; uint64_t us; bool vr = false; KareOn on; };       // us: son parçanın gelişi
    std::function<void(Kare &&)> kareGeldi;                  // sırayla ve eksiksiz
    void girdi(const Girdi &g) { gir_ = g; girYeni_ = true; }
    void pozYolla(const Poz &);
    bool oyun() const { return oyun_; }
    void yenidenBasla() { anahtarBekle_ = true; }            // görüntü açıcı sıfırlandı: tam kare iste
    Imlec imlec() const { return im_; }
    int en() const { return en_; }
    int boy() const { return boy_; }
    float kuyrukMs() const { return kuyrukGos_; }
    float gecikmeMs() const { return rtt_; }                // gidiş dönüş (bilgisayar ölçer)
    void agBilgi(uint32_t a) { ag_ = a; }
    float mbit() const { return mbit_; }
    int kareSn() const { return kareSn_; }
  private:
    struct Gelen { std::vector<Bayt> p; int var = 0; bool anahtar = false, vr = false; uint64_t ilk = 0, son = 0, istek = 0; int istekSay = 0; int enBuyuk = -1; };
    void sifreli(const Bayt &);
    void video(const uint8_t *, size_t, uint64_t us);
    void ilerlet(uint64_t us);
    void olc(uint32_t gonderilis, uint64_t us);
    Kimlik kim_, gec_; std::string ad_, kod_; Yolla yolla_; Durum durum_ = BOS; Kanal k_; uint8_t pc_[32], pcGec_[32]; bool acikladi_ = false;
    uint64_t sonPaket_ = 0, sonSelam_ = 0, basla_ = 0;
    std::map<uint32_t, Gelen> kare_; uint32_t son_ = 0; bool anahtarBekle_ = true; uint64_t sonAnahtarIstek_ = 0;
    Imlec im_; int en_ = 0, boy_ = 0; bool oyun_ = false; Girdi gir_; bool girYeni_ = false;
    int64_t baz_[2] = {INT64_MAX, INT64_MAX}; uint64_t bazUs_ = 0; float kuyruk_ = 0, kuyrukGos_ = 0, rtt_ = 0; int pkt_ = 0; float dilim_[4] = {0, 0, 0, 0}; uint64_t dilimUs_ = 0; uint32_t ag_ = 0; uint64_t sonGeri_ = 0;
    uint32_t yanki_ = 0; uint64_t yankiUs_ = 0; uint32_t gelenSay_ = 0, eksikSay_ = 0;
    uint64_t olcUs_ = 0; size_t olcBayt_ = 0; int olcKare_ = 0; float mbit_ = 0; int kareSn_ = 0;
};
}
