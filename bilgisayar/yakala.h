// Ekran yakalama (Desktop Duplication, Windows 8+) ve H.264 sıkıştırma (Media Foundation).
// Ekran kartı sıkıştırabiliyorsa görüntü hiç işlemciye inmez; yapamıyorsa yazılım yedeği devreye girer.
#pragma once
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include <windows.h>
typedef std::function<void(const std::string &)> Gunluk;
struct Bolge { long sol = 0, ust = 0, en = 0, boy = 0; };
class EkranKaynagi {
  public:
    explicit EkranKaynagi(Gunluk); ~EkranKaynagi();
    bool ac(bool yazilim);                  // yazilim: ekran kartı sıkıştırıcısını hiç deneme
    bool oyunAc(LUID kart, int en, int boy, long nesil, bool yazilim);   // VR oyununun ortak dokularını aç
    bool oyunKare(int sira);                // o dokuyu al (sonra sikistir)
    enum Sonuc { AYNI, YENI, IMLEC, KOPTU };
    Sonuc bekle(int ms);                    // ekran değişene kadar en çok ms bekler
    Bolge bolge() const;                    // ekranın masaüstündeki yeri
    void imlec(float &x, float &y, bool &gorunur) const;
    int en() const; int boy() const;        // gönderilen görüntünün boyu
    // Son görüntüyü sıkıştırır. false: sıkıştırıcı bozuldu, yeniden aç
    bool sikistir(bool anahtar, int bitSn, uint64_t us, std::vector<uint8_t> &cikti, bool &cikanAnahtar);
    std::string tanim() const;
  private:
    struct Ic; std::unique_ptr<Ic> ic;
};
