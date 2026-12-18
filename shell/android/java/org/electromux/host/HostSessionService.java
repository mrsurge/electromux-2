// Copyright (c) 2026 Electromux contributors. MIT license.
package org.electromux.host;

import android.app.Notification;
import android.app.PendingIntent;
import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.content.pm.ServiceInfo;
import android.net.Uri;
import android.os.Build;
import android.os.IBinder;
import android.os.PowerManager;
import org.chromium.base.ContextUtils;

/** A single user-started local runtime session. State belongs to the browser process. */
public final class HostSessionService extends Service {
    private static final int NOTICE = 0x454d58;
    static final String STOP = "org.electromux.session.STOP";
    private static String pending;
    private static HostSessionService active;
    private String token;
    private PowerManager.WakeLock lock;

    static String request(String id, String title, boolean awake) {
        if (pending != null || active != null) return "An Android session is already starting or running";
        Context context = ContextUtils.getApplicationContext();
        try {
            HostNotifications.deliveryManager(context);
            pending = id;
            context.startForegroundService(new Intent(context, HostSessionService.class)
                    .putExtra("id", id).putExtra("title", title).putExtra("awake", awake));
            return "";
        } catch (RuntimeException error) {
            pending = null;
            return "Unable to start Android session: " + error;
        }
    }

    @Override public int onStartCommand(Intent intent, int flags, int startId) {
        String id = intent == null ? null : intent.getStringExtra("id");
        if (id == null || !id.equals(pending)) {
            if (active == null) stopSelfResult(startId);
            return START_NOT_STICKY;
        }
        pending = null;
        String error = "";
        try {
            Intent stop = new Intent(this, HostNotifications.class).setAction(STOP)
                    .setData(Uri.fromParts("electromux-session", id, null));
            PendingIntent action = PendingIntent.getBroadcast(this, 0, stop, PendingIntent.FLAG_IMMUTABLE);
            Notification notice = new Notification.Builder(this, HostNotifications.CHANNEL)
                    .setSmallIcon(R.drawable.electromux_notification_small_icon)
                    .setContentTitle(intent.getStringExtra("title"))
                    .setContentText("Background session active").setOngoing(true)
                    .addAction(new Notification.Action.Builder(null, "Stop", action).build())
                    .setDeleteIntent(action).build();
            if (Build.VERSION.SDK_INT >= 34)
                startForeground(NOTICE, notice, ServiceInfo.FOREGROUND_SERVICE_TYPE_SPECIAL_USE);
            else startForeground(NOTICE, notice);
            HostNotifications.deliveryManager(this);
            token = id;
            active = this;
            setAwake(intent.getBooleanExtra("awake", false));
        } catch (RuntimeException failed) {
            error = "Unable to activate Android session: " + failed;
            release();
            stopForeground(STOP_FOREGROUND_REMOVE);
            stopSelfResult(startId);
        }
        WindowSurfaceManagerJni.get().sessionReady(id, error);
        return START_NOT_STICKY;
    }

    @android.annotation.SuppressLint("WakelockTimeout")
    private void setAwake(boolean awake) {
        if (awake && lock == null) {
            PowerManager.WakeLock next = getSystemService(PowerManager.class)
                    .newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "Electromux:UserSession");
            next.setReferenceCounted(false);
            next.acquire();
            lock = next;
        } else if (!awake && lock != null) {
            lock.release();
            lock = null;
        }
    }
    static boolean changeAwake(String id, boolean awake) {
        if (active == null || !id.equals(active.token)) return false;
        active.setAwake(awake);
        return true;
    }
    private void release() {
        setAwake(false);
        if (active == this) active = null;
        token = null;
    }
    static boolean end(String id, boolean fromNotification) {
        HostSessionService service = active;
        if (service == null || !id.equals(service.token)) return false;
        service.release();
        service.stopForeground(STOP_FOREGROUND_REMOVE);
        service.stopSelf();
        if (fromNotification) WindowSurfaceManagerJni.get().workInterrupted(id, "stop");
        return true;
    }
    static void shutdown() {
        if (active != null) end(active.token, false);
    }
    @Override public void onDestroy() {
        String id = token;
        release();
        super.onDestroy();
        if (id != null) WindowSurfaceManagerJni.get().workInterrupted(id, "service-ended");
    }
    @Override public IBinder onBind(Intent intent) { return null; }
}
