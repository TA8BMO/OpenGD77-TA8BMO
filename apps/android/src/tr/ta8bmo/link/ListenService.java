/*
 * Copyright (C) 2026 TA8BMO
 * Original author: TA8BMO - https://github.com/TA8BMO/OpenGD77-TA8BMO
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Additional terms under GPLv3 section 7 apply: see NOTICE. Do not remove this notice.
 */
package tr.ta8bmo.link;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.content.pm.ServiceInfo;
import android.net.wifi.WifiManager;
import android.os.Build;
import android.os.IBinder;
import android.os.PowerManager;

/** Keeps the page alive while the screen is off, so that the radio is heard on. It does nothing itself, and never transmits. */
public class ListenService extends Service {
    static final String STOP = "tr.ta8bmo.link.STOP";
    private PowerManager.WakeLock cpu;
    private WifiManager.WifiLock wifi;

    @Override
    public IBinder onBind(Intent i) {
        return null;
    }

    @Override
    public int onStartCommand(Intent i, int flags, int id) {
        if ((i == null) || STOP.equals(i.getAction())) {
            MainActivity a = MainActivity.current;
            stopSelf();
            if ((i != null) && (a != null)) {
                a.finishAndRemoveTask();
            }
            return START_NOT_STICKY;
        }
        Notification.Builder b;
        if (Build.VERSION.SDK_INT >= 26) {
            NotificationChannel c = new NotificationChannel("dinle", MainActivity.say("Dinleme", "Listening"), NotificationManager.IMPORTANCE_LOW);
            c.setShowBadge(false);
            getSystemService(NotificationManager.class).createNotificationChannel(c);
            b = new Notification.Builder(this, "dinle");
        } else {
            b = new Notification.Builder(this);
        }
        PendingIntent open = PendingIntent.getActivity(this, 0, new Intent(this, MainActivity.class), PendingIntent.FLAG_IMMUTABLE);
        PendingIntent stop = PendingIntent.getService(this, 1, new Intent(this, ListenService.class).setAction(STOP), PendingIntent.FLAG_IMMUTABLE);
        Notification n = b.setSmallIcon(R.drawable.ic_status)
                .setContentTitle("TA8BMO Link")
                .setContentText(MainActivity.say("Telsiz dinleniyor", "Listening to the radio"))
                .setContentIntent(open)
                .setOngoing(true)
                .addAction(new Notification.Action.Builder(null, MainActivity.say("Kapat", "Stop"), stop).build())
                .build();
        if (Build.VERSION.SDK_INT >= 29) {
            startForeground(1, n, ServiceInfo.FOREGROUND_SERVICE_TYPE_MEDIA_PLAYBACK);
        } else {
            startForeground(1, n);
        }
        if (cpu == null) {
            cpu = ((PowerManager) getSystemService(Context.POWER_SERVICE)).newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "ta8bmo:link");
            cpu.acquire();
            wifi = ((WifiManager) getApplicationContext().getSystemService(Context.WIFI_SERVICE)).createWifiLock(WifiManager.WIFI_MODE_FULL_HIGH_PERF, "ta8bmo:link");
            wifi.acquire();
        }
        return START_NOT_STICKY;
    }

    @Override
    public void onTaskRemoved(Intent i) {
        stopSelf();
    }

    @Override
    public void onDestroy() {
        if (cpu != null) {
            cpu.release();
            wifi.release();
            cpu = null;
        }
        super.onDestroy();
    }
}
