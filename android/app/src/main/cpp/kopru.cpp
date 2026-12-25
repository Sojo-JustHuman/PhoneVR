// Android ile çekirdek arasındaki köprü. Burada karar verilmez, yalnızca aktarılır.
#include "../../../../../cekirdek/ev.h"
#include <android/asset_manager_jni.h>
#include <android/log.h>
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
