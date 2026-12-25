#include "konum.h"
#include <algorithm>
#include <chrono>
#include <cstring>

namespace {
const V3 YERCEKIMI{0, -9.80665f, 0};
// Sensör gürültüsü (telefon sınıfı, bilerek bol)
#ifndef ESIK
#define ESIK 11
#endif
const double GJ = 2.5e-3, GI = 3.5e-2, GBG = 6e-5, GBA = 8e-4;
struct M3 { double m[3][3]; };
M3 matris(Q q) {
    double x = q.x, y = q.y, z = q.z, w = q.w;
    return {{{1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)},
             {2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)},
             {2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)}}};
}
M3 sap(V3 v) { return {{{0, -v.z, v.y}, {v.z, 0, -v.x}, {-v.y, v.x, 0}}}; }
M3 carp(const M3 &a, const M3 &b) {
    M3 r;
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) r.m[i][j] = a.m[i][0] * b.m[0][j] + a.m[i][1] * b.m[1][j] + a.m[i][2] * b.m[2][j];
    return r;
}
M3 dev(const M3 &a) { M3 r; for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) r.m[i][j] = a.m[j][i]; return r; }
inline float ornek(const uint8_t *p, int en, float x, float y) {      // çift doğrusal
    int X = int(x), Y = int(y); float a = x - float(X), b = y - float(Y); const uint8_t *q = p + Y * en + X;
    return (float(q[0]) * (1 - a) + float(q[1]) * a) * (1 - b) + (float(q[en]) * (1 - a) + float(q[en + 1]) * a) * b;
}
}

Q kameraYonu(int aci) {
    float t = float(aci) * .0174532925f, c = std::round(std::cos(t)), s = std::round(std::sin(t));
    // Sütunlar: kameranın x, y, z eksenlerinin telefondaki yönleri
    float m[3][3] = {{c, -s, 0}, {-s, -c, 0}, {0, 0, -1}};
    Q q;                                                              // iz = -1: 180 derecelik dönüş ailesi
    int i = m[0][0] >= m[1][1] ? 0 : 1, j = 1 - i;
    float r = std::sqrt(std::fmax(0, 1 + m[i][i] - m[j][j] - m[2][2])), k = .5f / r, v[3] = {};
    v[i] = r / 2; v[j] = (m[j][i] + m[i][j]) * k; v[2] = (m[2][i] + m[i][2]) * k;
    q = {v[0], v[1], v[2], (m[(i + 2) % 3][(i + 1) % 3] - m[(i + 1) % 3][(i + 2) % 3]) * k};
    return birim(q);
}

void KonumMotoru::baslat(const KonumAyar &a, Q govde, V3 sapma, int64_t ns, V3 yer) {
    a_ = a; q_ = govde; bg_ = sapma; p_ = yer; ba_ = {}; kol_ = a.kol; kq_ = a.kamera; f_ = a.odak; td_ = 0;
    for (int s = 0; s < 3; s++) r_[s] = {a.en >> s, a.boy >> s, std::vector<uint8_t>(size_t(a.en >> s) * size_t(a.boy >> s))};
    P_.assign(size_t(ENCOK) * ENCOK, 0);
    if (a.kapali) kapali_.assign(a.kapali, a.kapali + 32 * 24); a_.kapali = nullptr;
    basladi_ = true;
    n_ = TABAN;
    const double s[8] = {0, 0, 0, .010, .18, .025, .012, 0};
    for (int i = 9; i < 21; i++) P(i, i) = s[i / 3] * s[i / 3];
    P(21, 21) = a.odak * .02 * a.odak * .02; P(22, 22) = .006 * .006;
    sifirla(ns);
}
// Haritayı boşalt; ölçülmüş kalibrasyon (sapmalar, odak, kamera yeri) kalır
void KonumMotoru::sifirla(int64_t ns) {
    no_.clear(); kl_.clear(); duzNs_ = ns; n_ = TABAN; v_ = {}; t_ = ns;
    for (int i = 0; i < 9; i++) for (int j = 0; j < TABAN; j++) P(i, j) = P(j, i) = 0;
    const double s[3] = {.035, 1e-3, kareNo_ && durVa_ > .1f ? .7 : .15};   // hareket ederken yeniden başlıyorsa hız belirsizdir
    for (int i = 0; i < 9; i++) P(i, i) = s[i / 3] * s[i / 3];
    memset(Fi_, 0, sizeof Fi_); memset(Qi_, 0, sizeof Qi_); for (int i = 0; i < 9; i++) Fi_[i][i] = 1;
    sureI_ = 0; iyiKare_ = kotuKare_ = 0; bekle_.clear(); durum_ = KONUM_ISINIYOR;
}

void KonumMotoru::sensor(V3 w, V3 a, int64_t ns) { if (basladi_ && (bekle_.empty() || ns > bekle_.back().ns)) bekle_.push_back({w, a, ns}); }

// Durumu bir sensör adımı ilerlet; belirsizliğin geçişini biriktir (P'ye karede bir kez uygulanır)
void KonumMotoru::ilerle(V3 wm, V3 am, float dt) {
    V3 w = wm - bg_, a = am - ba_; Q orta = birim(q_ * donusten(w * (dt * .5f)));
    V3 aw = dondur(orta, a) + YERCEKIMI;
    M3 R = matris(orta), A = carp(R, sap(a)), E = matris(donusten(w * -dt));
    p_ = p_ + v_ * dt + aw * (.5f * dt * dt); v_ = v_ + aw * dt; q_ = birim(q_ * donusten(w * dt)); w_ = w;
    double Y[9][15];                                     // sıra: açı 0, yer 3, hız 6, jir. sapma 9, ivme sapma 12
    for (int c = 0; c < 15; c++) for (int r = 0; r < 3; r++) {
        double ta = 0, tv = 0;
        for (int k = 0; k < 3; k++) { ta += E.m[r][k] * Fi_[k][c]; tv += A.m[r][k] * Fi_[k][c]; }
        Y[r][c] = ta - (c == 9 + r ? dt : 0);
        Y[6 + r][c] = Fi_[6 + r][c] - tv * dt - (c >= 12 ? R.m[r][c - 12] * dt : 0);
        Y[3 + r][c] = Fi_[3 + r][c] + (Fi_[6 + r][c] + Y[6 + r][c]) * .5 * dt;
    }
    memcpy(Fi_, Y, sizeof Y);
    double F[9][9] = {}, T[9][9];
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) { F[i][j] = E.m[i][j]; F[6 + i][j] = -A.m[i][j] * dt; F[3 + i][j] = -A.m[i][j] * dt * dt * .5; F[3 + i][3 + j] = F[6 + i][6 + j] = i == j; F[3 + i][6 + j] = i == j ? dt : 0; }
    for (int i = 0; i < 9; i++) for (int j = 0; j < 9; j++) { T[i][j] = 0; for (int k = 0; k < 9; k++) T[i][j] += F[i][k] * Qi_[k][j]; }
    for (int i = 0; i < 9; i++) for (int j = 0; j < 9; j++) { Qi_[i][j] = 0; for (int k = 0; k < 9; k++) Qi_[i][j] += T[i][k] * F[j][k]; }
    for (int i = 0; i < 3; i++) { Qi_[i][i] += GJ * GJ * dt; Qi_[6 + i][6 + i] += GI * GI * dt; Qi_[3 + i][3 + i] += 1e-7 * dt; }
    sureI_ += dt;
}
void KonumMotoru::kovaryansIlerle() {
    std::vector<double> T(size_t(9 * n_));
    for (int i = 0; i < 9; i++) for (int k = 0; k < 15; k++) { double f = Fi_[i][k]; if (f != 0) { const double *s = &P(k, 0); double *d = &T[size_t(i * n_)]; for (int j = 0; j < n_; j++) d[j] += f * s[j]; } }
    double U[9][9];
    for (int i = 0; i < 9; i++) for (int j = 0; j < 9; j++) { U[i][j] = Qi_[i][j]; for (int k = 0; k < 15; k++) U[i][j] += T[size_t(i * n_ + k)] * Fi_[j][k]; }
    for (int i = 0; i < 9; i++) for (int j = 9; j < n_; j++) P(i, j) = P(j, i) = T[size_t(i * n_ + j)];
    for (int i = 0; i < 9; i++) for (int j = 0; j < 9; j++) P(i, j) = .5 * (U[i][j] + U[j][i]);
    for (int i = 0; i < 3; i++) { P(9 + i, 9 + i) += GBG * GBG * sureI_; P(12 + i, 12 + i) += GBA * GBA * sureI_; }
    P(21, 21) += 1e-3 * sureI_;
    memset(Fi_, 0, sizeof Fi_); memset(Qi_, 0, sizeof Qi_); for (int i = 0; i < 9; i++) Fi_[i][i] = 1;
    sureI_ = 0;
}

