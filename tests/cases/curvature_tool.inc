// The Curvature tool, and the Pen's auto add / delete and Alt.

TEST_CASE("Curvature: four points on a circle give the usual circle", "[curvature]")
{
    Path p;
    p.closed = true;
    for (const Point at : {Point{100, 0}, Point{0, 100}, Point{-100, 0}, Point{0, -100}})
        p.anchors.push_back(Anchor{at, {}, {}, true});
    const Path f = curvature::fit(p);
    REQUIRE(f.anchors[0].out.x == Catch::Approx(0.0).margin(1e-9));
    REQUIRE(f.anchors[0].out.y == Catch::Approx(100 * bezier::kCircleHandle));
    REQUIRE(f.anchors[0].in.y == Catch::Approx(-100 * bezier::kCircleHandle));
}

TEST_CASE("Curvature: corners stay sharp", "[curvature]")
{
    Path p;
    p.closed = true;
    for (const Point at : {Point{0, 0}, Point{50, 0}, Point{50, 50}})
        p.anchors.push_back(Anchor{at, {}, {}, false});
    for (const Anchor& a : curvature::fit(p).anchors)
        REQUIRE((isZero(a.in) && isZero(a.out)));
}

TEST_CASE("Curvature: clicks alone make a closed smooth shape, in one step", "[curvature]")
{
    ToolRig r;
    CurvatureTool tool;
    for (const Point at : {Point{100, 50}, Point{50, 100}, Point{0, 50}, Point{50, 0}, Point{100, 50}})
        clickWith(tool, r, at);
    REQUIRE(r.drawing.shapes().size() == 1);
    const Path& path = r.drawing.shapes()[0].subpaths.front();
    REQUIRE(path.closed);
    REQUIRE(path.anchors.size() == 4);
    REQUIRE_FALSE(isZero(path.anchors[0].in));
    r.drawing.undo();
    REQUIRE(r.drawing.shapes().empty());
}

TEST_CASE("Pen: a click on a selected path adds an anchor, on an anchor deletes it", "[pen]")
{
    ToolRig r;
    PenTool pen;
    for (const Point at : {Point{0, 0}, Point{100, 0}, Point{100, 100}})
        clickWith(pen, r, at);
    ToolContext c = r.ctx();
    pen.finish(c);
    clickWith(pen, r, {50, 0});
    REQUIRE(r.drawing.shapes()[0].subpaths[0].anchors.size() == 4);
    clickWith(pen, r, {50, 0});
    REQUIRE(r.drawing.shapes()[0].subpaths[0].anchors.size() == 3);
    REQUIRE(pen.path().anchors.empty());
}

TEST_CASE("Pen: Alt while dragging moves only the outgoing handle", "[pen]")
{
    ToolRig r;
    PenTool pen;
    ToolContext c = r.ctx();
    PointerInfo alt;
    alt.mods.alt = true;
    pen.pointerDown(c, {0, 0}, PointerInfo{});
    pen.pointerMove(c, {30, 0}, PointerInfo{});
    pen.pointerMove(c, {0, 30}, alt);
    const Anchor& a = pen.path().anchors[0];
    REQUIRE(a.in == Point{-30, 0});
    REQUIRE(a.out == Point{0, 30});
    REQUIRE_FALSE(a.smooth);
}
