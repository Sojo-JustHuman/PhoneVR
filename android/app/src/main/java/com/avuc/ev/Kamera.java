package com.avuc.ev;

import android.annotation.SuppressLint;
import android.content.Context;
import android.graphics.ImageFormat;
import android.hardware.camera2.CameraAccessException;
import android.hardware.camera2.CameraCaptureSession;
import android.hardware.camera2.CameraCharacteristics;
import android.hardware.camera2.CameraDevice;
import android.hardware.camera2.CameraManager;
import android.hardware.camera2.CameraMetadata;
import android.hardware.camera2.CaptureRequest;
import android.media.Image;
import android.media.ImageReader;
import android.os.Handler;
import android.os.HandlerThread;
import android.os.SystemClock;
import android.util.Log;
import android.util.Range;
import android.util.SizeF;
import android.view.Surface;
import java.util.Collections;

/**
 * Kamera adaptörü: arka kameradan 640x480 kare alır ve hep EN YENİSİNİ verir.
 * İşleyen yetişemezse aradaki kareler atılır, böylece gecikme birikmez.
 * Kareler telefondan çıkmaz, kaydedilmez.
 */
final class Kamera {
    interface Alici { void kare(Image k, boolean cevir, float odak, long ns); void hata(); }

    private static final int EN = 640, BOY = 480;
    private final CameraManager cm;
    private final Alici alici;
    private HandlerThread is;
    private Handler h;
    private CameraDevice cihaz;
    private ImageReader okuyucu;
    private boolean cevir, ayniSaat;
    private float odak = EN * 0.75f;
    private volatile boolean acik;

    Kamera(Context c, Alici a) { cm = (CameraManager) c.getSystemService(Context.CAMERA_SERVICE); alici = a; }

    @SuppressLint("MissingPermission")    // izin AnaEkran'da alınır
    void ac() {
        if (acik) return;
        acik = true;
        is = new HandlerThread("kamera");
        is.start();
        h = new Handler(is.getLooper());
        try {
            String id = null;
            CameraCharacteristics o = null;
            for (String k : cm.getCameraIdList()) {
                CameraCharacteristics c = cm.getCameraCharacteristics(k);
                Integer yon = c.get(CameraCharacteristics.LENS_FACING);
                if (yon != null && yon == CameraMetadata.LENS_FACING_BACK) { id = k; o = c; break; }
            }
            if (id == null) { alici.hata(); return; }
            Integer d = o.get(CameraCharacteristics.SENSOR_ORIENTATION);
            cevir = d != null && d == 270;           // çoğunda 90: yatay tutunca görüntü düz
            Integer s = o.get(CameraCharacteristics.SENSOR_INFO_TIMESTAMP_SOURCE);
            ayniSaat = s != null && s == CameraMetadata.SENSOR_INFO_TIMESTAMP_SOURCE_REALTIME;
            float[] f = o.get(CameraCharacteristics.LENS_INFO_AVAILABLE_FOCAL_LENGTHS);
            SizeF b = o.get(CameraCharacteristics.SENSOR_INFO_PHYSICAL_SIZE);
            if (f != null && f.length > 0 && b != null && b.getWidth() > 0) {
                float x = f[0] / b.getWidth() * EN;   // görüş açısını tahmin değil, telefonun kendi bilgisi
                if (x > EN * 0.4f && x < EN * 1.6f) odak = x;
            }
            Log.i("Avuc", "kamera " + id + " aci " + d + " odak " + odak + " saat " + ayniSaat);
            okuyucu = ImageReader.newInstance(EN, BOY, ImageFormat.YUV_420_888, 3);
            okuyucu.setOnImageAvailableListener(this::kareGeldi, h);
            final CameraCharacteristics oz = o;
            cm.openCamera(id, new CameraDevice.StateCallback() {
                @Override public void onOpened(CameraDevice c) { cihaz = c; if (acik) basla(oz); else c.close(); }
                @Override public void onDisconnected(CameraDevice c) { c.close(); cihaz = null; alici.hata(); }
                @Override public void onError(CameraDevice c, int k) { Log.w("Avuc", "kamera hatasi " + k); c.close(); cihaz = null; alici.hata(); }
            }, h);
        } catch (CameraAccessException | RuntimeException e) { Log.w("Avuc", "kamera acilamadi", e); alici.hata(); }
    }

