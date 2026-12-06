#include "surface_layout.h"

#include <cassert>
#include <cmath>
#include <cstdio>

namespace {

bool near(float lhs, float rhs) {
    return std::fabs(lhs - rhs) < 0.001f;
}

} // namespace

int main() {
    const auto surfaces = svk::createSurfaceSpecs();
    const auto intent = svk::createSurfaceLayout();
    assert(svk::validateSurfaceSpecs(surfaces).ok());
    assert(svk::validateSurfaceLayoutSpec(intent).ok());
    assert(surfaces.size() == 3);
    assert(intent.items.size() == surfaces.size());

    const svk::SurfaceViewport viewport{
        {0.0f, 0.0f, 1200.0f, 2400.0f}, {0.0f, 120.0f, 1200.0f, 2160.0f}};
    const auto resolved = svk::resolveSurfaceLayout(surfaces, intent, viewport, 11);
    assert(resolved.result.ok());
    assert(resolved.layout.revision == 11);
    assert(resolved.layout.items.size() == 3);

    const auto& header = resolved.layout.items[0];
    assert(header.surfaceId == 1);
    assert(near(header.placement.bounds.y, 120.0f));
    assert(near(header.placement.bounds.width, 1200.0f));
    assert(near(header.placement.bounds.height, 540.0f));

    const auto& left = resolved.layout.items[1];
    const auto& right = resolved.layout.items[2];
    assert(left.surfaceId == 2 && right.surfaceId == 3);
    assert(near(left.placement.bounds.y, 660.0f));
    assert(near(left.placement.bounds.width, 600.0f));
    assert(near(right.placement.bounds.x, 600.0f));
    assert(near(right.placement.bounds.width, 600.0f));
    assert(near(left.placement.bounds.height, 1620.0f));
    assert(near(right.placement.bounds.height, 1620.0f));

    std::puts("test_sample_surface_layout passed");
    return 0;
}
