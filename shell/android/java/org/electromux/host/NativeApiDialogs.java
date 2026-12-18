// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
package org.electromux.host;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.Context;
import android.os.Environment;
import android.view.View;
import android.view.ViewGroup;
import android.widget.ArrayAdapter;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.ListView;
import android.widget.Spinner;
import android.widget.TextView;
import java.io.File;
import java.io.IOException;
import java.nio.file.DirectoryStream;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.Comparator;
import java.util.HashMap;
import java.util.Locale;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import org.chromium.base.ThreadUtils;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

/** Native presentation for the standard Electron dialog binding, without a JS engine dependency. */
final class NativeApiDialogs {
    private static final HashMap<Integer, Request> sRequests = new HashMap<>();
    private static final ExecutorService sFiles = Executors.newSingleThreadExecutor();

    static boolean hasActiveRequest() { return !sRequests.isEmpty(); }

    private static int sBrowserToken;
    static boolean openBrowser(Activity activity, Context context, int owner, int source, JSONObject settings,
            org.chromium.base.Callback<JSONObject> completion) {
        if (sBrowserToken == Integer.MIN_VALUE) return false;
        return open(activity, context, owner, source, --sBrowserToken, settings.toString(), completion);
    }
    static void cancelBrowserSource(int source) {
        for (Request request : new ArrayList<>(sRequests.values()))
            if (request.source == source && request.completion != null) close(request.token);
    }
    static void cancelBrowserOwner(int owner) {
        for (Request request : new ArrayList<>(sRequests.values()))
            if (request.owner == owner && request.completion != null) close(request.token);
    }
    static boolean open(Activity activity, Context context, int owner, int token, String json) {
        return open(activity, context, owner, owner, token, json, null);
    }
    private static boolean open(Activity activity, Context context, int owner, int source, int token, String json,
            org.chromium.base.Callback<JSONObject> completion) {
        ThreadUtils.assertOnUiThread();
        for (Request request : sRequests.values()) if (request.owner == owner) return false;
        Request request;
        try { request = new Request(activity, context, owner, source, token, new JSONObject(json), completion); }
        catch (JSONException error) { return false; }
        sRequests.put(token, request);
        try {
            if (request.settings.optString("kind").equals("document")) {
                DocumentSelection.launch(activity, token, request.settings.optBoolean("multiple"),
                        request.settings.optBoolean("save"), request.settings.optString("name"), request::finish);
            } else if (!request.settings.optString("kind").equals("message")) request.openFiles();
            else request.openMessage();
            return true;
        } catch (RuntimeException error) {
            org.chromium.base.Log.e("ElectromuxDialogs", "Native dialog creation failed", error);
            request.finish(error(error.toString()));
            if (request.dialog != null) request.dialog.dismiss();
            return true;
        }
    }
    static void close(int token) {
        Request request = sRequests.get(token);
        if (request == null) return;
        request.finish(request.cancellation());
        if (request.dialog != null) request.dialog.dismiss();
    }
    static void cancelOwner(int owner) {
        for (Request request : new ArrayList<>(sRequests.values()))
            if (request.owner == owner) close(request.token);
    }
    static void detach(Activity activity) {
        for (Request request : new ArrayList<>(sRequests.values()))
            if (request.activity == activity) close(request.token);
    }
    private static JSONObject error(String message) { return object("error", message); }
    private static JSONObject object(String key, Object value) {
        JSONObject result = new JSONObject();
        try { result.put(key, value); }
        catch (JSONException impossible) { throw new IllegalStateException(impossible); }
        return result;
    }
    private static final class Request {
        final Activity activity;
        final Context context;
        final int owner;
        final int source;
        final int token;
        final JSONObject settings;
        final org.chromium.base.Callback<JSONObject> completion;
        android.app.Dialog dialog;
        Button positive;
        android.widget.FrameLayout pickerFrame;
        CheckBox checkbox;
        CheckBox hidden;
        Spinner filters;
        ListView list;
        EditText location;
        TextView status;
        File home;
        File directory;
        File selected;
        boolean saving;
        boolean initializeSaveName = true;
        EditText filename;
        AlertDialog overwrite;
        boolean multiple;
        boolean selecting;
        final java.util.LinkedHashSet<File> selection = new java.util.LinkedHashSet<>();
        android.window.OnBackInvokedCallback selectionBack;
        boolean chooseDirectories;
        boolean chooseFiles;
        ArrayList<File> entries = new ArrayList<>();
        volatile boolean finished;
        final java.util.concurrent.atomic.AtomicInteger generation = new java.util.concurrent.atomic.AtomicInteger();
        final HashMap<File, NativePickerMetadata.Count> itemCounts = new HashMap<>();
        final java.util.HashSet<File> pendingCounts = new java.util.HashSet<>();

