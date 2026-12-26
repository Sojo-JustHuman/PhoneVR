#include "../baglanti/soket.h"
#include "bilgisayar.h"
#include <algorithm>
using namespace ag;
void Bilgisayar::ac(const Kimlik &k, const std::string &ad) { if (is_.joinable()) return; kim_ = k; ad_ = ad; dur_ = false; bul_.clear(); is_ = std::thread([this] { calis(); }); }
void Bilgisayar::kapat() { { std::lock_guard<std::mutex> l(k_); dur_ = true; } v_.notify_all(); if (is_.joinable()) is_.join(); sira_.clear(); }
std::vector<Bilgisayar::Bulunan> Bilgisayar::liste() { std::lock_guard<std::mutex> l(k_); return bul_; }
void Bilgisayar::kes() { std::lock_guard<std::mutex> l(k_); if (al_) al_->kapat(); sira_.clear(); }
void Bilgisayar::baglan(const Bulunan &b) { std::lock_guard<std::mutex> l(k_); if (!al_) return; sec_ = b; sira_.clear(); tikan_ = false; al_->baglan(b.acik, simdiUs()); }
void Bilgisayar::girdi(const Girdi &g) { std::lock_guard<std::mutex> l(k_); if (al_) al_->girdi(g); }
void Bilgisayar::cozucuSifirlandi() { std::lock_guard<std::mutex> l(k_); sira_.clear(); if (al_) al_->yenidenBasla(); }
Bilgisayar::Bilgi Bilgisayar::bilgi() {
    std::lock_guard<std::mutex> l(k_); Bilgi b; if (!al_) return b;
    b.durum = al_->durum(); b.kod = al_->kod(); b.ad = sec_.ad; b.en = al_->en(); b.boy = al_->boy(); b.kareSn = al_->kareSn(); b.oyun = al_->oyun(); b.mbit = al_->mbit(); b.kuyrukMs = al_->kuyrukMs(); b.gecikmeMs = al_->gecikmeMs(); b.imlec = al_->imlec(); return b;
}
void Bilgisayar::poz(const Poz &p) { std::lock_guard<std::mutex> l(k_); if (al_) al_->pozYolla(p); }
bool Bilgisayar::kareAl(Alici::Kare &o, int ms) {
    std::unique_lock<std::mutex> l(k_); if (!v_.wait_for(l, std::chrono::milliseconds(ms), [&] { return !sira_.empty() || dur_; }) || sira_.empty()) return false;
    o = std::move(sira_.front()); sira_.pop_front(); return true;
}
void Bilgisayar::calis() {
    Soket s; if (!s.ac(kapi)) s.ac(0);
    {
        std::lock_guard<std::mutex> l(k_);
        al_.reset(new Alici(kim_, ad_, [&](const uint8_t *p, size_t n) { s.yolla(p, n, {sec_.ip, sec_.kapi}); }));
        al_->kareGeldi = [this](Alici::Kare &&k) {
            if (k.anahtar) { sira_.clear(); tikan_ = false; }
            if (tikan_) return;
            if (sira_.size() > 5) { sira_.clear(); tikan_ = true; al_->yenidenBasla(); return; }   // çözücü yetişemiyor: biriktirme, tam kareyle tazele
            sira_.push_back(std::move(k)); v_.notify_one();
        };
    }
    uint8_t b[2048]; uint64_t sonAra = 0; std::vector<uint32_t> yay; int say = 0;
    for (;;) {
        s.bekle(2); std::lock_guard<std::mutex> l(k_); if (dur_) break;
        uint64_t us = simdiUs(); Adres kim; int n;
        for (int i = 0; i < 256 && (n = s.al(b, sizeof b, kim)) > 0; i++) {
            Duyuru d;
            if (duyuruOku(b, size_t(n), d)) {
                Bulunan *v = nullptr; for (Bulunan &x : bul_) if (!memcmp(x.acik, d.acik, 32)) v = &x;
                if (!v) { if (bul_.size() >= 8) continue; bul_.emplace_back(); v = &bul_.back(); memcpy(v->acik, d.acik, 32); }
                v->ad = d.ad; v->ip = kim.ip; v->kapi = kim.kapi; v->us = us; v->adres = yazi(kim);
            } else if (kim.ip == sec_.ip && kim.kapi == sec_.kapi) al_->paket(b, size_t(n), us);
        }
        al_->tik(us);
        bul_.erase(std::remove_if(bul_.begin(), bul_.end(), [&](const Bulunan &x) { return us - x.us > 6000000; }), bul_.end());
        if (al_->durum() != Alici::BAGLI && us - sonAra > 1000000) {     // yayını süzen ağlar için: biz de sor
            sonAra = us; if (say++ % 8 == 0) yay = yayinAdresleri(); Bayt a = arama(); for (uint32_t y : yay) s.yolla(a.data(), a.size(), {y, htons(uint16_t(KAPI))});
        }
    }
    std::lock_guard<std::mutex> l(k_); al_->kapat(); al_.reset(); sira_.clear();
}
