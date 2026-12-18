// Copyright (c) 2026 Electromux contributors. MIT license.
package org.electromux.host;

import static org.junit.Assert.assertEquals;
import static org.junit.Assert.assertTrue;
import org.junit.Test;

public class DialogGeometryTest {
    @Test public void shortMessageKeepsPreferredWidthAndCentersInRemainingSpace() {
        DialogGeometry x = DialogGeometry.horizontal(800, 200, 2, 24, 20, 80);
        assertEquals(200, x.contentSize(800, 200));
        assertEquals(-30, x.centerOffset());
        assertEquals(30, DialogGeometry.horizontal(800, 200, 2, 24, 80, 20).centerOffset());
    }

    @Test public void oversizedMarginsProtectContentAndDecorAtEachDensity() {
        for (float density : new float[]{1f, 1.5f, 1.9125f, 3f}) {
            int frame = Math.round(360 * density);
            int floor = Math.round(240 * density) + 12;
            DialogGeometry x = DialogGeometry.horizontal(frame, frame, density, 12, 512, 256);
            assertEquals(floor, x.contentSize(frame, frame));
            assertEquals(frame - floor, x.before + x.after);
            assertTrue(Math.abs(x.before - 2 * x.after) <= 2);
        }
    }

    @Test public void narrowViewportKeepsAllAvailableContent() {
        DialogGeometry x = DialogGeometry.horizontal(180, 180, 2, 24, 200, 100);
        assertEquals(180, x.contentSize(180, 180));
        assertEquals(0, x.centerOffset());
    }

    @Test public void verticalClearanceYieldsToWrappedContent() {
        assertEquals(60, DialogGeometry.vertical(500, 200, 150, 30).centerOffset());
        assertEquals(20, DialogGeometry.vertical(500, 440, 150, 30).centerOffset());
        assertEquals(0, DialogGeometry.vertical(500, 500, 150, 30).centerOffset());
    }

    @Test public void zeroAndOnePixelBudgetsConserveClearance() {
        DialogGeometry none = DialogGeometry.constrain(0, 0, 0);
        assertEquals(0, none.before + none.after);
        DialogGeometry one = DialogGeometry.constrain(8, 8, 1);
        assertEquals(1, one.before);
        assertEquals(0, one.after);
        assertEquals(0, one.centerOffset());
    }
}
