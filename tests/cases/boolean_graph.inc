// The inputs of a boolean operation cut into edges that meet only at vertices.

namespace
{
boolean::Graph graphOf(const BooleanOperand& a, const BooleanOperand& b)
{
    boolean::Graph g = must(boolean::buildGraph(a, b));
    REQUIRE(oracle::unbalancedVertices(g) == 0);
    REQUIRE(oracle::crossings(g) == 0);
    REQUIRE(oracle::judgeGraph(a, b, g).wrong == 0);
    return g;
}

BooleanOperand square(double x0, double y0, double x1, double y1) { return {{shape::rectPath({x0, y0, x1, y1})}}; }
} // namespace

TEST_CASE("Overlapping squares are cut where they cross", "[boolean][graph]")
{
    const auto g = graphOf(square(0, 0, 20, 20), square(10, 10, 30, 30));
    REQUIRE(g.vertices.size() == 10);
    REQUIRE(g.edges.size() == 12);
}

TEST_CASE("Edges that lie on each other become one", "[boolean][graph]")
{
    const auto same = graphOf(square(0, 0, 10, 10), square(0, 0, 10, 10));
    REQUIRE(same.edges.size() == 4);
    for (const boolean::Edge& e : same.edges)
    {
        REQUIRE(e.windA == 1);
        REQUIRE(e.windB == 1);
    }
    // Side by side: the shared side is one edge, run opposite ways.
    const auto beside = graphOf(square(0, 0, 10, 10), square(10, 0, 20, 10));
    REQUIRE(beside.edges.size() == 7);
    REQUIRE(std::count_if(beside.edges.begin(), beside.edges.end(), [](const boolean::Edge& e)
                          { return e.windA != 0 && e.windB != 0; }) == 1);
    // A part of a side shared.
    REQUIRE(graphOf(square(0, 0, 10, 10), square(10, 5, 20, 15)).edges.size() == 9);
}

TEST_CASE("Outlines that cancel leave nothing", "[boolean][graph]")
{
    const Path p = shape::rectPath({0, 0, 10, 10});
    REQUIRE(graphOf({{p, pathops::reversed(p)}}, {}).edges.empty());
    REQUIRE(graphOf({}, {}).edges.empty());
}

TEST_CASE("Self-crossing paths are cut at the crossing", "[boolean][graph]")
{
    Path bow;
    for (const Point at : {Point{0, 0}, Point{100, 100}, Point{100, 0}, Point{0, 100}})
        bow.anchors.push_back({at, {}, {}});
    bow.closed = true;
    const auto g = graphOf({{bow}}, {});
    REQUIRE(g.vertices.size() == 5);
    REQUIRE(g.edges.size() == 6);

    // One curve that loops over itself, on an open path: filling closes it.
    Path loop;
    loop.anchors = {{{0, 0}, {}, {150, 100}}, {{100, 0}, {-150, 100}, {}}};
    REQUIRE(graphOf({{loop}}, {}).edges.size() > 3);
}

TEST_CASE("Curves that touch share a vertex", "[boolean][graph]")
{
    const BooleanOperand a{{shape::ellipsePath({0, 0, 20, 20})}};
    for (const Bounds& other : {Bounds{20, 0, 40, 20}, Bounds{0, 5, 10, 15}, Bounds{14, 14, 34, 34}})
        graphOf(a, {{shape::ellipsePath(other)}});
}

TEST_CASE("Pieces remember the curve they were cut from", "[boolean][graph]")
{
    const BooleanOperand a{{shape::ellipsePath({0, 0, 40, 40})}}, b{{shape::ellipsePath({20, 10, 60, 50})}};
    for (const boolean::Edge& e : graphOf(a, b).edges)
    {
        const Path& path = e.windA != 0 ? a.paths[0] : b.paths[0];
        const Cubic original = path.segment(e.source % 4);
        REQUIRE(distance(original.at(e.from), e.c.p0) < 1e-4);
        REQUIRE(distance(original.at(e.to), e.c.p3) < 1e-4);
    }
}

TEST_CASE("Uncut segments keep their whole range", "[boolean][graph]")
{
    for (const boolean::Edge& e : graphOf(square(0, 0, 10, 10), {}).edges)
    {
        REQUIRE(e.from == 0.0);
        REQUIRE(e.to == 1.0);
    }
}

TEST_CASE("Tiny, huge and far-off drawings are cut the same way", "[boolean][graph]")
{
    for (const auto& [size, at] : {std::pair{0.001, 0.0}, std::pair{1e6, 0.0}, std::pair{0.5, 1e5}})
    {
        auto circle = [&, s = size, o = at](double x)
        { return BooleanOperand{{shape::ellipsePath({o + x * s, o, o + (x + 1) * s, o + s})}}; };
        const auto g = must(boolean::buildGraph(circle(0), circle(0.5)));
        REQUIRE(oracle::unbalancedVertices(g) == 0);
        REQUIRE(g.vertices.size() == 10);
        REQUIRE(g.edges.size() == 12);
    }
}

TEST_CASE("Random shapes give a sound graph", "[boolean][graph]")
{
    std::mt19937 rng(11);
    auto number = [&](int lo, int hi) { return std::uniform_int_distribution<int>(lo, hi)(rng); };
    // Squares and circles on a coarse grid: many shared sides and touches.
    auto gridShape = [&]
    {
        const double x = number(0, 4) * 10, y = number(0, 4) * 10, r = number(1, 3) * 10;
        return number(0, 1) != 0 ? shape::ellipsePath({x, y, x + r, y + r}) : shape::rectPath({x, y, x + r, y + r});
    };
    auto blob = [&]
    {
        Path p;
        p.closed = true;
        for (int i = 0, n = number(2, 5); i < n; ++i)
        {
            auto offset = [&] { const double x = number(-60, 60); return Point{x, static_cast<double>(number(-60, 60))}; };
            Anchor a;
            a.pos = {static_cast<double>(number(0, 100)), static_cast<double>(number(0, 100))};
            a.in = offset();
            a.out = offset();
            p.anchors.push_back(a);
        }
        return p;
    };
    for (int n = 0; n < 40; ++n)
    {
        graphOf({{gridShape(), gridShape()}}, {{gridShape(), gridShape()}});
        graphOf({{blob()}}, {{blob()}});
    }
}
