// Simplify and Offset Path: the geometry, compared within a tolerance.

namespace
{
// The smallest and largest distance from points of `of` to the path `to`.
std::pair<double, double> gapRange(const Path& of, const Path& to)
{
    double low = 1e18, high = 0;
    for (std::size_t i = 0; i < of.segmentCount(); ++i)
        for (int k = 0; k <= 20; ++k)
        {
            const Point p = of.segment(i).at(k / 20.0);
            double best = 1e18;
            for (std::size_t j = 0; j < to.segmentCount(); ++j)
                best = std::min(best, bezier::nearest(to.segment(j), p).distance);
            low = std::min(low, best);
            high = std::max(high, best);
        }
    return {low, high};
}

Path polygonPath(const std::vector<Point>& points, bool closed = true)
{
    Path path;
    path.closed = closed;
    for (const Point p : points)
        path.anchors.push_back(Anchor{p, {}, {}, false});
    return path;
}

Path squarePath(double at = 0, double side = 100)
{
    return polygonPath({{at, at}, {at + side, at}, {at + side, at + side}, {at, at + side}});
}

Bounds boundsOf(const Path& p) { return must(pathBounds(p)); }
} // namespace

TEST_CASE("Simplify: many short segments become a few curves within the tolerance", "[simplify]")
{
    std::vector<Point> points = circleStroke({200, 200}, 100, 120);
    points.pop_back();
    const Path dense = polygonPath(points);
    const Path simple = pathsimplify::simplify(dense, 1.5);
    REQUIRE(simple.closed);
    REQUIRE(simple.anchors.size() <= 8);
    REQUIRE(gapRange(simple, dense).second < 2.0);
    REQUIRE(gapRange(dense, simple).second < 2.0);
}

TEST_CASE("Simplify: corners stay, extra anchors on straight sides go, nothing to gain changes nothing", "[simplify]")
{
    const Path busy = polygonPath({{0, 0}, {25, 0}, {50, 0}, {100, 0}, {100, 100}, {50, 100}, {0, 100}, {0, 40}});
    const Path simple = pathsimplify::simplify(busy, 1);
    REQUIRE(simple.anchors.size() == 4);
    REQUIRE(gapRange(busy, simple).second < 1e-6);
    REQUIRE(pathsimplify::simplify(squarePath(), 1) == squarePath());
}

TEST_CASE("Offset: a square grows and shrinks, with each kind of join", "[offset]")
{
    const Path square = squarePath();
    const Path out = pathoffset::offset(square, 10);
    REQUIRE(out.closed);
    REQUIRE(out.anchors.size() == 4);
    REQUIRE(boundsOf(out).x0 == Catch::Approx(-10));
    REQUIRE(boundsOf(out).x1 == Catch::Approx(110));
    const Path in = pathoffset::offset(square, -10);
    REQUIRE(in.anchors.size() == 4);
    REQUIRE(boundsOf(in).x0 == Catch::Approx(10));
    REQUIRE(boundsOf(in).y1 == Catch::Approx(90));

    REQUIRE(pathoffset::offset(square, 10, pathoffset::Join::Bevel).anchors.size() == 8);
    const auto [low, high] = gapRange(pathoffset::offset(square, 10, pathoffset::Join::Round), square);
    REQUIRE(low > 9.95);
    REQUIRE(high < 10.05);
}

TEST_CASE("Offset: curves stay at the distance; open paths go to one side", "[offset]")
{
    const Path circle = shape::ellipsePath(Bounds{0, 0, 200, 200});
    for (const double d : {15.0, -15.0})
    {
        const Path moved = pathoffset::offset(circle, d);
        const auto [low, high] = gapRange(moved, circle);
        REQUIRE(low > 14.6);
        REQUIRE(high < 15.4);
        REQUIRE(moved.anchors.size() <= 8);
    }
    const Path line = polygonPath({{0, 0}, {100, 0}}, false);
    const Path beside = pathoffset::offset(line, 5);
    REQUIRE_FALSE(beside.closed);
    REQUIRE(distance(beside.anchors.front().pos, {0, -5}) < 1e-9);
    REQUIRE(distance(beside.anchors.back().pos, {100, -5}) < 1e-9);
}

TEST_CASE("Offset Path command: outwards goes under, holes shrink, one step", "[offset][ops]")
{
    Drawing d;
    Shape ring;
    ring.subpaths = {squarePath(0, 100), squarePath(30, 40)}; // the second is a hole
    const NodeId id = d.addShape(ring);
    const NodeId other = d.addShape(testRect(200, 0, 50, 50));
    Selection sel;
    sel.set({id, other});
    REQUIRE(selops::offsetShapes(d, sel, 5) == 2);
    REQUIRE(d.shapes().size() == 4);
    REQUIRE(d.shapes()[1].id == id);
    REQUIRE(d.shapes()[3].id == other);
    const Shape& grown = d.shapes()[0];
    REQUIRE(boundsOf(grown.subpaths[0]).x0 == Catch::Approx(-5));
    REQUIRE(boundsOf(grown.subpaths[1]).x0 == Catch::Approx(35));
    REQUIRE_FALSE(validateDocument(d.document()).has_value());
    d.undo();
    REQUIRE(d.shapes().size() == 2);
}

TEST_CASE("Offset Path command: shrunk past nothing gives nothing", "[offset][ops]")
{
    Drawing d;
    Selection sel;
    sel.only(d.addShape(testRect(0, 0, 10, 10)));
    REQUIRE(selops::offsetShapes(d, sel, -8) == 0);
    REQUIRE(d.shapes().size() == 1);
}

TEST_CASE("The path dialog: opens with a selection, rejects bad input, runs and remembers", "[offset][simplify][edit]")
{
    AppState state;
    pathcmd::open(state, pathcmd::Command::Offset);
    REQUIRE_FALSE(state.overlays().isOpen(Overlay::PathDialog));
    state.selection.only(state.drawing.addShape(testRect(0, 0, 100, 100)));
    pathcmd::open(state, pathcmd::Command::Offset);
    REQUIRE(state.overlays().dialogOpen());
    REQUIRE_FALSE(pathcmd::confirm(state, "abc"));
    REQUIRE_FALSE(pathcmd::confirm(state, "0"));
    REQUIRE(state.overlays().isOpen(Overlay::PathDialog));
    REQUIRE(pathcmd::confirm(state, "-4 px"));
    REQUIRE_FALSE(state.overlays().isOpen(Overlay::PathDialog));
    REQUIRE(state.drawing.shapes().size() == 2);
    REQUIRE(state.offsetDistance == -4);
}
