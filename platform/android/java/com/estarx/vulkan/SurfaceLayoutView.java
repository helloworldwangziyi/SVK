package com.estarx.vulkan;

import android.content.Context;
import android.util.Log;
import android.widget.FrameLayout;

import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

import java.util.ArrayList;
import java.util.List;

/** 独立 Surface 布局容器：成员由 SurfaceHost 拥有，本类只应用同一 revision 的请求几何。 */
public final class SurfaceLayoutView extends FrameLayout {
    private static final String TAG = "SVK-SurfaceLayout";

    private final ArrayList<PlatformSurface> surfaces = new ArrayList<>();
    private int contentWidth;
    private int contentHeight;
    private long layoutRevision;
    private String resolvedLayout;
    private boolean closed;

    public SurfaceLayoutView(Context context, List<PlatformSurface> members) {
        super(context);
        for (PlatformSurface surface : members) {
            surfaces.add(surface);
            if (surface instanceof WebSurface) {
                ((WebSurface) surface).setScrollControlledByLayout(false);
            }
            surface.view().setTag("surface_id_" + surface.ref().id);
            addView(surface.view(), new LayoutParams(0, 0));
            surface.mount();
        }
    }

    @Override
    protected void onMeasure(int widthMeasureSpec, int heightMeasureSpec) {
        final int width = MeasureSpec.getSize(widthMeasureSpec);
        final int height = MeasureSpec.getSize(heightMeasureSpec);
        if (width > 0 && height > 0
                && (width != contentWidth || height != contentHeight || resolvedLayout == null)) {
            contentWidth = width;
            contentHeight = height;
            resolveLayout(width, height);
        }
        // 协议位置必须在子 View 测量前应用；onSizeChanged 时已经错过本轮测量。
        super.onMeasure(widthMeasureSpec, heightMeasureSpec);
    }

    private void resolveLayout(int width, int height) {
        if (closed || width <= 0 || height <= 0) return;
        final long revision = ++layoutRevision;
        Log.i(TAG, "event=layout_resolve_start revision=" + revision
                + " width=" + width + " height=" + height + " surface_count=" + surfaces.size());
        final String nextLayout = NativeBridge.nativeResolveSurfaceLayout(width, height, revision);
        if (nextLayout == null) {
            Log.w(TAG, "event=layout_failed reason=resolve_returned_null revision=" + revision);
            return;
        }
        try {
            final JSONObject root = new JSONObject(nextLayout);
            if (root.getLong("revision") != revision) {
                throw new IllegalStateException("Stale surface layout revision");
            }
            final JSONArray items = root.getJSONArray("items");
            for (int index = 0; index < items.length(); ++index) {
                final JSONObject item = items.getJSONObject(index);
                final PlatformSurface surface = findSurface(item.getLong("surfaceId"));
                final JSONObject bounds = item.getJSONObject("bounds");
                final SurfaceResult result = surface.setPlacement(new SurfacePlacement(
                        (float) bounds.getDouble("x"), (float) bounds.getDouble("y"),
                        (float) bounds.getDouble("width"), (float) bounds.getDouble("height"),
                        item.getBoolean("visible"), item.getBoolean("interactive")));
                if (!result.ok()) {
                    throw new IllegalStateException("Layout apply failed: " + result.error);
                }
            }
            resolvedLayout = nextLayout;
            Log.d(TAG, "event=layout_resolved revision=" + revision
                    + " surface_count=" + items.length() + " width=" + width + " height=" + height);
        } catch (JSONException error) {
            throw new IllegalStateException("Invalid resolved surface layout", error);
        }
    }

    private PlatformSurface findSurface(long surfaceId) {
        for (PlatformSurface surface : surfaces) {
            if (surface.ref().id == surfaceId) return surface;
        }
        throw new IllegalStateException("Unknown surface " + surfaceId);
    }

    public String resolvedLayoutJson() {
        return resolvedLayout;
    }

    public void suspend() {
        if (closed) return;
        for (PlatformSurface surface : surfaces) surface.suspend();
    }

    public void resume() {
        if (closed) return;
        for (PlatformSurface surface : surfaces) surface.resume();
    }

    /** 只停止布局写入；成员最终由 SurfaceHost 关闭，避免容器与宿主重复销毁。 */
    public void close() {
        closed = true;
    }
}
