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
import android.hardware.camera2.CaptureResult;
import android.hardware.camera2.TotalCaptureResult;
import android.media.Image;
import android.media.ImageReader;
import android.os.Handler;
import android.os.HandlerThread;
import android.os.SystemClock;
import android.util.Log;
import android.util.Range;
import android.util.SizeF;
import android.view.Surface;
import java.nio.ByteBuffer;
import java.util.Collections;
import java.util.concurrent.atomic.AtomicBoolean;

/**
 * Kamera adaptörü: arka kameradan 640x480 kare alır ve hep EN YENİSİNİ verir.
 * İşleyen yetişemezse aradaki kareler atılır, böylece gecikme birikmez.
 * Konum motoru (6DoF) her kareyi hemen işler; eller daha ağır olduğu için ayrı iş parçacığında,
 * boş kaldıkça en yeni karenin kopyasıyla çalışır.
 * Kareler telefondan çıkmaz, kaydedilmez.
 */
final class Kamera {
    interface Alici { void kare(Kopya k, boolean cevir, float odak, long ns); void hata(); }
    /** Bir karenin kopyası (YUV 4:2:0) */
    static final class Kopya {
        ByteBuffer y, u, v; int en, boy, ySatir, uvSatir, uvAdim;
        private static ByteBuffer al(ByteBuffer k, ByteBuffer h) {
            k.rewind();
            if (h == null || h.capacity() < k.remaining()) h = ByteBuffer.allocateDirect(k.remaining());
            h.clear(); h.put(k); h.rewind();
            return h;
        }
        void doldur(Image k) {
            Image.Plane[] p = k.getPlanes();
            y = al(p[0].getBuffer(), y); u = al(p[1].getBuffer(), u); v = al(p[2].getBuffer(), v);
            en = k.getWidth(); boy = k.getHeight(); ySatir = p[0].getRowStride(); uvSatir = p[1].getRowStride(); uvAdim = p[1].getPixelStride();
        }
    }

