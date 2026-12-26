// Kişiye özel parmak kuralı. Yöntem Arboris'in "koşul keşfi"nden uyarlandı (github.com/Sojo-JustHuman/Arboris,
// learn/conditions.py ve core/evidence.py): "Bu iki grubu ayıran, henüz bilmediğim koşul ne?"
//
// Arboris kusursuz örnek bekler; kamera ölçümü gürültülüdür. Bu yüzden burada "bütün doğrularda tutsun" yerine
// "iki grupta da en az yanılsın" aranır. Kalan ilkeler aynıdır: okunabilir eşikler, en genel koşul,
// aramada kullanılmamış örneklerle sınama ve kanıtı yetmeyen kuralı kullanmama.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
struct ElOlcu { static const int N = 6; float v[N] = {}; };    // hepsi avuç boyuna oranla
inline const char *elOlcuAdi(int i) { static const char *a[] = {"uc2B", "uc3B", "derinlik", "bas-eklem", "isaret-acik", "bas-kok"}; return a[i]; }
struct ElKural {
    struct Atom { int olcu; bool kucuk; float esik; };
    std::vector<Atom> atom{{0, true, .30f}, {1, true, .36f}}; bool ogrenildi = false;
    bool tutar(const ElOlcu &o, float pay = 0) const { for (const Atom &a : atom) if (a.kucuk ? o.v[a.olcu] > a.esik + pay : o.v[a.olcu] < a.esik - pay) return false; return true; }
    // 0 uzak .. 1 birleşik: çizim için
    float yakinlik(const ElOlcu &o) const { float en = 1; for (const Atom &a : atom) { float f = a.kucuk ? o.v[a.olcu] - a.esik : a.esik - o.v[a.olcu]; en = std::fmin(en, 1 - f / .32f); } return en < 0 ? 0 : en > 1 ? 1 : en; }
    std::string yaz() const { std::string s = std::to_string(atom.size()); char b[40]; for (const Atom &a : atom) { snprintf(b, sizeof b, " %d %d %.3f", a.olcu, int(a.kucuk), double(a.esik)); s += b; } return s; }
    bool oku(const char *s) { int n = 0, k = 0; if (sscanf(s, "%d%n", &n, &k) != 1 || n < 1 || n > 4) return false; s += k; std::vector<Atom> y; for (int i = 0; i < n; i++) { int o, c; float e; if (sscanf(s, "%d %d %f%n", &o, &c, &e, &k) != 3 || o < 0 || o >= ElOlcu::N) return false; s += k; y.push_back({o, c != 0, e}); } atom = y; ogrenildi = true; return true; }
};
struct ElOrnek { ElOlcu o; bool birlesik; };
inline float wilsonAlt(float basari, float n) { if (n <= 0) return 0; const float z = 1.96f, p = basari / n, d = 1 + z * z / n; return std::fmax(0, (p + z * z / (2 * n) - z * std::sqrt(p * (1 - p) / n + z * z / (4 * n * n))) / d); }
inline float dengeliDogruluk(const ElKural &k, const std::vector<ElOrnek> &e) { float d[2] = {}, n[2] = {}; for (const ElOrnek &x : e) { n[x.birlesik]++; d[x.birlesik] += k.tutar(x.o) == x.birlesik; } return n[0] && n[1] ? (d[0] / n[0] + d[1] / n[1]) / 2 : 0; }
struct ElOgrenme { ElKural kural; bool kabul = false; float yeni = 0, hazir = 0, alt = 0; };
inline ElOgrenme elKuralOgren(const std::vector<ElOrnek> &egitim, const std::vector<ElOrnek> &sinama) {
    ElOgrenme s; ElKural k; k.atom.clear(); float en = .5f;
    for (int tur = 0; tur < 3; tur++) {
        ElKural::Atom iyi{-1, true, 0}; float iyiD = en + (tur ? .012f : 0);
        for (int f = 0; f < ElOlcu::N; f++) {
            std::vector<float> v; for (const ElOrnek &e : egitim) v.push_back(e.o.v[f]); std::sort(v.begin(), v.end()); if (v.size() < 20) return s;
            for (int i = 1; i < 48; i++) { float m = v[size_t(i) * v.size() / 48]; for (bool kucuk : {true, false}) { ElKural d = k; d.atom.push_back({f, kucuk, m}); float x = dengeliDogruluk(d, egitim); if (x > iyiD) { iyiD = x; iyi = {f, kucuk, m}; } } }
        }
        if (iyi.olcu < 0) break;
        k.atom.push_back(iyi); en = iyiD;
    }
    if (k.atom.empty()) return s;
    for (ElKural::Atom &a : k.atom) {                       // en genel koşul: aynı başarıyı veren aralığın ortası
        float bas = a.esik, alt = bas, ust = bas; for (float d = 0; d < .4f; d += .01f) { a.esik = bas + d; if (dengeliDogruluk(k, egitim) < en - .006f) break; ust = a.esik; } for (float d = 0; d < .4f; d += .01f) { a.esik = bas - d; if (dengeliDogruluk(k, egitim) < en - .006f) break; alt = a.esik; } a.esik = (alt + ust) / 2;
    }
    s.kural = k; s.kural.ogrenildi = true; s.yeni = dengeliDogruluk(k, sinama); s.hazir = dengeliDogruluk(ElKural(), sinama);
    float d = 0; for (const ElOrnek &e : sinama) d += k.tutar(e.o) == e.birlesik; s.alt = wilsonAlt(d, float(sinama.size()));
    s.kabul = s.alt > .80f && s.yeni >= s.hazir + .01f;      // kanıtı yetmeyen ya da hazırdan iyi olmayan kural kullanılmaz
    return s;
}
