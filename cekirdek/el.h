// El motoru: kamera karesinden iki elin 21 eklemini 3B olarak bulur.
//
// Yapay zekâyı kendisi çalıştırmaz: "şu modeli şu girdiyle çalıştır" der, platform
// çalıştırıp sonucu geri verir. Böylece model motoru (bugün TensorFlow Lite) bir gün
// değişirse ya da iş bilgisayara taşınırsa bu dosyaya dokunmak gerekmez.
//
//   kare(...)  ->  while (isVar(is)) { platform çalıştırır; sonuc(...); }  ->  eller()
#pragma once
#include "matematik.h"
#include "suzgec.h"
#include "el_kural.h"
#include <cstdint>
#include <vector>

struct KameraKaresi {
    const uint8_t *y, *u, *v;       // YUV 4:2:0
    int en, boy, ySatir, uvSatir, uvAdim;
    bool cevir;                     // 180 derece döndürülmüş say
    float odak;                     // piksel cinsinden odak uzaklığı
    int64_t ns;                     // çekildiği an (sensörlerle aynı saat)
};

enum ElModeli { AVUC_BUL = 0, EKLEM = 1 };
const int AVUC_GIRIS = 192, EKLEM_GIRIS = 224;

struct El {
    bool sag = false;
    float guven = 0;
    V3 p[21];                       // kamera eksenlerinde metre: x sağ, y yukarı, -z ileri
    float px[21][2];                // görüntüdeki yeri (piksel)
    V3 isaret{0, 0, 0};             // işaret ışını için avuç ortası: yönü az gecikmeli, uzaklığı çok sakin
    float tutma = 0;                // 0 açık, 1 parmaklar birleşik
    bool tutuyor = false;
    ElOlcu olcu;                    // parmak kuralının baktığı ölçüler
    bool emin = true;               // bu karede el gerçekten okunabildi mi (değilse son doğru hâli korunuyor)
};

class ElMotoru {
  public:
    ElMotoru();
    void kare(const KameraKaresi &);
    // Yapılacak iş varsa true; giris 192x192x3 ya da 224x224x3 float olarak doldurulur
    bool isVar(int &model, float *giris);
    // AVUC_BUL: a = 2016x18 kutular, b = 2016 puanlar
    // EKLEM:    a = 63 eklem, b = varlık, c = sağ/sol, d = 63 dünya eklemi
    void sonuc(const float *a, const float *b, const float *c, const float *d);
    void bolge(float o[4]) const { const Bolge &b = t_[sira_].b; o[0] = b.x; o[1] = b.y; o[2] = b.boy; o[3] = b.aci; }   // denemeler için
    void kuralKoy(const ElKural &k) { kural_ = k; }
    const std::vector<El> &eller() const { return cikti_; }

  private:
    struct Bolge { float x, y, boy, aci; };         // görüntüde döndürülmüş kare
    struct Takip {
        Bolge b;
        float taraf = 0;                // + sağ, - sol: biriken kanıt (kare sayısı gibi)
        bool sag = true;
        Suzgec yon[2], uzak{1.0f, 8}, uzakIsaret{.35f, 1.5f}, bicim[63];
        bool tutuyor = false; int gecis = 0;         // kural kaç karedir tersini söylüyor
        V3 son[21], aday[21]; bool sonVar = false; int bekle = 0, iyi = 0;
        int64_t ns = 0;
        Takip();
    };
    void kes(const Bolge &, int boy, float *cikis) const;
    void avucIsle(const float *kutu, const float *puan);
    void eklemIsle(const float *, float, float, const float *);

    ElKural kural_;
    KameraKaresi k_{};
    std::vector<Takip> t_;
    std::vector<El> cikti_;
    std::vector<float> ciktiTaraf_;
    Takip kayip_; int64_t kayipNs_ = 0;             // az önce kaybolan el: geri gelirse aynı eldir
    void birak(size_t i);
    std::vector<V3> capa_;
    size_t sira_ = 0;
    bool avucSirasi_ = false;
    int sonAvuc_ = 1000;
};
