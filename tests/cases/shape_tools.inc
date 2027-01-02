// Arc, spiral and grid tools, pie ellipses and rectangles with corners of their
// own (step 14.1).

namespace
{
const Shape& drawn(const AppState& s, NodeId id)
{
    const Shape* shape = s.drawing.find(id);
    REQUIRE(shape != nullptr);
    return *shape;
}

// Writes the drawing and reads it into another, as Save and Open do.
void reopen(const AppState& s, Drawing& out)
{
    std::ostringstream text;
    litevector::write(text, s.drawing);
    std::istringstream in(text.str());
    REQUIRE(litevector::read(in, out));
}
} // namespace

TEST_CASE("Rectangle corners: each has its own radius and type", "[shape][corners]")
{
    shape::Corners c{};
    c[0] = {10, shape::CornerType::Round};
    c[1] = {10, shape::CornerType::Inverted};
    c[2] = {10, shape::CornerType::Chamfer};
    const Path p = shape::corneredRectPath(Bounds{0, 0, 100, 50}, c);
    REQUIRE(p.anchors.size() == 7); // two for each cut corner, one for the sharp one
    CHECK(p.anchors[0].pos == Point{10, 0});
    CHECK(p.anchors[1].pos == Point{90, 0});
    CHECK(p.anchors[1].out.y > 0); // inverted: leaves downward
    CHECK(p.anchors[3].out == Point{0, 0}); // a chamfer is straight
    CHECK(p.anchors.back().pos == Point{0, 10});
}

TEST_CASE("Rectangle corners: equal round ones draw what the radius always drew", "[shape][corners]")
{
    for (const double r : {0.0, 5.0, 25.0, 400.0})
    {
        const Bounds box{3, 4, 103, 54};
        CHECK(shape::corneredRectPath(box, uniformCorners(r)) == shape::roundedRectPath(box, r));
    }
}

TEST_CASE("Pie: a slice joins the center, a full turn is the ellipse", "[shape][pie]")
{
    const Bounds box{0, 0, 200, 100};
    CHECK(shape::piePath(box, 0, 360) == shape::ellipsePath(box));
    CHECK(shape::piePath(box, 90, 90) == shape::ellipsePath(box));
    const Path quarter = shape::piePath(box, 0, 90);
    REQUIRE(quarter.anchors.size() == 3);
    CHECK(quarter.closed);
    CHECK(quarter.anchors[0].pos == Point{100, 50});
    CHECK(std::fabs(quarter.anchors[1].pos.x - 200) < 1e-9);
    CHECK(std::fabs(quarter.anchors[2].pos.y - 100) < 1e-9);
    CHECK(shape::piePath(box, 90, 0).anchors.size() == 5); // the other three quarters
}

TEST_CASE("Live ellipse and corners stay editable after reopening", "[shape][live][io]")
{
    AppState s;
    s.options.pieEnd = 270;
    s.options.corners[2] = {12, shape::CornerType::Chamfer};
    EllipseTool ellipse;
    RectTool rect;
    const NodeId e = drawWith(s, ellipse, {0, 0}, {80, 60});
    const NodeId r = drawWith(s, rect, {100, 0}, {180, 60});
    Drawing again;
    reopen(s, again);
    REQUIRE(again.shapes().size() == 2);
    for (const NodeId id : {e, r})
    {
        const Shape* was = s.drawing.find(id);
        REQUIRE(was != nullptr);
        const Shape& now = again.shapes()[id == e ? 0 : 1];
        REQUIRE(isLive(now));
        CHECK(now.live == was->live);
    }
    Shape pie = again.shapes()[0];
    ToolOptions o;
    o.pieEnd = 180;
    REQUIRE(liveopt::write(pie, ToolId::Ellipse, o));
    CHECK(isLive(pie));
}

TEST_CASE("Corner options change only the chosen corner of a selected rectangle", "[shape][corners]")
{
    AppState s;
    RectTool rect;
    const NodeId r = drawWith(s, rect, {0, 0}, {100, 100});
    s.options.corner = 2;
    optionedit::set(s, s, liveDef("Corner radius"), 20);
    REQUIRE(isLive(drawn(s, r)));
    const LiveShape live = drawn(s, r).live.value_or(LiveShape{});
    CHECK(live.corners[1].radius == 20);
    CHECK(live.corners[0].radius == 0);
    CHECK(drawn(s, r).subpaths.front().anchors.size() == 5);
    s.undo();
    CHECK(drawn(s, r).subpaths.front().anchors.size() == 4);
}

TEST_CASE("Corner types are written as 1 to 3", "[shape][corners][io]")
{
    LiveShape l;
    l.width = 10;
    l.height = 20;
    l.corners[1] = {2, shape::CornerType::Inverted};
    l.corners[2] = {3, shape::CornerType::Chamfer};
    std::ostringstream out;
    litevector::detail::putLive(out, l);
    CHECK(out.str() == "5 10 20 0 0 50 1 0 0 1 0 0 0 1 2 2 3 3 0 1");
}

TEST_CASE("A plain live rectangle is still written as it was", "[shape][corners][io]")
{
    LiveShape l;
    l.width = 10;
    l.height = 20;
    l.corners = uniformCorners(2);
    std::ostringstream out;
    litevector::detail::putLive(out, l);
    CHECK(out.str() == "1 10 20 2 0 50 1 0 0 1 0 0");
}

TEST_CASE("Arc, spiral and grid tools draw stroked paths without fill", "[shape][tools]")
{
    AppState s;
    ArcTool arc;
    SpiralTool spiral;
    RectGridTool grid;
    PolarGridTool polar;
    const Shape a = drawn(s, drawWith(s, arc, {0, 0}, {40, 30}));
    CHECK_FALSE(a.style.fill);
    CHECK(a.style.stroke);
    CHECK(a.subpaths.front().anchors.size() == 2);
    CHECK_FALSE(a.subpaths.front().closed);
    const Shape sp = drawn(s, drawWith(s, spiral, {100, 100}, {150, 100}));
    REQUIRE(sp.subpaths.front().anchors.size() == 11);
    CHECK(std::fabs(distance(sp.subpaths.front().anchors[1].pos, {100, 100}) - 40) < 1e-9);
    // 4 x 4 cells: the box, 3 lines across and 3 down
    CHECK(drawn(s, drawWith(s, grid, {0, 0}, {40, 40})).subpaths.size() == 7);
    // 4 rings and 8 sector lines
    CHECK(drawn(s, drawWith(s, polar, {0, 0}, {40, 40})).subpaths.size() == 12);
    CHECK(validateDocument(s.drawing.document()) == std::nullopt);
}
