package org.pumpkinos.android;

import android.app.Activity;
import android.content.Context;
import android.os.Build;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import android.util.Log;
import android.view.DisplayCutout;
import android.view.MotionEvent;
import android.view.View;
import android.view.WindowInsets;
import android.view.inputmethod.InputMethodManager;
import android.widget.Toast;

// Additions for a phone that are kept apart from PumpkinActivity.
final class PhoneExtras {
    private static final String TAG = "PumpkinOS";
    private final Activity activity;

    PhoneExtras(Activity activity) {
        this.activity = activity;
    }

    boolean closing() {
        return closing;
    }

    void watchKeyboard() {
        View decor = activity.getWindow().getDecorView();
        decor.getViewTreeObserver().addOnGlobalLayoutListener(this::moveForKeyboard);
        decor.setOnApplyWindowInsetsListener((v, insets) -> {
            v.post(this::moveForKeyboard);
            return v.onApplyWindowInsets(insets);
        });
    }

    // A tap moves the Palm insertion point, so the character being composed is
    // finished where it is and the keyboard starts again with empty text.
    void touch(MotionEvent event, View textEdit, boolean keyboardShown) {
        if (event.getActionMasked() == MotionEvent.ACTION_DOWN && textEdit != null && keyboardShown) {
            InputMethodManager imm = (InputMethodManager) activity.getSystemService(Context.INPUT_METHOD_SERVICE);
            imm.restartInput(textEdit);
            Log.i(TAG, "new keyboard text after a tap");
        }
    }

    // Back is the Palm Home button; pressed again within two seconds it closes
    // PumpkinOS.
    private static final long BACK_AGAIN_MS = 2000;
    private long lastBack = -BACK_AGAIN_MS;
    private boolean closing;
    private Toast backToast;

    // Returns true if this press closes the app and must not reach PumpkinOS.
    boolean backPressed() {
        long now = SystemClock.uptimeMillis();
        if (closing) return true;
        if (now - lastBack >= BACK_AGAIN_MS) {
            lastBack = now;
            backToast = Toast.makeText(activity, R.string.back_again, Toast.LENGTH_SHORT);
            backToast.show();
            return false;
        }
        closing = true;
        if (backToast != null) backToast.cancel();
        Log.i(TAG, "closing");
        // PumpkinOS stops its apps and saves the preferences, SDL_main returns
        // and SDL finishes this activity. If that hangs, close anyway.
        PumpkinActivity.sendQuit();
        new Handler(Looper.getMainLooper()).postDelayed(activity::finishAndRemoveTask, 4000);
        return true;
    }

    // While the keyboard is open, the Palm screen moves up over the empty strip
    // above it, as far as the camera cutout, so that less of it is covered.
    private void moveForKeyboard() {
        View mSurface = PumpkinActivity.surface();
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.R || mSurface == null) return;
        WindowInsets insets = activity.getWindow().getDecorView().getRootWindowInsets();
        float up = 0;
        if (insets != null && insets.isVisible(WindowInsets.Type.ime())) {
            int w = mSurface.getWidth(), h = mSurface.getHeight();
            int covered = insets.getInsets(WindowInsets.Type.ime()).bottom;
            float screen = Math.min(h, w * PALM_HEIGHT / PALM_WIDTH);
            float strip = (h - screen) / 2;
            DisplayCutout cutout = insets.getDisplayCutout();
            float room = strip - (cutout == null ? 0 : cutout.getSafeInsetTop());
            up = Math.max(0, Math.min(room, covered - strip));
        }
        if (mSurface.getTranslationY() != -up) {
            Log.i(TAG, "screen moved up by " + up);
            mSurface.setTranslationY(-up);
        }
    }

    // the whole screen with the dock, as in script/pumpkin_android.lua
    private static final float PALM_WIDTH = 320, PALM_HEIGHT = 532;
}
