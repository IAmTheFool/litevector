// The Selection tool (black arrow) and the Direct Selection tool (white arrow).

namespace
{
// A rig with one big square (0..100) and a far one (300..400), neither selected.
struct SelectRig : ToolRig
{
    NodeId a = 0, b = 0;
    SelectTool select;
    DirectSelectTool direct;
    SelectRig()
    {
        a = drawing.addShape(testRect(0, 0, 100, 100));
        b = drawing.addShape(testRect(300, 300, 400, 400));
    }
    Point cornerOf(NodeId id, std::size_t i) { return drawing.find(id)->subpaths.front().anchors[i].pos; }
};
} // namespace

TEST_CASE("Select: a click selects the shape under it and a click on nothing clears", "[select]")
{
    SelectRig r;
    clickWith(r.select, r, {50, 50});
    REQUIRE(r.selection.ids() == std::vector<NodeId>{r.a});
    clickWith(r.select, r, {350, 350});
    REQUIRE(r.selection.ids() == std::vector<NodeId>{r.b});
    clickWith(r.select, r, {200, 200});
    REQUIRE(r.selection.empty());
}

TEST_CASE("Select: Shift-click adds and removes; Shift-click on nothing keeps the selection", "[select]")
{
    SelectRig r;
    clickWith(r.select, r, {50, 50});
    clickWith(r.select, r, {350, 350}, withMods(true));
    REQUIRE(r.selection.count() == 2);
    clickWith(r.select, r, {50, 50}, withMods(true));
    REQUIRE(r.selection.ids() == std::vector<NodeId>{r.b});
    clickWith(r.select, r, {200, 200}, withMods(true));
    REQUIRE(r.selection.ids() == std::vector<NodeId>{r.b});
}

TEST_CASE("Select: a click on one member selects the whole group, as one thing", "[select][group]")
{
    SelectRig r;
    Selection both = selectionOf({r.a, r.b});
    const NodeId g = selops::group(r.drawing, both);
    r.selection.clear();
    clickWith(r.select, r, {50, 50});
    REQUIRE(r.selection.ids() == std::vector<NodeId>{g});
    REQUIRE(r.selection.shapeIds(r.drawing.document()) == std::vector<NodeId>{r.a, r.b});
}

TEST_CASE("Select: dragging a shape moves it as ONE undo step", "[select][move]")
{
    SelectRig r;
    dragWith(r.select, r, {50, 50}, {80, 60});
    REQUIRE(r.cornerOf(r.a, 0) == Point{30, 10});
    REQUIRE(r.selection.has(r.a));
    REQUIRE(r.cornerOf(r.b, 0) == Point{300, 300});
    r.drawing.undo();
    REQUIRE(r.cornerOf(r.a, 0) == Point{0, 0});
    REQUIRE(r.drawing.shapes().size() == 2); // the undo took back the move, not a shape
}

TEST_CASE("Select: the move follows the pointer live and Shift keeps one axis", "[select][move]")
{
    SelectRig r;
    ToolContext c = r.ctx();
    r.select.pointerDown(c, {50, 50}, PointerInfo{});
    r.select.pointerMove(c, {60, 52}, PointerInfo{});
    REQUIRE(r.cornerOf(r.a, 0) == Point{10, 2}); // visible before release
    REQUIRE_FALSE(r.drawing.canUndo());           // but not an undo step yet
    r.select.pointerMove(c, {90, 58}, withMods(true));
    REQUIRE(r.cornerOf(r.a, 0) == Point{40, 0}); // the wider axis only
    r.select.pointerUp(c, {90, 58}, withMods(true));
    REQUIRE(r.drawing.canUndo());
}

TEST_CASE("Select: a press that barely moves is a click, not a move", "[select][move]")
{
    SelectRig r;
    dragWith(r.select, r, {50, 50}, {51, 50});
    REQUIRE(r.cornerOf(r.a, 0) == Point{0, 0});
    r.drawing.undo();
    REQUIRE(r.drawing.shapes().size() == 1); // that undid the add of b: no move was recorded
}

