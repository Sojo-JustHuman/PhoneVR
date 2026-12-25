#include "hareket.h"
#include <algorithm>
namespace {
const V3 GOZ{0, .01f, .075f};           // telefonun ortasından iki gözün ortasına (göz eksenlerinde)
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
void Hareket::jiroskop(V3 w, int64_t ns) {
    std::lock_guard<std::mutex> l(k_);
    olc_.sensor();
    if (!ivmeVar_) return;
    Imu i{w, sonIvme_, ns};
    if (olc_.istek()) { kuyruk_.push_back(i); if (kuyruk_.size() > 400) kuyruk_.erase(kuyruk_.begin(), kuyruk_.begin() + 200); }
    gecmis_.push_back(i); if (gecmis_.size() > 400) gecmis_.erase(gecmis_.begin(), gecmis_.begin() + 200);
    if (var_ && durum_ == KONUM_IYI) adim(canli_, i);
}

float Hareket::kare(const uint8_t *y, int satir, int64_t ns, const KonumAyar &ayar, const An &an, const float (*mk)[3], int mkN) {
    bool hafif;
    {
        std::lock_guard<std::mutex> l(k_);
        if (!olc_.istek()) { if (m_.calisiyor()) m_ = KonumMotoru(); kuyruk_.clear(); durum_ = KONUM_YOK; return 0; }
        hafif = olc_.hafif(); al_.swap(kuyruk_); kuyruk_.clear();
    }
    KonumAyar a = ayar; a.boyun = dondur(an.gozTelefon, GOZ - BOYUN); if (hafif) a.hedef = 20;
    if (!m_.calisiyor() || hafif != hafifti_) {
        V3 yer = m_.calisiyor() ? m_.yer() : V3{};
        m_ = KonumMotoru(); m_.baslat(a, an.ham, an.sapma, ns, yer); hafifti_ = hafif;
    }
    for (const Imu &i : al_) m_.sensor(i.w, i.a, i.ns);
    if (hafif && (++atla_ & 1)) return 0;               // hafif ayar: iki karede bir
    KonumDurum d = m_.kare(y, satir, ns, mk, mkN);

    std::lock_guard<std::mutex> l(k_);
    olc_.konum(m_.olcum().ms, d == KONUM_KAYIP, m_.olcum().parlaklik, m_.olcum().aday);
    float duzelt = 0;
    if (d == KONUM_IYI) {
        gt_ = an.gozTelefon; bg_ = m_.jirSapma(); ba_ = m_.ivmeSapma();
        Hal h{m_.yon(), m_.yer(), m_.hiz(), m_.zaman()};
        float s = sapmaAcisi(an.goz * tersi(birim(h.q * gt_)));
        V3 eski = var_ && durum_ == KONUM_IYI ? dondur(donusten({0, yaw_, 0}), boyun(canli_, 0) - sifir_) + fark_ : son_;
        if (!var_ || ortala_) { yaw_ = s; sifir_ = boyun(h, 0); var_ = true; ortala_ = false; if (durum_ != KONUM_IYI) eski = son_; else eski = {}; }
        else {
            float e = std::remainder(s - yaw_, 6.2831853f);
            if (std::fabs(e) < .35f) duzelt = sikistir(e * .05f, -.0002f, .0002f); else yaw_ = s;    // ortalama ya da baş aşağı dönme olmuş
        }
        V3 kz = dondur(donusten({0, yaw_, 0}), boyun(h, 0) - sifir_);
        iz_[izN_++ % 32] = {h.ns, kz + fark_};
        for (const Imu &i : gecmis_) if (i.ns > h.ns) adim(h, i);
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
    if (!olc_.istek()) { son_ = son_ * std::exp(-dt / .4f); if (var_) { var_ = false; ortala_ = true; fark_ = {}; } }
}
V3 Hareket::kayma(float ileri) {
    std::lock_guard<std::mutex> l(k_);
    if (olc_.hal() == TelefonOlcumu::ACIK && var_ && durum_ == KONUM_IYI) {
        V3 y = dondur(donusten({0, yaw_, 0}), boyun(canli_, ileri) - sifir_) + fark_;
        if (boy(y) < 6) son_ = y;                        // kaybolursa en son yerde kalır, zıplamaz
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
