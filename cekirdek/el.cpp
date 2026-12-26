#include "el.h"
#include "el_iskelet.h"
#include <algorithm>

namespace {
const float PI = 3.14159265f;
const size_t EN_COK_EL = 2;
float acisi(float x0, float y0, float x1, float y1) {       // bilekten orta parmağa giden yön "yukarı" olsun
    float a = PI / 2 - std::atan2(-(y1 - y0), x1 - x0);
    return a - 2 * PI * std::floor((a + PI) / (2 * PI));
}
}

ElMotoru::Takip::Takip() {
    for (Suzgec &s : yon) s = {1.6f, 7};
    for (Suzgec &s : bicim) s = {1.6f, 16};
}

ElMotoru::ElMotoru() {
    // Avuç modelinin sabit arama noktaları: 24x24 ızgarada 2'şer, 12x12'de 6'şar
    for (auto [g, n] : {std::pair{24, 2}, {12, 6}})
        for (int y = 0; y < g; y++) for (int x = 0; x < g; x++) for (int i = 0; i < n; i++)
            capa_.push_back({(x + .5f) / g, (y + .5f) / g, 0});
}

void ElMotoru::kare(const KameraKaresi &k) {
    k_ = k;
    cikti_.clear();
    ciktiTaraf_.clear();
    sira_ = 0;
    sonAvuc_++;
    // İki el de izleniyorsa arama yapma. Biri varsa ara sıra, hiç yoksa sık ara
    avucSirasi_ = t_.empty() ? sonAvuc_ >= 3 : t_.size() < EN_COK_EL && sonAvuc_ >= 8;
}

// Görüntüden döndürülmüş kare bir parçayı RGB float olarak keser
void ElMotoru::kes(const Bolge &b, int n, float *o) const {
    float c = std::cos(b.aci) * b.boy / n, s = std::sin(b.aci) * b.boy / n, yari = n / 2.f - .5f;
    for (int j = 0; j < n; j++)
        for (int i = 0; i < n; i++, o += 3) {
            float u = i - yari, v = j - yari, x = b.x + u * c - v * s, y = b.y + u * s + v * c;
            if (k_.cevir) { x = k_.en - 1 - x; y = k_.boy - 1 - y; }
            if (x < 0 || y < 0 || x >= k_.en - 1 || y >= k_.boy - 1) { o[0] = o[1] = o[2] = 0; continue; }
            int X = int(x), Y = int(y);
            float a = x - X, d = y - Y;
            const uint8_t *p = k_.y + Y * k_.ySatir + X, *q = p + k_.ySatir;
            float l = (p[0] * (1 - a) + p[1] * a) * (1 - d) + (q[0] * (1 - a) + q[1] * a) * d;
            int uv = (Y / 2) * k_.uvSatir + (X / 2) * k_.uvAdim;
            float U = k_.u[uv] - 128.f, V = k_.v[uv] - 128.f;
            o[0] = sikistir((l + 1.402f * V) / 255, 0, 1);
            o[1] = sikistir((l - .344f * U - .714f * V) / 255, 0, 1);
            o[2] = sikistir((l + 1.772f * U) / 255, 0, 1);
        }
}

bool ElMotoru::isVar(int &model, float *giris) {
    if (avucSirasi_) {
        model = AVUC_BUL;
        kes({(k_.en - 1) / 2.f, (k_.boy - 1) / 2.f, float(std::max(k_.en, k_.boy)), 0}, AVUC_GIRIS, giris);
        return true;
    }
    if (sira_ >= t_.size()) return false;
    model = EKLEM;
    kes(t_[sira_].b, EKLEM_GIRIS, giris);
    return true;
}

void ElMotoru::birak(size_t i) { kayip_ = t_[i]; kayipNs_ = k_.ns; t_.erase(t_.begin() + long(i)); }

void ElMotoru::sonuc(const float *a, const float *b, const float *c, const float *d) {
    if (avucSirasi_) { avucSirasi_ = false; sonAvuc_ = 0; avucIsle(a, b); }
    else eklemIsle(a, b[0], c[0], d);
}

