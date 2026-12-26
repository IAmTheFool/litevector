// Continuing, joining and cutting open paths.

namespace
{
NodeId addLine(Drawing& d, Point a, Point b)
{
    Shape s;
    s.subpaths = {shape::linePath(a, b)};
    return d.addShape(s);
}

std::vector<Point> points(const Path& path)
{
    std::vector<Point> out;
    for (const Anchor& a : path.anchors)
        out.push_back(a.pos);
    return out;
}

// For cut points, which are found on the curve and so are exact only to rounding.
bool near(const Path& path, const std::vector<Point>& expected)
{
    if (path.anchors.size() != expected.size())
        return false;
    for (std::size_t i = 0; i < expected.size(); ++i)
        if (distance(path.anchors[i].pos, expected[i]) > 1e-6)
            return false;
    return true;
}
} // namespace

TEST_CASE("Path ops: reversing and cutting keep the curve", "[pathops]")
{
    const Path arch{{Anchor{{0, 100}, {}, {0, -100}, false}, Anchor{{100, 100}, {0, -100}, {}, false}}, false};
    REQUIRE(pathops::reversed(pathops::reversed(arch)) == arch);
    REQUIRE(pathops::reversed(arch).segment(0).at(0.25) == arch.segment(0).at(0.75));

    const Path three = anchorops::insertAnchor(arch, 0, 0.5);
    const auto pieces = pathops::cutAtAnchor(three, 1);
    REQUIRE(pieces.size() == 2);
    REQUIRE(distance(pieces[1].segment(0).at(0.5), arch.segment(0).at(0.75)) < 1e-9);
    REQUIRE(pathops::cutAtAnchor(three, 0).empty());
    REQUIRE(pathops::cutAtAnchor(three, 2).empty());

    const Path square = testRect(0, 0, 10, 10).subpaths[0];
    const auto open = pathops::cutAtAnchor(square, 2);
    REQUIRE(open.size() == 1);
    REQUIRE_FALSE(open[0].closed);
    REQUIRE(open[0].anchors.size() == 5);
    REQUIRE(open[0].anchors.front().pos == open[0].anchors.back().pos);
    REQUIRE(pathops::close(open[0]).anchors.size() == 4);
}

TEST_CASE("Join: two open shapes meet at their nearest ends, in one step", "[pathops][join]")
{
    Drawing d;
    Selection sel;
    const NodeId low = addLine(d, {0, 0}, {10, 0});
    const NodeId high = addLine(d, {30, 0}, {12, 0}); // drawn backwards
    sel.set({low, high});
    REQUIRE(selops::join(d, sel, false));
    REQUIRE(d.shapes().size() == 1);
    REQUIRE(sel.ids() == std::vector<NodeId>{high});
    REQUIRE(points(d.find(high)->subpaths[0]) == std::vector<Point>{{30, 0}, {12, 0}, {10, 0}, {0, 0}});
    d.undo();
    REQUIRE(d.shapes().size() == 2);
}

TEST_CASE("Join: two selected end anchors; other anchors do nothing", "[pathops][join]")
{
    Drawing d;
    Selection sel;
    const NodeId a = addLine(d, {0, 0}, {10, 0});
    const NodeId b = addLine(d, {0, 20}, {10, 20});
    sel.addAnchor({a, 0, 0});
    sel.addAnchor({b, 0, 0});
    REQUIRE(selops::join(d, sel, true));
    REQUIRE(points(d.find(b)->subpaths[0]) == std::vector<Point>{{10, 20}, {0, 20}, {0, 0}, {10, 0}});
    sel.onlyAnchor({b, 0, 1});
    sel.addAnchor({b, 0, 2}); // not ends
    REQUIRE_FALSE(selops::join(d, sel, true));
    sel.onlyAnchor({b, 0, 0});
    sel.addAnchor({b, 0, 3}); // the two ends of one path
    REQUIRE(selops::join(d, sel, true));
    REQUIRE(d.find(b)->subpaths[0].closed);
}

