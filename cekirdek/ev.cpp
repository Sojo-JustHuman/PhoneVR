#include "ev.h"
#include "el_iskelet.h"
#include "bilgisayar.h"
#include "hareket.h"
#include "doku.h"
#include "sahne.h"
#include "yazi_verisi.h"
#include <GLES3/gl3.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <mutex>

namespace {
const float GOZ_YUKSEKLIGI = 1.5f;
const float BEKLEME = 1.1f;                 // bir düğmeye kaç saniye bakınca seçilir
const float TAHMIN = 0.030f;                // çizilen karenin ekrana çıkma süresi (sn)
const V3 PANEL{0, 1.64f, -2.0f};            // menü panelinin ortası
const float PANEL_EN = 1.72f, PANEL_BOY = 0.98f;

struct Renk4 { uint8_t r, g, b, a; };
constexpr Renk4 rk(uint32_t h, float a = 1) { return {uint8_t(h >> 16), uint8_t(h >> 8), uint8_t(h), uint8_t(a * 255)}; }
const Renk4 ZEMIN = rk(0x1d2a27, .94f), KART = rk(0x2f423c), KART_USTU = rk(0x46655a), YAZI = rk(0xf5efe2),
            SOLUK = rk(0xb3c0b6), VURGU = rk(0xf0b354), KAPALI = rk(0x25332f);

const char *ODA_V = R"(#version 300 es
layout(location=0) in vec3 p; layout(location=1) in vec4 renk; layout(location=2) in vec3 uv; layout(location=3) in vec2 iv;
uniform mat4 M;
out mediump vec3 vr; out highp vec3 vu; out highp vec2 vi;
void main(){ vr=renk.rgb; vu=uv; vi=iv; gl_Position=M*vec4(p,1.0); })";
const char *ODA_F = R"(#version 300 es
precision mediump float; precision mediump sampler2DArray;
in mediump vec3 vr; in highp vec3 vu; in highp vec2 vi; out vec4 c;
uniform sampler2DArray malzeme, manzara; uniform sampler2D isik;
uniform vec3 W, L, A, abajur; uniform vec3 gorunum;      // gorunum: önceki, sonraki, karışım
void main(){
  if(vu.z>6.5){ vec3 a=texture(manzara,vec3(vu.xy,gorunum.x)).rgb, b=texture(manzara,vec3(vu.xy,gorunum.y)).rgb; c=vec4(mix(a,b,gorunum.z),1.0); return; }
  if(vu.z>5.5){ c=vec4(vr*abajur*(0.82+0.18*sin(vu.y*10.0)),1.0); return; }
  vec3 t=texture(malzeme,vu).rgb*vr; t*=t;
  vec3 l=texture(isik,vi).rgb; l*=l;
  vec3 r=t*(l.r*W+l.g*L+l.b*A);
  r=r*(1.0+r*0.12)/(1.0+r*0.62);
  c=vec4(sqrt(r),1.0);
})";
const char *PANEL_V = R"(#version 300 es
layout(location=0) in vec3 p; layout(location=1) in vec4 renk; layout(location=2) in vec2 uv; layout(location=3) in vec4 par;
uniform mat4 M;
out vec4 vr; out highp vec2 vu; flat out highp vec4 vp;
void main(){ vr=renk; vu=uv; vp=par; gl_Position=M*vec4(p,1.0); })";
// par.w türü: 0 yuvarlak köşeli kutu, 1 harf, 2 halka/yay, 3 alev
const char *PANEL_F = R"(#version 300 es
precision highp float;
in vec4 vr; in vec2 vu; flat in vec4 vp; out vec4 c;
uniform sampler2D yazi; uniform float zaman; uniform float kalinlik;
float g(vec2 q){ vec2 i=floor(q),f=fract(q); f=f*f*(3.0-2.0*f); vec4 h=fract(sin(vec4(dot(i,vec2(41.3,289.1)),dot(i+vec2(1,0),vec2(41.3,289.1)),dot(i+vec2(0,1),vec2(41.3,289.1)),dot(i+vec2(1,1),vec2(41.3,289.1))))*4375.5); return mix(mix(h.x,h.y,f.x),mix(h.z,h.w,f.x),f.y); }
void main(){
  float a;
  if(vp.w<0.5){ vec2 q=abs(vu)-vp.xy+vp.z; float d=length(max(q,0.0))+min(max(q.x,q.y),0.0)-vp.z; a=clamp(0.5-d/fwidth(vu.x+vu.y)*1.4,0.0,1.0); }
  else if(vp.w<1.5){ float d=texture(yazi,vu).r-0.5; vec2 k=fwidth(vu)*vec2(textureSize(yazi,0)); float px=vp.x*255.0/127.0/max(length(k)*0.7071,1e-4); a=clamp(d*px+0.5,0.0,1.0); }
  else if(vp.w<2.5){ float r=length(vu), w=max(fwidth(r),1e-5); a=clamp((vp.y-abs(r-vp.x))/w+0.5,0.0,1.0); float k=atan(vu.x,vu.y)/6.2831853; k=k<0.0?k+1.0:k; a*=step(k,vp.z); }
  else { vec2 q=vu; float t=zaman*1.7+vp.x*9.0; float n=g(vec2(q.x*4.0+vp.x*7.0,q.y*3.0-t*1.6))*0.6+g(vec2(q.x*9.0,q.y*6.0-t*2.6))*0.4;
    float en=(1.0-q.y)*0.95; float s=1.0-abs(q.x+(n-0.5)*0.55*q.y)/max(en,0.02); float f=smoothstep(0.0,0.75,s*1.25-q.y*1.15+n*0.75-0.12);
    f*=smoothstep(0.0,0.06,q.y)*smoothstep(1.0,0.75,q.y); vec3 r=mix(vec3(0.95,0.22,0.03),vec3(1.0,0.82,0.38),smoothstep(0.35,0.95,f)); c=vec4(r*f,0.0); return; }
  c=vec4(vr.rgb*vr.a*a,vr.a*a);
})";
const char *EKRAN_V = R"(#version 300 es
layout(location=0) in vec2 p; layout(location=1) in vec2 uv; uniform float yon; out highp vec2 vu;
void main(){ vu=uv; gl_Position=vec4(p*yon,0.0,1.0); })";
const char *EKRAN_F = R"(#version 300 es
precision mediump float; in highp vec2 vu; uniform sampler2D goz; out vec4 c;
void main(){ highp vec2 k=min(vu,1.0-vu); float s=smoothstep(0.0,0.025,min(k.x,k.y)); c=vec4(texture(goz,vu).rgb*s,1.0); })";

GLuint program(Platform &p, const char *v, const char *f) {
    GLuint pr = glCreateProgram();
    for (int i = 0; i < 2; i++) {
        GLuint s = glCreateShader(i ? GL_FRAGMENT_SHADER : GL_VERTEX_SHADER);
        const char *k = i ? f : v;
        glShaderSource(s, 1, &k, nullptr);
        glCompileShader(s);
        GLint ok; glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
        if (!ok) { char g[1024]; glGetShaderInfoLog(s, sizeof g, nullptr, g); p.bilgi(std::string("golgelendirici: ") + g); }
        glAttachShader(pr, s);
        glDeleteShader(s);
    }
    glLinkProgram(pr);
    GLint ok; glGetProgramiv(pr, GL_LINK_STATUS, &ok);
    if (!ok) { char g[1024]; glGetProgramInfoLog(pr, sizeof g, nullptr, g); p.bilgi(std::string("baglama: ") + g); }
    return pr;
}
struct PanelKose { float p[3]; Renk4 r; float uv[2]; float par[4]; };

struct IsikAyari { V3 pencere, lamba, ates; float abajur; const char *ad; };
const IsikAyari ISIKLAR[3] = {{{12.0f, 12.3f, 12.8f}, {.6f, .42f, .24f}, {1.1f, .55f, .22f}, .85f, "Gündüz"},
                              {{4.2f, 2.5f, 1.9f}, {2.3f, 1.62f, .95f}, {2.6f, 1.22f, .5f}, 1.0f, "Akşam"},
                              {{.35f, .5f, .9f}, {2.1f, 1.42f, .78f}, {2.9f, 1.3f, .5f}, 1.0f, "Gece"}};
const V3 KAMERA{-.060f, .022f, -.065f};     // arka kameranın iki gözün ortasına göre yeri (telefon yatay)
const float EL_BIRAKMA = .25f;              // el görünmez olunca bu kadar daha tutulur (sn)

const char *EL_V = R"(#version 300 es
layout(location=0) in vec3 p; layout(location=1) in vec3 n; layout(location=2) in vec4 j; layout(location=3) in vec4 w;
uniform mat4 M; uniform vec4 kq[25]; uniform vec3 kp[25]; uniform vec3 kb[25]; uniform float yan;
out vec3 vn; out vec3 vp; out vec3 vb; out float ic;
vec3 don(vec4 q, vec3 v){ vec3 t=2.0*cross(q.xyz,v); return v+q.w*t+cross(q.xyz,t); }
void main(){ vec3 d=vec3(0.0), m=vec3(0.0), a=vec3(0.0);
  for(int i=0;i<4;i++){ int k=int(j[i]+0.5); d+=w[i]*(don(kq[k],p-kb[k])+kp[k]); m+=w[i]*don(kq[k],n); }
  d.x*=yan; m.x*=yan; vn=m; vp=d; vb=p; ic=n.x; gl_Position=M*vec4(d,1.0); })";
const char *EL_F = R"(#version 300 es
precision highp float; in vec3 vn; in vec3 vp; in vec3 vb; in float ic; out vec4 c;
uniform float gorunur, tutma; uniform vec3 goz, isikR, isikY, ortam, kb[25];
void main(){ vec3 n=normalize(vn), g=normalize(goz-vp), l=normalize(isikY-vp);
  float k=pow(1.0-clamp(dot(n,g),0.0,1.0),3.0), yum=clamp(dot(n,l)*0.6+0.4,0.0,1.0);
  vec3 ten=mix(vec3(0.70,0.82,0.80),vec3(0.98,0.84,0.76),smoothstep(-0.35,0.45,-ic));   // elin tersi serin, avuç içi sıcak
  vec3 r=ten*(ortam*(0.75+0.25*n.y)+isikR*yum)+isikR*pow(max(dot(n,normalize(l+g)),0.0),40.0)*0.18+k*vec3(0.55,0.95,0.86)*0.5;
  float u=min(distance(vb,kb[4]),distance(vb,kb[9]));
  r=mix(r,vec3(1.0,0.72,0.30),smoothstep(0.024,0.004,u)*tutma);
  float a=smoothstep(0.074,0.040,vb.y)*gorunur*(0.93+0.07*k); c=vec4(r*a,a); })";

// Bilgisayar ekranı. HARICI: Android'in video dokusu; değilse sıradan doku (denemeler)
const char *VIDEO_V = R"(#version 300 es
layout(location=0) in vec2 p; uniform mat4 M, D; uniform vec4 b; out vec2 uv;
void main(){ uv=(D*vec4(p.x*0.5+0.5,p.y*0.5+0.5,0.0,1.0)).xy; gl_Position=M*vec4(b.x+p.x*b.z,b.y+p.y*b.w,0.0,1.0); })";
const char *VIDEO_F = R"(
precision highp float; in vec2 uv; out vec4 c;
// Yazılar uzaktan titremesin: piksel başına dört örnek
void main(){ vec2 x=dFdx(uv), y=dFdy(uv); vec3 r=texture(d,uv+x*0.125+y*0.375).rgb+texture(d,uv-x*0.125-y*0.375).rgb+texture(d,uv+x*0.375-y*0.125).rgb+texture(d,uv-x*0.375+y*0.125).rgb; c=vec4(r*0.25,1.0); })";

// Oyun karesi: çizildiği andan beri baş döndüyse görüntüyü o kadar kaydır (bakış, ağın gecikmesini beklemesin)
const char *OYUN_V = R"(#version 300 es
layout(location=0) in vec2 p; uniform vec4 g; uniform mat3 R; out vec3 y;
void main(){ y=R*vec3(mix(-g.x,g.y,p.x*0.5+0.5),mix(-g.z,g.w,p.y*0.5+0.5),-1.0); gl_Position=vec4(p,0.0,1.0); })";
const char *OYUN_F = R"(
precision highp float; in vec3 y; out vec4 c; uniform mat4 D; uniform vec4 f; uniform float goz;
void main(){ c=vec4(0.0,0.0,0.0,1.0); if(y.z>-0.05) return; vec2 t=y.xy/-y.z, u=vec2((t.x+f.x)/(f.x+f.y),(t.y+f.z)/(f.z+f.w));
  vec2 k=smoothstep(vec2(0.0),vec2(0.02),u)*smoothstep(vec2(0.0),vec2(0.02),1.0-u); u.x=(clamp(u.x,0.001,0.999)+goz)*0.5;
  c.rgb=texture(d,(D*vec4(u,0.0,1.0)).xy).rgb*k.x*k.y; })";

