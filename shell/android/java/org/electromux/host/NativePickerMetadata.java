// Copyright (c) 2026 Electromux contributors. MIT license.
package org.electromux.host;

import android.content.Context;
import android.graphics.Typeface;
import android.os.Looper;
import android.text.SpannableString;
import android.text.Spanned;
import android.text.TextPaint;
import android.text.style.MetricAffectingSpan;
import java.io.File;
import java.io.IOException;
import java.nio.file.DirectoryStream;
import java.nio.file.Files;
import java.nio.file.Path;
import java.text.NumberFormat;
import java.util.Iterator;
import java.util.function.BooleanSupplier;

/** Bounded immediate metadata; filesystem operations are never performed by a row. */
final class NativePickerMetadata {
    static final int COUNT_LIMIT = 1000;
    private NativePickerMetadata() {}
    static final class Count {
        final int value;
        final boolean limited;
        final boolean unavailable;
        Count(int value, boolean limited, boolean unavailable) {
            this.value = value; this.limited = limited; this.unavailable = unavailable;
        }
    }
    private static void background() {
        if (Looper.getMainLooper() != null && Looper.myLooper() == Looper.getMainLooper())
            throw new IllegalStateException("Picker filesystem metadata must run off the UI thread");
    }
    static Long size(File file) {
        background();
        try { return Files.size(file.toPath()); }
        catch (IOException | SecurityException failure) { return null; }
    }
    static Count count(File directory, BooleanSupplier canceled) {
        background();
        if (canceled.getAsBoolean()) return null;
        long start = System.nanoTime();
        int count = 0;
        try (DirectoryStream<Path> stream = Files.newDirectoryStream(directory.toPath())) {
            Iterator<Path> iterator = stream.iterator();
            while (iterator.hasNext()) {
                if (canceled.getAsBoolean()) return null;
                if (count >= COUNT_LIMIT || (count > 0 && System.nanoTime() - start >= 25_000_000L))
                    return new Count(count, true, false);
                iterator.next(); count++;
            }
            return new Count(count, false, false);
        } catch (IOException | java.nio.file.DirectoryIteratorException | SecurityException failure) { return new Count(0, false, true); }
    }
    private static final class Secondary extends MetricAffectingSpan {
        private void metrics(TextPaint paint) {
            paint.setTextSize(paint.getTextSize() * .8f);
            paint.setTypeface(Typeface.create(paint.getTypeface(), Typeface.NORMAL));
        }
        @Override public void updateMeasureState(TextPaint paint) { metrics(paint); }
        @Override public void updateDrawState(TextPaint paint) { metrics(paint); paint.setAlpha(Math.round(paint.getAlpha() * .72f)); }
    }
    static CharSequence label(Context context, File file, boolean directory, Long size, Count count) {
        String detail;
        if (directory) {
            if (count == null) detail = "Counting…";
            else if (count.unavailable) detail = "Count unavailable";
            else {
                String number = NumberFormat.getIntegerInstance(context.getResources().getConfiguration().getLocales().get(0)).format(count.value);
                detail = number + (count.limited ? "+ items" : count.value == 1 ? " item" : " items");
            }
        } else detail = size == null ? "Size unavailable" : android.text.format.Formatter.formatShortFileSize(context, size);
        String name = file.getName();
        SpannableString value = new SpannableString(name + "\n" + detail);
        value.setSpan(new Secondary(), name.length() + 1, value.length(), Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
        return value;
    }
}
