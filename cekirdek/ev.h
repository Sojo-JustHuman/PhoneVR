// Avuç'un evi. Platform (Android, ileride başka bir sistem) yalnızca bu sınıfla konuşur.
#pragma once
#include "el.h"
#include "gozluk.h"
#include "kafa.h"
#include <memory>
#include <string>

// Çekirdeğin dış dünyadan istedikleri. Her platform bunu kendi yöntemiyle karşılar.
struct Platform {
    virtual ~Platform() = default;
    virtual std::vector<uint8_t> varlikOku(const char *ad) = 0;
    virtual std::string ayarOku() = 0;
    virtual void ayarYaz(const std::string &) = 0;
    virtual void bilgi(const std::string &) = 0;      // günlük satırı
};

class Ev {
  public:
    explicit Ev(Platform &p);
    ~Ev();
    void grafikHazir();                               // OpenGL ES 3 bağlamı (yeniden) kuruldu
    void ekran(const EkranBilgisi &);
    void jiroskop(V3 w, int64_t ns);
    void ivme(V3 a, int64_t ns);
    // Eller. Kamera iş parçacığından çağrılır: kare -> (is -> sonuc)* -> bitti
    enum KameraDurumu { KAMERA_YOK, IZIN_YOK, CALISIYOR };
    void kameraDurumu(KameraDurumu);
    void elKaresi(KameraKaresi);
    bool elIsi(int &model, float *giris);
    void elSonucu(const float *a, const float *b, const float *c, const float *d);
    void elBitti();
    void elleriKoy(const std::vector<El> &, int64_t ns);   // elBitti bunu kullanır; denemeler de

    // Kameranın her karesi (6DoF), kamera iş parçacığından. ns: orta satırın anı, satirSn: ilk-son satır arası
    void konumKaresi(const uint8_t *y, int en, int boy, int satir, float odak, int sensorAcisi, float satirSn, int64_t ns);
    void telefonBilgi(const std::string &);           // kaydın başına yazılır: model, kamera özellikleri
    std::vector<uint8_t> kayitAl();                   // saklanacak sorun arama kaydı (boşsa yok). Görüntü içermez
    // Bilgisayar ekranı. Çözücü iş parçacığı kareleri buradan alır; çizim iş parçacığı dokuyu bildirir
    void telefonAdi(const std::string &);
    bool videoAl(std::vector<uint8_t> &h264, bool &anahtar, int &en, int &boy, int &sira, int ms);   // sira: karenin numarası, doku gösterilince geri verilir
    void videoSifirla();                              // çözücü yeniden kuruldu: tam kare gerek
    void videoDoku(unsigned doku, unsigned hedef, const float *matris, int sira = 0);   // matris null: görüntü yok
    void agBilgi(int mhz, int mbit);                  // kablosuz ağın bandı ve hızı
    void arkaPlan();                                  // uygulama arkaya geçti
    void denemePc(int durum, int en, int boy);        // yalnızca görüntü denemesi
    void denemeOyun(Q yon, const float fov[2][4]);    // yalnızca görüntü denemesi: gelen kare bu yönle çizilmiş bir oyun karesi
    bool konumAcik();                                 // odak sabitlensin mi

    void sec();                                       // ekrana dokunma / kumanda tuşu: beklemeden seç
    void ciz(double saniye, int saat, int dakika);

    // Deneme için: sensör yerine sabit yön kullan
    void yonuSabitle(Q yon);
    void denemeHareket(int sayfa, float ilerleme);    // yalnızca görüntü denemesi
    void denemeOda(Q yon, V3 yer, float tanX, float tanY);

  private:
    struct Ic;
    std::unique_ptr<Ic> ic;
};
