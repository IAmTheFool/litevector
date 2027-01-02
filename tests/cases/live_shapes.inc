// Shapes that remember what they were drawn as, so the options can change later (step 3.1).
namespace
{
const OptionDef& liveDef(const char* label)
{
    for (const OptionDef& d : kOptionDefs)
        if (std::string(d.label) == label)
            return d;
    FAIL("no option " << label);
    return kOptionDefs.front();
}

// Draws with the tool from one point to another, as the pointer would.
NodeId drawWith(AppState& s, Tool& tool, Point from, Point to)
{
    ToolContext ctx = s.toolContext();
    PointerInfo info;
    tool.pointerDown(ctx, from, info);
    tool.pointerMove(ctx, to, info);
    tool.pointerUp(ctx, to, info);
    return s.selection.ids().front();
}

const Shape& shapeOf(const AppState& s, NodeId id)
{
    const Shape* shape = s.drawing.find(id);
    REQUIRE(shape != nullptr);
    return *shape;
}

const LiveShape& liveIn(const Shape& shape)
{
    const LiveShape* l = liveOf(shape);
    REQUIRE(l != nullptr);
    return *l;
}
} // namespace

TEST_CASE("Live shapes: the rectangle, polygon and star tools record what they drew", "[live]")
{
    AppState s;
    RectTool rect;
    PolygonTool poly;
    StarTool star;
    EllipseTool ellipse;
    const NodeId r = drawWith(s, rect, {10, 20}, {110, 80});
    const NodeId p = drawWith(s, poly, {200, 200}, {230, 200});
    const NodeId t = drawWith(s, star, {300, 300}, {300, 260});
    const NodeId e = drawWith(s, ellipse, {0, 0}, {50, 50});
    REQUIRE(isLive(shapeOf(s, r)));
    REQUIRE(isLive(shapeOf(s, p)));
    REQUIRE(isLive(shapeOf(s, t)));
    REQUIRE(liveIn(shapeOf(s, e)).kind == LiveKind::Ellipse);
    REQUIRE(liveIn(shapeOf(s, r)).kind == LiveKind::Rect);
    REQUIRE(liveIn(shapeOf(s, p)).count == 6);
    REQUIRE(liveIn(shapeOf(s, t)).innerPercent == 50);
}

TEST_CASE("Live shapes: moving, rotating, flipping and pasting keep them live", "[live]")
{
    AppState s;
    PolygonTool poly;
    const NodeId p = drawWith(s, poly, {200, 200}, {230, 200});
    selops::transform(s.drawing, s.selection, Affine::translation({15, -7}));
    REQUIRE(isLive(shapeOf(s, p)));
    selops::transform(s.drawing, s.selection, Affine::scaling({200, 200}, 2.0, 0.5)); // not uniform
    REQUIRE(isLive(shapeOf(s, p)));
    selops::transform(s.drawing, s.selection, Affine::rotation({10, 10}, 0.7));
    REQUIRE(isLive(shapeOf(s, p)));
    selops::flip(s.drawing, s.selection, true);
    REQUIRE(isLive(shapeOf(s, p)));
    selops::rotate90(s.drawing, s.selection, true);
    REQUIRE(isLive(shapeOf(s, p)));
    const Clipboard board = clipops::copy(s.drawing, s.selection);
    clipops::paste(s.drawing, s.selection, board.items, {20, 20}, s.scope.insertParent(s.drawing.document()));
    REQUIRE(isLive(shapeOf(s, s.selection.ids().front())));
}

