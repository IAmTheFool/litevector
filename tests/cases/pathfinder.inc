// Divide, Trim, Merge, Crop, Outline and Minus Back.

namespace
{
constexpr PathfinderOp kPathfinds[] = {PathfinderOp::Divide,  PathfinderOp::Trim,    PathfinderOp::Merge,
                                       PathfinderOp::Crop,    PathfinderOp::Outline, PathfinderOp::MinusBack};

std::size_t shapeCount(const AppState& s) { return s.drawing.shapes().size(); }
} // namespace

TEST_CASE("Pathfinder: two overlapping boxes", "[pathfinder]")
{
    const struct
    {
        PathfinderOp op;
        std::size_t shapes;
    } cases[] = {{PathfinderOp::Divide, 3},  {PathfinderOp::Trim, 2},    {PathfinderOp::Merge, 1},
                 {PathfinderOp::Crop, 1},    {PathfinderOp::Outline, 12}, {PathfinderOp::MinusBack, 1}};
    for (const auto& c : cases)
    {
        TwoBoxes t; // both the same look, so Merge makes one
        const Shape before = shapeOf(t.s, t.bottom);
        editcmd::pathfind(t.s, c.op);
        CHECK(shapeCount(t.s) == c.shapes);
        t.s.undo(); // one step
        REQUIRE(shapeCount(t.s) == 2);
        REQUIRE(shapeOf(t.s, t.bottom) == before);
        t.s.redo();
        CHECK(shapeCount(t.s) == c.shapes);
    }
}

TEST_CASE("Pathfinder: Trim and Crop drop strokes, Divide keeps them", "[pathfinder]")
{
    for (const PathfinderOp op : {PathfinderOp::Divide, PathfinderOp::Trim, PathfinderOp::Crop})
    {
        TwoBoxes t;
        editcmd::pathfind(t.s, op);
        for (const Shape& shape : t.s.drawing.shapes())
            CHECK(shape.style.stroke.has_value() == (op == PathfinderOp::Divide));
    }
}

TEST_CASE("Pathfinder: Merge joins touching boxes of one color only", "[pathfinder]")
{
    const auto box = [](double x0, double x1, int color)
    { return pathcheck::painted(testRect(x0, 0, x1, 10).subpaths, color); };
    Drawing d;
    Selection sel;
    sel.set(d.addShapes({box(0, 10, 1), box(10, 20, 1), box(20, 30, 2), box(50, 60, 1)}));
    REQUIRE(selops::pathfind(d, sel, PathfinderOp::Merge) == selops::CombineOutcome::Done);
    REQUIRE(d.shapes().size() == 3); // the first two joined, the far one apart
}

TEST_CASE("Pathfinder: an unfilled shape hides nothing", "[pathfinder]")
{
    Shape ring = testRect(0, 0, 100, 100);
    ring.style.fill.reset();
    Drawing d;
    Selection sel;
    sel.set(d.addShapes({pathcheck::painted(testRect(20, 20, 60, 60).subpaths, 1), ring}));
    REQUIRE(selops::pathfind(d, sel, PathfinderOp::Trim) == selops::CombineOutcome::Done);
    REQUIRE(d.shapes().size() == 1);
    REQUIRE(must(pathsBounds(d.shapes()[0].subpaths)) == Bounds{20, 20, 60, 60});
}

TEST_CASE("Pathfinder: refusals leave the drawing alone", "[pathfinder]")
{
    const Shape low = testRect(0, 0, 10, 10), apart = testRect(50, 50, 60, 60), cover = testRect(-5, -5, 20, 20);
    const auto run = [](const Shape& a, const Shape& b, PathfinderOp op)
    {
        Drawing d;
        Selection sel;
        sel.set(d.addShapes({a, b}));
        const auto outcome = selops::pathfind(d, sel, op);
        CHECK(d.shapes().size() == 2);
        return outcome;
    };
    CHECK(run(low, apart, PathfinderOp::Crop) == selops::CombineOutcome::Nothing);
    CHECK(run(cover, low, PathfinderOp::MinusBack) == selops::CombineOutcome::Nothing);
    Shape line = low;
    line.subpaths[0].closed = false;
    for (const PathfinderOp op : kPathfinds)
        if (op != PathfinderOp::Outline)
            CHECK(run(line, apart, op) == selops::CombineOutcome::OpenPath);
}

TEST_CASE("Pathfinder: Outline cuts lines where they cross, once each", "[pathfinder]")
{
    const auto count = [](const Shape& a, const Shape& b)
    {
        Drawing d;
        Selection sel;
        sel.set(d.addShapes({a, b}));
        REQUIRE(selops::pathfind(d, sel, PathfinderOp::Outline) == selops::CombineOutcome::Done);
        return d.shapes().size();
    };
    CHECK(count(testRect(0, 0, 10, 10), testRect(0, 0, 10, 10)) == 4);  // the same box twice
    CHECK(count(testRect(0, 0, 10, 10), testRect(10, 0, 20, 10)) == 7); // one shared side
    // An ellipse alone in its place keeps its four curves.
    Shape ellipse = testRect(100, 100, 110, 110);
    ellipse.subpaths = {shape::ellipsePath({100, 100, 160, 140})};
    CHECK(count(testRect(0, 0, 10, 10), ellipse) == 8);
}

TEST_CASE("Pathfinder: every operation agrees with sample points", "[pathfinder]")
{
    const auto box = [](double x0, double y0, double x1, double y1, int n)
    { return pathcheck::painted(testRect(x0, y0, x1, y1).subpaths, n); };
    const auto oval = [](const Bounds& b, int n) { return pathcheck::painted({shape::ellipsePath(b)}, n); };
    const std::vector<std::vector<Shape>> scenes{
        {box(0, 0, 100, 100, 1), box(50, 50, 150, 150, 2)},
        {box(0, 0, 100, 100, 1), box(25, 25, 75, 75, 2)},    // one inside the other
        {box(0, 0, 100, 100, 1), box(100, 0, 200, 100, 2)},  // a shared side
        {box(0, 0, 100, 100, 1), box(0, 0, 100, 100, 2)},    // the same place
        {oval({0, 0, 100, 100}, 1), oval({60, 0, 160, 100}, 2), oval({30, 50, 130, 150}, 3)},
        {box(0, 0, 200, 40, 1), oval({20, -20, 90, 70}, 2), box(60, 10, 180, 90, 3), oval({40, 30, 160, 110}, 4)},
    };
    for (std::size_t i = 0; i < scenes.size(); ++i)
        for (const PathfinderOp op : kPathfinds)
        {
            INFO("scene " << i << ", operation " << static_cast<int>(op));
            CHECK(pathcheck::judge(scenes[i], op) == "");
        }
}

TEST_CASE("Pathfinder: grouped shapes leave a sound document", "[pathfinder]")
{
    for (const PathfinderOp op : kPathfinds)
    {
        TwoBoxes t;
        const NodeId group = t.s.drawing.group({t.bottom, t.top});
        REQUIRE(group != 0);
        t.s.selection.set({group});
        editcmd::pathfind(t.s, op);
        INFO("operation " << static_cast<int>(op));
        CHECK_FALSE(validateDocument(t.s.drawing.document()).has_value());
        t.s.undo();
        CHECK(shapeCount(t.s) == 2);
    }
}
