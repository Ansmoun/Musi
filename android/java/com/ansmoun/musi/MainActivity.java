package com.ansmoun.musi;

import android.Manifest;
import android.app.NativeActivity;
import android.content.ContentValues;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.provider.MediaStore;
import android.util.Log;

import java.io.File;
import java.io.FileInputStream;
import java.io.OutputStream;
import java.text.SimpleDateFormat;
import java.util.Date;
import java.util.Locale;

/* NativeActivity sin codigo Java no puede pedir permisos en runtime:
 * requestPermissions debe correr en el hilo de UI, y android_main (native
 * app glue) vive en otro hilo. Esta actividad pide el permiso de audio,
 * recoge los crash logs y delega todo lo demas en NativeActivity. */
public class MainActivity extends NativeActivity implements Thread.UncaughtExceptionHandler {
    private static final String TAG = "musi";

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        final Thread.UncaughtExceptionHandler prev = Thread.getDefaultUncaughtExceptionHandler();
        prevHandler = prev;
        Thread.setDefaultUncaughtExceptionHandler(this);

        publishPendingNativeCrash();
        super.onCreate(savedInstanceState);
        Log.i(TAG, "onCreate ok (sdk=" + Build.VERSION.SDK_INT + ")");

        String perm = Build.VERSION.SDK_INT >= 33
            ? "android.permission.READ_MEDIA_AUDIO"
            : "android.permission.READ_EXTERNAL_STORAGE";
        try {
            requestPermissions(new String[]{ perm }, 1);
        } catch (Exception ignored) {
        }
    }

    /* si el permiso de audio no se concedio (dialogo cerrado, revocado en
     * ajustes...), volver a pedirlo en cada reanudacion */
    @Override
    protected void onResume() {
        super.onResume();
        String perm = Build.VERSION.SDK_INT >= 33
            ? Manifest.permission.READ_MEDIA_AUDIO
            : Manifest.permission.READ_EXTERNAL_STORAGE;
        try {
            if (checkSelfPermission(perm) != PackageManager.PERMISSION_GRANTED)
                requestPermissions(new String[]{ perm }, 1);
        } catch (Exception ignored) {
        }
    }

    /* el binario nativo escribe aqui (externalDataPath == getExternalFilesDir)
     * al recibir SIGSEGV/SIGABRT/etc; se publica en Descargas en el siguiente
     * arranque y se archiva para no duplicar */
    private void publishPendingNativeCrash() {
        try {
            File f = new File(getExternalFilesDir(null), "musi-crash.log");
            if (!f.exists() || f.length() == 0) return;
            byte[] data = new byte[(int) f.length()];
            FileInputStream in = new FileInputStream(f);
            int n = in.read(data);
            in.close();
            if (n <= 0) return;
            String ts = new SimpleDateFormat("yyyyMMdd-HHmmss", Locale.US)
                    .format(new Date());
            writeToDownloads("musi-crash-" + ts + ".log",
                    "==== crash nativo de la ejecucion anterior ====\n"
                    + new String(data) + "\n==== fin crash nativo ====\n");
            f.renameTo(new File(getExternalFilesDir(null), "musi-crash.log.old"));
        } catch (Exception ignored) {
        }
    }

    private void dumpJavaCrash(Thread t, Throwable e) {
        try {
            StringBuilder sb = new StringBuilder();
            String ts = new SimpleDateFormat("yyyyMMdd-HHmmss", Locale.US)
                    .format(new Date());
            sb.append("==== CRASH JAVA ").append(ts).append(" ====\n");
            sb.append("sdk=").append(Build.VERSION.SDK_INT)
              .append(" hilo=").append(t.getName()).append("\n");
            appendNativeLog(sb);
            sb.append("excepcion: ").append(e.toString()).append("\n");
            for (StackTraceElement el : e.getStackTrace())
                sb.append("    at ").append(el).append("\n");
            if (e.getCause() != null)
                sb.append("causa: ").append(e.getCause().toString()).append("\n");
            String text = sb.toString();
            Log.e(TAG, text);
            writeToDownloads("musi-crash-" + ts + ".log", text);
        } catch (Exception ignored) {
        }
    }

    private void appendNativeLog(StringBuilder sb) {
        File f = new File(getExternalFilesDir(null), "musi-crash.log");
        if (!f.exists()) f = new File(getFilesDir(), "musi-crash.log");
        if (!f.exists()) {
            sb.append("(sin log nativo)\n");
        } else {
            try {
                FileInputStream in = new FileInputStream(f);
                byte[] data = new byte[(int) f.length()];
                int n = in.read(data);
                in.close();
                if (n > 0) sb.append(new String(data)).append("\n");
            } catch (Exception ignored) {
            }
        }

        /* log de pasos del ultimo arranque: dice hasta donde llego el juego */
        File cache = new File(getFilesDir(), ".cache/musi");
        File[] logs = cache.listFiles();
        if (logs != null) {
            /* insercion manual: sin Comparator ni lambda (bug del d8) */
            for (int i = 1; i < logs.length; i++) {
                File k = logs[i];
                int j = i - 1;
                while (j >= 0 && logs[j].lastModified() < k.lastModified()) {
                    logs[j + 1] = logs[j];
                    j--;
                }
                logs[j + 1] = k;
            }
            int limit = Math.min(2, logs.length);
            for (int i = 0; i < limit; i++) {
                if (!logs[i].getName().startsWith("startup-")) continue;
                try {
                    FileInputStream in = new FileInputStream(logs[i]);
                    byte[] data = new byte[(int) logs[i].length()];
                    int n = in.read(data);
                    in.close();
                    if (n > 0) {
                        sb.append("---- ").append(logs[i].getName()).append(" ----\n");
                        sb.append(new String(data)).append("\n");
                    }
                } catch (Exception ignored) {
                }
            }
        }
    }

    /* handler de crash implementado por la propia actividad: las clases
     * anidadas/anonimas disparan un NPE del d8 de build-tools 34 */
    private Thread.UncaughtExceptionHandler prevHandler;

    @Override
    public void uncaughtException(Thread t, Throwable e) {
        dumpJavaCrash(t, e);
        if (prevHandler != null) prevHandler.uncaughtException(t, e);
    }

    /* Android 10+: escritura en Descargas via MediaStore, sin permisos;
     * en versiones anteriores, ruta directa (permiso ya pedido) */
    private void writeToDownloads(String name, String text) {
        try {
            if (Build.VERSION.SDK_INT >= 29) {
                ContentValues cv = new ContentValues();
                cv.put(MediaStore.Downloads.DISPLAY_NAME, name);
                cv.put(MediaStore.Downloads.MIME_TYPE, "text/plain");
                Uri uri = getContentResolver().insert(
                        MediaStore.Downloads.EXTERNAL_CONTENT_URI, cv);
                if (uri != null) {
                    OutputStream os = getContentResolver().openOutputStream(uri);
                    os.write(text.getBytes("UTF-8"));
                    os.close();
                }
            } else {
                File dir = new File("/storage/emulated/0/Download");
                OutputStream os = new java.io.FileOutputStream(new File(dir, name), true);
                os.write(text.getBytes("UTF-8"));
                os.close();
            }
        } catch (Exception ignored) {
        }
    }
}
