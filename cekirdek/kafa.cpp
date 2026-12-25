#include "kafa.h"

namespace {
const float YERCEKIMI = 9.81f;
const V3 YUKARI{0, 1, 0};
}

// Yatay tutuşta göz eksenlerini telefon eksenlerine çevirir.
// Normal yatay: telefonun üstü sola bakar -> ekranda sağ = -y, ekranda yukarı = +x
Q KafaTakibi::gozdenTelefona() const {
    const float s = std::sqrt(0.5f);
    return ters_ ? Q{0, 0, s, s} : Q{0, 0, -s, s};
}

void KafaTakibi::jiroskop(V3 w, int64_t ns) {
    if (!basladi_) return;
    float dt = jZaman_ ? (ns - jZaman_) * 1e-9f : 0;
    jZaman_ = ns;
    if (dt <= 0) return;
    if (dt > 0.1f) {            // uygulama arkadaydı: boşluğu dönüş sayma
        durSure_ = 0;
        return;
    }
    // Hareketsizken ölçülen ortalama, jiroskobun kendi hatasıdır
    if (boy(w) < 0.05f && boy(w - (durN_ ? durT_ * (1.0f / durN_) : w)) < 0.012f) {
        durT_ = durT_ + w;
        durN_++;
        durSure_ += dt;
        if (durSure_ > 1.0f) {
            V3 ort = durT_ * (1.0f / durN_);
            sapma_ = sapma_ + (ort - sapma_) * 0.5f;
            durT_ = {};
            durN_ = 0;
            durSure_ = 0;
        }
    } else {
        durT_ = {};
        durN_ = 0;
        durSure_ = 0;
    }
    son_ = w - sapma_;
    q_ = birim(q_ * donusten(son_ * dt));
    gecmis_[gSira_].ns = ns;
    gecmis_[gSira_].q = q_;
    gSira_ = (gSira_ + 1) % GECMIS;
}

void KafaTakibi::ivme(V3 a, int64_t ns) {
    float g = boy(a);
    if (g < 1) return;
    V3 yukari = a * (1.0f / g);
    if (!basladi_) {
        q_ = ikiYon(yukari, YUKARI);
        basladi_ = true;
        iZaman_ = ns;
        ters_ = yukari.x < -0.3f;
        ortalaIste_ = true;
    }
    float dt = sikistir((ns - iZaman_) * 1e-9f, 0, 0.1f);
    iZaman_ = ns;
    // Kafa hızlanırken ivme ölçer yanıltır; yalnızca ~1g civarındayken güven
    float guven = sikistir(1 - std::fabs(g - YERCEKIMI) / 1.5f, 0, 1);
    V3 hata = capraz(dondur(q_, yukari), YUKARI);
    q_ = birim(donusten(hata * (0.6f * guven * dt)) * q_);

    // Baş aşağı takılmışsa (1,5 sn sürerse) kendini çevir
    bool simdiTers = yukari.x < -0.6f, simdiDuz = yukari.x > 0.6f;
    if ((simdiTers && !ters_) || (simdiDuz && ters_)) {
        tersSure_ += dt;
        if (tersSure_ > 1.5f) {
            ters_ = !ters_;
            tersSure_ = 0;
            ortalaIste_ = true;
        }
    } else
        tersSure_ = 0;

    if (ortalaIste_) {
        ortalaIste_ = false;
        ortala();
    }
}

void KafaTakibi::ortala() {
    V3 ileri = dondur(q_ * gozdenTelefona(), {0, 0, -1});
    if (ileri.x * ileri.x + ileri.z * ileri.z < 0.04f) {   // neredeyse düz yukarı/aşağı bakıyor
        V3 y = dondur(q_ * gozdenTelefona(), {0, 1, 0});
        ileri = ileri.y < 0 ? y : y * -1.0f;
    }
    onYaw_ = std::atan2(-ileri.x, -ileri.z);
}

Q KafaTakibi::yon(float ileriSn) const {
    return dunyaya(q_ * donusten(son_ * ileriSn));
}

Q KafaTakibi::dunyaya(Q t) const { return birim(donusten(V3{0, -onYaw_, 0}) * t * gozdenTelefona()); }

Q KafaTakibi::yonZamanda(int64_t ns) const { return dunyaya(hamYon(ns)); }
Q KafaTakibi::hamYon(int64_t ns) const {
    Q en = q_;
    int64_t fark = INT64_MAX;
    for (const auto &g : gecmis_) {
        int64_t f = g.ns > ns ? g.ns - ns : ns - g.ns;
        if (g.ns && f < fark) { fark = f; en = g.q; }
    }
    return en;
}