TEST_CASE("Select: the whole selection moves together", "[select][move]")
{
    SelectRig r;
    r.selection.set({r.a, r.b});
    dragWith(r.select, r, {50, 50}, {60, 70});
    REQUIRE(r.cornerOf(r.a, 0) == Point{10, 20});
    REQUIRE(r.cornerOf(r.b, 0) == Point{310, 320});
    r.drawing.undo();
    REQUIRE(r.cornerOf(r.b, 0) == Point{300, 300}); // one step for both
}

TEST_CASE("Select: a plain click on one of several selected shapes narrows to it", "[select]")
{
    SelectRig r;
    r.selection.set({r.a, r.b});
    clickWith(r.select, r, {50, 50});
    REQUIRE(r.selection.ids() == std::vector<NodeId>{r.a});
    r.selection.set({r.a, r.b});
    dragWith(r.select, r, {50, 50}, {70, 50}); // a drag keeps the selection
    REQUIRE(r.selection.count() == 2);
}

TEST_CASE("Select: a marquee selects what it touches; Shift adds to the selection", "[select][marquee]")
{
    SelectRig r;
    dragWith(r.select, r, {-20, -20}, {20, 20});
    REQUIRE(r.selection.ids() == std::vector<NodeId>{r.a});
    dragWith(r.select, r, {350, 350}, {500, 500}, withMods(true));
    REQUIRE(r.selection.count() == 2);
    dragWith(r.select, r, {-20, -20}, {500, 500}); // everything
    REQUIRE(r.selection.count() == 2);
    dragWith(r.select, r, {600, 600}, {700, 700}); // nothing: clears
    REQUIRE(r.selection.empty());
}

TEST_CASE("Select: the marquee follows the pointer and is gone after release", "[select][marquee]")
{
    SelectRig r;
    ToolContext c = r.ctx();
    r.select.pointerDown(c, {-10, -10}, PointerInfo{});
    r.select.pointerMove(c, {30, 30}, PointerInfo{});
    ToolOverlay o;
    r.select.overlay(o);
    REQUIRE(must(o.marquee) == Bounds{-10, -10, 30, 30});
    REQUIRE(r.selection.has(r.a)); // live
    r.select.pointerUp(c, {30, 30}, PointerInfo{});
    ToolOverlay gone;
    r.select.overlay(gone);
    REQUIRE_FALSE(gone.marquee.has_value());
}

TEST_CASE("Select: a marquee inside an unfilled outline selects nothing", "[select][marquee]")
{
    SelectRig r;
    Shape hollow = testRect(500, 500, 600, 600);
    hollow.style.fill.reset();
    r.drawing.addShape(hollow);
    dragWith(r.select, r, {530, 530}, {570, 570});
    REQUIRE(r.selection.empty());
}

TEST_CASE("Select: dragging the corner handle scales; Shift is proportional; Alt from the centre", "[select][scale]")
{
    SelectRig r;
    r.selection.only(r.a);
    dragWith(r.select, r, {100, 100}, {200, 200});
    REQUIRE(must(pathBounds(r.drawing.find(r.a)->subpaths.front())) == Bounds{0, 0, 200, 200});
    r.drawing.undo();
    REQUIRE(must(pathBounds(r.drawing.find(r.a)->subpaths.front())) == Bounds{0, 0, 100, 100});

    dragWith(r.select, r, {100, 100}, {200, 150}, withMods(true)); // proportional: the larger factor
    REQUIRE(must(pathBounds(r.drawing.find(r.a)->subpaths.front())) == Bounds{0, 0, 200, 200});
    r.drawing.undo();

    dragWith(r.select, r, {100, 100}, {150, 150}, withMods(false, true)); // from the centre
    REQUIRE(must(pathBounds(r.drawing.find(r.a)->subpaths.front())) == Bounds{-50, -50, 150, 150});
}

