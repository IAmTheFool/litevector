// core/geometry/shape_geometry.hpp: the paths the shape tools make.

TEST_CASE("constrainLine snaps to the eight directions and keeps the length", "[shapes]")
{
    const Point h = shape::constrainLine({0, 0}, {10, 1});
    REQUIRE(h.y == 0.0f); // exactly horizontal, not nearly
    REQUIRE(near(h.x, length(Point{10, 1}), 1e-4f));
    const Point v = shape::constrainLine({0, 0}, {1, 10});
    REQUIRE(v.x == 0.0f); // exactly vertical
    REQUIRE(near(v.y, length(Point{1, 10}), 1e-4f));
    const Point d = shape::constrainLine({0, 0}, {10, 8});
    REQUIRE(near(d.x, d.y, 1e-4f));
    REQUIRE(near(length(d), length(Point{10, 8}), 1e-3f));
    REQUIRE(shape::constrainLine({3, 3}, {3, 3}) == Point{3, 3});
}

TEST_CASE("makeBox: plain, square, from the center", "[shapes]")
{
    REQUIRE(shape::makeBox({0, 0}, {10, 5}, false, false) == Bounds{0, 0, 10, 5});
    REQUIRE(shape::makeBox({10, 10}, {0, 4}, false, false) == Bounds{0, 4, 10, 10});
    REQUIRE(shape::makeBox({0, 0}, {10, 5}, true, false) == Bounds{0, 0, 10, 10});
    REQUIRE(shape::makeBox({10, 10}, {0, 4}, true, false) == Bounds{0, 0, 10, 10});
    REQUIRE(shape::makeBox({5, 5}, {8, 7}, false, true) == Bounds{2, 3, 8, 7});
}

TEST_CASE("rectPath is four corner anchors, closed", "[shapes]")
{
    const Path p = shape::rectPath({1, 2, 11, 7});
    REQUIRE(p.closed);
    REQUIRE(p.anchors.size() == 4);
    REQUIRE(p.anchors[0].pos == Point{1, 2});
    REQUIRE(p.anchors[2].pos == Point{11, 7});
    for (const Anchor& a : p.anchors)
    {
        REQUIRE(isZero(a.in));
        REQUIRE(isZero(a.out));
        REQUIRE_FALSE(a.smooth);
    }
}

TEST_CASE("ellipsePath is four smooth anchors on the ellipse", "[shapes]")
{
    const Path p = shape::ellipsePath({0, 0, 100, 100});
    REQUIRE(p.closed);
    REQUIRE(p.anchors.size() == 4);
    for (const Anchor& a : p.anchors)
    {
        REQUIRE(a.smooth);
        REQUIRE(near(length(a.pos - Point{50, 50}), 50.0f, 1e-3f));
        REQUIRE(near(dot(a.in, a.out), -length(a.in) * length(a.out), 1e-2f)); // opposite handles
    }
    // Halfway along the first arc, the curve is at 45 degrees on the circle.
    const Point mid = p.segment(0).at(0.5f);
    REQUIRE(near(mid.x, 50 + 50 * std::cos(shape::kPi / 4), 0.05f));
    REQUIRE(near(mid.y, 50 + 50 * std::sin(shape::kPi / 4), 0.05f));
    // Handles are the circle constant times the radius.
    REQUIRE(near(p.anchors[0].out.y, bezier::kCircleHandle * 50, 1e-3f));
}

TEST_CASE("linePath is two corner anchors, open", "[shapes]")
{
    const Path p = shape::linePath({0, 0}, {5, 5});
    REQUIRE_FALSE(p.closed);
    REQUIRE(p.anchors.size() == 2);
    REQUIRE(p.segmentCount() == 1);
}

TEST_CASE("polygonPath puts its corners on the circle, the first at the start angle", "[shapes]")
{
    const Path p = shape::polygonPath({10, 10}, 5, 6, 0);
    REQUIRE(p.closed);
    REQUIRE(p.anchors.size() == 6);
    REQUIRE(near(p.anchors[0].pos.x, 15.0f));
    REQUIRE(near(p.anchors[0].pos.y, 10.0f));
    for (const Anchor& a : p.anchors)
        REQUIRE(near(distance(a.pos, {10, 10}), 5.0f, 1e-4f));
    REQUIRE(shape::polygonPath({0, 0}, 1, 1, 0).anchors.size() == 3); // at least a triangle
}

TEST_CASE("starPath alternates tips and valleys", "[shapes]")
{
    const Path p = shape::starPath({0, 0}, 10, 4, 5, -shape::kPi / 2);
    REQUIRE(p.closed);
    REQUIRE(p.anchors.size() == 10);
    REQUIRE(near(p.anchors[0].pos.x, 0.0f, 1e-4f));
    REQUIRE(near(p.anchors[0].pos.y, -10.0f, 1e-4f)); // the first tip points up
    for (std::size_t i = 0; i < p.anchors.size(); ++i)
        REQUIRE(near(length(p.anchors[i].pos), i % 2 == 0 ? 10.0f : 4.0f, 1e-4f));
    REQUIRE(shape::starPath({0, 0}, 1, 0.5f, 1, 0).anchors.size() == 6); // at least three tips
}