TEST_CASE("Live shapes: changing an option remakes the selected shape in place", "[live]")
{
    AppState s;
    PolygonTool poly;
    const NodeId p = drawWith(s, poly, {200, 200}, {230, 200});
    selops::transform(s.drawing, s.selection, Affine::rotation({0, 0}, 0.4)); // turned and moved
    const Point firstCorner = shapeOf(s, p).subpaths.front().anchors[0].pos;
    const Shape before = shapeOf(s, p);

    oneStep(s, [&] { optionedit::set(s, s, liveDef("Sides"), 9); });
    const Shape& after = shapeOf(s, p);
    REQUIRE(after.subpaths.front().anchors.size() == 9);
    REQUIRE(isLive(after));
    REQUIRE(near(after.subpaths.front().anchors[0].pos.x, firstCorner.x, 1e-6)); // same place, size and angle
    REQUIRE(near(after.subpaths.front().anchors[0].pos.y, firstCorner.y, 1e-6));
    REQUIRE(after.style == before.style);
    REQUIRE(s.options.polygonSides == 9); // and the next shape gets it
}

TEST_CASE("Live shapes: a slider drag is one undo step", "[live]")
{
    AppState s;
    StarTool star;
    const NodeId t = drawWith(s, star, {100, 100}, {100, 60});
    const Document before = s.drawing.document();
    optionedit::beginGesture(s);
    for (double v : {6.0, 7.0, 8.0, 9.0})
        optionedit::set(s, s, liveDef("Points"), v);
    optionedit::endGesture(s);
    REQUIRE(shapeOf(s, t).subpaths.front().anchors.size() == 18);
    REQUIRE(s.undo());
    REQUIRE(s.drawing.document() == before);
    REQUIRE(shapeOf(s, t).subpaths.front().anchors.size() == 10);
}

TEST_CASE("Live shapes: a rectangle's corner radius stays in document units after scaling", "[live]")
{
    AppState s;
    RectTool rect;
    const NodeId r = drawWith(s, rect, {0, 0}, {100, 50});
    selops::transform(s.drawing, s.selection, Affine::scaling({0, 0}, 2.0, 2.0));
    optionedit::set(s, s, liveDef("Corner radius"), 10);
    const Path& path = shapeOf(s, r).subpaths.front();
    REQUIRE(path.anchors.size() == 8);
    REQUIRE(near(path.anchors[0].pos.x, 10.0, 1e-6)); // 10 units from the left edge
    REQUIRE(near(path.anchors[7].pos.y, 10.0, 1e-6));
    optionedit::set(s, s, liveDef("Corner radius"), 0);
    REQUIRE(shapeOf(s, r).subpaths.front().anchors.size() == 4);
    REQUIRE(isLive(shapeOf(s, r)));
}

TEST_CASE("Live shapes: other options and other shapes are left alone", "[live]")
{
    AppState s;
    PolygonTool poly;
    RectTool rect;
    EllipseTool ellipse;
    const NodeId p = drawWith(s, poly, {200, 200}, {230, 200});
    const NodeId r = drawWith(s, rect, {0, 0}, {60, 40});
    const NodeId e = drawWith(s, ellipse, {300, 0}, {350, 50});
    s.selection.set({p, r, e});
    const Shape rectBefore = shapeOf(s, r);
    const Shape ellipseBefore = shapeOf(s, e);
    optionedit::set(s, s, liveDef("Sides"), 5);
    REQUIRE(shapeOf(s, p).subpaths.front().anchors.size() == 5);
    REQUIRE(shapeOf(s, r) == rectBefore); // not a polygon
    REQUIRE(shapeOf(s, e) == ellipseBefore);
}

TEST_CASE("Live shapes: editing single anchors makes a shape an ordinary path", "[live]")
{
    AppState s;
    StarTool star;
    const NodeId t = drawWith(s, star, {100, 100}, {100, 60});
    s.selection.addAnchor({t, 0, 0});
    s.selection.addAnchor({t, 0, 1});
    selops::deleteAnchors(s.drawing, s.selection);
    REQUIRE_FALSE(isLive(shapeOf(s, t)));
    s.selection.only(t);
    const Shape edited = shapeOf(s, t);
    optionedit::set(s, s, liveDef("Points"), 8);
    REQUIRE(shapeOf(s, t) == edited); // nothing to remake it from
}

