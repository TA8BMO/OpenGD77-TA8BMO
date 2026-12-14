/*
 * TA8BMO Link - Android app
 *
 * Shows the TA8BMO Link web page (served by bridge.py) and turns the phone's
 * volume-down key into PTT: held = transmit, released = receive. The page does
 * the rest exactly as in a browser; the app only calls window.linkHwPtt(true/false).
 */
package tr.ta8bmo.link;

import android.Manifest;
import android.app.Activity;
import android.app.AlertDialog;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.os.Bundle;
import android.text.InputType;
import android.view.HapticFeedbackConstants;
import android.view.KeyEvent;
import android.view.WindowManager;
import android.webkit.PermissionRequest;
import android.webkit.WebChromeClient;
import android.webkit.WebResourceError;
import android.webkit.WebResourceRequest;
import android.webkit.WebSettings;
import android.webkit.WebView;
import android.webkit.WebViewClient;
import android.widget.EditText;

import java.util.Arrays;

public class MainActivity extends Activity {
    private static final String DEFAULT_URL = "https://"; // empty: each user types their own Link address
    private static final int REQ_MIC = 1;

    private WebView web;
    private SharedPreferences prefs;
    private boolean pttHeld = false;
    private PermissionRequest pendingMic = null;
    private AlertDialog dialog = null;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        prefs = getSharedPreferences("link", MODE_PRIVATE);

        web = new WebView(this);
        setContentView(web);
        WebSettings s = web.getSettings();
        s.setJavaScriptEnabled(true);
        s.setDomStorageEnabled(true);
        s.setMediaPlaybackRequiresUserGesture(false);

        web.setWebViewClient(new WebViewClient() {
            @Override
            public boolean shouldOverrideUrlLoading(WebView view, WebResourceRequest request) {
                return false; // stay inside the app
            }

            @Override
            public void onReceivedError(WebView view, WebResourceRequest request, WebResourceError error) {
                if (request.isForMainFrame()) {
                    askUrl(true);
                }
            }
        });

        web.setWebChromeClient(new WebChromeClient() {
            @Override
            public void onPermissionRequest(final PermissionRequest request) {
                runOnUiThread(new Runnable() {
                    @Override
                    public void run() {
                        // Only the microphone, and only for the page this app was pointed at.
                        boolean mic = Arrays.asList(request.getResources()).contains(PermissionRequest.RESOURCE_AUDIO_CAPTURE);
                        String origin = request.getOrigin().toString();
                        if (!mic || !sameSite(origin, currentUrl())) {
                            request.deny();
                            return;
                        }
                        if (checkSelfPermission(Manifest.permission.RECORD_AUDIO) == PackageManager.PERMISSION_GRANTED) {
                            request.grant(new String[] { PermissionRequest.RESOURCE_AUDIO_CAPTURE });
                        } else {
                            pendingMic = request;
                            requestPermissions(new String[] { Manifest.permission.RECORD_AUDIO }, REQ_MIC);
                        }
                    }
                });
            }
        });

        String url = prefs.getString("url", null);
        if (url == null) {
            askUrl(false);
        } else {
            web.loadUrl(url);
        }
    }

    private String currentUrl() {
        return prefs.getString("url", DEFAULT_URL);
    }

    private static boolean sameSite(String origin, String url) {
        android.net.Uri a = android.net.Uri.parse(origin);
        android.net.Uri b = android.net.Uri.parse(url);
        return (a.getHost() != null) && a.getHost().equalsIgnoreCase(b.getHost()) && "https".equals(a.getScheme());
    }

    @Override
    public void onRequestPermissionsResult(int requestCode, String[] permissions, int[] grantResults) {
        if ((requestCode == REQ_MIC) && (pendingMic != null)) {
            if ((grantResults.length > 0) && (grantResults[0] == PackageManager.PERMISSION_GRANTED)) {
                pendingMic.grant(new String[] { PermissionRequest.RESOURCE_AUDIO_CAPTURE });
            } else {
                pendingMic.deny();
            }
            pendingMic = null;
        }
    }

    /** The address of the Link page: asked on first start, after a failed load, or from the back-key menu. */
    private void askUrl(boolean failed) {
        if ((dialog != null) && dialog.isShowing()) {
            return;
        }
        final EditText in = new EditText(this);
        in.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_URI);
        in.setText(currentUrl());
        AlertDialog.Builder b = new AlertDialog.Builder(this)
                .setTitle("Link address")
                .setMessage(failed ? "Cannot open the page. Is START.cmd running on the PC? Check the address." : "Address of the TA8BMO Link page (https)")
                .setView(in)
                .setCancelable(false)
                .setPositiveButton("Open", (d, w) -> {
                    String u = in.getText().toString().trim();
                    if (!u.startsWith("https://")) {
                        u = "https://" + u.replaceFirst("^[a-zA-Z]+://", "");
                    }
                    prefs.edit().putString("url", u).apply();
                    web.loadUrl(u);
                });
        if (failed) {
            b.setNegativeButton("Try again", (d, w) -> web.loadUrl(currentUrl()));
        }
        dialog = b.show();
    }

    @Override
    public boolean dispatchKeyEvent(KeyEvent e) {
        if (e.getKeyCode() == KeyEvent.KEYCODE_VOLUME_DOWN) {
            if ((e.getAction() == KeyEvent.ACTION_DOWN) && (e.getRepeatCount() == 0)) {
                setPtt(true);
            } else if (e.getAction() == KeyEvent.ACTION_UP) {
                setPtt(false);
            }
            return true; // used up: the volume does not change
        }
        return super.dispatchKeyEvent(e);
    }

    private void setPtt(boolean down) {
        if (down == pttHeld) {
            return;
        }
        pttHeld = down;
        web.evaluateJavascript("window.linkHwPtt && window.linkHwPtt(" + down + ")", null);
        web.performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY);
    }

    @Override
    protected void onPause() {
        setPtt(false); // never leave the radio transmitting behind the user's back
        super.onPause();
    }

    @Override
    public void onBackPressed() {
        new AlertDialog.Builder(this)
                .setItems(new String[] { "Reload page", "Change address", "Exit" }, (d, which) -> {
                    if (which == 0) {
                        web.reload();
                    } else if (which == 1) {
                        askUrl(false);
                    } else {
                        finish();
                    }
                })
                .show();
    }

    @Override
    protected void onDestroy() {
        setPtt(false);
        web.destroy();
        super.onDestroy();
    }
}
