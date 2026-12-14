// Point, Bounds, Affine and the cubic Bézier: the arithmetic everything else stands on.

TEST_CASE("Point arithmetic", "[geometry]")
{
    REQUIRE((Point{1, 2} + Point{3, 4}) == Point{4, 6});
    REQUIRE((Point{5, 5} - Point{1, 2}) == Point{4, 3});
    REQUIRE((Point{1, -2} * 3.0) == Point{3, -6});
    REQUIRE(-Point{1, -2} == Point{-1, 2});
    REQUIRE(dot(Point{1, 2}, Point{3, 4}) == 11.0);
    REQUIRE(length(Point{3, 4}) == 5.0);
    REQUIRE(distance(Point{1, 1}, Point{4, 5}) == 5.0);
    REQUIRE(lerp(Point{0, 0}, Point{10, 20}, 0.25) == Point{2.5, 5});
    REQUIRE(isZero(Point{}));
    REQUIRE_FALSE(isZero(Point{0, 1}));
}

TEST_CASE("Bounds: corners in any order, containment, overlap and union", "[geometry][bounds]")
{
    const Bounds b = Bounds::fromCorners({10, 8}, {2, 3});
    REQUIRE(b == Bounds{2, 3, 10, 8});
    REQUIRE(b.width() == 8.0);
    REQUIRE(b.height() == 5.0);
    REQUIRE(b.center() == Point{6, 5.5});
    REQUIRE(b.contains({2, 3})); // the edge counts
    REQUIRE_FALSE(b.contains({1.9, 5}));
    REQUIRE(b.intersects({10, 8, 20, 20})); // touching counts
    REQUIRE_FALSE(b.intersects({10.1, 0, 20, 20}));
    REQUIRE(b.united({0, 0, 3, 3}) == Bounds{0, 0, 10, 8});
    REQUIRE(b.expanded(1) == Bounds{1, 2, 11, 9});
}

TEST_CASE("pointsBounds and unitedBounds handle nothing", "[geometry][bounds]")
{
    REQUIRE_FALSE(pointsBounds({}).has_value());
    REQUIRE(must(pointsBounds({{1, 5}, {-2, 3}, {4, 0}})) == Bounds{-2, 0, 4, 5});
    REQUIRE_FALSE(unitedBounds(std::nullopt, std::nullopt).has_value());
    REQUIRE(must(unitedBounds(Bounds{0, 0, 1, 1}, std::nullopt)) == Bounds{0, 0, 1, 1});
    REQUIRE(must(unitedBounds(Bounds{0, 0, 1, 1}, Bounds{5, 5, 6, 6})) == Bounds{0, 0, 6, 6});
}

TEST_CASE("Affine: translation moves points but not vectors", "[geometry][affine]")
{
    const Affine t = Affine::translation({3, -2});
    REQUIRE(t.apply({1, 1}) == Point{4, -1});
    REQUIRE(t.applyVector({1, 1}) == Point{1, 1});
}

TEST_CASE("Affine: scaling keeps its origin fixed and mirrors on a negative factor", "[geometry][affine]")
{
    const Affine s = Affine::scaling({10, 10}, 2, 3);
    REQUIRE(s.apply({10, 10}) == Point{10, 10});
    REQUIRE(s.apply({11, 11}) == Point{12, 13});
    const Affine flip = Affine::scaling({5, 0}, -1, 1);
    REQUIRE(flip.apply({7, 4}) == Point{3, 4});
}

TEST_CASE("Affine: rotation turns clockwise on screen about its origin", "[geometry][affine]")
{
    const Affine r = Affine::rotation({0, 0}, shape::kPi / 2);
    const Point p = r.apply({1, 0});
    REQUIRE(near(p.x, 0.0, 1e-5));
    REQUIRE(near(p.y, 1.0, 1e-5)); // the x axis turns onto the y axis (down)
    const Affine about = Affine::rotation({5, 5}, 1.0);
    const Point c = about.apply({5, 5});
    REQUIRE(near(c.x, 5.0, 1e-5));
    REQUIRE(near(c.y, 5.0, 1e-5));
}

