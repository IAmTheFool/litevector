// Redrawing, extending and smoothing paths, and the Shaper.

namespace
{
std::vector<Point> along(std::initializer_list<Point> through)
{
    std::vector<Point> out{*through.begin()};
    for (const Point to : through)
        if (const Point from = out.back(); from != to)
            for (int i = 1; i <= 20; ++i)
                out.push_back(lerp(from, to, i / 20.0));
    return out;
}

void sketch(Tool& tool, ToolRig& r, const std::vector<Point>& stroke, PointerInfo info = {})
{
    ToolContext c = r.ctx();
    tool.pointerDown(c, stroke.front(), info);
    for (const Point p : stroke)
        tool.pointerMove(c, p, info);
    tool.pointerUp(c, stroke.back(), info);
}
} // namespace

TEST_CASE("Redraw: the rest of the path does not move", "[redraw]")
{
    Path p;
    for (const Point at : {Point{0, 0}, Point{100, 0}, Point{200, 0}, Point{300, 0}})
        p.anchors.push_back(Anchor{at, {}, {}, false});
    for (const bool backwards : {false, true})
    {
        auto stroke = along({{50, 0}, {150, 60}, {250, 0}});
        if (backwards)
            std::reverse(stroke.begin(), stroke.end());
        const Path next =
            must(redraw::replaceStretch(p, backwards ? 2.5 : 0.5, backwards ? 0.5 : 2.5, stroke, 2, 8));
        REQUIRE(next.anchors.front().pos == Point{0, 0});
        REQUIRE(next.anchors.back().pos == Point{300, 0});
        REQUIRE(next.anchors[1].pos == Point{50, 0});
        REQUIRE(next.anchors[next.anchors.size() - 2].pos == Point{250, 0});
    }
}

TEST_CASE("Pencil: a stroke on a selected path redraws or extends it", "[pencil]")
{
    ToolRig r;
    PencilTool tool;
    sketch(tool, r, along({{0, 0}, {200, 0}}));
    sketch(tool, r, along({{50, 0}, {100, 40}, {150, 0}}));
    REQUIRE(r.drawing.shapes().size() == 1);
    REQUIRE(r.drawing.shapes()[0].subpaths[0].anchors.back().pos == Point{200, 0});
    sketch(tool, r, along({{200, 0}, {200, 100}}));
    REQUIRE(r.drawing.shapes().size() == 1);
    REQUIRE(r.drawing.shapes()[0].subpaths[0].anchors.back().pos == Point{200, 100});
    sketch(tool, r, along({{200, 100}, {0, 100}, {0, 0}}));
    REQUIRE(r.drawing.shapes()[0].subpaths[0].closed);
    PointerInfo shift;
    shift.mods.shift = true;
    sketch(tool, r, along({{20, 0}, {80, 0}}), shift);
    REQUIRE(r.drawing.shapes().size() == 2);
}

TEST_CASE("Smooth: a wobbly stretch gets fewer anchors and keeps its ends", "[smooth]")
{
    ToolRig r;
    Shape s;
    Path p;
    for (int i = 0; i <= 10; ++i)
        p.anchors.push_back(Anchor{{i * 20.0, i % 2 ? 3.0 : 0.0}, {}, {}, false});
    s.subpaths = {p};
    r.selection.only(r.drawing.addShape(s));
    SmoothTool tool;
    sketch(tool, r, along({{0, 0}, {200, 0}}));
    const Path& out = r.drawing.shapes()[0].subpaths[0];
    REQUIRE(out.anchors.size() < 11);
    REQUIRE(out.anchors.front().pos == Point{0, 0});
    REQUIRE(out.anchors.back().pos == Point{200, 0});
}

TEST_CASE("Shaper: sketches become primitives", "[shaper]")
{
    const auto box = shaper::recognize(along({{0, 0}, {100, 2}, {98, 60}, {0, 58}, {1, 1}}));
    REQUIRE((box && box->live && box->live->kind == LiveKind::Rect));
    std::vector<Point> round;
    for (int i = 0; i <= 60; ++i)
        round.push_back({50 * std::cos(i * 0.1047), 30 * std::sin(i * 0.1047)});
    const auto oval = shaper::recognize(round);
    REQUIRE((oval && oval->live && oval->live->kind == LiveKind::Ellipse));
    const auto triangle = shaper::recognize(along({{0, 0}, {100, 0}, {50, 80}, {0, 0}}));
    REQUIRE((triangle && triangle->path.anchors.size() == 3));
    const auto line = shaper::recognize(along({{0, 0}, {100, 5}}));
    REQUIRE((line && line->path.anchors.size() == 2));
    REQUIRE_FALSE(shaper::recognize(along({{0, 0}, {80, 0}, {80, 80}})));
}
