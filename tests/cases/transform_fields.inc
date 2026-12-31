// The Transform panel: X, Y, width, height and angle of the selection (step 3.2).
namespace
{
const Bounds kBox{100, 200, 300, 260}; // 200 wide, 60 high

Bounds selectionBox(const AppState& s)
{
    const auto b = selops::selectionBounds(s.drawing, s.selection);
    REQUIRE(b.has_value());
    return must(b);
}
} // namespace

TEST_CASE("Transform fields: the nine reference points", "[xform]")
{
    using xform::Ref;
    REQUIRE(xform::refPoint(kBox, Ref::TopLeft) == Point{100, 200});
    REQUIRE(xform::refPoint(kBox, Ref::Top) == Point{200, 200});
    REQUIRE(xform::refPoint(kBox, Ref::TopRight) == Point{300, 200});
    REQUIRE(xform::refPoint(kBox, Ref::Left) == Point{100, 230});
    REQUIRE(xform::refPoint(kBox, Ref::Center) == Point{200, 230});
    REQUIRE(xform::refPoint(kBox, Ref::BottomRight) == Point{300, 260});
    const xform::Frame f = xform::frameOf(kBox, Ref::Bottom);
    REQUIRE(f.x == 200);
    REQUIRE(f.y == 260);
    REQUIRE(f.width == 200);
    REQUIRE(f.height == 60);
}

TEST_CASE("Transform fields: X and Y put the reference point there", "[xform]")
{
    using xform::Field;
    using xform::Ref;
    for (int i = 0; i < 9; ++i)
    {
        const Ref ref = static_cast<Ref>(i);
        const auto mx = xform::affineFor(kBox, ref, Field::X, 50, false);
        REQUIRE(mx.has_value());
        const Point p = xform::refPoint(kBox, ref);
        REQUIRE(near(must(mx).apply(p).x, 50.0, 1e-9));
        REQUIRE(near(must(mx).apply(p).y, p.y, 1e-9));
        const auto my = xform::affineFor(kBox, ref, Field::Y, -8, false);
        REQUIRE(my.has_value());
        REQUIRE(near(must(my).apply(p).y, -8.0, 1e-9));
    }
}

TEST_CASE("Transform fields: width and height stretch around the reference point", "[xform]")
{
    using xform::Field;
    using xform::Ref;
    const auto w = xform::affineFor(kBox, Ref::TopRight, Field::Width, 100, false);
    REQUIRE(w.has_value());
    REQUIRE(must(w).apply(Point{300, 200}) == Point{300, 200}); // the point stays
    REQUIRE(near(must(w).apply(Point{100, 260}).x, 200.0, 1e-9)); // the far side comes in to width 100
    REQUIRE(near(must(w).apply(Point{100, 260}).y, 260.0, 1e-9)); // not stretched the other way

    const auto linked = xform::affineFor(kBox, Ref::Center, Field::Height, 30, true);
    REQUIRE(linked.has_value());
    REQUIRE(near(must(linked).apply(Point{100, 230}).x, 150.0, 1e-9)); // half the width as well
    const auto free = xform::affineFor(kBox, Ref::Center, Field::Height, 30, false);
    REQUIRE(near(must(free).apply(Point{100, 230}).x, 100.0, 1e-9));

    REQUIRE_FALSE(xform::affineFor(kBox, Ref::Center, Field::Width, 0, false).has_value());
    REQUIRE_FALSE(xform::affineFor(kBox, Ref::Center, Field::Width, -5, false).has_value());
    REQUIRE_FALSE(xform::affineFor(Bounds{5, 5, 5, 50}, Ref::Center, Field::Width, 10, false).has_value()); // no width to stretch
    REQUIRE_FALSE(xform::affineFor(kBox, Ref::Center, Field::X, std::nan(""), false).has_value());
}

TEST_CASE("Transform fields: the angle turns clockwise around the reference point", "[xform]")
{
    const auto m = xform::affineFor(kBox, xform::Ref::TopLeft, xform::Field::Angle, 90, false);
    REQUIRE(m.has_value());
    const Point turned = must(m).apply(Point{200, 200}); // 100 to the right of the pivot
    REQUIRE(near(turned.x, 100.0, 1e-9));
    REQUIRE(near(turned.y, 300.0, 1e-9)); // now 100 below it: clockwise on a y-down screen
}

TEST_CASE("Transform fields: numbers are shown short and read forgivingly", "[xform]")
{
    REQUIRE(xform::formatNumber(12.5) == "12.5");
    REQUIRE(xform::formatNumber(100.0) == "100");
    REQUIRE(xform::formatNumber(1.0 / 3.0) == "0.33");
    REQUIRE(xform::formatNumber(-0.001) == "0");
    REQUIRE(xform::formatNumber(2.999) == "3");
    REQUIRE(xform::parseNumber("42") == 42.0);
    REQUIRE(xform::parseNumber("  -3.5 px ") == -3.5);
    REQUIRE(xform::parseNumber("+7") == 7.0);
    REQUIRE(xform::parseNumber("45\xC2\xB0") == 45.0);
    REQUIRE_FALSE(xform::parseNumber("").has_value());
    REQUIRE_FALSE(xform::parseNumber("abc").has_value());
    REQUIRE_FALSE(xform::parseNumber("1 2").has_value());
    REQUIRE_FALSE(xform::parseNumber("1e999").has_value());
    REQUIRE_FALSE(xform::parseNumber("nan").has_value());
}

