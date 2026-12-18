// Copyright (c) 2026 Electromux contributors. MIT license.
package org.electromux.host;

import android.app.Activity;
import android.os.Bundle;
import android.view.View;
import android.view.ViewGroup;
import android.widget.CheckBox;
import android.widget.CheckedTextView;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.TextView;
import org.json.JSONArray;
import org.json.JSONObject;

/** Disposable real-View checks; no host app, filesystem picker or touch injection. */
public final class NativePickerDecorationTestActivity extends Activity {
    private final JSONArray checks = new JSONArray();
    private void check(boolean value, String message) {
        if (!value) throw new AssertionError(message);
        checks.put(message);
    }
    private JSONObject shadow(int y) throws Exception {
        return new JSONObject().put("x", 0).put("y", y).put("blur", 3).put("spread", 0).put("color", 0x66000000L);
    }
    private JSONObject variants() throws Exception {
        JSONArray states = new JSONArray();
        for (int i = 0; i < 16; ++i) states.put(new JSONObject().put("color", i == 9 ? 0xff0000ffL : (i & 8) != 0 ? 0xffff0000L : 0xff202124L)
                .put("background", 0xffeeeeeeL).put("radius", 6)
                .put("margin", new JSONArray("[2,3,4,5]"))
                .put("shadow", (i & 8) != 0 ? shadow(2) : new JSONObject().put("none", true)));
        return new JSONObject().put("light", states).put("dark", states);
    }
    private void layout(View view) {
        int width = Math.round(360 * getResources().getDisplayMetrics().density);
        view.measure(View.MeasureSpec.makeMeasureSpec(width, View.MeasureSpec.EXACTLY),
                View.MeasureSpec.makeMeasureSpec(0, View.MeasureSpec.UNSPECIFIED));
        view.layout(0, 0, view.getMeasuredWidth(), view.getMeasuredHeight());
    }
    private int top(View view, ViewGroup parent) {
        int top = view.getTop();
        while (view.getParent() instanceof View && view.getParent() != parent) {
            view = (View) view.getParent(); top += view.getTop();
        }
        return top;
    }
    private void runChecks() throws Exception {
        TextView plain = new TextView(this);
        check(NativePickerStyle.row(plain, null, "fileRow") == plain, "unstyled row retains original view");
        JSONObject styles = new JSONObject().put("fileRow", variants()).put("hidden", variants());
        CheckedTextView label = new CheckedTextView(this); label.setText("Alpha"); label.setMinHeight(96);
        View row = NativePickerStyle.row(label, styles, "fileRow"); layout(row);
        check(row instanceof android.widget.Checkable && NativePickerStyle.rowText(row) == label,
                "decorated row retains original label and native checkable item");
        int width = row.getMeasuredWidth(), height = row.getMeasuredHeight();
        ((android.widget.Checkable) row).setChecked(true);
        check(label.isChecked() && label.getCurrentTextColor() == 0xffff0000, "checked state reaches original checkmark and color");
        row.setPressed(true);
        check(label.getCurrentTextColor() == 0xff0000ff, "pressed checked state reaches original label");
        row.setPressed(false); row.setEnabled(false);
        check(!label.isEnabled(), "disabled native item disables label");
        row.setEnabled(true); ((android.widget.Checkable) row).setChecked(false); label.setText("Rebound label");
        check(!label.isChecked() && label.getCurrentTextColor() == 0xff202124, "rebound row clears checked appearance");
        layout(row);
        check(row.getMeasuredWidth() == width && row.getMeasuredHeight() == height, "state changes keep reserved row geometry stable");
        android.view.accessibility.AccessibilityNodeInfo info = android.view.accessibility.AccessibilityNodeInfo.obtain();
        row.onInitializeAccessibilityNodeInfo(info);
        check("Rebound label".contentEquals(info.getText()) && info.isCheckable() && !info.isChecked(),
                "item accessibility exposes current text and checked state");
        android.widget.ListView list = new android.widget.ListView(this);
        list.setAdapter(new android.widget.BaseAdapter() {
            @Override public int getCount() { return 1; }
            @Override public Object getItem(int position) { return "Hit target"; }
            @Override public long getItemId(int position) { return position; }
            @Override public View getView(int position, View recycled, ViewGroup parent) {
                if (recycled != null) return recycled;
                TextView text = new TextView(NativePickerDecorationTestActivity.this); text.setText("Hit target"); text.setMinHeight(96);
                return NativePickerStyle.row(text, styles, "fileRow");
            }
        });
        int screenWidth = Math.round(360 * getResources().getDisplayMetrics().density);
        list.measure(View.MeasureSpec.makeMeasureSpec(screenWidth, View.MeasureSpec.EXACTLY), View.MeasureSpec.makeMeasureSpec(400, View.MeasureSpec.EXACTLY));
        list.layout(0, 0, screenWidth, 400);
        View hitRow = list.getChildAt(0);
        TextView hitLabel = NativePickerStyle.rowText(hitRow);
        check(list.pointToPosition(hitRow.getLeft() + hitLabel.getLeft() + 1, hitRow.getTop() + hitLabel.getTop() + 1) == 0,
                "native list recognizes content as original item");
        check(list.pointToPosition(hitRow.getLeft() + 1, hitRow.getTop() + 1) == android.widget.AdapterView.INVALID_POSITION,
                "native list excludes shadow and margin from item hit target");
        LinearLayout footer = new LinearLayout(this);
        CheckBox toggle = new CheckBox(this); toggle.setText("Hidden"); footer.addView(toggle);
        final int[] events = {0}; toggle.setOnCheckedChangeListener((button, checked) -> events[0]++);
        NativePickerStyle.decorate(toggle, styles, "hidden"); NativePickerStyle.control(toggle, styles, "hidden");
        layout(footer); toggle.setChecked(true);
        check(events[0] == 1 && toggle.isChecked() && toggle.getCurrentTextColor() == 0xffff0000,
                "wrapped checkbox retains native listener and checked color");
        NativePickerStyle.PathRow path = new NativePickerStyle.PathRow(this);
        EditText field = new EditText(this); field.setSingleLine(true); field.setMinHeight(96);
        android.widget.Button action = new android.widget.Button(this); action.setText("Go"); action.setMinHeight(96);
        path.addView(field, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1));
        path.addView(action, new LinearLayout.LayoutParams(160, ViewGroup.LayoutParams.WRAP_CONTENT));
        path.setControls(field, action);
        JSONObject decorations = new JSONObject().put("path", variants()).put("navigate", variants());
        NativePickerStyle.control(field, decorations, "path"); NativePickerStyle.decorate(field, decorations, "path");
        NativePickerStyle.buttons(new android.widget.Button[]{action}, new String[]{"navigate"}, decorations);
        layout(path);
        View outer = NativePickerStyle.outer(field, path);
        check(outer.getLayoutParams() instanceof LinearLayout.LayoutParams && ((LinearLayout.LayoutParams) outer.getLayoutParams()).weight == 1,
                "field decoration preserves parent weight");
        check(Math.abs(top(field, path) * 2 + field.getHeight() - top(action, path) * 2 - action.getHeight()) <= 2,
                "nested margin and shadow hosts preserve path border alignment");
        JSONObject popup = new JSONObject().put("filter-panel", variants());
        android.widget.Spinner spinner = NativePickerStyle.filter(this, popup);
        android.content.res.TypedArray attrs = spinner.getPopupContext().obtainStyledAttributes(null,
                new int[]{android.R.attr.popupElevation}, android.R.attr.spinnerStyle, 0);
        try { check(attrs.getDimension(0, -1) == 0, "explicit CSS shadow suppresses platform popup elevation"); }
        finally { attrs.recycle(); }
        NativePickerStyle.filterBackground(spinner, popup);
        android.graphics.Rect padding = new android.graphics.Rect(); spinner.getPopupBackground().getPadding(padding);
        check(padding.left > 0 && padding.bottom > 0, "native popup reports decoration allowance");
        JSONObject mapping = new JSONObject().put("names", new JSONObject().put("special.json", "file-text"))
                .put("extensions", new JSONObject().put("tar.gz", "file-pdf"))
                .put("directories", new JSONObject().put("Sources", "file-code"));
        check(NativePickerIcons.choose("special.json", false, mapping).equals("file-text"), "exact icon name overrides extension");
        check(NativePickerIcons.choose("archive.TAR.GZ", false, mapping).equals("file-pdf"), "longest configured icon suffix wins case-insensitively");
        check(NativePickerIcons.choose("Sources", true, mapping).equals("file-code"), "directory names have independent icon mappings");
        check(NativePickerIcons.choose("json", false, null).equals("file"), "extensionless filename keeps generic icon");
        check(NativePickerIcons.choose("x.unknown", false, new JSONObject().put("file", "../../bad")).equals("file"), "unknown icon cannot load a resource path");
        TextView iconLabel = new TextView(this); iconLabel.setTextColor(0xff123456);
        NativePickerIcons.bind(iconLabel, "x.json", false, null);
        android.graphics.drawable.Drawable icon = iconLabel.getCompoundDrawablesRelative()[0];
        android.graphics.Bitmap image = android.graphics.Bitmap.createBitmap(32, 32, android.graphics.Bitmap.Config.ARGB_8888);
        icon.setBounds(0, 0, 32, 32); icon.draw(new android.graphics.Canvas(image));
        boolean tinted = false;
        for (int y = 0; y < 32; ++y) for (int x = 0; x < 32; ++x) tinted |= image.getPixel(x, y) == 0xff123456;
        check(tinted, "native vector follows current text color");
        NativePickerIcons.bind(iconLabel, "other.json", false, null);
        check(iconLabel.getCompoundDrawablesRelative()[0] == icon, "same icon is retained across row rebinding");
        NativePickerIcons.bind(iconLabel, "unknown", false, new JSONObject().put("icons", new JSONObject().put("file", "none")));
        check(iconLabel.getCompoundDrawablesRelative()[0] == null, "explicit none removes icon during recycling");
        for (String name : new String[]{"folder", "file", "file-code", "json", "file-media", "file-zip", "file-text", "file-pdf"}) {
            NativePickerIcons.bind(iconLabel, "sample", false, new JSONObject().put("icons",
                    new JSONObject().put("names", new JSONObject().put("sample", name))));
            android.graphics.drawable.Drawable asset = iconLabel.getCompoundDrawablesRelative()[0];
            image.eraseColor(android.graphics.Color.TRANSPARENT);
            asset.setBounds(0, 0, 32, 32); asset.draw(new android.graphics.Canvas(image));
            boolean painted = false;
            for (int y = 0; y < 32; ++y) for (int x = 0; x < 32; ++x) painted |= android.graphics.Color.alpha(image.getPixel(x, y)) > 0;
            check(painted, "pinned vector inflates and paints: " + name);
        }
        android.content.res.TypedArray palette = obtainStyledAttributes(new int[]{android.R.attr.colorAccent, android.R.attr.colorControlActivated});
        try {
            check(palette.getColor(0, 0) == getColor(R.color.electromux_default_accent)
                    && palette.getColor(1, 0) == getColor(R.color.electromux_default_accent), "host accent and activated controls use shared theme resource");
        } finally { palette.recycle(); }
        check(NativeStyle.contrastingText(0xff8ab4f8) == android.graphics.Color.BLACK
                && NativeStyle.contrastingText(0xff2563eb) == android.graphics.Color.WHITE,
                "taskbar default text contrasts with both blue accent palettes");
        boolean rejected = false;
        try { NativePickerMetadata.size(new java.io.File(getFilesDir(), "absent")); }
        catch (IllegalStateException expected) { rejected = true; }
        check(rejected, "filesystem metadata rejects UI-thread IO");
        LinearLayout parts = new LinearLayout(this); parts.setOrientation(LinearLayout.VERTICAL);
        TextView message = new TextView(this); message.setText("Message");
        LinearLayout.LayoutParams nativeSpacing = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        nativeSpacing.topMargin = 17; parts.addView(message, nativeSpacing);
        JSONObject partStyle = new JSONObject().put("padding", new JSONArray("[4,5,6,7]"))
                .put("margin", new JSONArray("[2,3,4,5]")).put("shadow", shadow(2));
        NativeStyle.applyMessagePart(message, partStyle); layout(parts);
        View decorated = NativePickerStyle.outer(message, parts);
        check(decorated instanceof NativeDecoration && ((LinearLayout.LayoutParams) decorated.getLayoutParams()).topMargin == 0,
                "message part margin replaces native spacing without double reservation");
        check(message.getPaddingTop() == Math.round(4 * getResources().getDisplayMetrics().density)
                && decorated.getPaddingBottom() > Math.round(4 * getResources().getDisplayMetrics().density),
                "message part padding and outer shadow remain separate");
        TextView untouched = new TextView(this); parts.addView(untouched);
        NativeStyle.applyMessagePart(untouched, new JSONObject());
        check(untouched.getParent() == parts, "unmodified message part keeps native hierarchy");
        android.app.AlertDialog alert = new android.app.AlertDialog.Builder(this).setTitle("Prepared message")
                .setView(parts).setPositiveButton("OK", null).create();
        alert.create();
        check(!alert.isShowing() && alert.getButton(android.app.AlertDialog.BUTTON_POSITIVE) != null,
                "native message hierarchy can be prepared before first show");
        android.widget.Button positive = alert.getButton(android.app.AlertDialog.BUTTON_POSITIVE);
        final int[] clicks = {0}; positive.setOnClickListener(v -> clicks[0]++);
        JSONArray eight = new JSONArray();
        for (int i = 0; i < 8; ++i) eight.put(new JSONObject(partStyle.toString()));
        NativeStyle.applyButton(positive, new JSONObject().put("light", eight).put("dark", eight), 0);
        positive.performClick();
        check(clicks[0] == 1 && positive.getParent() != null, "decorated message button retains original click listener");
        alert.setOwnerActivity(this);
        JSONObject outerStyle = new JSONObject().put("margin", new JSONArray("[8,36,24,12]"));
        JSONObject variants = new JSONObject().put("light", outerStyle).put("dark", outerStyle);
        NativeStyle.applyMessageMargins(alert, variants);
        android.view.WindowManager.LayoutParams bounds = alert.getWindow().getAttributes();
        check(bounds.x < 0 && bounds.y < 0 && bounds.width > 0,
                "asymmetric outer margins move native window toward smaller clearances");
        outerStyle.put("margin", new JSONArray("[256,256,256,256]"));
        NativeStyle.applyMessageMargins(alert, variants);
        bounds = alert.getWindow().getAttributes();
        check(Math.abs(bounds.x) <= 1 && Math.abs(bounds.y) <= 1 && bounds.width > 0
                && positive.getMeasuredHeight() > 0,
                "oversubscribed symmetric clearance retains measured content and centers window");
    }
    private void metadataChecks() throws Exception {
        java.io.File root = new java.io.File(getFilesDir(), "metadata-checks");
        java.nio.file.Files.createDirectory(root.toPath());
        java.io.File file = new java.io.File(root, "sample.txt");
        java.nio.file.Files.write(file.toPath(), new byte[1234]);
        java.nio.file.Files.write(new java.io.File(root, "zero").toPath(), new byte[0]);
        java.nio.file.Files.createDirectory(new java.io.File(root, "nested").toPath());
        check(NativePickerMetadata.size(file) == 1234L, "regular file size is actual bytes");
        check(NativePickerMetadata.size(new java.io.File(root, "absent")) == null, "unavailable size is not fabricated zero");
        NativePickerMetadata.Count count = NativePickerMetadata.count(root, () -> false);
        check(count != null && count.value == 3 && !count.limited && !count.unavailable, "directory count includes immediate children only");
        check(NativePickerMetadata.count(root, () -> true) == null, "directory scan honors cancellation before IO");
        count = NativePickerMetadata.count(new java.io.File(root, "absent"), () -> false);
        check(count != null && count.unavailable, "unavailable directory count is explicit");
        java.io.File nested = new java.io.File(root, "nested");
        for (int i = 0; i <= NativePickerMetadata.COUNT_LIMIT; ++i)
            java.nio.file.Files.createFile(new java.io.File(nested, "entry-" + i).toPath());
        count = NativePickerMetadata.count(nested, () -> false);
        check(count != null && count.limited && count.value > 0 && count.value <= NativePickerMetadata.COUNT_LIMIT,
                "large-directory count returns bounded lower limit");
        check(!NativePickerMetadata.label(this, file, false, 1234L, null).toString().contains("unavailable"), "file metadata is a native secondary label");
    }
    // Exercise the real picker row adapter and its shadow drawable together.
    // Sample the decoration alone so text and the theme background cannot affect the result.
    private void checkAnimatedRow() throws Exception {
        JSONObject variants = variants();
        JSONArray states = variants.getJSONArray("light");
        JSONObject timing = new JSONObject().put("duration", 400).put("easing", "linear");
        for (int i = 0; i < states.length(); ++i) {
            states.getJSONObject(i).put("transitions", new JSONObject().put("box-shadow", timing));
        }
        CheckedTextView label = new CheckedTextView(this);
        label.setText("Animated picker row");
        label.setMinHeight(64);
        View row = NativePickerStyle.row(label, new JSONObject().put("fileRow", variants), "fileRow");
        LinearLayout container = new LinearLayout(this);
        container.addView(row, 260, ViewGroup.LayoutParams.WRAP_CONTENT);
        setContentView(container);
        row.post(() -> {
            final int width = row.getWidth(), height = row.getHeight();
            android.graphics.Bitmap pixels = android.graphics.Bitmap.createBitmap(width, height,
                    android.graphics.Bitmap.Config.ARGB_8888);
            android.graphics.Canvas canvas = new android.graphics.Canvas(pixels);
            java.util.HashSet<Integer> intensities = new java.util.HashSet<>();
            android.widget.Checkable control = (android.widget.Checkable) row;
            control.setChecked(true);
            final float scale = android.provider.Settings.Global.getFloat(getContentResolver(),
                    android.provider.Settings.Global.ANIMATOR_DURATION_SCALE, 1f);
            final long start = android.os.SystemClock.uptimeMillis();
            row.postOnAnimation(new Runnable() {
                @Override public void run() {
                    try {
                        pixels.eraseColor(0);
                        row.getBackground().setBounds(0, 0, width, height);
                        row.getBackground().draw(canvas);
                        int alpha = 0;
                        for (int y = 0; y < height; ++y)
                            alpha += pixels.getPixel(width / 2, y) >>> 24;
                        intensities.add(alpha);
                        checkStable();
                        if (android.os.SystemClock.uptimeMillis() - start < 450 * scale) {
                            row.postOnAnimation(this);
                            return;
                        }
                        check(alpha > 0 && (!android.animation.ValueAnimator.areAnimatorsEnabled()
                                || intensities.size() >= 3), "checked row paints intermediate and final shadow pixels");
                        check(control.isChecked() && label.isChecked(), "animated row retains checked state and bounds");
                        complete(null);
                    } catch (Throwable error) { complete(error); }
                }
                private void checkStable() {
                    if (row.getWidth() != width || row.getHeight() != height)
                        throw new AssertionError("Row changed size during its shadow transition");
                }
            });
        });
    }
    private void complete(Throwable failure) {
        JSONObject report = new JSONObject();
        try {
            report.put("success", failure == null).put("checks", checks);
            if (failure != null) report.put("error", android.util.Log.getStackTraceString(failure));
            java.nio.file.Files.writeString(new java.io.File(getFilesDir(), "result.json").toPath(), report.toString(2));
        } catch (Exception error) { throw new IllegalStateException(error); }
        finish();
    }
    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        try { runChecks(); }
        catch (Throwable error) { complete(error); return; }
        new Thread(() -> {
            Throwable failure = null;
            try { metadataChecks(); } catch (Throwable error) { failure = error; }
            Throwable result = failure;
            runOnUiThread(() -> {
                if (result != null) { complete(result); return; }
                try { checkAnimatedRow(); } catch (Throwable error) { complete(error); }
            });
        }, "PickerMetadataChecks").start();
    }
}