    @SuppressWarnings("deprecation")          // eski ama her sürümde çalışan yol
    private void basla(CameraCharacteristics o) {
        try {
            final Surface y = okuyucu.getSurface();
            final CaptureRequest.Builder i = cihaz.createCaptureRequest(CameraDevice.TEMPLATE_PREVIEW);
            i.addTarget(y);
            if (var(o.get(CameraCharacteristics.CONTROL_AF_AVAILABLE_MODES), CameraMetadata.CONTROL_AF_MODE_CONTINUOUS_VIDEO))
                i.set(CaptureRequest.CONTROL_AF_MODE, CameraMetadata.CONTROL_AF_MODE_CONTINUOUS_VIDEO);
            // Titreşim önleyiciler görüntüyü kaydırıp elin yerini yanıltır
            if (var(o.get(CameraCharacteristics.CONTROL_AVAILABLE_VIDEO_STABILIZATION_MODES), CameraMetadata.CONTROL_VIDEO_STABILIZATION_MODE_OFF))
                i.set(CaptureRequest.CONTROL_VIDEO_STABILIZATION_MODE, CameraMetadata.CONTROL_VIDEO_STABILIZATION_MODE_OFF);
            if (var(o.get(CameraCharacteristics.LENS_INFO_AVAILABLE_OPTICAL_STABILIZATION), CameraMetadata.LENS_OPTICAL_STABILIZATION_MODE_OFF))
                i.set(CaptureRequest.LENS_OPTICAL_STABILIZATION_MODE, CameraMetadata.LENS_OPTICAL_STABILIZATION_MODE_OFF);
            Range<Integer>[] hiz = o.get(CameraCharacteristics.CONTROL_AE_AVAILABLE_TARGET_FPS_RANGES);
            if (hiz != null) for (Range<Integer> r : hiz)
                if (r.getLower() == 30 && r.getUpper() == 30) i.set(CaptureRequest.CONTROL_AE_TARGET_FPS_RANGE, r);
            cihaz.createCaptureSession(Collections.singletonList(y), new CameraCaptureSession.StateCallback() {
                @Override public void onConfigured(CameraCaptureSession s) {
                    try { if (acik) s.setRepeatingRequest(i.build(), null, h); }
                    catch (CameraAccessException | RuntimeException e) { alici.hata(); }
                }
                @Override public void onConfigureFailed(CameraCaptureSession s) { alici.hata(); }
            }, h);
        } catch (CameraAccessException | RuntimeException e) { Log.w("Avuc", "kamera baslamadi", e); alici.hata(); }
    }
    private static boolean var(int[] l, int k) {
        if (l != null) for (int x : l) if (x == k) return true;
        return false;
    }

    private void kareGeldi(ImageReader r) {
        Image k;
        try { k = r.acquireLatestImage(); } catch (RuntimeException e) { return; }
        if (k == null) return;
        try {
            long ns = k.getTimestamp();
            // Bazı telefonlar kamerayı başka saatle damgalar; sensörlerin saatine çevir
            if (!ayniSaat) ns += SystemClock.elapsedRealtimeNanos() - System.nanoTime();
            if (acik) alici.kare(k, cevir, odak, ns);
        } finally { k.close(); }
    }

    void kapat() {
        if (!acik) return;
        acik = false;
        final HandlerThread t = is;
        h.post(() -> {
            if (cihaz != null) { cihaz.close(); cihaz = null; }
            if (okuyucu != null) { okuyucu.close(); okuyucu = null; }
            t.quitSafely();
        });
        try { t.join(1500); } catch (InterruptedException ignored) {}
    }
}
