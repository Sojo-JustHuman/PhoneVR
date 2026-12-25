package com.avuc.ev;

import android.content.res.AssetFileDescriptor;
import android.content.res.AssetManager;
import android.media.Image;
import android.os.SystemClock;
import android.util.Log;
import java.io.FileInputStream;
import java.io.IOException;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.MappedByteBuffer;
import java.nio.channels.FileChannel;
import java.util.HashMap;
import java.util.Map;
import org.tensorflow.lite.Interpreter;

/** Yapay zekâ adaptörü: çekirdeğin istediği modeli çalıştırıp sonucu geri verir. Karar çekirdektedir. */
final class Eller implements Kamera.Alici {
    private static final int YOK = 0, CALISIYOR = 2;
    private static final int AVUC = 0, EKLEM = 1;
    private static final float YAVAS_MS = 24;      // eklem modeli bundan yavaşsa hafifine geç

    private final AssetManager am;
    private Interpreter avuc, eklem;
    private boolean hafif, bozuk, ilk = true;
    private float ort; private int say;
    private final ByteBuffer giris = tampon(224 * 224 * 3), girisAvuc = parca(giris, 192 * 192 * 3);   // motor tam boy tampon ister
    private final ByteBuffer[] ac = {tampon(2016 * 18), tampon(2016)};
    private final ByteBuffer[] ec = {tampon(63), tampon(1), tampon(1), tampon(63)};

    Eller(AssetManager am) { this.am = am; }

    private static ByteBuffer tampon(int n) { return ByteBuffer.allocateDirect(n * 4).order(ByteOrder.nativeOrder()); }
    private static ByteBuffer parca(ByteBuffer b, int n) {
        ByteBuffer k = b.duplicate();
        k.limit(n * 4);
        return k.slice().order(ByteOrder.nativeOrder());
    }
    private Interpreter yukle(String ad) throws IOException {
        try (AssetFileDescriptor f = am.openFd(ad); FileInputStream s = new FileInputStream(f.getFileDescriptor())) {
            MappedByteBuffer m = s.getChannel().map(FileChannel.MapMode.READ_ONLY, f.getStartOffset(), f.getDeclaredLength());
            return new Interpreter(m, new Interpreter.Options().setNumThreads(2).setUseXNNPACK(true));
        }
    }
    private void hazirla() {
        if (avuc != null || bozuk) return;
        try { avuc = yukle("avuc.tflite"); eklem = yukle(hafif ? "eklem_hafif.tflite" : "eklem_tam.tflite"); }
        catch (IOException | RuntimeException e) { Log.e("Avuc", "el modeli yuklenemedi", e); bozuk = true; hata(); }
    }

    @Override public void hata() { Kopru.kameraDurumu(YOK); }

    @Override public void kare(Image k, boolean cevir, float odak, long ns) {
        hazirla();
        if (bozuk) return;
        if (ilk) { ilk = false; Kopru.kameraDurumu(CALISIYOR); }
        Image.Plane[] p = k.getPlanes();
        Kopru.elKaresi(p[0].getBuffer(), p[1].getBuffer(), p[2].getBuffer(), k.getWidth(), k.getHeight(),
                p[0].getRowStride(), p[1].getRowStride(), p[1].getPixelStride(), cevir, odak, ns);
        try {
            int m;
            while ((m = Kopru.elIsi(giris)) >= 0) {
                ByteBuffer[] c = m == AVUC ? ac : ec;
                ByteBuffer g = m == AVUC ? girisAvuc : giris;
                g.rewind();
                Map<Integer, Object> o = new HashMap<>();
                for (int i = 0; i < c.length; i++) { c[i].rewind(); o.put(i, c[i]); }
                long t = SystemClock.elapsedRealtimeNanos();
                (m == AVUC ? avuc : eklem).runForMultipleInputsOutputs(new Object[]{g}, o);
                if (m == EKLEM) olc((SystemClock.elapsedRealtimeNanos() - t) * 1e-6f);
                Kopru.elSonucu(m, c[0], c[1], m == AVUC ? c[1] : c[2], m == AVUC ? c[1] : c[3]);
            }
        } catch (IllegalArgumentException | IllegalStateException e) { Log.e("Avuc", "el modeli calismadi", e); bozuk = true; hata(); return; }
        Kopru.elBitti();
        if (!hafif && say > 40 && ort > YAVAS_MS) {
            try { Interpreter y = yukle("eklem_hafif.tflite"); eklem.close(); eklem = y; hafif = true; Log.i("Avuc", "hafif el modeline gecildi, tam model " + ort + " ms"); }
            catch (IOException | RuntimeException e) { say = 0; }
        }
    }
    private void olc(float ms) { say++; ort += (ms - ort) / Math.min(say, 30); }
}
