package com.avuc.ev;

import android.content.res.AssetManager;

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
    private Kopru() {}
}