enum Sayfa { ANA, AYAR, OLCUM, SONUC, PC, TANIT };
enum Dugme { YOK, BILGISAYAR, ISIK, GOZLUK, ORTALA, KAYIT, HAREKET, TAMAM, VAZGEC, KES, TEKRAR, ISARET, SAGTIK, KAYDIR, ELTANIT, GERI, VARSAYILAN, PC0 = 50, AZ0 = 100, COK0 = 200 };
struct Alan { int id; float x, y, en, boy; bool acik, tekrar; };

uint32_t sonrakiHarf(const char *&s) {                  // UTF-8
    uint8_t c = uint8_t(*s++);
    if (c < 0x80) return c;
    int n = c >= 0xE0 ? 2 : 1;
    uint32_t k = c & (n == 2 ? 0x0F : 0x1F);
    while (n-- && *s) k = k << 6 | (uint8_t(*s++) & 0x3F);
    return k;
}
const Harf &harf(uint32_t k) {
    for (const Harf &h : HARFLER) if (h.kod == k) return h;
    return HARFLER['?' - 32];
}
float yaziEni(const char *s, float b) { float x = 0; while (*s) x += harf(sonrakiHarf(s)).ileri * b; return x; }
}

// Elin evdeki hali: dünya koordinatında, kareler arasında yumuşatılmış
struct EvEli {
    V3 hedef[21], p[21];
    float tutma = 0; bool tutuyor = false, oncekiTutus = false;
    double sonGorulme = -10; float gorunur = 0;
    Suzgec yaw{1.2f, 12}, pitch{1.2f, 12};              // ışının tek süzgeci: üst üste süzgeç işareti geciktirir
    float hy = 0, hp = 0, cy = 0, cp = 0;               // ışının hedef ve çizilen açısı
    struct { double t = -1; float x = 0, y = 0; } iz[16]; int izN = 0;   // işaretin son yerleri
    bool panelde = false; float bx = 0, by = 0, kx = 0, ky = 0; bool kitli = false, oncekiPanel = false;
    float basiliSure = 0; ElOlcu olcu; bool emin = true; V3 yer;
};

struct Ev::Ic {
    Platform &pl;
    std::mutex kilit;                                   // sensörler başka iş parçacığından gelir
    KafaTakibi kafa;
    EkranBilgisi ek;
    GozlukProfili g;
    bool sabit = false; Q sabitYon;

    Hareket hareket;                                    // baş hareketi (6DoF)
    int hKayit = 0; float hTaban = 60, kameraSure = 0; bool hAcildi = false;   // kayıt: 0 hiç ölçülmedi, 1 tam, 2 hafif, 3 uygun değil, 4 kapatıldı
    float maske[2][3]; int maskeN = 0;                  // ellerin görüntüdeki yeri (kilit altında)
    int denemeSayfa = -1; float denemeIler = 0;
    Bilgisayar pc; ag::Kimlik pcKimlik{}; bool pcKimlikVar = false; std::string pcSon; bool pcOtoDene = true; ag::Girdi pcGir; float pcEn = 2.2f, pcSag = 0; bool pcSol = false; double pcBas = 0;
    std::vector<Bilgisayar::Bulunan> pcListe; Bilgisayar::Bilgi pcB; std::string telefonAdi = "Telefon";
    GLuint vP = 0, vVao = 0, vVbo = 0, vDoku = 0; GLenum vHedef = 0; float vMat[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}; bool vVar = false;
    // VR oyunu: gelen karelerin hangi başla çizildiği ve yollanan başların anı
    GLuint oP = 0; std::mutex oKilit; struct OyunKare { int sira = 0; bool vr = false; ag::KareOn on; } oKare[64]; int oSira = 0, vSira = 0; OyunKare oSon; uint32_t pozNo = 0; double pozAn[256] = {}, pozSon = 0; float yas = 0;
    bool oyunVar() const { return pcEkran() && vVar && oSon.vr; }
    // Başla nişan (bilgisayar ekranında)
    bool basIsaret = true; Suzgec nisX{.9f, 9}, nisY{.9f, 9}; struct { double t = -1; float x = 0, y = 0; } nisIz[16]; int nisN = 0; float nisKx = 0, nisKy = 0, nisDx = 0, nisDy = 0; V3 nisEl; bool nisSur = false;
    bool sagKur = false, kaydiriyor = false; float kayY = 0; std::string agYazi; int agBilgi = 0;
    // Elini tanıt
    ElKural elKural; bool kuralYeni = true; std::vector<ElOrnek> tanit[2]; double tanitBas = -1, tanitGor = -10; ElOgrenme tanitSon; bool tanitBitti = false;
    static constexpr float T_FAZ = 1.7f; static const int T_TUR = 6;
    int tanitFaz(double t) const { return tanitBas < 0 ? -1 : int((t - tanitBas) / T_FAZ); }
    void tanitOrnek(const ElOlcu &o, double t) {
        tanitGor = t; int f = tanitFaz(t); if (f < 0 || f >= T_TUR * 2 || tanitBitti) return;
        if (std::fmod(t - tanitBas, T_FAZ) > .75) tanit[f / 2 % 2].push_back({o, f % 2 == 1});      // ilk 0,75 sn kişinin tepki süresi. Bir tur öğrenmeye, bir tur sınamaya
    }
    void tanitSayfasi(double t) {
        if (denemeSayfa >= 0) t = tanitBas + denemeIler;
        else if (tanitBas < 0) { if (t - tanitGor < .2) tanitBas = t + 1; }
        else if (!tanitBitti && t - tanitGor > 1.5) { tanitBas = -1; tanit[0].clear(); tanit[1].clear(); }  // el kayboldu: baştan
        const int f = tanitFaz(t); yazi("Elini tanıt", -.79f, .385f, .1f, YAZI);
        if (f >= T_TUR * 2 && !tanitBitti) {
            tanitBitti = true; tanitSon = elKuralOgren(tanit[0], tanit[1]); if (tanitSon.kabul) { std::lock_guard<std::mutex> l(kilit); elKural = tanitSon.kural; kuralYeni = true; } if (tanitSon.kabul) sakla();
            std::string s = "el kurali " + std::string(tanitSon.kabul ? "kabul " : "ret ") + tanitSon.kural.yaz(); pl.bilgi(s);
        }
        if (tanitBitti) {
            char b[120]; if (tanitSon.kabul) snprintf(b, sizeof b, "Sınamada %%%d doğru bildim, hazır ayar %%%d", int(tanitSon.yeni * 100), int(tanitSon.hazir * 100)); else snprintf(b, sizeof b, tanitSon.hazir > .9f ? "Hazır ayar sende zaten iyi çalışıyor (%%%d)" : "Yeterince iyi ayıramadım (%%%d). Işıkta tekrar dene", int((tanitSon.hazir > .9f ? tanitSon.hazir : tanitSon.yeni) * 100));
            yazi(tanitSon.kabul ? "Elini öğrendim" : "Ayar değişmedi", 0, .12f, .1f, tanitSon.kabul ? VURGU : YAZI, 1); yazi(b, 0, -.02f, .052f, SOLUK, 1);
            dugme(GERI, 0, -.3f, .7f, .16f); yazi("Tamam", 0, -.3f, .066f, YAZI, 1); return;
        }
        if (f < 0) { yazi("Elini kameranın önünde tut", 0, .1f, .08f, YAZI, 1); yazi("Avuç yana baksın, baş ve işaret parmağın görünsün", 0, -.03f, .052f, SOLUK, 1); }
        else {
            yazi(f % 2 ? "BİRLEŞTİR" : "AÇIK TUT", 0, .1f, .17f, f % 2 ? VURGU : YAZI, 1); yazi(f >= 4 ? "Bu arada elini biraz çevir, biraz gezdir" : f % 2 ? "Baş ve işaret parmağın değsin" : "Baş ve işaret parmağın ayrı dursun", 0, -.05f, .052f, SOLUK, 1);
            float e = 1.2f * sikistir(float((t - tanitBas) / (T_FAZ * T_TUR * 2)), .03f, 1); kutu(0, -.15f, 1.2f, .03f, .015f, rk(0x111a18)); kutu(-.6f + e / 2, -.15f, e, .03f, .015f, VURGU);
        }
        dugme(GERI, 0, -.33f, .6f, .13f); yazi("Vazgeç", 0, -.33f, .056f, YAZI, 1);
    }
    bool pcEkran() const { return sayfa == PC && pcB.durum == ag::Alici::BAGLI; }
    float pcBoy() const { return pcB.en > 0 ? pcEn * float(pcB.boy) / float(pcB.en) : pcEn * 9 / 16; }
    float alanEn() const { return pcEkran() ? pcEn + .34f : PANEL_EN; }
    float alanBoy() const { return pcEkran() ? pcBoy() + .5f : PANEL_BOY; }
    ElMotoru elMotoru;                                  // yalnızca kamera iş parçacığı dokunur
    int64_t elNs = 0; bool elCevir = false; int elEn = 640, elBoy = 480;
    KameraDurumu kamera = KAMERA_YOK;
    std::vector<El> gelen; int64_t gelenNs = 0; bool yeniEl = false; Q gelenYon; V3 gelenKayma; bool gelenTers = false;
    int elSay = 0; float elSn = 0;
    EvEli eller[2];                                     // 0 sol, 1 sağ
    int etkin = 1; double sonElPanel = -10;
    float govde = 0; bool govdeVar = false;             // gövdenin baktığı yön (başın değil)
    GLuint elP = 0, elVao = 0, elVbo = 0, elIbo = 0; int elIxN = 0;
    V3 elBag[25];

    GLuint oda = 0, panel = 0, ekranP = 0, odaVao = 0, odaVbo = 0, odaIbo = 0, pVao = 0, pVbo = 0, eVao = 0, eVbo = 0;
    GLuint dMalzeme = 0, dManzara = 0, dIsik = 0, dYazi = 0, gozDoku[2] = {}, gozFbo[2] = {}, cokFbo = 0, cokRenk = 0, cokDer = 0;
    int odaN = 0, gozEn = 0, gozBoy = 0, ornek = 4;
    bool gozYenile = true;
    std::vector<PanelKose> k;
    std::vector<Alan> alan;

    Sayfa sayfa = ANA;
    int bakilan = YOK; float sure = 0; bool kilitli = false; bool dokundu = false;
    int isik = -1, onceki = 0; float gecis = 1;
    double son = 0; float kareSn = 0; int kare = 0; double kareBas = 0; float ortalaMesaj = 0;

    explicit Ic(Platform &p) : pl(p) {
        GozlukProfili y; float s = 1;
        std::string a = p.ayarOku();
        if (sscanf(a.c_str(), "gozluk1 %f %f %f %f", &y.mercekAraligi, &y.ekranUzakligi, &y.dikeyKayma, &s) == 4) {
            y.egrilik = s; g = y; duzelt();
        }
        if (const char *h = strstr(a.c_str(), "kimlik ")) { char x[80]; if (sscanf(h, "kimlik %64s", x) == 1 && ag::onaltiliktan(x, pcKimlik.gizli, 32)) pcKimlikVar = true; }
        if (const char *h = strstr(a.c_str(), "acik ")) { char x[80]; if (sscanf(h, "acik %64s", x) != 1 || !ag::onaltiliktan(x, pcKimlik.acik, 32)) pcKimlikVar = false; }
        if (const char *h = strstr(a.c_str(), "elkural ")) { ElKural k; if (k.oku(h + 8)) elKural = k; }
        if (const char *h = strstr(a.c_str(), "isaret ")) basIsaret = h[7] != '1';
        if (const char *h = strstr(a.c_str(), "\npc ")) { char x[80]; if (sscanf(h, "\npc %64s", x) == 1) pcSon = x; }
        if (const char *h = strstr(a.c_str(), "hareket1 ")) sscanf(h, "hareket1 %d %f", &hKayit, &hTaban);
    }
    void duzelt() {
        g.mercekAraligi = sikistir(g.mercekAraligi, .050f, .076f);
        g.ekranUzakligi = sikistir(g.ekranUzakligi, .030f, .060f);
        g.dikeyKayma = sikistir(g.dikeyKayma, -.012f, .012f);
        g.egrilik = sikistir(g.egrilik, 0, 2);
    }
    void sakla() {
        char b[128];
        snprintf(b, sizeof b, "gozluk1 %.4f %.4f %.4f %.2f\nhareket1 %d %.1f", g.mercekAraligi, g.ekranUzakligi, g.dikeyKayma, g.egrilik, hKayit, hTaban);
        std::string s = b; if (pcKimlikVar) s += "\nkimlik " + ag::onaltilik(pcKimlik.gizli, 32) + "\nacik " + ag::onaltilik(pcKimlik.acik, 32); if (!pcSon.empty()) s += "\npc " + pcSon;
        if (elKural.ogrenildi) s += "\nelkural " + elKural.yaz();
        if (!basIsaret) s += "\nisaret 1";
        pl.ayarYaz(s);
    }

