// Baş hareketi (6DoF): konum motorunu evin kullanacağı hâle getirir. Üç iş parçacığı kullanır:
// sensörler besler, kamera motoru çalıştırır, çizim en taze yeri okur.
#pragma once
#include "ayarla.h"
#include "konum.h"
#include "olcum.h"
#include <mutex>
#include <string>

class Hareket {
  public:
    struct An { Q ham, goz, gozTelefon; V3 sapma; };        // baş takibinin o karedeki hâli
    // Sensör iş parçacığı
    void jiroskop(V3 w, int64_t ns);
    void ivme(V3 a, int64_t ns);
    // Kamera iş parçacığı. Dönen değer: baş takibinin sağa sola kaymasını düzeltecek açı (radyan)
    float kare(const uint8_t *y, int satir, int64_t ns, const KonumAyar &, const An &, const float (*maske)[3], int maskeN);
    // Çizim iş parçacığı
    void cizim(float dt);
    V3 kayma(float ileriSn);            // boynun başlangıç yerine göre yeri, ev eksenlerinde
    V3 kaymaZamanda(int64_t ns);        // o kare çekilirken
    void ortala();
    void uyumVer(const Uyum &u) { uy_ = u; }                // denemeler için: ölçmeden ver
    // Sorun arama kaydı: yalnız sayılar (sensör değerleri, nokta koordinatları, bulunan yer). GÖRÜNTÜ İÇERMEZ
    std::vector<uint8_t> kayit();
    void telefonBilgi(const std::string &s) { std::lock_guard<std::mutex> l(k_); bilgi_ = s; }
    bool bozukVar() { std::lock_guard<std::mutex> l(k_); bool b = bozukYeni_; bozukYeni_ = false; return b; }
    float uzaklik() { std::lock_guard<std::mutex> l(k_); return boy(son_); }

    template <class F> auto olcum(F f) { std::lock_guard<std::mutex> l(k_); return f(olc_); }
    KonumDurum durum() { std::lock_guard<std::mutex> l(k_); return durum_; }

  private:
    struct Imu { V3 w, a; int64_t ns; };
    struct Hal { Q q; V3 p, v; int64_t ns = 0; };
    void adim(Hal &h, const Imu &i) const;
    V3 boyun(const Hal &h, float ileri) const;
    std::mutex k_;
    TelefonOlcumu olc_;
    KonumMotoru m_;                     // yalnızca kamera iş parçacığı dokunur
    std::vector<Imu> kuyruk_, gecmis_;  // motora gidecekler; son saniye
    std::vector<Imu> al_;
    V3 sonIvme_; bool ivmeVar_ = false;
    Hal canli_; V3 bg_, ba_; int64_t yayinNs_ = 0, basNs_ = 0, bekNs_ = 0; bool zorla_ = false;
    KonumDurum durum_ = KONUM_YOK;
    Q gt_; float yaw_ = 0; V3 sifir_; bool ortala_ = true, var_ = false;
    V3 fark_, son_; float farkSn_ = .1f;
    struct { int64_t ns = 0; V3 k; } iz_[32]; int izN_ = 0;
    int atla_ = 0; bool hafifti_ = false;
    UyumOlcer uo_; Uyum uy_; bool uoBasladi_ = false;
    bool bozukYeni_ = false, donus_ = false; float sakin_ = 0; int dur_ = 0; V3 aOrt_; float aVar_ = 1, wBuy_ = 1;
    std::string bilgi_;
    std::vector<uint8_t> kay_[2]; int64_t kayBas_ = 0;      // iki parça: hep en son 45-90 saniye
    template <class T> void yaz(const T &v) { const uint8_t *p = reinterpret_cast<const uint8_t *>(&v); kay_[1].insert(kay_[1].end(), p, p + sizeof v); }
    void kayitBasla(char tur, int64_t ns);
    std::vector<KonumMotoru::Goru> goru_;
};
