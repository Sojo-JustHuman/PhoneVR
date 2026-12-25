// Konum motoru (6DoF): başın odadaki yerini tek kamera + jiroskop + ivme ölçerle bulur.
//
// Yöntem (MSCKF + harita): görüntüde köşe gibi belirgin noktalar seçilip kareden kareye izlenir. Aynı nokta
// başın son birkaç yerinden görülünce, o yerlerin birbirine uyması gerekir; Kalman süzgeci buna göre düzeltilir.
// Yeri kesinleşen noktalar haritaya girer: görüntüden çıkıp geri gelince tanınır ve birikmiş kayma silinir.
// Gerçek ölçek (metre) ivme ölçerden gelir.
//
// Dış kütüphane kullanmaz. Eksenler: dünya y yukarı; gövde = telefonun sensör eksenleri; kamera x sağ, y aşağı, z ileri.
#pragma once
#include "matematik.h"
#include <cstdint>
#include <vector>

struct KonumAyar {
    int en = 640, boy = 480;
    float odak = 480;           // piksel
    int aci = 90;               // telefonun bildirdiği kamera açısı
    Q kamera;                   // kamera -> gövde dönüşü (kameraYonu ile bulunur)
    V3 kol;                     // kameranın gövdedeki yeri (metre)
    V3 boyun;                   // başın etrafında döndüğü nokta (boyun), gövde eksenlerinde
    float satirSn = .020f;      // ilk satırla son satırın çekilişi arasındaki süre
    const uint8_t *kapali = nullptr;    // 32x24 bölge: 1 olan yerlere bakılmaz (görüntüye giren gözlük kenarı)
    int hedef = 32;             // aynı anda izlenecek nokta
};
Q kameraYonu(int sensorAcisi);  // Android SENSOR_ORIENTATION (0/90/180/270), arka kamera

enum KonumDurum { KONUM_YOK, KONUM_ISINIYOR, KONUM_IYI, KONUM_KAYIP };
struct KonumOlcum {
    int izlenen = 0, harita = 0, denenen = 0;
    float ms = 0, belirsizlik = 0;  // işlem süresi, konumun tahmini hatası (m)
    float parlaklik = 0;            // 0..255
    int aday = 0;                   // görüntünün kaç bölgesinde (12x9) belirgin nokta var
};

class KonumMotoru {
  public:
    void baslat(const KonumAyar &, Q govde, V3 jirSapma, int64_t ns, V3 yer = {});
    bool calisiyor() const { return basladi_; }
    void hedefKoy(int n) { a_.hedef = n; }      // çalışırken nokta sayısını değiştir (yeniden başlatmadan)
    // Aynı iş parçacığından, zaman sırasıyla. Kareden önce o ana kadarki sensör değerleri verilmiş olmalı
    void sensor(V3 jir, V3 ivme, int64_t ns);
    // maske: bakılmayacak daireler (eller) x,y,yarıçap (piksel)
    KonumDurum kare(const uint8_t *y, int satir, int64_t ns, const float (*maske)[3] = nullptr, int maskeN = 0);

    V3 yer() const { return p_; }
    V3 hiz() const { return v_; }
    Q yon() const { return q_; }
    V3 jirSapma() const { return bg_; }
    V3 ivmeSapma() const { return ba_; }
    int64_t zaman() const { return t_; }
    float odak() const { return float(f_); }
    KonumDurum durum() const { return durum_; }
    const KonumOlcum &olcum() const { return olc_; }
    struct Goru { int no; float u, v; bool harita; };
    void gorulen(std::vector<Goru> &) const;    // son karede izlenen noktalar (kayıt için)