// Görüntünün o satırı çekilirken kamera neredeydi? (Telefon kamerası satır satır çeker)
void KonumMotoru::anKamera(Q q0, V3 p, V3 w, V3 v, float satir, Q &cq, V3 &cp) const {
    float d = float(td_) + (satir / float(a_.boy) - .5f) * a_.satirSn;
    Q q = birim(q0 * donusten(w * d));
    cp = p + v * d + dondur(q, kol_);
    cq = birim(q * kq_);
}
// X noktasının görüntüdeki yeri ve türevleri
bool KonumMotoru::izdusum(Q q0, V3 p, V3 w, V3 v, V3 X, float satir, float &u, float &vv, Turev *t) const {
    float d = float(td_) + (satir / float(a_.boy) - .5f) * a_.satirSn;
    Q q = birim(q0 * donusten(w * d));
    V3 b = dondur(tersi(q), X - p - v * d), c = dondur(tersi(kq_), b - kol_);
    if (!(c.z > .08f)) return false;
    double iz = 1 / double(c.z), x = c.x * iz, y = c.y * iz;
    u = float(f_ * x) + float(a_.en) * .5f; vv = float(f_ * y) + float(a_.boy) * .5f;
    if (!t) return true;
    M3 Rt = dev(matris(q)), Ct = dev(matris(kq_)), Sb = sap(b), Sc = sap(c);
    V3 dtd = capraz(b, w) - dondur(tersi(q), v); double td[3] = {dtd.x, dtd.y, dtd.z};
    double J[2][3] = {{f_ * iz, 0, -f_ * x * iz}, {0, f_ * iz, -f_ * y * iz}};
    memset(t, 0, sizeof *t);
    for (int i = 0; i < 2; i++) {
        double B[3] = {};
        for (int j = 0; j < 3; j++) for (int k = 0; k < 3; k++) { B[j] += J[i][k] * Ct.m[k][j]; t->K[i][3 + j] += J[i][k] * Sc.m[k][j]; }
        for (int j = 0; j < 3; j++) {
            for (int k = 0; k < 3; k++) { t->T[i][j] += B[k] * Sb.m[k][j]; t->X[i][j] += B[k] * Rt.m[k][j]; }
            t->Y[i][j] = -t->X[i][j]; t->K[i][j] = -B[j]; t->K[i][7] += B[j] * td[j];
        }
        t->K[i][6] = i ? y : x;
    }
    return true;
}

void KonumMotoru::uygula(const double *d) {
    auto v = [&](int i) { return V3{float(d[i]), float(d[i + 1]), float(d[i + 2])}; };
    q_ = birim(q_ * donusten(v(0))); p_ = p_ + v(3); v_ = v_ + v(6); bg_ = bg_ + v(9); ba_ = ba_ + v(12); kol_ = kol_ + v(15);
    kq_ = birim(kq_ * donusten(v(18))); f_ += d[21]; td_ += d[22]; w_ = w_ - v(9);
    for (size_t i = 0; i < kl_.size(); i++) { int y = TABAN + 6 * int(i); kl_[i].q = birim(kl_[i].q * donusten(v(y))); kl_[i].p = kl_[i].p + v(y + 3); }
    for (Nokta &o : no_) if (o.yer >= 0) o.X = o.X + v(o.yer);
}
// Haritadaki bir noktanın bugünkü görüntüsüyle düzeltme (2 satır)
bool KonumMotoru::duzelt1(Nokta &o, float gu, float gv) {
    Turev t; float u, v;
    if (!izdusum(q_, p_, w_, v_, o.X, gv, u, v, &t)) return false;
    double h[2][17]; int ix[17];
    for (int j = 0; j < 6; j++) ix[j] = j;
    for (int j = 0; j < 8; j++) ix[6 + j] = 15 + j;
    for (int j = 0; j < 3; j++) ix[14 + j] = o.yer + j;
    for (int i = 0; i < 2; i++) { memcpy(h[i], t.T[i], 24); memcpy(h[i] + 3, t.Y[i], 24); memcpy(h[i] + 6, t.K[i], 64); memcpy(h[i] + 14, t.X[i], 24); }
    static thread_local std::vector<double> G, K, dx; G.assign(size_t(2 * n_), 0); K.resize(size_t(2 * n_)); dx.resize(size_t(n_));
    double r[2] = {gu - u, gv - v}, S[2][2] = {};
    for (int i = 0; i < 2; i++) { double *g = &G[size_t(i * n_)]; for (int k = 0; k < 17; k++) { double x = h[i][k]; const double *s = &P(ix[k], 0); for (int j = 0; j < n_; j++) g[j] += x * s[j]; } }
    for (int i = 0; i < 2; i++) for (int j = 0; j < 2; j++) for (int k = 0; k < 17; k++) S[i][j] += G[size_t(i * n_ + ix[k])] * h[j][k];
    const double R0 = 1.2 * 1.2;
    auto ters = [&](double R, double &a, double &b, double &c) { double p = S[0][0] + R, q = S[1][1] + R, d = p * q - S[0][1] * S[0][1]; a = q / d; b = -S[0][1] / d; c = p / d; };
    double a, b, c; ters(R0, a, b, c);
    double ki = a * r[0] * r[0] + 2 * b * r[0] * r[1] + c * r[1] * r[1];
    if (ki > 9.2) return false;
    double *g0 = &G[0], *g1 = &G[size_t(n_)], *k0 = &K[0], *k1 = &K[size_t(n_)];
    for (int j = 0; j < n_; j++) { k0[j] = a * g0[j] + b * g1[j]; k1[j] = b * g0[j] + c * g1[j]; dx[size_t(j)] = k0[j] * r[0] + k1[j] * r[1]; }
    for (int i = 0; i < n_; i++) { double x = k0[i], y = k1[i], *s = &P(i, 0); for (int j = 0; j < n_; j++) s[j] -= x * g0[j] + y * g1[j]; }
    uygula(dx.data());
    return true;
}
// Tek satırlık düzeltme: toplam(kat * d[ix]) için r farkı ölçüldü
bool KonumMotoru::tekSatir(const int *ix, const double *kat, int m, double r, double sg) {
    std::vector<double> g(static_cast<size_t>(n_)), dx(static_cast<size_t>(n_));
    for (int k = 0; k < m; k++) { const double *s = &P(ix[k], 0); for (int j = 0; j < n_; j++) g[size_t(j)] += kat[k] * s[j]; }
    double S = sg * sg; for (int k = 0; k < m; k++) S += kat[k] * g[size_t(ix[k])];
    if (r * r > 25 * S) return false;
    for (int j = 0; j < n_; j++) dx[size_t(j)] = g[size_t(j)] / S * r;
    for (int i = 0; i < n_; i++) { double k = g[size_t(i)] / S, *p = &P(i, 0); for (int j = 0; j < n_; j++) p[j] -= k * g[size_t(j)]; }
    uygula(dx.data());
    return true;
}
void KonumMotoru::hizSifir(double sg) { const double bir = 1; for (int i = 6; i < 9; i++) tekSatir(&i, &bir, 1, -double(i == 6 ? v_.x : i == 7 ? v_.y : v_.z), sg); }
// Boyun, penceredeki en eski andaki yerinde duruyor
bool KonumMotoru::boyunSabit(double sg) {
    bool ol = true;
    for (int e = 0; e < 3; e++) {
        const Klon &z = kl_[0]; M3 A = carp(matris(q_), sap(a_.boyun)), B = carp(matris(z.q), sap(a_.boyun));
        V3 f = z.p + dondur(z.q, a_.boyun) - p_ - dondur(q_, a_.boyun);
        const int ix[8] = {0, 1, 2, 3 + e, TABAN, TABAN + 1, TABAN + 2, TABAN + 3 + e};
        const double k[8] = {-A.m[e][0], -A.m[e][1], -A.m[e][2], 1, B.m[e][0], B.m[e][1], B.m[e][2], -1};
        ol &= tekSatir(ix, k, 8, double(e == 0 ? f.x : e == 1 ? f.y : f.z), sg);
    }
    return ol;
}