TEST_CASE("Live shapes: a stale record is never used", "[live]")
{
    AppState s;
    PolygonTool poly;
    const NodeId p = drawWith(s, poly, {200, 200}, {230, 200});
    Shape moved = shapeOf(s, p);
    moved.subpaths = transformed(moved.subpaths, Affine::translation({5, 5})); // the path moved, the record did not
    s.drawing.replaceShapes({moved});
    REQUIRE_FALSE(isLive(shapeOf(s, p)));
    s.selection.only(p);
    optionedit::set(s, s, liveDef("Sides"), 12);
    REQUIRE(shapeOf(s, p) == moved);
}

TEST_CASE("Live shapes: the bar follows the selection", "[live]")
{
    AppState s;
    StarTool star;
    PolygonTool poly;
    drawWith(s, star, {100, 100}, {100, 60});
    optionedit::set(s, s, liveDef("Points"), 8);
    drawWith(s, poly, {300, 300}, {330, 300});
    s.selectTool(ToolId::Select);
    REQUIRE(optionedit::barTool(s, s) == ToolId::Polygon); // the selected shape's
    s.selection.clear();
    REQUIRE(optionedit::barTool(s, s) == ToolId::Select);
    s.options.starPoints = 3;
    s.selection.only(s.drawing.shapes()[0].id);
    optionedit::syncFromSelection(s, s);
    REQUIRE(s.options.starPoints == 8); // the sliders show the selected star
    REQUIRE(optionedit::barTool(s, s) == ToolId::Star);
}

TEST_CASE("Live shapes: Make Compound Path ends the record, and the file keeps it", "[live]")
{
    AppState s;
    RectTool rect;
    const NodeId a = drawWith(s, rect, {0, 0}, {100, 100});
    const NodeId b = drawWith(s, rect, {30, 30}, {60, 60});
    PolygonTool poly;
    const NodeId p = drawWith(s, poly, {300, 300}, {330, 300});

    std::stringstream ss;
    litevector::write(ss, s.drawing);
    Drawing reread;
    REQUIRE(litevector::read(ss, reread));
    REQUIRE(reread.shapes().size() == 3);
    for (const Shape& shape : reread.shapes())
        REQUIRE(isLive(shape));
    REQUIRE(reread.shapes()[2].live == shapeOf(s, p).live);
    REQUIRE(reread.shapes()[0].live == shapeOf(s, a).live);

    s.selection.set({a, b});
    selops::makeCompound(s.drawing, s.selection);
    REQUIRE_FALSE(shapeOf(s, a).live.has_value());
    selops::releaseCompound(s.drawing, s.selection);
    REQUIRE_FALSE(shapeOf(s, a).live.has_value());
}

TEST_CASE("Live shapes: a file with an unknown kind or impossible numbers is refused", "[live]")
{
    AppState s;
    PolygonTool poly;
    drawWith(s, poly, {200, 200}, {230, 200});
    std::stringstream good;
    litevector::write(good, s.drawing);
    const std::string text = good.str();
    const std::size_t at = text.find(" 2 0 0 0 6 50 "); // kind Polygon, count 6, innerPercent 50
    REQUIRE(at != std::string::npos);
    auto with = [&](const std::string& from, const std::string& to)
    {
        std::string bad = text;
        bad.replace(at, from.size(), to);
        std::stringstream in(bad);
        Drawing d;
        return litevector::read(in, d);
    };
    REQUIRE(with(" 2 0 0 0 6 50 ", " 2 0 0 0 6 50 "));
    REQUIRE_FALSE(with(" 2 0 0 0 6 50 ", " 9 0 0 0 6 50 ")); // kind 9
    REQUIRE_FALSE(with(" 2 0 0 0 6 50 ", " 2 0 0 0 2 50 ")); // two sides
    REQUIRE_FALSE(with(" 2 0 0 0 6 50 ", " 2 0 0 0 6 0 "));  // inner radius 0%
    REQUIRE_FALSE(with(" 2 0 0 0 6 50 ", " 2 -1 0 0 6 50 ")); // negative width
}