void ElMotoru::avucIsle(const float *kutu, const float *puan) {
    struct Aday { float p, x, y, w, h, n[4]; };
    std::vector<Aday> ad;
    float olc = float(std::max(k_.en, k_.boy)), ox = (k_.en - olc) / 2, oy = (k_.boy - olc) / 2;
    for (size_t i = 0; i < capa_.size(); i++) {
        if (puan[i] < 0) continue;                       // sigmoid < 0,5
        const float *q = kutu + i * 18;
        auto X = [&](float v) { return (v / AVUC_GIRIS + capa_[i].x) * olc + ox; };
        auto Y = [&](float v) { return (v / AVUC_GIRIS + capa_[i].y) * olc + oy; };
        ad.push_back({1 / (1 + std::exp(-puan[i])), X(q[0]), Y(q[1]), q[2] / AVUC_GIRIS * olc, q[3] / AVUC_GIRIS * olc,
                      {X(q[4]), Y(q[5]), X(q[8]), Y(q[9])}});       // bilek ve orta parmak kökü
    }
    std::sort(ad.begin(), ad.end(), [](auto &p, auto &q) { return p.p > q.p; });
    for (const Aday &e : ad) {
        if (t_.size() >= EN_COK_EL) break;
        Takip t;
        t.b.aci = acisi(e.n[0], e.n[1], e.n[2], e.n[3]);
        float b = std::max(e.w, e.h);
        t.b.x = e.x + std::sin(t.b.aci) * b * .5f;        // avuçtan parmaklara doğru kaydır
        t.b.y = e.y - std::cos(t.b.aci) * b * .5f;
        t.b.boy = b * 2.6f;
        bool var = false;                                 // zaten izlenen elin üstündeyse yeni el değildir
        for (const Takip &o : t_) if (std::hypot(o.b.x - t.b.x, o.b.y - t.b.y) < .45f * std::max(o.b.boy, t.b.boy)) var = true;
        if (var) continue;
        if (kayipNs_ && k_.ns - kayipNs_ < 700000000 && std::hypot(kayip_.b.x - t.b.x, kayip_.b.y - t.b.y) < .9f * std::max(kayip_.b.boy, t.b.boy)) {
            t.taraf = kayip_.taraf; t.sag = kayip_.sag; kayipNs_ = 0;      // göz açıp kapayıncaya kadar kaybolan aynı el
        } else {                                          // ilk tahmin: kol hangi yandan geliyor (kamera kişinin gözünde)
            t.taraf = sikistir((t.b.x / k_.en - .5f) * 6 - std::sin(t.b.aci) * 3, -3, 3); t.sag = t.taraf > 0;
        }
        t_.push_back(t);
    }
}