// Boyun hiç kıpırdamadıysa noktalar nerede görünmeliydi, gerçekten nerede göründü? (piksel, ortanca; bilinmiyorsa -1)
float KonumMotoru::paralaks() const {
    if (kl_.size() < 3) return -1;
    const Klon &e = kl_[0], &y = kl_.back(); std::vector<float> f; const V3 z0 = e.p + dondur(e.q, a_.boyun);
    for (const Nokta &o : no_) {
        if (o.yer >= 0 || o.b.size() < 2 || o.b[0].no != e.no || o.b.back().no != y.no) continue;
        const Bakis &a = o.b[0], &b = o.b.back(); Q qa, qb; V3 pa, pb; anKamera(e.q, e.p, e.w, e.v, a.v, qa, pa); anKamera(y.q, y.p, y.w, y.v, b.v, qb, pb);
        V3 kay = z0 - y.p - dondur(y.q, a_.boyun);       // bugünkü yeri, boyun eski yerindeymiş gibi al
        V3 yn = dondur(qa, V3{(a.u - a_.en * .5f) / float(f_), (a.v - a_.boy * .5f) / float(f_), 1});
        float uz = sikistir(dondur(tersi(qa), o.X - pa).z, .4f, 10);
        V3 c = dondur(tersi(qb), pa + yn * uz - pb - kay); if (c.z < .1f) continue;
        f.push_back(std::hypot(c.x / c.z * float(f_) + a_.en * .5f - b.u, c.y / c.z * float(f_) + a_.boy * .5f - b.v));
    }
    if (f.size() < 6) return -1;
    std::nth_element(f.begin(), f.begin() + long(f.size() / 2), f.end()); return f[f.size() / 2];
}

void KonumMotoru::klonla() {
    const int y = TABAN + 6 * int(kl_.size()), kal = n_ - y;            // klonlar bitişik durur: haritayı 6 kaydır
    for (int i = n_ - 1; i >= 0; i--) memmove(&P(i, y + 6), &P(i, y), sizeof(double) * size_t(kal));
    for (int i = n_ - 1; i >= y; i--) memcpy(&P(i + 6, 0), &P(i, 0), sizeof(double) * size_t(n_ + 6));
    for (Nokta &o : no_) if (o.yer >= 0) o.yer += 6;
    n_ += 6;
    for (int i = 0; i < 6; i++) for (int j = 0; j < n_; j++) if (j < y || j >= y + 6) P(y + i, j) = P(j, y + i) = P(i, j);
    for (int i = 0; i < 6; i++) for (int j = 0; j < 6; j++) P(y + i, y + j) = P(i, j);
    kl_.push_back({q_, p_, w_, v_, kareNo_, t_});
}
void KonumMotoru::sil(int y, int b) {
    const int kal = n_ - y - b;
    for (int i = 0; i < n_; i++) memmove(&P(i, y), &P(i, y + b), sizeof(double) * size_t(kal));
    for (int i = y; i < n_ - b; i++) memcpy(&P(i, 0), &P(i + b, 0), sizeof(double) * size_t(n_));
    n_ -= b;
    for (Nokta &o : no_) if (o.yer > y) o.yer -= b;
}
void KonumMotoru::klonSil(int i) {
    int no = kl_[size_t(i)].no;
    for (Nokta &o : no_) o.b.erase(std::remove_if(o.b.begin(), o.b.end(), [&](const Bakis &b) { return b.no == no; }), o.b.end());
    sil(TABAN + 6 * i, 6); kl_.erase(kl_.begin() + i);
}

// Noktanın yerini farklı anlardaki görüşlerden bul (ters uzaklıkla en küçük kareler). goreli: uzaklığın oransal hatası
bool KonumMotoru::ucgenle(const Nokta &o, V3 &X, double &goreli) const {
    struct G { Q q; V3 p; double x, y; }; G g[KLON + 2]; int m = 0;
    for (const Bakis &b : o.b) for (const Klon &k : kl_) if (k.no == b.no && m < KLON + 2) { G &z = g[m++]; anKamera(k.q, k.p, k.w, k.v, b.v, z.q, z.p); z.x = (b.u - a_.en * .5) / f_; z.y = (b.v - a_.boy * .5) / f_; }
    if (m < 2) return false;
    double a = g[0].x, b = g[0].y, ro = 1 / double(derinlik_), H[3][3], son = 1e18;
    for (int t = 0; t < 8; t++) {
        double r[3] = {}, top = 0; memset(H, 0, sizeof H);
        for (int i = 0; i < m; i++) {
            Q d = tersi(g[i].q) * g[0].q; M3 R = matris(d); V3 tt = dondur(tersi(g[i].q), g[0].p - g[i].p); double T[3] = {tt.x, tt.y, tt.z}, h[3];
            for (int k = 0; k < 3; k++) h[k] = R.m[k][0] * a + R.m[k][1] * b + R.m[k][2] + ro * T[k];
            if (h[2] < .05) return false;
            double e[2] = {g[i].x - h[0] / h[2], g[i].y - h[1] / h[2]};
            for (int k = 0; k < 2; k++) {
                double J[3] = {(R.m[k][0] - h[k] / h[2] * R.m[2][0]) / h[2], (R.m[k][1] - h[k] / h[2] * R.m[2][1]) / h[2], (T[k] - h[k] / h[2] * T[2]) / h[2]};
                for (int p = 0; p < 3; p++) { r[p] += J[p] * e[k]; for (int q = 0; q < 3; q++) H[p][q] += J[p] * J[q]; }
                top += e[k] * e[k];
            }
        }
        double A[3][4]; for (int p = 0; p < 3; p++) { for (int q = 0; q < 3; q++) A[p][q] = H[p][q] * (p == q ? 1 + 1e-6 : 1); A[p][3] = r[p]; }
        A[2][2] += 1e-9;
        for (int i = 0; i < 3; i++) for (int k = 0; k < 3; k++) if (k != i) { double f = A[k][i] / A[i][i]; for (int c = i; c < 4; c++) A[k][c] -= f * A[i][c]; }
        double da = A[0][3] / A[0][0], db = A[1][3] / A[1][1], dr = A[2][3] / A[2][2];
        a += da; b += db; ro += dr;
        if (ro < 1e-3) ro = 1e-3;
        if (ro > 6) return false;
        if (std::fabs(son - top) < 1e-3 * top + 1e-12) break;
        son = top;
    }
    // Uzaklığın kesinliği: H'nin Schur tamamlayanı
    double d2 = H[0][0] * H[1][1] - H[0][1] * H[1][0], sc = H[2][2] - (H[2][0] * (H[1][1] * H[0][2] - H[0][1] * H[1][2]) + H[2][1] * (H[0][0] * H[1][2] - H[1][0] * H[0][2])) / d2;
    goreli = 1.2 / f_ / std::sqrt(std::max(sc, 1e-14)) / ro;
    X = g[0].p + dondur(g[0].q, V3{float(a), float(b), 1}) * float(1 / ro);
    return true;
}

