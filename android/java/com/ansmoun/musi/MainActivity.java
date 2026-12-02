package com.ansmoun.musi;

import android.app.NativeActivity;
import android.os.Build;
import android.os.Bundle;

/* NativeActivity sin codigo Java no puede pedir permisos en runtime:
 * requestPermissions debe correr en el hilo de UI, y android_main (native
 * app glue) vive en otro hilo. Esta actividad solo pide el permiso de audio
 * y delega todo lo demas en NativeActivity. */
public class MainActivity extends NativeActivity {
    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        String perm = Build.VERSION.SDK_INT >= 33
            ? "android.permission.READ_MEDIA_AUDIO"
            : "android.permission.READ_EXTERNAL_STORAGE";
        try {
            requestPermissions(new String[]{ perm }, 1);
        } catch (Exception ignored) {
        }
    }
}
