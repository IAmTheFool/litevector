// Snapping and smart guides (step 3.4).
namespace
{
SnapTargets targets(std::vector<double> xs, std::vector<double> ys, std::vector<Point> points = {}, double grid = 0)
{
    SnapTargets t;
    t.xs = std::move(xs);
    t.ys = std::move(ys);
    t.points = std::move(points);
    t.grid = grid;
    sortTargets(t);
    return t;
}

Shape squareAt(double x, double y, double size)
{
    Shape s;
    Path p;
    p.closed = true;
    for (Point q : {Point{x, y}, Point{x + size, y}, Point{x + size, y + size}, Point{x, y + size}})
    {
        Anchor a;
        a.pos = q;
        p.anchors.push_back(a);
    }
    s.subpaths = {p};
    return s;
}

NodeId addTo(ToolRig& rig, Shape s) { return rig.drawing.addShape(std::move(s), rig.scope.insertParent(rig.drawing.document())); }

Bounds boundsOf(const ToolRig& rig, NodeId id)
{
    const Shape* s = rig.drawing.find(id);
    REQUIRE(s != nullptr);
    return must(pathsBounds(s->subpaths));
}
} // namespace

TEST_CASE("Snap: a point goes to the nearest line within the tolerance, per axis", "[snap]")
{
    const SnapTargets t = targets({100, 200}, {50});
    const SnapResult a = snapPoint({103, 70}, t, 5);
    REQUIRE(a.p == Point{100, 70}); // x snapped, y too far from 50
    REQUIRE(a.marks.size() == 1);
    REQUIRE(a.marks[0].vertical);
    REQUIRE(a.marks[0].pos == 100.0);
    const SnapResult b = snapPoint({197, 53}, t, 5);
    REQUIRE(b.p == Point{200, 50});
    REQUIRE(b.marks.size() == 2);
    REQUIRE(snapPoint({150, 150}, t, 5).p == Point{150, 150}); // nothing near
    REQUIRE(snapPoint({150, 150}, t, 5).marks.empty());
    REQUIRE(snapPoint({105.5, 0}, t, 5).p.x == 105.5); // just outside
}

TEST_CASE("Snap: an anchor takes both axes and wins over lines", "[snap]")
{
    const SnapTargets t = targets({100}, {}, {{102, 300}});
    const SnapResult r = snapPoint({101, 298}, t, 5);
    REQUIRE(r.p == Point{102, 300});
    REQUIRE(r.marks.size() == 2);
    REQUIRE(r.marks[0].at.has_value());
    REQUIRE(snapPoint({101, 400}, t, 5).p == Point{100, 400}); // too far from the anchor: the line
}

TEST_CASE("Snap: the grid pulls too, and a line beats a grid line that is as near", "[snap]")
{
    const SnapTargets t = targets({}, {}, {}, 10);
    REQUIRE(snapPoint({21, 38}, t, 4).p == Point{20, 40});
    REQUIRE(snapPoint({25, 25}, t, 4).p == Point{25, 25}); // between grid lines
    const SnapTargets both = targets({22}, {}, {}, 10);
    REQUIRE(snapPoint({21, 0}, both, 4).p.x == 22.0); // the line is nearer
    REQUIRE(snapPoint({19.5, 0}, both, 4).p.x == 20.0); // the grid is nearer
}

TEST_CASE("Snap: a moved box lines up by its left, middle or right edge", "[snap]")
{
    const SnapTargets t = targets({300, 500}, {100});
    const BoxSnap left = snapBox({303, 400, 353, 450}, t, 5);
    REQUIRE(near(left.delta.x, -3.0, 1e-9));
    REQUIRE(left.delta.y == 0.0);
    const BoxSnap right = snapBox({249, 0, 497, 40}, t, 5); // the right edge is 3 from 500
    REQUIRE(near(right.delta.x, 3.0, 1e-9));
    const BoxSnap middle = snapBox({90, 80, 110, 118}, t, 5); // the middle y 99 is 1 from 100
    REQUIRE(near(middle.delta.y, 1.0, 1e-9));
    REQUIRE(middle.marks.size() == 1);
    REQUIRE(snapBox({0, 0, 10, 10}, t, 5).marks.empty());
    const SnapTargets grid = targets({}, {}, {}, 10);
    REQUIRE(near(snapBox({13, 0, 33, 7}, grid, 4).delta.x, -3.0, 1e-9)); // grid: the left edge only
    REQUIRE(snapBox({1, 0, 18, 7}, grid, 4).delta.x == -1.0); // not the right edge (18 is near 20)
}

