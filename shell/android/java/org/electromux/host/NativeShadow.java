// Copyright (c) 2026 Electromux contributors. MIT license.
package org.electromux.host;

import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.ColorFilter;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.PorterDuff;
import android.graphics.PorterDuffXfermode;
import android.graphics.Rect;
import android.graphics.RectF;
import android.graphics.drawable.Drawable;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.LayerDrawable;
import org.json.JSONException;
import org.json.JSONObject;

/** Cached outer rounded-box shadow. The hosting native View stays GPU-rendered. */
final class NativeShadow extends Drawable {
    private JSONObject shadow;
    private float radius;
    private final float density;
    private final Rect insets;
    private int color;
    private Bitmap bitmap;
    private final Paint bitmapPaint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private boolean dirty = true;
    private int alpha = 255;

    NativeShadow(float density, int inset) { this(density, new Rect(inset, inset, inset, inset)); }
    NativeShadow(float density, Rect insets) { this.density = density; this.insets = new Rect(insets); }

    private static final android.util.LruCache<Float, Integer> BLUR_OUTSETS = new android.util.LruCache<>(16);

    private static int blurOutset(float blur) {
        if (blur <= 0) return 0;
        Integer cached = BLUR_OUTSETS.get(blur);
        if (cached != null) return cached;
        // Ask the same Android mask filter used by render() for its kernel bounds.
        // The probe is never submitted to RenderThread, so it can be recycled.
        // Extreme sizes keep a conservative fallback instead of allocating an
        // unbounded probe. Ordinary menu shadows use the measured kernel extent.
        int result = (int) Math.ceil(blur * 2);
        if (blur <= 1024) {
            Bitmap probe = Bitmap.createBitmap(1, 1, Bitmap.Config.ALPHA_8);
            Bitmap mask = null;
            try {
                probe.eraseColor(0xff000000);
                Paint paint = new Paint();
                paint.setMaskFilter(new android.graphics.BlurMaskFilter(blur / 2,
                        android.graphics.BlurMaskFilter.Blur.NORMAL));
                int[] offset = new int[2];
                mask = probe.extractAlpha(paint, offset);
                result = Math.max(Math.max(-offset[0], -offset[1]),
                        Math.max(offset[0] + mask.getWidth() - 1, offset[1] + mask.getHeight() - 1));
            } finally { if (mask != null) mask.recycle(); probe.recycle(); }
        }
        BLUR_OUTSETS.put(blur, result);
        return result;
    }

    /** Physical pixels outside each border edge; unrelated to CSS margin/padding. */
    static Rect envelope(JSONObject style, float density) {
        JSONObject shadow = style == null ? null : style.optJSONObject("shadow");
        if (shadow == null || shadow.optBoolean("none") || (shadow.has("color") && (shadow.optLong("color") >>> 24) == 0))
            return new Rect();
        float reach = blurOutset((float) shadow.optDouble("blur", 0) * density)
                + (float) shadow.optDouble("spread", 0) * density;
        float x = (float) shadow.optDouble("x", 0) * density;
        float y = (float) shadow.optDouble("y", 0) * density;
        return new Rect((int) Math.ceil(Math.max(0, reach - x)), (int) Math.ceil(Math.max(0, reach - y)),
                (int) Math.ceil(Math.max(0, reach + x)), (int) Math.ceil(Math.max(0, reach + y)));
    }

    /** Constrain each axis proportionally, retaining room for usable native content. */
    static void constrain(Rect insets, int horizontal, int vertical) {
        int width = insets.left + insets.right;
        int height = insets.top + insets.bottom;
        if (width > horizontal) {
            insets.left = DialogGeometry.leadingShare(insets.left, width, Math.max(0, horizontal));
            insets.right = Math.max(0, horizontal) - insets.left;
        }
        if (height > vertical) {
            insets.top = DialogGeometry.leadingShare(insets.top, height, Math.max(0, vertical));
            insets.bottom = Math.max(0, vertical) - insets.top;
        }
    }

    static int extent(JSONObject style, float density) {
        JSONObject shadow = style == null ? null : style.optJSONObject("shadow");
        if (shadow == null || shadow.optBoolean("none")) return 0;
        return (int) Math.ceil((Math.max(Math.abs(shadow.optDouble("x")), Math.abs(shadow.optDouble("y")))
                + shadow.optDouble("blur") * 2 + Math.max(0, shadow.optDouble("spread")) + 2) * density);
    }

