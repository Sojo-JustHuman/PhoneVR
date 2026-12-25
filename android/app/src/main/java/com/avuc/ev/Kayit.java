package com.avuc.ev;

import android.content.ContentValues;
import android.content.Context;
import android.net.Uri;
import android.os.Build;
import android.os.Environment;
import android.provider.MediaStore;
import android.util.Log;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.OutputStream;
import java.text.SimpleDateFormat;
import java.util.Date;
import java.util.Locale;

/** Sorun arama kaydını İndirilenler'e yazar. Kayıt yalnızca sayı içerir, görüntü içermez. İzin gerektirmez. */
final class Kayit {
    static void yaz(Context c, byte[] veri) {
        String ad = "avuc_kayit_" + new SimpleDateFormat("MMdd_HHmmss", Locale.US).format(new Date()) + ".bin";
        try {
            if (Build.VERSION.SDK_INT >= 29) {
                ContentValues d = new ContentValues();
                d.put(MediaStore.MediaColumns.DISPLAY_NAME, ad);
                d.put(MediaStore.MediaColumns.MIME_TYPE, "application/octet-stream");
                d.put(MediaStore.MediaColumns.RELATIVE_PATH, Environment.DIRECTORY_DOWNLOADS);
                Uri u = c.getContentResolver().insert(MediaStore.Downloads.EXTERNAL_CONTENT_URI, d);
                if (u == null) return;
                try (OutputStream o = c.getContentResolver().openOutputStream(u)) { if (o != null) o.write(veri); }
            } else {
                try (OutputStream o = new FileOutputStream(new File(c.getExternalFilesDir(null), ad))) { o.write(veri); }
            }
        } catch (IOException | RuntimeException e) { Log.w("Avuc", "kayit yazilamadi", e); }
    }
    private Kayit() {}
}