// Bir noktanın bütün görüşlerinden, noktanın kendisi yok edilmiş (ya da haritaya alınmış) denklemler çıkarır
int KonumMotoru::noktaSatir(Nokta &o, bool haritaya, Satirlar &cikti) {
    V3 X; double gor = 9; if (o.b.size() < 3) return 0;
    // Yer değiştirme az ya da yanlışsa uzaklık bulunamaz; "nokta sonsuzda" demek her sürüklenmeyi haklı çıkarır.
    // Odadaki eşya sonsuzda olamaz: böyle noktada oda ölçeğinde bir uzaklık (geniş payla) varsayılır.
    const Klon *ilk = nullptr; for (const Klon &z : kl_) if (z.no == o.b[0].no) ilk = &z;
    if (!ilk) return 0;
    bool ol = ucgenle(o, X, gor); float uz = ol ? boy(X - ilk->p) : 99; const bool onsel = !ol || gor > .35 || uz > 9;
    if (onsel) {
        if (haritaya) return 0;
        Q cq; V3 cp; anKamera(ilk->q, ilk->p, ilk->w, ilk->v, o.b[0].v, cq, cp);
        X = cp + dondur(cq, V3{(o.b[0].u - a_.en * .5f) / float(f_), (o.b[0].v - a_.boy * .5f) / float(f_), 1}) * derinlik_; uz = boy(X - ilk->p);
    }
    const double SG = 1.2; const int G = ORT + 1;
    double A[2 * (KLON + 2) + 1][3]; static thread_local std::vector<double> B; B.assign(size_t((2 * (KLON + 2) + 1) * G), 0); int m = 0;
    for (const Bakis &b : o.b) for (size_t k = 0; k < kl_.size(); k++) if (kl_[k].no == b.no) {
        Turev t; float u, v; const Klon &z = kl_[k]; if (!izdusum(z.q, z.p, z.w, z.v, X, b.v, u, v, &t)) return 0;
        for (int i = 0; i < 2; i++, m++) {
            double *s = &B[size_t(m * G)];
            for (int j = 0; j < 8; j++) s[j] = t.K[i][j] / SG;
            for (int j = 0; j < 3; j++) { s[8 + 6 * k + size_t(j)] = t.T[i][j] / SG; s[11 + 6 * k + size_t(j)] = t.Y[i][j] / SG; A[m][j] = t.X[i][j] / SG; }
            s[ORT] = (i ? b.v - v : b.u - u) / SG;
            if (std::fabs(s[ORT]) > (onsel ? 60 : 12)) return 0;
        }
    }
    if (m < 6) return 0;
    if (onsel) {                                         // ters uzaklık = 1/ortalama, geniş payla
        double *s = &B[size_t(m * G)]; const double SR = .25; V3 n = (X - ilk->p) * (-1 / (uz * uz * uz)); const size_t k = size_t(ilk - &kl_[0]);
        const double nn[3] = {n.x / SR, n.y / SR, n.z / SR};
        for (int j = 0; j < 3; j++) { A[m][j] = nn[j]; s[11 + 6 * k + size_t(j)] = -nn[j]; }
        s[ORT] = (1 / double(derinlik_) - 1 / double(uz)) / SR; m++;
    }
    for (int c = 0; c < 3; c++) {                        // Householder: noktaya bağlı kısmı ilk 3 satıra topla
        double nr = 0; for (int i = c; i < m; i++) nr += A[i][c] * A[i][c];
        nr = std::sqrt(nr); if (nr < 1e-9) return 0;
        double w[2 * (KLON + 2) + 1], al = A[c][c] > 0 ? -nr : nr, w2 = 0; for (int i = c; i < m; i++) { w[i] = A[i][c] - (i == c ? al : 0); w2 += w[i] * w[i]; }
        if (w2 < 1e-20) continue;
        for (int j = c; j < 3; j++) { double s = 0; for (int i = c; i < m; i++) s += w[i] * A[i][j]; s *= 2 / w2; for (int i = c; i < m; i++) A[i][j] -= s * w[i]; }
        double s[ORT + 1] = {}; for (int i = c; i < m; i++) { const double *q = &B[size_t(i * G)]; for (int j = 0; j < G; j++) s[j] += w[i] * q[j]; }
        for (int i = c; i < m; i++) { double *q = &B[size_t(i * G)], k = 2 / w2 * w[i]; for (int j = 0; j < G; j++) q[j] -= k * s[j]; }
    }
    auto ix = [&](int j) { return j < 8 ? 15 + j : TABAN + j - 8; };
    const int sut = 8 + 6 * int(kl_.size()), e = m - 3;
    // Uyum sınaması: kalan hata, beklenen belirsizliğe göre çok büyükse nokta yanlıştır (kayan gölge, el, yanlış eşleşme)
    {
        static thread_local std::vector<double> T; T.assign(size_t(e * sut), 0); double S[2 * (KLON + 2) + 1][2 * (KLON + 2) + 1], y[2 * (KLON + 2) + 1], ki = 0;
        for (int i = 0; i < e; i++) for (int k = 0; k < sut; k++) { double x = B[size_t((i + 3) * G + k)]; if (x != 0) { const double *s = &P(ix(k), 0); double *d = &T[size_t(i * sut)]; for (int j = 0; j < 8; j++) d[j] += x * s[15 + j]; for (int j = 8; j < sut; j++) d[j] += x * s[TABAN + j - 8]; } }
        for (int i = 0; i < e; i++) for (int j = 0; j <= i; j++) { double s = i == j; for (int k = 0; k < sut; k++) s += T[size_t(i * sut + k)] * B[size_t((j + 3) * G + k)]; S[i][j] = s; }
        for (int i = 0; i < e; i++) {
            for (int j = 0; j <= i; j++) { double s = S[i][j]; for (int k = 0; k < j; k++) s -= S[i][k] * S[j][k]; if (i == j) { if (s <= 0) return 0; S[i][i] = std::sqrt(s); } else S[i][j] = s / S[j][j]; }
            double s = B[size_t((i + 3) * G + ORT)]; for (int k = 0; k < i; k++) s -= S[i][k] * y[k]; y[i] = s / S[i][i]; ki += y[i] * y[i];
        }
        if (ki > e + 2.6 * std::sqrt(2.0 * e)) return 0;
    }
    int sonuc = 1;
    if (haritaya && n_ + 3 <= ENCOK) {                   // ilk 3 satır: X = R^-1 (r - H x)
        double R[3][3]; for (int j = 0; j < 3; j++) { double b[3] = {}; b[j] = 1; for (int i = 2; i >= 0; i--) { double s = b[i]; for (int k = i + 1; k < 3; k++) s -= A[i][k] * R[k][j]; R[i][j] = s / A[i][i]; } }
        double Hr[3][ORT + 1]; for (int i = 0; i < 3; i++) for (int j = 0; j < G; j++) { Hr[i][j] = 0; for (int k = 0; k < 3; k++) Hr[i][j] += R[i][k] * B[size_t(k * G + j)]; }
        const int y = n_; double U[3][3];
        for (int i = 0; i < 3; i++) { double *d = &P(y + i, 0); memset(d, 0, sizeof(double) * size_t(n_)); for (int k = 0; k < sut; k++) { double x = Hr[i][k]; const double *s = &P(ix(k), 0); for (int j = 0; j < n_; j++) d[j] -= x * s[j]; } }
        for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) { double s = 0; for (int k = 0; k < sut; k++) s -= P(y + i, ix(k)) * Hr[j][k]; for (int k = 0; k < 3; k++) s += R[i][k] * R[j][k]; U[i][j] = s; }
        for (int i = 0; i < 3; i++) { for (int j = 0; j < n_; j++) P(j, y + i) = P(y + i, j); for (int j = 0; j < 3; j++) P(y + i, y + j) = U[i][j]; }
        n_ += 3; o.yer = y; o.X = X + V3{float(Hr[0][ORT]), float(Hr[1][ORT]), float(Hr[2][ORT])};
        sonuc = 2;
    } else o.X = X;
    cikti.h.insert(cikti.h.end(), B.begin() + 3 * G, B.begin() + m * G); cikti.n += e;
    o.b.clear();
    return sonuc;
}

