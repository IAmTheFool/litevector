// Eraser, Path Eraser, Knife and the path commands.

namespace
{
double areaOf(const Drawing& d)
{
    double sum = 0;
    for (const Shape& s : d.shapes())
        for (const Path& p : s.subpaths)
            sum += selops::detail::winding(selops::detail::sampled(p)) / 2;
    return std::abs(sum);
}

Path lineFrom(Point a, Point b)
{
    return shape::linePath(a, b);
}
} // namespace

TEST_CASE("Cutting: random knife and eraser strokes keep the area right", "[cut]")
{
    std::mt19937 random(7);
    std::uniform_real_distribution<double> at(5, 95);
    for (int i = 0; i < 40; ++i)
    {
        const Path line = lineFrom({-10, at(random)}, {110, at(random)});
        Drawing knifed, erased;
        const NodeId a = knifed.addShape(testRect(0, 0, 100, 100));
        const NodeId b = erased.addShape(testRect(0, 0, 100, 100));
        REQUIRE(selops::knife(knifed, {a}, line));
        REQUIRE(knifed.shapes().size() == 2);
        REQUIRE(areaOf(knifed) == Catch::Approx(10000).margin(5));
        REQUIRE(selops::erase(erased, {b}, line, 4));
        const double length = std::hypot(100.0, (line.anchors[1].pos.y - line.anchors[0].pos.y) * 100 / 120);
        REQUIRE(areaOf(erased) < 10000 - 2 * length);
        REQUIRE(areaOf(erased) > 10000 - 5 * length);
        erased.undo();
        REQUIRE(erased.shapes().size() == 1); // one step
    }
}

TEST_CASE("Cutting: the Path Eraser opens a closed path", "[cut]")
{
    Drawing d;
    const NodeId id = d.addShape(testRect(0, 0, 100, 100));
    REQUIRE(selops::erasePaths(d, {id}, lineFrom({50, -10}, {50, 10}), 10));
    const Path& p = d.shapes()[0].subpaths[0];
    REQUIRE_FALSE(p.closed);
    REQUIRE(p.anchors.front().pos.x == Catch::Approx(55).margin(0.01));
    REQUIRE(p.anchors.back().pos.x == Catch::Approx(45).margin(0.01));
}

TEST_CASE("Cutting: divide below, grid, average, clean up", "[cut]")
{
    Drawing d;
    Selection sel;
    d.addShape(testRect(0, 0, 100, 100));
    sel.only(d.addShape(testRect(50, 0, 150, 100)));
    REQUIRE(selops::divideBelow(d, sel));
    REQUIRE(d.shapes().size() == 2);
    REQUIRE(areaOf(d) == Catch::Approx(10000));

    sel.only(d.shapes()[0].id);
    REQUIRE(selops::splitIntoGrid(d, sel, 2, 2, 10));
    REQUIRE(d.shapes().size() == 5);

    const NodeId id = d.shapes()[0].id;
    sel.only(id);
    sel.onlyAnchor(AnchorRef{id, 0, 0});
    REQUIRE_FALSE(selops::average(d, sel, selops::AverageAxis::Both)); // needs two

    Shape dot;
    dot.subpaths.push_back(Path{});
    dot.subpaths[0].anchors.push_back(Anchor{{1, 1}, {}, {}, false});
    d.addShape(dot);
    REQUIRE(selops::cleanUp(d, sel) == 1);
}
