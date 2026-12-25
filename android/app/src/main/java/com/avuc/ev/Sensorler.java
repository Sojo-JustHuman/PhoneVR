package com.avuc.ev;

import android.content.Context;
import android.hardware.Sensor;
import android.hardware.SensorEvent;
import android.hardware.SensorEventListener;
import android.hardware.SensorManager;
import android.os.Handler;
import android.os.HandlerThread;

/** Sensör adaptörü: jiroskop ve ivme ölçeri okuyup çekirdeğe aktarır. */
final class Sensorler implements SensorEventListener {
    private final SensorManager sm;
    private final Sensor jiroskop, ivme;
    private HandlerThread is;

    Sensorler(Context c) {
        sm = (SensorManager) c.getSystemService(Context.SENSOR_SERVICE);
        jiroskop = sm.getDefaultSensor(Sensor.TYPE_GYROSCOPE);
        ivme = sm.getDefaultSensor(Sensor.TYPE_ACCELEROMETER);
    }
    boolean yeterli() { return jiroskop != null && ivme != null; }

    void ac() {
        if (!yeterli() || is != null) return;
        is = new HandlerThread("sensor");
        is.start();
        Handler h = new Handler(is.getLooper());
        sm.registerListener(this, jiroskop, 5000, h);    // mikrosaniye: saniyede 200 kez
        sm.registerListener(this, ivme, 5000, h);
    }
    void kapat() {
        sm.unregisterListener(this);
        if (is != null) { is.quitSafely(); is = null; }
    }
    @Override public void onSensorChanged(SensorEvent e) {
        float[] v = e.values;
        if (e.sensor.getType() == Sensor.TYPE_GYROSCOPE) Kopru.jiroskop(v[0], v[1], v[2], e.timestamp);
        else Kopru.ivme(v[0], v[1], v[2], e.timestamp);
    }
    @Override public void onAccuracyChanged(Sensor s, int d) {}
}
