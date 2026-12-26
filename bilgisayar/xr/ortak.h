// Oyunun içindeki VR sistemi (avuc_xr.dll) ile Avuç Bilgisayar programı arasındaki ortak bellek.
#pragma once
#include <cstdint>
#include <windows.h>
const wchar_t ORTAK_AD[] = L"Local\\AvucXR", ORTAK_OLAY[] = L"Local\\AvucXR_Kare";
const uint32_t ORTAK_SIHIR = 0x31525641, ORTAK_SURUM = 1;
struct XrPoz { float p[3], q[4]; };                       // yer (m), dönüş (x y z w); x sağ, y yukarı, -z ileri, yer = 0
struct XrEl { uint32_t var; XrPoz tutus, isaret; float tetik, kavra; };
struct XrDurum { uint32_t no, bagli; XrPoz bas; float fov[2][4]; XrEl el[2]; };      // fov: sol sağ alt üst tanjantları (hepsi pozitif)
struct XrKare { uint32_t no; float q[4]; float p[3]; float fov[2][4]; };
struct Ortak {
    uint32_t sihir, surum;
    volatile LONG sira; XrDurum durum;                    // program -> oyun. sira tekken yazılıyor
    volatile LONG cik;                                    // program oyunun kapanmasını istiyor
    // oyun -> program
    volatile LONG pid, nesil, son;                        // son: hazır dokunun sırası (0..2), -1 yok
    volatile LONGLONG sonQpc; volatile LONG kareSay; LUID kart; uint32_t en, boy; XrKare kare[3];
    char ad[128]; volatile LONG titreSira[2]; float titre[2]; uint32_t titreMs[2];
};
inline void ortakYaz(Ortak *o, const XrDurum &d) { InterlockedIncrement(&o->sira); MemoryBarrier(); o->durum = d; MemoryBarrier(); InterlockedIncrement(&o->sira); }
inline XrDurum ortakOku(const Ortak *o) { XrDurum d; for (int i = 0;; i++) { LONG a = o->sira; MemoryBarrier(); d = o->durum; MemoryBarrier(); if ((a == o->sira && !(a & 1)) || i > 1000) return d; YieldProcessor(); } }
inline Ortak *ortakAc(HANDLE &h) {
    h = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Ortak), ORTAK_AD); if (!h) return nullptr;
    bool yeni = GetLastError() != ERROR_ALREADY_EXISTS; Ortak *o = static_cast<Ortak *>(MapViewOfFile(h, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Ortak))); if (o && yeni) { o->son = -1; o->surum = ORTAK_SURUM; o->sihir = ORTAK_SIHIR; } return o;
}
inline void dokuAdi(wchar_t *b, LONG nesil, int i) { wsprintfW(b, L"Local\\AvucXR_D%ld_%d", nesil, i); }
