// Copyright (c) 2026 Electromux contributors. MIT license.
package org.electromux.host;

import android.content.res.ColorStateList;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Rect;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.RippleDrawable;
import org.json.JSONObject;

/** Runs with app_process; no Activity, UI input, app state or hidden API access. */
public final class NativeTransitionDrawableTest {
    private static JSONObject shadow(double x, double y, double blur, double spread) throws Exception {
        return new JSONObject().put("radius", 6).put("shadow", new JSONObject().put("x", x).put("y", y)
                .put("blur", blur).put("spread", spread).put("color", 0xff000000L));
    }
    private static void compareShadow(JSONObject style) {
        Rect envelope = NativeShadow.envelope(style, 1);
        int generous = NativeShadow.extent(style, 1) + 16;
        Bitmap reference = Bitmap.createBitmap(100 + 2 * generous, 60 + 2 * generous, Bitmap.Config.ARGB_8888);
        Bitmap tight = Bitmap.createBitmap(100 + envelope.left + envelope.right,
                60 + envelope.top + envelope.bottom, Bitmap.Config.ARGB_8888);
        NativeShadow old = new NativeShadow(1, generous);
        old.configure(style, 0xff000000);
        old.setBounds(0, 0, reference.getWidth(), reference.getHeight());
        old.draw(new Canvas(reference));
        NativeShadow measured = new NativeShadow(1, envelope);
        measured.configure(style, 0xff000000);
        measured.setBounds(0, 0, tight.getWidth(), tight.getHeight());
        measured.draw(new Canvas(tight));
        for (int y = 0; y < reference.getHeight(); ++y) for (int x = 0; x < reference.getWidth(); ++x) {
            int tx = x - generous + envelope.left;
            int ty = y - generous + envelope.top;
            int expected = reference.getPixel(x, y);
            int actual = tx >= 0 && ty >= 0 && tx < tight.getWidth() && ty < tight.getHeight() ? tight.getPixel(tx, ty) : 0;
            if (actual != expected) throw new AssertionError("Shadow clipping/alignment at " + x + "," + y + " envelope=" + envelope);
        }
        reference.recycle();
        tight.recycle();
    }
    public static void main(String[] args) throws Exception {
        JSONObject colors = new JSONObject().put("background", 0xff123456L);
        ColorStateList ink = ColorStateList.valueOf(0x33000000);
        RippleDrawable empty = new RippleDrawable(ink, null, null);
        if (empty.getNumberOfLayers() != 0) throw new AssertionError("Expected empty ripple");
        NativeTransition.colors(empty, colors, 1);
        GradientDrawable mask = new GradientDrawable();
        mask.setColor(0xffffffff);
        NativeTransition.colors(new RippleDrawable(ink, null, mask), colors, 1);
        if (mask.getColor().getDefaultColor() != 0xffffffff) throw new AssertionError("Mask was recolored");
        GradientDrawable shape = new GradientDrawable();
        shape.setColor(0xff000000);
        NativeTransition.colors(new RippleDrawable(ink, shape, mask), colors, 1);
        if (shape.getColor().getDefaultColor() != 0xff123456) throw new AssertionError("Content not recolored");
        if (mask.getColor().getDefaultColor() != 0xffffffff) throw new AssertionError("Content test changed mask");
        NativeTransition.colors(shape, new JSONObject().put("background", 0xffabcdefL), 1);
        if (shape.getColor().getDefaultColor() != 0xffabcdef) throw new AssertionError("Direct shape not recolored");
        NativeTransition.colors(null, colors, 1);
        JSONObject shadow = new JSONObject().put("shadow", new JSONObject()
                .put("x", 0).put("y", 2).put("blur", 3).put("spread", 0).put("color", 0x66000000));
        GradientDrawable unspecified = new GradientDrawable();
        unspecified.setCornerRadius(Float.NaN);
        NativeShadow.surface(shadow, unspecified, 1, 8, 0xff000000);
        NativeShadow.surface(shadow, new GradientDrawable(), 1, 8, 0xff000000);
        GradientDrawable rounded = new GradientDrawable();
        rounded.setCornerRadius(12);
        NativeShadow.surface(shadow, rounded, 2, 8, 0xff000000);
        Rect centered = NativeShadow.envelope(shadow(0, 0, 6, 0), 1);
        if (centered.left != centered.right || centered.top != centered.bottom || centered.left <= 0
                || centered.left >= NativeShadow.extent(shadow(0, 0, 6, 0), 1)) throw new AssertionError("Blur clearance not tightened");
        if (!NativeShadow.envelope(shadow(8, 12, 0, 0), 1).equals(new Rect(0, 0, 8, 12))) throw new AssertionError("Positive offset not asymmetric");
        if (!NativeShadow.envelope(shadow(-8, -12, 0, 0), 1).equals(new Rect(8, 12, 0, 0))) throw new AssertionError("Negative offset not asymmetric");
        Rect constrained = new Rect(10, 2, 30, 6);
        NativeShadow.constrain(constrained, 20, 4);
        if (!constrained.equals(new Rect(5, 1, 15, 3))) throw new AssertionError("Insets lost proportions");
        for (JSONObject sample : new JSONObject[]{shadow(0,0,6,0), shadow(0,8,4,0), shadow(-7,-3,3,1),
                shadow(8,12,0,0), shadow(-8,-12,0,0), shadow(2,3,5,-2), shadow(.5,1.5,2.5,.5)}) compareShadow(sample);
        System.out.println("Native shadow envelopes: PASS (per-edge bounds, proportional constraint, seven pixel comparisons)");
        System.out.println("Native shadow surfaces: PASS (NaN/default/rounded radius)");
        System.out.println("Native transition drawables: PASS (empty, mask-only, content+mask, direct, null)");
    }
}
