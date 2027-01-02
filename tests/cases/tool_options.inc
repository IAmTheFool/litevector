// The options of the shape tools (step 3.1).
namespace
{
const OptionDef& defFor(const char* label)
{
    for (const OptionDef& d : kOptionDefs)
        if (std::string(d.label) == label)
            return d;
    FAIL("no option " << label);
    return kOptionDefs.front();
}
} // namespace

TEST_CASE("Options: values stay whole and inside their limits", "[tooloptions]")
{
    ToolOptions o;
    setOption(o, defFor("Sides"), 1);
    REQUIRE(o.polygonSides == 3);
    setOption(o, defFor("Sides"), 99);
    REQUIRE(o.polygonSides == 24);
    setOption(o, defFor("Points"), 7.4);
    REQUIRE(o.starPoints == 7);
    setOption(o, defFor("Inner radius"), 0);
    REQUIRE(o.starInnerPercent == 5);
    setOption(o, defFor("Corner radius"), -5);
    REQUIRE(o.shownCorner().radius == 0.0);
    REQUIRE(optionFraction(o, defFor("Corner radius")) == 0.0);
    setOption(o, defFor("Corner radius"), 200);
    REQUIRE(optionFraction(o, defFor("Corner radius")) == 1.0);
}

TEST_CASE("Options: every tool with options is a real tool and the others have none", "[tooloptions]")
{
    REQUIRE(hasOptions(ToolId::Rect));
    REQUIRE(hasOptions(ToolId::Polygon));
    REQUIRE(hasOptions(ToolId::Star));
    REQUIRE_FALSE(hasOptions(ToolId::Select));
    REQUIRE_FALSE(hasOptions(ToolId::Line));
    for (const OptionDef& d : kOptionDefs)
    {
        REQUIRE(static_cast<std::size_t>(d.tool) < kToolCount);
        REQUIRE(d.min < d.max);
        ToolOptions o;
        REQUIRE(d.get(o) >= d.min); // the defaults are within the limits
        REQUIRE(d.get(o) <= d.max);
    }
}

TEST_CASE("Options: Polygon and Star draw with the chosen sides, points and inner radius", "[tooloptions]")
{
    ToolRig rig;
    setOption(rig.options, defFor("Sides"), 8);
    setOption(rig.options, defFor("Points"), 7);
    setOption(rig.options, defFor("Inner radius"), 30);
    PolygonTool poly;
    StarTool star;
    dragWith(poly, rig, {100, 100}, {130, 100});
    REQUIRE(rig.drawing.shapes()[0].subpaths.front().anchors.size() == 8);
    dragWith(star, rig, {100, 100}, {130, 100});
    const Path& s = rig.drawing.shapes()[1].subpaths.front();
    REQUIRE(s.anchors.size() == 14);
    REQUIRE(near(length(s.anchors[1].pos - Point{100, 100}), 9.0, 1e-3));
}

TEST_CASE("Options: Rectangle with a corner radius has rounded corners, kept inside the box", "[tooloptions]")
{
    ToolRig rig;
    RectTool rect;
    dragWith(rect, rig, {0, 0}, {100, 60});
    REQUIRE(rig.drawing.shapes()[0].subpaths.front().anchors.size() == 4); // the radius is 0
    setOption(rig.options, defFor("Corner radius"), 10);
    dragWith(rect, rig, {0, 0}, {100, 60});
    const Path& r = rig.drawing.shapes()[1].subpaths.front();
    REQUIRE(r.anchors.size() == 8);
    REQUIRE(near(r.anchors[0].pos.x, 10.0, 1e-9));
    REQUIRE(near(r.anchors[2].pos.y, 10.0, 1e-9));
    const auto bounds = pathBounds(r);
    REQUIRE(bounds.has_value());
    const Bounds b = must(bounds);
    REQUIRE(near(b.x0, 0.0, 1e-6));
    REQUIRE(near(b.x1, 100.0, 1e-6));
    REQUIRE(near(b.y1, 60.0, 1e-6));
    setOption(rig.options, defFor("Corner radius"), 200); // more than half the short side
    dragWith(rect, rig, {0, 0}, {100, 60});
    REQUIRE(near(rig.drawing.shapes()[2].subpaths.front().anchors[0].pos.x, 30.0, 1e-9));
}

TEST_CASE("Options: a change takes effect for the next shape, not one being drawn", "[tooloptions]")
{
    ToolRig rig;
    PolygonTool poly;
    ToolContext ctx = rig.ctx();
    PointerInfo info;
    poly.pointerDown(ctx, {100, 100}, info);
    setOption(rig.options, defFor("Sides"), 10); // the press already took the options
    ToolContext later = rig.ctx();
    poly.pointerUp(later, {130, 100}, info);
    REQUIRE(rig.drawing.shapes()[0].subpaths.front().anchors.size() == 6);
}
