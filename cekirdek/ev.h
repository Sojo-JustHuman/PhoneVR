// Avuç'un evi. Platform (Android, ileride başka bir sistem) yalnızca bu sınıfla konuşur.
#pragma once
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
    void sec();                                       // ekrana dokunma / kumanda tuşu: beklemeden seç
    void ciz(double saniye, int saat, int dakika);

    // Deneme için: sensör yerine sabit yön kullan
    void yonuSabitle(Q yon);

  private:
    struct Ic;
    std::unique_ptr<Ic> ic;
};
