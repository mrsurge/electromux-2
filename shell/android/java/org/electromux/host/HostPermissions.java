// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
package org.electromux.host;

import android.app.NotificationChannel;
import android.app.NotificationChannelGroup;
import android.app.NotificationManager;
import android.content.Context;
import android.os.Build;
import android.content.pm.PackageInfo;
import android.content.pm.PackageManager;
import java.util.Arrays;
import java.util.HashSet;
import java.util.LinkedHashSet;
import java.util.Set;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

final class HostPermissions {
    private HostPermissions() {}

    static int batteryOptimizationExemption(Context context) {
        try {
            android.os.PowerManager power = context.getSystemService(android.os.PowerManager.class);
            return power.isIgnoringBatteryOptimizations(context.getPackageName()) ? 1 : 0;
        } catch (RuntimeException error) {
            org.chromium.base.Log.e("HostPermissions", "Battery optimization lookup failed", error);
            return -1;
        }
    }

    static String notificationDelivery(Context context, String channelId) {
        try {
            NotificationManager manager = context.getSystemService(NotificationManager.class);
            boolean applicable = Build.VERSION.SDK_INT >= 33;
            boolean granted = !applicable || context.checkSelfPermission(
                    android.Manifest.permission.POST_NOTIFICATIONS) == PackageManager.PERMISSION_GRANTED;
            boolean enabled = manager.areNotificationsEnabled();
            String channelState = "unchecked";
            if (!channelId.isEmpty()) {
                NotificationChannel channel = manager.getNotificationChannel(channelId);
                if (channel == null) {
                    channelState = "missing";
                } else {
                    NotificationChannelGroup group = channel.getGroup() == null ? null
                            : manager.getNotificationChannelGroup(channel.getGroup());
                    channelState = channel.getImportance() == NotificationManager.IMPORTANCE_NONE
                            || (group != null && group.isBlocked()) ? "blocked" : "enabled";
                }
            }
            JSONObject result = new JSONObject();
            result.put("permission", applicable ? (granted ? "granted" : "denied") : "not-required");
            result.put("appEnabled", enabled);
            result.put("channel", channelState);
            result.put("canPost", granted && enabled && !channelState.equals("missing")
                    && !channelState.equals("blocked"));
            return result.toString();
        } catch (RuntimeException | JSONException error) {
            org.chromium.base.Log.e("HostPermissions", "Notification settings lookup failed", error);
            return "";
        }
    }

    @SuppressWarnings("deprecation")
    static String check(Context context, String[] names) {
        PackageManager packages = context.getPackageManager();
        try {
            PackageInfo info = packages.getPackageInfo(context.getPackageName(), PackageManager.GET_PERMISSIONS);
            Set<String> declared = new HashSet<>();
            if (info.requestedPermissions != null) declared.addAll(Arrays.asList(info.requestedPermissions));
            JSONArray missing = new JSONArray();
            JSONArray permissions = new JSONArray();
            for (String name : new LinkedHashSet<>(Arrays.asList(names))) {
                String status;
                if (context.checkSelfPermission(name) == PackageManager.PERMISSION_GRANTED) {
                    status = "granted";
                } else {
                    try {
                        packages.getPermissionInfo(name, 0);
                        status = "denied";
                    } catch (PackageManager.NameNotFoundException invisibleOrUnknown) {
                        status = "unknown";
                    }
                    missing.put(name);
                }
                permissions.put(new JSONObject().put("name", name)
                        .put("declared", declared.contains(name)).put("status", status));
            }
            return new JSONObject().put("missing", missing).put("permissions", permissions).toString();
        } catch (PackageManager.NameNotFoundException | RuntimeException | JSONException failure) {
            org.chromium.base.Log.e("HostPermissions", "Unable to query package permissions", failure);
            return "";
        }
    }
}
