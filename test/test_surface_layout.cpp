#include "surface_layout.h"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <limits>

namespace {

bool near(float lhs, float rhs) {
    return std::fabs(lhs - rhs) < 0.001f;
}

void expectRect(const svk::PixelRect& rect, float x, float y, float width, float height) {
    assert(near(rect.x, x));
    assert(near(rect.y, y));
    assert(near(rect.width, width));
    assert(near(rect.height, height));
}

std::vector<svk::SurfaceSpec> validSurfaces() {
    return {
        {{1, 0}, svk::SurfaceKind::Native, 0, {}},
        {{2, 0}, svk::SurfaceKind::Web, 0, {"file:///android_asset/left.html"}},
        {{3, 0}, svk::SurfaceKind::Web, 0, {"file:///android_asset/right.html"}},
    };
}

svk::SurfaceLayoutSpec validLayout() {
    svk::SurfaceLayoutSpec layout;
    layout.items = {
        {1, {0.0f, 0.0f, 1.0f, 0.25f}},
        {2, {0.0f, 0.25f, 0.5f, 0.75f}},
        {3, {0.5f, 0.25f, 0.5f, 0.75f}},
    };
    return layout;
}

svk::SurfaceViewport validViewport() {
    return {{0.0f, 0.0f, 1000.0f, 2000.0f}, {0.0f, 100.0f, 1000.0f, 1800.0f}};
}

const svk::ResolvedSurfaceLayoutItem& item(const svk::ResolvedSurfaceLayout& layout,
        svk::SurfaceId id) {
    for (const auto& value : layout.items) {
        if (value.surfaceId == id) return value;
    }
    assert(false);
    return layout.items.front();
}

void testCreationValidation() {
    assert(svk::validateSurfaceSpecs(validSurfaces()).ok());

    auto empty = validSurfaces();
    empty.clear();
    assert(svk::validateSurfaceSpecs(empty).error == svk::SurfaceError::InvalidLayout);

    auto duplicate = validSurfaces();
    duplicate[1].surface.id = 1;
    assert(svk::validateSurfaceSpecs(duplicate).error == svk::SurfaceError::OwnershipConflict);

    auto generation = validSurfaces();
    generation[0].surface.instanceGeneration = 1;
    assert(svk::validateSurfaceSpecs(generation).error == svk::SurfaceError::InvalidArgument);

    auto missingUrl = validSurfaces();
    missingUrl[1].initialRequest.url.clear();
    assert(svk::validateSurfaceSpecs(missingUrl).error == svk::SurfaceError::InvalidArgument);

    auto nativeWithUrl = validSurfaces();
    nativeWithUrl[0].initialRequest.url = "https://example.test";
    assert(svk::validateSurfaceSpecs(nativeWithUrl).error == svk::SurfaceError::InvalidArgument);

    auto unknownKind = validSurfaces();
    unknownKind[0].kind = static_cast<svk::SurfaceKind>(99);
    assert(svk::validateSurfaceSpecs(unknownKind).error == svk::SurfaceError::InvalidArgument);
}

void testIntentValidation() {
    assert(svk::validateSurfaceLayoutSpec(validLayout()).ok());

    auto empty = validLayout();
    empty.items.clear();
    assert(svk::validateSurfaceLayoutSpec(empty).error == svk::SurfaceError::InvalidLayout);

    auto unknownZero = validLayout();
    unknownZero.items[0].surfaceId = 0;
    assert(svk::validateSurfaceLayoutSpec(unknownZero).error == svk::SurfaceError::InvalidArgument);

    auto duplicate = validLayout();
    duplicate.items[1].surfaceId = 1;
    assert(svk::validateSurfaceLayoutSpec(duplicate).error == svk::SurfaceError::OwnershipConflict);

    auto negative = validLayout();
    negative.items[0].bounds.width = -0.5f;
    assert(svk::validateSurfaceLayoutSpec(negative).error == svk::SurfaceError::InvalidLayout);

    auto overflow = validLayout();
    overflow.items[0].bounds.x = 0.75f;
    assert(svk::validateSurfaceLayoutSpec(overflow).error == svk::SurfaceError::InvalidLayout);

    auto infinite = validLayout();
    infinite.items[0].bounds.y = std::numeric_limits<float>::infinity();
    assert(svk::validateSurfaceLayoutSpec(infinite).error == svk::SurfaceError::InvalidLayout);
}

void testResolveFractionLayout() {
    const auto surfaces = validSurfaces();
    const auto intent = validLayout();
    const auto resolved = svk::resolveSurfaceLayout(surfaces, intent, validViewport(), 7);
    assert(resolved.result.ok());
    assert(resolved.layout.revision == 7);
    expectRect(resolved.layout.viewportBounds, 0, 100, 1000, 1800);
    assert(resolved.layout.items.size() == 3);

    expectRect(item(resolved.layout, 1).placement.bounds, 0, 100, 1000, 450);
    expectRect(item(resolved.layout, 2).placement.bounds, 0, 550, 500, 1350);
    expectRect(item(resolved.layout, 3).placement.bounds, 500, 550, 500, 1350);
    expectRect(item(resolved.layout, 2).placement.clip, 0, 550, 500, 1350);
    assert(item(resolved.layout, 1).placement.visible);
    assert(item(resolved.layout, 1).placement.interactive);
}

void testRoundingSharesEdges() {
    auto surfaces = validSurfaces();
    surfaces.erase(surfaces.begin());
    svk::SurfaceLayoutSpec intent;
    intent.items = {
        {2, {0.0f, 0.0f, 0.5f, 1.0f}},
        {3, {0.5f, 0.0f, 0.5f, 1.0f}},
    };
    const svk::SurfaceViewport viewport{
        {0.0f, 0.0f, 120.0f, 240.0f}, {10.0f, 20.0f, 101.0f, 201.0f}};
    const auto resolved = svk::resolveSurfaceLayout(surfaces, intent, viewport, 3);
    assert(resolved.result.ok());
    expectRect(item(resolved.layout, 2).placement.bounds, 10, 20, 51, 201);
    expectRect(item(resolved.layout, 3).placement.bounds, 61, 20, 50, 201);
}

void testVisibilityAndViewportChanges() {
    auto intent = validLayout();
    intent.items[0].visible = false;
    intent.items[0].interactive = false;
    const auto first = svk::resolveSurfaceLayout(validSurfaces(), intent, validViewport(), 1);
    assert(first.result.ok());
    assert(!item(first.layout, 1).placement.visible);
    assert(!item(first.layout, 1).placement.interactive);

    auto viewport = validViewport();
    viewport.safeContentBounds.width = 600.0f;
    viewport.windowBounds.width = 600.0f;
    const auto resized = svk::resolveSurfaceLayout(validSurfaces(), intent, viewport, 2);
    assert(resized.result.ok());
    expectRect(item(resized.layout, 2).placement.bounds, 0, 550, 300, 1350);
    expectRect(item(resized.layout, 3).placement.bounds, 300, 550, 300, 1350);
}

void testJsonProjection() {
    const std::string specs = svk::surfaceSpecsToJson(validSurfaces());
    assert(specs.find("\"surfaceId\":2") != std::string::npos);
    assert(specs.find("left.html") != std::string::npos);

    const auto resolved = svk::resolveSurfaceLayout(validSurfaces(), validLayout(), validViewport(), 7);
    const std::string json = svk::resolvedSurfaceLayoutToJson(resolved.layout);
    assert(json.find("\"revision\":7") != std::string::npos);
    assert(json.find("\"width\":500.000000") != std::string::npos);
    assert(json.find("android_asset") == std::string::npos);
}

void testResolveRejectsInvalidInput() {
    assert(svk::resolveSurfaceLayout(validSurfaces(), validLayout(), validViewport(), 0)
        .result.error == svk::SurfaceError::InvalidLayout);

    auto outside = validViewport();
    outside.safeContentBounds.y = 1999.0f;
    assert(svk::resolveSurfaceLayout(validSurfaces(), validLayout(), outside, 1)
        .result.error == svk::SurfaceError::InvalidLayout);

    auto zeroWidth = validViewport();
    zeroWidth.safeContentBounds.width = 0.0f;
    assert(svk::resolveSurfaceLayout(validSurfaces(), validLayout(), zeroWidth, 1)
        .result.error == svk::SurfaceError::InvalidLayout);

    auto missing = validLayout();
    missing.items.pop_back();
    assert(svk::resolveSurfaceLayout(validSurfaces(), missing, validViewport(), 1)
        .result.error == svk::SurfaceError::InvalidLayout);

    auto unknown = validLayout();
    unknown.items[2].surfaceId = 99;
    assert(svk::resolveSurfaceLayout(validSurfaces(), unknown, validViewport(), 1)
        .result.error == svk::SurfaceError::InvalidLayout);
}

} // namespace

int main() {
    testCreationValidation();
    testIntentValidation();
    testResolveFractionLayout();
    testRoundingSharesEdges();
    testVisibilityAndViewportChanges();
    testJsonProjection();
    testResolveRejectsInvalidInput();
    std::puts("test_surface_layout passed");
    return 0;
}
