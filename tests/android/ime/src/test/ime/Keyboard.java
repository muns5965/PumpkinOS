package test.ime;

import android.content.*;
import android.graphics.Color;
import android.inputmethodservice.InputMethodService;
import android.util.Log;
import android.view.*;
import android.view.inputmethod.InputConnection;

/**
 * A keyboard driven by the test: am broadcast -a test.ime -e do COMMAND.
 * Commands, several separated by ';', with hex UTF-16 for text:
 * c=compose, t=commit, f=finish composing, d=N delete before, k=N key,
 * m=-1 or 1 arrow if there is text on that side, p=copy and paste.
 */
public class Keyboard extends InputMethodService {
    private final BroadcastReceiver receiver = new BroadcastReceiver() {
        @Override
        public void onReceive(Context context, Intent intent) {
            InputConnection ic = getCurrentInputConnection();
            for (String s : intent.getStringExtra("do").split(";")) {
                String[] p = s.split("=", 2);
                String arg = p.length > 1 ? p[1] : "";
                Log.i("TestIme", s + (ic == null ? " no connection" : ""));
                if (ic == null) return;
                switch (p[0]) {
                    case "c": ic.setComposingText(text(arg), 1); break;
                    case "t": ic.commitText(text(arg), 1); break;
                    case "f": ic.finishComposingText(); break;
                    case "d": ic.deleteSurroundingText(Integer.parseInt(arg), 0); break;
                    case "m":
                        boolean left = arg.startsWith("-");
                        CharSequence edge = left ? ic.getTextBeforeCursor(1, 0) : ic.getTextAfterCursor(1, 0);
                        if (edge != null && edge.length() == 0) break;
                        sendDownUpKeyEvents(left ? KeyEvent.KEYCODE_DPAD_LEFT : KeyEvent.KEYCODE_DPAD_RIGHT);
                        break;
                    case "p":
                        ((ClipboardManager) getSystemService(CLIPBOARD_SERVICE)).setPrimaryClip(ClipData.newPlainText("", text(arg)));
                        ic.performContextMenuAction(android.R.id.paste);
                        break;
                    case "k": sendDownUpKeyEvents(Integer.parseInt(arg)); break;
                }
            }
        }
    };

    private static String text(String hex) {
        StringBuilder b = new StringBuilder();
        for (int i = 0; i + 4 <= hex.length(); i += 4) b.append((char) Integer.parseInt(hex.substring(i, i + 4), 16));
        return b.toString();
    }

    @Override
    public void onCreate() {
        super.onCreate();
        IntentFilter f = new IntentFilter("test.ime");
        if (android.os.Build.VERSION.SDK_INT >= 33) registerReceiver(receiver, f, Context.RECEIVER_EXPORTED);
        else registerReceiver(receiver, f);
    }

    @Override
    public boolean onEvaluateFullscreenMode() { return false; }

    @Override
    public View onCreateInputView() {
        // a plain View would grow over the whole screen and take every touch
        android.widget.FrameLayout v = new android.widget.FrameLayout(this);
        View keys = new View(this);
        keys.setBackgroundColor(Color.rgb(0, 160, 0));
        v.addView(keys, new android.widget.FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, getResources().getDisplayMetrics().heightPixels * 2 / 5));
        return v;
    }
}
