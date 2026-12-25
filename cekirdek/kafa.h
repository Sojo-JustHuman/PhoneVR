// Kafa takibi: jiroskop + ivme ölçer birleştirme. Cardboard ya da başka bir
// kütüphane kullanmaz; yalnızca her telefonda bulunan iki temel sensörü ister.
//
//  - Jiroskop hızlı ve pürüzsüzdür ama zamanla kayar.
//  - İvme ölçer "yukarı"nın neresi olduğunu bilir ama titrer.
//  Jiroskopla döneriz, ivme ölçerle yavaşça yukarıyı düzeltiriz.
//  Telefon hareketsizken jiroskobun sabit hatasını (bias) da öğreniriz.
#pragma once
#include "matematik.h"
#include <cstdint>

class KafaTakibi {
  public:
    // Sensör değerleri telefonun kendi eksenlerinde: x sağ, y yukarı (dik tutuş), z ekrandan dışarı
    void jiroskop(V3 radSn, int64_t ns);
    void ivme(V3 mSn2, int64_t ns);

    // Gözün dünyadaki yönü (x sağ, y yukarı, -z ileri). ileriSn: ne kadar sonrası tahmin edilsin
    Q yon(float ileriSn) const;
    // Geçmişteki bir anın yönü: kamera karesi çekildiğinde kafa nereye bakıyordu?
    Q yonZamanda(int64_t ns) const;
    Q hamYon(int64_t ns) const;             // telefon -> dünya, ortalama uygulanmadan
    Q gozTelefon() const { return gozdenTelefona(); }
    void yawKaydir(float a) { onYaw_ += a; }
    void ortala();              // Şu an bakılan yön "ön" olsun
    bool hazir() const { return basladi_; }
    bool ters() const { return ters_; }   // Telefon gözlüğe baş aşağı mı takılı
    V3 sapma() const { return sapma_; }

  private:
    Q gozdenTelefona() const;
    Q dunyaya(Q telefon) const;
    Q q_;                       // telefon -> dünya
    static const int GECMIS = 256;               // ~1,3 saniye
    struct { int64_t ns = 0; Q q; } gecmis_[GECMIS];
    int gSira_ = 0;
    V3 son_, sapma_;
    int64_t jZaman_ = 0, iZaman_ = 0;
    float onYaw_ = 0;
    bool basladi_ = false, ters_ = false, ortalaIste_ = true;
    // Hareketsizlik algısı
    V3 durT_;
    float durSure_ = 0;
    int durN_ = 0;
    float tersSure_ = 0;
};
