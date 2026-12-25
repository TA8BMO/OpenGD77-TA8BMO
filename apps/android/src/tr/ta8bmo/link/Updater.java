/*
 * Copyright (C) 2026 TA8BMO
 * Original author: TA8BMO - https://github.com/TA8BMO/OpenGD77-TA8BMO
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Additional terms under GPLv3 section 7 apply: see NOTICE. Do not remove this notice.
 */
package tr.ta8bmo.link;

import android.app.Activity;
import android.app.PendingIntent;
import android.content.Intent;
import android.content.pm.PackageInfo;
import android.content.pm.PackageInstaller;
import android.content.pm.PackageManager;
import android.content.pm.Signature;
import android.net.Uri;
import android.os.Build;
import android.provider.Settings;

import org.json.JSONObject;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.util.Arrays;

/**
 * A newer version of this app, from the computer the phone is connected to or from GitHub. Wherever it comes from, it is only
 * offered to Android when it is this app, newer, and signed with the very key this one is signed with; Android checks that again,
 * and the user has the last word.
 */
final class Updater {
    static final String DONE = "tr.ta8bmo.link.INSTALL";
    private static final String LIST = "https://ta8bmo.github.io/OpenGD77-TA8BMO/uygulama.json";
    private static final int MOST = 40 << 20;
    private static volatile boolean busy = false;
    /** The one asked for from here: an answer to any other is somebody else's. */
    static volatile int session = -2;

    private Updater() {
    }

    static int code(Activity a) {
        try {
            PackageInfo i = a.getPackageManager().getPackageInfo(a.getPackageName(), 0);
            return (Build.VERSION.SDK_INT >= 28) ? (int) i.getLongVersionCode() : i.versionCode;
        } catch (PackageManager.NameNotFoundException e) {
            return 0;
        }
    }

    /** Only these: the project's own releases, and the tunnel of the user's computer. */
    static boolean known(String u) {
        return u.matches("https://github\\.com/TA8BMO/OpenGD77-TA8BMO/releases/download/[A-Za-z0-9._-]+/[A-Za-z0-9._-]+\\.apk")
                || u.matches("https://[a-z0-9-]+\\.trycloudflare\\.com/ta8bmo\\.apk");
    }

    /** Is there one on GitHub? Tells the page. */
    static void look(MainActivity a) {
        new Thread(() -> {
            try {
                String raw = new String(fetch(LIST, 65536, null), "UTF-8");
                JSONObject o = new JSONObject(new JSONObject(raw).getString("veri")).getJSONObject("apk");
                String url = o.getString("url");
                if ((o.getInt("kod") > code(a)) && known(url)) {
                    a.js("window.apkVar && window.apkVar(" + o.getInt("kod") + "," + JSONObject.quote(o.getString("surum")) + "," + JSONObject.quote(url) + ")");
                }
            } catch (Exception e) {
                // no list, or no internet: nothing new
            }
        }).start();
    }

    static void install(MainActivity a, String url) {
        if (busy || !known(url)) {
            return;
        }
        if ((Build.VERSION.SDK_INT >= 26) && !a.getPackageManager().canRequestPackageInstalls()) {
            try {
                a.startActivity(new Intent(Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES, Uri.parse("package:" + a.getPackageName()))); // then once more
            } catch (RuntimeException e) {
                a.js("window.apkHal && window.apkHal('olmadi')");
            }
            return;
        }
        busy = true;
        a.js("window.apkHal && window.apkHal('iniyor')");
        new Thread(() -> {
            File f = new File(a.getCacheDir(), "yeni.apk");
            boolean ok = false;
            try {
                fetch(url, MOST, f);
                if (ours(a, f)) {
                    give(a, f);
                    ok = true;
                }
            } catch (Exception e) {
                // said below
            }
            f.delete();
            busy = false;
            a.js("window.apkHal && window.apkHal('" + (ok ? "" : "olmadi") + "')");
        }).start();
    }

    private static byte[] fetch(String url, int most, File to) throws IOException {
        HttpURLConnection c = null;
        for (int hop = 0; ; hop++) {
            URL u = new URL(url);
            if (!"https".equals(u.getProtocol()) || (hop > 4)) {
                throw new IOException("address");
            }
            c = (HttpURLConnection) u.openConnection();
            c.setConnectTimeout(15000);
            c.setReadTimeout(30000);
            c.setInstanceFollowRedirects(false);
            int s = c.getResponseCode();
            if ((s == 301) || (s == 302) || (s == 303) || (s == 307) || (s == 308)) {
                url = new URL(u, c.getHeaderField("Location")).toString();
                c.disconnect();
                continue;
            }
            if (s != 200) {
                throw new IOException("HTTP " + s);
            }
            break;
        }
        try (InputStream in = c.getInputStream(); OutputStream out = (to == null) ? new ByteArrayOutputStream() : new FileOutputStream(to)) {
            byte[] b = new byte[32768];
            int n, all = 0;
            while ((n = in.read(b)) > 0) {
                all += n;
                if (all > most) {
                    throw new IOException("too long");
                }
                out.write(b, 0, n);
            }
            return (to == null) ? ((ByteArrayOutputStream) out).toByteArray() : null;
        } finally {
            c.disconnect();
        }
    }

    @SuppressWarnings("deprecation")
    private static Signature[] signers(PackageInfo i) {
        if ((Build.VERSION.SDK_INT >= 28) && (i.signingInfo != null)) {
            return i.signingInfo.getApkContentsSigners();
        }
        return i.signatures;
    }

    @SuppressWarnings("deprecation")
    private static boolean ours(MainActivity a, File f) throws PackageManager.NameNotFoundException {
        PackageManager pm = a.getPackageManager();
        int flags = (Build.VERSION.SDK_INT >= 28) ? PackageManager.GET_SIGNING_CERTIFICATES : PackageManager.GET_SIGNATURES;
        PackageInfo n = pm.getPackageArchiveInfo(f.getPath(), flags), me = pm.getPackageInfo(a.getPackageName(), flags);
        if ((n == null) || !a.getPackageName().equals(n.packageName) || (((Build.VERSION.SDK_INT >= 28) ? (int) n.getLongVersionCode() : n.versionCode) <= code(a))) {
            return false;
        }
        Signature[] x = signers(n), y = signers(me);
        return (x != null) && (y != null) && (x.length > 0) && Arrays.equals(x, y);
    }

    private static void give(MainActivity a, File f) throws IOException {
        PackageInstaller pi = a.getPackageManager().getPackageInstaller();
        PackageInstaller.SessionParams p = new PackageInstaller.SessionParams(PackageInstaller.SessionParams.MODE_FULL_INSTALL);
        p.setAppPackageName(a.getPackageName());
        int id = session = pi.createSession(p);
        try (PackageInstaller.Session s = pi.openSession(id)) {
            try (InputStream in = new FileInputStream(f); OutputStream out = s.openWrite("a", 0, f.length())) {
                byte[] b = new byte[65536];
                int n;
                while ((n = in.read(b)) > 0) {
                    out.write(b, 0, n);
                }
                s.fsync(out);
            }
            // Android answers with the question to be shown; the intent names this app's own activity, so nobody else gets it
            Intent i = new Intent(a, MainActivity.class).setAction(DONE);
            s.commit(PendingIntent.getActivity(a, 7, i, PendingIntent.FLAG_UPDATE_CURRENT | ((Build.VERSION.SDK_INT >= 31) ? PendingIntent.FLAG_MUTABLE : 0)).getIntentSender());
        } catch (IOException | RuntimeException e) {
            pi.abandonSession(id);
            throw e;
        }
    }
}