// Toplanmış denklemlerle tek seferde Kalman düzeltmesi
void KonumMotoru::duzeltCok(Satirlar &s) {
    const int G = ORT + 1, sut = 8 + 6 * int(kl_.size()); int m = s.n; if (!m) return;
    std::vector<double> &h = s.h;
    if (m > sut) {                                       // çok satırı QR ile sütun sayısına indir
        std::vector<double> w(static_cast<size_t>(m)), q(static_cast<size_t>(G));
        for (int c = 0; c < sut; c++) {
            double nr = 0; for (int i = c; i < m; i++) { double x = h[size_t(i * G + c)]; nr += x * x; }
            nr = std::sqrt(nr); if (nr < 1e-12) continue;
            double al = h[size_t(c * G + c)] > 0 ? -nr : nr, w2 = 0; for (int i = c; i < m; i++) { w[size_t(i)] = h[size_t(i * G + c)] - (i == c ? al : 0); w2 += w[size_t(i)] * w[size_t(i)]; }
            if (w2 < 1e-24) continue;
            std::fill(q.begin(), q.end(), 0); for (int i = c; i < m; i++) { const double *r = &h[size_t(i * G)]; double k = w[size_t(i)]; for (int j = c; j < G; j++) q[size_t(j)] += k * r[j]; }
            for (int i = c; i < m; i++) { double *r = &h[size_t(i * G)], k = 2 / w2 * w[size_t(i)]; for (int j = c; j < G; j++) r[j] -= k * q[size_t(j)]; }
        }
        m = sut;
    }
    auto ix = [&](int j) { return j < 8 ? 15 + j : TABAN + j - 8; };
    std::vector<double> T(size_t(m * n_)), S(size_t(m * m)), dx(static_cast<size_t>(n_));
    for (int i = 0; i < m; i++) for (int k = 0; k < sut; k++) { double x = h[size_t(i * G + k)]; if (x != 0) { const double *p = &P(ix(k), 0); double *d = &T[size_t(i * n_)]; for (int j = 0; j < n_; j++) d[j] += x * p[j]; } }
    for (int i = 0; i < m; i++) for (int j = 0; j <= i; j++) { double q = i == j; const double *t = &T[size_t(i * n_)], *r = &h[size_t(j * G)]; for (int k = 0; k < 8; k++) q += t[15 + k] * r[k]; for (int k = 8; k < sut; k++) q += t[TABAN + k - 8] * r[k]; S[size_t(i * m + j)] = q; }
    for (int i = 0; i < m; i++) {                        // Cholesky; T <- L^-1 T, r <- L^-1 r
        for (int j = 0; j <= i; j++) { double q = S[size_t(i * m + j)]; for (int k = 0; k < j; k++) q -= S[size_t(i * m + k)] * S[size_t(j * m + k)]; if (i == j) { if (q <= 0) return; S[size_t(i * m + i)] = std::sqrt(q); } else S[size_t(i * m + j)] = q / S[size_t(j * m + j)]; }
        double *t = &T[size_t(i * n_)], b = 1 / S[size_t(i * m + i)], r = h[size_t(i * G + ORT)];
        for (int k = 0; k < i; k++) { double l = S[size_t(i * m + k)]; const double *u = &T[size_t(k * n_)]; for (int j = 0; j < n_; j++) t[j] -= l * u[j]; r -= l * h[size_t(k * G + ORT)]; }
        for (int j = 0; j < n_; j++) t[j] *= b;
        h[size_t(i * G + ORT)] = r *= b;
        for (int j = 0; j < n_; j++) dx[size_t(j)] += t[j] * r;
    }
    for (int i = 0; i < n_; i++) { double *p = &P(i, 0); for (int k = 0; k < m; k++) { const double *t = &T[size_t(k * n_)]; double x = t[i]; for (int j = 0; j < n_; j++) p[j] -= x * t[j]; } }
    uygula(dx.data());
}

void KonumMotoru::piramit(const uint8_t *y, int satir) {
    for (int j = 0; j < a_.boy; j++) memcpy(&r_[0].p[size_t(j * a_.en)], y + j * satir, size_t(a_.en));
    for (int s = 1; s < 3; s++) {
        const Resim &u = r_[s - 1]; Resim &o = r_[s];
        for (int j = 0; j < o.boy; j++) {
            const uint8_t *a = &u.p[size_t(2 * j * u.en)], *b = a + u.en; uint8_t *d = &o.p[size_t(j * o.en)];
            for (int i = 0; i < o.en; i++) d[i] = uint8_t((a[2 * i] + a[2 * i + 1] + b[2 * i] + b[2 * i + 1] + 2) >> 2);
        }
    }
}