TEST_CASE("Transform fields: typing a value moves or resizes the selection, one step each", "[xform]")
{
    AppState s;
    const NodeId a = box(s, 100, 200, 100, kRed);
    const NodeId b = box(s, 250, 240, 50, kBlue); // together: 100..300 by 200..300
    s.selection.set({a, b});
    s.transformRef = xform::Ref::TopLeft;

    const auto f = xformcmd::frame(s);
    REQUIRE(f.has_value());
    REQUIRE(must(f).width == 200);
    REQUIRE(must(f).height == 100);

    oneStep(s, [&] { REQUIRE(xformcmd::apply(s, xform::Field::X, 20)); });
    REQUIRE(selectionBox(s).x0 == 20.0);
    REQUIRE(selectionBox(s).y0 == 200.0);

    oneStep(s, [&] { REQUIRE(xformcmd::apply(s, xform::Field::Width, 400)); });
    REQUIRE(near(selectionBox(s).x0, 20.0, 1e-9)); // the top left stayed
    REQUIRE(near(selectionBox(s).x1 - selectionBox(s).x0, 400.0, 1e-9));
    REQUIRE(near(selectionBox(s).y1 - selectionBox(s).y0, 100.0, 1e-9));

    s.transformLinked = true;
    oneStep(s, [&] { REQUIRE(xformcmd::apply(s, xform::Field::Height, 45)); });
    REQUIRE(near(selectionBox(s).x1 - selectionBox(s).x0, 180.0, 1e-9)); // proportions kept: 400 * 45 / 100

    s.transformRef = xform::Ref::Center;
    oneStep(s, [&] { REQUIRE(xformcmd::apply(s, xform::Field::Angle, 90)); });
    REQUIRE(near(selectionBox(s).x1 - selectionBox(s).x0, 45.0, 1e-6)); // sideways now
    REQUIRE(near(selectionBox(s).y1 - selectionBox(s).y0, 180.0, 1e-6));
}

TEST_CASE("Transform fields: nothing happens for nothing selected, an unusable value or the same value", "[xform]")
{
    AppState s;
    REQUIRE_FALSE(xformcmd::frame(s).has_value());
    REQUIRE_FALSE(xformcmd::apply(s, xform::Field::X, 5));
    const NodeId a = box(s, 10, 20, 30, kRed);
    s.selection.only(a);
    s.transformRef = xform::Ref::TopLeft;
    const Document before = s.drawing.document();
    REQUIRE_FALSE(xformcmd::apply(s, xform::Field::X, 10)); // already there
    REQUIRE_FALSE(xformcmd::apply(s, xform::Field::Width, 0));
    REQUIRE_FALSE(xformcmd::apply(s, xform::Field::Angle, 0));
    REQUIRE(s.drawing.document() == before);
    layercmd::toggleLocked(s, a); // locked: out of the selection
    REQUIRE_FALSE(xformcmd::apply(s, xform::Field::X, 99));
}

TEST_CASE("Transform fields: a drawn polygon stays editable after typing a size", "[xform]")
{
    AppState s;
    PolygonTool poly;
    ToolContext ctx = s.toolContext();
    PointerInfo info;
    poly.pointerDown(ctx, {200, 200}, info);
    poly.pointerUp(ctx, {230, 200}, info);
    const NodeId p = s.selection.ids().front();
    REQUIRE(xformcmd::apply(s, xform::Field::Width, 300));
    REQUIRE(xformcmd::apply(s, xform::Field::Angle, 33));
    REQUIRE(isLive(*s.drawing.find(p)));
}

TEST_CASE("Transform fields: quarter turns are exact", "[xform]")
{
    for (double degrees : {90.0, 180.0, 270.0, -90.0})
    {
        const Affine m = Affine::rotation({100, 100}, degrees * 3.14159265358979323846 / 180.0);
        const Point p = m.apply(Point{150, 100});
        REQUIRE(p.x == std::round(p.x)); // whole numbers in, whole numbers out
        REQUIRE(p.y == std::round(p.y));
    }
    REQUIRE(Affine::rotation({0, 0}, 0.0) == Affine{1, 0, 0, 1, 0, 0});
}

TEST_CASE("Transform fields: scrubbing is one undo step, measured from where it began", "[xform]")
{
    AppState s;
    const NodeId a = box(s, 100, 200, 100, kRed);
    s.selection.only(a);
    s.transformRef = xform::Ref::TopLeft;
    oneStep(s, [&] {
        const auto drag = xformcmd::beginDrag(s);
        REQUIRE(drag.has_value());
        for (double v : {110.0, 150.0, 0.0, 130.0})
            xformcmd::dragTo(s, must(drag), xform::Field::X, v);
        xformcmd::endDrag(s);
    });
    REQUIRE(selectionBox(s).x0 == 130.0);

    s.transformRef = xform::Ref::Center;
    const Bounds before = selectionBox(s);
    const auto turn = xformcmd::beginDrag(s);
    REQUIRE(turn.has_value());
    xformcmd::dragTo(s, must(turn), xform::Field::Angle, 30);
    xformcmd::dragTo(s, must(turn), xform::Field::Angle, 90); // 90 in all, not 120
    xformcmd::endDrag(s);
    REQUIRE(near(selectionBox(s).x1 - selectionBox(s).x0, before.y1 - before.y0, 1e-6));
}

TEST_CASE("Transform fields: there is nothing to scrub without a selection", "[xform]")
{
    AppState s;
    REQUIRE_FALSE(xformcmd::beginDrag(s).has_value());
    REQUIRE_FALSE(s.drawing.editOpen());
}