TEST_CASE("Select: an edge handle scales one axis only", "[select][scale]")
{
    SelectRig r;
    r.selection.only(r.a);
    dragWith(r.select, r, {100, 50}, {150, 90});
    REQUIRE(must(pathBounds(r.drawing.find(r.a)->subpaths.front())) == Bounds{0, 0, 150, 100});
}

TEST_CASE("Select: dragging past the opposite side flips the shape", "[select][scale]")
{
    SelectRig r;
    r.selection.only(r.a);
    dragWith(r.select, r, {100, 50}, {-100, 50});
    REQUIRE(must(pathBounds(r.drawing.find(r.a)->subpaths.front())) == Bounds{-100, 0, 0, 100});
}

TEST_CASE("Select: dragging outside a corner rotates, in 15 degree steps with Shift", "[select][rotate]")
{
    SelectRig r;
    r.selection.only(r.a);
    // From outside the bottom right corner, a quarter of the way round the centre.
    dragWith(r.select, r, {110, 110}, {50, 150}, withMods(true));
    const Bounds b = must(pathBounds(r.drawing.find(r.a)->subpaths.front()));
    // 45 degrees: the square's diagonal becomes its width.
    REQUIRE(near(b.width(), 100.0 * std::sqrt(2.0), 0.05));
    REQUIRE(near(b.center().x, 50.0, 0.05));
    REQUIRE(near(b.center().y, 50.0, 0.05));
    r.drawing.undo();
    REQUIRE(must(pathBounds(r.drawing.find(r.a)->subpaths.front())) == Bounds{0, 0, 100, 100});
}

TEST_CASE("Select: scaling a line (no height) does not blow up", "[select][scale]")
{
    ToolRig r;
    Shape line;
    line.subpaths = {shape::linePath({0, 0}, {100, 0})};
    r.selection.only(r.drawing.addShape(line));
    SelectTool tool;
    dragWith(tool, r, {100, 0}, {200, 40}); // the bottom of a zero-height box
    const Bounds b = must(pathBounds(r.drawing.shapes()[0].subpaths.front()));
    REQUIRE(std::isfinite(b.x1));
    REQUIRE(near(b.height(), 0.0));
}

TEST_CASE("Select: handles only exist for a selection; without one a corner press moves the shape", "[select]")
{
    SelectRig r;
    dragWith(r.select, r, {100, 100}, {200, 200}); // nothing selected: this grabs the shape, not a handle
    REQUIRE(must(pathBounds(r.drawing.find(r.a)->subpaths.front())) == Bounds{100, 100, 200, 200}); // moved, same size
}

TEST_CASE("Select: cancel keeps what the drag did so far", "[select][move]")
{
    SelectRig r;
    ToolContext c = r.ctx();
    r.select.pointerDown(c, {50, 50}, PointerInfo{});
    r.select.pointerMove(c, {70, 50}, PointerInfo{});
    r.select.cancel(c);
    REQUIRE_FALSE(r.drawing.editOpen());
    REQUIRE(r.cornerOf(r.a, 0) == Point{20, 0});
    r.drawing.undo();
    REQUIRE(r.cornerOf(r.a, 0) == Point{0, 0});
}

// ---------------- Direct Selection ----------------

TEST_CASE("Direct: a click on a shape selects it alone, without any anchor", "[direct]")
{
    SelectRig r;
    clickWith(r.direct, r, {50, 50});
    REQUIRE(r.selection.ids() == std::vector<NodeId>{r.a});
    REQUIRE(r.selection.anchors().empty());
    clickWith(r.direct, r, {200, 200});
    REQUIRE(r.selection.empty());
}

