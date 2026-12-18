// Copyright (c) 2026 Electromux contributors. MIT license.
package org.electromux.host;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.graphics.BitmapFactory;
import android.net.Uri;
import android.os.Handler;
import android.os.Looper;
import android.os.PowerManager;
import java.util.HashMap;
import java.util.HashSet;
import org.chromium.base.ContextUtils;

/** Electron main-process notifications. All entry points run on the main thread. */
public final class HostNotifications extends BroadcastReceiver {
    static final String CHANNEL = "electromux.default";
    private static final String CLICK = "org.electromux.notification.CLICK";
    private static final String DISMISS = "org.electromux.notification.DISMISS";
    private static final HashSet<String> sLive = new HashSet<>();

    private static final String STOP = "org.electromux.notification.STOP";
    private static final Handler sHandler = new Handler(Looper.getMainLooper());
    private static final HashMap<String, Job> sJobs = new HashMap<>();
    private static final class Job {
        final PowerManager.WakeLock lock;
        final Runnable timeout;
        final long deadline;
        Job(PowerManager.WakeLock lock, Runnable timeout, long deadline) {
            this.lock = lock;
            this.timeout = timeout;
            this.deadline = deadline;
        }
    }

    static NotificationManager deliveryManager(Context context) {
        NotificationManager manager = context.getSystemService(NotificationManager.class);
        manager.createNotificationChannel(new NotificationChannel(CHANNEL,
                "Application notifications", NotificationManager.IMPORTANCE_DEFAULT));
        NotificationChannel channel = manager.getNotificationChannel(CHANNEL);
        if (!manager.areNotificationsEnabled() || channel == null
                || channel.getImportance() == NotificationManager.IMPORTANCE_NONE)
            throw new IllegalStateException("Android notifications are disabled for this app or channel");
        return manager;
    }

