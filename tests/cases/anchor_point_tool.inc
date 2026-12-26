// The Anchor Point tool: adding, removing and converting anchors.

namespace
{
// An open, curved path of two anchors, added and left unselected.
NodeId addArch(ToolRig& r)
{
    Shape s;
    s.subpaths = {Path{{Anchor{{0, 100}, {}, {0, -100}, false}, Anchor{{100, 100}, {0, -100}, {}, false}}, false}};
    s.style = r.style;
    return r.drawing.addShape(s);
}
} // namespace

TEST_CASE("Nearest point on a cubic", "[bezier][anchorpoint]")
{
    const Cubic c{{0, 100}, {0, 0}, {100, 0}, {100, 100}};
    for (double t : {0.05, 0.3, 0.5, 0.77})
    {
        const auto n = bezier::nearest(c, c.at(t));
        REQUIRE(std::fabs(n.t - t) < 1e-5);
        REQUIRE(n.distance < 1e-5);
    }
    REQUIRE(bezier::nearest(c, {-20, 120}).t == Catch::Approx(0.0).margin(1e-6));
}

TEST_CASE("Inserting an anchor keeps the curve's shape, on every kind of segment", "[anchors][anchorpoint]")
{
    const Path before{{Anchor{{0, 100}, {-30, 10}, {0, -100}, false}, Anchor{{100, 100}, {20, -80}, {40, 40}, false}}, true};
    for (std::size_t seg = 0; seg < 2; ++seg) // the second is the closing one
        for (double t : {0.2, 0.5, 0.9})
        {
            const Path after = anchorops::insertAnchor(before, seg, t);
            REQUIRE(after.anchors.size() == 3);
            REQUIRE(after.anchors[seg + 1].smooth);
            const Cubic whole = before.segment(seg), first = after.segment(seg), second = after.segment(seg + 1);
            for (int i = 0; i <= 8; ++i)
            {
                const double u = i / 8.0;
                REQUIRE(distance(first.at(u), whole.at(u * t)) < 1e-9);
                REQUIRE(distance(second.at(u), whole.at(t + u * (1 - t))) < 1e-9);
            }
        }
}

TEST_CASE("Inserting on a straight segment makes a corner; bad input changes nothing", "[anchors][anchorpoint]")
{
    const Path line{{Anchor{{0, 0}, {}, {}, false}, Anchor{{100, 0}, {}, {}, false}}, false};
    const Path after = anchorops::insertAnchor(line, 0, 0.5);
    REQUIRE(after.anchors.size() == 3);
    REQUIRE(after.anchors[1] == Anchor{{50, 0}, {}, {}, false});
    REQUIRE(anchorops::insertAnchor(line, 1, 0.5) == line);
    REQUIRE(anchorops::insertAnchor(line, 0, 0.0) == line);
    REQUIRE(anchorops::insertAnchor(line, 0, 1.0) == line);
}

TEST_CASE("Anchor Point: a click on a segment adds an anchor in one step", "[anchorpoint]")
{
    ToolRig r;
    AnchorPointTool tool;
    const NodeId id = addArch(r);
    const Shape original = *r.drawing.find(id);
    clickWith(tool, r, {50, 26}); // the top of the arch is at (50, 25)
    const Path& path = r.drawing.find(id)->subpaths[0];
    REQUIRE(path.anchors.size() == 3);
    REQUIRE(distance(path.anchors[1].pos, {50, 25}) < 1e-4);
    REQUIRE(r.selection.hasAnchor(AnchorRef{id, 0, 1}));
    r.drawing.undo();
    REQUIRE(*r.drawing.find(id) == original);
}

TEST_CASE("Anchor Point: a click on an anchor removes it, but not on an unselected shape", "[anchorpoint]")
{
    ToolRig r;
    AnchorPointTool tool;
    const NodeId id = r.drawing.addShape(testRect(0, 0, 100, 100));
    clickWith(tool, r, {0, 0}); // only selects
    REQUIRE(r.selection.has(id));
    REQUIRE(r.drawing.find(id)->subpaths[0].anchors.size() == 4);
    clickWith(tool, r, {0, 0});
    REQUIRE(r.drawing.find(id)->subpaths[0].anchors.size() == 3);
    REQUIRE(r.selection.has(id));
    REQUIRE(r.selection.anchors().empty());
    r.drawing.undo();
    REQUIRE(r.drawing.find(id)->subpaths[0].anchors.size() == 4);
}

TEST_CASE("Anchor Point: removing an anchor of a two-anchor path removes the shape", "[anchorpoint]")
{
    ToolRig r;
    AnchorPointTool tool;
    const NodeId id = addArch(r);
    r.selection.only(id);
    clickWith(tool, r, {0, 100});
    REQUIRE(r.drawing.shapes().empty());
    REQUIRE(r.selection.empty());
}

TEST_CASE("Anchor Point: Alt-click converts, dragging an anchor pulls handles", "[anchorpoint]")
{
    ToolRig r;
    AnchorPointTool tool;
    const NodeId id = r.drawing.addShape(testRect(0, 0, 100, 100));
    r.selection.only(id);
    auto anchor = [&] { return r.drawing.find(id)->subpaths[0].anchors[0]; };

    clickWith(tool, r, {0, 0}, withMods(false, true));
    REQUIRE(anchor().smooth);
    clickWith(tool, r, {0, 0}, withMods(false, true));
    REQUIRE_FALSE(anchor().smooth);
    REQUIRE(isZero(anchor().out));

    dragWith(tool, r, {0, 0}, {30, -10});
    REQUIRE(anchor().smooth);
    REQUIRE(anchor().pos == Point{0, 0});
    REQUIRE(anchor().out == Point{30, -10});
    REQUIRE(anchor().in == Point{-30, 10});
    r.drawing.undo(); // the whole drag
    REQUIRE(isZero(anchor().out));
}

TEST_CASE("Anchor Point: dragging a handle moves it alone", "[anchorpoint]")
{
    ToolRig r;
    AnchorPointTool tool;
    const NodeId id = r.drawing.addShape(testRect(0, 0, 100, 100));
    r.selection.only(id);
    dragWith(tool, r, {0, 0}, {30, 0});
    dragWith(tool, r, {30, 0}, {0, 40});
    const Anchor a = r.drawing.find(id)->subpaths[0].anchors[0];
    REQUIRE(a.out == Point{0, 40});
    REQUIRE(a.in == Point{-30, 0});
    REQUIRE_FALSE(a.smooth);
}

TEST_CASE("Anchor Point: a cancelled press removes nothing; hidden shapes and empty space", "[anchorpoint]")
{
    ToolRig r;
    AnchorPointTool tool;
    const NodeId id = r.drawing.addShape(testRect(0, 0, 100, 100));
    r.selection.only(id);
    ToolContext c = r.ctx();
    tool.pointerDown(c, {0, 0}, {});
    tool.cancel(c);
    REQUIRE(r.drawing.find(id)->subpaths[0].anchors.size() == 4);
    clickWith(tool, r, {500, 500});
    REQUIRE(r.selection.empty());
}

TEST_CASE("Anchor Point: the Delete key removes the selected anchor, not the shape", "[anchorpoint][edit]")
{
    AppState state;
    const NodeId id = state.drawing.addShape(testRect(0, 0, 100, 100));
    state.selectTool(ToolId::AnchorPoint);
    state.selection.onlyAnchor(AnchorRef{id, 0, 0});
    editcmd::deleteSelection(state);
    REQUIRE(state.drawing.find(id));
    REQUIRE(state.drawing.find(id)->subpaths[0].anchors.size() == 3);
}
