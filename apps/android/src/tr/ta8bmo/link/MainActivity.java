/*
 * Copyright (C) 2026 TA8BMO
 * Original author: TA8BMO - https://github.com/TA8BMO/OpenGD77-TA8BMO
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Additional terms under GPLv3 section 7 apply: see NOTICE. Do not remove this notice.
 */
/*
 * TA8BMO Link - Android app
 *
 * Shows the phone page of the TA8BMO computer application. The page travels inside the app (assets/index.html) and finds
 * the computer with the key from the code on its screen. The app adds what a browser does not have: the volume-down key as
 * PTT (held = transmit), the camera for the code, and listening with the screen off.
 * The older way, a page served by bridge.py (START.cmd) at an address of its own, still works.
 */
package tr.ta8bmo.link;

import android.Manifest;
import android.app.Activity;
import android.app.AlertDialog;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.PackageInstaller;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.text.InputType;
import android.view.HapticFeedbackConstants;
import android.view.KeyEvent;
import android.view.WindowManager;
import android.webkit.JavascriptInterface;
import android.webkit.PermissionRequest;
import android.webkit.WebChromeClient;
import android.webkit.WebResourceError;
import android.webkit.WebResourceRequest;
import android.webkit.WebResourceResponse;
import android.webkit.WebSettings;
import android.webkit.WebView;
import android.webkit.WebViewClient;
import android.widget.EditText;

import java.io.ByteArrayInputStream;
import java.io.IOException;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.HashMap;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

public class MainActivity extends Activity {
    /** Never leaves the phone: the name is set aside for pages inside apps, and every request to it is answered below. */
    private static final String HOST = "appassets.androidplatform.net";
    private static final String HOME = "https://" + HOST + "/";
    private static final Pattern CODE = Pattern.compile("ta8bmo://bagla/([a-z0-9-]+\\.trycloudflare\\.com)/([A-Za-z0-9_-]{22})");
    private static final int REQ_MEDIA = 1, REQ_NOTE = 2;

    static MainActivity current;

    private WebView web;
    private SharedPreferences prefs;
    private boolean pttHeld = false;
    private volatile boolean volumePtt, listenOn;
    private boolean looked = false;
    private PermissionRequest pending = null;
    private AlertDialog dialog = null;

    static String say(String tr, String en) {
        return "tr".equals(Locale.getDefault().getLanguage()) ? tr : en;
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        current = this;
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        getWindow().setStatusBarColor(0xFF0C1311);
        getWindow().setNavigationBarColor(0xFF0C1311);
        prefs = getSharedPreferences("link", MODE_PRIVATE);
        volumePtt = prefs.getBoolean("sesPtt", true);
        listenOn = prefs.getBoolean("arka", false);

        web = new WebView(this);
        web.setBackgroundColor(0xFF0C1311);
        setContentView(web);
        WebSettings s = web.getSettings();
        s.setJavaScriptEnabled(true);
        s.setDomStorageEnabled(true);
        s.setMediaPlaybackRequiresUserGesture(false);
        s.setAllowFileAccess(false);
        s.setAllowContentAccess(false);
        s.setTextZoom(100); // the page is laid out to fit one screen
        web.setWebViewClient(new Pages());
        web.setWebChromeClient(new Asks());

        if (!openCode(getIntent())) {
            open();
        }
    }

    /** For the app's own page only. Any thread. */
    void js(String s) {
        runOnUiThread(() -> {
            if (!old() && !isDestroyed()) {
                web.evaluateJavascript(s, null);
            }
        });
    }

