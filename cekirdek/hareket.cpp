#include "hareket.h"
#include <algorithm>
namespace {
const V3 GOZ{0, .01f, .075f};           // telefonun ortasından iki gözün ortasına (göz eksenlerinde)
const int64_t OGREN = 900000000;
const float SAKIN_A = .45f, SAKIN_W = .38f;     // (m/sn2)^2 ve rad/sn
const V3 BOYUN{0, .075f, -.08f};        // boyundan göze (evdeki boyun modeliyle aynı)
float sapmaAcisi(Q d) { return 2 * std::atan2(d.w < 0 ? -d.y : d.y, std::fabs(d.w)); }
}
void Hareket::adim(Hal &h, const Imu &i) const {
    float dt = float(i.ns - h.ns) * 1e-9f; if (dt <= 0) return;
    if (dt > .1f) { h.ns = i.ns; return; }
    V3 w = i.w - bg_; Q o = birim(h.q * donusten(w * (dt * .5f))); V3 a = dondur(o, i.a - ba_) + V3{0, -9.80665f, 0};
    h.p = h.p + h.v * dt + a * (.5f * dt * dt); h.v = h.v + a * dt; h.q = birim(h.q * donusten(w * dt)); h.ns = i.ns;
}
V3 Hareket::boyun(const Hal &h, float ileri) const { return h.p + h.v * ileri + dondur(h.q * gt_, GOZ - BOYUN); }

void Hareket::ivme(V3 a, int64_t) { std::lock_guard<std::mutex> l(k_); sonIvme_ = a; ivmeVar_ = true; }
void Hareket::kayitBasla(char tur, int64_t ns) {
    if (ns - kayBas_ > 45000000000LL) { kay_[0].swap(kay_[1]); kay_[1].clear(); kayBas_ = ns; }
    kay_[1].push_back(uint8_t(tur)); yaz(ns);
}
std::vector<uint8_t> Hareket::kayit() {
    std::lock_guard<std::mutex> l(k_);
    std::vector<uint8_t> o{'A', 'V', 'K', '1', 'T'}; int64_t boyu = int64_t(bilgi_.size()); const uint8_t *bp = reinterpret_cast<const uint8_t *>(&boyu); o.insert(o.end(), bp, bp + 8); o.insert(o.end(), bilgi_.begin(), bilgi_.end()); o.insert(o.end(), kay_[0].begin(), kay_[0].end()); o.insert(o.end(), kay_[1].begin(), kay_[1].end());
    return o;
}
void Hareket::jiroskop(V3 w, int64_t ns) {
    std::lock_guard<std::mutex> l(k_);
    olc_.sensor();
    if (!ivmeVar_) return;
    Imu i{w, sonIvme_, ns};
    if (gecmis_.empty()) aOrt_ = i.a;
    float a = .025f; aOrt_ = aOrt_ + (i.a - aOrt_) * a; V3 e = i.a - aOrt_; aVar_ += (std::fmin(nokta(e, e), 2.f) - aVar_) * a; wBuy_ += (boy(w - bg_) - wBuy_) * a;
    if (olc_.kamerayiSabitle()) {
        kuyruk_.push_back(i); if (kuyruk_.size() > 400) kuyruk_.erase(kuyruk_.begin(), kuyruk_.begin() + 200);
        kayitBasla('I', ns); yaz(w); yaz(i.a);
    }
    gecmis_.push_back(i); if (gecmis_.size() > 400) gecmis_.erase(gecmis_.begin(), gecmis_.begin() + 200);
    if (var_ && durum_ == KONUM_IYI) {
        // Kamera susarsa sensörle yalnız kısa süre idare edilir: tek başına sensör metrelerce sürüklenir
        if (ns - yayinNs_ < 200000000) adim(canli_, i); else if (ns - yayinNs_ > 500000000) { durum_ = KONUM_KAYIP; farkSn_ = .5f; }
    }
}

