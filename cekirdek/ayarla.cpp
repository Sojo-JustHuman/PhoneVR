#include "ayarla.h"
#include "konum.h"
#include <algorithm>
#include <cstring>
void UyumOlcer::basla(int en, int boy, float odak, int aci, float satir, V3 donme) {
    en_ = en; boy_ = boy; odak_ = odak; aci_ = aci; satir_ = satir; donme_ = donme; var_ = false; toplam_ = 0; ilk_ = 0; ip_ = 0;
    j_.clear(); c_.clear(); s_ = Uyum(); s_.odak = odak; s_.aci = aci;
    for (int s = 0; s < 2; s++) { o_[s].assign(size_t(en >> (s + 1)) * size_t(boy >> (s + 1)), 0); y_[s] = o_[s]; }
}
void UyumOlcer::jiroskop(V3 w, int64_t ns) {
    if (!j_.empty() && ns <= j_.back().ns) return;
    Q q; if (!j_.empty()) { float dt = std::fmin(float(ns - j_.back().ns) * 1e-9f, .05f); q = birim(j_.back().q * donusten((w + j_.back().w) * (.5f * dt))); toplam_ += boy(w) > .12f ? boy(w) * dt : 0; }
    j_.push_back({ns, w, q});
}
Q UyumOlcer::donus(int64_t ns) const {
    if (j_.size() < 2) return {};
    size_t &i = ip_; i = std::min(i, j_.size() - 2);
    while (i > 0 && j_[i].ns > ns) i--;
    while (i + 2 < j_.size() && j_[i + 1].ns <= ns) i++;
    return birim(j_[i].q * donusten((j_[i].w + j_[i + 1].w) * (.5f * sikistir(float(ns - j_[i].ns) * 1e-9f, -.02f, .05f))));
}
float UyumOlcer::ilerleme() const { return std::fmin(std::fmin(toplam_ / 2.2f, float(c_.size()) / 60.f), 1); }

