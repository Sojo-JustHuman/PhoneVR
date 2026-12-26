// Telefonun bilgisayar bağlantısı: ağdaki bilgisayarları bulur, bağlanır, gelen kareleri çözücüye sırayla verir.
#pragma once
#include "../baglanti/protokol.h"
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>
class Bilgisayar {
  public:
    struct Bulunan { std::string ad, adres; uint8_t acik[32]; uint32_t ip = 0; uint16_t kapi = 0; uint64_t us = 0; };
    struct Bilgi { ag::Alici::Durum durum = ag::Alici::BOS; std::string kod, ad; int en = 0, boy = 0, kareSn = 0; bool oyun = false; float mbit = 0, kuyrukMs = 0, gecikmeMs = 0; ag::Imlec imlec; };
    ~Bilgisayar() { kapat(); }
    void ac(const ag::Kimlik &, const std::string &telefonAdi);      // aramaya başla
    void kapat();                                                    // bağlantıyı bitir, dinlemeyi bırak
    bool acik() const { return is_.joinable(); }
    std::vector<Bulunan> liste();
    void baglan(const Bulunan &);
    void kes();
    Bilgi bilgi();
    void girdi(const ag::Girdi &);
    void agBilgi(uint32_t a) { std::lock_guard<std::mutex> l(k_); if (al_) al_->agBilgi(a); }
    // Çözücü iş parçacığı: sıradaki kare (yoksa ms kadar bekler)
    bool kareAl(ag::Alici::Kare &, int ms);
    void poz(const ag::Poz &);                                       // oyun için baş ve eller
    void cozucuSifirlandi();
    int kapi = ag::KAPI;                                             // denemeler için değiştirilebilir
  private:
    void calis();
    std::thread is_; std::mutex k_; std::condition_variable v_; bool dur_ = false;
    ag::Kimlik kim_; std::string ad_; std::vector<Bulunan> bul_; std::unique_ptr<ag::Alici> al_; Bulunan sec_; std::deque<ag::Alici::Kare> sira_; bool tikan_ = false;
};