        Request(Activity activity, Context context, int owner, int source, int token, JSONObject settings,
                org.chromium.base.Callback<JSONObject> completion) {
            this.activity = activity; this.context = context; this.owner = owner; this.source = source;
            this.token = token; this.settings = settings; this.completion = completion;
        }
        int dp(int value) { return Math.round(value * context.getResources().getDisplayMetrics().density); }
        LinearLayout column() {
            LinearLayout view = new LinearLayout(context);
            view.setOrientation(LinearLayout.VERTICAL);
            view.setPadding(dp(16), dp(8), dp(16), dp(8));
            return view;
        }
        Button button(String label, Runnable click) {
            Button button = new Button(context);
            button.setText(label); button.setAllCaps(false);
            button.setOnClickListener(ignored -> click.run());
            return button;
        }
        void finish(JSONObject result) {
            if (finished) return;
            DocumentSelection.retire(token);
            leaveSelection();
            finished = true; generation.incrementAndGet();
            if (overwrite != null) { overwrite.dismiss(); overwrite = null; }
            sRequests.remove(token);
            if (completion == null) WindowSurfaceManager.standardDialogResult(token, result.toString());
            else completion.onResult(result);
        }
        JSONObject cancellation() {
            if (!settings.optString("kind").equals("message")) return object("canceled", true);
            JSONObject result = object("response", settings.optInt("cancelId", 0));
            try { result.put("checkboxChecked", checkbox != null && checkbox.isChecked()); }
            catch (JSONException impossible) { throw new IllegalStateException(impossible); }
            return result;
        }
        void show() {
            dialog.setOwnerActivity(activity);
            dialog.setOnDismissListener(ignored -> finish(cancellation()));
            dialog.show();
            SystemBarAppearance.apply(dialog.getWindow());
        }
        void openMessage() {
            LinearLayout content = column();
            JSONObject parts = settings.optJSONObject("partStyles");
            boolean customParts = NativeStyle.hasParts(context, parts);
            TextView text = new TextView(context);
            TextView detailText = null;
            String message = settings.optString("message");
            String detail = settings.optString("detail");
            text.setText(customParts ? message : message + (detail.isEmpty() ? "" : "\n\n" + detail));
            content.addView(text);
            if (customParts && !detail.isEmpty()) {
                detailText = new TextView(context);
                detailText.setText(detail);
                LinearLayout.LayoutParams detailParams = new LinearLayout.LayoutParams(
                        ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
                detailParams.topMargin = text.getLineHeight();
                content.addView(detailText, detailParams);
            }
            String label = settings.optString("checkboxLabel");
            if (!label.isEmpty()) {
                checkbox = new CheckBox(context); checkbox.setText(label);
                checkbox.setChecked(settings.optBoolean("checkboxChecked")); content.addView(checkbox);
            }
            JSONArray buttons = settings.optJSONArray("buttons");
            int count = buttons == null || buttons.length() == 0 ? 1 : buttons.length();
            LinearLayout actions = content;
            if (customParts) {
                actions = new LinearLayout(context);
                actions.setOrientation(LinearLayout.VERTICAL);
                content.addView(actions, new LinearLayout.LayoutParams(
                        ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));
            }
            ArrayList<Button> controls = new ArrayList<>();
            for (int i = 0; i < count; i++) {
                final int response = i;
                Button control = button(buttons == null || buttons.length() == 0 ? "OK" : buttons.optString(i), () -> {
                    JSONObject result = object("response", response);
                    try { result.put("checkboxChecked", checkbox != null && checkbox.isChecked()); }
                    catch (JSONException impossible) { throw new IllegalStateException(impossible); }
                    finish(result); dialog.dismiss();
                });
                controls.add(control); actions.addView(control);
            }
            AlertDialog.Builder builder = new AlertDialog.Builder(context)
                    .setTitle(settings.optString("title")).setView(content);
            TextView titleText = null;
            int type = settings.optInt("type");
            if (type == 2 || type == 3) builder.setIcon(android.R.drawable.ic_dialog_alert);
            else if (type != 0) builder.setIcon(android.R.drawable.ic_dialog_info);
            if (customParts && !settings.optString("title").isEmpty()) {
                LinearLayout titleRow = new LinearLayout(context);
                titleRow.setGravity(android.view.Gravity.CENTER_VERTICAL);
                titleRow.setPadding(dp(24), dp(16), dp(24), dp(12));
                if (type != 0) {
                    android.widget.ImageView icon = new android.widget.ImageView(context);
                    icon.setImageResource(type == 2 || type == 3 ? android.R.drawable.ic_dialog_alert
                            : android.R.drawable.ic_dialog_info);
                    LinearLayout.LayoutParams iconParams = new LinearLayout.LayoutParams(dp(24), dp(24));
                    iconParams.rightMargin = dp(12);
                    titleRow.addView(icon, iconParams);
                }
                titleText = new TextView(context);
                titleText.setTextAppearance(android.R.style.TextAppearance_Material_Title);
                titleText.setText(settings.optString("title"));
                titleText.setAccessibilityHeading(true);
                titleRow.addView(titleText, new LinearLayout.LayoutParams(0,
                        ViewGroup.LayoutParams.WRAP_CONTENT, 1));
                builder.setCustomTitle(titleRow);
            }
            dialog = builder.create();
            dialog.create();
            NativeStyle.applyMessage(dialog, content, settings.optJSONObject("nativeStyle"));
            if (customParts) {
                NativeStyle.applyMessagePart(content, NativeStyle.part(context, parts, "content"));
                NativeStyle.applyMessagePart(actions, NativeStyle.part(context, parts, "actions"));
                NativeStyle.applyMessagePart(titleText, NativeStyle.part(context, parts, "title"));
                NativeStyle.applyMessagePart(text, NativeStyle.part(context, parts, "message"));
                NativeStyle.applyMessagePart(detailText, NativeStyle.part(context, parts, "detail"));
                NativeStyle.applyMessagePart(checkbox, NativeStyle.part(context, parts, "checkbox"));
            }
            JSONArray buttonStyles = settings.optJSONArray("buttonStyles");
            int buttonInset = NativeStyle.buttonGroupInset(context, buttonStyles);
            if (buttonStyles != null) for (int i = 0; i < controls.size(); ++i)
                NativeStyle.applyButton(controls.get(i), buttonStyles.optJSONObject(i), buttonInset);
            dialog.setOwnerActivity(activity);
            NativeStyle.applyMessageMargins(dialog, settings.optJSONObject("nativeStyle"));
            show();
            int defaultId = settings.optInt("defaultId", -1);
            if (defaultId >= 0 && defaultId < controls.size()) {
                controls.get(defaultId).setFocusableInTouchMode(true);
                controls.get(defaultId).requestFocus();
            }
        }
        @SuppressWarnings("deprecation")
        void openFiles() {
            JSONObject pickerStyles = settings.optJSONObject("pickerStyles");
            saving = settings.optString("kind").equals("save");
            multiple = !saving && settings.optBoolean("multiple");
            chooseDirectories = settings.optBoolean("directories");
            chooseFiles = settings.optBoolean("files") || !chooseDirectories;
            // Termux UID is optional. Never assume the other app's private home is accessible.
            File termux = new File("/data/data/com.termux/files/home");
            File privateHome = new File(activity.getFilesDir(), "home");
            home = termux.isDirectory() && termux.canRead() && termux.canExecute() ? termux : privateHome;
            LinearLayout content = new LinearLayout(context);
            content.setOrientation(LinearLayout.VERTICAL);
            LinearLayout header = column();
            TextView heading = new TextView(context);
            heading.setTextAppearance(android.R.style.TextAppearance_Material_Title);
            String headingText = settings.optString("title");
            heading.setText(headingText.isEmpty() ? (saving ? "Save file" : chooseDirectories ? "Select folder" : "Open file") : headingText);
            heading.setPadding(0, dp(8), 0, dp(12));
            header.addView(heading);
            content.addView(header);
            LinearLayout bookmarks = new LinearLayout(context);
            Button homeButton = button("Home", () -> load(home));
            Button sharedButton = button("Shared storage", () -> load(Environment.getExternalStorageDirectory()));
            Button upButton = button("Up", () -> {
                if (directory != null && directory.getParentFile() != null) load(directory.getParentFile());
            });
            NativePickerStyle.PathRow pathRow = new NativePickerStyle.PathRow(context);
            pathRow.setBaselineAligned(false);
            pathRow.setGravity(android.view.Gravity.CENTER_VERTICAL);
            pathRow.setVisibility(View.GONE);
            location = new EditText(context); location.setSingleLine(true);
            location.setMinimumHeight(dp(48));
            location.setGravity(android.view.Gravity.START | android.view.Gravity.CENTER_VERTICAL);
            location.setHorizontallyScrolling(true);
            location.setImeOptions(android.view.inputmethod.EditorInfo.IME_ACTION_GO);
            location.setHint("Filesystem path");
            Runnable navigate = () -> {
                load(new File(location.getText().toString()));
                android.view.inputmethod.InputMethodManager input = (android.view.inputmethod.InputMethodManager)
                        context.getSystemService(Context.INPUT_METHOD_SERVICE);
                if (input != null) input.hideSoftInputFromWindow(location.getWindowToken(), 0);
            };
            location.setOnEditorActionListener((view, action, event) -> {
                if (action == android.view.inputmethod.EditorInfo.IME_ACTION_GO
                        || (event != null && event.getKeyCode() == android.view.KeyEvent.KEYCODE_ENTER
                        && event.getAction() == android.view.KeyEvent.ACTION_DOWN)) {
                    navigate.run(); return true;
                }
                return false;
            });
            pathRow.addView(location, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1));
            Button navigateButton = new NativePickerStyle.NavigateButton(context);
            navigateButton.setOnClickListener(ignored -> navigate.run());
            navigateButton.setMinimumHeight(dp(48));
            navigateButton.setMinWidth(0); navigateButton.setMinimumWidth(0);
            pathRow.addView(navigateButton, new LinearLayout.LayoutParams(dp(48), ViewGroup.LayoutParams.WRAP_CONTENT));
            pathRow.setControls(location, navigateButton);
            Button go = button("Go", () -> {
                boolean showing = pathRow.getVisibility() == View.VISIBLE;
                pathRow.setVisibility(showing ? View.GONE : View.VISIBLE);
                android.view.inputmethod.InputMethodManager input = (android.view.inputmethod.InputMethodManager)
                        context.getSystemService(Context.INPUT_METHOD_SERVICE);
                if (showing) {
                    if (location.hasFocus() && input != null) input.hideSoftInputFromWindow(location.getWindowToken(), 0);
                    list.requestFocus();
                } else {
                    location.requestFocus(); location.setSelection(location.length());
                    if (input != null) input.showSoftInput(location, android.view.inputmethod.InputMethodManager.SHOW_IMPLICIT);
                }
            });
            go.setContentDescription("Show or hide path entry");
            for (Button control : new Button[]{homeButton, sharedButton, upButton, go}) {
                control.setMinWidth(0); control.setMinimumWidth(0); control.setTextSize(14);
                bookmarks.addView(control, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT,
                        control == sharedButton ? 1.7f : 1));
            }
            header.addView(bookmarks);
            header.addView(pathRow);
            hidden = new CheckBox(context); hidden.setText("Show hidden files");
            hidden.setChecked(settings.optBoolean("hidden"));
            hidden.setOnCheckedChangeListener((button, checked) -> { if (directory != null) load(directory); });