// Noktanın saklı görüntüsünü bugünkü bakış açısına göre eğip görüntüde arar
bool KonumMotoru::bul(const Nokta &o, V3 X, float &u, float &v, float yaricap, float &benzer) {
    const int K = 5, N = (2 * K + 1) * (2 * K + 1);
    Q cq; V3 cp; anKamera(q_, p_, w_, v_, v, cq, cp);
    // Yama düzlemi: ilk kameraya bakan düzlem. Üç noktanın izdüşümünden 2x2 eğme matrisi (ilk -> şimdi)
    V3 rc = dondur(tersi(o.rq), X - o.rp); if (rc.z < .1f) return false;
    float f = float(f_); auto izd = [&](V3 w, float &a, float &b) { V3 c = dondur(tersi(cq), w - cp); if (c.z < .05f) return false; a = f * c.x / c.z; b = f * c.y / c.z; return true; };
    float u0, v0, u1, v1, u2, v2, ad = rc.z / f * 4;
    if (!izd(X, u0, v0) || !izd(X + dondur(o.rq, {ad, 0, 0}), u1, v1) || !izd(X + dondur(o.rq, {0, ad, 0}), u2, v2)) return false;
    float A[4] = {(u1 - u0) / 4, (u2 - u0) / 4, (v1 - v0) / 4, (v2 - v0) / 4}, det = A[0] * A[3] - A[1] * A[2];
    if (det < .16f || det > 5.f) return false;           // görüş çok değişmiş: tanınmaz
    float T[4] = {A[3] / det, -A[1] / det, -A[2] / det, A[0] / det};
    float sb[N], gx[N], gy[N];
    auto sablon = [&](int s, bool turev) {                // eğilmiş, ortalaması 0 boyu 1 şablon
        float t[(2 * K + 3) * (2 * K + 3)]; const int W = 2 * K + 3; const float m = (YAMA - 1) / 2.f;
        for (int j = 0; j < W; j++) for (int i = 0; i < W; i++) {
            float x = float(i - K - 1), y = float(j - K - 1), a = T[0] * x + T[1] * y + m, b = T[2] * x + T[3] * y + m;
            t[j * W + i] = ornek(o.yama[s], YAMA, sikistir(a, 0, YAMA - 1.01f), sikistir(b, 0, YAMA - 1.01f));
        }
        float top = 0, kare = 0;
        for (int j = 0; j <= 2 * K; j++) for (int i = 0; i <= 2 * K; i++) top += sb[j * (2 * K + 1) + i] = t[(j + 1) * W + i + 1];
        for (float &x : sb) { x -= top / N; kare += x * x; }
        if (kare < N * 12.f) return false;
        kare = 1 / std::sqrt(kare);
        for (float &x : sb) x *= kare;
        if (turev) for (int j = 0; j <= 2 * K; j++) for (int i = 0; i <= 2 * K; i++) {
            const float *q = t + (j + 1) * W + i + 1; gx[j * (2 * K + 1) + i] = (q[1] - q[-1]) * .5f * kare; gy[j * (2 * K + 1) + i] = (q[W] - q[-W]) * .5f * kare;
        }
        return true;
    };
    auto icinde = [&](const Resim &r, float x, float y) { return x >= K + 1 && y >= K + 1 && x < float(r.en - K - 2) && y < float(r.boy - K - 2); };
    // 1) En küçük boyda kaba arama
    float cx = (u + .5f) / 4 - .5f, cy = (v + .5f) / 4 - .5f;
    int rr = std::min(8, int(std::ceil(yaricap / 4))); const Resim &k = r_[2];
    if (rr >= 1 && sablon(2, false)) {
        float en = -1; int bx = 0, by = 0, X0 = int(std::lround(cx)), Y0 = int(std::lround(cy));
        for (int j = -rr; j <= rr; j++) for (int i = -rr; i <= rr; i++) {
            if (i * i + j * j > rr * rr + 1 || !icinde(k, float(X0 + i), float(Y0 + j))) continue;
            const uint8_t *q = &k.p[size_t((Y0 + j - K) * k.en + X0 + i - K)]; int ts = 0, tk = 0; float c = 0;
            for (int b = 0; b <= 2 * K; b++, q += k.en) for (int a = 0; a <= 2 * K; a++) { int g = q[a]; ts += g; tk += g * g; c += float(g) * sb[b * (2 * K + 1) + a]; }
            float vr = float(tk) - float(ts) * float(ts) / N; if (vr < N * 6.f) continue;
            c /= std::sqrt(vr); if (c > en) { en = c; bx = i; by = j; }
        }
        if (en < .55f) return false;
        cx = float(X0 + bx); cy = float(Y0 + by);
    }
    float x = (cx + .5f) * 4 - .5f, y = (cy + .5f) * 4 - .5f;
    // 2) Orta ve tam boyda ince ayar (Lucas-Kanade; parlaklık ve kontrasta bağışık)
    benzer = 0;
    for (int s = 1; s >= 0; s--) {
        if (!sablon(s, true)) return false;
        const Resim &r = r_[s]; float o2 = float(1 << s), px = (x + .5f) / o2 - .5f, py = (y + .5f) / o2 - .5f, bx0 = px, by0 = py;
        float a = 1e-6f, b = 0, c = 1e-6f; for (int i = 0; i < N; i++) { a += gx[i] * gx[i]; b += gx[i] * gy[i]; c += gy[i] * gy[i]; }
        float dd = a * c - b * b; if (dd < 1e-9f) return false;
        for (int t = 0; t < 8; t++) {
            if (!icinde(r, px, py)) return false;
            float g[N], top = 0, kare = 0;
            for (int j = 0; j <= 2 * K; j++) for (int i = 0; i <= 2 * K; i++) top += g[j * (2 * K + 1) + i] = ornek(r.p.data(), r.en, px + float(i - K), py + float(j - K));
            for (float &z : g) { z -= top / N; kare += z * z; }
            if (kare < N * 6.f) return false;
            kare = 1 / std::sqrt(kare); float ex = 0, ey = 0, cc = 0;
            for (int i = 0; i < N; i++) { float z = g[i] * kare; cc += z * sb[i]; z = sb[i] - z; ex += gx[i] * z; ey += gy[i] * z; }
            benzer = cc;
            float dx = (c * ex - b * ey) / dd, dy = (a * ey - b * ex) / dd; px += dx; py += dy;
            if (std::hypot(px - bx0, py - by0) > (s ? 5.f : 3.f)) return false;
            if (dx * dx + dy * dy < 4e-4f) break;
        }
        x = (px + .5f) * o2 - .5f; y = (py + .5f) * o2 - .5f;
    }
    u = x; v = y;
    return benzer > .78f;
}