    private static final int EN = 640, BOY = 480;
    private final CameraManager cm;
    private final Alici alici;
    private HandlerThread is, elIs;
    private Handler h, elH;
    private final AtomicBoolean elBos = new AtomicBoolean(true);
    private final Kopya kopya = new Kopya();
    private CaptureRequest.Builder istek;
    private CameraCaptureSession oturum;
    private boolean odakSabit, odakSabitlenir;
    private volatile float net;                        // telefonun bulduğu netlik (1/metre)
    private int netBekle, sonucNo;
    private String ozet = "";
    private volatile long saatFark;
    private int aci = 90;
    private long poz = 10_000_000L, satirNs = 20_000_000L;    // pozlama ve ilk-son satır arası (telefon bildirirse güncellenir)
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
        elIs = new HandlerThread("eller");
        elIs.start();
        elH = new Handler(elIs.getLooper());
        elBos.set(true);
        odakSabit = false;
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
            aci = d != null ? d : 90;
            Float yakin = o.get(CameraCharacteristics.LENS_INFO_MINIMUM_FOCUS_DISTANCE);
            odakSabitlenir = yakin != null && yakin > 1 && var(o.get(CameraCharacteristics.CONTROL_AF_AVAILABLE_MODES), CameraMetadata.CONTROL_AF_MODE_OFF);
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
            // Kayda yazılacak: model ve kamera özellikleri (kişiye ait bir şey yok)
            ozet = android.os.Build.MODEL + " api" + android.os.Build.VERSION.SDK_INT + " kamera " + id + "/" + cm.getCameraIdList().length + " aci " + d + " saat " + s + " odak " + odak
                    + " mm " + java.util.Arrays.toString(f) + " boyut " + b + " ois " + java.util.Arrays.toString(o.get(CameraCharacteristics.LENS_INFO_AVAILABLE_OPTICAL_STABILIZATION))
                    + " eis " + java.util.Arrays.toString(o.get(CameraCharacteristics.CONTROL_AVAILABLE_VIDEO_STABILIZATION_MODES)) + " duzey " + o.get(CameraCharacteristics.INFO_SUPPORTED_HARDWARE_LEVEL)
                    + " dizi " + o.get(CameraCharacteristics.SENSOR_INFO_ACTIVE_ARRAY_SIZE);
            Kopru.telefonBilgi(ozet);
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
            istek = i;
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
                    oturum = s;
                    try { if (acik) s.setRepeatingRequest(i.build(), bilgi, h); }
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
            // Telefonlar kamerayı iki ayrı saatten biriyle damgalar ve hangisi olduğunu her zaman doğru söylemez.
            // Söylenene değil, damganın gerçekten "az önce" olduğu saate inan
            long simdi = SystemClock.elapsedRealtimeNanos(), mono = System.nanoTime();
            saatFark = simdi - ns;
            boolean a = simdi - ns >= 0 && simdi - ns < 1_000_000_000L, b = mono - ns >= 0 && mono - ns < 1_000_000_000L;
            if (b && (!a || !ayniSaat)) ns += simdi - mono;
            else if (!a) ns = simdi - 50_000_000L;       // ikisi de değil: varış anından tahmin (kalanını uyum ölçümü bulur)
            if (!acik) return;
            ns += (poz + satirNs) / 2;               // damga ilk satırın başlangıcıdır; motorlar karenin ortasını ister
            boolean konum = Kopru.konumAcik();
            Kopru.konumKaresi(k.getPlanes()[0].getBuffer(), k.getWidth(), k.getHeight(), k.getPlanes()[0].getRowStride(), odak, aci, satirNs * 1e-9f, ns);
            if (konum != odakSabit) odakla(konum);
            if (elBos.compareAndSet(true, false)) {
                kopya.doldur(k);
                final long an = ns;
                if (!elH.post(() -> { try { if (acik) alici.kare(kopya, cevir, odak, an); } finally { elBos.set(true); } })) elBos.set(true);
            }
        } finally { k.close(); }
    }

    private final CameraCaptureSession.CaptureCallback bilgi = new CameraCaptureSession.CaptureCallback() {
        @Override public void onCaptureCompleted(CameraCaptureSession s, CaptureRequest r, TotalCaptureResult c) {
            Long p = c.get(CaptureResult.SENSOR_EXPOSURE_TIME), z = c.get(CaptureResult.SENSOR_ROLLING_SHUTTER_SKEW);
            if (p != null && p > 0 && p < 100_000_000L) poz = p;
            if (++sonucNo % 150 == 5) Kopru.telefonBilgi(ozet + " | sonuc: ois " + c.get(CaptureResult.LENS_OPTICAL_STABILIZATION_MODE)
                    + " eis " + c.get(CaptureResult.CONTROL_VIDEO_STABILIZATION_MODE) + " af " + c.get(CaptureResult.CONTROL_AF_MODE) + "/" + c.get(CaptureResult.CONTROL_AF_STATE)
                    + " net " + c.get(CaptureResult.LENS_FOCUS_DISTANCE) + " poz " + poz + " satir " + satirNs + " kare " + c.get(CaptureResult.SENSOR_FRAME_DURATION)
                    + " kirpma " + c.get(CaptureResult.SCALER_CROP_REGION) + " odakmm " + c.get(CaptureResult.LENS_FOCAL_LENGTH) + " saatfark " + saatFark);
            Float n = c.get(CaptureResult.LENS_FOCUS_DISTANCE);
            Integer d = c.get(CaptureResult.CONTROL_AF_STATE);
            if (n != null && n > 0 && d != null && d == CaptureResult.CONTROL_AF_STATE_PASSIVE_FOCUSED) net = n;
            if (z != null && z > 1_000_000L && z < 60_000_000L) satirNs = z;
        }
    };
    // Netleme her oynadığında görüntü hafifçe büyüyüp küçülür ve konumu yanıltır: 6DoF açıkken
    // telefonun kendi bulduğu son netlikte sabitle (bilinmiyorsa dokunma)
    private void odakla(boolean sabit) {
        if (sabit && net <= 0 && odakSabitlenir && ++netBekle < 60) return;     // henüz netlemedi
        netBekle = 0;
        odakSabit = sabit;
        if (!odakSabitlenir || (sabit && net <= 0) || istek == null || oturum == null) return;
        try {
            istek.set(CaptureRequest.CONTROL_AF_MODE, sabit ? CameraMetadata.CONTROL_AF_MODE_OFF : CameraMetadata.CONTROL_AF_MODE_CONTINUOUS_VIDEO);
            if (sabit) istek.set(CaptureRequest.LENS_FOCUS_DISTANCE, Math.max(.2f, Math.min(net, 1.5f)));
            oturum.setRepeatingRequest(istek.build(), bilgi, h);
        } catch (CameraAccessException | RuntimeException e) { Log.w("Avuc", "netleme sabitlenemedi", e); }
    }

    void kapat() {
        if (!acik) return;
        acik = false;
        final HandlerThread t = is, e = elIs;
        h.post(() -> {
            if (cihaz != null) { cihaz.close(); cihaz = null; }
            if (okuyucu != null) { okuyucu.close(); okuyucu = null; }
            istek = null; oturum = null;
            t.quitSafely();
        });
        e.quitSafely();
        try { t.join(1500); e.join(1500); } catch (InterruptedException ignored) {}
    }
}