  private:
    static const int TABAN = 23, KLON = 11, HARITA = 60, ENCOK = TABAN + 6 * (KLON + 1) + 3 * HARITA;   // durum boyu
    static const int YAMA = 25;         // saklanan parçanın kenarı
    struct Klon { Q q; V3 p, w, v; int no; int64_t ns; };   // başın geçmişteki bir kare anındaki yeri
    struct Bakis { int no; float u, v; };
    struct Nokta {
        int yer = -1;                   // haritadaysa durum dizisindeki yeri, değilse -1
        V3 X;                           // harita: dünyadaki yeri. izlenen: en iyi tahmin
        std::vector<Bakis> b;           // henüz kullanılmamış görüşler (yalnız izlenen)
        uint8_t yama[3][YAMA * YAMA];   // ilk görüldüğü andaki görüntü, 3 boyda
        Q rq; V3 rp;                    // o andaki kamera
        float u = 0, v = 0; int uNo = 0;// son görüldüğü yer ve kare
        int gorme = 0, deneme = 0, kayip = 0, no = 0;
    };
    struct Resim { int en, boy; std::vector<uint8_t> p; };
    struct Imu { V3 w, a; int64_t ns; };
    struct Turev { double T[2][3], Y[2][3], K[2][8], X[2][3]; };    // açı, yer, kalibrasyon (kol 3, dönüş 3, odak, zaman), nokta
    struct Satirlar { std::vector<double> h; int n = 0; };          // sıkışık H (ORT sütun) + kalan

    static const int ORT = 8 + 6 * (KLON + 1);          // kalibrasyon + klonlar
    double &P(int r, int c) { return P_[size_t(r) * ENCOK + size_t(c)]; }
    void ilerle(V3 w, V3 a, float dt);
    void kovaryansIlerle();
    void sifirla(int64_t ns);
    bool izdusum(Q q, V3 p, V3 w, V3 v, V3 X, float satir, float &u, float &vv, Turev *) const;
    void anKamera(Q q, V3 p, V3 w, V3 v, float satir, Q &cq, V3 &cp) const;
    bool bul(const Nokta &, V3 X, float &u, float &v, float yaricap, float &benzer);
    bool duzelt1(Nokta &, float u, float v);
    void duzeltCok(Satirlar &);
    void hizSifir(double sigma);
    bool tekSatir(const int *ix, const double *kat, int m, double r, double sigma);
    bool boyunSabit(double sigma);
    float paralaks() const;
    void uygula(const double *dx);
    void klonla();
    void klonSil(int i);
    void sil(int yer, int boy);
    bool ucgenle(const Nokta &, V3 &X, double &goreli) const;
    int noktaSatir(Nokta &, bool haritaya, Satirlar &);  // 0 olmadı, 1 kullanıldı, 2 haritaya girdi
    void kose(const float (*maske)[3], int maskeN, int istenen);
    void piramit(const uint8_t *, int satir);

    KonumAyar a_;
    bool basladi_ = false;
    KonumDurum durum_ = KONUM_YOK;
    KonumOlcum olc_;
    Q q_; V3 p_, v_, bg_, ba_, kol_; Q kq_; double f_ = 480, td_ = 0;
    int64_t t_ = 0; V3 sonW_, sonA_; V3 w_;
    int n_ = TABAN;
    std::vector<double> P_;
    double Fi_[9][15], Qi_[9][9];       // kare arası birikmiş geçiş
    double sureI_ = 0;
    int64_t duzNs_ = 0;                 // görüntüyle son düzeltme anı
    std::vector<Klon> kl_;
    std::vector<Nokta> no_;
    std::vector<Imu> bekle_;
    Resim r_[3];
    int iyiKare_ = 0, kotuKare_ = 0, kareNo_ = 0, noktaNo_ = 0;
    std::vector<uint8_t> kapali_;
    bool kapaliMi(float u, float v) const { return !kapali_.empty() && kapali_[size_t(int(sikistir(v / float(a_.boy) * 24, 0, 23)) * 32 + int(sikistir(u / float(a_.en) * 32, 0, 31)))]; }
    float derinlik_ = 2.5f;             // sahnenin ortalama uzaklığı
    V3 durO_, durA_; float durV_ = 1, durVa_ = 10;
};