// Belirgin nokta arama: yarım boyda, 12x9 bölgenin her birinde en iyi köşe
void KonumMotoru::kose(const float (*mk)[3], int mkN, int istenen) {
    const Resim &r = r_[1]; const bool dar = !kapali_.empty(); const int GX = dar ? 20 : 12, GY = dar ? 15 : 9, W = r.en / GX, H = r.boy / GY; const float ARA = dar ? 24 : 34;   // görüntünün bir kısmı kapalıysa kalanı sık tara
    struct Aday { float s, u, v; }; std::vector<Aday> ad; olc_.aday = 0;
    std::vector<float> dolu; for (const Nokta &o : no_) { float u, v; if (o.uNo == kareNo_) { dolu.push_back(o.u); dolu.push_back(o.v); } else if (o.yer >= 0 && izdusum(q_, p_, w_, v_, o.X, a_.boy * .5f, u, v, nullptr)) { dolu.push_back(u); dolu.push_back(v); } }
    for (int gy = 0; gy < GY; gy++) for (int gx = 0; gx < GX; gx++) {
        Aday e{0, 0, 0};
        for (int y = std::max(gy * H, 9); y < std::min((gy + 1) * H, r.boy - 9); y += 2) for (int x = std::max(gx * W, 9); x < std::min((gx + 1) * W, r.en - 9); x += 2) {
            const uint8_t *q = &r.p[size_t(y * r.en + x)]; int c = q[0], n = 0;
            for (int d : {-3, 3, -3 * r.en, 3 * r.en}) n += std::abs(q[d] - c) > 10;   // hızlı ön eleme
            if (n < 2) continue;
            float a = 0, b = 0, d = 0;
            for (int j = -3; j <= 3; j++) for (int i = -3; i <= 3; i++) { const uint8_t *z = q + j * r.en + i; float X = float(z[1] - z[-1]), Y = float(z[r.en] - z[-r.en]); a += X * X; b += X * Y; d += Y * Y; }
            float s = (a + d) * .5f - std::sqrt((a - d) * (a - d) * .25f + b * b);
            if (dar && kapaliMi(float(x) * 2, float(y) * 2)) continue;
            if (s > e.s) e = {s, float(x) * 2 + .5f, float(y) * 2 + .5f};
        }
        if (e.s < 900) continue;
        olc_.aday++;
        bool ol = !kapaliMi(e.u, e.v);
        for (size_t i = 0; i < dolu.size() && ol; i += 2) ol = std::hypot(dolu[i] - e.u, dolu[i + 1] - e.v) > ARA;
        for (int i = 0; i < mkN && ol; i++) ol = std::hypot(mk[i][0] - e.u, mk[i][1] - e.v) > mk[i][2] + 12;
        if (ol) ad.push_back(e);
    }
    std::sort(ad.begin(), ad.end(), [](const Aday &a, const Aday &b) { return a.s > b.s; });
    // Güçlü olanlardan, birbirinden uzak: önce boş çeyreklere
    std::vector<Aday> sec;
    for (float ara : {150.f, 80.f, ARA + 2}) for (const Aday &e : ad) {
        if (int(sec.size()) >= istenen) break;
        bool ol = true; for (const Aday &q : sec) if (std::hypot(q.u - e.u, q.v - e.v) < ara) ol = false;
        if (ol) sec.push_back(e);
    }
    for (const Aday &e : sec) {
        Nokta o; o.no = ++noktaNo_; o.u = e.u; o.v = e.v; o.uNo = kareNo_; o.b.push_back({kareNo_, e.u, e.v});
        anKamera(q_, p_, w_, v_, e.v, o.rq, o.rp);
        float f = float(f_); o.X = o.rp + dondur(o.rq, V3{(e.u - a_.en * .5f) / f, (e.v - a_.boy * .5f) / f, 1}) * derinlik_;
        for (int s = 0; s < 3; s++) {
            float k = float(1 << s), x = (e.u + .5f) / k - .5f, y = (e.v + .5f) / k - .5f; const Resim &q = r_[s];
            for (int j = 0; j < YAMA; j++) for (int i = 0; i < YAMA; i++)
                o.yama[s][j * YAMA + i] = uint8_t(ornek(q.p.data(), q.en, sikistir(x + float(i - YAMA / 2), 0, float(q.en) - 1.01f), sikistir(y + float(j - YAMA / 2), 0, float(q.boy) - 1.01f)) + .5f);
        }
        no_.push_back(std::move(o));
    }
}

void KonumMotoru::gorulen(std::vector<Goru> &g) const { g.clear(); for (const Nokta &o : no_) if (o.uNo == kareNo_) g.push_back({o.no, o.u, o.v, o.yer >= 0}); }

