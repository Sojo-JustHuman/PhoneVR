// Kamera-sensör uyum ölçümünü dener: uyum_dene <kayıt>  (SAAT, ODAK, KARTON, ACI ile bilerek bozulur)
#include "../cekirdek/ayarla.h"
#include "../cekirdek/konum.h"
#include <cstdio>
#include <cstdlib>
int main(int, char **a) {
    FILE *f = fopen(a[1], "rb"); float ay[2]; if (!f || fread(ay, 4, 2, f) != 2) return 1;
    auto env = [](const char *e, double v) { const char *z = getenv(e); return z ? atof(z) : v; };
    UyumOlcer u; u.basla(640, 480, ay[0] * float(env("ODAK", 1)), int(env("ACI", 90)), ay[1], dondur(Q{0, 0, -.70710678f, .70710678f}, V3{0, .065f, -.155f}));
    char c; double t; V3 w, am, p; Q q; std::vector<uint8_t> y(640 * 480); const bool K = env("KARTON", 0) > 0;
    while (fread(&c, 1, 1, f) == 1 && fread(&t, 8, 1, f) == 1) {
        if (c == 'I') { if (fread(&w, 12, 1, f) + fread(&am, 12, 1, f) != 2) break; u.jiroskop(w, int64_t((t + 100) * 1e9)); continue; }
        if (fread(&p, 12, 1, f) + fread(&q, 16, 1, f) + fread(y.data(), y.size(), 1, f) != 3) break;
        if (K) for (int j = 0; j < 480; j++) for (int i = 0; i < 640; i++) { bool ic = i > 90 + 14 * ((j / 37) % 3) && i < 600 - 11 * ((j / 29) % 4) && j < 440 - 9 * ((i / 41) % 3); if (!ic) y[size_t(j * 640 + i)] = uint8_t(70 + 60 * ((i / 23 + j / 31) & 1)); }
        if (u.kare(y.data(), 640, int64_t((t + 100 + env("SAAT", 0)) * 1e9))) break;
    }
    const Uyum &s = u.sonuc();
    printf("%s: %s t=%.1f sn, saat %+.1f ms, odak %.0f, aci %d, hata %.2f, kapali %d/%d\n", a[1], s.iyi ? "IYI" : "KOTU", t, s.saat * 1000, s.odak, s.aci, s.hata, s.kapaliSay, Uyum::GX * Uyum::GY);
}