float Hareket::kare(const uint8_t *y, int satir, int64_t ns0, const KonumAyar &ayar, const An &an, const float (*mk)[3], int mkN) {
    bool hafif, uyum;
    {
        std::lock_guard<std::mutex> l(k_);
        uyum = olc_.hal() == TelefonOlcumu::UYUM;
        if (!olc_.istek() && !uyum) { if (m_.calisiyor()) m_ = KonumMotoru(); kuyruk_.clear(); durum_ = KONUM_YOK; uoBasladi_ = false; return 0; }
        hafif = olc_.hafif(); al_.swap(kuyruk_); kuyruk_.clear();
    }
    const V3 boyunG = dondur(an.gozTelefon, GOZ - BOYUN);
    if (uyum) {
        if (m_.calisiyor()) m_ = KonumMotoru();
        if (!uoBasladi_) { uo_.basla(ayar.en, ayar.boy, ayar.odak, ayar.aci, ayar.satirSn, boyunG * -1); uoBasladi_ = true; }
        for (const Imu &i : al_) uo_.jiroskop(i.w, i.ns);
        bool bitti = uo_.kare(y, satir, ns0);
        std::lock_guard<std::mutex> l(k_);
        olc_.uyumIlerleme(uo_.ilerleme());
        if (bitti) {
            uy_ = uo_.sonuc(); uoBasladi_ = false; olc_.uyumBitti(uy_.iyi);
            kayitBasla('U', ns0); yaz(ayar.odak); yaz(ayar.aci); yaz(ayar.satirSn); yaz(uy_.saat); yaz(uy_.odak); yaz(uy_.hata); yaz(uy_.aci); yaz(uy_.kapaliSay); yaz(int(uy_.iyi));
        }
        return 0;
    }
    const int64_t ns = ns0 + int64_t(double(uy_.saat) * 1e9);
    KonumAyar a = ayar; a.boyun = boyunG; if (hafif) a.hedef = 20;
    if (uy_.tamam) {                                     // telefonun söylediği odak ölçülenle uyuşuyorsa onu kullan, değilse ölçüleni
        if (std::fabs(uy_.odak / ayar.odak - 1) > .09f) a.odak = uy_.odak;
        if (uy_.aci != ayar.aci) a.kamera = kameraYonu(uy_.aci);
        if (uy_.kapaliSay) a.kapali = uy_.kapali;
    }
    if (!m_.calisiyor()) {
        // Hareket ederken başlarsa hızı bilemez ve sürüklenebilir: sakin bir an bekle. Eller titrer, gözlük sallanır:
        // aranan heykel gibi durmak değil, başı ya da gövdeyi hareket ettirmemek. 4 saniyede bulunmazsa yine de başla.
        std::lock_guard<std::mutex> l(k_);
        if (!bekNs_) bekNs_ = ns;
        dur_ = aVar_ < SAKIN_A && wBuy_ < SAKIN_W ? dur_ + 1 : 0;
        olc_.kareGeldi(false);
        if (dur_ < 5 && ns - bekNs_ < 4000000000LL) { durum_ = KONUM_KAYIP; kayitBasla('W', ns); yaz(aVar_); yaz(wBuy_); return 0; }
        zorla_ = dur_ < 5; dur_ = 0; basNs_ = ns; bekNs_ = 0;
    } else { std::lock_guard<std::mutex> l(k_); olc_.kareGeldi(true); }
    if (!m_.calisiyor()) { m_ = KonumMotoru(); m_.baslat(a, an.ham, an.sapma, ns, {}); hafifti_ = hafif; }
    if (hafif != hafifti_) { hafifti_ = hafif; m_.hedefKoy(a.hedef); }
    for (const Imu &i : al_) m_.sensor(i.w, i.a, i.ns);
    bool ogren = ns - basNs_ < OGREN;                    // ilk saniye: sensörün kendi hatasını öğrenir, kıpırdarsa baştan
    if (ogren) {
        std::lock_guard<std::mutex> l(k_);
        if (!zorla_ && (aVar_ > SAKIN_A * 1.6f || wBuy_ > SAKIN_W * 1.6f)) { m_ = KonumMotoru(); durum_ = KONUM_KAYIP; return 0; }
    }
    if (hafif && (++atla_ & 1)) return 0;               // hafif ayar: iki karede bir
    KonumDurum d = m_.kare(y, satir, ns, mk, mkN);
    m_.gorulen(goru_);

    std::lock_guard<std::mutex> l(k_);
    olc_.konum(m_.olcum().ms, d == KONUM_KAYIP, m_.olcum().parlaklik, m_.olcum().aday);
    kayitBasla('K', ns); yaz(int(d)); yaz(m_.yer()); yaz(m_.hiz()); yaz(m_.yon()); yaz(m_.jirSapma()); yaz(m_.ivmeSapma()); yaz(m_.odak()); yaz(m_.olcum().ms); yaz(m_.olcum().belirsizlik); yaz(m_.olcum().parlaklik); yaz(m_.olcum().aday); yaz(int(goru_.size()));
    for (const auto &g : goru_) { yaz(g.no); yaz(g.u); yaz(g.v); yaz(uint8_t(g.harita)); }
    float duzelt = 0;
    if (ogren && d == KONUM_IYI) d = KONUM_ISINIYOR;
    if (d == KONUM_IYI) {
        gt_ = an.gozTelefon; bg_ = m_.jirSapma(); ba_ = m_.ivmeSapma();
        Hal h{m_.yon(), m_.yer(), m_.hiz(), m_.zaman()};
        float s = sapmaAcisi(an.goz * tersi(birim(h.q * gt_)));
        // Denetim: insan başı böyle hareket eder mi? Etmezse konum saçmalamıştır; kişiyi evden dışarı sürükleme
        V3 uz = var_ && !ortala_ ? boyun(h, 0) - sifir_ : V3{};
        sakin_ = aVar_ < .02f && wBuy_ < .12f && boy(h.v) > .35f ? sakin_ + 1 : 0;
        if (std::hypot(uz.x, uz.z) > 1.7f || std::fabs(uz.y) > 1.3f || boy(h.v) > 2.5f || sakin_ > 25) {
            m_ = KonumMotoru(); durum_ = KONUM_KAYIP; donus_ = true; var_ = false; ortala_ = true; sakin_ = 0; fark_ = {}; bozukYeni_ = true;
            kayitBasla('B', ns); olc_.bozuldu();
            return 0;
        }
        V3 eski = var_ && durum_ == KONUM_IYI ? dondur(donusten({0, yaw_, 0}), boyun(canli_, 0) - sifir_) + fark_ : son_;
        if (!var_ || ortala_) { yaw_ = s; sifir_ = boyun(h, 0); if (durum_ != KONUM_IYI && !donus_) eski = son_; else eski = donus_ ? son_ : V3{}; var_ = true; ortala_ = false; donus_ = false; }
        else {
            float e = std::remainder(s - yaw_, 6.2831853f);
            if (std::fabs(e) < .35f) duzelt = sikistir(e * .05f, -.0002f, .0002f); else yaw_ = s;    // ortalama ya da baş aşağı dönme olmuş
        }
        V3 kz = dondur(donusten({0, yaw_, 0}), boyun(h, 0) - sifir_);
        iz_[izN_++ % 32] = {ns0, kz + fark_};
        yayinNs_ = h.ns;
        for (const Imu &i : gecmis_) if (i.ns > h.ns && i.ns - h.ns < 200000000) adim(h, i);
        canli_ = h;
        fark_ = eski - dondur(donusten({0, yaw_, 0}), boyun(canli_, 0) - sifir_);
        if (durum_ != KONUM_IYI) farkSn_ = .5f;          // yeniden bulundu: yavaşça otur
    }
    durum_ = d;
    return duzelt;
}
void Hareket::cizim(float dt) {
    std::lock_guard<std::mutex> l(k_);
    olc_.cizim(dt);
    fark_ = fark_ * std::exp(-dt / farkSn_); if (boy(fark_) < .004f) farkSn_ = .1f;
    if (donus_) son_ = son_ * std::exp(-dt / .5f);      // saçmaladıysa başlangıca geri dön, boşlukta kalma
    if (!olc_.istek()) { son_ = son_ * std::exp(-dt / .4f); if (var_) { var_ = false; ortala_ = true; fark_ = {}; } }
}
V3 Hareket::kayma(float ileri) {
    std::lock_guard<std::mutex> l(k_);
    if (olc_.hal() == TelefonOlcumu::ACIK && var_ && durum_ == KONUM_IYI) {
        V3 y = dondur(donusten({0, yaw_, 0}), boyun(canli_, ileri) - sifir_) + fark_;
        if (boy(y) < 2.2f) son_ = y;                     // kaybolursa en son yerde kalır, zıplamaz
    }
    return son_;
}
V3 Hareket::kaymaZamanda(int64_t ns) {
    std::lock_guard<std::mutex> l(k_);
    V3 r = son_; int64_t en = 60000000;
    if (olc_.hal() == TelefonOlcumu::ACIK && durum_ == KONUM_IYI) for (auto &i : iz_) { int64_t f = i.ns > ns ? i.ns - ns : ns - i.ns; if (i.ns && f < en) { en = f; r = i.k; } }
    return r;
}
void Hareket::ortala() { std::lock_guard<std::mutex> l(k_); ortala_ = true; son_ = {}; fark_ = {}; }