    // ------------------------------------------------------------ kurulum
    static GLuint doku(GLenum tur, bool mip, GLenum sar) {
        GLuint t; glGenTextures(1, &t); glBindTexture(tur, t);
        glTexParameteri(tur, GL_TEXTURE_MIN_FILTER, mip ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
        glTexParameteri(tur, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(tur, GL_TEXTURE_WRAP_S, sar); glTexParameteri(tur, GL_TEXTURE_WRAP_T, sar);
        return t;
    }
    void kur() {
        for (GLuint *x : {&cokFbo, &cokRenk, &cokDer, &gozDoku[0], &gozDoku[1], &gozFbo[0], &gozFbo[1]}) *x = 0;
        gozYenile = true;
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        oda = program(pl, ODA_V, ODA_F); panel = program(pl, PANEL_V, PANEL_F); ekranP = program(pl, EKRAN_V, EKRAN_F);
        glUseProgram(oda);
        glUniform1i(glGetUniformLocation(oda, "malzeme"), 0); glUniform1i(glGetUniformLocation(oda, "manzara"), 1);
        glUniform1i(glGetUniformLocation(oda, "isik"), 2);

        // Bazı telefonlar köşe filtrelemesini isteğe bağlı sunar: sor, varsa kullan
        bool keskin = false; GLint n = 0; glGetIntegerv(GL_NUM_EXTENSIONS, &n);
        for (int i = 0; i < n; i++) if (!strcmp((const char *)glGetStringi(GL_EXTENSIONS, i), "GL_EXT_texture_filter_anisotropic")) keskin = true;
        {
            auto v = malzemeDokulari();
            dMalzeme = doku(GL_TEXTURE_2D_ARRAY, true, GL_REPEAT);
            glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_RGB8, DOKU, DOKU, DOKU_KAT, 0, GL_RGB, GL_UNSIGNED_BYTE, v.data());
            glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
            if (keskin) glTexParameterf(GL_TEXTURE_2D_ARRAY, 0x84FE, 4.0f);
            v = manzaraDokulari();
            dManzara = doku(GL_TEXTURE_2D_ARRAY, true, GL_CLAMP_TO_EDGE);
            glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_RGB8, MANZARA_EN, MANZARA_BOY, 3, 0, GL_RGB, GL_UNSIGNED_BYTE, v.data());
            glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
        }
        auto v = pl.varlikOku("isik.ham");
        if (v.size() != size_t(HARITA * HARITA_BOY * 3)) { pl.bilgi("isik.ham eksik"); v.assign(HARITA * HARITA_BOY * 3, 120); }
        dIsik = doku(GL_TEXTURE_2D, false, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, HARITA, HARITA_BOY, 0, GL_RGB, GL_UNSIGNED_BYTE, v.data());
        v = pl.varlikOku("yazi.ham");
        if (v.size() != size_t(YAZI_EN * YAZI_BOY)) { pl.bilgi("yazi.ham eksik"); v.assign(YAZI_EN * YAZI_BOY, 0); }
        dYazi = doku(GL_TEXTURE_2D, true, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, YAZI_EN, YAZI_BOY, 0, GL_RED, GL_UNSIGNED_BYTE, v.data());
        glGenerateMipmap(GL_TEXTURE_2D);

        v = pl.varlikOku("oda.ham");
        const size_t koseN = v.size() / sizeof(OdaKose) / 4 * 4;
        if (!koseN) pl.bilgi("oda.ham eksik");
        std::vector<uint32_t> ix;
        for (uint32_t b = 0; b < koseN; b += 4) for (uint32_t i : {0u, 1u, 2u, 0u, 2u, 3u}) ix.push_back(b + i);
        odaN = int(ix.size());
        glGenVertexArrays(1, &odaVao); glBindVertexArray(odaVao);
        glGenBuffers(1, &odaVbo); glBindBuffer(GL_ARRAY_BUFFER, odaVbo);
        glBufferData(GL_ARRAY_BUFFER, koseN * sizeof(OdaKose), v.data(), GL_STATIC_DRAW);
        glGenBuffers(1, &odaIbo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, odaIbo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, ix.size() * 4, ix.data(), GL_STATIC_DRAW);
        const int S = sizeof(OdaKose);
        glVertexAttribPointer(0, 3, GL_FLOAT, false, S, (void *)offsetof(OdaKose, p));
        glVertexAttribPointer(1, 4, GL_UNSIGNED_BYTE, true, S, (void *)offsetof(OdaKose, r));
        glVertexAttribPointer(2, 3, GL_FLOAT, false, S, (void *)offsetof(OdaKose, uv));
        glVertexAttribPointer(3, 2, GL_FLOAT, false, S, (void *)offsetof(OdaKose, iv));
        for (int i = 0; i < 4; i++) glEnableVertexAttribArray(i);

        glGenVertexArrays(1, &pVao); glBindVertexArray(pVao);
        glGenBuffers(1, &pVbo); glBindBuffer(GL_ARRAY_BUFFER, pVbo);
        const int P = sizeof(PanelKose);
        glVertexAttribPointer(0, 3, GL_FLOAT, false, P, (void *)offsetof(PanelKose, p));
        glVertexAttribPointer(1, 4, GL_UNSIGNED_BYTE, true, P, (void *)offsetof(PanelKose, r));
        glVertexAttribPointer(2, 2, GL_FLOAT, false, P, (void *)offsetof(PanelKose, uv));
        glVertexAttribPointer(3, 4, GL_FLOAT, false, P, (void *)offsetof(PanelKose, par));
        for (int i = 0; i < 4; i++) glEnableVertexAttribArray(i);

        vP = vVao = vVbo = 0; vVar = false; elP = program(pl, EL_V, EL_F);
        glGenVertexArrays(1, &elVao); glBindVertexArray(elVao);
        v = pl.varlikOku("el.ham");                      // 25 eklem yeri, köşeler (yer, yön, 4 eklem, 4 ağırlık), üçgenler
        int32_t bas[2] = {0, 0};
        if (v.size() > 308) memcpy(bas, v.data(), 8);
        const size_t vb = size_t(bas[0]) * 32, yb = 308 + vb;
        if (!bas[0] || v.size() != yb + size_t(bas[1]) * 2) pl.bilgi("el.ham eksik");
        else {
            memcpy(elBag, v.data() + 8, 300);
            glGenBuffers(1, &elVbo); glBindBuffer(GL_ARRAY_BUFFER, elVbo); glBufferData(GL_ARRAY_BUFFER, vb, v.data() + 308, GL_STATIC_DRAW);
            glVertexAttribPointer(0, 3, GL_FLOAT, false, 32, nullptr); glVertexAttribPointer(1, 3, GL_FLOAT, false, 32, (void *)12);
            glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, false, 32, (void *)24); glVertexAttribPointer(3, 4, GL_UNSIGNED_BYTE, true, 32, (void *)28);
            for (int i = 0; i < 4; i++) glEnableVertexAttribArray(i);
            glGenBuffers(1, &elIbo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, elIbo); glBufferData(GL_ELEMENT_ARRAY_BUFFER, size_t(bas[1]) * 2, v.data() + yb, GL_STATIC_DRAW);
            elIxN = bas[1];
        }