TEST_CASE("Affine::after composes in the order of the calls", "[geometry][affine]")
{
    const Affine scale = Affine::scaling({0, 0}, 2, 2);
    const Affine move = Affine::translation({1, 1});
    REQUIRE(move.after(scale).apply({1, 1}) == Point{3, 3}); // scale, then move
    REQUIRE(scale.after(move).apply({1, 1}) == Point{4, 4}); // move, then scale
    const Affine there = Affine::rotation({3, 4}, 0.7), back = Affine::rotation({3, 4}, -0.7);
    const Point p = back.after(there).apply({9, -2});
    REQUIRE(near(p.x, 9.0, 1e-4));
    REQUIRE(near(p.y, -2.0, 1e-4));
}

TEST_CASE("Cubic evaluates its ends and a quarter circle stays on the circle", "[geometry][bezier]")
{
    const double k = bezier::kCircleHandle;
    const Cubic arc{{1, 0}, {1, k}, {k, 1}, {0, 1}};
    REQUIRE(arc.at(0) == Point{1, 0});
    REQUIRE(arc.at(1) == Point{0, 1});
    for (int i = 0; i <= 10; ++i)
        REQUIRE(near(length(arc.at(static_cast<double>(i) / 10.0)), 1.0, 0.001)); // four arcs fit a circle to 0.03%
    REQUIRE(Cubic{{0, 0}, {0, 0}, {5, 5}, {5, 5}}.isStraight());
    REQUIRE_FALSE(arc.isStraight());
}

TEST_CASE("Flattening keeps every point on the curve and goes straight for a line", "[geometry][bezier]")
{
    const double k = bezier::kCircleHandle;
    const Cubic arc{{100, 0}, {100, 100 * k}, {100 * k, 100}, {0, 100}};
    std::vector<Point> pts{arc.p0};
    bezier::flattenInto(arc, 0.05, pts);
    REQUIRE(pts.size() > 4);
    REQUIRE(pts.back() == arc.p3);
    for (const Point& p : pts)
        REQUIRE(near(length(p), 100.0, 0.05));
    // A tighter tolerance never gives fewer points.
    std::vector<Point> fine{arc.p0};
    bezier::flattenInto(arc, 0.001, fine);
    REQUIRE(fine.size() > pts.size());

    std::vector<Point> straight{{0, 0}};
    bezier::flattenInto(Cubic{{0, 0}, {3, 3}, {6, 6}, {9, 9}}, 0.05, straight);
    REQUIRE(straight.size() == 2); // already a line
}

TEST_CASE("Cubic bounds include the extremes between the ends", "[geometry][bezier]")
{
    const Bounds b = bezier::bounds(Cubic{{0, 0}, {0, 10}, {10, 10}, {10, 0}});
    REQUIRE(near(b.x0, 0.0));
    REQUIRE(near(b.x1, 10.0));
    REQUIRE(near(b.y0, 0.0));
    REQUIRE(near(b.y1, 7.5)); // the control points reach 10, the curve only 7.5
    // A segment with no bulge is just its end points.
    REQUIRE(bezier::bounds(Cubic{{1, 2}, {1, 2}, {5, 6}, {5, 6}}) == Bounds{1, 2, 5, 6});
}

TEST_CASE("distanceToSegment clamps to the ends", "[geometry][bezier]")
{
    REQUIRE(near(bezier::distanceToSegment({5, 3}, {0, 0}, {10, 0}), 3.0));
    REQUIRE(near(bezier::distanceToSegment({-3, 4}, {0, 0}, {10, 0}), 5.0));
    REQUIRE(near(bezier::distanceToSegment({1, 1}, {2, 2}, {2, 2}), std::sqrt(2.0))); // a point
}