TEST_CASE("Snap: what the document offers to snap to", "[snap]")
{
    Drawing d;
    d.setDocument({}, {Artboard{"A", 0, 0, 200, 100}}, {{true, 33}, {false, 44}});
    const NodeId a = d.addShape(squareAt(10, 10, 20), d.document().root == 0 ? 0 : findNode(d.document(), d.document().root)->children[0]);
    const NodeId b = d.addShape(squareAt(60, 60, 10), findNode(d.document(), d.document().root)->children[0]);
    SnapSettings on;
    on.enabled = true;
    const SnapTargets all = gatherSnapTargets(d.document(), {}, on);
    const auto has = [](const std::vector<double>& v, double x) { return std::binary_search(v.begin(), v.end(), x); };
    REQUIRE(has(all.xs, 33.0));  // a vertical guide
    REQUIRE(has(all.ys, 44.0));  // a horizontal guide
    REQUIRE(has(all.xs, 100.0)); // the artboard's middle
    REQUIRE(has(all.ys, 100.0)); // and its bottom edge
    REQUIRE(has(all.xs, 20.0));  // the middle of the first square
    REQUIRE(has(all.xs, 70.0));  // an anchor of the second
    REQUIRE(all.points.size() == 8);
    on.guides = false;
    REQUIRE_FALSE(has(gatherSnapTargets(d.document(), {}, on).xs, 33.0));
    const SnapTargets without = gatherSnapTargets(d.document(), {a}, on); // `a` is being moved
    REQUIRE(without.points.size() == 4);
    REQUIRE_FALSE(has(without.xs, 20.0));
    (void)b;
}

TEST_CASE("Snap: hidden shapes are not snapped to", "[snap]")
{
    AppState s;
    const NodeId id = box(s, 500, 500, 10, kRed);
    layercmd::toggleVisible(s, id);
    SnapSettings on;
    on.enabled = true;
    const SnapTargets t = gatherSnapTargets(s.drawing.document(), {}, on);
    REQUIRE(t.points.empty());
}

TEST_CASE("Snap: tools do not snap unless it is on", "[snap]")
{
    ToolRig rig;
    rig.drawing.setGuides({{true, 100}});
    RectTool rect;
    dragWith(rect, rig, {97, 10}, {203, 60});
    REQUIRE(near(boundsOf(rig, rig.selection.ids().front()).x0, 97.0, 1e-9)); // as dragged
}

TEST_CASE("Snap: a shape being drawn snaps its corners to guides", "[snap]")
{
    ToolRig rig;
    rig.snap.enabled = true;
    rig.drawing.setGuides({{true, 100}, {true, 200}, {false, 50}});
    RectTool rect;
    dragWith(rect, rig, {97, 52}, {203, 160});
    const Bounds b = boundsOf(rig, rig.selection.ids().front());
    REQUIRE(near(b.x0, 100.0, 1e-9));
    REQUIRE(near(b.x1, 200.0, 1e-9));
    REQUIRE(near(b.y0, 50.0, 1e-9));
    REQUIRE(near(b.y1, 160.0, 1e-9)); // nothing near 160
    // Far from a guide, it stays where it is dragged.
    dragWith(rect, rig, {300, 300}, {340, 360});
    REQUIRE(near(boundsOf(rig, rig.selection.ids().front()).x1, 340.0, 1e-9));
}