        glGenVertexArrays(1, &eVao); glBindVertexArray(eVao);
        glGenBuffers(1, &eVbo); glBindBuffer(GL_ARRAY_BUFFER, eVbo);
        glVertexAttribPointer(0, 2, GL_FLOAT, false, 16, nullptr); glVertexAttribPointer(1, 2, GL_FLOAT, false, 16, (void *)8);
        glEnableVertexAttribArray(0); glEnableVertexAttribArray(1);
        glBindVertexArray(0);
        char b[200]; snprintf(b, sizeof b, "grafik: %s, %d yuzey", (const char *)glGetString(GL_RENDERER), int(koseN / 4));
        pl.bilgi(b);
    }

    void gozHedefleri() {
        gozYenile = false;
        glDeleteTextures(2, gozDoku); glDeleteFramebuffers(2, gozFbo); glDeleteFramebuffers(1, &cokFbo);
        glDeleteRenderbuffers(1, &cokRenk); glDeleteRenderbuffers(1, &cokDer);
        Gorus r = gozGorusu(g, ek, 0);
        float px = g.ekranUzakligi * ek.en / ek.enM * 0.9f;       // mercek ortasında ekran netliğine yakın
        gozEn = int(sikistir((r.sol + r.sag) * px, 480, 1280)); gozBoy = int(sikistir((r.alt + r.ust) * px, 480, 1280));
        glGenTextures(2, gozDoku); glGenFramebuffers(2, gozFbo);
        for (int i = 0; i < 2; i++) {
            glBindTexture(GL_TEXTURE_2D, gozDoku[i]);
            glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, gozEn, gozBoy);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glBindFramebuffer(GL_FRAMEBUFFER, gozFbo[i]);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, gozDoku[i], 0);
        }
        GLint enCok = 4; glGetIntegerv(GL_MAX_SAMPLES, &enCok); ornek = enCok < 4 ? enCok : 4;
        glGenFramebuffers(1, &cokFbo); glBindFramebuffer(GL_FRAMEBUFFER, cokFbo);
        glGenRenderbuffers(1, &cokRenk); glBindRenderbuffer(GL_RENDERBUFFER, cokRenk);
        glRenderbufferStorageMultisample(GL_RENDERBUFFER, ornek, GL_RGBA8, gozEn, gozBoy);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, cokRenk);
        glGenRenderbuffers(1, &cokDer); glBindRenderbuffer(GL_RENDERBUFFER, cokDer);
        glRenderbufferStorageMultisample(GL_RENDERBUFFER, ornek, GL_DEPTH_COMPONENT24, gozEn, gozBoy);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, cokDer);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) pl.bilgi("goz hedefi kurulamadi");
        std::vector<float> ag, a; const int N = 40;
        for (int goz = 0; goz < 2; goz++) {
            std::vector<float> v; bozulmaAgi(g, ek, goz, N, v);
            auto ekle = [&](int i, int j) { const float *q = &v[(j * (N + 1) + i) * 4]; ag.insert(ag.end(), q, q + 4); };
            for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) {
                ekle(i, j); ekle(i + 1, j); ekle(i + 1, j + 1); ekle(i, j); ekle(i + 1, j + 1); ekle(i, j + 1);
            }
        }
        glBindBuffer(GL_ARRAY_BUFFER, eVbo); glBufferData(GL_ARRAY_BUFFER, ag.size() * 4, ag.data(), GL_STATIC_DRAW);
    }

    // ------------------------------------------------------------ panel çizim parçaları (metre, panelin ortası 0,0)
    void dort(float x0, float y0, float x1, float y1, float z, Renk4 r, const float uv[4], const float par[4]) {
        const float X[4] = {x0, x1, x1, x0}, Y[4] = {y0, y0, y1, y1}, U[4] = {uv[0], uv[2], uv[2], uv[0]}, V[4] = {uv[1], uv[1], uv[3], uv[3]};
        for (int i : {0, 1, 2, 0, 2, 3}) k.push_back({{X[i], Y[i], z}, r, {U[i], V[i]}, {par[0], par[1], par[2], par[3]}});
    }
    void kutu(float x, float y, float en, float boy, float kose, Renk4 r, float z = 0) {
        float a = en / 2, b = boy / 2, p = .004f, uv[4] = {-a - p, -b - p, a + p, b + p}, par[4] = {a, b, kose, 0};
        dort(x - a - p, y - b - p, x + a + p, y + b + p, z, r, uv, par);
    }
    void halka(float x, float y, float yc, float kal, float oran, Renk4 r, float z = 0) {
        float a = yc + kal + .004f, uv[4] = {-a, -a, a, a}, par[4] = {yc, kal, oran, 2};
        dort(x - a, y - a, x + a, y + a, z, r, uv, par);
    }
    void yazi(const char *s, float x, float y, float b, Renk4 r, int hiza = 0, float z = 0) {   // y: harf gövdesinin ortası
        if (hiza) x -= yaziEni(s, b) * (hiza == 1 ? .5f : 1);
        y -= b * .345f;                                                                        // taban çizgisi
        while (*s) {
            const Harf &h = harf(sonrakiHarf(s));
            if (h.en) {
                float X = x + h.sol * b, Y = y - h.ust * b, e = h.en / YAZI_PX * b, u = h.boy / YAZI_PX * b;
                float uv[4] = {float(h.x) / YAZI_EN, float(h.y + h.boy) / YAZI_BOY, float(h.x + h.en) / YAZI_EN, float(h.y) / YAZI_BOY};
                float par[4] = {YAZI_PAY, 0, 0, 1};
                dort(X, Y - u, X + e, Y, z, r, uv, par);
            }
            x += h.ileri * b;
        }
    }
    void simge(int id, float x, float y, Renk4 r) {
        if (id == BILGISAYAR) {
            kutu(x, y + .012f, .105f, .072f, .009f, r); kutu(x, y + .012f, .087f, .054f, .004f, KAPALI);
            kutu(x, y - .032f, .014f, .02f, .002f, r); kutu(x, y - .044f, .05f, .009f, .004f, r);
        } else if (id == ISIK) {
            kutu(x, y, .046f, .046f, .023f, r);
            for (int i = 0; i < 4; i++) { float s = i < 2 ? (i ? 1.f : -1.f) : 0, t = i < 2 ? 0 : (i == 3 ? 1.f : -1.f);
                kutu(x + s * .044f, y + t * .044f, s != 0.f ? .022f : .009f, s != 0.f ? .009f : .022f, .004f, r); }
            for (int i = 0; i < 4; i++) kutu(x + (i & 1 ? .032f : -.032f), y + (i & 2 ? .032f : -.032f), .011f, .011f, .0055f, r);
        } else if (id == GOZLUK) {
            halka(x - .03f, y, .022f, .0045f, 1, r); halka(x + .03f, y, .022f, .0045f, 1, r); kutu(x, y + .004f, .014f, .008f, .003f, r);
        } else if (id == HAREKET) {                     // dört yana ok
            kutu(x, y, .07f, .008f, .004f, r); kutu(x, y, .008f, .07f, .004f, r);
            for (int i = 0; i < 4; i++) { float s = i < 2 ? (i ? 1.f : -1.f) : 0, t = i < 2 ? 0 : (i == 3 ? 1.f : -1.f); kutu(x + s * .04f, y + t * .04f, s != 0.f ? .012f : .026f, s != 0.f ? .026f : .012f, .005f, r); }
        } else {
            halka(x, y, .034f, .0045f, 1, r); kutu(x, y, .018f, .018f, .009f, r);
        }
    }
    bool ustunde(int id) const { return bakilan == id; }
    void dugme(int id, float x, float y, float en, float boy, bool acik = true, bool tekrar = false) {
        alan.push_back({id, x, y, en, boy, acik, tekrar});
        kutu(x, y, en, boy, .028f, !acik ? KAPALI : ustunde(id) ? KART_USTU : KART);
    }

    void anaSayfa(int saat, int dk) {
        yazi("Avuç", -.79f, .385f, .1f, YAZI);
        char b[32]; snprintf(b, sizeof b, "%02d:%02d", saat, dk);
        yazi(b, .79f, .385f, .1f, SOLUK, 2);
        const char *isikAd = ISIKLAR[isik].ad;
        struct { int id; const char *ad, *alt; bool acik; } K[4] = {
            {BILGISAYAR, "Bilgisayar", "Ekranını buraya getir", true}, {ISIK, "Işık", isikAd, true},
            {GOZLUK, "Gözlük ayarı", "Görüntüyü netleştir", true}, {ORTALA, "Önümü ortala", ortalaMesaj > 0 ? "Ortalandı" : "Menü karşına gelsin", true}};
        for (int i = 0; i < 4; i++) {
            float x = i & 1 ? .4075f : -.4075f, y = i & 2 ? .048f : .224f;
            dugme(K[i].id, x, y, .775f, .16f, K[i].acik);
            Renk4 r = K[i].acik ? YAZI : rk(0x7f8f87);
            simge(K[i].id, x - .29f, y, K[i].acik ? VURGU : r);
            yazi(K[i].ad, x - .195f, y + .036f, .068f, r);
            yazi(K[i].alt, x - .195f, y - .042f, .044f, K[i].acik ? SOLUK : r);
        }
        const TelefonOlcumu::Hal hh = hareket.olcum([](TelefonOlcumu &o) { return o.hal(); }); const bool acik = hh == TelefonOlcumu::ACIK;
        const TelefonOlcumu::Sebep oda = hareket.olcum([](TelefonOlcumu &o) { return o.odaKotu(); });
        dugme(HAREKET, 0, -.128f, 1.59f, .16f, kamera == CALISIYOR || acik);
        Renk4 hr = kamera == CALISIYOR || acik ? YAZI : rk(0x7f8f87);
        simge(HAREKET, -.6975f, -.128f, acik ? VURGU : hr);
        yazi("Odada hareket", -.6025f, -.097f, .064f, hr);
        char uzakYazi[96]; snprintf(uzakYazi, sizeof uzakYazi, "Açık. Başın başlangıçtan %d cm uzakta", int(hareket.uzaklik() * 100 + .5f));
        yazi(hh == TelefonOlcumu::UYUM ? "Hazırlanıyor, başını yavaşça sağa sola çevir" : kamera != CALISIYOR && !acik ? "Kamera gerekli" : !acik ? (hKayit == 3 ? "Bu telefonda uygun çıkmadı, tekrar denemek için seç" : "Kapalı. Seçince telefonun ölçülür ve açılır")
             : oda == TelefonOlcumu::KARANLIK ? "Oda çok karanlık, ışığı aç" : oda == TelefonOlcumu::BOS ? "Karşın boş, eşyaların olduğu yöne bak"
             : hareket.durum() != KONUM_IYI ? "Yerini arıyor, başını bir saniye sabit tut" : uzakYazi, -.6025f, -.166f, .042f, SOLUK);
        if (kamera == CALISIYOR || acik) { kutu(.69f, -.128f, .1f, .052f, .026f, acik ? VURGU : rk(0x1b2522)); kutu(.69f + (acik ? .024f : -.024f), -.128f, .04f, .04f, .02f, YAZI); }
        dugme(ELTANIT, 0, -.304f, 1.59f, .16f, kamera == CALISIYOR); { Renk4 er = kamera == CALISIYOR ? YAZI : rk(0x7f8f87); kutu(-.71f, -.304f, .016f, .06f, .008f, kamera == CALISIYOR ? VURGU : er); kutu(-.684f, -.304f, .016f, .06f, .008f, kamera == CALISIYOR ? VURGU : er); halka(-.697f, -.27f, .014f, .004f, 1, kamera == CALISIYOR ? VURGU : er);
          yazi("Elini tanıt", -.6025f, -.273f, .064f, er); yazi(elKural.ogrenildi ? "Senin eline göre ayarlı. Yeniden öğretmek için seç" : "Parmaklarını nasıl birleştirdiğini öğrenir, 20 saniye", -.6025f, -.342f, .042f, SOLUK); }
        const char *ip = eller[0].gorunur > .3f || eller[1].gorunur > .3f ? "Düğmeyi göster, baş ve işaret parmağını birleştir"
                       : kamera == CALISIYOR ? "Ellerini öne uzat ya da düğmeye bakıp bekle"
                       : kamera == IZIN_YOK ? "Eller için kamera izni gerekli. Şimdilik bakıp bekle" : "Seçmek için düğmeye bakıp bekle";
        yazi(ip, 0, -.434f, .042f, SOLUK, 1);
    }
    // ------------------------------------------------------------ bilgisayar
    void pcAc() {
        if (!pcKimlikVar) { pcKimlik = ag::kimlikUret(); pcKimlikVar = true; sakla(); }
        pcOtoDene = true; vVar = false; oSon = {}; yas = 0; pcGir = {}; pc.ac(pcKimlik, telefonAdi); sayfa = PC;
    }
    void pcSayfasi() {
        if (denemeSayfa < 0) { pcB = pc.bilgi(); pcListe = pc.liste(); int a; { std::lock_guard<std::mutex> l(kilit); a = agBilgi; } pc.agBilgi(uint32_t(a)); agYazi = a >> 16 == 0 ? "" : a >> 16 < 3000 ? "2,4 GHz" : "5 GHz"; }
        typedef ag::Alici A;
        if (pcB.durum == A::BOS && pcOtoDene && !pcSon.empty()) for (auto &b : pcListe) if (ag::onaltilik(b.acik, 32) == pcSon) { pcOtoDene = false; pc.baglan(b); break; }
        if (pcB.durum == A::BAGLI) {
            const float h = pcBoy() / 2, y = -h - .13f;
            kutu(0, 0, pcEn + .04f, pcBoy() + .04f, .02f, rk(0x0b100f)); if (!vVar) yazi("Görüntü bekleniyor", 0, 0, .09f, SOLUK, 1, .01f);
            dugme(KES, -.93f, y, .36f, .13f); yazi("Geri dön", -.93f, y, .05f, YAZI, 1);
            dugme(ISARET, -.49f, y, .48f, .13f); yazi(basIsaret ? "İşaret: baş" : "İşaret: el", -.49f, y, .05f, YAZI, 1);
            dugme(SAGTIK, -.07f, y, .32f, .13f); if (sagKur) kutu(-.07f, y, .32f, .13f, .028f, VURGU, .001f); yazi("Sağ tık", -.07f, y, .05f, sagKur ? rk(0x1b2522) : YAZI, 1, .002f);
            dugme(AZ0 + 10, .18f, y, .14f, .13f, true, true); kutu(.18f, y, .05f, .011f, .004f, YAZI); dugme(COK0 + 10, .34f, y, .14f, .13f, true, true); kutu(.34f, y, .05f, .011f, .004f, YAZI); kutu(.34f, y, .011f, .05f, .004f, YAZI);
            { const float kx = pcEn / 2 + .1f; dugme(KAYDIR, kx, 0, .12f, pcBoy() * .7f); if (kaydiriyor) kutu(kx, 0, .12f, pcBoy() * .7f, .028f, rk(0xf2b45c, .35f), .001f);   // kaydırma şeridi: tut, yukarı aşağı oynat
              for (int i = -1; i <= 1; i++) kutu(kx, float(i) * .035f, .05f, .009f, .004f, YAZI, .002f); for (int i : {-1, 1}) kutu(kx, float(i) * pcBoy() * .28f, .028f, .028f, .014f, YAZI, .002f); }
            if (pcB.imlec.gorunur) { float ix = (float(pcB.imlec.x) / 65535 - .5f) * pcEn, iy = (.5f - float(pcB.imlec.y) / 65535) * pcBoy(); kutu(ix, iy, .026f, .026f, .013f, rk(0x000000, .7f), .006f); kutu(ix, iy, .016f, .016f, .008f, rk(0xffffff), .007f); }   // bilgisayarın imleci
            char q[96]; snprintf(q, sizeof q, "gecikme %d ms%s%s", int(pcB.gecikmeMs + .5f), agYazi.empty() ? "" : ", ", agYazi.c_str()); kutu(.83f, y, .78f, .1f, .03f, ZEMIN); yazi(q, .83f, y, .042f, pcB.gecikmeMs > 45 ? VURGU : SOLUK, 1);
            return;
        }
        yazi("Bilgisayar", -.79f, .385f, .1f, YAZI); dugme(KES, -.54f, -.375f, .51f, .13f); yazi("Geri dön", -.54f, -.375f, .054f, YAZI, 1);
        if (pcB.durum == A::TANISMA || pcB.durum == A::ONAY) {
            yazi(pcB.durum == A::ONAY ? "Bilgisayarda bu kod çıktıysa Evet'e bas" : "Bağlanıyor", 0, .2f, .06f, SOLUK, 1); if (pcB.durum == A::ONAY) yazi(pcB.kod.c_str(), 0, .0f, .26f, VURGU, 1);
            yazi(pcB.ad.c_str(), 0, -.2f, .05f, SOLUK, 1);
        } else if (pcB.durum == A::REDDEDILDI || pcB.durum == A::KOPTU) {
            yazi(pcB.durum == A::KOPTU ? "Bağlantı koptu" : "Bilgisayarda izin verilmedi", 0, .12f, .08f, VURGU, 1); yazi(pcB.durum == A::KOPTU ? "Bilgisayardaki Avuç açık mı, aynı ağda mısınız?" : "Bağlanmak istersen yeniden dene", 0, 0, .05f, SOLUK, 1);
            dugme(TEKRAR, .28f, -.375f, 1.03f, .13f); yazi("Yeniden dene", .28f, -.375f, .054f, YAZI, 1);
        } else if (pcListe.empty()) {
            yazi("Bilgisayar aranıyor", 0, .15f, .08f, YAZI, 1); yazi("Bilgisayarında Avuç Bilgisayar'ı aç.", 0, .02f, .052f, SOLUK, 1); yazi("İkisi de aynı kablosuz ağda olmalı.", 0, -.06f, .052f, SOLUK, 1);
        } else {
            for (size_t i = 0; i < pcListe.size() && i < 3; i++) { float y = .2f - float(i) * .17f; dugme(PC0 + int(i), 0, y, 1.59f, .15f); simge(BILGISAYAR, -.7f, y, VURGU); yazi(pcListe[i].ad.c_str(), -.6f, y, .064f, YAZI); yazi(pcListe[i].adres.c_str(), .75f, y, .044f, SOLUK, 2); }
        }
    }
    // Gösterilen yer ve parmaklar -> fare
    void pcGirdi(EvEli *e, bool panelde, float bx, float by, bool dok, int dugmede) {
        const float w = pcEn / 2, h = pcBoy() / 2; bool ic = panelde && std::fabs(bx) <= w && std::fabs(by) <= h;
        ag::Girdi g = pcGir; const bool bas_ = e && e->tutuyor && !e->oncekiTutus;
        if (bas_ && dugmede == KAYDIR) { kaydiriyor = true; kayY = e->yer.y; }
        if (!e || !e->tutuyor) kaydiriyor = false;
        if (kaydiriyor) { int k = int((e->yer.y - kayY) * 9000); if (std::abs(k) >= 20) { g.teker = int16_t(g.teker + k); kayY = e->yer.y; } ic = false; }
        if (bas_ && ic) { if (sagKur) { pcSag = .08f; sagKur = false; } else pcSol = true; }
        if (!e || !e->tutuyor) pcSol = false;
        if (!e && dok && ic) pcDokun = .08f;
        // Fareyi yalnızca el hazırken oynat: bakınırken bilgisayardaki imleç gezinmesin
        g.var = (ic && e) || pcSol || pcDokun > 0;
        if (g.var) { g.x = uint16_t(sikistir((bx / w + 1) / 2, 0, 1) * 65535); g.y = uint16_t(sikistir((1 - by / h) / 2, 0, 1) * 65535); }
        g.dugme = uint8_t((pcSol || pcDokun > 0 ? 1 : 0) | (pcSag > 0 ? 2 : 0));
        if (memcmp(&g, &pcGir, sizeof g)) { pcGir = g; pc.girdi(g); }
    }
    float pcDokun = 0;
    void pozYolla(double t) {
        if (!pcEkran() || denemeSayfa >= 0 || (!pcB.oyun && t - pozSon < .1)) return;
        pozSon = t; ag::Poz p; p.no = ++pozNo; pozAn[p.no % 256] = t; p.yasMs = uint16_t(sikistir(yas * 1000, 0, 9999)); const float ileri = std::fmin(TAHMIN + yas, .085f);
        Q y; { std::lock_guard<std::mutex> l(kilit); y = sabit ? sabitYon : kafa.yon(ileri); } V3 kay = hareket.kayma(ileri), goz = V3{0, GOZ_YUKSEKLIGI - .075f, .08f} + kay + dondur(y, {0, .075f, -.08f});
        auto koy = [](float *f, V3 v, Q q) { f[0] = v.x; f[1] = v.y; f[2] = v.z; f[3] = q.x; f[4] = q.y; f[5] = q.z; f[6] = q.w; }; koy(p.bas, goz, y);
        for (int i = 0; i < 2; i++) { Gorus r = gozGorusu(g, ek, i); const float *k = &r.sol; for (int j = 0; j < 4; j++) p.fov[i][j] = std::tan(std::atan(k[j]) + .10f); }   // 6 derece pay: baş dönünce kenar boş kalmasın
        for (int s = 0; s < 2; s++) {
            const EvEli &h = eller[s]; ag::PozEl &e = p.el[s]; if (!(e.var = h.gorunur > .3f)) continue;
            // OpenXR tutuş duruşu: x avuca dik, -z serçeden işarete (tutulan sapın yönü)
            V3 ust = birim(h.p[5] - h.p[17]), x = birim(capraz(h.p[9] - h.p[0], ust)), z = ust * -1, yy = capraz(z, x); koy(e.tutus, h.p[0] * .4f + h.p[9] * .6f, eksenlerden(x, yy, z));
            Q iy = donusten({0, -h.cy, 0}) * donusten({h.cp, 0, 0}); koy(e.isaret, (h.p[5] + h.p[9]) * .5f, iy);
            float kv = 0; const int uc[3] = {12, 16, 20}, dip[3] = {9, 13, 17}; for (int i = 0; i < 3; i++) kv += sikistir((1.45f - boy(h.p[uc[i]] - h.p[0]) / std::fmax(boy(h.p[dip[i]] - h.p[0]), .01f)) / .35f, 0, 1) / 3;
            e.kavra = kv; e.tetik = h.tutuyor ? 1 : std::fmin(h.tutma * .5f, .5f);
        }
        pc.poz(p);
    }
    static Q eksenlerden(V3 x, V3 y, V3 z) {
        float t = x.x + y.y + z.z; Q q;
        if (t > 0) { float s = std::sqrt(t + 1) * 2; q = {(y.z - z.y) / s, (z.x - x.z) / s, (x.y - y.x) / s, s / 4}; }
        else if (x.x > y.y && x.x > z.z) { float s = std::sqrt(1 + x.x - y.y - z.z) * 2; q = {s / 4, (y.x + x.y) / s, (z.x + x.z) / s, (y.z - z.y) / s}; }
        else if (y.y > z.z) { float s = std::sqrt(1 + y.y - x.x - z.z) * 2; q = {(y.x + x.y) / s, s / 4, (z.y + y.z) / s, (z.x - x.z) / s}; }
        else { float s = std::sqrt(1 + z.z - x.x - y.y) * 2; q = {(z.x + x.z) / s, (z.y + y.z) / s, s / 4, (x.y - y.x) / s}; }
        return birim(q);
    }
    void dortgenKur() { if (vVao) return; glGenVertexArrays(1, &vVao); glBindVertexArray(vVao); glGenBuffers(1, &vVbo); glBindBuffer(GL_ARRAY_BUFFER, vVbo); const float q[] = {-1, -1, 1, -1, -1, 1, 1, 1}; glBufferData(GL_ARRAY_BUFFER, sizeof q, q, GL_STATIC_DRAW); glVertexAttribPointer(0, 2, GL_FLOAT, false, 0, nullptr); glEnableVertexAttribArray(0); }
    std::string videoBas() const { return vHedef == GL_TEXTURE_2D ? "#version 300 es\nprecision highp float; uniform sampler2D d;" : "#version 300 es\n#extension GL_OES_EGL_image_external_essl3 : require\nprecision highp float; uniform samplerExternalOES d;"; }
    void oyunCiz(int i, Q yon) {
        dortgenKur(); if (!oP) oP = program(pl, OYUN_V, (videoBas() + OYUN_F).c_str());
        glBindFramebuffer(GL_FRAMEBUFFER, gozFbo[i]); glViewport(0, 0, gozEn, gozBoy); glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND); glUseProgram(oP);
        const ag::KareOn &o = oSon.on; Q f = birim(tersi(Q{o.q[0], o.q[1], o.q[2], o.q[3]}) * yon); V3 x = dondur(f, {1, 0, 0}), y = dondur(f, {0, 1, 0}), z = dondur(f, {0, 0, 1}); const float R[9] = {x.x, x.y, x.z, y.x, y.y, y.z, z.x, z.y, z.z}; Gorus r = gozGorusu(g, ek, i);
        glUniform4f(glGetUniformLocation(oP, "g"), r.sol, r.sag, r.alt, r.ust); glUniformMatrix3fv(glGetUniformLocation(oP, "R"), 1, false, R); glUniformMatrix4fv(glGetUniformLocation(oP, "D"), 1, false, vMat); glUniform4fv(glGetUniformLocation(oP, "f"), 1, o.fov[i]); glUniform1f(glGetUniformLocation(oP, "goz"), float(i));
        glActiveTexture(GL_TEXTURE0); glBindTexture(vHedef, vDoku); glBindVertexArray(vVao); glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    }
    void videoCiz(const M4 &T) {
        if (!vVar || !vDoku) return;
        dortgenKur(); if (!vP) vP = program(pl, VIDEO_V, (videoBas() + VIDEO_F).c_str());
        M4 Z; Z.m[14] = .002f; Z = T * Z; glDisable(GL_BLEND); glUseProgram(vP); glUniformMatrix4fv(glGetUniformLocation(vP, "M"), 1, false, Z.m); glUniformMatrix4fv(glGetUniformLocation(vP, "D"), 1, false, vMat); glUniform4f(glGetUniformLocation(vP, "b"), 0, 0, pcEn / 2, pcBoy() / 2);
        glActiveTexture(GL_TEXTURE0); glBindTexture(vHedef, vDoku); glBindVertexArray(vVao); glDrawArrays(GL_TRIANGLE_STRIP, 0, 4); glEnable(GL_BLEND);
    }
    void olcumSayfasi() {
        TelefonOlcumu::Sebep oda; float il; bool uy, bek; hareket.olcum([&](TelefonOlcumu &o) { bek = o.hal() == TelefonOlcumu::OLC && o.bekliyor(); uy = o.hal() == TelefonOlcumu::UYUM; oda = o.odaKotu(); il = o.ilerleme(); return 0; });
        if (denemeSayfa >= 0) il = denemeIler;
        yazi("Telefonun ölçülüyor", 0, .25f, .1f, YAZI, 1);
        yazi(oda == TelefonOlcumu::KARANLIK ? "Oda çok karanlık. Işığı açarsan devam edeceğim" : oda == TelefonOlcumu::BOS ? "Karşın boş. Eşyaların olduğu yöne bak" : uy ? "Yerinde dur, başını yavaşça sağa sola çevir" : bek ? "Şimdi başını sabit tut" : "Birkaç saniye bekle", 0, .1f, .058f, oda ? VURGU : SOLUK, 1);
        kutu(0, -.05f, 1.2f, .036f, .018f, rk(0x111a18));
        float e = 1.2f * sikistir(il, .03f, 1); kutu(-.6f + e / 2, -.05f, e, .036f, .018f, VURGU);
        dugme(VAZGEC, 0, -.32f, .6f, .14f); yazi("Vazgeç", 0, -.32f, .058f, YAZI, 1);
    }
    void sonucSayfasi() {
        TelefonOlcumu::Sebep s = hareket.olcum([](TelefonOlcumu &o) { return o.sebep(); }); if (denemeSayfa >= 0) s = TelefonOlcumu::YAVAS;
        const char *b = "Odada hareket açılamadı", *a = "", *c = "3DoF ile devam edilecek: etrafına bakabilirsin, ellerin çalışır.";
        if (s == TelefonOlcumu::YAVAS) a = "Bu telefon 6DoF için yavaş kalıyor.";
        if (s == TelefonOlcumu::ISINDI) { b = "Odada hareket kapatıldı"; a = "Telefon ısındı ya da yavaşladı."; }
        if (s == TelefonOlcumu::SENSOR) a = "Telefonun hareket sensörü yeterince hızlı değil.";
        if (s == TelefonOlcumu::KAMERA) a = "Kamera çalışmıyor ya da izin verilmemiş.";
        if (s == TelefonOlcumu::KARANLIK) { a = "Sorun telefonda değil: oda çok karanlık."; c = "Şimdilik 3DoF ile devam. Işığı açıp yeniden deneyebilirsin."; }
        if (s == TelefonOlcumu::BOS) { a = "Sorun telefonda değil: karşında tanınacak eşya yok."; c = "Şimdilik 3DoF ile devam. Eşyalara bakıp yeniden deneyebilirsin."; }
        if (s == TelefonOlcumu::DONMEDI) a = "Başını çevirmediğin için kamera ölçülemedi.";
        if (s == TelefonOlcumu::UYMADI) a = "Kamera ile hareket sensörü birbirini tutmadı.";
        if (s == TelefonOlcumu::DURMADI) a = "Hareketin başlangıcını yakalayamadım.";
        if (s == TelefonOlcumu::TUTMADI) { b = "Odada hareket kapatıldı"; a = "Başının yerini üç kez kaybettim."; }
        yazi(b, 0, .26f, .092f, YAZI, 1); yazi(a, 0, .1f, .062f, VURGU, 1); yazi(c, 0, .0f, .05f, SOLUK, 1);
        if (s != TelefonOlcumu::KAMERA) yazi("Kayıt, telefonun İndirilenler klasörüne yazıldı.", 0, -.09f, .046f, SOLUK, 1);
        dugme(TAMAM, 0, -.28f, .7f, .17f); yazi("Tamam", 0, -.28f, .068f, YAZI, 1);
    }
    std::vector<uint8_t> kayitCikan; float kayitMesaj = 0;
    void kayitSakla() { auto k = hareket.kayit(); std::lock_guard<std::mutex> l(kilit); kayitCikan = std::move(k); kayitMesaj = 4; }
    void olcumBaslat() { hareket.olcum([](TelefonOlcumu &o) { o.basla(); return 0; }); hAcildi = true; sayfa = OLCUM; }
    // Ölçümün gidişine göre sayfa değiştir, sonucu sakla
    void hareketGuncelle(float dt) {
        if (denemeSayfa >= 0) { sayfa = Sayfa(denemeSayfa); return; }
        hareket.cizim(dt); kayitMesaj -= dt;
        KameraDurumu kd; { std::lock_guard<std::mutex> l(kilit); kd = kamera; }
        kameraSure = kd == CALISIYOR ? kameraSure + dt : 0;
        TelefonOlcumu::Hal h; TelefonOlcumu::Sebep s; bool hafif; float tb;
        hareket.olcum([&](TelefonOlcumu &o) { o.kameraVar(kd == CALISIYOR); h = o.hal(); s = o.sebep(); hafif = o.hafif(); tb = o.taban(); return 0; });
        if (!hAcildi && kameraSure > 4 && sayfa == ANA) {
            if (hKayit == 0) olcumBaslat();             // ilk açılış: bir kez kendiliğinden ölç
            else if (hKayit == 1 || hKayit == 2) hareket.olcum([&](TelefonOlcumu &o) { o.ac(hKayit == 2, hTaban); return 0; });
            hAcildi = true;
        }
        if (sayfa == OLCUM && h == TelefonOlcumu::ACIK) { sayfa = ANA; hTaban = tb; hKayit = hafif ? 2 : 1; { std::lock_guard<std::mutex> l(kilit); kafa.ortala(); } hareket.ortala(); govdeVar = false; sakla(); }
        bool boz = hareket.bozukVar();
        if (boz || (h == TelefonOlcumu::OLMADI && sayfa != SONUC && s != TelefonOlcumu::KAMERA)) kayitSakla();
        if (h == TelefonOlcumu::OLMADI && sayfa != SONUC) { sayfa = SONUC; if (s == TelefonOlcumu::YAVAS || s == TelefonOlcumu::SENSOR) { hKayit = 3; sakla(); } }
        if (h == TelefonOlcumu::ACIK && hafif && hKayit == 1) hKayit = 2;       // bu oturumda hafife indi (dosyaya yazmadan)
    }
    // Güvenli alan: başlangıçtan uzaklaşınca beliren kafes. Kişi gerçek odasını göremez
    void kafes(V3 kay) {
        const float YC = 1.0f; float u = std::hypot(kay.x, kay.z), a = sikistir((u - .6f) / .3f, 0, 1); if (a <= 0) return;
        Renk4 r = rk(0xf2b45c, .8f * a);
        auto cizgi = [&](V3 p, V3 q, V3 en) { V3 v[4] = {p - en, p + en, q + en, q - en}; for (int i : {0, 1, 2, 0, 2, 3}) { V3 z = v[i] - PANEL; k.push_back({{z.x, z.y, z.z}, r, {0, 0}, {9, 9, 0, 0}}); } };
        const int N = 28; auto nk = [&](int i, float y) { float w = 6.2831853f * float(i) / N; return V3{YC * std::sin(w), y, .08f + YC * std::cos(w)}; };
        for (int i = 0; i < N; i++) {
            V3 t = birim(nk(i + 1, 0) - nk(i, 0));
            cizgi(nk(i, .02f), nk(i, 2.3f), t * .004f);
            for (float y : {.02f, .6f, 1.2f, 1.8f, 2.3f}) cizgi(nk(i, y), nk(i + 1, y), {0, .004f, 0});
        }
    }
    void ayarSayfasi() {
        yazi("Gözlük ayarı", -.79f, .4f, .078f, YAZI);
        char b[4][32], f[32];
        snprintf(f, sizeof f, kamera == CALISIYOR ? "%d kare/sn, el %d/sn" : "%d kare/sn", int(kareSn + .5f), int(elSn + .5f)); yazi(f, .79f, .4f, .046f, SOLUK, 2);
        snprintf(b[0], 32, "%d mm", int(std::lround(g.mercekAraligi * 1000)));
        snprintf(b[1], 32, "%%%d", int(std::lround(4.2f / g.ekranUzakligi)));
        snprintf(b[2], 32, "%%%d", int(std::lround(g.egrilik * 100)));
        snprintf(b[3], 32, "%d mm", int(std::lround(g.dikeyKayma * 1000)));
        const char *ad[4] = {"Mercek aralığı", "Görüntü boyutu", "Kenar eğriliği", "Dikey yer"};
        const char *ipucu[4] = {"Çift görüyorsan değiştir", "Rahat gelene kadar", "Düz çizgiler eğriyse", "Görüntü yukarıda ya da aşağıdaysa"};
        for (int i = 0; i < 4; i++) {
            float y = .255f - i * .147f;
            kutu(0, y, 1.6f, .132f, .024f, rk(0x26362f));
            yazi(ad[i], -.76f, y + .024f, .054f, YAZI); yazi(ipucu[i], -.76f, y - .034f, .041f, SOLUK);
            dugme(AZ0 + i, .285f, y, .15f, .112f, true, true); kutu(.285f, y, .05f, .011f, .004f, YAZI);
            yazi(b[i], .49f, y, .058f, VURGU, 1);
            dugme(COK0 + i, .705f, y, .15f, .112f, true, true); kutu(.705f, y, .05f, .011f, .004f, YAZI); kutu(.705f, y, .011f, .05f, .004f, YAZI);
        }
        dugme(GERI, -.54f, -.375f, .51f, .13f); yazi("Geri dön", -.54f, -.375f, .054f, YAZI, 1);
        dugme(VARSAYILAN, 0, -.375f, .53f, .13f); yazi("Baştaki ayarlar", 0, -.375f, .054f, YAZI, 1);
        dugme(KAYIT, .54f, -.375f, .51f, .13f); yazi(kayitMesaj > 0 ? "Saklandı" : "Kaydı sakla", .54f, -.375f, .054f, YAZI, 1);
    }
    void bas(int id) {
        if (id == BILGISAYAR) pcAc();
        else if (id == KES) { pc.kapat(); pcB = {}; vVar = false; sayfa = ANA; sakla(); }
        else if (id == ISARET) { basIsaret = !basIsaret; pcSol = false; sakla(); }
        else if (id == SAGTIK) sagKur = !sagKur;
        else if (id == ELTANIT) { sayfa = TANIT; tanitBas = -1; tanitGor = -10; tanitBitti = false; tanit[0].clear(); tanit[1].clear(); }
        else if (id == TEKRAR) { pc.kes(); pcB = {}; pcOtoDene = false; }
        else if (id >= PC0 && id < PC0 + 3) { size_t i = size_t(id - PC0); if (i < pcListe.size()) { pcSon = ag::onaltilik(pcListe[i].acik, 32); pc.baglan(pcListe[i]); sakla(); } }
        else if (id == ISIK) { onceki = isik; isik = (isik + 1) % 3; gecis = 0; }
        else if (id == GOZLUK) sayfa = AYAR;
        else if (id == HAREKET) {
            if (hareket.olcum([](TelefonOlcumu &o) { return o.hal(); }) == TelefonOlcumu::ACIK) { hareket.olcum([](TelefonOlcumu &o) { o.kapat(); return 0; }); hKayit = 4; sakla(); }
            else olcumBaslat();
        } else if (id == VAZGEC) { hareket.olcum([](TelefonOlcumu &o) { o.kapat(); return 0; }); sayfa = ANA; hKayit = 4; sakla(); }
        else if (id == TAMAM) { hareket.olcum([](TelefonOlcumu &o) { o.kapat(); return 0; }); sayfa = pc.acik() ? PC : ANA; }
        else if (id == KAYIT) kayitSakla();
        else if (id == GERI) { sayfa = ANA; sakla(); }
        else if (id == ORTALA) { std::lock_guard<std::mutex> l(kilit); kafa.ortala(); hareket.ortala(); ortalaMesaj = 2; govdeVar = false; }
        else if (id == VARSAYILAN) { g = {}; gozYenile = true; sakla(); }
        else if (id >= AZ0) {
            int i = id % 100; float y = id >= COK0 ? 1.f : -1.f;
            if (i == 10) { pcEn = sikistir(pcEn + y * .1f, 1.4f, 3.4f); return; }
            if (i == 0) g.mercekAraligi += y * .001f;
            if (i == 1) g.ekranUzakligi -= y * .002f;
            if (i == 2) g.egrilik += y * .1f;
            if (i == 3) g.dikeyKayma += y * .001f;
            duzelt(); gozYenile = true; sakla();
        }
    }

    // ------------------------------------------------------------ eller
    // Işının çıktığı hayali nokta. Omuzdan çıkarsa paneli göstermek için eli kameranın göremeyeceği kadar
    // aşağı indirmek gerekir; gözün biraz altı ve arkası, eli hem rahat hem görünür yerde tutar.
    V3 isinKoku(V3 boyun, int s) const {
        return boyun + dondur(donusten({0, govde, 0}), {s ? .05f : -.05f, .075f - .09f, -.08f + .12f});
    }
    void isinHedefi(EvEli &h, const El &e, V3 yer, double t, V3 boyun) {
        V3 d = birim(yer - isinKoku(boyun, e.sag));
        float dt = h.yaw.dolu ? sikistir(float(t - h.sonGorulme), .008f, .2f) : .033f;
        bool ilk = !h.yaw.dolu;
        h.hy = h.yaw(std::atan2(d.x, -d.z), dt); h.hp = h.pitch(std::asin(sikistir(d.y, -1, 1)), dt);
        if (ilk) { h.cy = h.hy; h.cp = h.hp; for (auto &q : h.iz) q.t = -1; }
    }
    void elleriGuncelle(double t, float dt, V3 boyun, V3 gozler, Q yon) {
        std::vector<El> g; Q y; V3 boyun0; bool ters = false, yeni = false;
        { std::lock_guard<std::mutex> l(kilit); if (yeniEl) { g = gelen; y = gelenYon; boyun0 = V3{0, GOZ_YUKSEKLIGI - .075f, .08f} + gelenKayma; ters = gelenTers; yeni = true; yeniEl = false; } }
        // Gövde yönü: baş 25 dereceye kadar serbest döner, ötesinde gövde de döner. Baş oynadıkça ışın oynamaz
        V3 ileri = dondur(yon, {0, 0, -1});
        float bas = std::atan2(-ileri.x, -ileri.z);
        if (!govdeVar) { govde = bas; govdeVar = true; }
        float fark = std::remainder(bas - govde, 6.2831853f), pay = .44f;
        if (std::fabs(fark) > pay) govde += (fark - (fark > 0 ? pay : -pay)) * (1 - std::exp(-dt / .25f));
        if (yeni) for (const El &e : g) {
            EvEli &h = eller[e.sag];
            V3 kam = ters ? V3{-KAMERA.x, -KAMERA.y, KAMERA.z} : KAMERA;
            for (int i = 0; i < 21; i++) h.hedef[i] = boyun0 + dondur(y, V3{0, .075f, -.08f} + kam + e.p[i]);
            if (t - h.sonGorulme > EL_BIRAKMA) {        // yeni belirdi: eski yerinden süzülmesin
                for (int i = 0; i < 21; i++) h.p[i] = h.hedef[i];
                h.yaw.dolu = h.pitch.dolu = false; h.oncekiTutus = e.tutuyor;
            }
            isinHedefi(h, e, boyun0 + dondur(y, V3{0, .075f, -.08f} + kam + (e.isaret.z < 0 ? e.isaret : (e.p[0] + e.p[5] + e.p[9] + e.p[13] + e.p[17]) * .2f)), t, boyun);
            h.sonGorulme = t; h.tutma = e.tutma; h.tutuyor = e.tutuyor; h.olcu = e.olcu; h.emin = e.emin; h.yer = boyun0 + dondur(y, V3{0, .075f, -.08f} + kam + e.isaret);
            if (sayfa == TANIT && e.emin) tanitOrnek(e.olcu, t);
        }
        for (int s = 0; s < 2; s++) {
            EvEli &h = eller[s];
            bool var = t - h.sonGorulme < EL_BIRAKMA;
            h.gorunur = sikistir(h.gorunur + (var ? dt / .15f : -dt / .2f), 0, 1);
            if (!var) h.tutuyor = false;
            float a = 1 - std::exp(-dt / .022f);        // ~30/sn gelen eli 60/sn çizerken basamakları yumuşat
            for (int i = 0; i < 21; i++) h.p[i] = h.p[i] + (h.hedef[i] - h.p[i]) * a;
            h.panelde = false;
            if (!var) { h.kitli = false; continue; }
            float b = 1 - std::exp(-dt / .018f);        // kamera kareleri arasını doldur
            h.cy += std::remainder(h.hy - h.cy, 6.2831853f) * b; h.cp += (h.hp - h.cp) * b;
            V3 o = isinKoku(boyun, s), d{std::sin(h.cy) * std::cos(h.cp), std::sin(h.cp), -std::cos(h.cy) * std::cos(h.cp)};
            if (d.z > -.2f) continue;
            float m = (PANEL.z - o.z) / d.z, x = o.x + d.x * m, yy = o.y + d.y * m - PANEL.y;
            // Parmaklar birleşirken el hafifçe kayar: işareti kayma başlamadan önceki yerinde tut
            h.iz[h.izN++ % 16] = {t, x, yy};
            // Birleştirmeye başlayınca işareti sabitle, belirgin hareket edince bırak
            if (h.tutma > .45f) { if (!h.kitli) { h.kitli = true; h.kx = h.bx; h.ky = h.by; double en = 0; for (auto &q : h.iz) if (q.t <= t - .10 && q.t > t - .25 && q.t > en) { en = q.t; h.kx = q.x; h.ky = q.y; } if (!h.oncekiPanel) h.kitli = false; } }
            else h.kitli = false;
            if (h.kitli && std::hypot(x - h.kx, yy - h.ky) < (pcEkran() ? .07f : .14f)) { x = h.kx; yy = h.ky; }
            h.bx = x; h.by = yy;
            h.panelde = std::fabs(x) < alanEn() / 2 + .1f && std::fabs(yy) < alanBoy() / 2 + .1f;
            h.oncekiPanel = h.panelde;
        }
    }
    // Elin 25 eklemini hazırla ve çiz. Önce derinlik, sonra renk: parmaklar iç içe görünmesin
    void elCiz(const EvEli &h, bool sag) {
        V3 g[21]; ElPoz o;
        for (int i = 0; i < 21; i++) g[i] = h.p[i];
        V3 fark = g[8] - g[4]; float al = boy(fark), cek = sikistir((h.tutma - .4f) / .6f, 0, 1);
        if (al > 1e-4f) { V3 it = fark * ((al - .013f) / al * .5f * cek); g[4] = g[4] + it; g[8] = g[8] - it; }   // birleşince uçlar gerçekten değsin
        elKur(g, sag, o, cek);
        float q[100], p[75];
        for (int i = 0; i < 25; i++) {
            const int f = i ? (i - 5) / 5 : 0, e = i < 5 ? i : (i % 5 ? 4 + f * 4 + i % 5 : 0);  // tarak kemikleri avuçla döner
            V3 y = e || !i ? o.p[e] : dondur(o.q[0], elBag[i] - elBag[0]) + o.p[0]; Q d = o.q[e];
            q[i * 4] = d.x; q[i * 4 + 1] = d.y; q[i * 4 + 2] = d.z; q[i * 4 + 3] = d.w; p[i * 3] = y.x; p[i * 3 + 1] = y.y; p[i * 3 + 2] = y.z;
        }
        glUniform4fv(glGetUniformLocation(elP, "kq"), 25, q); glUniform3fv(glGetUniformLocation(elP, "kp"), 25, p);
        glUniform1f(glGetUniformLocation(elP, "yan"), sag ? 1.f : -1.f);
        glUniform1f(glGetUniformLocation(elP, "gorunur"), h.gorunur); glUniform1f(glGetUniformLocation(elP, "tutma"), h.tutma);
        glColorMask(0, 0, 0, 0); glDrawElements(GL_TRIANGLES, elIxN, GL_UNSIGNED_SHORT, nullptr);
        glColorMask(1, 1, 1, 1); glDepthFunc(GL_LEQUAL); glDrawElements(GL_TRIANGLES, elIxN, GL_UNSIGNED_SHORT, nullptr); glDepthFunc(GL_LESS);
    }

    // ------------------------------------------------------------ kare
    void odaCiz(const M4 &M, V3 W, V3 L, V3 A, float ab) {
        glUseProgram(oda);
        glUniformMatrix4fv(glGetUniformLocation(oda, "M"), 1, false, M.m);
        glUniform3f(glGetUniformLocation(oda, "W"), W.x, W.y, W.z); glUniform3f(glGetUniformLocation(oda, "L"), L.x, L.y, L.z);
        glUniform3f(glGetUniformLocation(oda, "A"), A.x, A.y, A.z); glUniform3f(glGetUniformLocation(oda, "abajur"), ab, ab, ab);
        glUniform3f(glGetUniformLocation(oda, "gorunum"), float(onceki), float(isik), gecis);
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D_ARRAY, dMalzeme);
        glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D_ARRAY, dManzara);
        glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, dIsik);
        glBindVertexArray(odaVao); glDrawElements(GL_TRIANGLES, odaN, GL_UNSIGNED_INT, nullptr);
    }
    void ciz(double t, int saat, int dk) {
        if (!ek.en) return;
        float dt = son ? float(sikistir(float(t - son), 0, .1f)) : 0; son = t;
        kare++; if (t - kareBas >= 1) {
            kareSn = float(kare / (t - kareBas)); kare = 0;
            std::lock_guard<std::mutex> l(kilit);
            elSn = float(elSay / (t - kareBas)); elSay = 0; kareBas = t;
        }
        if (isik < 0) { isik = saat >= 7 && saat < 17 ? 0 : saat >= 17 && saat < 20 ? 1 : 2; onceki = isik; }
        gecis = std::fmin(1, gecis + dt / 1.2f); ortalaMesaj -= dt;

        Q yon; bool ters, dok;
        { std::lock_guard<std::mutex> l(kilit); yon = sabit ? sabitYon : kafa.yon(TAHMIN); ters = !sabit && kafa.ters(); dok = dokundu; dokundu = false; }

        hareketGuncelle(dt);
        const V3 kay = denemeSayfa == ANA ? V3{denemeIler, 0, -denemeIler * .3f} : hareket.kayma(TAHMIN);
        V3 boyun = V3{0, GOZ_YUKSEKLIGI - .075f, .08f} + kay, gozler = boyun + dondur(yon, {0, .075f, -.08f}), ileri = dondur(yon, {0, 0, -1});
        elleriGuncelle(t, dt, boyun, gozler, yon);
        pozYolla(t); const bool oyun = oyunVar(); if (oyun && dok) { dok = false; std::lock_guard<std::mutex> l(kilit); kafa.ortala(); hareket.ortala(); }   // oyunda ekrana dokunmak önünü ortalar
        const bool basla = !oyun && pcEkran() && basIsaret;       // baş gösterir, parmaklar tıklar
        if (!eller[etkin].tutuyor) {                     // kullanılan el işini bitirmeden öteki araya girmesin; öteki el tıklayarak devralır
            EvEli &b = eller[1 - etkin]; const bool var = basla ? eller[etkin].gorunur > .5f : eller[etkin].panelde, vb = basla ? b.gorunur > .5f : b.panelde;
            if (vb && (!var || (b.tutuyor && !b.oncekiTutus))) etkin = 1 - etkin;
        }
        const bool elHazir = basla && eller[etkin].gorunur > .5f, elle = basla ? elHazir : eller[etkin].panelde;
        if (elle) sonElPanel = t;

        // Panelde gösterilen yer: varsa elden, yoksa bakıştan
        float bx = 0, by = 0; bool panelde = false;
        if (basla && ileri.z < -.05f) {
            float m = (PANEL.z - gozler.z) / ileri.z; bx = nisX(gozler.x + ileri.x * m, dt); by = nisY(gozler.y + ileri.y * m - PANEL.y, dt);
            nisIz[nisN++ % 16] = {t, bx, by}; EvEli &e = eller[etkin];
            if (elHazir && e.tutuyor) {                  // tık anında işaret, parmaklar kapanmaya başlamadan önceki yerinde donar; sürükleme elin hareketiyle olur
                if (!e.oncekiTutus) { nisKx = bx; nisKy = by; double en = 0; for (auto &q : nisIz) if (q.t <= t - .09 && q.t > t - .30 && q.t > en) { en = q.t; nisKx = q.x; nisKy = q.y; } nisEl = e.yer; nisSur = false; nisDx = nisDy = 0; }
                V3 f = e.yer - nisEl; if (!nisSur && boy(f) > .016f) { nisSur = true; nisEl = e.yer; f = {}; }
                if (nisSur) { nisDx += (f.x * 3.5f - nisDx) * (1 - std::exp(-dt / .04f)); nisDy += (f.y * 3.5f - nisDy) * (1 - std::exp(-dt / .04f)); }
                bx = nisKx + nisDx; by = nisKy + nisDy;
            }
            panelde = std::fabs(bx) < alanEn() / 2 + .12f && std::fabs(by) < alanBoy() / 2 + .12f;
        } else if (elle) { bx = eller[etkin].bx; by = eller[etkin].by; panelde = true; }
        else if (t - sonElPanel > .6 && ileri.z < -.05f) {
            float m = (PANEL.z - gozler.z) / ileri.z;
            bx = gozler.x + ileri.x * m; by = gozler.y + ileri.y * m - PANEL.y;
            panelde = std::fabs(bx) < alanEn() / 2 + .12f && std::fabs(by) < alanBoy() / 2 + .12f;
        }
        int yeni = YOK; bool tekrar = false;
        float enYakin = elle && !basla ? .05f : basla ? .03f : .006f;            // elle nişanda düğmenin biraz dışı da sayılır, seçili düğme kolay bırakılmaz
        if (panelde) for (const Alan &a : alan) {
            float ux = std::fmax(0, std::fabs(bx - a.x) - a.en / 2), uy = std::fmax(0, std::fabs(by - a.y) - a.boy / 2);
            float u = std::hypot(ux, uy) - (elle && a.id == bakilan ? .03f : 0);
            if (a.acik && u < enYakin) { enYakin = u; yeni = a.id; tekrar = a.tekrar; }
        }
        if (oyun) { panelde = false; yeni = YOK; }
        if (yeni != bakilan) { bakilan = yeni; sure = 0; kilitli = false; }
        else if (yeni && !kilitli && !elle) sure += dt;
        if (elle) {                                     // birleştirme anında bas; +/- düğmelerinde basılı tutunca tekrarla
            EvEli &e = eller[etkin];
            if (e.tutuyor && !e.oncekiTutus) { e.basiliSure = 0; if (yeni) dok = true; }
            else if (e.tutuyor && yeni && tekrar) { e.basiliSure += dt; if (e.basiliSure > .55f) { e.basiliSure -= .12f; dok = true; } }
            sure = 0;
        }
        pcSag -= dt; pcDokun -= dt; if (pcEkran() && !oyun) { bool ekranda = panelde && !yeni; pcGirdi(elle ? &eller[etkin] : nullptr, ekranda || pcSol, bx, by, dok, yeni); if (ekranda || yeni == KAYDIR || kaydiriyor) dok = false; }
        for (EvEli &e : eller) { e.oncekiTutus = e.tutuyor; }
        if (yeni && ((!kilitli && sure >= BEKLEME) || dok)) { bas(yeni); sure = 0; kilitli = !tekrar; if (sayfa == AYAR && yeni == GOZLUK) kilitli = true; }

        k.clear(); alan.clear();
        // alevler panelden önce (arkada kalır)
        for (int i = 0; i < 4; i++) {
            float x = -.21f + i * .14f, z = -2.82f + (i & 1) * .05f, h = .5f - (i == 0 || i == 3) * .12f, uv[4] = {-1, 0, 1, 1}, par[4] = {float(i), 0, 0, 3};
            dort(x - .17f, .1f - PANEL.y, x + .17f, .1f + h - PANEL.y, z - PANEL.z, YAZI, uv, par);
        }
        if (!pcEkran()) kutu(0, 0, PANEL_EN, PANEL_BOY, .05f, ZEMIN);
        if (sayfa == ANA) anaSayfa(saat, dk); else if (sayfa == AYAR) ayarSayfasi(); else if (sayfa == OLCUM) olcumSayfasi(); else if (sayfa == PC) pcSayfasi(); else if (sayfa == TANIT) tanitSayfasi(t); else sonucSayfasi();
        kafes(kay);
        if (basla) {                                    // baş işareti: el hazırsa dolu halka, değilse silik nokta
            if (panelde) { const EvEli &e = eller[etkin]; if (elHazir) { float c = .024f - .010f * e.tutma; halka(bx, by, c + .002f, .0065f, 1, rk(0x000000, .45f), .012f); halka(bx, by, c, .0035f, 1, e.tutuyor ? VURGU : rk(0xffffff, .95f), .013f); if (e.tutuyor) kutu(bx, by, .016f, .016f, .008f, VURGU, .013f); } else kutu(bx, by, .014f, .014f, .007f, rk(0xffffff, .45f), .012f); }
            if (yeni && !kilitli && !elle && sure > .12f) halka(bx, by, .036f, .0055f, sure / BEKLEME, VURGU, .013f);
        } else if (elle) {                              // elden panele ışın ve işaret
            const EvEli &e = eller[etkin];
            V3 a = (e.p[5] + e.p[9]) * .5f - PANEL, b{bx, by, .012f}, y = birim(b - a);
            a = a + y * .06f;
            V3 en = birim(capraz(y, birim(gozler - PANEL - (a + b) * .5f))) * .0022f;
            Renk4 r0 = rk(0xffffff, 0), r1 = rk(0xffffff, .55f * e.gorunur);
            V3 q[4] = {a - en, a + en, b + en * 1.6f, b - en * 1.6f};
            for (int i : {0, 1, 2, 0, 2, 3}) k.push_back({{q[i].x, q[i].y, q[i].z}, i < 2 ? r0 : r1, {0, 0}, {9, 9, 0, 0}});
            float c = .030f - .014f * e.tutma;
            halka(bx, by, c, .0035f, 1, e.tutuyor ? VURGU : rk(0xffffff, .95f), .013f);
            if (e.tutuyor) kutu(bx, by, .022f, .022f, .011f, VURGU, .013f);
        } else if (panelde) {                           // bakış işareti
            kutu(bx, by, .018f, .018f, .009f, rk(0xffffff, .9f), .012f);
            if (yeni && !kilitli && sure > .12f) { halka(bx, by, .036f, .0055f, 1, rk(0x000000, .35f), .012f); halka(bx, by, .036f, .0055f, sure / BEKLEME, VURGU, .013f); }
        }
        if (gozYenile) gozHedefleri();

        auto kar = [&](V3 IsikAyari::*u) { return ISIKLAR[onceki].*u * (1 - gecis) + ISIKLAR[isik].*u * gecis; };
        V3 W = kar(&IsikAyari::pencere) * (1 / 1.6f), L = kar(&IsikAyari::lamba) * (1 / .30f), A = kar(&IsikAyari::ates) * (1 / .30f);
        float tt = float(std::fmod(t, 600.0));
        A = A * (.92f + .05f * std::sin(tt * 9.1f) + .05f * std::sin(tt * 13.7f + 1) + .03f * std::sin(tt * 23.3f));
        float ab = ISIKLAR[onceki].abajur * (1 - gecis) + ISIKLAR[isik].abajur * gecis;
        // Elin ışığı odanın renginden pay alır ama her saatte okunur kalır
        V3 oi = L * .10f + A * .06f + W * .02f; oi = oi * (1 / std::fmax(std::fmax(oi.x, oi.y), std::fmax(oi.z, .01f)));
        V3 elIsik = (oi * .45f + V3{.55f, .55f, .55f}) * .46f, elOrtam = V3{.36f, .38f, .40f} + W * .012f;
        glBindBuffer(GL_ARRAY_BUFFER, pVbo); glBufferData(GL_ARRAY_BUFFER, k.size() * sizeof(PanelKose), k.data(), GL_STREAM_DRAW);

        for (int goz = 0; goz < 2; goz++) {
            if (oyun) { oyunCiz(goz, yon); continue; }
            Gorus r = gozGorusu(g, ek, goz);
            V3 yer = gozler + dondur(yon, {(goz ? 1 : -1) * .0315f, 0, 0});
            M4 M = bakisHacmi(r.sol, r.sag, r.alt, r.ust, .08f, 60) * gorus(yon, yer);
            glBindFramebuffer(GL_FRAMEBUFFER, cokFbo); glViewport(0, 0, gozEn, gozBoy);
            glDepthMask(GL_TRUE);                       // temizlemeden önce: yoksa derinlik silinmez
            glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            glEnable(GL_DEPTH_TEST); glDisable(GL_BLEND); glDisable(GL_CULL_FACE);
            odaCiz(M, W, L, A, ab);

            M4 T; T.m[12] = PANEL.x; T.m[13] = PANEL.y; T.m[14] = PANEL.z; T = M * T;
            glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA); if (pcEkran()) videoCiz(T); glDepthMask(GL_FALSE);
            glUseProgram(panel); glUniformMatrix4fv(glGetUniformLocation(panel, "M"), 1, false, T.m);
            glUniform1f(glGetUniformLocation(panel, "zaman"), tt); glUniform1i(glGetUniformLocation(panel, "yazi"), 0);
            glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, dYazi);
            glBindVertexArray(pVao); glDrawArrays(GL_TRIANGLES, 0, int(k.size()));

            if (elIxN && (eller[0].gorunur > .02f || eller[1].gorunur > .02f)) {
                glUseProgram(elP); glUniformMatrix4fv(glGetUniformLocation(elP, "M"), 1, false, M.m);
                glUniform3f(glGetUniformLocation(elP, "goz"), yer.x, yer.y, yer.z);
                glUniform3f(glGetUniformLocation(elP, "isikY"), .6f, 2.6f, .4f);
                glUniform3f(glGetUniformLocation(elP, "isikR"), elIsik.x, elIsik.y, elIsik.z); glUniform3f(glGetUniformLocation(elP, "ortam"), elOrtam.x, elOrtam.y, elOrtam.z);
                glUniform3fv(glGetUniformLocation(elP, "kb"), 25, &elBag[0].x);
                glBindVertexArray(elVao); glDepthMask(GL_TRUE);
                for (int i = 0; i < 2; i++) if (eller[i].gorunur > .02f) elCiz(eller[i], i);
            }
            glBindFramebuffer(GL_READ_FRAMEBUFFER, cokFbo); glBindFramebuffer(GL_DRAW_FRAMEBUFFER, gozFbo[goz]);
            glBlitFramebuffer(0, 0, gozEn, gozBoy, 0, 0, gozEn, gozBoy, GL_COLOR_BUFFER_BIT, GL_NEAREST);
            const GLenum at[] = {GL_COLOR_ATTACHMENT0, GL_DEPTH_ATTACHMENT}; glInvalidateFramebuffer(GL_READ_FRAMEBUFFER, 2, at);
        }
        glBindFramebuffer(GL_FRAMEBUFFER, hedef); glViewport(0, 0, ek.en, ek.boy);
        glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND); glDepthMask(GL_TRUE);
        glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT);
        glUseProgram(ekranP); glUniform1f(glGetUniformLocation(ekranP, "yon"), ters ? -1.f : 1.f); glUniform1i(glGetUniformLocation(ekranP, "goz"), 0);
        glActiveTexture(GL_TEXTURE0); glBindVertexArray(eVao);
        const int n = 40 * 40 * 6;
        for (int i = 0; i < 2; i++) { glBindTexture(GL_TEXTURE_2D, gozDoku[i]); glDrawArrays(GL_TRIANGLES, i * n, n); }
        glBindVertexArray(0);
    }
    GLuint hedef = 0;
};

