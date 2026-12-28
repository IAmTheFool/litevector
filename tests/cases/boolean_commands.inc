// Unite, Subtract, Intersect and Exclude as commands on the drawing.

namespace
{
NodeId addBox(AppState& s, const Bounds& b)
{
    RectTool rect;
    return drawWith(s, rect, {b.x0, b.y0}, {b.x1, b.y1});
}

// Whether the fill of the only selected shape covers a point.
bool covers(const AppState& s, Point p)
{
    const Shape& shape = shapeOf(s, s.selection.ids().front());
    return pathsContain(shape.subpaths, shape.fillRule, p);
}

// Two overlapping boxes, both selected.
struct TwoBoxes
{
    AppState s;
    NodeId bottom = addBox(s, {0, 0, 100, 100});
    NodeId top = addBox(s, {50, 50, 150, 150});
    TwoBoxes() { s.selection.set({bottom, top}); }
};
} // namespace

TEST_CASE("The four operations replace the selection by one shape", "[boolean][command]")
{
    const Point onlyBottom{25, 25}, both{75, 75}, onlyTop{125, 125};
    const struct
    {
        BooleanOp op;
        bool bottom, both, top;
    } cases[] = {{BooleanOp::Unite, true, true, true},
                 {BooleanOp::Subtract, true, false, false},
                 {BooleanOp::Intersect, false, true, false},
                 {BooleanOp::Exclude, true, false, true}};
    for (const auto& c : cases)
    {
        TwoBoxes t;
        const Shape bottomBefore = shapeOf(t.s, t.bottom);
        editcmd::combine(t.s, c.op);
        REQUIRE(t.s.drawing.shapes().size() == 1);
        // Subtract keeps the bottom shape, the others the top one.
        REQUIRE(t.s.selection.ids() == std::vector<NodeId>{c.op == BooleanOp::Subtract ? t.bottom : t.top});
        REQUIRE(covers(t.s, onlyBottom) == c.bottom);
        REQUIRE(covers(t.s, both) == c.both);
        REQUIRE(covers(t.s, onlyTop) == c.top);
        REQUIRE_FALSE(isLive(t.s.drawing.shapes()[0]));
        // One undo step brings both back as they were.
        t.s.undo();
        REQUIRE(t.s.drawing.shapes().size() == 2);
        REQUIRE(shapeOf(t.s, t.bottom) == bottomBefore);
        t.s.redo();
        REQUIRE(t.s.drawing.shapes().size() == 1);
    }
}

TEST_CASE("Touching edges and many shapes unite into one outline", "[boolean][command]")
{
    AppState s;
    std::vector<NodeId> ids;
    for (int i = 0; i < 5; ++i)
        ids.push_back(addBox(s, {i * 10.0, 0, i * 10.0 + 10, 10}));
    s.selection.set(ids);
    editcmd::combine(s, BooleanOp::Unite);
    REQUIRE(s.drawing.shapes().size() == 1);
    REQUIRE(s.drawing.shapes()[0].subpaths.size() == 1);
    REQUIRE(s.drawing.shapes()[0].subpaths[0].anchors.size() == 4);
}

TEST_CASE("Subtract takes every shape above from the bottom one", "[boolean][command]")
{
    AppState s;
    const NodeId plate = addBox(s, {0, 0, 100, 100});
    const NodeId one = addBox(s, {10, 10, 30, 30});
    const NodeId two = addBox(s, {20, 20, 50, 50}); // overlaps the first hole
    s.selection.set({plate, one, two});
    editcmd::combine(s, BooleanOp::Subtract);
    REQUIRE(s.drawing.shapes().size() == 1);
    REQUIRE_FALSE(covers(s, {15, 15}));
    REQUIRE_FALSE(covers(s, {25, 25}));
    REQUIRE_FALSE(covers(s, {45, 45}));
    REQUIRE(covers(s, {80, 80}));
}

TEST_CASE("Operations that cannot be done change nothing", "[boolean][command]")
{
    using selops::CombineOutcome;
    AppState s;
    const NodeId a = addBox(s, {0, 0, 10, 10}), far = addBox(s, {50, 50, 60, 60});
    auto run = [&](BooleanOp op) { return selops::combineShapes(s.drawing, s.selection, op); };

    s.selection.only(a);
    REQUIRE(run(BooleanOp::Unite) == CombineOutcome::TooFew);
    s.selection.set({a, far});
    REQUIRE(run(BooleanOp::Intersect) == CombineOutcome::Nothing);
    LineTool line;
    const NodeId open = drawWith(s, line, {0, 0}, {20, 20});
    s.selection.set({a, open});
    REQUIRE(run(BooleanOp::Unite) == CombineOutcome::OpenPath);
    REQUIRE(s.drawing.shapes().size() == 3);
}
