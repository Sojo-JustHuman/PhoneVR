// H.264 başlık düzeltmesi. Sıkıştırıcı "kareler sıra değiştirmez" demezse telefonun çözücüsü birkaç kareyi
// boşuna bekletir. Başlığa (SPS) bu bilgi eklenir: çözücü her kareyi geldiği an gösterir.
#pragma once
#include <cstdint>
#include <vector>
namespace ag {
namespace h264i {
struct Oku { const std::vector<uint8_t> &b; size_t i = 0; bool ol = true; uint32_t bit() { if (i >= b.size() * 8) { ol = false; return 0; } uint32_t v = b[i / 8] >> (7 - i % 8) & 1; i++; return v; } uint32_t n(int k) { uint32_t v = 0; while (k--) v = v << 1 | bit(); return v; } uint32_t ue() { int z = 0; while (ol && !bit()) if (++z > 31) { ol = false; return 0; } return (1u << z) - 1 + n(z); } };
struct Yaz { std::vector<uint8_t> b; size_t i = 0; void bit(uint32_t v) { if (i % 8 == 0) b.push_back(0); if (v) b.back() |= uint8_t(128 >> (i % 8)); i++; } void n(uint32_t v, int k) { while (k--) bit(v >> k & 1); } void ue(uint32_t v) { v++; int k = 31; while (!(v >> k)) k--; for (int j = 0; j < k; j++) bit(0); n(v, k + 1); } };
}
// SPS gövdesini (0x67'den sonrası dahil, kaçış baytları çıkarılmış) düzeltir; tanımadığı bir şey görürse olduğu gibi bırakır
inline std::vector<uint8_t> spsDuzelt(const std::vector<uint8_t> &g) {
    using namespace h264i; Oku o{g}; Yaz y;
    auto n = [&](int k) { uint32_t v = o.n(k); y.n(v, k); return v; }; auto ue = [&] { uint32_t v = o.ue(); y.ue(v); return v; };
    n(8); uint32_t pro = n(8); n(16); ue();
    if (pro == 100 || pro == 110 || pro == 122 || pro == 244 || pro == 44 || pro == 83 || pro == 86 || pro == 118 || pro == 128) { if (ue() == 3) n(1); ue(); ue(); n(1); if (n(1)) return g; }
    ue(); uint32_t poc = ue(); if (poc == 0) ue(); else if (poc == 1) { n(1); ue(); ue(); uint32_t k = ue(); if (k > 255) return g; while (k--) ue(); }
    uint32_t ref = ue(); n(1); ue(); ue(); if (!n(1)) n(1); n(1); if (n(1)) { ue(); ue(); ue(); ue(); }
    uint32_t vui = o.bit(); y.bit(1);
    if (vui) {
        if (n(1)) if (n(8) == 255) n(32);
        if (n(1)) n(1);
        if (n(1)) { n(4); if (n(1)) n(24); }
        if (n(1)) { ue(); ue(); }
        if (n(1)) { n(32); n(32); n(1); }
        bool h = false; for (int t = 0; t < 2; t++) if (n(1)) { h = true; uint32_t k = ue(); if (k > 31) return g; n(8); for (uint32_t i = 0; i <= k; i++) { ue(); ue(); n(1); } n(20); }
        if (h) n(1);
        n(1); o.bit();
    } else y.n(0, 8);                                       // hiçbir ek bilgi yok (oran, tarama, renk, konum, zaman, nal, vcl, pic_struct)
    if (!o.ol) return g;
    y.bit(1); y.bit(1); y.ue(0); y.ue(0); y.ue(16); y.ue(16); y.ue(0); y.ue(ref);   // sıra değişimi 0, tampon = başvuru sayısı
    y.bit(1);
    return y.b;
}
// Bir karenin (Annex B) içindeki SPS'leri düzeltir
inline std::vector<uint8_t> kareDuzelt(const uint8_t *p, size_t n) {
    std::vector<uint8_t> o; o.reserve(n + 32);
    auto bas = [&](size_t i) { for (; i + 3 <= n; i++) if (!p[i] && !p[i + 1] && p[i + 2] == 1) return i; return n; };
    size_t i = bas(0); if (i == n) return {p, p + n};
    while (i < n) {
        size_t s = i + 3, e = bas(s), son = e; if (e < n && e > s && !p[e - 1]) son = e - 1;
        o.insert(o.end(), {0, 0, 0, 1});
        if (s < son && (p[s] & 31) == 7) {
            std::vector<uint8_t> g; for (size_t j = s; j < son; j++) { if (j >= s + 2 && p[j] == 3 && !p[j - 1] && !p[j - 2]) continue; g.push_back(p[j]); }
            g = spsDuzelt(g); int sifir = 0; for (uint8_t b : g) { if (sifir >= 2 && b <= 3) { o.push_back(3); sifir = 0; } o.push_back(b); sifir = b ? 0 : sifir + 1; }
        } else o.insert(o.end(), p + s, p + son);
        i = e;
    }
    return o;
}
}