Ev::Ev(Platform &p) : ic(new Ic(p)) {}
Ev::~Ev() = default;
void Ev::grafikHazir() { GLint f = 0; glGetIntegerv(GL_FRAMEBUFFER_BINDING, &f); ic->hedef = GLuint(f); ic->kur(); }
void Ev::ekran(const EkranBilgisi &e) { ic->ek = e; ic->gozYenile = true; }
void Ev::jiroskop(V3 w, int64_t t) { { std::lock_guard<std::mutex> l(ic->kilit); ic->kafa.jiroskop(w, t); } ic->hareket.jiroskop(w, t); }
void Ev::ivme(V3 a, int64_t t) { { std::lock_guard<std::mutex> l(ic->kilit); ic->kafa.ivme(a, t); } ic->hareket.ivme(a, t); }
void Ev::konumKaresi(const uint8_t *y, int en, int boy, int satir, float odak, int aci, float satirSn, int64_t ns) {
    Hareket::An an; float mk[2][3]; int n;
    {
        std::lock_guard<std::mutex> l(ic->kilit); if (!ic->kafa.hazir()) return;
        an = {ic->kafa.hamYon(ns), ic->kafa.yonZamanda(ns), ic->kafa.gozTelefon(), ic->kafa.sapma()};
        n = ic->maskeN; for (int i = 0; i < n; i++) for (int j = 0; j < 3; j++) mk[i][j] = ic->maske[i][j];
    }
    KonumAyar a; a.en = en; a.boy = boy; a.odak = odak; a.satirSn = satirSn; a.kamera = kameraYonu(aci); a.aci = aci;
    a.kol = {KAMERA.y, -KAMERA.x, -.005f};              // aynı kamera yeri, telefonun kendi eksenlerinde
    if (float d = ic->hareket.kare(y, satir, ns, a, an, mk, n)) { std::lock_guard<std::mutex> l(ic->kilit); ic->kafa.yawKaydir(d); }
}
void Ev::telefonBilgi(const std::string &s) { ic->hareket.telefonBilgi(s); }
std::vector<uint8_t> Ev::kayitAl() { std::lock_guard<std::mutex> l(ic->kilit); return std::move(ic->kayitCikan); }
void Ev::telefonAdi(const std::string &s) { ic->telefonAdi = s; }
bool Ev::videoAl(std::vector<uint8_t> &v, bool &a, int &en, int &boy, int &sira, int ms) {
    ag::Alici::Kare k; if (!ic->pc.kareAl(k, ms)) return false; v.swap(k.v); a = k.anahtar; { std::lock_guard<std::mutex> l(ic->oKilit); sira = ++ic->oSira; ic->oKare[sira % 64] = {sira, k.vr, k.on}; }
    auto b = ic->pc.bilgi(); en = b.en; boy = b.boy; return true; }