bool UyumOlcer::kare(const uint8_t *y, int satir, int64_t ns) {
    if (s_.tamam) return true;
    if (!ilk_) ilk_ = ns;
    std::swap(o_, y_);
    const int W = en_ / 2, H = boy_ / 2, w = W / 2, h = H / 2;
    for (int j = 0; j < H; j++) { const uint8_t *a = y + 2 * j * satir, *b = a + satir; uint8_t *d = &y_[0][size_t(j * W)]; for (int i = 0; i < W; i++) d[i] = uint8_t((a[2 * i] + a[2 * i + 1] + b[2 * i] + b[2 * i + 1] + 2) >> 2); }
    for (int j = 0; j < h; j++) { const uint8_t *a = &y_[0][size_t(2 * j * W)], *b = a + W; uint8_t *d = &y_[1][size_t(j * w)]; for (int i = 0; i < w; i++) d[i] = uint8_t((a[2 * i] + a[2 * i + 1] + b[2 * i] + b[2 * i + 1] + 2) >> 2); }
    int64_t eski = oNs_; oNs_ = ns; if (!var_) { var_ = true; return false; }
    if (ns <= eski || ns - eski > 120000000 || j_.size() < 10) return false;
    // Baş yeterince dönüyor mu? Duran karelerin söyleyeceği yok
    if (boy(j_.back().w) < .12f) return ns - ilk_ > 45000000000LL ? (coz(), true) : false;
    Cift c{eski, ns, {}};
    const uint8_t *A = o_[0].data(), *B = y_[0].data(), *a4 = o_[1].data(), *b4 = y_[1].data(); const int GX = 10, GY = 7, R = 14;
    for (int gy = 0; gy < GY; gy++) for (int gx = 0; gx < GX; gx++) {
        float en = 0; int bx = 0, by = 0;               // bölgenin en belirgin köşesi (yarım boy)
        for (int Y = std::max(gy * H / GY, 12); Y < std::min((gy + 1) * H / GY, H - 12); Y += 3) for (int X = std::max(gx * W / GX, 12); X < std::min((gx + 1) * W / GX, W - 12); X += 3) {
            const uint8_t *q = A + Y * W + X; int n = 0; for (int d : {-3, 3, -3 * W, 3 * W}) n += std::abs(q[d] - q[0]) > 10; if (n < 2) continue;
            float a = 0, b = 0, d = 0; for (int j = -2; j <= 2; j++) for (int i = -2; i <= 2; i++) { const uint8_t *z = q + j * W + i; float gx1 = float(z[1] - z[-1]), gy1 = float(z[W] - z[-W]); a += gx1 * gx1; b += gx1 * gy1; d += gy1 * gy1; }
            float s = (a + d) * .5f - std::sqrt((a - d) * (a - d) * .25f + b * b); if (s > en) { en = s; bx = X; by = Y; }
        }
        if (en < 700) continue;
        // Çeyrek boyda kaba arama (9x9), sonra yarım boyda ince ayar
        int cx = bx / 2, cy = by / 2, K = 4; if (cx < K || cy < K || cx >= w - K || cy >= h - K) continue;
        int st = 0, sk = 0; for (int j = -K; j <= K; j++) for (int i = -K; i <= K; i++) { int g = a4[(cy + j) * w + cx + i]; st += g; sk += g * g; }
        float vs = float(sk) - float(st) * float(st) / 81; if (vs < 500) continue;
        float ei = -1, e2 = -1; int ox = 0, oy = 0;
        for (int dy = -R; dy <= R; dy++) for (int dx = -R; dx <= R; dx++) {
            int X = cx + dx, Y = cy + dy; if (X < K || Y < K || X >= w - K || Y >= h - K) continue;
            int t = 0, k = 0, m = 0; for (int j = -K; j <= K; j++) { const uint8_t *p = a4 + (cy + j) * w + cx - K, *q = b4 + (Y + j) * w + X - K; for (int i = 0; i < 9; i++) { t += q[i]; k += q[i] * q[i]; m += p[i] * q[i]; } }
            float v = float(k) - float(t) * float(t) / 81; if (v < 300) continue;
            float z = (float(m) - float(st) * float(t) / 81) / std::sqrt(v * vs);
            if (z > ei) { if (std::abs(dx - ox) + std::abs(dy - oy) > 3) e2 = ei; ei = z; ox = dx; oy = dy; } else if (z > e2 && std::abs(dx - ox) + std::abs(dy - oy) > 3) e2 = z;
        }
        if (ei < .85f || ei - e2 < .04f) continue;      // tekrar eden desen (raf, tuğla) yanıltmasın
        float px = float(bx + 2 * ox), py = float(by + 2 * oy); bool ol = true; float son = 9;
        for (int t = 0; t < 7 && ol; t++) {
            if (px < 7 || py < 7 || px > float(W - 8) || py > float(H - 8)) { ol = false; break; }
            float a = 0, b = 0, d = 0, ex = 0, ey = 0, ort = 0, D[121], Gx[121], Gy[121]; int n = 0; int X = int(px), Y = int(py); float fx = px - float(X), fy = py - float(Y);
            for (int j = -5; j <= 5; j++) for (int i = -5; i <= 5; i++, n++) {
                const uint8_t *q = B + (Y + j) * W + X + i, *p = A + (by + j) * W + bx + i;
                float v = (float(q[0]) * (1 - fx) + float(q[1]) * fx) * (1 - fy) + (float(q[W]) * (1 - fx) + float(q[W + 1]) * fx) * fy;
                Gx[n] = float(p[1] - p[-1]) * .5f; Gy[n] = float(p[W] - p[-W]) * .5f; D[n] = float(p[0]) - v; ort += D[n];
            }
            ort /= 121; for (int i = 0; i < 121; i++) { a += Gx[i] * Gx[i]; b += Gx[i] * Gy[i]; d += Gy[i] * Gy[i]; ex += Gx[i] * (D[i] - ort); ey += Gy[i] * (D[i] - ort); }
            float det = a * d - b * b; if (det < 1) { ol = false; break; }
            float dx = (d * ex - b * ey) / det, dy = (a * ey - b * ex) / det; px += dx; py += dy; son = std::hypot(dx, dy); if (son < .03f) break;
        }
        if (!ol || son > .3f || std::hypot(px - float(bx + 2 * ox), py - float(by + 2 * oy)) > 4) continue;
        c.e.push_back({float(bx) * 2 + .5f, float(by) * 2 + .5f, px * 2 + .5f, py * 2 + .5f});
    }
    if (c.e.size() >= 5) c_.push_back(std::move(c));
    if ((toplam_ > 2.2f && c_.size() >= 60) || c_.size() >= 240 || ns - ilk_ > 45000000000LL) { coz(); return true; }
    return false;
}
// Verilen ayarlarla: jiroskobun beklediği yer ile görülen yer arasındaki fark (piksel, kırpılmış ortalama)
float UyumOlcer::hataOlc(int aci, float f, float saat, bool ince) const {
    Q k = kameraYonu(aci); float top = 0; int n = 0; const float cx = float(en_) * .5f, cy = float(boy_) * .5f;
    for (size_t i = 0; i < c_.size(); i += ince ? 1 : 3) {
        const Cift &c = c_[i]; int64_t s = int64_t(double(saat) * 1e9);
        Q qa = donus(c.a + s), qb = donus(c.b + s); Q d = birim(tersi(birim(qb * k)) * birim(qa * k));
        V3 bas = dondur(qa, donme_) - dondur(qb, donme_), kay = dondur(tersi(birim(qb * k)), bas);   // boyun etrafında dönerken kameranın kendi yer değişimi
        V3 w = j_[ip_].w;
        for (const Es &e : c.e) {
            int gx = std::min(int(e.u1 * Uyum::GX / float(en_)), Uyum::GX - 1), gy = std::min(int(e.v1 * Uyum::GY / float(boy_)), Uyum::GY - 1); if (s_.kapali[gy * Uyum::GX + gx]) continue;
            V3 r = dondur(d, V3{(e.u1 - cx) / f, (e.v1 - cy) / f, 1}) + kay * (1 / 2.5f);
            r = r + capraz(r, dondur(tersi(k), w)) * ((e.v2 - e.v1) / float(boy_) * satir_);          // satır satır çekim
            float x = std::hypot(r.x / r.z * f + cx - e.u2, r.y / r.z * f + cy - e.v2);
            top += std::fmin(x, 6.f); n++;
        }
    }
    return n > 30 ? top / float(n) : 99;
}
void UyumOlcer::coz() {
    s_.tamam = true; ip_ = 0;
    if (c_.size() < 25) return;
    float en = 1e9f, f0 = odak_, s0 = 0; int a0 = aci_;
    auto bolge = [&] {                                   // başla birlikte dönen (görüntüde kıpırdamayan) yerler
        std::vector<int> dur(Uyum::GX * Uyum::GY), say(Uyum::GX * Uyum::GY);
        for (const Cift &c : c_) {
            Q d = tersi(donus(c.b)) * donus(c.a); if (2 * std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z) * odak_ < 5) continue;   // en az 5 piksellik dönüş
            for (const Es &e : c.e) {
                bool q = std::hypot(e.u2 - e.u1, e.v2 - e.v1) < 1.2f; int gx = int(e.u1 * Uyum::GX / float(en_)), gy = int(e.v1 * Uyum::GY / float(boy_));
                for (int y = gy - 1; y <= gy + 1; y++) for (int x = gx - 1; x <= gx + 1; x++) if (x >= 0 && y >= 0 && x < Uyum::GX && y < Uyum::GY) { say[size_t(y * Uyum::GX + x)]++; dur[size_t(y * Uyum::GX + x)] += q; }
            }
        }
        std::vector<uint8_t> k(say.size()); for (size_t i = 0; i < say.size(); i++) k[i] = dur[i] >= 3 && dur[i] * 5 > say[i] * 2;
        s_.kapaliSay = 0;                                // bir bölge pay bırak: kenarın hemen yanındaki nokta da kenarı içerir
        for (int y = 0; y < Uyum::GY; y++) for (int x = 0; x < Uyum::GX; x++) {
            bool v = false; for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) { int X = x + i, Y = y + j; if (X >= 0 && Y >= 0 && X < Uyum::GX && Y < Uyum::GY) v |= k[size_t(Y * Uyum::GX + X)] != 0; }
            s_.kapali[y * Uyum::GX + x] = v; s_.kapaliSay += v;
        }
    };
    bolge();
    for (int a : {aci_, (aci_ + 180) % 360, (aci_ + 90) % 360, (aci_ + 270) % 360}) for (float s = -.08f; s < .081f; s += .01f) for (float o = .7f; o < 1.45f; o *= 1.07f) {
        float h = hataOlc(a, odak_ * o, s, false) * (a == aci_ ? 1 : 1.15f); if (h < en) { en = h; f0 = odak_ * o; s0 = s; a0 = a; }
    }
    for (float ds = .005f, df = .035f; ds > .0008f; ds *= .5f, df *= .5f) for (int t = 0; t < 2; t++) {
        float s1 = s0, f1 = f0; for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++) { float h = hataOlc(a0, f1 * (1 + df * float(j)), s1 + ds * float(i), true); if ((!i && !j) || h < en) { if (!i && !j && t + int(ds < .004f)) { en = std::fmin(en, h); continue; } en = h; s0 = s1 + ds * float(i); f0 = f1 * (1 + df * float(j)); } }
    }
    float kay = 0; int n = 0; for (const Cift &c : c_) for (const Es &e : c.e) { kay += std::fmin(std::hypot(e.u2 - e.u1, e.v2 - e.v1), 60.f); n++; }
    kay /= float(std::max(n, 1));
    s_.saat = s0; s_.odak = f0; s_.aci = a0; s_.hata = en / std::fmax(kay, 1.f);
    s_.iyi = s_.hata < .3f && s_.kapaliSay < Uyum::GX * Uyum::GY * 6 / 10 && std::fabs(s0) < .078f && f0 > odak_ * .72f && f0 < odak_ * 1.4f;
}