    /** Background shadow with an explicit, noninteractive layout envelope. */
    static Drawable surface(JSONObject style, Drawable shape, float density, int inset, int currentColor) {
        return surface(style, shape, density, new Rect(inset, inset, inset, inset), currentColor);
    }
    static Drawable surface(JSONObject style, Drawable shape, float density, Rect allowance, int currentColor) {
        if (style == null || !style.has("shadow")) return shape;
        final Rect insets = new Rect(allowance);
        JSONObject caster = style;
        if (!style.has("radius") && shape instanceof GradientDrawable) {
            try {
                caster = new JSONObject(style.toString());
                float radius = ((GradientDrawable) shape).getCornerRadius();
                caster.put("radius", Float.isFinite(radius) && Float.isFinite(density) && density > 0
                        ? Math.max(0, radius) / density : 0);
            } catch (JSONException invalid) { throw new IllegalArgumentException(invalid); }
        }
        NativeShadow shadow = new NativeShadow(density, insets);
        shadow.configure(caster, style.has("color") ? (int) style.optLong("color") : currentColor);
        LayerDrawable layers = new LayerDrawable(new Drawable[]{shadow, shape}) {
            @Override public boolean getPadding(Rect rect) { rect.set(insets); return (insets.left | insets.top | insets.right | insets.bottom) != 0; }
        };
        layers.setLayerInset(1, insets.left, insets.top, insets.right, insets.bottom);
        return layers;
    }

    void configure(JSONObject style, int currentColor) {
        JSONObject next = style == null ? null : style.optJSONObject("shadow");
        float nextRadius = style == null ? 0 : (float) style.optDouble("radius", 0) * density;
        int nextColor = next != null && next.has("color") ? (int) next.optLong("color") : currentColor;
        if (shadow == next && radius == nextRadius && color == nextColor) return;
        shadow = next; radius = nextRadius; color = nextColor;
        dirty = true;
        invalidateSelf();
    }

    @Override protected void onBoundsChange(Rect bounds) { dirty = true; }

    private void render() {
        dirty = false;
        bitmap = null; // Do not recycle: RenderThread may still hold the previous bitmap.
        Rect bounds = getBounds();
        if (shadow == null || shadow.optBoolean("none") || (color >>> 24) == 0) return;
        int width = bounds.width();
        int height = bounds.height();
        // A shadow must never turn an unusual native size into an unbounded allocation.
        if (width <= 0 || height <= 0 || width > 4096 || height > 4096
                || (long) width * height > 4L * 1024 * 1024) return;
        bitmap = Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888);
        Canvas canvas = new Canvas(bitmap);
        float spread = (float) shadow.optDouble("spread") * density;
        RectF box = new RectF(insets.left, insets.top, width - insets.right, height - insets.bottom);
        RectF caster = new RectF(box);
        caster.inset(-spread, -spread);
        if (caster.width() <= 0 || caster.height() <= 0) return;
        float casterRadius = Math.max(0, radius + spread);
        Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
        paint.setColor(color);
        float blur = (float) shadow.optDouble("blur") * density;
        float x = (float) shadow.optDouble("x") * density;
        float y = (float) shadow.optDouble("y") * density;
        if (blur > 0) paint.setMaskFilter(new android.graphics.BlurMaskFilter(
                blur / 2, android.graphics.BlurMaskFilter.Blur.NORMAL));
        caster.offset(x, y);
        canvas.drawRoundRect(caster, casterRadius, casterRadius, paint);
        paint.setMaskFilter(null);
        // Outer shadows never paint inside the original border box, including
        // transparent surfaces and zero/negative spread.
        Path interior = new Path();
        interior.addRoundRect(box, radius, radius, Path.Direction.CW);
        paint.clearShadowLayer();
        paint.setXfermode(new PorterDuffXfermode(PorterDuff.Mode.CLEAR));
        canvas.drawPath(interior, paint);
    }

    @Override public void draw(Canvas canvas) {
        if (dirty) render();
        if (bitmap != null) canvas.drawBitmap(bitmap, null, getBounds(), bitmapPaint);
    }
    @Override public void setAlpha(int value) { alpha = value; bitmapPaint.setAlpha(alpha); invalidateSelf(); }
    @Override public void setColorFilter(ColorFilter filter) { bitmapPaint.setColorFilter(filter); invalidateSelf(); }
    @SuppressWarnings("deprecation")
    @Override public int getOpacity() { return android.graphics.PixelFormat.TRANSLUCENT; }
}
