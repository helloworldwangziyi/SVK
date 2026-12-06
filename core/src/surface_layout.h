#pragma once

#include "web_surface.h"

#include <cstdint>
#include <string>
#include <vector>

namespace svk {

enum class SurfaceKind { Native, Web };

// 创建声明只描述稳定成员，instanceGeneration 由平台分配，Sample 必须填 0。
struct SurfaceSpec {
    SurfaceRef surface;
    SurfaceKind kind = SurfaceKind::Native;
    NativeContentId contentId = 0;
    WebRequest initialRequest;
};

// 比例矩形相对于本次解析选定的安全内容区，四项分别为 x、y、宽、高比例。
struct FractionRect {
    float x = 0.0f;
    float y = 0.0f;
    float width = 1.0f;
    float height = 1.0f;
};

struct SurfaceLayoutItem {
    SurfaceId surfaceId = 0;
    FractionRect bounds;
    bool visible = true;
    bool interactive = true;
};

// 布局意图只引用稳定 ID，不重复携带 URL、contentId 或平台对象。
struct SurfaceLayoutSpec {
    std::vector<SurfaceLayoutItem> items;
};

// 平台负责提供同一坐标系下的窗口与实测安全内容区，单位均为物理像素。
struct SurfaceViewport {
    PixelRect windowBounds;
    PixelRect safeContentBounds;
};

struct ResolvedSurfaceLayoutItem {
    SurfaceId surfaceId = 0;
    SurfacePlacement placement;
};

// 解析结果是某次 viewport 与 revision 下的请求几何，不是平台最终测量或合成证明。
struct ResolvedSurfaceLayout {
    uint64_t revision = 0;
    PixelRect viewportBounds;
    std::vector<ResolvedSurfaceLayoutItem> items;
};

struct SurfaceLayoutResolution {
    SurfaceResult result;
    ResolvedSurfaceLayout layout;
};

SurfaceResult validateSurfaceSpecs(const std::vector<SurfaceSpec>& surfaces);
SurfaceResult validateSurfaceLayoutSpec(const SurfaceLayoutSpec& spec);

// 先完整校验创建集合、布局引用和视口，再一次性生成结果；失败时 layout 为空。
// 第一版 clip 等于 bounds，不包含内容测量、滚动、分页或动画状态。
SurfaceLayoutResolution resolveSurfaceLayout(
    const std::vector<SurfaceSpec>& surfaces,
    const SurfaceLayoutSpec& intent,
    const SurfaceViewport& viewport,
    uint64_t revision);

// 由 Sample 实现。创建集合与布局意图都是类型化 C++ 数据，JSON 仅用于平台桥接。
std::vector<SurfaceSpec> createSurfaceSpecs();
SurfaceLayoutSpec createSurfaceLayout();

// 创建配置可包含 URL；解析结果不包含 URL，不能把传输 JSON 当成运行时文件 DSL。
std::string surfaceSpecsToJson(const std::vector<SurfaceSpec>& surfaces);
std::string resolvedSurfaceLayoutToJson(const ResolvedSurfaceLayout& layout);

} // namespace svk
