// The Pen: corner clicks, click-drag smooth points, closing, finishing.

namespace
{
void penClick(PenTool& pen, ToolRig& r, Point p, PointerInfo info = {})
{
    clickWith(pen, r, p, info);
}
} // namespace

TEST_CASE("Pen: clicks build a path in the tool; the document is untouched until it is finished", "[pen]")
{
    ToolRig r;
    PenTool pen;
    penClick(pen, r, {10, 10});
    penClick(pen, r, {60, 10});
    penClick(pen, r, {60, 60});
    REQUIRE(pen.path().anchors.size() == 3);
    REQUIRE(r.drawing.shapes().empty());
    ToolContext c = r.ctx();
    pen.finish(c);
    REQUIRE(r.drawing.shapes().size() == 1);
    const Shape& s = r.drawing.shapes()[0];
    REQUIRE_FALSE(s.subpaths.front().closed);
    REQUIRE(s.subpaths.front().anchors.size() == 3);
    REQUIRE(s.subpaths.front().anchors[1].pos == Point{60, 10});
    REQUIRE(isZero(s.subpaths.front().anchors[1].out)); // corners
    REQUIRE(s.style == r.style);
    REQUIRE(r.selection.ids() == std::vector<ShapeId>{s.id});
    REQUIRE(pen.path().anchors.empty()); // ready for the next one
    r.drawing.undo();
    REQUIRE(r.drawing.shapes().empty()); // one step
}

TEST_CASE("Pen: pressing and dragging pulls symmetric handles out of the new anchor", "[pen]")
{
    ToolRig r;
    PenTool pen;
    dragWith(pen, r, {0, 0}, {30, 0});
    const Anchor& a = pen.path().anchors[0];
    REQUIRE(a.pos == Point{0, 0});
    REQUIRE(a.out == Point{30, 0});
    REQUIRE(a.in == Point{-30, 0});
    REQUIRE(a.smooth);
}

TEST_CASE("Pen: a drag too short to matter stays a corner, and the handle follows live", "[pen]")
{
    ToolRig r;
    PenTool pen;
    dragWith(pen, r, {0, 0}, {1, 1});
    REQUIRE_FALSE(pen.path().anchors[0].smooth);
    REQUIRE(isZero(pen.path().anchors[0].out));

    ToolContext c = r.ctx();
    pen.pointerDown(c, {50, 50}, PointerInfo{});
    pen.pointerMove(c, {50, 80}, PointerInfo{});
    REQUIRE(pen.path().anchors[1].out == Point{0, 30}); // live while the button is down
    pen.pointerMove(c, {50, 51}, PointerInfo{});         // back under the threshold
    REQUIRE(isZero(pen.path().anchors[1].out));
    pen.pointerUp(c, {50, 51}, PointerInfo{});
}

TEST_CASE("Pen: Shift constrains the handle to 45 degrees", "[pen]")
{
    ToolRig r;
    PenTool pen;
    dragWith(pen, r, {0, 0}, {30, 2}, withMods(true));
    REQUIRE(pen.path().anchors[0].out.y == 0.0);
    REQUIRE(near(pen.path().anchors[0].out.x, length(Point{30, 2}), 1e-4)); // the length is kept
    REQUIRE(pen.path().anchors[0].in == -pen.path().anchors[0].out);
}

TEST_CASE("Pen: clicking the first anchor closes the path and makes the shape", "[pen]")
{
    ToolRig r;
    PenTool pen;
    penClick(pen, r, {0, 0});
    penClick(pen, r, {100, 0});
    penClick(pen, r, {100, 100});
    penClick(pen, r, {2, 3}); // within the tolerance of the first anchor
    REQUIRE(r.drawing.shapes().size() == 1);
    REQUIRE(r.drawing.shapes()[0].subpaths.front().closed);
    REQUIRE(r.drawing.shapes()[0].subpaths.front().anchors.size() == 3); // the closing click added no anchor
    REQUIRE(pen.path().anchors.empty());
}