    static String startWork(String token, String title, String body, int timeoutMs) {
        Context context = ContextUtils.getApplicationContext();
        try {
            NotificationManager manager = deliveryManager(context);
            PendingIntent stop = interaction(context, token, STOP);
            Notification notification = new Notification.Builder(context, CHANNEL)
                    .setSmallIcon(R.drawable.electromux_notification_small_icon)
                    .setContentTitle(title).setContentText(body).setOngoing(true)
                    .setTimeoutAfter((long) timeoutMs + 1000).setDeleteIntent(stop)
                    .addAction(new Notification.Action.Builder(null, "Stop", stop).build()).build();
            PowerManager.WakeLock lock = context.getSystemService(PowerManager.class)
                    .newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "Electromux:OngoingWork");
            lock.setReferenceCounted(false);
            Runnable timeout = () -> interruptWork(token, "timeout");
            manager.notify(token, 1, notification);
            try {
                lock.acquire(timeoutMs);
                sJobs.put(token, new Job(lock, timeout, android.os.SystemClock.elapsedRealtime() + timeoutMs));
                sHandler.postDelayed(timeout, timeoutMs);
            } catch (RuntimeException failed) {
                manager.cancel(token, 1);
                throw failed;
            }
            return "";
        } catch (RuntimeException failed) {
            return "Unable to start Android ongoing work: " + failed;
        }
    }

    static boolean finishWork(String token) {
        Job job = sJobs.remove(token);
        if (job == null) return false;
        sHandler.removeCallbacks(job.timeout);
        if (job.lock.isHeld()) job.lock.release();
        ContextUtils.getApplicationContext().getSystemService(NotificationManager.class).cancel(token, 1);
        return true;
    }

    static void finishAllWork() {
        for (String token : new HashSet<>(sJobs.keySet())) finishWork(token);
    }

    private static void interruptWork(String token, String reason) {
        Job job = sJobs.get(token);
        if (job == null) return;
        boolean expired = android.os.SystemClock.elapsedRealtime() >= job.deadline;
        if (finishWork(token))
            WindowSurfaceManagerJni.get().workInterrupted(token, expired ? "timeout" : reason);
    }

    private static PendingIntent interaction(Context context, String token, String action) {
        Intent intent = new Intent(context, HostNotifications.class).setAction(action)
                .setData(Uri.fromParts("electromux-notification", token, null));
        return PendingIntent.getBroadcast(context, 0, intent, PendingIntent.FLAG_IMMUTABLE);
    }

    static void download(String guid, String name, long bytes, int percent, int state) {
        Context context = ContextUtils.getApplicationContext();
        String tag = "download:" + guid;
        String channel = "electromux.downloads";
        try {
            NotificationManager manager = context.getSystemService(NotificationManager.class);
            if (state == 3) {
                manager.cancel(tag, 1);
                return;
            }
            if (!manager.areNotificationsEnabled()) return;
            if (manager.getNotificationChannel(channel) == null)
                manager.createNotificationChannel(new NotificationChannel(
                        channel, "Downloads", NotificationManager.IMPORTANCE_LOW));
            boolean active = state == 0 || state == 4;
            String size = android.text.format.Formatter.formatFileSize(context, Math.max(0L, bytes));
            String status = state == 1 ? "Download complete" : state == 2 ? "Download interrupted"
                    : state == 4 ? "Paused" : "Downloading";
            Notification.Builder builder = new Notification.Builder(context, channel)
                    .setSmallIcon(active ? android.R.drawable.stat_sys_download
                                         : android.R.drawable.stat_sys_download_done)
                    .setOnlyAlertOnce(true).setOngoing(active).setAutoCancel(!active)
                    .setCategory(Notification.CATEGORY_PROGRESS)
                    .setContentTitle(name.isEmpty() ? "Download" : name)
                    .setContentText(status + " · " + size
                            + (active && percent >= 0 ? " · " + percent + "%" : ""));
            if (active) builder.setProgress(100, Math.max(0, percent), percent < 0);
            manager.notify(tag, 1, builder.build());
        } catch (RuntimeException error) {
            // Notification permission and channel state never govern file delivery.
            org.chromium.base.Log.w("Electromux", "Download notification unavailable", error);
        }
    }

    static String post(String token, String title, String body, boolean silent, byte[] icon) {
        Context context = ContextUtils.getApplicationContext();
        try {
            NotificationManager manager = deliveryManager(context);
            Notification.Builder builder = new Notification.Builder(context, CHANNEL)
                    .setSmallIcon(R.drawable.electromux_notification_small_icon)
                    .setContentTitle(title).setContentText(body).setAutoCancel(true)
                    .setContentIntent(interaction(context, token, CLICK))
                    .setDeleteIntent(interaction(context, token, DISMISS));
            if (silent) {
                builder.setGroup("electromux.silent").setGroupAlertBehavior(Notification.GROUP_ALERT_SUMMARY);
            }
            if (icon.length > 0)
                builder.setLargeIcon(BitmapFactory.decodeByteArray(icon, 0, icon.length));
            manager.notify(token, 1, builder.build());
            sLive.add(token);
            return "";
        } catch (RuntimeException error) {
            return "Android notification failed: " + error.getMessage();
        }
    }

    static void cancel(String token) {
        if (sLive.remove(token))
            ContextUtils.getApplicationContext().getSystemService(NotificationManager.class).cancel(token, 1);
    }

    @Override public void onReceive(Context context, Intent intent) {
        if (HostSessionService.STOP.equals(intent.getAction()) && intent.getData() != null) {
            HostSessionService.end(intent.getData().getSchemeSpecificPart(), true);
            return;
        }
        if (STOP.equals(intent.getAction()) && intent.getData() != null) {
            interruptWork(intent.getData().getSchemeSpecificPart(), "stop");
            return;
        }
        boolean clicked = CLICK.equals(intent.getAction());
        if ((!clicked && !DISMISS.equals(intent.getAction())) || intent.getData() == null) return;
        String token = intent.getData().getSchemeSpecificPart();
        if (sLive.remove(token))
            WindowSurfaceManagerJni.get().notificationInteraction(token, clicked);
    }
}