void ElMotoru::eklemIsle(const float *e, float varlik, float sag, const float *w) {
    Takip &t = t_[sira_];
    if (varlik < .5f) { birak(sira_); return; }
    float dt = t.ns ? sikistir((k_.ns - t.ns) * 1e-9f, .001f, .2f) : .033f;
    t.ns = k_.ns;
    float c = std::cos(t.b.aci), s = std::sin(t.b.aci), olc = t.b.boy / EKLEM_GIRIS;

    // Sağ mı sol mu? Tek kamerada sağ elin avcu ile sol elin tersi neredeyse aynı şekildir; model
    // ara sıra karıştırır ve o anda parmak derinliğini de aynalar. Ama bir el takip sürerken taraf
    // değiştiremez: kanıtı biriktir, tek tük yanlış kareye kanma, yanlış karenin derinliğini geri çevir.
    // (Modelin puanı aynalanmış görüntüde "sol" demektir; arka kamerada "sağ" olur.)
    float ax = e[15] - e[0], ay = e[16] - e[1], bx = e[51] - e[0], by = e[52] - e[1];
    float acik = std::fabs(ax * by - ay * bx) / std::max(std::hypot(ax, ay) * std::hypot(bx, by), 1.f);
    float kanit = (sag * 2 - 1) * sikistir(acik / .5f, .1f, 1);               // yan duran elin oyu azdır
    t.taraf = sikistir(t.taraf + kanit, -60, 60);
    if (t.sag ? t.taraf < -3 : t.taraf > 3) t.sag = !t.sag;
    V3 W[21];
    for (int i = 0; i < 21; i++) W[i] = {w[i * 3], w[i * 3 + 1], w[i * 3 + 2]};
    V3 nrm = birim(capraz(W[5] - W[0], W[17] - W[0])) * (t.sag ? 1.f : -1.f);  // avcun baktığı yön
    float kivrim = 0;                                                         // parmaklar hep avuca doğru kıvrılır
    for (int i : {5, 9, 13, 17}) kivrim += nokta(W[i + 3] - W[i], nrm) / 4;
    if (kivrim < -.012f || ((sag > .5f) != t.sag && std::fabs(sag - .5f) > .2f && kivrim < .012f))
        for (V3 &p : W) p.z = -p.z;

    El el;
    V3 P[21];
    for (int i = 0; i < 21; i++) {
        float u = (e[i * 3] - EKLEM_GIRIS / 2.f) * olc, v = (e[i * 3 + 1] - EKLEM_GIRIS / 2.f) * olc;
        el.px[i][0] = t.b.x + u * c - v * s;
        el.px[i][1] = t.b.y + u * s + v * c;
        P[i] = {W[i].x * c - W[i].y * s, W[i].x * s + W[i].y * c, W[i].z};
    }

    // Sonraki karede bakılacak yer: parmak uçları hariç eklemleri saran kare
    const int cek[] = {0, 1, 2, 3, 5, 6, 9, 10, 13, 14, 17, 18};
    float mx = ((el.px[5][0] + el.px[13][0]) / 2 + el.px[9][0]) / 2, my = ((el.px[5][1] + el.px[13][1]) / 2 + el.px[9][1]) / 2;
    Bolge b;
    b.aci = acisi(el.px[0][0], el.px[0][1], mx, my);
    float C = std::cos(b.aci), S = std::sin(b.aci), x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
    for (int i : cek) {
        float x = el.px[i][0] * C + el.px[i][1] * S, y = -el.px[i][0] * S + el.px[i][1] * C;
        x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y);
    }
    float X = (x0 + x1) / 2, h = y1 - y0, Y = (y0 + y1) / 2 - .1f * h;
    b.x = X * C - Y * S; b.y = X * S + Y * C;
    b.boy = std::max(x1 - x0, h) * 2.0f;
    t.b = b;
    // Merkez görüntüden çıktıysa ya da iki takip aynı ele düştüyse bırak
    bool at = b.x < 0 || b.y < 0 || b.x > k_.en || b.y > k_.boy || b.boy < 24;
    for (size_t i = 0; i < sira_ && !at; i++) at = std::hypot(t_[i].b.x - b.x, t_[i].b.y - b.y) < .25f * b.boy;
    if (at) { birak(sira_); return; }

    // Uzaklık ve biçim birlikte: kemik boyları sabit bir el, görüntüdeki noktalara oturtulur.
    // Eksenler buradan sonra x sağ, y yukarı, -z ileri.
    float rx[21], ry[21];
    V3 bic[21], T;
    for (int i = 0; i < 21; i++) {
        rx[i] = (el.px[i][0] - k_.en / 2.f) / k_.odak; ry[i] = -(el.px[i][1] - k_.boy / 2.f) / k_.odak;
        bic[i] = {P[i].x, -P[i].y, -P[i].z};
    }
    for (int tur = 0; tur < 3; tur++) {
        float A[3][4] = {};
        for (int i = 0; i < 21; i++)
            for (int j = 0; j < 2; j++) {
                float r = j ? ry[i] : rx[i], q[4] = {j ? 0.f : 1.f, j ? 1.f : 0.f, r, -(j ? bic[i].y : bic[i].x) - r * bic[i].z};
                for (int m = 0; m < 3; m++) for (int n = 0; n < 4; n++) A[m][n] += q[m] * q[n];
            }
        for (int i = 0; i < 3; i++)
            for (int m = 0; m < 3; m++) if (m != i) {
                float f = A[m][i] / A[i][i];
                for (int n = i; n < 4; n++) A[m][n] -= f * A[i][n];
            }
        T = {A[0][3] / A[0][0], A[1][3] / A[1][1], -sikistir(-A[2][3] / A[2][2], .10f, 1.5f)};
        if (tur == 2) break;
        V3 G[21];
        for (int i = 0; i < 21; i++) { float z = std::min(T.z + bic[i].z, -.05f); G[i] = {-rx[i] * z, -ry[i] * z, z}; }
        ElPoz o;
        elKur(G, t.sag, o);
        for (int i = 0; i < 21; i++) bic[i] = V3{t.sag ? o.p[i].x : -o.p[i].x, o.p[i].y, o.p[i].z} - T;
    }
    V3 orta;
    for (int i : {0, 5, 9, 13, 17}) orta = orta + (bic[i] + T) * .2f;
    float hamZ = std::max(-orta.z, .08f), z = t.uzak(hamZ, dt);
    // Güven denetimi: model yanıldığında çoğunlukla kendi puanı düşer ya da el bir karede imkânsız biçimde değişir.
    // Öyle karede yer izlenir ama elin biçimi son doğru hâlinde kalır. Değişiklik sürerse (gerçekse) kabul edilir.
    bool emin = varlik > .8f; float fark = 0, adayFark = 0;
    for (int i = 0; i < 21; i++) { V3 q = bic[i] + T - orta; if (t.sonVar) fark += boy(q - t.son[i]) / 21; if (t.bekle) adayFark += boy(q - t.aday[i]) / 21; }
    bool kabul = !t.sonVar || (emin && fark < .020f) || (emin && t.bekle >= 1 && adayFark < .018f) || (emin && t.bekle >= 2) || t.bekle >= 7;
    if (kabul) { for (int i = 0; i < 21; i++) t.son[i] = bic[i] + T - orta; t.sonVar = true; t.bekle = 0; }
    else { for (int i = 0; i < 21; i++) { V3 q = bic[i] + T - orta; t.aday[i] = q; bic[i] = t.son[i] + orta - T; } t.bekle++; }
    t.iyi = emin ? std::min(t.iyi + 1, 30) : std::max(t.iyi - 1, 0);
    el.emin = kabul && emin;
    float yx = t.yon[0](orta.x / hamZ, dt), yy = t.yon[1](orta.y / hamZ, dt);
    for (int i = 0; i < 21; i++) {
        V3 q = bic[i] + T - orta;
        el.p[i] = V3{yx * z, yy * z, -z} + V3{t.bicim[i * 3](q.x, dt), t.bicim[i * 3 + 1](q.y, dt), t.bicim[i * 3 + 2](q.z, dt)};
    }

    // İşaret noktası: avucun sert kısmının ortalaması (parmak birleşince az oynar, titremesi az)
    float ix = 0, iy = 0;
    for (int i : {0, 5, 9, 13, 17}) { ix += el.px[i][0] / 5; iy += el.px[i][1] / 5; }
    float iz = t.uzakIsaret(hamZ, dt);
    el.isaret = {(ix - k_.en / 2.f) / k_.odak * iz, -(iy - k_.boy / 2.f) / k_.odak * iz, -iz};

    el.sag = t.sag;
    el.guven = varlik;
    // Parmak ölçüleri. Görüntüdeki uzaklık (2B) derinlikten çok daha güvenilirdir; ikisi birlikte sorulur
    const float ab = std::max(boy(P[0] - P[9]), .05f); auto iki = [&](int a, int b) { return std::hypot(rx[a] - rx[b], ry[a] - ry[b]) * hamZ / .092f; };
    el.olcu.v[0] = iki(4, 8); el.olcu.v[1] = boy(P[4] - P[8]) / ab; el.olcu.v[2] = std::fabs(P[4].z - P[8].z) / ab;
    el.olcu.v[3] = boy(P[4] - P[7]) / ab; el.olcu.v[4] = boy(P[8] - P[5]) / ab; el.olcu.v[5] = boy(P[4] - P[5]) / ab;
    el.tutma = kural_.yakinlik(el.olcu);
    if (el.emin) {                                       // tek karelik yanlış ne bassın ne bıraksın
        bool ters = t.tutuyor ? !kural_.tutar(el.olcu, .14f) : kural_.tutar(el.olcu);
        t.gecis = ters ? t.gecis + 1 : 0; if (t.gecis >= (t.tutuyor ? 3 : 2)) { t.tutuyor = !t.tutuyor; t.gecis = 0; }
    }
    el.tutuyor = t.tutuyor; if (el.tutuyor) el.tutma = std::fmax(el.tutma, .9f);
    if (!cikti_.empty() && cikti_[0].sag == el.sag) {                         // ikisi de aynı taraf olamaz
        if (std::fabs(t.taraf) < std::fabs(ciktiTaraf_[0])) el.sag = !el.sag; else cikti_[0].sag = !cikti_[0].sag;
    }
    sira_++;
    if (t.iyi < 3 && t.taraf > -20 && t.taraf < 20) return;                   // yeni belirdi: birkaç kare emin olmadan gösterme (duvardaki leke el sanılmasın)
    ciktiTaraf_.push_back(t.taraf);
    cikti_.push_back(el);
}
