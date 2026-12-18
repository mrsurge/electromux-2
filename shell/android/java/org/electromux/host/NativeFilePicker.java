// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
package org.electromux.host;

import android.app.Activity;
import android.content.Context;
import android.content.Intent;
import android.database.Cursor;
import android.net.Uri;
import android.provider.OpenableColumns;
import java.io.File;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.lang.ref.WeakReference;
import java.nio.file.Files;
import java.util.UUID;
import java.util.concurrent.Executors;
import org.chromium.base.ThreadUtils;
import org.json.JSONException;
import org.json.JSONObject;

/** Demo ACTION_OPEN_DOCUMENT bridge. A content URI is never treated as a file path. */
final class NativeFilePicker {
    private static int sNextRequest = 17421;
    private static int sRequest;
    private static WeakReference<HostActivity> sActivity = new WeakReference<>(null);
    private static volatile int sToken;
    private static boolean sAwaitingResult;

    static void attach(HostActivity activity) { sActivity = new WeakReference<>(activity); }
    static void detach(HostActivity activity, boolean retaining) {
        if (sActivity.get() != activity) return;
        sActivity.clear();
        if (!retaining) {
            if (sToken != 0) finish(sToken, result(true, null, null, null, 0));
            sAwaitingResult = false;
            sRequest = 0;
        }
    }
    @SuppressWarnings("deprecation")
    static boolean open(int token) {
        ThreadUtils.assertOnUiThread();
        HostActivity activity = sActivity.get();
        if (activity == null || sToken != 0 || sAwaitingResult || sNextRequest > 65535) return false;
        sToken = token;
        sRequest = sNextRequest++;
        sAwaitingResult = true;
        try {
            Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
            intent.addCategory(Intent.CATEGORY_OPENABLE);
            intent.setType("*/*");
            intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
            activity.startActivityForResult(intent, sRequest);
            return true;
        } catch (RuntimeException error) {
            sToken = 0;
            sAwaitingResult = false;
            return false;
        }
    }
    static void cancel(int token) { if (sToken == token) sToken = 0; }
    static boolean onResult(HostActivity activity, int request, int code, Intent data) {
        if (request != sRequest) return false;
        if (!sAwaitingResult) return true;
        sAwaitingResult = false;
        int token = sToken;
        if (token == 0) return true;
        Uri uri = data == null ? null : data.getData();
        if (code != Activity.RESULT_OK || uri == null) {
            finish(token, result(true, null, null, null, 0));
            return true;
        }
        Context context = activity.getApplicationContext();
        // Keep providers/disk IO away from Chromium's UI/Node thread.
        java.util.concurrent.ExecutorService executor = Executors.newSingleThreadExecutor();
        executor.execute(() -> {
            File directory = null;
            File target = null;
            String json;
            try {
                String name = "selected-file";
                try (Cursor cursor = context.getContentResolver().query(uri,
                        new String[]{OpenableColumns.DISPLAY_NAME}, null, null, null)) {
                    if (cursor != null && cursor.moveToFirst()) name = cursor.getString(0);
                }
                if (name == null) name = "selected-file";
                name = name.replaceAll("[\\\\/\\p{Cntrl}]", "_");
                if (name.isEmpty() || name.equals(".") || name.equals("..")) name = "selected-file";
                if (name.length() > 180) name = name.substring(0, 180);
                directory = new File(context.getFilesDir(), "node-runtime/host-demo/imports/" + UUID.randomUUID());
                Files.createDirectories(directory.toPath());
                target = new File(directory, name);
                File partial = new File(directory, ".import.partial");
                long bytes = 0;
                try (InputStream input = context.getContentResolver().openInputStream(uri);
                        OutputStream output = Files.newOutputStream(partial.toPath())) {
                    if (input == null) throw new IOException("Provider returned no stream");
                    byte[] buffer = new byte[65536];
                    int count;
                    while ((count = input.read(buffer)) != -1) {
                        if (sToken != token) throw new IOException("Selection owner closed");
                        output.write(buffer, 0, count); bytes += count;
                    }
                }
                Files.move(partial.toPath(), target.toPath());
                json = result(false, target.getAbsolutePath(), uri.toString(), null, bytes);
            } catch (IOException | RuntimeException error) {
                if (directory != null) {
                    new File(directory, ".import.partial").delete();
                    if (target != null) target.delete();
                    directory.delete();
                }
                json = result(false, null, uri.toString(), error.getMessage(), 0);
            }
            File completed = target;
            File ownedDirectory = directory;
            String completedResult = json;
            ThreadUtils.postOnUiThread(() -> {
                if (sToken == token) finish(token, completedResult);
                else if (ownedDirectory != null) {
                    if (completed != null) completed.delete();
                    ownedDirectory.delete();
                }
            });
        });
        executor.shutdown();
        return true;
    }
    private static String result(boolean canceled, String path, String uri, String error, long bytes) {
        JSONObject result = new JSONObject();
        try {
            result.put("picker", "android"); result.put("canceled", canceled);
            if (path != null) { result.put("path", path); result.put("imported", true); result.put("bytes", bytes); }
            if (uri != null) result.put("uri", uri);
            if (error != null) result.put("error", error);
        } catch (JSONException impossible) { throw new IllegalStateException(impossible); }
        return result.toString();
    }
    private static void finish(int token, String result) {
        if (sToken != token) return;
        sToken = 0;
        NodeRuntime.nativePickerResult(token, result);
    }
}
