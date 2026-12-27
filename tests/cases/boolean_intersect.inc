// Where two segments cross, touch or run along each other.

namespace
{
Cubic lineSegment(Point a, Point b) { return {a, a, b, b}; }

// The quarter circle from angle 0 to 90 degrees, turned by `quarter` steps.
Cubic quarterArc(Point c, double r, int quarter = 0)
{
    const double k = bezier::kCircleHandle * r;
    auto turn = [&](Point p)
    {
        for (int i = 0; i < quarter; ++i)
            p = {-p.y, p.x};
        return c + p;
    };
    return {turn({r, 0}), turn({r, k}), turn({k, r}), turn({0, r})};
}

boolean::Intersections meet(const Cubic& a, const Cubic& b) { return must(boolean::intersect(a, b)); }

// Every hit lies on both segments at the parameters it gives.
void requireOnBoth(const Cubic& a, const Cubic& b, const boolean::Intersections& x)
{
    for (const boolean::Hit& h : x.hits)
    {
        REQUIRE(distance(a.at(h.t), h.at) <= 1e-5);
        REQUIRE(distance(b.at(h.s), h.at) <= 1e-5);
    }
}
} // namespace

TEST_CASE("Two lines cross at the right parameters", "[boolean][intersect]")
{
    const Cubic a = lineSegment({0, 0}, {10, 10}), b = lineSegment({0, 10}, {40, -30});
    const auto x = meet(a, b);
    REQUIRE(x.hits.size() == 1);
    REQUIRE_FALSE(x.overlap.has_value());
    REQUIRE(distance(x.hits[0].at, {5, 5}) < 1e-6);
    requireOnBoth(a, b, x);
    REQUIRE(meet(a, lineSegment({0, 1}, {10, 11})).hits.empty()); // parallel
}

TEST_CASE("Curves that cross more than once", "[boolean][intersect]")
{
    const Cubic wave{{0, 0}, {10, 30}, {20, -30}, {30, 0}};
    const Cubic axis = lineSegment({-5, 0}, {35, 0});
    const auto x = meet(wave, axis);
    REQUIRE(x.hits.size() == 3);
    REQUIRE(x.hits[0].t == 0.0);
    REQUIRE(x.hits[2].t == 1.0);
    requireOnBoth(wave, axis, x);
}

TEST_CASE("Curves that only touch give one hit", "[boolean][intersect]")
{
    // A line along the top of an arc, and two circles that kiss, at their ends and mid-segment.
    const Cubic arc{{0, 0}, {0, 40}, {100, 40}, {100, 0}};
    REQUIRE(meet(arc, lineSegment({0, 30}, {100, 30})).hits.size() == 1);
    REQUIRE(meet(quarterArc({0, 0}, 50), quarterArc({100, 0}, 50, 1)).hits.size() == 1);
    const Cubic mirrored{{0, 60}, {0, 20}, {100, 20}, {100, 60}};
    const auto x = meet(arc, mirrored);
    REQUIRE(x.hits.size() == 1);
    REQUIRE(near(x.hits[0].t, 0.5, 1e-3));
    REQUIRE(meet(arc, lineSegment({0, 30.01}, {100, 30.01})).hits.empty()); // just apart
    REQUIRE(meet(arc, lineSegment({0, 29.999}, {100, 29.999})).hits.size() == 2); // just through
}

TEST_CASE("Segments that meet end to end", "[boolean][intersect]")
{
    const auto x = meet(quarterArc({0, 0}, 50), quarterArc({0, 0}, 50, 1));
    REQUIRE_FALSE(x.overlap.has_value());
    REQUIRE(x.hits.size() == 1);
    REQUIRE(x.hits[0].t == 1.0);
    REQUIRE(x.hits[0].s == 0.0);
}

TEST_CASE("Identical and reversed segments overlap whole", "[boolean][intersect]")
{
    const Cubic c = quarterArc({0, 0}, 50);
    const auto same = meet(c, c);
    REQUIRE(same.hits.empty());
    REQUIRE(must(same.overlap).b0 == 0.0);
    REQUIRE(must(same.overlap).b1 == 1.0);
    const auto back = meet(c, Cubic{c.p3, c.p2, c.p1, c.p0});
    REQUIRE(must(back.overlap).b0 == 1.0);
    REQUIRE(must(back.overlap).b1 == 0.0);
}

