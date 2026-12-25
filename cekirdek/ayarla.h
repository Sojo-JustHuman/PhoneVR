// Kamera-sensör uyumu: 6DoF başlamadan önce, kişi başını sağa sola çevirirken gerçek telefondan ölçülür.
// Görüntünün kayışı ile jiroskobun söylediği dönüş karşılaştırılır. Bulunanlar:
//   saat farkı, gerçek odak, kameranın yönü ve görüntüde hiç kıpırdamayan bölgeler (gözlüğün kenarı gibi).
// Telefonun bildirdiği değerlere güvenmek zorunda kalmayız.
#pragma once
#include "matematik.h"
#include <cstdint>
#include <vector>
struct Uyum {
    bool tamam = false, iyi = false;
    float saat = 0, odak = 0, hata = 0;     // sn, piksel, kalan uyumsuzluk (dönüşten gelen kayışa oranı)
    int aci = 90;
    static const int GX = 32, GY = 24;      // görüntü bölgeleri
    uint8_t kapali[GX * GY] = {};           // 1: başla birlikte dönen, bakılmayacak bölge
    int kapaliSay = 0;
};
class UyumOlcer {
  public:
    void basla(int en, int boy, float odak, int aci, float satirSn, V3 donme);   // donme: boyundan telefona (gövde)
    void jiroskop(V3 w, int64_t ns);
    // Her kamera karesi. true: ölçüm bitti
    bool kare(const uint8_t *y, int satir, int64_t ns);
    float ilerleme() const;
    const Uyum &sonuc() const { return s_; }
  private:
    struct Es { float u1, v1, u2, v2; };
    struct Cift { int64_t a, b; std::vector<Es> e; };
    struct Jir { int64_t ns; V3 w; Q q; };
    Q donus(int64_t ns) const;
    float hataOlc(int aci, float odak, float saat, bool ince) const;
    void coz();
    int en_ = 640, boy_ = 480, aci_ = 90; float odak_ = 480, satir_ = .02f; V3 donme_;
    std::vector<uint8_t> o_[2], y_[2];      // önceki ve yeni kare: yarım ve çeyrek boy
    int64_t oNs_ = 0; bool var_ = false;
    std::vector<Jir> j_; std::vector<Cift> c_; float toplam_ = 0; int64_t ilk_ = 0;
    mutable size_t ip_ = 0;
    Uyum s_;
};