TEST_CASE("Pen: the first anchor only closes a path of at least two anchors", "[pen]")
{
    ToolRig r;
    PenTool pen;
    penClick(pen, r, {0, 0});
    penClick(pen, r, {1, 1}); // near the first anchor but there is only one: a new anchor
    REQUIRE(pen.path().anchors.size() == 2);
    REQUIRE(r.drawing.shapes().empty());
}

TEST_CASE("Pen: the closing tolerance is on the screen, not in the document", "[pen]")
{
    ToolRig r;
    r.px = 4.0; // zoomed in: 6 screen units are 1.5 document units
    PenTool pen;
    penClick(pen, r, {0, 0});
    penClick(pen, r, {100, 0});
    penClick(pen, r, {100, 100});
    penClick(pen, r, {4, 0}); // 16 screen units away: not a close
    REQUIRE(pen.path().anchors.size() == 4);
    REQUIRE(r.drawing.shapes().empty());
}

TEST_CASE("Pen: finishing a path of a single anchor makes nothing", "[pen]")
{
    ToolRig r;
    PenTool pen;
    penClick(pen, r, {5, 5});
    ToolContext c = r.ctx();
    pen.finish(c);
    REQUIRE(r.drawing.shapes().empty());
    REQUIRE(pen.path().anchors.empty());
    pen.finish(c); // nothing under way: harmless
    REQUIRE(r.drawing.shapes().empty());
}

TEST_CASE("Pen: cancel ends the gesture but keeps the path so far", "[pen]")
{
    ToolRig r;
    PenTool pen;
    ToolContext c = r.ctx();
    pen.pointerDown(c, {0, 0}, PointerInfo{});
    pen.cancel(c);
    REQUIRE(pen.path().anchors.size() == 1);
    penClick(pen, r, {50, 50});
    REQUIRE(pen.path().anchors.size() == 2);
}

TEST_CASE("Pen: the preview shows the path, a line to the pointer, anchors and the last handles", "[pen]")
{
    ToolRig r;
    PenTool pen;
    ToolOverlay none;
    pen.overlay(none);
    REQUIRE_FALSE(none.shape.has_value());

    dragWith(pen, r, {0, 0}, {20, 0});
    ToolContext c = r.ctx();
    pen.hover(c, {50, 40}, PointerInfo{});
    ToolOverlay o;
    pen.overlay(o);
    REQUIRE(o.shape.has_value());
    REQUIRE(must(o.shape).subpaths.front().anchors.size() == 2); // the anchor and the rubber band
    REQUIRE(must(o.shape).subpaths.front().anchors[1].pos == Point{50, 40});
    REQUIRE_FALSE(must(o.shape).style.fill.has_value()); // an outline until it is a shape
    REQUIRE(o.anchors == std::vector<Point>{{0, 0}});
    REQUIRE(o.handles.size() == 2);
    REQUIRE(o.handles[0].first == Point{0, 0});
}

TEST_CASE("Pen: hover changes the preview revision only once a path is under way", "[pen]")
{
    ToolRig r;
    PenTool pen;
    ToolContext c = r.ctx();
    const unsigned r0 = pen.previewRevision();
    pen.hover(c, {5, 5}, PointerInfo{});
    REQUIRE(pen.previewRevision() == r0);
    penClick(pen, r, {0, 0});
    const unsigned r1 = pen.previewRevision();
    pen.hover(c, {9, 9}, PointerInfo{});
    REQUIRE(pen.previewRevision() != r1);
}

TEST_CASE("Pen: a path with handles becomes a curve", "[pen]")
{
    ToolRig r;
    PenTool pen;
    dragWith(pen, r, {0, 0}, {0, 50});
    dragWith(pen, r, {100, 0}, {100, 0}); // a press that goes nowhere: stays a corner
    ToolContext c = r.ctx();
    pen.finish(c);
    const Path& p = r.drawing.shapes()[0].subpaths.front();
    REQUIRE(p.anchors[0].smooth);
    REQUIRE_FALSE(p.segment(0).isStraight());
}
