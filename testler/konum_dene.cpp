// konum_cek kaydını motordan geçirir ve gerçek yolla karşılaştırır. konum_dene <kayıt> [yaz]
#include "../cekirdek/konum.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <vector>
int main(int n, char **a) {
    FILE *f = fopen(a[1], "rb"); float ay[2]; if (!f || fread(ay, 4, 2, f) != 2) return 1;
    KonumMotoru m; KonumAyar k; k.odak = ay[0]; k.satirSn = ay[1]; k.kamera = kameraYonu(90); k.kol = {.045f, .030f, -.005f}; k.boyun = dondur(Q{0, 0, -.70710678f, .70710678f}, V3{0, -.065f, .155f});
    auto env = [](const char *e, float v) { const char *z = getenv(e); return z ? float(atof(z)) : v; };       // bilerek yanlış ayar: ODAK, SATIR, GECIK (sn), ATLA (kare), KARART
    k.odak = env("ODAK", k.odak); k.satirSn = env("SATIR", k.satirSn); const double gecik = env("GECIK", 0); const int atla = int(env("ATLA", 1)); const float karart = env("KARART", 1); k.hedef = int(env("HEDEF", 32)); int no = 0; V3 e1, e2; double tit = 0; int titN = 0;
    char c; double t; V3 w, am, p, p0; Q q; std::vector<uint8_t> y(640 * 480); bool ilk = true, haz = false; double top = 0, enk = 0, sms = 0, ems = 0, yol = 0; int say = 0, kay = 0; V3 sonp; std::vector<float> hl;
    struct IM { V3 w, a; int64_t t; }; std::vector<IM> im;
    while (fread(&c, 1, 1, f) == 1 && fread(&t, 8, 1, f) == 1) {
        int64_t ns = int64_t((t + 100) * 1e9);
        if (c == 'I') { if (fread(&w, 12, 1, f) + fread(&am, 12, 1, f) != 2) break; im.push_back({w, am, ns}); haz = true; continue; }
        if (fread(&p, 12, 1, f) + fread(&q, 16, 1, f) + fread(y.data(), y.size(), 1, f) != 3 || !haz) break;
        if (no++ % atla) continue;
        if (karart != 1) for (uint8_t &z : y) z = uint8_t(z * karart);
        ns += int64_t(gecik * 1e9);
        if (ilk) {                                      // başlangıç yönü: gerçeğe 1 derece hatalı eğim (uygulamadaki baş takibi gibi)
            m.baslat(k, birim(donusten({.012f, 0, -.010f}) * q), V3{.002f, -.003f, .0015f}, ns - 30000000, {}); ilk = false; p0 = p; sonp = p;
        }
        for (const IM &z : im) if (z.t <= ns + 5000000) m.sensor(z.w, z.a, z.t);
        im.erase(std::remove_if(im.begin(), im.end(), [&](const IM &z) { return z.t <= ns + 5000000; }), im.end());
        KonumDurum d = m.kare(y.data(), 640, ns); const KonumOlcum &o = m.olcum();
        V3 e = m.yer() - (p - p0); float h = boy(e); if (say > 2) { float z = boy(e - e1 * 2 + e2); if (say > 60) { tit += z * z; titN++; } } e2 = e1; e1 = e; yol += boy(p - sonp); sonp = p;
        sms += o.ms; ems = std::max(ems, double(o.ms)); say++; top += h * h; enk = std::max(enk, double(h)); kay += d == KONUM_KAYIP; hl.push_back(h);
        if (n > 2 && say % 15 == 1) printf("%5.2f sn d%d gercek %6.3f %6.3f %6.3f  bulunan %6.3f %6.3f %6.3f  hata %5.1f cm  iz %2d/%2d harita %3d  +-%.1fcm %4.1f ms f%.0f ba %.2f %.2f %.2f\n", t, d, p.x - p0.x, p.y - p0.y, p.z - p0.z, m.yer().x, m.yer().y, m.yer().z, h * 100, o.izlenen, o.denenen, o.harita, o.belirsizlik * 100, o.ms, m.odak(), m.ivmeSapma().x, m.ivmeSapma().y, m.ivmeSapma().z);
    }
    std::sort(hl.begin(), hl.end());
    printf("%s: yol %.1f m, hata ortalama %.1f cm, %%95 %.1f cm, en cok %.1f cm, son %.1f cm, kayip %d/%d kare, titreme %.2f mm, %.1f ms (en cok %.1f)\n", a[1], yol, std::sqrt(top / say) * 100, hl[hl.size() * 95 / 100] * 100, enk * 100, boy(m.yer() - (p - p0)) * 100, kay, say, std::sqrt(tit / std::max(titN, 1)) * 1000 / 2.45, sms / say, ems);
}
