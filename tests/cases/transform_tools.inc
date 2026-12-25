// The Rotate, Scale, Reflect and Shear tools (step 3.5).
namespace
{
constexpr double kMin = 1.0; // "on the origin" for the pure tests
const double kPi2 = 3.14159265358979323846 / 2;

// A square at (0,0) 100 wide, selected, in a rig.
NodeId selectedSquare(ToolRig& rig, double x = 0, double y = 0, double size = 100)
{
    const NodeId id = addTo(rig, squareAt(x, y, size));
    rig.selection.only(id);
    return id;
}
} // namespace

TEST_CASE("Gestures: rotate turns by the angle the pointer went around the origin", "[gesture]")
{
    const auto m = gesture::rotate({0, 0}, {100, 0}, {0, 100}, false, kMin);
    REQUIRE(m.has_value());
    const Point p = must(m).apply(Point{10, 0});
    REQUIRE(near(p.x, 0.0, 1e-9));
    REQUIRE(near(p.y, 10.0, 1e-9)); // a quarter turn clockwise on a y-down screen
    const auto steps = gesture::rotate({0, 0}, {100, 0}, {100, 30}, true, kMin); // 16.7 degrees: to 0
    REQUIRE(near(must(steps).apply(Point{10, 0}).y, 0.0, 1e-9));
    const auto steps2 = gesture::rotate({0, 0}, {100, 0}, {100, 60}, true, kMin); // 31 degrees: to 45
    REQUIRE(near(must(steps2).apply(Point{10, 0}).y, 10.0 * std::sin(kPi2 / 2), 1e-9));
    REQUIRE_FALSE(gesture::rotate({0, 0}, {0.5, 0}, {50, 50}, false, kMin).has_value()); // pressed on the origin
    REQUIRE_FALSE(gesture::rotate({0, 0}, {50, 0}, {0.2, 0.2}, false, kMin).has_value());
}

TEST_CASE("Gestures: scale brings the pressed point to the pointer", "[gesture]")
{
    const auto u = gesture::scale({10, 10}, {110, 10}, {210, 10}, false, kMin); // twice as far
    REQUIRE(near(must(u).apply(Point{20, 20}).x, 30.0, 1e-9));
    REQUIRE(near(must(u).apply(Point{20, 20}).y, 30.0, 1e-9)); // the same both ways
    const auto each = gesture::scale({0, 0}, {10, 20}, {30, 20}, true, kMin); // x three times, y as it was
    REQUIRE(must(each).apply(Point{1, 1}) == Point{3, 1});
    const auto flip = gesture::scale({0, 0}, {10, 20}, {-10, 20}, true, kMin);
    REQUIRE(must(flip).apply(Point{4, 4}) == Point{-4, 4});
    const auto flatX = gesture::scale({0, 0}, {0.2, 20}, {50, 40}, true, kMin); // no x distance to read: x is kept
    REQUIRE(near(must(flatX).apply(Point{5, 5}).x, 5.0, 1e-9));
    REQUIRE(near(must(flatX).apply(Point{5, 5}).y, 10.0, 1e-9));
    REQUIRE_FALSE(gesture::scale({0, 0}, {0.2, 0.2}, {50, 40}, false, kMin).has_value());
    REQUIRE(must(gesture::scale({0, 0}, {10, 0}, {0, 0}, false, kMin)).apply(Point{100, 0}).x > 0.0); // never collapses to nothing
}

TEST_CASE("Gestures: reflect mirrors along the line through the origin and the pointer", "[gesture]")
{
    const auto horizontal = gesture::reflect({0, 100}, {50, 100}, false, kMin);
    REQUIRE(must(horizontal).apply(Point{7, 130}) == Point{7, 70});
    const auto vertical = gesture::reflect({20, 0}, {20, 80}, false, kMin);
    const Point v = must(vertical).apply(Point{50, 9});
    REQUIRE(near(v.x, -10.0, 1e-9));
    REQUIRE(near(v.y, 9.0, 1e-9));
    const auto diagonal = gesture::reflect({0, 0}, {10, 10}, false, kMin); // x and y swap
    REQUIRE(near(must(diagonal).apply(Point{3, 8}).x, 8.0, 1e-9));
    REQUIRE(near(must(diagonal).apply(Point{3, 8}).y, 3.0, 1e-9));
    const auto steps = gesture::reflect({0, 0}, {100, 10}, true, kMin); // nearly horizontal: horizontal
    REQUIRE(near(must(steps).apply(Point{5, 5}).y, -5.0, 1e-9));
    REQUIRE_FALSE(gesture::reflect({0, 0}, {0.3, 0.3}, false, kMin).has_value());
}