    /** Android's answer to an update: it wants to ask the user, or says how it went. */
    private boolean installAnswer(Intent i) {
        if ((i == null) || !Updater.DONE.equals(i.getAction())) {
            return false;
        }
        int s = i.getIntExtra(PackageInstaller.EXTRA_STATUS, PackageInstaller.STATUS_FAILURE);
        // this activity can be started by others: only the system's own installer is ever opened from here
        Intent ask = i.getParcelableExtra(Intent.EXTRA_INTENT);
        if ((s == PackageInstaller.STATUS_PENDING_USER_ACTION) && (ask != null)) {
            android.content.ComponentName c = ask.resolveActivity(getPackageManager());
            try {
                if ((c != null) && (ask.getIntExtra(PackageInstaller.EXTRA_SESSION_ID, -1) == Updater.session) && String.valueOf(ask.getAction()).startsWith("android.content.pm.action.CONFIRM_")
                        && ((getPackageManager().getApplicationInfo(c.getPackageName(), 0).flags & android.content.pm.ApplicationInfo.FLAG_SYSTEM) != 0)
                        && (ask.getFlags() & (Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_GRANT_WRITE_URI_PERMISSION)) == 0) {
                    startActivity(new Intent(ask.getAction()).setPackage(c.getPackageName()).putExtra(PackageInstaller.EXTRA_SESSION_ID, ask.getIntExtra(PackageInstaller.EXTRA_SESSION_ID, -1)));
                }
            } catch (PackageManager.NameNotFoundException | RuntimeException e) {
                js("window.apkHal && window.apkHal('olmadi')");
            }
        } else if ((s != PackageInstaller.STATUS_SUCCESS) && (s != PackageInstaller.STATUS_FAILURE_ABORTED)) {
            js("window.apkHal && window.apkHal('olmadi')");
        }
        return true;
    }

    @Override
    protected void onNewIntent(Intent i) {
        super.onNewIntent(i);
        if (!installAnswer(i)) {
            openCode(i);
        }
    }

    private boolean old() {
        return prefs.getBoolean("eski", false);
    }

    private String oldUrl() {
        return prefs.getString("url", "https://");
    }

    private void setOld(boolean v) {
        // the page's functions of the app belong to the app's own page only
        prefs.edit().putBoolean("eski", v).apply();
    }

    private void open() {
        dinle(false);
        if (old()) {
            web.removeJavascriptInterface("TA8BMOApp");
            web.loadUrl(oldUrl());
        } else {
            web.addJavascriptInterface(new Bridge(), "TA8BMOApp");
            web.loadUrl(HOME);
        }
    }

    /** "Open in the app" from the browser. The page asks before it connects to a new computer. */
    private boolean openCode(Intent i) {
        Matcher m = CODE.matcher((i == null) || (i.getDataString() == null) ? "" : i.getDataString());
        if (!m.matches()) {
            return false;
        }
        i.setData(null);
        setOld(false);
        dinle(false);
        web.addJavascriptInterface(new Bridge(), "TA8BMOApp");
        web.loadUrl("about:blank"); // a change of the part after # alone would not load anything
        web.loadUrl(HOME + "?" + System.currentTimeMillis() + "#k=" + m.group(2) + "&h=" + m.group(1));
        return true;
    }

    /** What the app's own page may ask for. Called on another thread. */
    private class Bridge {
        @JavascriptInterface
        public String bilgi() {
            return "{\"sesPtt\":" + volumePtt + ",\"arka\":" + listenOn + ",\"kod\":" + Updater.code(MainActivity.this) + "}";
        }

