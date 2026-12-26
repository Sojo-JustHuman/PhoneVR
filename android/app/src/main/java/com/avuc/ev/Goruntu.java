package com.avuc.ev;

import android.content.Context;
import android.graphics.SurfaceTexture;
import android.media.MediaCodec;
import android.media.MediaFormat;
import android.net.wifi.WifiManager;
import android.opengl.GLES11Ext;
import android.opengl.GLES30;
import android.os.Build;
import android.util.Log;
import android.view.Surface;
import java.nio.ByteBuffer;

/**
 * Bilgisayar görüntüsü adaptörü: çekirdekten gelen H.264 karelerini telefonun video çözücüsüne verir,
 * çıkan görüntüyü çizimin kullanacağı dokuya koyar. Hep en yeni kare gösterilir, eskisi bekletilmez.
 */
final class Goruntu {
    private final Context c;
    private volatile Surface yuzey;
    private volatile int nesil;                 // çizim yüzeyi her yeniden kurulduğunda artar
    private SurfaceTexture doku;
    private int dokuNo;
    private volatile boolean yeni, calis, gecerli;
    private final float[] matris = new float[16];
    private Thread is;
    private WifiManager.WifiLock hizli;
    private WifiManager.MulticastLock yayin;

    Goruntu(Context c) { this.c = c.getApplicationContext(); }

    // ---- çizim iş parçacığı
    void grafikHazir() {
        int[] t = new int[1];
        GLES30.glGenTextures(1, t, 0);
        dokuNo = t[0];
        GLES30.glBindTexture(GLES11Ext.GL_TEXTURE_EXTERNAL_OES, dokuNo);
        GLES30.glTexParameteri(GLES11Ext.GL_TEXTURE_EXTERNAL_OES, GLES30.GL_TEXTURE_MIN_FILTER, GLES30.GL_LINEAR);
        GLES30.glTexParameteri(GLES11Ext.GL_TEXTURE_EXTERNAL_OES, GLES30.GL_TEXTURE_MAG_FILTER, GLES30.GL_LINEAR);
        GLES30.glTexParameteri(GLES11Ext.GL_TEXTURE_EXTERNAL_OES, GLES30.GL_TEXTURE_WRAP_S, GLES30.GL_CLAMP_TO_EDGE);
        GLES30.glTexParameteri(GLES11Ext.GL_TEXTURE_EXTERNAL_OES, GLES30.GL_TEXTURE_WRAP_T, GLES30.GL_CLAMP_TO_EDGE);
        doku = new SurfaceTexture(dokuNo);
        doku.setOnFrameAvailableListener(s -> yeni = true);
        yeni = gecerli = false;
        yuzey = new Surface(doku);
        nesil++;
    }
    void cizimdenOnce() {
        if (!yeni) return;
        yeni = false;
        try { doku.updateTexImage(); doku.getTransformMatrix(matris); gecerli = true; } catch (RuntimeException e) { return; }
        Kopru.videoDoku(dokuNo, GLES11Ext.GL_TEXTURE_EXTERNAL_OES, matris, (int) ((doku.getTimestamp() / 1000 + 8333) / 16666));
    }

    // ---- uygulama
    void ac() {
        WifiManager w = (WifiManager) c.getSystemService(Context.WIFI_SERVICE);
        if (w != null) try {
            // Kablosuz kart güç tasarrufunda paketleri toplu verir: 100 ms'yi bulan dalgalanma yapar
            hizli = w.createWifiLock(Build.VERSION.SDK_INT >= 29 ? WifiManager.WIFI_MODE_FULL_LOW_LATENCY : WifiManager.WIFI_MODE_FULL_HIGH_PERF, "avuc:hizli");
            hizli.setReferenceCounted(false); hizli.acquire();
            yayin = w.createMulticastLock("avuc:yayin");
            yayin.setReferenceCounted(false); yayin.acquire();
        } catch (RuntimeException e) { Log.w("Avuc", "kablosuz kilit alinamadi", e); }
        calis = true;
        is = new Thread(this::coz, "goruntu");
        is.setPriority(Thread.MAX_PRIORITY - 1);
        is.start();
    }
    void kapat() {
        calis = false;
        if (is != null) try { is.join(1000); } catch (InterruptedException ignored) {}
        is = null;
        try { if (hizli != null) hizli.release(); if (yayin != null) yayin.release(); } catch (RuntimeException ignored) {}
        hizli = null; yayin = null;
    }