TEST_CASE("Gestures: shear slants so that the pressed point follows the pointer", "[gesture]")
{
    const auto h = gesture::shear({0, 0}, {0, 10}, {5, 10}, false, kMin); // 10 below the axis, 5 across
    REQUIRE(must(h).apply(Point{0, 10}) == Point{5, 10});
    REQUIRE(must(h).apply(Point{0, 0}) == Point{0, 0}); // on the axis: stays
    REQUIRE(must(h).apply(Point{0, -10}) == Point{-5, -10});
    const auto v = gesture::shear({0, 0}, {10, 0}, {10, 5}, true, kMin);
    REQUIRE(must(v).apply(Point{10, 0}) == Point{10, 5});
    const auto onAxis = gesture::shear({0, 0}, {0, 0}, {5, 0}, false, 8.0); // pressed on the axis: a lever of 8
    REQUIRE(near(must(onAxis).apply(Point{0, 8}).x, 5.0, 1e-9));
}

TEST_CASE("Transform tools: they are in the tool table with their own letters", "[xtool]")
{
    REQUIRE(toolKey(ToolId::Rotate) == 'Q');
    REQUIRE(toolKey(ToolId::Scale) == 'W');
    REQUIRE(toolKey(ToolId::Reflect) == 'O');
    REQUIRE(toolKey(ToolId::Shear) == 'K');
    REQUIRE(std::string(toolName(ToolId::Reflect)) == "Reflect");
}

TEST_CASE("Rotate tool: a drag turns the selection around its middle, in one undo step", "[xtool]")
{
    ToolRig rig;
    const NodeId a = selectedSquare(rig);
    const Document before = rig.drawing.document();
    RotateTool rotate;
    dragWith(rotate, rig, {150, 50}, {50, 150}); // a quarter turn around (50, 50)
    const Bounds b = boundsOf(rig, a);
    REQUIRE(near(b.x0, 0.0, 1e-6));
    REQUIRE(near(b.x1, 100.0, 1e-6));
    const Point corner = rig.drawing.find(a)->subpaths[0].anchors[0].pos; // was (0, 0)
    REQUIRE(near(corner.x, 100.0, 1e-6));
    REQUIRE(near(corner.y, 0.0, 1e-6));
    REQUIRE(rig.drawing.undo());
    REQUIRE(rig.drawing.document() == before);
    REQUIRE(rig.drawing.undo()); // the next step back is adding the shape: the drag was exactly one step
    REQUIRE(rig.drawing.find(a) == nullptr);
}

TEST_CASE("Transform tools: a click sets the origin, kept until the selection changes", "[xtool]")
{
    ToolRig rig;
    const NodeId a = selectedSquare(rig);
    RotateTool rotate;
    const Document beforeClick = rig.drawing.document();
    ToolContext c = rig.ctx();
    PointerInfo info;
    rotate.pointerDown(c, {0, 0}, info);
    rotate.pointerUp(c, {0, 0}, info); // a click: the origin is (0, 0)
    REQUIRE(rig.drawing.document() == beforeClick); // a click changes nothing in the drawing
    ToolOverlay o;
    rotate.overlay(o);
    REQUIRE(o.origin == Point{0, 0});
    dragWith(rotate, rig, {100, 0}, {0, 100}); // a quarter turn around the corner
    const Bounds b = boundsOf(rig, a);
    REQUIRE(near(b.x0, -100.0, 1e-6));
    REQUIRE(near(b.x1, 0.0, 1e-6));
    REQUIRE(near(b.y1, 100.0, 1e-6));
    rig.drawing.undo();

    const NodeId other = addTo(rig, squareAt(300, 300, 40)); // another selection: the middle again
    rig.selection.only(other);
    ToolContext c2 = rig.ctx();
    rotate.hover(c2, {0, 0}, info);
    ToolOverlay o2;
    rotate.overlay(o2);
    REQUIRE(o2.origin == Point{320, 320});
}