TEST_CASE("A shared stretch is found with its ends", "[boolean][intersect]")
{
    const Cubic c{{0, 0}, {10, 40}, {60, -20}, {90, 10}};
    const auto x = meet(bezier::piece(c, 0.0, 0.7), bezier::piece(c, 0.4, 1.0));
    const boolean::Overlap o = must(x.overlap);
    REQUIRE(near(o.a0, 0.4 / 0.7, 1e-6));
    REQUIRE(o.a1 == 1.0);
    REQUIRE(o.b0 == 0.0);
    REQUIRE(near(o.b1, 0.5, 1e-6));
    REQUIRE(x.hits.empty());

    const auto lines = meet(lineSegment({0, 0}, {10, 0}), lineSegment({15, 0}, {5, 0}));
    const Cubic a = lineSegment({0, 0}, {10, 0});
    REQUIRE(distance(a.at(must(lines.overlap).a0), {5, 0}) < 1e-6);
    REQUIRE(must(lines.overlap).a1 == 1.0);
    // Collinear but only end to end: a hit, not an overlap.
    const auto touch = meet(a, lineSegment({10, 0}, {20, 0}));
    REQUIRE_FALSE(touch.overlap.has_value());
    REQUIRE(touch.hits.size() == 1);
}

TEST_CASE("Nearly identical segments", "[boolean][intersect]")
{
    const Cubic c = quarterArc({0, 0}, 50);
    auto moved = [&](double d) { return Cubic{c.p0 + Point{d, d}, c.p1 + Point{d, d}, c.p2 + Point{d, d}, c.p3 + Point{d, d}}; };
    REQUIRE(meet(c, moved(1e-9)).overlap.has_value()); // within tolerance: the same
    const auto apart = meet(c, moved(0.001));          // outside it: they never meet
    REQUIRE_FALSE(apart.overlap.has_value());
    REQUIRE(apart.hits.empty());
}

TEST_CASE("A segment that is a point meets nothing", "[boolean][intersect]")
{
    const auto x = meet(lineSegment({5, 5}, {5, 5}), lineSegment({0, 0}, {10, 10}));
    REQUIRE(x.hits.empty());
    REQUIRE_FALSE(x.overlap.has_value());
}

TEST_CASE("Random curves: every crossing of their polylines is found", "[boolean][intersect]")
{
    std::mt19937 rng(7);
    std::uniform_real_distribution<double> d(0, 100);
    auto point = [&] { const double x = d(rng); return Point{x, d(rng)}; };
    auto curve = [&] { const Point a = point(), b = point(), c = point(); return Cubic{a, b, c, point()}; };
    auto side = [](Point o, Point a, Point b) { return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x); };
    constexpr int kSteps = 100;
    for (int n = 0; n < 200; ++n)
    {
        const Cubic a = curve(), b = curve();
        const auto x = meet(a, b);
        requireOnBoth(a, b, x);
        for (int i = 0; i < kSteps; ++i)
            for (int j = 0; j < kSteps; ++j)
            {
                const Point p = a.at(i / 100.0), q = a.at((i + 1) / 100.0), r = b.at(j / 100.0), s = b.at((j + 1) / 100.0);
                if (side(p, q, r) * side(p, q, s) < 0 && side(r, s, p) * side(r, s, q) < 0)
                    REQUIRE(std::any_of(x.hits.begin(), x.hits.end(),
                                        [&](const boolean::Hit& h) { return distance(h.at, p) < 5; }));
            }
    }
}

// Each of these once lost the shared stretch: the closest-point search settled on
// the wrong pass of a loop or of a sharp turn.
TEST_CASE("Shared stretches of curves that loop or turn sharply", "[boolean][intersect]")
{
    const Cubic loop{{39.903701, 89.294150}, {89.185305, 13.945762}, {28.583143, 69.218718}, {95.186906, 59.348228}};
    const Cubic a = bezier::piece(loop, 0.107489, 0.339845), b = bezier::piece(loop, 0.193213, 0.893694);
    for (const Cubic& other : {b, Cubic{b.p3, b.p2, b.p1, b.p0}})
    {
        const boolean::Overlap o = must(meet(a, other).overlap);
        REQUIRE(near(o.a0, (0.193213 - 0.107489) / (0.339845 - 0.107489), 1e-6));
        REQUIRE(o.a1 == 1.0);
    }
    for (int i = 0; i <= 50; ++i)
        REQUIRE(boolean::closestOnCurve(loop, loop.at(i / 50.0)).gap < 1e-9);
}