            JSONArray definitions = settings.optJSONArray("filters");
            if (definitions != null && definitions.length() != 0) {
                filters = NativePickerStyle.filter(context, pickerStyles);
                ArrayList<String> names = new ArrayList<>();
                for (int i = 0; i < definitions.length(); i++) names.add(definitions.optJSONObject(i).optString("name"));
                ArrayAdapter<String> adapter = new ArrayAdapter<String>(context, android.R.layout.simple_spinner_item, names) {
                    @Override public View getView(int position, View recycled, ViewGroup parent) {
                        TextView row = (TextView) super.getView(position, recycled, parent);
                        NativeMenuStyle.inheritText(row, NativePickerStyle.normal(row, pickerStyles, "root"));
                        NativeStyle.applyPart(row, NativePickerStyle.normal(row, pickerStyles, "filter"));
                        return row;
                    }
                    @Override public View getDropDownView(int position, View recycled, ViewGroup parent) {
                        View reusable = recycled != null && "picker-filter-row".equals(recycled.getTag()) ? recycled : null;
                        TextView row = (TextView) super.getDropDownView(position,
                                reusable == null ? null : NativePickerStyle.rowText(reusable), parent);
                        if (reusable == null) {
                            NativeMenuStyle.inheritText(row, NativePickerStyle.normal(row, pickerStyles, "filter-panel"));
                            reusable = NativePickerStyle.row(row, pickerStyles, "filter-row");
                            reusable.setTag("picker-filter-row");
                        }
                        return reusable;
                    }
                };
                adapter.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
                filters.setAdapter(adapter);
                NativePickerStyle.filterBackground(filters, pickerStyles);
                filters.setOnItemSelectedListener(new android.widget.AdapterView.OnItemSelectedListener() {
                    @Override public void onItemSelected(android.widget.AdapterView<?> parent, View view, int position, long id) {
                        if (directory != null) load(directory);
                    }
                    @Override public void onNothingSelected(android.widget.AdapterView<?> parent) {}
                });
                header.addView(filters);
            }
            if (saving) {
                filename = new EditText(context); filename.setSingleLine(true);
                filename.setHorizontallyScrolling(true);
                filename.setHint("File name"); header.addView(filename);
            }
            status = new TextView(context); status.setText(settings.optString("message")); header.addView(status);
            list = new ListView(context);
            list.setPadding(dp(16), 0, dp(16), 0);
            content.addView(list, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1));
            NativePickerStyle.Footer actions = new NativePickerStyle.Footer(context);
            actions.setGravity(android.view.Gravity.CENTER_VERTICAL);
            actions.setPadding(dp(16), dp(4), dp(16), dp(8));
            hidden.setText("Show hidden"); hidden.setTextSize(14);
            actions.addView(hidden, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1));
            content.addView(actions);
            list.setOnItemClickListener((parent, view, position, id) -> {
                if (position >= entries.size()) return;
                File file = entries.get(position);
                // Directory flags were collected on the IO thread; avoid filesystem calls on click.
                if (saving && !directoryFlags.get(position)) { filename.setText(file.getName()); return; }
                if (selecting) { toggle(position); return; }
                if (directoryFlags.get(position)) load(file);
                else { selected = file; status.setText("Selected: " + file.getName());
                    positive.setEnabled(true); }
            });
            list.setOnItemLongClickListener((parent, view, position, id) -> {
                if (!multiple || position >= entries.size() || !eligible(position)) return false;
                if (!selecting) {
                    selecting = true; selection.clear();
                    list.setChoiceMode(ListView.CHOICE_MODE_MULTIPLE);
                    list.clearChoices();
                    if (android.os.Build.VERSION.SDK_INT >= 33) {
                        selectionBack = () -> leaveSelection();
                        dialog.getOnBackInvokedDispatcher().registerOnBackInvokedCallback(
                                android.window.OnBackInvokedDispatcher.PRIORITY_DEFAULT, selectionBack);
                    }
                }
                toggle(position); return true;
            });
            String label = settings.optString("buttonLabel");
            positive = new Button(context, null, android.R.attr.borderlessButtonStyle);
            positive.setText(label.isEmpty() ? (saving ? "Save" : chooseDirectories ? "Select this folder" : "Open") : label);
            Button negative = new Button(context, null, android.R.attr.borderlessButtonStyle);
            negative.setText("Cancel");
            negative.setOnClickListener(ignored -> { finish(cancellation()); dialog.dismiss(); });
            for (Button control : new Button[]{negative, positive}) {
                control.setMinWidth(0); control.setMinimumWidth(0); control.setTextSize(14);
                control.setMaxWidth(dp(148));
                actions.addView(control);
            }
            android.content.res.TypedArray colors = context.obtainStyledAttributes(new int[]{android.R.attr.colorBackground});
            android.graphics.drawable.GradientDrawable card = new android.graphics.drawable.GradientDrawable();
            card.setColor(colors.getColor(0, android.graphics.Color.DKGRAY)); colors.recycle();
            card.setCornerRadius(dp(4)); content.setBackground(card);
            pickerFrame = new android.widget.FrameLayout(activity);
            pickerFrame.addView(content, new android.widget.FrameLayout.LayoutParams(
                    ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));
            dialog = new android.app.Dialog(activity);
            dialog.requestWindowFeature(android.view.Window.FEATURE_NO_TITLE);
            dialog.setContentView(pickerFrame, new ViewGroup.LayoutParams(
                    ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));
            show();
            dialog.setOnKeyListener((ignored, key, event) -> {
                if (key != android.view.KeyEvent.KEYCODE_BACK || !selecting) return false;
                if (event.getAction() == android.view.KeyEvent.ACTION_UP) leaveSelection();
                return true;
            });
            android.view.Window pickerWindow = dialog.getWindow();
            pickerWindow.setBackgroundDrawable(new android.graphics.drawable.ColorDrawable(android.graphics.Color.TRANSPARENT));
            androidx.core.view.WindowCompat.setDecorFitsSystemWindows(pickerWindow, false);
            pickerWindow.addFlags(android.view.WindowManager.LayoutParams.FLAG_LAYOUT_IN_SCREEN);
            pickerWindow.setSoftInputMode((android.os.Build.VERSION.SDK_INT >= 30
                    ? android.view.WindowManager.LayoutParams.SOFT_INPUT_ADJUST_NOTHING
                    : android.view.WindowManager.LayoutParams.SOFT_INPUT_ADJUST_RESIZE)
                    | android.view.WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_HIDDEN);
            android.view.WindowManager.LayoutParams attrs = pickerWindow.getAttributes();
            attrs.width = ViewGroup.LayoutParams.MATCH_PARENT;
            attrs.height = ViewGroup.LayoutParams.MATCH_PARENT;
            attrs.x = 0; attrs.y = 0;
            if (android.os.Build.VERSION.SDK_INT >= 30) attrs.setFitInsetsTypes(0);
            pickerWindow.setAttributes(attrs);
            androidx.core.view.ViewCompat.setOnApplyWindowInsetsListener(pickerFrame, (view, insets) -> {
                fitPickerContent(insets); return insets;
            });
            fitPickerContent(androidx.core.view.ViewCompat.getRootWindowInsets(pickerFrame));
            androidx.core.view.ViewCompat.requestApplyInsets(pickerFrame);
            positive.setEnabled(false);
            positive.setOnClickListener(ignored -> select());
            if (saving) filename.addTextChangedListener(new android.text.TextWatcher() {
                @Override public void beforeTextChanged(CharSequence text, int start, int count, int after) {}
                @Override public void onTextChanged(CharSequence text, int start, int before, int count) {
                    positive.setEnabled(directory != null && text.length() != 0);
                }
                @Override public void afterTextChanged(android.text.Editable text) {}
            });
            // Apply after controls are attached, preserving the header/list/footer weights
            // and the separate safe/IME inset frame. No event listener is replaced.
            NativePickerStyle.panel(content, pickerStyles, "root");
            NativePickerStyle.panel(bookmarks, pickerStyles, "navigation");
            NativePickerStyle.panel(list, pickerStyles, "list");
            NativePickerStyle.panel(actions, pickerStyles, "actions");
            NativePickerStyle.decorate(heading, pickerStyles, "title");
            NativePickerStyle.decorate(status, pickerStyles, "status");
            NativePickerStyle.decorate(hidden, pickerStyles, "hidden");
            NativePickerStyle.control(heading, pickerStyles, "title");
            NativePickerStyle.control(location, pickerStyles, "path");
            if (filename != null) NativePickerStyle.control(filename, pickerStyles, "filename");
            NativePickerStyle.control(status, pickerStyles, "status");
            NativePickerStyle.control(hidden, pickerStyles, "hidden");
            NativePickerStyle.buttons(new Button[]{homeButton, sharedButton, upButton, go},
                    new String[]{"home", "shared", "up", "path-toggle"}, pickerStyles);
            int pathShadow = NativePickerStyle.buttons(new Button[]{navigateButton}, new String[]{"navigate"}, pickerStyles);
            View pathAction = NativePickerStyle.outer(navigateButton, pathRow);
            LinearLayout.LayoutParams pathParams = (LinearLayout.LayoutParams) pathAction.getLayoutParams();
            android.graphics.Rect pathMargin = NativeMenuStyle.margins(context,
                    NativePickerStyle.normal(navigateButton, pickerStyles, "navigate"));
            pathParams.width = dp(48) + pathShadow * 2 + pathMargin.left + pathMargin.right;
            pathAction.setLayoutParams(pathParams);
            pathRow.addOnLayoutChangeListener((view, left, top, right, bottom, oldLeft, oldTop, oldRight, oldBottom) -> {
                // Compare the actual border boxes, not the surrounding shadow host.
                int height = Math.max(location.getHeight(), navigateButton.getHeight());
                if (height > location.getMinimumHeight()) location.setMinimumHeight(height);
                if (height > navigateButton.getMinimumHeight()) navigateButton.setMinimumHeight(height);
            });
            actions.reserveShadowSpace(NativePickerStyle.buttons(new Button[]{negative, positive},
                    new String[]{"cancel", "accept"}, pickerStyles) > 0
                    || hidden.getParent() != actions || negative.getParent() != actions || positive.getParent() != actions);
            if (filters != null) NativePickerStyle.panel(filters, pickerStyles, "filter");
            // Decorate only after styling/inheritance and button grouping have
            // finished. Preserve the original outer layout weights and real Views.
            NativePickerStyle.decorate(bookmarks, pickerStyles, "navigation");
            NativePickerStyle.decorate(list, pickerStyles, "list");
            NativePickerStyle.decorate(actions, pickerStyles, "actions");
            NativePickerStyle.decorate(location, pickerStyles, "path");
            if (filename != null) NativePickerStyle.decorate(filename, pickerStyles, "filename");
            if (filters != null) NativePickerStyle.decorate(filters, pickerStyles, "filter");
            NativePickerStyle.decorate(content, pickerStyles, "root");
            String initial = settings.optString("defaultPath");
            // Initial type/canonical-path checks and private-home creation happen on the IO thread.
            load(initial.isEmpty() ? home : new File(initial).isAbsolute() ? new File(initial) : new File(home, initial));
        }
        void fitPickerContent(androidx.core.view.WindowInsetsCompat insets) {
            if (finished || pickerFrame == null) return;
            androidx.core.graphics.Insets safe = insets == null ? androidx.core.graphics.Insets.NONE : insets.getInsets(
                    androidx.core.view.WindowInsetsCompat.Type.systemBars()
                    | androidx.core.view.WindowInsetsCompat.Type.displayCutout());
            androidx.core.graphics.Insets ime = insets == null ? androidx.core.graphics.Insets.NONE
                    : insets.getInsets(androidx.core.view.WindowInsetsCompat.Type.ime());
            int margin = dp(10);
            pickerFrame.setPadding(Math.max(safe.left, ime.left) + margin,
                    safe.top + margin, Math.max(safe.right, ime.right) + margin,
                    Math.max(safe.bottom, ime.bottom) + margin);
        }
        boolean eligible(int position) {
            return directoryFlags.get(position) ? chooseDirectories : chooseFiles;
        }
        void toggle(int position) {
            if (!eligible(position)) { list.setItemChecked(position, false); return; }
            File file = entries.get(position);
            if (!selection.add(file)) selection.remove(file);
            list.setItemChecked(position, selection.contains(file));
            status.setText(selection.size() + " selected");
            positive.setEnabled(!selection.isEmpty());
        }
        void leaveSelection() {
            if (!selecting) return;
            selecting = false; selection.clear();
            if (selectionBack != null && android.os.Build.VERSION.SDK_INT >= 33) {
                dialog.getOnBackInvokedDispatcher().unregisterOnBackInvokedCallback(selectionBack);
                selectionBack = null;
            }
            list.clearChoices(); list.setChoiceMode(ListView.CHOICE_MODE_SINGLE);
            list.invalidateViews();
            selected = chooseDirectories ? directory : null;
            positive.setEnabled(selected != null);
            status.setText("Selection cleared — browse or long-press to select multiple");
        }
        ArrayList<Boolean> directoryFlags = new ArrayList<>();
        void countDirectory(File file, int position, ArrayList<CharSequence> names, int current) {
            if (finished || generation.get() != current || itemCounts.containsKey(file)
                    || pendingCounts.contains(file) || pendingCounts.size() >= 64) return;
            pendingCounts.add(file);
            sFiles.execute(() -> {
                NativePickerMetadata.Count count = NativePickerMetadata.count(file, () -> finished || generation.get() != current);
                if (count == null) return;
                ThreadUtils.postOnUiThread(() -> {
                    if (finished || generation.get() != current) return;
                    pendingCounts.remove(file); itemCounts.put(file, count);
                    CharSequence text = NativePickerMetadata.label(context, file, true, null, count);
                    names.set(position, text);
                    int child = position - list.getFirstVisiblePosition();
                    if (child >= 0 && child < list.getChildCount())
                        NativePickerStyle.rowText(list.getChildAt(child)).setText(text);
                    // A bounded queue can fill during measurement. Refill from
                    // current visible rows, without resetting adapter/selection.
                    int first = list.getFirstVisiblePosition();
                    for (int i = first; i < Math.min(entries.size(), first + list.getChildCount()); ++i)
                        if (directoryFlags.get(i)) countDirectory(entries.get(i), i, names, current);
                });
            });
        }
        void load(File requested) {
            if (finished) return;
            leaveSelection();
            final int current = generation.incrementAndGet();
            itemCounts.clear(); pendingCounts.clear();
            selected = null;
            positive.setEnabled(false);
            list.setEnabled(false); status.setText("Loading…");
            boolean showHidden = hidden.isChecked();
            JSONArray definitions = settings.optJSONArray("filters");
            JSONObject filter = definitions == null || filters == null ? null : definitions.optJSONObject(filters.getSelectedItemPosition());
            JSONArray extensions = filter == null ? null : filter.optJSONArray("extensions");
            ArrayList<String> accepted = new ArrayList<>();
            if (extensions != null) for (int i = 0; i < extensions.length(); i++) accepted.add(extensions.optString(i).toLowerCase(Locale.ROOT));
            sFiles.execute(() -> {
                if (finished || generation.get() != current) return;
                ArrayList<File> files = new ArrayList<>();
                HashMap<File, Boolean> dirs = new HashMap<>();
                HashMap<File, Long> sizes = new HashMap<>();
                File target = requested;
                String suggestedName = null;
                String error = null;
                boolean truncated = false;
                try {
                    Files.createDirectories(new File(activity.getFilesDir(), "home").toPath());
                    target = target.getCanonicalFile();
                    if (!target.isDirectory()) { suggestedName = target.getName(); target = target.getParentFile(); }
                    if (target == null || !target.isDirectory() || !target.canRead() || !target.canExecute())
                        throw new IOException("Directory is inaccessible; no storage permission is granted by this picker");
                    try (DirectoryStream<Path> stream = Files.newDirectoryStream(target.toPath())) {
                        int scanned = 0;
                        for (Path path : stream) {
                            if (finished || generation.get() != current) return;
                            if (++scanned > 4096) { truncated = true; break; }
                            File file = path.toFile();
                            if (!showHidden && file.getName().startsWith(".")) continue;
                            boolean isDirectory = file.isDirectory();
                            if (!isDirectory && (!chooseFiles || !file.isFile())) continue;
                            if (!isDirectory && (!matches(file.getName(), accepted)
                                    || !matchesBrowserAccept(file.getName(), settings.optJSONArray("browserAccept")))) continue;
                            files.add(file); dirs.put(file, isDirectory);
                            if (!isDirectory) sizes.put(file, NativePickerMetadata.size(file));
                        }
                    }
                    files.sort(Comparator.<File, Boolean>comparing(file -> !dirs.get(file))
                            .thenComparing(File::getName, String.CASE_INSENSITIVE_ORDER));
                } catch (IOException | RuntimeException failure) { error = failure.getMessage(); }
                File ready = target;
                String initialName = suggestedName;
                String failure = error;
                boolean limited = truncated;
                ThreadUtils.postOnUiThread(() -> {
                    if (finished || generation.get() != current) return;
                    entries = files; directoryFlags = new ArrayList<>();
                    ArrayList<CharSequence> names = new ArrayList<>();
                    for (File file : files) { boolean dir = dirs.get(file); directoryFlags.add(dir);
                        names.add(NativePickerMetadata.label(context, file, dir, sizes.get(file), null)); }
                    JSONObject pickerStyles = settings.optJSONObject("pickerStyles");
                    list.setAdapter(new ArrayAdapter<CharSequence>(context, android.R.layout.simple_list_item_activated_1, names) {
                        @Override public View getView(int position, View recycled, ViewGroup parent) {
                            String kind = directoryFlags.get(position) ? "directoryRow" : "fileRow";
                            // Reuse only rows with the same style identity; do not wrap state
                            // drawables again when ListView recycles a styled row.
                            View reusable = recycled != null && kind.equals(recycled.getTag()) ? recycled : null;
                            TextView row = (TextView) super.getView(position,
                                    reusable == null ? null : NativePickerStyle.rowText(reusable), parent);
                            if (reusable == null) {
                                NativePickerStyle.inherit(row, pickerStyles);
                                reusable = NativePickerStyle.row(row, pickerStyles, kind);
                                reusable.setTag(kind);
                            }
                            File file = files.get(position);
                            NativePickerIcons.bind(row, file.getName(), directoryFlags.get(position), pickerStyles);
                            if (directoryFlags.get(position)) countDirectory(file, position, names, current);
                            return reusable;
                        }
                    });
                    list.setChoiceMode(ListView.CHOICE_MODE_SINGLE); list.setEnabled(failure == null);
                    if (failure == null) {
                        directory = ready; location.setText(ready.getPath());
                        if (saving) {
                            if (initializeSaveName) {
                                initializeSaveName = false;
                                if (initialName != null) filename.setText(initialName);
                            }
                            positive.setEnabled(filename.getText().length() != 0);
                        }
                        if (chooseDirectories) {
                            selected = ready;
                            positive.setEnabled(true);
                        }
                    }
                    status.setText(failure != null ? failure : limited ? "Listing limited to first 4096 entries" : files.size() + (chooseDirectories ? " entries — select this folder or browse" : " entries — select a file"));
                });
            });
        }
        static boolean matchesBrowserAccept(String name, JSONArray types) {
            if (types == null || types.length() == 0) return true;
            String lower = name.toLowerCase(Locale.ROOT);
            int dot = lower.lastIndexOf('.');
            String mime = dot < 0 ? null : android.webkit.MimeTypeMap.getSingleton()
                    .getMimeTypeFromExtension(lower.substring(dot + 1));
            boolean hasType = false;
            for (int i = 0; i < types.length(); i++) {
                String type = types.optString(i).trim().toLowerCase(Locale.ROOT);
                if (type.isEmpty()) continue;
                hasType = true;
                if (type.equals("*/*") || (type.startsWith(".") && lower.endsWith(type))) return true;
                if (mime != null && (mime.equals(type) || (type.endsWith("/*")
                        && mime.startsWith(type.substring(0, type.length() - 1))))) return true;
            }
            return !hasType;
        }
        static boolean matches(String name, ArrayList<String> extensions) {
            if (extensions.isEmpty() || extensions.contains("*")) return true;
            String lower = name.toLowerCase(Locale.ROOT);
            for (String extension : extensions) if (lower.endsWith("." + extension)) return true;
            return false;
        }
        void save() {
            if (directory == null || finished) return;
            String name = filename.getText().toString();
            if (name.isEmpty() || name.equals(".") || name.equals("..") || name.indexOf('/') >= 0 || name.indexOf((char)0) >= 0) {
                status.setText("Enter a file name without directory separators"); return;
            }
            File parent = directory;
            int current = generation.incrementAndGet();
            positive.setEnabled(false);
            sFiles.execute(() -> {
                JSONObject result;
                boolean exists = false;
                try {
                    File target = new File(parent, name).getCanonicalFile();
                    File actualParent = target.getParentFile();
                    if (actualParent == null || !actualParent.isDirectory() || !actualParent.canWrite()
                            || !actualParent.canExecute() || (target.exists() && (!target.isFile() || !target.canWrite())))
                        throw new IOException("Destination is not writable");
                    exists = target.exists();
                    result = object("path", target.getPath());
                } catch (IOException | RuntimeException failure) { result = error(failure.toString()); }
                JSONObject ready = result;
                boolean confirm = exists && settings.optBoolean("confirmOverwrite");
                ThreadUtils.postOnUiThread(() -> {
                    if (finished || generation.get() != current) return;
                    positive.setEnabled(true);
                    if (ready.has("error")) { status.setText(ready.optString("error")); return; }
                    if (!confirm) { finish(ready); dialog.dismiss(); return; }
                    overwrite = new AlertDialog.Builder(context).setTitle("Replace file?")
                            .setMessage(ready.optString("path"))
                            .setPositiveButton("Replace", (ignored, which) -> {
                                if (!finished && generation.get() == current) { finish(ready); dialog.dismiss(); }
                            }).setNegativeButton("Cancel", null).create();
                    overwrite.setOwnerActivity(activity);
                    NativePickerStyle.showOverwrite(overwrite, settings.optJSONObject("overwriteStyles"));
                    SystemBarAppearance.apply(overwrite.getWindow());
                });
            });
        }
        void select() {
            if (saving) { save(); return; }
            ArrayList<File> chosen = selecting ? new ArrayList<>(selection) : new ArrayList<>();
            if (!selecting && selected != null) chosen.add(selected);
            if (chosen.isEmpty() || finished) return;
            int current = generation.incrementAndGet();
            positive.setEnabled(false);
            sFiles.execute(() -> {
                JSONObject result;
                try {
                    JSONArray paths = new JSONArray();
                    java.util.HashSet<String> unique = new java.util.HashSet<>();
                    for (File file : chosen) {
                        File actual = file.getCanonicalFile();
                        if (!((chooseFiles && actual.isFile()) || (chooseDirectories && actual.isDirectory() && actual.canExecute())) || !actual.canRead())
                            throw new IOException("Selected path is no longer accessible");
                        if (unique.add(actual.getPath())) paths.put(actual.getPath());
                    }
                    result = object("paths", paths);
                } catch (IOException | RuntimeException failure) { result = error(failure.getMessage()); }
                JSONObject ready = result;
                ThreadUtils.postOnUiThread(() -> {
                    if (finished || current != generation.get()) return;
                    finish(ready); dialog.dismiss();
                });
            });
        }
    }
}
