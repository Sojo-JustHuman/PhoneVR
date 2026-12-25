// Dokular kodla üretilir: dışarıdan resim dosyası (ve lisansı) gerekmez.
#pragma once
#include <cstdint>
#include <vector>
const int DOKU = 512;        // malzeme dokularının kenarı
const int DOKU_KAT = 6;      // DUZ..TUGLA
const int MANZARA_EN = 1024, MANZARA_BOY = 512;
std::vector<uint8_t> malzemeDokulari();                 // RGB, DOKU_KAT katman
std::vector<uint8_t> manzaraDokulari();                 // RGB, 3 katman: gündüz, akşam, gece
