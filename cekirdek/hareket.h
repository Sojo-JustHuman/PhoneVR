// Baş hareketi (6DoF): konum motorunu evin kullanacağı hâle getirir. Üç iş parçacığı kullanır:
// sensörler besler, kamera motoru çalıştırır, çizim en taze yeri okur.
#pragma once
#include "konum.h"
#include "olcum.h"
#include <mutex>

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
    Hal canli_; V3 bg_, ba_;
    KonumDurum durum_ = KONUM_YOK;
    Q gt_; float yaw_ = 0; V3 sifir_; bool ortala_ = true, var_ = false;
    V3 fark_, son_; float farkSn_ = .1f;
    struct { int64_t ns = 0; V3 k; } iz_[32]; int izN_ = 0;
    int atla_ = 0; bool hafifti_ = false;
};