        /** The project's page or its coffee page, in the user's browser; nothing else. */
        @JavascriptInterface
        public void git(String u) {
            if ("https://buymeacoffee.com/ta8bmo".equals(u) || "https://github.com/TA8BMO/OpenGD77-TA8BMO".equals(u)) {
                runOnUiThread(() -> {
                    try {
                        startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(u)));
                    } catch (RuntimeException e) {
                        // no browser
                    }
                });
            }
        }

        @JavascriptInterface
        public void guncelle(String u, int kod) {
            if ((u != null) && (kod > Updater.code(MainActivity.this))) {
                runOnUiThread(() -> Updater.install(MainActivity.this, u));
            }
        }

        @JavascriptInterface
        public void ayar(String k, boolean v) {
            if ("sesPtt".equals(k)) {
                volumePtt = v;
            } else if ("arka".equals(k)) {
                listenOn = v;
                if (v && (Build.VERSION.SDK_INT >= 33) && (checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS) != PackageManager.PERMISSION_GRANTED)) {
                    runOnUiThread(() -> requestPermissions(new String[] { Manifest.permission.POST_NOTIFICATIONS }, REQ_NOTE));
                }
            } else {
                return;
            }
            prefs.edit().putBoolean(k, v).apply();
        }

        @JavascriptInterface
        public void dinle(boolean on) {
            runOnUiThread(() -> MainActivity.this.dinle(on));
        }

        @JavascriptInterface
        public void eski() {
            runOnUiThread(() -> askUrl(false));
        }
    }

    /** The page wants to be (or no longer to be) connected. */
    private void dinle(boolean on) {
        Intent i = new Intent(this, ListenService.class);
        try {
            if (on && listenOn) {
                startService(i); // not startForegroundService: stopped again at once, that would end the app
            } else {
                stopService(i);
            }
        } catch (RuntimeException e) {
            // not allowed at this moment (the app is behind others): it goes on as long as Android lets it
        }
    }

    private class Pages extends WebViewClient {
        @Override
        public WebResourceResponse shouldInterceptRequest(WebView v, WebResourceRequest r) {
            Uri u = r.getUrl();
            if (!HOST.equals(u.getHost())) {
                return null;
            }
            String p = u.getPath();
            Map<String, String> h = new HashMap<>();
            h.put("Cache-Control", "no-store");
            try {
                if ("/".equals(p)) {
                    h.put("Content-Security-Policy", "default-src 'self'; script-src 'self' 'unsafe-inline' blob:; worker-src blob:; style-src 'unsafe-inline'; img-src data: blob:; connect-src wss: https://ntfy.sh; frame-src 'none'; base-uri 'none'");
                    return new WebResourceResponse("text/html", "utf-8", 200, "OK", h, getAssets().open("index.html"));
                }
                if ("/qroku.js".equals(p) || "/ses.js".equals(p)) {
                    return new WebResourceResponse("text/javascript", "utf-8", 200, "OK", h, getAssets().open(p.substring(1)));
                }
            } catch (IOException e) {
                // as below
            }
            return new WebResourceResponse("text/plain", "utf-8", 404, "Not Found", h, new ByteArrayInputStream(new byte[0]));
        }

        @Override
        public void onPageFinished(WebView v, String url) {
            if (!old() && !looked) {
                looked = true;
                Updater.look(MainActivity.this);
            }
        }

        @Override
        public boolean shouldOverrideUrlLoading(WebView v, WebResourceRequest r) {
            String host = r.getUrl().getHost();
            return !(old() ? sameSite(r.getUrl().toString(), oldUrl()) : HOST.equals(host)); // nothing else opens inside the app
        }

        @Override
        public void onReceivedError(WebView v, WebResourceRequest r, WebResourceError e) {
            if (r.isForMainFrame() && old()) {
                askUrl(true);
            }
        }
    }

    private class Asks extends WebChromeClient {
        @Override
        public void onPermissionRequest(final PermissionRequest request) {
            runOnUiThread(() -> {
                List<String> want = Arrays.asList(request.getResources());
                String origin = request.getOrigin().toString();
                boolean mic = want.contains(PermissionRequest.RESOURCE_AUDIO_CAPTURE), cam = want.contains(PermissionRequest.RESOURCE_VIDEO_CAPTURE);
                boolean own = !old() && sameSite(origin, HOME), oldOne = old() && sameSite(origin, oldUrl());
                if ((mic == cam) || !(own || (oldOne && mic))) { // one at a time; the camera for the app's own page only
                    request.deny();
                    return;
                }
                String p = cam ? Manifest.permission.CAMERA : Manifest.permission.RECORD_AUDIO;
                if (checkSelfPermission(p) == PackageManager.PERMISSION_GRANTED) {
                    grant(request);
                } else {
                    if (pending != null) {
                        pending.deny();
                    }
                    pending = request;
                    requestPermissions(new String[] { p }, REQ_MEDIA);
                }
            });
        }
    }

    private static void grant(PermissionRequest r) {
        r.grant(new String[] { Arrays.asList(r.getResources()).contains(PermissionRequest.RESOURCE_VIDEO_CAPTURE) ? PermissionRequest.RESOURCE_VIDEO_CAPTURE : PermissionRequest.RESOURCE_AUDIO_CAPTURE });
    }

    @Override
    public void onRequestPermissionsResult(int code, String[] permissions, int[] results) {
        if ((code == REQ_MEDIA) && (pending != null)) {
            if ((results.length > 0) && (results[0] == PackageManager.PERMISSION_GRANTED)) {
                grant(pending);
            } else {
                pending.deny();
            }
            pending = null;
        }
    }

    private static boolean sameSite(String a, String b) {
        Uri x = Uri.parse(a), y = Uri.parse(b);
        return (x.getHost() != null) && x.getHost().equalsIgnoreCase(y.getHost()) && "https".equals(x.getScheme());
    }

    /** The address of a page served by START.cmd. */
    private void askUrl(boolean failed) {
        if (((dialog != null) && dialog.isShowing()) || isFinishing()) {
            return;
        }
        final EditText in = new EditText(this);
        in.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_URI);
        in.setText(oldUrl());
        AlertDialog.Builder b = new AlertDialog.Builder(this)
                .setTitle(say("Eski adres (START.cmd)", "Old address (START.cmd)"))
                .setMessage(failed ? say("Sayfa açılamadı. Bilgisayarda START.cmd çalışıyor mu? Adresi denetle.", "Cannot open the page. Is START.cmd running on the PC? Check the address.")
                        : say("Bilgisayardaki köprünün https adresi", "The https address of the bridge on the computer"))
                .setView(in)
                .setPositiveButton(say("Aç", "Open"), (d, w) -> {
                    String u = in.getText().toString().trim();
                    if (!u.startsWith("https://")) {
                        u = "https://" + u.replaceFirst("^[a-zA-Z]+://", "");
                    }
                    if (Uri.parse(u).getHost() == null || Uri.parse(u).getHost().isEmpty()) {
                        return;
                    }
                    prefs.edit().putString("url", u).putBoolean("eski", true).apply();
                    open();
                })
                .setNegativeButton(failed ? say("Yeniden dene", "Try again") : say("Vazgeç", "Cancel"), (d, w) -> {
                    if (failed) {
                        open();
                    }
                });
        if (failed) {
            b.setCancelable(false).setNeutralButton(say("Yeni bağlantı", "New connection"), (d, w) -> {
                setOld(false);
                open();
            });
        }
        dialog = b.show();
    }

    @Override
    public boolean dispatchKeyEvent(KeyEvent e) {
        if ((e.getKeyCode() == KeyEvent.KEYCODE_VOLUME_DOWN) && (volumePtt || pttHeld)) {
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
    public void onWindowFocusChanged(boolean has) {
        super.onWindowFocusChanged(has);
        if (!has) {
            setPtt(false); // the key's release would go to whatever is in front now
        }
    }

    @Override
    protected void onPause() {
        setPtt(false); // never leave the radio transmitting behind the user's back
        super.onPause();
    }

    @Override
    public void onBackPressed() {
        web.evaluateJavascript("window.linkGeri ? window.linkGeri() : false", v -> {
            if (!"true".equals(v) && !isFinishing()) {
                menu();
            }
        });
    }

    private void menu() {
        final boolean old = old();
        List<String> t = new ArrayList<>();
        Collections.addAll(t, say("Yeniden yükle", "Reload"), old ? say("Yeni bağlantı (kod ile)", "New connection (with the code)") : say("Eski adresle bağlan (START.cmd)", "Use the old address (START.cmd)"));
        if (old) {
            t.add(say("Adresi değiştir", "Change the address"));
        }
        t.add(say("Çık", "Exit"));
        new AlertDialog.Builder(this).setItems(t.toArray(new String[0]), (d, which) -> {
            if (which == 0) {
                open();
            } else if (which == t.size() - 1) {
                finishAndRemoveTask();
            } else if (old && (which == 1)) {
                setOld(false);
                open();
            } else {
                askUrl(false);
            }
        }).show();
    }

    @Override
    protected void onDestroy() {
        setPtt(false);
        dinle(false);
        if (current == this) {
            current = null;
        }
        web.destroy();
        super.onDestroy();
    }
}
