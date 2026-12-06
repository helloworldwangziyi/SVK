package com.estarx.vulkan;

import android.app.Activity;
import android.util.Log;
import android.view.View;

import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

import java.util.ArrayList;

/** 通用 Android 布局宿主：创建 C++ 声明的成员并拥有其完整生命周期。 */
public final class SurfaceHost {
    private final long hostId;
    private final SurfaceFactory factory;
    private final ArrayList<PlatformSurface> members = new ArrayList<>();
    private SurfaceLayoutView layout;
    private boolean closed;

    public SurfaceHost(Activity activity) {
        hostId = NativeBridge.nativeCreateHost();
        factory = new SurfaceFactory(activity, hostId);
        try {
            final JSONArray configs = new JSONObject(
                    NativeBridge.nativeGetSurfaceSpecs()).getJSONArray("surfaces");
            for (int index = 0; index < configs.length(); ++index) {
                members.add(factory.createConfiguredSurface(configs.getJSONObject(index)));
            }
            Log.i("SVK-SurfaceLayout", "event=surface_specs_created count=" + members.size());
            layout = new SurfaceLayoutView(activity, members);
        } catch (JSONException | RuntimeException error) {
            close();
            throw new IllegalStateException("Invalid surface layout scene", error);
        }
    }

    public View rootView() {
        if (layout == null) throw new IllegalStateException("host is not ready");
        return layout;
    }

    public String resolvedLayoutJson() {
        if (layout == null) throw new IllegalStateException("host is not ready");
        return layout.resolvedLayoutJson();
    }

    public void suspend() {
        if (!closed && layout != null) layout.suspend();
    }

    public void resume() {
        if (!closed && layout != null) layout.resume();
    }

    public void close() {
        if (closed) return;
        closed = true;
        if (layout != null) layout.close();
        for (PlatformSurface member : members) member.close();
        members.clear();
        NativeBridge.nativeDestroyHost(hostId);
    }
}
