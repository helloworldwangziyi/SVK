#include "surface_layout.h"

#include <cmath>
#include <unordered_set>

namespace svk {
namespace {

bool finiteRect(const PixelRect& rect) {
    return std::isfinite(rect.x) && std::isfinite(rect.y) &&
        std::isfinite(rect.width) && std::isfinite(rect.height) &&
        rect.width >= 0.0f && rect.height >= 0.0f;
}

bool contained(const PixelRect& inner, const PixelRect& outer) {
    return inner.x >= outer.x && inner.y >= outer.y &&
        inner.x + inner.width <= outer.x + outer.width &&
        inner.y + inner.height <= outer.y + outer.height;
}

bool validFraction(const FractionRect& rect) {
    return std::isfinite(rect.x) && std::isfinite(rect.y) &&
        std::isfinite(rect.width) && std::isfinite(rect.height) &&
        rect.x >= 0.0f && rect.y >= 0.0f && rect.x <= 1.0f && rect.y <= 1.0f &&
        rect.width > 0.0f && rect.height > 0.0f &&
        rect.x + rect.width <= 1.0f && rect.y + rect.height <= 1.0f;
}

float roundedEdge(float origin, float extent, float fraction) {
    return std::round(origin + extent * fraction);
}

PixelRect resolveRect(const FractionRect& fraction, const PixelRect& area) {
    // 对边而不是宽高取整，保证相邻比例矩形共享同一条物理像素边界。
    const float left = roundedEdge(area.x, area.width, fraction.x);
    const float top = roundedEdge(area.y, area.height, fraction.y);
    const float right = roundedEdge(area.x, area.width, fraction.x + fraction.width);
    const float bottom = roundedEdge(area.y, area.height, fraction.y + fraction.height);
    return {left, top, right - left, bottom - top};
}

std::string escapeJson(const std::string& value) {
    std::string result;
    for (const unsigned char ch : value) {
        switch (ch) {
            case '"': result += "\\\""; break;
            case '\\': result += "\\\\"; break;
            case '\n': result += "\\n"; break;
            case '\r': result += "\\r"; break;
            case '\t': result += "\\t"; break;
            default:
                if (ch < 0x20) result += ' ';
                else result += static_cast<char>(ch);
        }
    }
    return result;
}

std::string number(float value) {
    return std::to_string(value);
}

std::string rectJson(const PixelRect& rect) {
    return "{\"x\":" + number(rect.x) + ",\"y\":" + number(rect.y) +
        ",\"width\":" + number(rect.width) + ",\"height\":" + number(rect.height) + "}";
}

} // namespace

SurfaceResult validateSurfaceSpecs(const std::vector<SurfaceSpec>& surfaces) {
    if (surfaces.empty()) return {SurfaceError::InvalidLayout};

    std::unordered_set<SurfaceId> ids;
    for (const auto& surface : surfaces) {
        if (!surface.surface.valid() || surface.surface.instanceGeneration != 0) {
            return {SurfaceError::InvalidArgument};
        }
        if (!ids.insert(surface.surface.id).second) return {SurfaceError::OwnershipConflict};
        if (surface.kind != SurfaceKind::Native && surface.kind != SurfaceKind::Web) {
            return {SurfaceError::InvalidArgument};
        }
        if (surface.kind == SurfaceKind::Web && surface.initialRequest.url.empty()) {
            return {SurfaceError::InvalidArgument};
        }
        if (surface.kind == SurfaceKind::Native && !surface.initialRequest.url.empty()) {
            return {SurfaceError::InvalidArgument};
        }
    }
    return {};
}

SurfaceResult validateSurfaceLayoutSpec(const SurfaceLayoutSpec& spec) {
    if (spec.items.empty()) return {SurfaceError::InvalidLayout};

    std::unordered_set<SurfaceId> ids;
    for (const auto& item : spec.items) {
        if (item.surfaceId == 0) return {SurfaceError::InvalidArgument};
        if (!ids.insert(item.surfaceId).second) return {SurfaceError::OwnershipConflict};
        if (!validFraction(item.bounds)) return {SurfaceError::InvalidLayout};
    }
    return {};
}

SurfaceLayoutResolution resolveSurfaceLayout(
    const std::vector<SurfaceSpec>& surfaces,
    const SurfaceLayoutSpec& intent,
    const SurfaceViewport& viewport,
    uint64_t revision) {
    if (const SurfaceResult valid = validateSurfaceSpecs(surfaces); !valid.ok()) {
        return {valid, {}};
    }
    if (const SurfaceResult valid = validateSurfaceLayoutSpec(intent); !valid.ok()) {
        return {valid, {}};
    }
    if (revision == 0 || !finiteRect(viewport.windowBounds) ||
        !finiteRect(viewport.safeContentBounds) ||
        viewport.windowBounds.width <= 0.0f || viewport.windowBounds.height <= 0.0f ||
        viewport.safeContentBounds.width <= 0.0f || viewport.safeContentBounds.height <= 0.0f ||
        !contained(viewport.safeContentBounds, viewport.windowBounds)) {
        return {{SurfaceError::InvalidLayout}, {}};
    }
    if (surfaces.size() != intent.items.size()) return {{SurfaceError::InvalidLayout}, {}};

    std::unordered_set<SurfaceId> layoutIds;
    for (const auto& item : intent.items) layoutIds.insert(item.surfaceId);
    for (const auto& surface : surfaces) {
        if (layoutIds.count(surface.surface.id) == 0) return {{SurfaceError::InvalidLayout}, {}};
    }

    SurfaceLayoutResolution resolution;
    resolution.layout.revision = revision;
    resolution.layout.viewportBounds = viewport.safeContentBounds;
    resolution.layout.items.reserve(intent.items.size());
    for (const auto& item : intent.items) {
        const PixelRect bounds = resolveRect(item.bounds, viewport.safeContentBounds);
        resolution.layout.items.push_back(ResolvedSurfaceLayoutItem{
            item.surfaceId,
            SurfacePlacement{bounds, bounds, item.visible, item.interactive},
        });
    }
    return resolution;
}

std::string surfaceSpecsToJson(const std::vector<SurfaceSpec>& surfaces) {
    std::string json = "{\"schemaVersion\":1,\"surfaces\":[";
    for (size_t index = 0; index < surfaces.size(); ++index) {
        const auto& surface = surfaces[index];
        if (index != 0) json += ',';
        json += "{\"surfaceId\":" + std::to_string(surface.surface.id) +
            ",\"kind\":\"" + (surface.kind == SurfaceKind::Web ? "web" : "native") + "\"";
        if (surface.kind == SurfaceKind::Web) {
            json += ",\"initialUrl\":\"" + escapeJson(surface.initialRequest.url) + "\"";
        } else {
            json += ",\"contentId\":" + std::to_string(surface.contentId);
        }
        json += "}";
    }
    return json + "]}";
}

std::string resolvedSurfaceLayoutToJson(const ResolvedSurfaceLayout& layout) {
    std::string json = "{\"schemaVersion\":1,\"revision\":" +
        std::to_string(layout.revision) + ",\"viewportBounds\":" +
        rectJson(layout.viewportBounds) + ",\"items\":[";
    for (size_t index = 0; index < layout.items.size(); ++index) {
        const auto& item = layout.items[index];
        if (index != 0) json += ',';
        json += "{\"surfaceId\":" + std::to_string(item.surfaceId) +
            ",\"bounds\":" + rectJson(item.placement.bounds) +
            ",\"clip\":" + rectJson(item.placement.clip) +
            ",\"visible\":" + (item.placement.visible ? "true" : "false") +
            ",\"interactive\":" + (item.placement.interactive ? "true" : "false") + "}";
    }
    return json + "]}";
}

} // namespace svk
