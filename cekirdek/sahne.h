// Oda dosyasının biçimi (OdaKose) ve odayı kuran kod. Odayı yalnızca bilgisayardaki
// araclar/pisir.cpp kurar; telefon hazır oda.ham dosyasını okur.
#pragma once
#include "matematik.h"
#include <cstdint>
#include <vector>

enum Malzeme : uint8_t { DUZ, PARKE, AHSAP, KUMAS, KILIM, TUGLA, ISIKLI, MANZARA };

struct Dortgen {
    V3 p[4];
    float uv[4][2];
    uint8_t renk[3];
    uint8_t malzeme;
    // ışık haritasındaki yeri (piksel)
    int ix = 0, iy = 0, ien = 0, iboy = 0;
};

const int HARITA = 1024, HARITA_BOY = 512; // ışık haritası boyutu
const float PISIRME_ADIMI = 0.028f;      // bir ışık pikseli kaç metre

struct Sahne {
    std::vector<Dortgen> d;
    V3 lamba1, lamba2, ates;             // ışık kaynakları (pişirici kullanır)
};

Sahne odayiKur();                        // sahne.cpp (telefon derlemesine girmez)

// oda.ham içindeki köşe: her dörtgen için art arda 4 tane
struct OdaKose { float p[3]; uint8_t r[4]; float uv[3]; float iv[2]; };
static_assert(sizeof(OdaKose) == 36, "oda.ham bicimi");