void Ev::videoSifirla() { ic->pc.cozucuSifirlandi(); }
void Ev::videoDoku(unsigned d, unsigned hedef, const float *m, int sira) {
    if (m && sira) { std::lock_guard<std::mutex> l(ic->oKilit); const auto &o = ic->oKare[sira % 64]; if (o.sira == sira) { ic->oSon = o; uint32_t n = o.on.pozNo; if (o.vr && n && ic->pozNo - n < 250) { float y = float(ic->son - ic->pozAn[n % 256]); ic->yas += (y - ic->yas) * .05f; } } }
    ic->vDoku = d; ic->vHedef = hedef; if (m) memcpy(ic->vMat, m, 64); ic->vVar = m != nullptr; }
void Ev::agBilgi(int mhz, int mbit) { std::lock_guard<std::mutex> l(ic->kilit); ic->agBilgi = mhz << 16 | (mbit & 0xffff); }
void Ev::arkaPlan() { ic->pc.kes(); }
void Ev::denemePc(int durum, int en, int boy) { ic->denemeSayfa = PC; ic->pcB.durum = ag::Alici::Durum(durum); ic->pcB.en = en; ic->pcB.boy = boy; ic->pcB.kod = "4821"; ic->pcB.ad = "SALON"; ic->pcB.kareSn = 60; ic->pcB.kuyrukMs = 3; ic->pcB.gecikmeMs = 8; ic->agYazi = "5 GHz"; ic->pcListe.resize(1); ic->pcListe[0].ad = "SALON"; ic->pcListe[0].adres = "192.168.1.20"; }
void Ev::denemeOyun(Q q, const float f[2][4]) { ic->oSon.vr = true; ic->oSon.on.q[0] = q.x; ic->oSon.on.q[1] = q.y; ic->oSon.on.q[2] = q.z; ic->oSon.on.q[3] = q.w; memcpy(ic->oSon.on.fov, f, 32); }
bool Ev::konumAcik() { return ic->hareket.olcum([](TelefonOlcumu &o) { return o.kamerayiSabitle(); }); }
void Ev::denemeHareket(int s, float i) { ic->denemeSayfa = s; ic->denemeIler = i; if (s == TANIT) { ic->tanitBas = 0; ic->kamera = CALISIYOR; } }
void Ev::kameraDurumu(KameraDurumu d) { std::lock_guard<std::mutex> l(ic->kilit); ic->kamera = d; }
void Ev::elKaresi(KameraKaresi k) {
    { std::lock_guard<std::mutex> l(ic->kilit); k.cevir ^= ic->kafa.ters(); if (ic->kuralYeni) { ic->kuralYeni = false; ic->elMotoru.kuralKoy(ic->elKural); } }
    ic->elNs = k.ns; ic->elCevir = k.cevir; ic->elEn = k.en; ic->elBoy = k.boy;
    ic->elMotoru.kare(k);
}
bool Ev::elIsi(int &m, float *g) { return ic->elMotoru.isVar(m, g); }
void Ev::elSonucu(const float *a, const float *b, const float *c, const float *d) { ic->elMotoru.sonuc(a, b, c, d); }
void Ev::elBitti() {
    elleriKoy(ic->elMotoru.eller(), ic->elNs);
    std::lock_guard<std::mutex> l(ic->kilit); ic->maskeN = 0;   // konum motoru ellere bakmasın: onlar odanın parçası değil
    for (const El &e : ic->elMotoru.eller()) if (ic->maskeN < 2) {
        float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f; for (auto &p : e.px) { x0 = std::fmin(x0, p[0]); x1 = std::fmax(x1, p[0]); y0 = std::fmin(y0, p[1]); y1 = std::fmax(y1, p[1]); }
        float *m = ic->maske[ic->maskeN++], X = (x0 + x1) / 2, Y = (y0 + y1) / 2;
        m[0] = ic->elCevir ? float(ic->elEn - 1) - X : X; m[1] = ic->elCevir ? float(ic->elBoy - 1) - Y : Y; m[2] = std::fmax(x1 - x0, y1 - y0) * .65f;
    }
}
void Ev::elleriKoy(const std::vector<El> &e, int64_t ns) {
    V3 ky = ic->hareket.kaymaZamanda(ns);
    std::lock_guard<std::mutex> l(ic->kilit);
    ic->gelen = e; ic->gelenNs = ns; ic->yeniEl = true; ic->elSay++;
    ic->gelenKayma = ky; ic->gelenYon = ic->sabit ? ic->sabitYon : ic->kafa.yonZamanda(ns); ic->gelenTers = !ic->sabit && ic->kafa.ters();
}
// Odayı herhangi bir yerden, sıradan bir kamera gibi çizer (konum motorunun denemeleri için)
void Ev::denemeOda(Q yon, V3 yer, float tx, float ty) {
    const IsikAyari &i = ISIKLAR[1];
    glEnable(GL_DEPTH_TEST); glDisable(GL_BLEND); glDisable(GL_CULL_FACE); glDepthMask(GL_TRUE);
    ic->odaCiz(bakisHacmi(tx, tx, ty, ty, .05f, 60) * gorus(yon, yer), i.pencere * (1 / 1.6f), i.lamba * (1 / .3f), i.ates * (1 / .3f), 1);
}
void Ev::sec() { std::lock_guard<std::mutex> l(ic->kilit); ic->dokundu = true; }
void Ev::ciz(double t, int s, int d) { ic->ciz(t, s, d); }
void Ev::yonuSabitle(Q y) { std::lock_guard<std::mutex> l(ic->kilit); ic->sabit = true; ic->sabitYon = y; }
