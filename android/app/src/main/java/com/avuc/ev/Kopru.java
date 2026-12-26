package com.avuc.ev;

import android.content.res.AssetManager;
import java.nio.ByteBuffer;

/** Çekirdeğe (C++) açılan kapı. */
final class Kopru {
    static { System.loadLibrary("avuc"); }
    static native void kur(AssetManager am, String klasor);
    static native void grafikHazir();
    static native void ekran(int en, int boy, float enM, float boyM);
    static native void ciz(double saniye, int saat, int dakika);
    static native void jiroskop(float x, float y, float z, long ns);
    static native void ivme(float x, float y, float z, long ns);
    static native void sec();
    static native void kameraDurumu(int d);          // 0 yok, 1 izin yok, 2 çalışıyor
    static native void elKaresi(ByteBuffer y, ByteBuffer u, ByteBuffer v, int en, int boy, int ySatir, int uvSatir, int uvAdim, boolean cevir, float odak, long ns);
    static native int elIsi(ByteBuffer giris);       // çalıştırılacak model, iş bittiyse -1
    static native void elSonucu(int model, ByteBuffer a, ByteBuffer b, ByteBuffer c, ByteBuffer d);
    static native void elBitti();
    static native void konumKaresi(ByteBuffer y, int en, int boy, int satir, float odak, int sensorAcisi, float satirSn, long ns);
    static native boolean konumAcik();
    static native void telefonBilgi(String s);
    static native byte[] kayitAl();                  // saklanacak sorun arama kaydı ya da null
    static native void telefonAdi(String ad);
    static native int videoAl(ByteBuffer h264, int[] bilgi, int ms);     // boy ya da 0; bilgi: tam kare mi, en, boy, sıra
    static native void videoSifirla();
    static native void videoDoku(int doku, int hedef, float[] matris, int sira);
    static native void arkaPlan();
    static native void agBilgi(int mhz, int mbit);
    private Kopru() {}
}