KonumDurum KonumMotoru::kare(const uint8_t *y, int satir, int64_t ns, const float (*mk)[3], int mkN) {
    if (!basladi_) return KONUM_YOK;
    auto bas = std::chrono::steady_clock::now();
    int64_t orta = ns;                                    // görüntünün orta satırının anı
    if (orta <= t_) return durum_;
    if (orta - t_ > 400000000) { sifirla(orta); }         // uzun boşluk: yeniden başla (yer korunur)
    size_t i = 0;
    for (; i < bekle_.size() && bekle_[i].ns <= orta; i++) {
        const Imu &m = bekle_[i];
        if (m.ns <= t_) { sonW_ = m.w; sonA_ = m.a; continue; }
        float dt = float(m.ns - t_) * 1e-9f;
        ilerle((sonW_ + m.w) * .5f, (sonA_ + m.a) * .5f, dt); sonW_ = m.w; sonA_ = m.a; t_ = m.ns;
        float a = 1 - std::exp(-dt / .25f); durO_ = durO_ + (m.w - durO_) * a; durA_ = durA_ + (m.a - durA_) * a;
        V3 e = m.w - durO_, g = m.a - durA_; durV_ += (nokta(e, e) - durV_) * a; durVa_ += (nokta(g, g) - durVa_) * a;
    }
    if (i < bekle_.size() && orta > t_) { ilerle(bekle_[i].w, bekle_[i].a, float(orta - t_) * 1e-9f); t_ = orta; }
    else if (orta > t_) { ilerle(sonW_, sonA_, float(orta - t_) * 1e-9f); t_ = orta; }
    bekle_.erase(bekle_.begin(), bekle_.begin() + long(i));
    kovaryansIlerle(); kareNo_++;
    if (durV_ < 1.5e-4f && durVa_ < 2.5e-2f && boy(durO_ - bg_) < .03f) hizSifir(.012);
    klonla();

    piramit(y, satir);
    long pt = 0; for (size_t k = 0; k < r_[2].p.size(); k += 7) pt += r_[2].p[k];
    olc_.parlaklik = float(pt) / float(r_[2].p.size() / 7);


    auto ortulu = [&](float u, float v) { for (int m = 0; m < mkN; m++) if (std::hypot(mk[m][0] - u, mk[m][1] - v) < mk[m][2] + 8) return true; return kapaliMi(u, v) || u < 14 || v < 14 || u > a_.en - 15 || v > a_.boy - 15; };
    // 1) Harita: görünmesi gereken noktaları ara, yerinden en emin olunandan başlayarak düzelt
    struct Es { size_t i; float u, v, s; }; std::vector<Es> es; int iz = 0, hIz = 0; olc_.denenen = 0;
    for (size_t k = 0; k < no_.size(); k++) {
        Nokta &o = no_[k]; if (o.yer < 0) continue;
        float u, v, x, y0; Turev t;
        if (!izdusum(q_, p_, w_, v_, o.X, a_.boy * .5f, x, y0, nullptr) || !izdusum(q_, p_, w_, v_, o.X, sikistir(y0, 0, float(a_.boy)), u, v, &t) || ortulu(u, v)) continue;
        double S[2] = {}; for (int i = 0; i < 2; i++) { double h[9]; int ix[9]; for (int j = 0; j < 3; j++) { h[j] = t.T[i][j]; h[3 + j] = t.Y[i][j]; h[6 + j] = t.X[i][j]; ix[j] = j; ix[3 + j] = 3 + j; ix[6 + j] = o.yer + j; } for (int a = 0; a < 9; a++) for (int b = 0; b < 9; b++) S[i] += h[a] * h[b] * P(ix[a], ix[b]); }
        float yc = float(3 * std::sqrt(std::max({S[0], S[1], 0.}))) + 3, bz;
        olc_.denenen++; o.deneme++;
        if (bul(o, o.X, u, v, std::fmin(yc, 32), bz)) es.push_back({k, u, v, yc}); else o.kayip++;
    }
    std::sort(es.begin(), es.end(), [](const Es &a, const Es &b) { return a.s < b.s; });
    for (const Es &e : es) {
        Nokta &o = no_[e.i];
        if (!duzelt1(o, e.u, e.v)) { o.kayip += 2; continue; }
        o.gorme++; o.kayip = 0; o.u = e.u; o.v = e.v; o.uNo = kareNo_; iz++; hIz++;
    }
    // 2) Haritada olmayan noktaları izle
    Satirlar st; float ak = 0; int akN = 0; std::vector<size_t> at;
    for (size_t k = 0; k < no_.size(); k++) {
        Nokta &o = no_[k]; if (o.yer >= 0) continue;
        float u, v, x, y0, bz; bool ol = false; olc_.denenen++;
        if (izdusum(q_, p_, w_, v_, o.X, a_.boy * .5f, x, y0, nullptr) && izdusum(q_, p_, w_, v_, o.X, sikistir(y0, 0, float(a_.boy)), u, v, nullptr) && !ortulu(u, v)) ol = bul(o, o.X, u, v, 14, bz);
        if (ol) {
            o.u = u; o.v = v; o.uNo = kareNo_; o.b.push_back({kareNo_, u, v}); o.gorme++; iz++;
            // Uzaklığı bilinmiyorsa bile yönü bugünkü görüntüye uydur: sonraki karede doğru yerde aranır
            Q cq; V3 cp; anKamera(q_, p_, w_, v_, v, cq, cp); float f = float(f_), d = std::fmax(dondur(tersi(cq), o.X - cp).z, .2f); V3 X; double g;
            if (o.b.size() > 4 && ucgenle(o, X, g) && g < .3) o.X = X; else o.X = cp + dondur(cq, V3{(u - a_.en * .5f) / f, (v - a_.boy * .5f) / f, 1}) * d;
        } else { if (o.b.size() >= 4) noktaSatir(o, false, st); at.push_back(k); }
    }
    for (size_t j = at.size(); j-- > 0;) no_.erase(no_.begin() + long(at[j]));
    // 3) Yeri kesinleşenleri haritaya al
    int hN = 0; for (const Nokta &o : no_) hN += o.yer >= 0;
    for (Nokta &o : no_) {
        if (o.yer >= 0 || o.b.size() < 6 || hIz >= 30) continue;
        V3 X; double g; if (!ucgenle(o, X, g) || g > .06) continue;
        if (hN >= HARITA) {                              // yer aç: en az işe yarayanı bırak
            size_t kt = no_.size(); float en = .45f;
            for (size_t k = 0; k < no_.size(); k++) if (no_[k].yer >= 0 && no_[k].uNo != kareNo_) { float p = float(no_[k].gorme) / float(no_[k].deneme + 6); if (p < en) { en = p; kt = k; } }
            if (kt == no_.size()) for (size_t k = 0; k < no_.size(); k++) if (no_[k].yer >= 0 && no_[k].uNo != kareNo_) { kt = k; break; }
            if (kt == no_.size()) break;
            sil(no_[kt].yer, 3); no_[kt].yer = -2; hN--;
        }
        if (noktaSatir(o, true, st) == 2) { hN++; hIz++; } else o.b.clear();
    }
    no_.erase(std::remove_if(no_.begin(), no_.end(), [](const Nokta &o) { return o.yer == -2; }), no_.end());
    // Görüntü yerinde duruyorsa baş da duruyordur: sensör hatası konumu sürükleyemesin
    float px = paralaks(); double gecen = kl_.empty() ? 0 : double(t_ - kl_[0].ns) * 1e-9;
    if (px >= 0 && px < 3 && gecen > .35) {
        if (boy(w_) < .15f) hizSifir(.03);
        if (kareNo_ % 6 == 0 && boyunSabit(.006 + double(px * derinlik_ / float(f_)) * 1.5)) duzNs_ = t_;
    }
    if (hIz >= 4 || st.n > 8) duzNs_ = t_;
    // Görüntü izlendiği hâlde düzeltmede kullanılamıyorsa bekleme: eldeki bütün izleri kullan. Yoksa sensör tek başına sürüklenir
    if (t_ - duzNs_ > 300000000 && kl_.size() > 4) {
        for (Nokta &o : no_) if (o.yer < 0 && o.b.size() >= 4) noktaSatir(o, false, st);
        if (st.n > 8) duzNs_ = t_;
    }
    int enEski = 0; for (const Nokta &o : no_) enEski += o.yer < 0 && !o.b.empty() && !kl_.empty() && o.b[0].no == kl_[0].no;
    // 4) Pencere: baş az oynadıysa sondan bir önceki yeri, oynadıysa en eskisini bırak
    if (kl_.size() > size_t(KLON)) {
        const int s1 = kl_[kl_.size() - 2].no, s2 = kl_[kl_.size() - 3].no;
        for (const Nokta &o : no_) { const Bakis *a = nullptr, *b = nullptr; for (const Bakis &z : o.b) { if (z.no == s1) a = &z; if (z.no == s2) b = &z; } if (a && b) { ak += std::hypot(a->u - b->u, a->v - b->v); akN++; } }
        V3 dp = kl_[kl_.size() - 2].p - kl_[kl_.size() - 3].p; float don = std::fabs((tersi(kl_[kl_.size() - 2].q) * kl_[kl_.size() - 3].q).w);
        bool az = akN > 3 ? ak / float(akN) < ESIK : boy(dp) < .015f && don > .99985f;
        if (az && enEski < 8 && hIz < 8) az = false;     // en eski anı artık kimse görmüyor: tutmanın yararı yok
        if (az) { duzeltCok(st); klonSil(int(kl_.size()) - 2); }
        else {
            const int en = kl_[0].no; for (Nokta &o : no_) if (o.yer < 0 && !o.b.empty() && o.b[0].no == en) { if (!noktaSatir(o, false, st)) o.kayip++; o.b.clear(); }
            duzeltCok(st); klonSil(0);
        }
    } else duzeltCok(st);
    for (size_t k = no_.size(); k-- > 0;) {               // çürükleri at
        const Nokta &o = no_[k];
        if ((o.yer >= 0 && ((o.deneme > 20 && o.gorme * 3 < o.deneme) || o.kayip > 40)) || (o.yer < 0 && o.kayip > 2)) { if (o.yer >= 0) sil(o.yer, 3); no_.erase(no_.begin() + long(k)); }
    }
    std::vector<float> dz; for (const Nokta &o : no_) if (o.yer >= 0 && o.uNo == kareNo_) dz.push_back(boy(o.X - p_));
    if (dz.size() > 5) { std::nth_element(dz.begin(), dz.begin() + long(dz.size() / 2), dz.end()); derinlik_ += (sikistir(dz[dz.size() / 2], .5f, 8) - derinlik_) * .1f; }
    int var = 0; for (const Nokta &o : no_) var += o.uNo == kareNo_;
    if (var < a_.hedef) kose(mk, mkN, std::min(a_.hedef - var, 10));
    // Durum
    olc_.izlenen = iz; olc_.harita = int(no_.size());
    olc_.belirsizlik = float(std::sqrt(P(3, 3) + P(4, 4) + P(5, 5)));
    if (iz >= 6) { iyiKare_++; kotuKare_ = 0; } else { kotuKare_++; if (iz < 3) iyiKare_ = 0; }
    bool sacma = !(boy(v_) < 4) || !(boy(ba_) < 1.5f) || !(f_ > a_.odak * .8f && f_ < a_.odak * 1.25f) || !(olc_.belirsizlik < 1.5f);
    if (sacma) {
        V3 tut = p_; if (!(boy(tut) < 50)) tut = {};
        p_ = tut; baslat(a_, q_, boy(bg_) < .2f ? bg_ : V3{}, t_, p_); durum_ = KONUM_KAYIP;
    } else if (kotuKare_ > 12) {
        durum_ = KONUM_KAYIP;
        v_ = v_ * .8f; for (int k = 6; k < 9; k++) P(k, k) += 1e-4;
        if (kotuKare_ > 45) { V3 yer = p_; sifirla(t_); p_ = yer; durum_ = KONUM_KAYIP; }
    } else if (iyiKare_ > 10) durum_ = KONUM_IYI;
    else if (durum_ == KONUM_YOK) durum_ = KONUM_ISINIYOR;
    olc_.ms = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - bas).count();
    return durum_;
}