    private MediaCodec kur(int en, int boy) throws java.io.IOException {
        MediaCodec m = MediaCodec.createDecoderByType("video/avc");
        for (int d = 0; ; d++) {                      // hızlı kipleri dene, telefon istemezse sade kur
            MediaFormat f = MediaFormat.createVideoFormat("video/avc", en, boy);
            f.setInteger(MediaFormat.KEY_MAX_INPUT_SIZE, 4 << 20);
            f.setInteger(MediaFormat.KEY_COLOR_STANDARD, MediaFormat.COLOR_STANDARD_BT709);
            f.setInteger(MediaFormat.KEY_COLOR_RANGE, MediaFormat.COLOR_RANGE_LIMITED);
            f.setInteger(MediaFormat.KEY_COLOR_TRANSFER, MediaFormat.COLOR_TRANSFER_SDR_VIDEO);
            if (d == 0) {
                f.setInteger(MediaFormat.KEY_PRIORITY, 0);
                if (Build.VERSION.SDK_INT >= 30 && m.getCodecInfo().getCapabilitiesForType("video/avc").isFeatureSupported("low-latency")) f.setInteger("low-latency", 1);
                else if (Build.VERSION.SDK_INT >= 23) f.setInteger(MediaFormat.KEY_OPERATING_RATE, 120);
            }
            try { m.configure(f, yuzey, null, 0); m.start(); Log.i("Avuc", "cozucu " + m.getName() + " " + en + "x" + boy + " kip " + d); return m; }
            catch (RuntimeException e) { if (d > 0) { m.release(); throw e; } m.reset(); }
        }
    }
    @SuppressWarnings("deprecation")
    private void agBak() {
        try {
            WifiManager w = (WifiManager) c.getSystemService(Context.WIFI_SERVICE);
            android.net.wifi.WifiInfo i = w != null ? w.getConnectionInfo() : null;
            if (i != null) Kopru.agBilgi(Math.max(0, i.getFrequency()), Math.max(0, i.getLinkSpeed()));
        } catch (RuntimeException ignored) {}
    }
    private static void birak(MediaCodec m) { if (m != null) try { m.release(); } catch (RuntimeException ignored) {} }

    private void coz() {
        MediaCodec m = null;
        int en = 0, boy = 0, kurulan = -1;
        ByteBuffer veri = ByteBuffer.allocateDirect(4 << 20);
        int[] b = new int[4];                         // tam kare mi, en, boy, sıra
        MediaCodec.BufferInfo bi = new MediaCodec.BufferInfo();
        long sonAg = 0;
        while (calis) {
            if (android.os.SystemClock.elapsedRealtime() - sonAg > 2000) { sonAg = android.os.SystemClock.elapsedRealtime(); agBak(); }
            try {
                if (m != null && kurulan != nesil) { birak(m); m = null; Kopru.videoSifirla(); }
                int n = Kopru.videoAl(veri, b, m == null ? 50 : 3);
                if (n > 0 && yuzey != null) {
                    boolean anahtar = b[0] != 0;
                    if (b[1] > 0 && (m == null || b[1] != en || b[2] != boy)) {
                        if (!anahtar) { Kopru.videoSifirla(); continue; }
                        birak(m); m = null;
                        en = b[1]; boy = b[2]; kurulan = nesil;
                        m = kur(en, boy);
                    }
                    if (m != null) {
                        int i = m.dequeueInputBuffer(20000);
                        if (i < 0) { m.flush(); Kopru.videoSifirla(); }
                        else {
                            ByteBuffer g = m.getInputBuffer(i);
                            veri.limit(n).position(0);
                            g.clear(); g.put(veri); veri.clear();
                            m.queueInputBuffer(i, 0, n, b[3] * 16666L, anahtar ? MediaCodec.BUFFER_FLAG_KEY_FRAME : 0);
                        }
                    }
                }
                if (m == null) continue;
                int son = -1, o;
                while ((o = m.dequeueOutputBuffer(bi, 0)) != MediaCodec.INFO_TRY_AGAIN_LATER) {
                    if (o < 0) continue;
                    if (son >= 0) m.releaseOutputBuffer(son, false);     // daha yenisi hazır: eskisini gösterme
                    son = o;
                }
                if (son >= 0) m.releaseOutputBuffer(son, true);
            } catch (java.io.IOException | RuntimeException e) {
                Log.w("Avuc", "goruntu cozucu yeniden kuruluyor", e);
                birak(m); m = null;
                Kopru.videoSifirla();
                try { Thread.sleep(200); } catch (InterruptedException ignored) {}
            }
        }
        birak(m);
    }
}