TEST_CASE("Direct: a click on an anchor of the selected shape selects that anchor", "[direct][anchors]")
{
    SelectRig r;
    clickWith(r.direct, r, {50, 50});
    clickWith(r.direct, r, {100, 100}); // the bottom right corner
    REQUIRE(r.selection.hasAnchor({r.a, 0, 2}));
    REQUIRE(r.selection.anchors().size() == 1);
    clickWith(r.direct, r, {0, 0}, withMods(true));
    REQUIRE(r.selection.anchors().size() == 2);
    clickWith(r.direct, r, {0, 0}, withMods(true));
    REQUIRE(r.selection.anchors().size() == 1);
}

TEST_CASE("Direct: anchors of a shape that is not selected cannot be grabbed", "[direct][anchors]")
{
    SelectRig r;
    clickWith(r.direct, r, {400, 400}); // b's corner: hits b's fill/edge, selects b
    REQUIRE(r.selection.ids() == std::vector<NodeId>{r.b});
    REQUIRE(r.selection.anchors().empty());
}

TEST_CASE("Direct: dragging a selected anchor moves only it, as one undo step", "[direct][anchors]")
{
    SelectRig r;
    clickWith(r.direct, r, {50, 50});
    dragWith(r.direct, r, {100, 100}, {120, 130});
    REQUIRE(r.cornerOf(r.a, 2) == Point{120, 130});
    REQUIRE(r.cornerOf(r.a, 0) == Point{0, 0});
    REQUIRE(r.cornerOf(r.a, 1) == Point{100, 0});
    REQUIRE(r.selection.hasAnchor({r.a, 0, 2}));
    r.drawing.undo();
    REQUIRE(r.cornerOf(r.a, 2) == Point{100, 100});
}

TEST_CASE("Direct: dragging one of several selected anchors moves them all", "[direct][anchors]")
{
    SelectRig r;
    clickWith(r.direct, r, {50, 50});
    clickWith(r.direct, r, {100, 100});
    clickWith(r.direct, r, {100, 0}, withMods(true));
    dragWith(r.direct, r, {100, 100}, {110, 100});
    REQUIRE(r.cornerOf(r.a, 1) == Point{110, 0});
    REQUIRE(r.cornerOf(r.a, 2) == Point{110, 100});
    REQUIRE(r.cornerOf(r.a, 0) == Point{0, 0});
}

TEST_CASE("Direct: dragging a shape (not an anchor) moves the whole shape", "[direct][move]")
{
    SelectRig r;
    dragWith(r.direct, r, {50, 50}, {60, 70});
    REQUIRE(r.cornerOf(r.a, 0) == Point{10, 20});
    REQUIRE(r.cornerOf(r.a, 3) == Point{10, 120});
    REQUIRE(r.cornerOf(r.b, 0) == Point{300, 300});
}

TEST_CASE("Direct: a marquee selects the anchors inside it", "[direct][marquee]")
{
    SelectRig r;
    dragWith(r.direct, r, {-10, -10}, {110, 10}); // the two top corners of a
    REQUIRE(r.selection.anchors().size() == 2);
    REQUIRE(r.selection.hasAnchor({r.a, 0, 0}));
    REQUIRE(r.selection.hasAnchor({r.a, 0, 1}));
    dragWith(r.direct, r, {290, 290}, {310, 310}, withMods(true)); // adds b's corner
    REQUIRE(r.selection.anchors().size() == 3);
    dragWith(r.direct, r, {600, 600}, {700, 700});
    REQUIRE(r.selection.empty());
}

TEST_CASE("Direct: dragging a handle reshapes the curve and a smooth anchor keeps its handles in line", "[direct][handle]")
{
    ToolRig r;
    Shape e;
    e.subpaths = {shape::ellipsePath({0, 0, 100, 100})};
    const NodeId id = r.drawing.addShape(e);
    DirectSelectTool tool;
    r.selection.set({id});
    clickWith(tool, r, {100, 50}); // the right anchor
    REQUIRE(r.selection.hasAnchor({id, 0, 0}));
    const Anchor before = r.drawing.find(id)->subpaths.front().anchors[0];
    const Point tip = before.pos + before.out; // (100, 77.6)
    dragWith(tool, r, tip, {130, 100});
    const Anchor a = r.drawing.find(id)->subpaths.front().anchors[0];
    REQUIRE(near(a.out.x, 30.0, 1e-3));
    REQUIRE(near(a.out.y, 50.0, 1e-3));
    REQUIRE(near(a.in.x, -30.0 * length(before.in) / length(a.out), 1e-2)); // opposite, old length
    REQUIRE(near(dot(a.in, a.out), -length(a.in) * length(a.out), 1e-2));
    REQUIRE(a.smooth);
    r.drawing.undo();
    REQUIRE(r.drawing.find(id)->subpaths.front().anchors[0] == before);
}

