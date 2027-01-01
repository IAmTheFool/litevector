// liteui's arithmetic for CanvasDamage::scroll: which pixels are kept and which
// are painted again. No window is opened.
#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <vector>

#include "liteui.hpp"

TEST_CASE("Canvas scroll: kept pixels and strips cover the area once", "[canvas]")
{
    using liteui_canvas_damage::DeviceRect;
    for (const float scale : {1.0f, 1.25f, 1.5f})
        for (const int sx : {-7, 0, 5})
            for (const int sy : {-3, 0, 9})
            {
                const DirtyRect area{0, 0, 61, 43};
                const auto p = liteui_canvas_damage::scrollPlan(area, static_cast<float>(sx) / scale,
                                                                static_cast<float>(sy) / scale, scale, 120, 90);
                REQUIRE(!p.full);
                REQUIRE(p.to.x0 - p.from.x0 == sx);
                REQUIRE(p.to.y0 - p.from.y0 == sy);
                const DeviceRect outer = liteui_canvas_damage::toDevice(area, scale, 120, 90);
                std::vector<int> hits(std::size_t{120} * 90, 0);
                const auto count = [&](const DeviceRect& r)
                {
                    for (int y = r.y0; y < r.y1; ++y)
                        for (int x = r.x0; x < r.x1; ++x)
                            ++hits[static_cast<std::size_t>(y) * 120 + static_cast<std::size_t>(x)];
                };
                count(p.to);
                for (int i = 0; i < p.count; ++i)
                    count(p.exposed[i]);
                for (int y = 0; y < 90; ++y)
                    for (int x = 0; x < 120; ++x)
                        REQUIRE(hits[static_cast<std::size_t>(y) * 120 + static_cast<std::size_t>(x)] == (x < outer.x1 && y < outer.y1 ? 1 : 0));
                // Nothing is taken from outside the area, whole pixels only.
                REQUIRE((p.from.x0 >= 0 && p.from.y0 >= 0));
                REQUIRE(static_cast<float>(p.from.x1) <= area.w * scale);
                REQUIRE(static_cast<float>(p.from.y1) <= area.h * scale);
            }
}

TEST_CASE("Canvas scroll: a part of a pixel, or too far, repaints everything", "[canvas]")
{
    const DirtyRect area{0, 0, 61, 43};
    REQUIRE(liteui_canvas_damage::scrollPlan(area, 0.5f, 0, 1.0f, 120, 90).full);
    REQUIRE(liteui_canvas_damage::scrollPlan(area, 61, 0, 1.0f, 120, 90).full);
}

TEST_CASE("Canvas scroll: reports add up until taken", "[canvas]")
{
    CanvasDamage damage;
    damage.scroll({0, 0, 10, 10}, 2, 1);
    damage.scroll({0, 0, 10, 10}, 3, -1);
    const CanvasDamage::Pending p = damage.take();
    REQUIRE((p.scrolled && !p.full && p.dx == 5 && p.dy == 0));
    REQUIRE(!damage.take().scrolled);
}

TEST_CASE("Canvas preview: the latest report wins", "[canvas]")
{
    CanvasDamage damage;
    damage.preview(2, 1, 1, Color{1, 2, 3});
    damage.preview(3, 4, 5, Color{1, 2, 3});
    const CanvasDamage::Pending p = damage.take();
    REQUIRE((p.previewed && !p.full && p.stretch.scale == 3 && p.stretch.tx == 4 && p.stretch.ty == 5));
    REQUIRE(!damage.take().previewed);
    damage.preview(0, 0, 0, Color{}); // nothing to stretch to: repaint
    REQUIRE(damage.take().full);
}