TEST_CASE("Snap: the Pen lines its anchors up with guides and with its own earlier anchors", "[snap]")
{
    ToolRig rig;
    rig.snap.enabled = true;
    rig.drawing.setGuides({{false, 80}});
    PenTool pen;
    ToolContext ctx = rig.ctx();
    PointerInfo info;
    pen.pointerDown(ctx, {10, 83}, info); // near the guide
    pen.pointerUp(ctx, {10, 83}, info);
    pen.pointerDown(ctx, {200, 400}, info);
    pen.pointerUp(ctx, {200, 400}, info);
    pen.pointerDown(ctx, {12, 302}, info); // in line with the first anchor's x? only if within tolerance: 12 vs 10
    pen.pointerUp(ctx, {12, 302}, info);
    const Path& path = pen.path();
    REQUIRE(path.anchors.size() == 3);
    REQUIRE(near(path.anchors[0].pos.y, 80.0, 1e-9));
    REQUIRE(near(path.anchors[1].pos.x, 200.0, 1e-9));
    REQUIRE(near(path.anchors[2].pos.x, 10.0, 1e-9)); // snapped to the first anchor's x
}

TEST_CASE("Snap: moving a selection lines its edges up with other shapes, in one step", "[snap]")
{
    ToolRig rig;
    rig.snap.enabled = true;
    const NodeId a = addTo(rig, squareAt(0, 0, 50));
    const NodeId b = addTo(rig, squareAt(200, 300, 50)); // its left edge is at x = 200
    rig.selection.only(a);
    SelectTool select;
    const Document before = rig.drawing.document();
    dragWith(select, rig, {25, 25}, {172, 150}); // a would land with its right edge at 197: 3 short of 200
    REQUIRE(near(boundsOf(rig, a).x1, 200.0, 1e-9));
    REQUIRE(near(boundsOf(rig, a).y0, 125.0, 1e-9)); // nothing to line up with vertically: as dragged
    REQUIRE(near(boundsOf(rig, b).x0, 200.0, 1e-9)); // b did not move
    REQUIRE(rig.drawing.undo());
    REQUIRE(rig.drawing.document() == before);
}

TEST_CASE("Snap: Shift holds a move to one direction and snapping keeps it so", "[snap]")
{
    ToolRig rig;
    rig.snap.enabled = true;
    rig.drawing.setGuides({{false, 103}});
    const NodeId a = addTo(rig, squareAt(0, 0, 50));
    rig.selection.only(a);
    SelectTool select;
    ToolContext ctx = rig.ctx();
    select.pointerDown(ctx, {25, 25}, withMods());      // pressed without Shift...
    select.pointerMove(ctx, {140, 30}, withMods(true)); // ...then held to one direction
    select.pointerUp(ctx, {140, 30}, withMods(true));
    REQUIRE(near(boundsOf(rig, a).y0, 0.0, 1e-9)); // not pulled to the horizontal guide
    REQUIRE(near(boundsOf(rig, a).x0, 115.0, 1e-9));
}

TEST_CASE("Snap: a dragged anchor lines up with a guide", "[snap]")
{
    ToolRig rig;
    rig.snap.enabled = true;
    rig.drawing.setGuides({{true, 120}});
    const NodeId a = addTo(rig, squareAt(0, 0, 50));
    rig.selection.only(a);
    rig.selection.onlyAnchor({a, 0, 1}); // the top right corner, at (50, 0)
    DirectSelectTool direct;
    dragWith(direct, rig, {50, 0}, {118, 40});
    REQUIRE(near(rig.drawing.find(a)->subpaths[0].anchors[1].pos.x, 120.0, 1e-9));
    REQUIRE(near(rig.drawing.find(a)->subpaths[0].anchors[1].pos.y, 40.0, 1e-9));
}

TEST_CASE("Snap: the alignment lines are in the overlay while dragging and gone after", "[snap]")
{
    ToolRig rig;
    rig.snap.enabled = true;
    rig.drawing.setGuides({{true, 100}});
    RectTool rect;
    ToolContext ctx = rig.ctx();
    PointerInfo info;
    rect.pointerDown(ctx, {10, 10}, info);
    rect.pointerMove(ctx, {98, 60}, info);
    ToolOverlay o;
    rect.overlay(o);
    REQUIRE(o.snapMarks.size() == 1);
    REQUIRE(o.snapMarks[0].pos == 100.0);
    const unsigned during = rect.previewRevision();
    rect.pointerMove(ctx, {50, 60}, info);
    REQUIRE(rect.previewRevision() != during); // the line went away: repaint
    rect.pointerUp(ctx, {50, 60}, info);
    ToolOverlay after;
    rect.overlay(after);
    REQUIRE(after.snapMarks.empty());
}
