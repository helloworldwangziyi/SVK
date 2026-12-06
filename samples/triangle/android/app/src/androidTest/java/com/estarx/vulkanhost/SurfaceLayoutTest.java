package com.estarx.vulkanhost;

import android.test.ActivityInstrumentationTestCase2;
import android.view.View;
import android.view.ViewGroup;
import android.webkit.WebView;

import com.estarx.vulkan.VulkanSurfaceView;

import java.util.concurrent.atomic.AtomicBoolean;
import java.util.concurrent.atomic.AtomicReference;

public final class SurfaceLayoutTest extends ActivityInstrumentationTestCase2<MainActivity> {
    public SurfaceLayoutTest() {
        super(MainActivity.class);
    }

    public void testSurfaceBoundsMatchFractionIntent() throws Throwable {
        final MainActivity activity = getActivity();
        waitForLayout(activity);
        runTestOnUiThread(() -> {
            final View header = findSurface(activity, 1);
            final View left = findSurface(activity, 2);
            final View right = findSurface(activity, 3);
            assertTrue(header instanceof VulkanSurfaceView);
            assertTrue(left instanceof WebView);
            assertTrue(right instanceof WebView);

            final ViewGroup host = (ViewGroup) header.getParent();
            final int width = host.getWidth();
            final int height = host.getHeight();
            final int headerBottom = Math.round(height * 0.25f);
            final int middle = Math.round(width * 0.5f);

            assertBounds(header, 0, 0, width, headerBottom);
            assertBounds(left, 0, headerBottom, middle, height - headerBottom);
            assertBounds(right, middle, headerBottom, width - middle, height - headerBottom);
        });
    }

    private void waitForLayout(MainActivity activity) throws Throwable {
        for (int attempt = 0; attempt < 50; ++attempt) {
            final AtomicBoolean ready = new AtomicBoolean();
            runTestOnUiThread(() -> {
                final View header = findSurface(activity, 1);
                final View left = findSurface(activity, 2);
                final View right = findSurface(activity, 3);
                ready.set(header.getWidth() > 0 && header.getHeight() > 0
                        && left.getWidth() > 0 && left.getHeight() > 0
                        && right.getWidth() > 0 && right.getHeight() > 0);
            });
            if (ready.get()) return;
            Thread.sleep(100);
        }
        final AtomicReference<String> debug = new AtomicReference<>();
        runTestOnUiThread(() -> {
            final View header = findSurface(activity, 1);
            final View left = findSurface(activity, 2);
            final View right = findSurface(activity, 3);
            debug.set("resolved=" + activity.resolvedLayoutJson()
                    + " header=" + boundsText(header)
                    + " left=" + boundsText(left)
                    + " right=" + boundsText(right));
        });
        fail("Surface layout did not become ready: " + debug.get());
    }

    private static View findSurface(MainActivity activity, long surfaceId) {
        final View result = activity.findViewById(android.R.id.content)
                .findViewWithTag("surface_id_" + surfaceId);
        assertNotNull(result);
        return result;
    }

    private static String boundsText(View view) {
        return "[" + view.getLeft() + "," + view.getTop() + ","
                + view.getWidth() + "," + view.getHeight() + "]";
    }

    private static void assertBounds(View view, int x, int y, int width, int height) {
        assertEquals(x, view.getLeft());
        assertEquals(y, view.getTop());
        assertEquals(width, view.getWidth());
        assertEquals(height, view.getHeight());
    }
}
