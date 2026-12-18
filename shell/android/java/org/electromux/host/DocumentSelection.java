// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
package org.electromux.host;

import android.app.Activity;
import android.content.ClipData;
import android.content.Intent;
import android.net.Uri;
import android.os.ParcelFileDescriptor;
import android.content.pm.PackageManager;
import android.os.Process;
import android.system.ErrnoException;
import android.system.Os;
import java.io.File;
import android.system.OsConstants;
import java.io.FileNotFoundException;
import java.io.IOException;
import java.util.LinkedHashSet;
import java.util.UUID;
import java.util.concurrent.ConcurrentHashMap;
import org.chromium.base.Callback;
import org.chromium.base.ContextUtils;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

final class DocumentSelection {
    private static final class Document {
        final Uri uri;
        final boolean writable;
        Document(Uri uri, boolean writable) {
            this.uri = uri;
            this.writable = writable;
        }
    }
    private static final ConcurrentHashMap<String, Document> sDocuments = new ConcurrentHashMap<>();
    // UI thread only. Keep this range separate from the copy-import demo.
    private static int sNextRequest = 8192;
    private static int sRequest;
    private static int sToken;
    private static boolean sMultiple;
    private static boolean sSave;
    private static Callback<JSONObject> sComplete;

    @SuppressWarnings("deprecation")
    static void launch(Activity activity, int token, boolean multiple, boolean save, String name,
            Callback<JSONObject> complete) {
        if (sComplete != null || sNextRequest >= 16384 || sDocuments.size() >= 4096)
            throw new IllegalStateException("Document selector busy or process selection limit reached");
        Intent intent = new Intent(save ? Intent.ACTION_CREATE_DOCUMENT : Intent.ACTION_OPEN_DOCUMENT)
                .addCategory(Intent.CATEGORY_OPENABLE).setType(save ? "application/octet-stream" : "*/*")
                .addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
        if (multiple) intent.putExtra(Intent.EXTRA_ALLOW_MULTIPLE, true);
        if (save) {
            intent.addFlags(Intent.FLAG_GRANT_WRITE_URI_PERMISSION);
            if (!name.isEmpty() && !name.equals(".") && !name.equals("/")) intent.putExtra(Intent.EXTRA_TITLE, name);
        }
        sSave = save;
        sMultiple = multiple;
        sRequest = sNextRequest++;
        sToken = token;
        sComplete = complete;
        activity.startActivityForResult(intent, sRequest);
    }

    static void retire(int token) {
        if (token == sToken) {
            sComplete = null;
            sToken = 0;
        }
    }

    static boolean onResult(int request, int code, Intent data) {
        if (request < 8192 || request >= 16384) return false;
        if (sComplete == null || request != sRequest) return true;
        JSONObject result = new JSONObject();
        try {
            if (code != Activity.RESULT_OK) {
                result.put("canceled", true);
            } else {
                LinkedHashSet<Uri> documents = new LinkedHashSet<>();
                ClipData clip = data == null ? null : data.getClipData();
                if (clip != null) {
                    for (int i = 0; i < clip.getItemCount(); ++i)
                        documents.add(clip.getItemAt(i).getUri());
                }
                if (data != null && data.getData() != null) documents.add(data.getData());
                boolean valid = !documents.isEmpty() && (sMultiple || documents.size() == 1);
                for (Uri uri : documents) valid &= uri != null && "content".equals(uri.getScheme());
                if (!valid) {
                    result.put("error", "The document provider returned an invalid selection");
                } else if (sSave && (data.getFlags() & Intent.FLAG_GRANT_WRITE_URI_PERMISSION) == 0) {
                    result.put("error", "The provider did not grant write access");
                } else if (documents.size() > 4096 - sDocuments.size()) {
                    result.put("error", "Process document selection limit reached");
                } else {
                    JSONArray paths = new JSONArray();
                    for (Uri uri : documents) {
                        String path = "/.electromux-documents/" + UUID.randomUUID();
                        sDocuments.put(path, new Document(uri, sSave));
                        paths.put(path);
                    }
                    if (sSave) result.put("path", paths.getString(0));
                    else result.put("paths", paths);
                }
            }
        } catch (JSONException impossible) { throw new IllegalStateException(impossible); }
        sComplete.onResult(result);
        return true;
    }

    private static boolean accessible(String path, int mode) {
        try {
            return Os.access(path, mode);
        } catch (ErrnoException ignored) {
            return false;
        }
    }

    private static boolean canCreateFile(String path) {
        File file = new File(path);
        String parent = file.getParent();
        if (parent == null || path.endsWith("/") || file.getName().equals(".")
                || file.getName().equals("..")) return false;
        try {
            Os.lstat(path);
            return false; // A dangling symlink still occupies the name.
        } catch (ErrnoException error) {
            if (error.errno != OsConstants.ENOENT) return false;
        }
        try {
            return OsConstants.S_ISDIR(Os.stat(parent).st_mode)
                    && accessible(parent, OsConstants.W_OK | OsConstants.X_OK);
        } catch (ErrnoException ignored) {
            return false;
        }
    }

    static String storageAccess(String path) {
        String kind;
        boolean read = false;
        boolean write = false;
        boolean create = false;
        if (path.startsWith("/.electromux-documents/")) {
            Document doc = sDocuments.get(path);
            kind = doc == null ? "unknown-document" : "document";
            if (doc != null) {
                android.content.Context context = ContextUtils.getApplicationContext();
                read = context.checkUriPermission(doc.uri, Process.myPid(), Process.myUid(),
                        Intent.FLAG_GRANT_READ_URI_PERMISSION) == PackageManager.PERMISSION_GRANTED;
                write = doc.writable && context.checkUriPermission(doc.uri, Process.myPid(), Process.myUid(),
                        Intent.FLAG_GRANT_WRITE_URI_PERMISSION) == PackageManager.PERMISSION_GRANTED;
            }
        } else {
            try {
                int mode = Os.stat(path).st_mode;
                boolean directory = OsConstants.S_ISDIR(mode);
                kind = directory ? "directory" : OsConstants.S_ISREG(mode) ? "file" : "other";
                int traverse = directory ? OsConstants.X_OK : 0;
                read = accessible(path, OsConstants.R_OK | traverse);
                write = accessible(path, OsConstants.W_OK | traverse);
            } catch (ErrnoException error) {
                kind = error.errno == OsConstants.ENOENT ? "missing" : "unavailable";
                create = error.errno == OsConstants.ENOENT && canCreateFile(path);
            }
        }
        try {
            return new JSONObject().put("kind", kind).put("readable", read)
                    .put("writable", write).put("canCreate", create).toString();
        } catch (JSONException impossible) {
            throw new IllegalStateException(impossible);
        }
    }

    static int open(String path, boolean truncateWrite) {
        Document document = sDocuments.get(path);
        if (document == null) return -OsConstants.ENOENT;
        if (truncateWrite && !document.writable) return -OsConstants.EACCES;
        try (ParcelFileDescriptor file = ContextUtils.getApplicationContext()
                .getContentResolver().openFileDescriptor(document.uri, truncateWrite ? "wt" : "r")) {
            return file == null ? -OsConstants.EIO : file.detachFd();
        } catch (SecurityException denied) {
            return -OsConstants.EACCES;
        } catch (FileNotFoundException missing) {
            return -OsConstants.ENOENT;
        } catch (IOException | RuntimeException unavailable) {
            return -OsConstants.EIO;
        }
    }
}