TEST_CASE("Scissors: cutting a line gives two shapes; a closed path opens", "[scissors]")
{
    ToolRig r;
    ScissorsTool tool;
    const NodeId line = addLine(r.drawing, {0, 0}, {100, 0});
    clickWith(tool, r, {40, 0});
    REQUIRE(r.drawing.shapes().size() == 2);
    REQUIRE(near(r.drawing.find(line)->subpaths[0], {{0, 0}, {40, 0}}));
    const NodeId second = r.drawing.shapes()[1].id;
    REQUIRE(near(r.drawing.find(second)->subpaths[0], {{40, 0}, {100, 0}}));
    REQUIRE(r.selection.ids() == std::vector<NodeId>{second});
    REQUIRE_FALSE(validateDocument(r.drawing.document()).has_value());
    r.drawing.undo();
    REQUIRE(r.drawing.shapes().size() == 1);
    r.drawing.redo();
    REQUIRE(r.drawing.shapes().size() == 2);

    clickWith(tool, r, {100, 0}); // an end: nothing to cut
    REQUIRE(r.drawing.shapes().size() == 2);

    const NodeId square = r.drawing.addShape(testRect(0, 50, 100, 100));
    clickWith(tool, r, {50, 50});
    const Path& path = r.drawing.find(square)->subpaths[0];
    REQUIRE_FALSE(path.closed);
    REQUIRE(path.anchors.size() == 6);
    REQUIRE(path.anchors.front().pos == path.anchors.back().pos);
}

TEST_CASE("Pen: starting on an end continues that path, from either end", "[pen][continue]")
{
    for (const bool atEnd : {true, false})
    {
        ToolRig r;
        PenTool pen;
        const NodeId id = addLine(r.drawing, {0, 0}, {50, 0});
        clickWith(pen, r, atEnd ? Point{50, 0} : Point{0, 0});
        clickWith(pen, r, {60, 60});
        ToolContext c = r.ctx();
        pen.finish(c);
        REQUIRE(r.drawing.shapes().size() == 1);
        const auto expected = atEnd ? std::vector<Point>{{0, 0}, {50, 0}, {60, 60}} : std::vector<Point>{{60, 60}, {0, 0}, {50, 0}};
        REQUIRE(points(r.drawing.find(id)->subpaths[0]) == expected);
        r.drawing.undo();
        REQUIRE(r.drawing.find(id)->subpaths[0].anchors.size() == 2);
    }
}

TEST_CASE("Pen: taking an end and finishing records nothing; a deleted source drops the work", "[pen][continue]")
{
    ToolRig r;
    PenTool pen;
    const NodeId id = addLine(r.drawing, {0, 0}, {50, 0});
    const unsigned before = r.drawing.revision();
    clickWith(pen, r, {50, 0});
    ToolContext c = r.ctx();
    pen.finish(c);
    REQUIRE(r.drawing.revision() == before);
    clickWith(pen, r, {50, 0});
    clickWith(pen, r, {60, 60});
    r.drawing.removeShapes({id});
    pen.finish(c);
    REQUIRE(r.drawing.shapes().empty());
}

TEST_CASE("Pen: clicking another path's end joins them", "[pen][continue]")
{
    ToolRig r;
    PenTool pen;
    const NodeId a = addLine(r.drawing, {0, 0}, {50, 0});
    const NodeId b = addLine(r.drawing, {100, 0}, {150, 0});
    clickWith(pen, r, {50, 0});
    clickWith(pen, r, {100, 0});
    REQUIRE(r.drawing.shapes().size() == 1);
    REQUIRE(points(r.drawing.find(a)->subpaths[0]) == std::vector<Point>{{0, 0}, {50, 0}, {100, 0}, {150, 0}});
    REQUIRE(pen.path().anchors.empty());
    r.drawing.undo();
    REQUIRE(r.drawing.find(b));

    clickWith(pen, r, {70, 70}); // a new path that ends on b becomes part of b
    clickWith(pen, r, {150, 0});
    REQUIRE(r.drawing.shapes().size() == 2);
    REQUIRE(points(r.drawing.find(b)->subpaths[0]) == std::vector<Point>{{100, 0}, {150, 0}, {70, 70}});
}

TEST_CASE("Pen: a point that snaps onto another path's end joins it", "[pen][continue]")
{
    ToolRig r;
    r.snap.enabled = true;
    PenTool pen;
    const NodeId b = addLine(r.drawing, {100, 0}, {150, 0});
    clickWith(pen, r, {20, 40});
    clickWith(pen, r, {93, 0}); // 7 units off: beyond a click, within snapping
    REQUIRE(pen.path().anchors.empty());
    REQUIRE(points(r.drawing.find(b)->subpaths[0]) == std::vector<Point>{{20, 40}, {100, 0}, {150, 0}});
}
