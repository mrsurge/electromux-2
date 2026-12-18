// Copyright (c) 2026 Electromux contributors. MIT license.
package org.electromux.host;

import android.graphics.Canvas;
import android.graphics.ColorFilter;
import android.graphics.Rect;
import android.graphics.drawable.Drawable;
import android.widget.TextView;
import java.util.Locale;
import org.json.JSONObject;

/** Fixed native assets selected by startup metadata; never loads a caller path. */
final class NativePickerIcons {
    private NativePickerIcons() {}
    private static int resource(String name) {
        switch (name) {
            case "folder": return R.drawable.ic_picker_codicon_folder;
            case "file": return R.drawable.ic_picker_codicon_file;
            case "file-code": return R.drawable.ic_picker_codicon_file_code;
            case "json": return R.drawable.ic_picker_codicon_json;
            case "file-media": return R.drawable.ic_picker_codicon_file_media;
            case "file-zip": return R.drawable.ic_picker_codicon_file_zip;
            case "file-text": return R.drawable.ic_picker_codicon_file_text;
            case "file-pdf": return R.drawable.ic_picker_codicon_file_pdf;
            default: return 0;
        }
    }
    private static String value(JSONObject config, String table, String name) {
        JSONObject values = config == null ? null : config.optJSONObject(table);
        Object value = values == null ? null : values.opt(name);
        return value instanceof String ? (String) value : "";
    }
    private static boolean known(String name) { return name.equals("none") || resource(name) != 0; }
    static String choose(String name, boolean directory, JSONObject config) {
        String match = value(config, directory ? "directories" : "names", name);
        if (known(match)) return match;
        if (!directory) {
            String lower = name.toLowerCase(Locale.ROOT);
            for (int dot = lower.indexOf('.'); dot >= 0 && dot + 1 < lower.length(); dot = lower.indexOf('.', dot + 1)) {
                match = value(config, "extensions", lower.substring(dot + 1));
                if (known(match)) return match;
            }
            int lastDot = lower.lastIndexOf('.');
            String extension = lastDot < 0 ? "" : lower.substring(lastDot + 1);
            switch (extension) {
                case "js": case "cjs": case "mjs": case "ts": case "tsx": case "jsx":
                case "java": case "kt": case "c": case "h": case "cpp": case "rs":
                case "py": case "sh": case "html": case "css": case "xml": return "file-code";
                case "json": case "jsonc": return "json";
                case "png": case "jpg": case "jpeg": case "gif": case "webp": case "svg":
                case "avif": case "mp4": case "webm": return "file-media";
                case "zip": case "gz": case "tar": case "xz": case "bz2": case "7z": return "file-zip";
                case "txt": case "md": case "log": case "csv": return "file-text";
                case "pdf": return "file-pdf";
                default: break;
            }
        }
        match = config == null ? "" : config.optString(directory ? "directory" : "file");
        return known(match) ? match : directory ? "folder" : "file";
    }
    private static final class Icon extends Drawable {
        final String name;
        private final Drawable vector;
        private final TextView label;
        private final int size;
        private boolean tinted;
        private int tint;
        Icon(TextView label, String name) {
            this.name = name; this.label = label;
            vector = java.util.Objects.requireNonNull(label.getContext().getDrawable(resource(name))).mutate();
            size = Math.round(20 * label.getResources().getDisplayMetrics().density);
        }
        @Override public int getIntrinsicWidth() { return size; }
        @Override public int getIntrinsicHeight() { return size; }
        @Override protected void onBoundsChange(Rect bounds) { vector.setBounds(bounds); }
        @Override public void draw(Canvas canvas) {
            int color = label.getCurrentTextColor();
            if (!tinted || tint != color) { tinted = true; tint = color; vector.setTint(color); }
            vector.draw(canvas);
        }
        @Override public void setAlpha(int alpha) { vector.setAlpha(alpha); }
        @Override public void setColorFilter(ColorFilter filter) { vector.setColorFilter(filter); }
        @SuppressWarnings("deprecation")
        @Override public int getOpacity() { return android.graphics.PixelFormat.TRANSLUCENT; }
    }
    static void bind(TextView label, String filename, boolean directory, JSONObject pickerStyles) {
        JSONObject config = pickerStyles == null ? null : pickerStyles.optJSONObject("icons");
        String name = choose(filename, directory, config);
        Drawable current = label.getCompoundDrawablesRelative()[0];
        if (name.equals("none")) {
            if (current != null) label.setCompoundDrawablesRelative(null, null, null, null);
            return;
        }
        if (!(current instanceof Icon) || !((Icon) current).name.equals(name)) {
            label.setCompoundDrawablesRelativeWithIntrinsicBounds(new Icon(label, name), null, null, null);
            label.setCompoundDrawablePadding(Math.round(8 * label.getResources().getDisplayMetrics().density));
        }
    }
}
