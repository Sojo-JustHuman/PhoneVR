package com.avuc.ev;

import android.Manifest;
import android.app.Activity;
import android.content.pm.PackageManager;
import android.opengl.GLSurfaceView;
import android.os.Bundle;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.widget.TextView;

/** Android'in gördüğü tek sınıf: adaptörleri kurar, gerisi çekirdeğin işidir. */
public final class AnaEkran extends Activity {
    private GLSurfaceView yuzey;
    private Sensorler sensorler;
    private Ekran ekran;
    private Kamera kamera;
    private Goruntu goruntu;
    private boolean onde;

    @Override protected void onCreate(Bundle b) {
        super.onCreate(b);
        sensorler = new Sensorler(this);
        if (!sensorler.yeterli()) {
            TextView t = new TextView(this);
            t.setText(R.string.sensor_yok);
            t.setTextSize(20);
            t.setPadding(80, 80, 80, 80);
            setContentView(t);
            return;
        }
        Kopru.kur(getApplicationContext().getAssets(), getFilesDir().getAbsolutePath());
        Kopru.telefonAdi(android.os.Build.MODEL);
        goruntu = new Goruntu(this);
        ekran = new Ekran(this, goruntu);
        yuzey = ekran.kur();
        setContentView(yuzey);
        kamera = new Kamera(this, new Eller(getApplicationContext().getAssets()));
        if (!izinli()) {
            Kopru.kameraDurumu(1);
            requestPermissions(new String[]{Manifest.permission.CAMERA}, 1);
        }
    }
    private boolean izinli() { return checkSelfPermission(Manifest.permission.CAMERA) == PackageManager.PERMISSION_GRANTED; }
    @Override public void onRequestPermissionsResult(int k, String[] a, int[] s) { if (onde && izinli()) kamera.ac(); }
    @Override protected void onResume() {
        super.onResume();
        onde = true;
        if (yuzey != null) { yuzey.onResume(); sensorler.ac(); goruntu.ac(); if (izinli()) kamera.ac(); }
    }
    @Override protected void onPause() { onde = false; if (yuzey != null) { kamera.kapat(); Kopru.arkaPlan(); goruntu.kapat(); sensorler.kapat(); yuzey.onPause(); } super.onPause(); }
    @Override public void onWindowFocusChanged(boolean o) { super.onWindowFocusChanged(o); if (o && ekran != null) ekran.cubuklariGizle(); }
    @Override public boolean onTouchEvent(MotionEvent e) {
        if (yuzey != null && e.getAction() == MotionEvent.ACTION_DOWN) Kopru.sec();
        return true;
    }
    @Override public boolean onKeyDown(int k, KeyEvent e) {
        if (yuzey != null && e.getRepeatCount() == 0 && (k == KeyEvent.KEYCODE_BUTTON_A || k == KeyEvent.KEYCODE_ENTER || k == KeyEvent.KEYCODE_DPAD_CENTER)) {
            Kopru.sec();
            return true;
        }
        return super.onKeyDown(k, e);
    }
}
