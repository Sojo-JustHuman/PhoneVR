package com.avuc.ev;

import android.app.Activity;
import android.opengl.GLSurfaceView;
import android.os.Build;
import android.util.DisplayMetrics;
import android.view.Display;
import android.view.View;
import android.view.Window;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;
import java.util.Calendar;
import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;

/** Ekran adaptörü: tam ekran, 60 Hz ve çizim döngüsü. */
final class Ekran implements GLSurfaceView.Renderer {
    private final Activity a;
    private float inX, inY;      // inç başına piksel

    private final Goruntu goruntu;

    Ekran(Activity a, Goruntu g) { this.a = a; goruntu = g; }

    GLSurfaceView kur() {
        Window w = a.getWindow();
        w.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        WindowManager.LayoutParams p = w.getAttributes();
        // Yeni olan özellik sorulur, yoksa sessizce atlanır
        if (Build.VERSION.SDK_INT >= 30) p.layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS;
        else if (Build.VERSION.SDK_INT >= 28) p.layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
        p.preferredDisplayModeId = altmisHertz();
        w.setAttributes(p);

        DisplayMetrics m = new DisplayMetrics();
        a.getWindowManager().getDefaultDisplay().getRealMetrics(m);
        inX = m.xdpi; inY = m.ydpi;
        double kosegen = Math.hypot(m.widthPixels / inX, m.heightPixels / inY);
        if (!(kosegen > 4 && kosegen < 8.5)) inX = inY = m.densityDpi;   // bazı telefonlar yanlış bildirir

        GLSurfaceView g = new GLSurfaceView(a);
        g.setEGLContextClientVersion(3);
        g.setEGLConfigChooser(8, 8, 8, 0, 0, 0);
        g.setPreserveEGLContextOnPause(true);
        g.setRenderer(this);
        return g;
    }

    /** Aynı çözünürlükte 60 Hz'e en yakın kip: 120 Hz telefonu boşuna ısıtır. */
    private int altmisHertz() {
        Display d = a.getWindowManager().getDefaultDisplay();
        Display.Mode s = d.getMode();
        for (Display.Mode m : d.getSupportedModes())
            if (m.getPhysicalWidth() == d.getMode().getPhysicalWidth() && m.getPhysicalHeight() == d.getMode().getPhysicalHeight()
                    && Math.abs(m.getRefreshRate() - 60) < Math.abs(s.getRefreshRate() - 60)) s = m;
        return s.getModeId();
    }

    @SuppressWarnings("deprecation")
    void cubuklariGizle() {
        Window w = a.getWindow();
        if (Build.VERSION.SDK_INT >= 30) {
            w.setDecorFitsSystemWindows(false);
            WindowInsetsController c = w.getInsetsController();
            if (c != null) {
                c.hide(WindowInsets.Type.systemBars());
                c.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
            }
        } else w.getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY | View.SYSTEM_UI_FLAG_FULLSCREEN
                | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_LAYOUT_STABLE | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION);
    }

    @Override public void onSurfaceCreated(GL10 g, EGLConfig c) { Kopru.grafikHazir(); goruntu.grafikHazir(); }
    @Override public void onSurfaceChanged(GL10 g, int en, int boy) { Kopru.ekran(en, boy, en / inX * 0.0254f, boy / inY * 0.0254f); }
    @Override public void onDrawFrame(GL10 g) {
        Calendar t = Calendar.getInstance();
        goruntu.cizimdenOnce();
        Kopru.ciz(System.nanoTime() * 1e-9, t.get(Calendar.HOUR_OF_DAY), t.get(Calendar.MINUTE));
        final byte[] k = Kopru.kayitAl();
        if (k != null) new Thread(() -> Kayit.yaz(a.getApplicationContext(), k), "kayit").start();
    }
}