TEST_CASE("Scale tool: a drag stretches from the origin", "[xtool]")
{
    ToolRig rig;
    const NodeId a = selectedSquare(rig);
    ScaleTool scale;
    const Document before = rig.drawing.document();
    dragWith(scale, rig, {150, 50}, {250, 50}); // twice as far from (50, 50)
    const Bounds b = boundsOf(rig, a);
    REQUIRE(near(b.x0, -50.0, 1e-6));
    REQUIRE(near(b.x1, 150.0, 1e-6));
    REQUIRE(near(b.y0, -50.0, 1e-6)); // both ways
    REQUIRE(rig.drawing.undo());
    REQUIRE(rig.drawing.document() == before);
}

TEST_CASE("Reflect tool: a mirror through the placed point", "[xtool]")
{
    ToolRig rig;
    const NodeId a = selectedSquare(rig, 0, 0, 50);
    ReflectTool reflect;
    ToolContext c = rig.ctx();
    PointerInfo info;
    reflect.pointerDown(c, {0, 100}, info);
    reflect.pointerUp(c, {0, 100}, info); // the axis goes through (0, 100)
    dragWith(reflect, rig, {10, 100}, {60, 100}); // and runs horizontally
    const Bounds b = boundsOf(rig, a);
    REQUIRE(near(b.y0, 150.0, 1e-6));
    REQUIRE(near(b.y1, 200.0, 1e-6));
    REQUIRE(near(b.x0, 0.0, 1e-6));
}

TEST_CASE("Shear tool: a drag slants the selection", "[xtool]")
{
    ToolRig rig;
    const NodeId a = selectedSquare(rig, 0, 0, 50); // the middle is (25, 25)
    ShearTool shear;
    dragWith(shear, rig, {25, 75}, {50, 75}); // 50 below the axis, 25 across: slant 0.5
    const Bounds b = boundsOf(rig, a);
    REQUIRE(near(b.x0, -12.5, 1e-6));
    REQUIRE(near(b.x1, 62.5, 1e-6));
    REQUIRE(near(b.y0, 0.0, 1e-6)); // heights unchanged
}

TEST_CASE("Transform tools: they cancel, ignore an empty selection, and keep live shapes live", "[xtool]")
{
    ToolRig rig;
    const NodeId a = selectedSquare(rig);
    const Document before = rig.drawing.document();
    RotateTool rotate;
    ToolContext c = rig.ctx();
    PointerInfo info;
    rotate.pointerDown(c, {150, 50}, info);
    rotate.pointerMove(c, {50, 150}, info);
    ToolOverlay o;
    rotate.overlay(o);
    REQUIRE_FALSE(o.handles.empty()); // a line from the origin to the pointer
    rotate.cancel(c);
    REQUIRE(rig.drawing.document() == before);

    rig.selection.clear();
    dragWith(rotate, rig, {150, 50}, {50, 150});
    REQUIRE(rig.drawing.document() == before);
    (void)a;

    ToolRig live;
    PolygonTool poly;
    dragWith(poly, live, {200, 200}, {230, 200});
    const NodeId p = live.selection.ids().front();
    ScaleTool scale;
    dragWith(scale, live, {260, 200}, {320, 200});
    REQUIRE(isLive(*live.drawing.find(p)));
}

TEST_CASE("Transform tools: snapping applies to the pointer and the lines show", "[xtool]")
{
    ToolRig rig;
    rig.snap.enabled = true;
    rig.drawing.setGuides({{true, 253}});
    const NodeId a = selectedSquare(rig);
    ScaleTool scale;
    dragWith(scale, rig, {150, 50}, {250, 50}); // the pointer is 3 from the guide: it snaps to 253
    REQUIRE(near(boundsOf(rig, a).x1, 50.0 + 50.0 * (253.0 - 50.0) / 100.0, 1e-6));
}
