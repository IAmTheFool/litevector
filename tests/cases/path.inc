// Path: segments, flattening, bounds, transforms, hit tests.

namespace
{
Path openL() // (0,0) -> (10,0) -> (10,10), open
{
    Path p;
    for (Point q : {Point{0, 0}, Point{10, 0}, Point{10, 10}})
        p.anchors.push_back(Anchor{q, {}, {}, false});
    return p;
}
} // namespace

TEST_CASE("Path counts its segments", "[path]")
{
    Path p;
    REQUIRE(p.segmentCount() == 0);
    p.anchors.push_back({});
    REQUIRE(p.segmentCount() == 0); // one anchor draws nothing
    p.anchors.push_back({});
    REQUIRE(p.segmentCount() == 1);
    p.closed = true;
    REQUIRE(p.segmentCount() == 2); // there and back
    REQUIRE(shape::rectPath({0, 0, 1, 1}).segmentCount() == 4);
}

TEST_CASE("Path segments use handle offsets from their anchors", "[path]")
{
    Path p;
    p.anchors.push_back(Anchor{{0, 0}, {}, {5, 0}, true});
    p.anchors.push_back(Anchor{{10, 10}, {0, -5}, {}, true});
    const Cubic c = p.segment(0);
    REQUIRE(c.p0 == Point{0, 0});
    REQUIRE(c.p1 == Point{5, 0});
    REQUIRE(c.p2 == Point{10, 5});
    REQUIRE(c.p3 == Point{10, 10});
}

TEST_CASE("flatten: a closed path ends where it began, an empty one gives nothing", "[path]")
{
    REQUIRE(flatten(Path{}).empty());
    const auto closed = flatten(shape::rectPath({0, 0, 10, 5}));
    REQUIRE(closed.size() == 5);
    REQUIRE(closed.front() == closed.back());
    const auto open = flatten(openL());
    REQUIRE(open.size() == 3);
    Path one;
    one.anchors.push_back(Anchor{{3, 4}, {}, {}, false});
    REQUIRE(flatten(one) == std::vector<Point>{{3, 4}});
}

TEST_CASE("pathBounds is the curve's box, not the control polygon's", "[path]")
{
    REQUIRE_FALSE(pathBounds(Path{}).has_value());
    const Bounds e = must(pathBounds(shape::ellipsePath({0, 0, 100, 50})));
    REQUIRE(near(e.x0, 0.0f, 0.001f));
    REQUIRE(near(e.y0, 0.0f, 0.001f));
    REQUIRE(near(e.x1, 100.0f, 0.001f));
    REQUIRE(near(e.y1, 50.0f, 0.001f));
    // A bump whose handles reach far above the curve.
    Path p;
    p.anchors.push_back(Anchor{{0, 0}, {}, {0, 10}, true});
    p.anchors.push_back(Anchor{{10, 0}, {0, 10}, {}, true});
    REQUIRE(near(must(pathBounds(p)).y1, 7.5f));
}

TEST_CASE("transformed moves anchors as points and handles as vectors", "[path]")
{
    Path p;
    p.anchors.push_back(Anchor{{1, 1}, {-1, 0}, {1, 0}, true});
    const Path moved = transformed(p, Affine::translation({10, 10}));
    REQUIRE(moved.anchors[0].pos == Point{11, 11});
    REQUIRE(moved.anchors[0].out == Point{1, 0}); // the handle did not move
    const Path doubled = transformed(p, Affine::scaling({0, 0}, 2, 2));
    REQUIRE(doubled.anchors[0].pos == Point{2, 2});
    REQUIRE(doubled.anchors[0].out == Point{2, 0});
    REQUIRE(doubled.anchors[0].smooth); // the kind is kept
    const Path turned = transformed(p, Affine::rotation({0, 0}, shape::kPi / 2));
    REQUIRE(near(turned.anchors[0].out.x, 0.0f, 1e-5f));
    REQUIRE(near(turned.anchors[0].out.y, 1.0f, 1e-5f));
}

TEST_CASE("pathContains: inside, outside, curves, and open paths filled as closed", "[path]")
{
    const Path rect = shape::rectPath({0, 0, 10, 10});
    REQUIRE(pathContains(rect, {5, 5}));
    REQUIRE_FALSE(pathContains(rect, {11, 5}));
    REQUIRE_FALSE(pathContains(rect, {5, -1}));
    const Path ell = shape::ellipsePath({0, 0, 100, 50});
    REQUIRE(pathContains(ell, {50, 25}));
    REQUIRE_FALSE(pathContains(ell, {1, 1})); // in the box, outside the ellipse
    REQUIRE(pathContains(openL(), {8, 3}));   // the implied closing edge makes a triangle
    REQUIRE_FALSE(pathContains(openL(), {2, 8}));
    Path line = shape::linePath({0, 0}, {5, 5});
    REQUIRE_FALSE(pathContains(line, {1, 1})); // fewer than three points: no area
}

TEST_CASE("distanceToPath follows the drawn line, closing edge only if closed", "[path]")
{
    const Path rect = shape::rectPath({0, 0, 10, 10});
    REQUIRE(near(distanceToPath(rect, {5, -3}), 3.0f));
    REQUIRE(near(distanceToPath(rect, {5, 5}), 5.0f)); // inside: the nearest edge
    REQUIRE(near(distanceToPath(openL(), {0, 10}), 10.0f));
    Path closedL = openL();
    closedL.closed = true;
    REQUIRE(near(distanceToPath(closedL, {0, 10}), std::sqrt(50.0f), 0.01f));
    REQUIRE(std::isinf(distanceToPath(Path{}, {0, 0})));
    Path one;
    one.anchors.push_back(Anchor{{3, 4}, {}, {}, false});
    REQUIRE(near(distanceToPath(one, {0, 0}), 5.0f));
}

TEST_CASE("pathTouchesBounds: crossing, ends inside, and missing", "[path]")
{
    const Bounds box{4, 4, 6, 6};
    REQUIRE(pathTouchesBounds(shape::linePath({0, 5}, {10, 5}), box)); // crosses, no end inside
    REQUIRE(pathTouchesBounds(shape::linePath({5, 5}, {50, 50}), box)); // starts inside
    REQUIRE_FALSE(pathTouchesBounds(shape::linePath({0, 0}, {10, 0}), box));
    REQUIRE_FALSE(pathTouchesBounds(shape::linePath({0, 10}, {10, 0}), Bounds{0, 0, 1, 1}));
    REQUIRE_FALSE(pathTouchesBounds(shape::rectPath({0, 0, 100, 100}), box)); // box inside the outline
}
