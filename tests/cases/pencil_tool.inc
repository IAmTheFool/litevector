// Curve fitting and the Pencil tool.

namespace
{
std::vector<Point> circleStroke(Point centre, double radius, int samples)
{
    std::vector<Point> out;
    for (int i = 0; i <= samples; ++i)
    {
        const double a = 2 * std::numbers::pi * i / samples;
        out.push_back(centre + Point{std::cos(a), std::sin(a)} * radius);
    }
    return out;
}

// How far the stroke's furthest point is from the path.
double worstDistance(const Path& path, const std::vector<Point>& stroke)
{
    double worst = 0;
    for (const Point p : stroke)
    {
        double best = 1e18;
        for (std::size_t i = 0; i < path.segmentCount(); ++i)
            best = std::min(best, bezier::nearest(path.segment(i), p).distance);
        worst = std::max(worst, best);
    }
    return worst;
}
} // namespace

TEST_CASE("Curve fit: a sampled circle becomes a few smooth anchors", "[curvefit]")
{
    const auto stroke = circleStroke({200, 200}, 100, 300);
    const Path path = curvefit::fit(stroke, 2, 8, true);
    REQUIRE(path.closed);
    REQUIRE(path.anchors.size() >= 2); // two cubics can follow a circle this closely
    REQUIRE(path.anchors.size() <= 8);
    REQUIRE(worstDistance(path, stroke) < 2.5);
    REQUIRE(std::all_of(path.anchors.begin(), path.anchors.end(), [](const Anchor& a) { return a.smooth; }));
}

TEST_CASE("Curve fit: sharp turns stay corners and straight sides stay straight", "[curvefit]")
{
    std::vector<Point> stroke; // an L: right, then down
    for (int x = 0; x <= 100; x += 2)
        stroke.push_back({static_cast<double>(x), 0});
    for (int y = 2; y <= 100; y += 2)
        stroke.push_back({100, static_cast<double>(y)});
    const Path path = curvefit::fit(stroke, 4, 8);
    REQUIRE(path.anchors.size() == 3);
    REQUIRE(distance(path.anchors[1].pos, {100, 0}) < 1e-9);
    for (const Anchor& a : path.anchors)
        REQUIRE((isZero(a.in) && isZero(a.out) && !a.smooth));
}

TEST_CASE("Curve fit: a wobbly wave stays within tolerance; more tolerance, fewer anchors", "[curvefit]")
{
    std::vector<Point> stroke;
    for (int i = 0; i <= 400; ++i)
        stroke.push_back({static_cast<double>(i), std::round(60 * std::sin(i / 40.0)) + (i % 2)}); // pixel steps and jitter
    const Path fine = curvefit::fit(stroke, 2, 8), coarse = curvefit::fit(stroke, 12, 8);
    REQUIRE(fine.anchors.size() < 20);
    REQUIRE(coarse.anchors.size() <= fine.anchors.size());
    REQUIRE(worstDistance(fine, stroke) < 3);
    REQUIRE(fine.anchors.front().pos == stroke.front());
    REQUIRE(fine.anchors.back().pos == stroke.back());
}

TEST_CASE("Curve fit: degenerate strokes", "[curvefit]")
{
    REQUIRE(curvefit::fit({}, 2, 8).anchors.empty());
    REQUIRE(curvefit::fit({{5, 5}, {5, 5}}, 2, 8).anchors.empty());
    REQUIRE(curvefit::fit({{0, 0}, {10, 0}}, 2, 8).anchors.size() == 2);
    // Out and straight back over itself.
    std::vector<Point> back;
    for (int i = 0; i <= 20; ++i)
        back.push_back({i <= 10 ? i * 10.0 : (20 - i) * 10.0, 0});
    for (const Anchor& a : curvefit::fit(back, 2, 8).anchors)
        REQUIRE((std::isfinite(a.pos.x) && std::isfinite(a.in.x) && std::isfinite(a.out.x)));
}

TEST_CASE("Pencil: a stroke becomes one shape of few anchors, in one step", "[pencil]")
{
    ToolRig r;
    PencilTool tool;
    const auto stroke = circleStroke({200, 200}, 100, 200);
    ToolContext c = r.ctx();
    tool.pointerDown(c, stroke.front(), {});
    for (const Point p : stroke)
        tool.pointerMove(c, p, {});
    ToolOverlay preview;
    tool.overlay(preview);
    REQUIRE(preview.shape);
    tool.pointerUp(c, stroke.back(), {});
    REQUIRE(r.drawing.shapes().size() == 1);
    const Shape& s = r.drawing.shapes()[0];
    REQUIRE(s.subpaths[0].closed);
    REQUIRE(s.subpaths[0].anchors.size() <= 8);
    REQUIRE(r.selection.has(s.id));
    r.drawing.undo();
    REQUIRE(r.drawing.shapes().empty());
}

TEST_CASE("Pencil: a click or a cancelled stroke makes nothing; switching tools keeps it", "[pencil]")
{
    ToolRig r;
    PencilTool tool;
    clickWith(tool, r, {10, 10});
    REQUIRE(r.drawing.shapes().empty());
    ToolContext c = r.ctx();
    tool.pointerDown(c, {0, 0}, {});
    tool.pointerMove(c, {50, 0}, {});
    tool.cancel(c);
    tool.pointerUp(c, {60, 0}, {});
    REQUIRE(r.drawing.shapes().empty());
    tool.pointerDown(c, {0, 0}, {});
    tool.pointerMove(c, {50, 0}, {});
    tool.finish(c);
    tool.pointerMove(c, {90, 0}, {});
    tool.pointerUp(c, {90, 0}, {});
    REQUIRE(r.drawing.shapes().size() == 1);
    REQUIRE(r.drawing.shapes()[0].subpaths[0].anchors.back().pos == Point{50, 0});
}
