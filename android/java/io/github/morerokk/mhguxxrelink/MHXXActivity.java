// Monster Hunter XX in the shared APK: SDL's activity, loading the MHXX runtime (libmhxxmain.so) and its game code
// (libmhxxgame.so) from a process of its own.
package io.github.morerokk.mhguxxrelink;

import android.os.Build;
import android.os.Bundle;
import android.view.Window;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;

import org.libsdl.app.SDLActivity;

public class MHXXActivity extends SDLActivity {
    @Override protected String[] getLibraries() {
        return new String[] { "SDL3", "mhxxmain" };
    }

    @Override protected void onCreate(Bundle saved) {
        super.onCreate(saved);
        hideBars();
    }

    @Override public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) hideBars();
    }

    @Override protected void onResume() {
        super.onResume();
        hideBars();
    }

    private void hideBars() {
        Window w = getWindow();
        if (w == null) return;
        if (Build.VERSION.SDK_INT >= 30) {
            w.setDecorFitsSystemWindows(false);
            WindowInsetsController c = w.getInsetsController();
            if (c != null) {
                c.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
                c.hide(WindowInsets.Type.systemBars());
            }
            w.getAttributes().layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS;
        }
    }
}