TEST_CASE("Direct: Alt while dragging a handle breaks it into a corner", "[direct][handle]")
{
    ToolRig r;
    Shape e;
    e.subpaths = {shape::ellipsePath({0, 0, 100, 100})};
    const NodeId id = r.drawing.addShape(e);
    DirectSelectTool tool;
    r.selection.set({id});
    clickWith(tool, r, {100, 50});
    const Anchor before = r.drawing.find(id)->subpaths.front().anchors[0];
    dragWith(tool, r, before.pos + before.out, {130, 100}, withMods(false, true));
    const Anchor a = r.drawing.find(id)->subpaths.front().anchors[0];
    REQUIRE(a.in == before.in); // the other handle stayed
    REQUIRE_FALSE(a.smooth);
}

TEST_CASE("Direct: Alt-click on an anchor converts corner and smooth", "[direct][anchors]")
{
    SelectRig r;
    clickWith(r.direct, r, {50, 50});
    clickWith(r.direct, r, {100, 100}, withMods(false, true));
    REQUIRE(r.drawing.find(r.a)->subpaths.front().anchors[2].smooth);
    REQUIRE_FALSE(isZero(r.drawing.find(r.a)->subpaths.front().anchors[2].out));
    clickWith(r.direct, r, {100, 100}, withMods(false, true));
    REQUIRE_FALSE(r.drawing.find(r.a)->subpaths.front().anchors[2].smooth);
    REQUIRE(isZero(r.drawing.find(r.a)->subpaths.front().anchors[2].out));
}

TEST_CASE("Select in outline view: a click inside a filled shape selects nothing, a click on its edge does", "[select][outline]")
{
    SelectRig r;
    r.outline = true;
    clickWith(r.select, r, {50, 50});
    REQUIRE(r.selection.empty());
    clickWith(r.select, r, {50, 0});
    REQUIRE(r.selection.ids() == std::vector<NodeId>{r.a});
}

TEST_CASE("Select: a shape with no fill and no stroke can be clicked on its edge", "[select]")
{
    SelectRig r;
    Shape ghost = testRect(500, 0, 600, 100);
    ghost.style.fill.reset();
    ghost.style.stroke.reset();
    const NodeId g = r.drawing.addShape(ghost);
    clickWith(r.select, r, {550, 50});
    REQUIRE(r.selection.empty());
    clickWith(r.select, r, {500, 50});
    REQUIRE(r.selection.ids() == std::vector<NodeId>{g});
}

TEST_CASE("Select in outline view: a marquee inside a filled shape selects nothing, one crossing its line does", "[select][marquee][outline]")
{
    SelectRig r;
    r.outline = true;
    dragWith(r.select, r, {40, 40}, {60, 60});
    REQUIRE(r.selection.empty());
    dragWith(r.select, r, {90, 40}, {110, 60});
    REQUIRE(r.selection.ids() == std::vector<NodeId>{r.a});
}

TEST_CASE("Direct in outline view: a click inside a filled shape selects nothing, on its edge selects it", "[direct][outline]")
{
    SelectRig r;
    r.outline = true;
    clickWith(r.direct, r, {50, 50});
    REQUIRE(r.selection.empty());
    clickWith(r.direct, r, {50, 0});
    REQUIRE(r.selection.ids() == std::vector<NodeId>{r.a});
}
