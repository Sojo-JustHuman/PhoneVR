// Gözlük (mercek) profili ve bozulma düzeltmesi. Labo, Cardboard ya da başka bir
// karton gözlük: hepsi bu birkaç sayıyla tarif edilir.
#pragma once
#include "matematik.h"
#include <vector>

struct GozlukProfili {
    float mercekAraligi = 0.063f;   // iki merceğin merkezleri arası (m)
    float ekranUzakligi = 0.042f;   // ekran ile mercek arası (m); büyüdükçe görüntü küçülür
    float dikeyKayma = 0.0f;        // mercek merkezi ekran ortasından ne kadar yukarıda (m)
    float egrilik = 1.0f;           // bozulma düzeltmesinin gücü (0 = yok)
    float k1 = 0.34f, k2 = 0.55f;   // merceğin bozulma katsayıları

    // Ekrandaki noktanın (tanjant cinsinden yarıçap) mercekten görüldüğü yer
    float boz(float r) const {
        float r2 = r * r;
        return r * (1 + egrilik * (k1 * r2 + k2 * r2 * r2));
    }
};

struct Gorus { float sol, sag, alt, ust; };      // tanjantlar, hepsi pozitif

struct EkranBilgisi {
    int en = 0, boy = 0;            // piksel (yatay)
    float enM = 0.15f, boyM = 0.07f; // metre
};

const float EN_GENIS = 1.2f;        // tan(50°): bundan ötesini mercek zaten göstermez

inline Gorus gozGorusu(const GozlukProfili &g, const EkranBilgisi &e, int goz) {
    float yari = g.mercekAraligi / 2, d = g.ekranUzakligi;
    auto t = [&](float m) { return std::fmin(g.boz(std::fmax(m, 0.004f) / d), EN_GENIS); };
    float ic = t(yari), dis = t(e.enM / 2 - yari);
    float ust = t(e.boyM / 2 - g.dikeyKayma), alt = t(e.boyM / 2 + g.dikeyKayma);
    return goz == 0 ? Gorus{dis, ic, alt, ust} : Gorus{ic, dis, alt, ust};
}

// Bir göz için ekrana serilecek ağ: x,y (kırpma uzayı), u,v (göz dokusu)
inline void bozulmaAgi(const GozlukProfili &g, const EkranBilgisi &e, int goz, int n,
                       std::vector<float> &v) {
    Gorus gr = gozGorusu(g, e, goz);
    float merkez = (goz == 0 ? -1 : 1) * g.mercekAraligi / 2;
    v.clear();
    for (int j = 0; j <= n; j++)
        for (int i = 0; i <= n; i++) {
            float sx = (goz == 0 ? -1.0f : 0.0f) + float(i) / n;     // -1..0 ya da 0..1
            float sy = -1 + 2.0f * j / n;
            float tx = (sx * e.enM / 2 - merkez) / g.ekranUzakligi;
            float ty = (sy * e.boyM / 2 - g.dikeyKayma) / g.ekranUzakligi;
            float r = std::sqrt(tx * tx + ty * ty);
            float k = r > 1e-5f ? g.boz(r) / r : 1;
            v.insert(v.end(), {sx, sy, (tx * k + gr.sol) / (gr.sol + gr.sag),
                               (ty * k + gr.alt) / (gr.alt + gr.ust)});
        }
}
