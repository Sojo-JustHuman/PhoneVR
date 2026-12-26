// Android ile çekirdek arasındaki köprü. Burada karar verilmez, yalnızca aktarılır.
#include "../../../../../cekirdek/ev.h"
#include <android/asset_manager_jni.h>
#include <android/log.h>
#include <cstring>
#include <fstream>
#include <iterator>
#include <jni.h>

namespace {
struct AndroidPlatform : Platform {
    AAssetManager *am = nullptr;
    std::string klasor;
    std::vector<uint8_t> varlikOku(const char *ad) override {
        std::vector<uint8_t> v;
        if (AAsset *a = AAssetManager_open(am, ad, AASSET_MODE_BUFFER)) {
            v.resize(size_t(AAsset_getLength64(a)));
            size_t n = 0;
            while (n < v.size()) { int k = AAsset_read(a, v.data() + n, v.size() - n); if (k <= 0) break; n += size_t(k); }
            v.resize(n);
            AAsset_close(a);
        }
        return v;
    }
    std::string ayarOku() override {
        std::ifstream f(klasor + "/ayar.txt");
        return {std::istreambuf_iterator<char>(f), {}};
    }
    void ayarYaz(const std::string &s) override { std::ofstream(klasor + "/ayar.txt") << s; }
    void bilgi(const std::string &s) override { __android_log_print(ANDROID_LOG_INFO, "Avuc", "%s", s.c_str()); }
};
AndroidPlatform platform;
Ev *ev = nullptr;             // uygulama yaşadıkça tek tane
}

#define J(ad) extern "C" JNIEXPORT void JNICALL Java_com_avuc_ev_Kopru_##ad
J(kur)(JNIEnv *e, jclass, jobject am, jstring klasor) {
    if (ev) return;
    platform.am = AAssetManager_fromJava(e, e->NewGlobalRef(am));
    const char *k = e->GetStringUTFChars(klasor, nullptr);
    platform.klasor = k;
    e->ReleaseStringUTFChars(klasor, k);
    ev = new Ev(platform);
}
J(grafikHazir)(JNIEnv *, jclass) { ev->grafikHazir(); }
J(ekran)(JNIEnv *, jclass, jint en, jint boy, jfloat enM, jfloat boyM) { ev->ekran({en, boy, enM, boyM}); }
J(ciz)(JNIEnv *, jclass, jdouble sn, jint saat, jint dk) { ev->ciz(sn, saat, dk); }
J(jiroskop)(JNIEnv *, jclass, jfloat x, jfloat y, jfloat z, jlong ns) { ev->jiroskop({x, y, z}, ns); }
J(ivme)(JNIEnv *, jclass, jfloat x, jfloat y, jfloat z, jlong ns) { ev->ivme({x, y, z}, ns); }
J(sec)(JNIEnv *, jclass) { ev->sec(); }
J(kameraDurumu)(JNIEnv *, jclass, jint d) { ev->kameraDurumu(Ev::KameraDurumu(d)); }

template <class T> static T *adres(JNIEnv *e, jobject b) { return static_cast<T *>(e->GetDirectBufferAddress(b)); }
J(elKaresi)(JNIEnv *e, jclass, jobject y, jobject u, jobject v, jint en, jint boy, jint ys, jint uvs, jint uva, jboolean cevir, jfloat odak, jlong ns) {
    ev->elKaresi({adres<uint8_t>(e, y), adres<uint8_t>(e, u), adres<uint8_t>(e, v), en, boy, ys, uvs, uva, cevir != 0, odak, ns});
}
extern "C" JNIEXPORT jint JNICALL Java_com_avuc_ev_Kopru_elIsi(JNIEnv *e, jclass, jobject g) {
    int m;
    return ev->elIsi(m, adres<float>(e, g)) ? m : -1;
}
J(elSonucu)(JNIEnv *e, jclass, jint, jobject a, jobject b, jobject c, jobject d) {
    ev->elSonucu(adres<float>(e, a), adres<float>(e, b), adres<float>(e, c), adres<float>(e, d));
}
J(elBitti)(JNIEnv *, jclass) { ev->elBitti(); }
J(konumKaresi)(JNIEnv *e, jclass, jobject y, jint en, jint boy, jint satir, jfloat odak, jint aci, jfloat satirSn, jlong ns) {
    ev->konumKaresi(adres<uint8_t>(e, y), en, boy, satir, odak, aci, satirSn, ns);
}
J(telefonBilgi)(JNIEnv *e, jclass, jstring s) { const char *c = e->GetStringUTFChars(s, nullptr); if (c) { ev->telefonBilgi(c); e->ReleaseStringUTFChars(s, c); } }
extern "C" JNIEXPORT jbyteArray JNICALL Java_com_avuc_ev_Kopru_kayitAl(JNIEnv *e, jclass) {
    std::vector<uint8_t> k = ev->kayitAl(); if (k.empty()) return nullptr;
    jbyteArray d = e->NewByteArray(jsize(k.size())); if (d) e->SetByteArrayRegion(d, 0, jsize(k.size()), reinterpret_cast<const jbyte *>(k.data()));
    return d;
}
extern "C" JNIEXPORT jboolean JNICALL Java_com_avuc_ev_Kopru_konumAcik(JNIEnv *, jclass) { return ev->konumAcik(); }

// ---- bilgisayar ekranı
J(telefonAdi)(JNIEnv *e, jclass, jstring s) { const char *c = e->GetStringUTFChars(s, nullptr); if (c) { ev->telefonAdi(c); e->ReleaseStringUTFChars(s, c); } }
extern "C" JNIEXPORT jint JNICALL Java_com_avuc_ev_Kopru_videoAl(JNIEnv *e, jclass, jobject h, jintArray b, jint ms) {
    static std::vector<uint8_t> v;                    // yalnızca çözücü iş parçacığı kullanır
    bool a = false; int en = 0, boy = 0, sira = 0; if (!ev->videoAl(v, a, en, boy, sira, ms) || jlong(v.size()) > e->GetDirectBufferCapacity(h)) return 0;
    memcpy(adres<uint8_t>(e, h), v.data(), v.size()); jint q[4] = {a, en, boy, sira}; e->SetIntArrayRegion(b, 0, 4, q); return jint(v.size());
}
J(videoSifirla)(JNIEnv *, jclass) { ev->videoSifirla(); }
J(videoDoku)(JNIEnv *e, jclass, jint d, jint h, jfloatArray m, jint sira) { float x[16]; e->GetFloatArrayRegion(m, 0, 16, x); ev->videoDoku(unsigned(d), unsigned(h), x, sira); }
J(arkaPlan)(JNIEnv *, jclass) { ev->arkaPlan(); }
J(agBilgi)(JNIEnv *, jclass, jint m, jint h) { ev->agBilgi(m, h); }
