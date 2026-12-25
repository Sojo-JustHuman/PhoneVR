// El iskeleti: gözlenen 21 noktayı, kemik boyları HİÇ değişmeyen bir ele oturtur.
// Kamera uzaklığı yanlış tahmin etse bile parmaklar uzayıp kısalamaz. Hem el motoru hem çizim kullanır.
#pragma once
#include "el_kemik.h"
struct ElPoz { V3 p[21]; Q q[21]; };           // sağ el uzayında: sol elde x aynalıdır. q[i]: i'den sonraki kemiğin dönüşü

inline Q oturt(const V3 *a, const V3 *b, const float *w, int n, V3 &ma, V3 &mb) {   // Horn: b ~ q*(a-ma)+mb
    float W = 0; ma = mb = {};
    for (int i = 0; i < n; i++) { ma = ma + a[i] * w[i]; mb = mb + b[i] * w[i]; W += w[i]; }
    ma = ma * (1 / W); mb = mb * (1 / W);
    float s[3][3] = {}, k = 1e-9f;
    for (int i = 0; i < n; i++) {
        V3 x = a[i] - ma, y = b[i] - mb; float X[3] = {x.x, x.y, x.z}, Y[3] = {y.x, y.y, y.z};
        for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) s[r][c] += w[i] * X[r] * Y[c];
        k += w[i] * (boy(x) * boy(y));
    }
    // En büyük özdeğerin yönü: kaydırılmış kuvvet yinelemesi
    float N[4][4] = {{s[0][0] + s[1][1] + s[2][2], s[1][2] - s[2][1], s[2][0] - s[0][2], s[0][1] - s[1][0]}, {0, s[0][0] - s[1][1] - s[2][2], s[0][1] + s[1][0], s[2][0] + s[0][2]},
                     {0, 0, -s[0][0] + s[1][1] - s[2][2], s[1][2] + s[2][1]}, {0, 0, 0, -s[0][0] - s[1][1] + s[2][2]}};
    for (int r = 0; r < 4; r++) for (int c = 0; c < r; c++) N[r][c] = N[c][r];
    for (int r = 0; r < 4; r++) N[r][r] += k;
    for (int t = 0; t < 6; t++) {               // karesini ala ala: 2^6 yineleme
        float M[4][4], en = 1e-20f;
        for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) { M[r][c] = 0; for (int j = 0; j < 4; j++) M[r][c] += N[r][j] * N[j][c]; en = std::fmax(en, std::fabs(M[r][c])); }
        for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) N[r][c] = M[r][c] / en;
    }
    int en = 0; for (int r = 1; r < 4; r++) if (N[r][r] > N[en][en]) en = r;
    return birim(Q{N[1][en], N[2][en], N[3][en], N[0][en]});
}

inline void elKur(const V3 *gozlem, bool sag, ElPoz &o, float birlesik = 0) {
    V3 g[21];
    for (int i = 0; i < 21; i++) g[i] = sag ? gozlem[i] : V3{-gozlem[i].x, gozlem[i].y, gozlem[i].z};
    const int av[6] = {0, 5, 9, 13, 17, 1}; const float ag[6] = {1.5f, 1, 1, 1, 1, .3f};
    V3 a[6], b[6], ma, mb;
    for (int i = 0; i < 6; i++) { a[i] = EL_KEMIK[av[i]]; b[i] = g[av[i]]; }
    Q r = oturt(a, b, ag, 6, ma, mb);           // avuç tek parça gibi oturur
    for (int i : av) { o.p[i] = dondur(r, EL_KEMIK[i] - ma) + mb; o.q[i] = r; }
    const V3 avuc = birim(capraz(EL_KEMIK[5] - EL_KEMIK[0], EL_KEMIK[17] - EL_KEMIK[0]));   // avcun baktığı yön
    for (int k : {1, 5, 9, 13, 17}) {
        V3 *p = o.p + k;
        for (int tur = 0; tur < (birlesik > 0 && k < 9 ? 4 : 1); tur++) {
            Q q = r;
            V3 kay = tur ? (g[k + 3] - p[3]) * birlesik : V3{};     // birleşen iki parmağın ucu hedefe değsin
            for (int i = 0; i < 3; i++) {
                V3 kemik = EL_KEMIK[k + i + 1] - EL_KEMIK[k + i], f = dondur(q, birim(kemik));
                V3 y = tur ? birim(p[i + 1] - p[i] + kay * (.5f / 3 * (i + 1))) : birim(g[k + i + 1] - g[k + i]);
                if (i && k > 1) {                   // parmağın son iki eklemi menteşedir: yalnızca avuca doğru, en çok 110 derece
                    V3 ic = dondur(q, avuc); ic = birim(ic - f * nokta(ic, f));
                    float a = sikistir(std::atan2(nokta(y, ic), nokta(y, f)), -.08f, 1.9f);
                    y = f * std::cos(a) + ic * std::sin(a);
                }
                // Her kemik bir öncekinden en kısa dönüşle ayrılır: burulmaz. Boyu hep aynıdır
                q = birim(ikiYon(f, y) * q);
                p[i + 1] = p[i] + y * boy(kemik);
                o.q[k + i] = q;
            }
            o.q[k + 3] = q;
        }
    }
}
