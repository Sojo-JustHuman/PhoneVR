// Telefon ölçümü: 6DoF bu telefonda rahat çalışıyor mu? Tahmin etmez, eller ve ev de çalışırken gerçek yükü ölçer.
//   taban (6DoF kapalı akıcılık) -> tam ayar -> yetmezse hafif ayar -> o da yetmezse sebebiyle "olmaz"
// Kullanırken de ölçmeye devam eder: telefon ısınıp yavaşlarsa önce hafif ayara iner, sonra haber verir.
// Oda karanlık ya da karşı duvar boşsa bunu telefonun eksiği saymaz.
#pragma once
#include <cmath>
#include <cstring>
class TelefonOlcumu {
  public:
    enum Hal { KAPALI, TABAN_OLC, OLC, ACIK, OLMADI };
    enum Sebep { YOK, YAVAS, ISINDI, KAMERA, SENSOR, KARANLIK, BOS };
    void basla() { hal_ = TABAN_OLC; sebep_ = YOK; hafif_ = false; sifirla(); }
    void ac(bool hafif, float taban) { hal_ = ACIK; hafif_ = hafif; taban_ = taban; sebep_ = YOK; sifirla(); }   // daha önce ölçülmüş
    void kapat() { hal_ = KAPALI; sebep_ = YOK; }
    void kameraVar(bool v) { kam_ = v; }

    // Konum motoru bir kare işledi
    void konum(float ms, bool kayip, float parlaklik, int aday) { say_++; ms_ += ms; kayip_ += kayip; par_ += (parlaklik - par_) * .1f; aday_ += (float(aday) - aday_) * .1f; }
    void sensor() { sen_++; }
    // Ekrana bir kare çizildi
    void cizim(float dt) {
        if (hal_ == KAPALI || hal_ == OLMADI) return;
        sure_ += dt; kare_++; top_ += dt;
        if (!kam_ && hal_ != ACIK) { if (top_ > 4) olmadi(KAMERA); return; }
        if (hal_ == TABAN_OLC) {
            if (sure_ < 1) kare_ = sen_ = 0;             // ilk saniye sayılmaz
            else if (sure_ >= 3) {
                taban_ = kare_ / (sure_ - 1);
                if (sen_ / (sure_ - 1) < 80) return olmadi(SENSOR);
                hal_ = OLC; sifirla();
            }
        } else if (hal_ == OLC) {
            if (sure_ < 1.5f) { kare_ = say_ = kayip_ = 0; ms_ = 0; return; }
            float g = sure_ - 1.5f;
            if (g < 5) return;
            if (odaKotu() && top_ < 22) { sure_ = 1.5f; return; }      // odayı düzeltmesi için bekle
            if (Sebep o = odaKotu()) return olmadi(o);
            if (iyi(g, .88f, 1)) { hal_ = ACIK; sifirla(); }
            else if (!hafif_) { hafif_ = true; top_ = 0; sifirla(); }
            else olmadi(YAVAS);
        } else if (sure_ >= 10) {                         // kullanırken: 10 saniyelik dilimler
            kotu_ = iyi(sure_, .78f, .75f) || !kam_ ? 0 : kotu_ + 1;
            if (kotu_ >= 2) { kotu_ = 0; if (!hafif_) hafif_ = true; else { olmadi(ISINDI); return; } }
            int k = kotu_; sifirla(); kotu_ = k;
        }
    }
    Hal hal() const { return hal_; }
    Sebep sebep() const { return sebep_; }
    bool istek() const { return hal_ == OLC || hal_ == ACIK; }    // konum motoru çalışsın mı
    bool hafif() const { return hafif_; }
    float taban() const { return taban_; }
    float ilerleme() const { return hal_ == TABAN_OLC ? std::fmin(sure_ / 3, 1.f) * .3f : hal_ == OLC ? .3f + .7f * std::fmin(sure_ / 6.5f, 1.f) : 1; }
    Sebep odaKotu() const { return say_ < 10 ? YOK : par_ < 14 ? KARANLIK : aday_ < 9 ? BOS : YOK; }

  private:
    bool iyi(float g, float akici, float pay) const {
        float c = kare_ / g, k = float(say_) / g, ms = say_ ? ms_ / float(say_) : 99;
        return c >= std::fmin(taban_ * akici, akici > .8f ? 55.f : 45.f) && k >= (hafif_ ? 11 : 21) * pay && ms <= (hafif_ ? 45 : 24) / pay;
    }
    void olmadi(Sebep s) { hal_ = OLMADI; sebep_ = s; }
    void sifirla() { sure_ = 0; kare_ = 0; sen_ = say_ = kayip_ = 0; ms_ = 0; kotu_ = 0; if (hal_ == TABAN_OLC) top_ = 0; }
    Hal hal_ = KAPALI; Sebep sebep_ = YOK;
    bool hafif_ = false, kam_ = false;
    float sure_ = 0, top_ = 0, kare_ = 0, taban_ = 60, ms_ = 0, par_ = 60, aday_ = 40;
    int say_ = 0, kayip_ = 0, sen_ = 0, kotu_ = 0;
};
