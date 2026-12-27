// The ground the boolean engine stands on: roots, cutting curves, and the oracle
// that judges results.

namespace
{
bool samePoint(Point a, Point b) { return distance(a, b) < 1e-9; }
const Cubic kWave{{0, 0}, {10, 30}, {20, -30}, {30, 0}};
} // namespace

TEST_CASE("Roots of a quadratic", "[boolean][roots]")
{
    REQUIRE(roots::quadratic(1, -1, 1) == std::vector<double>{0.5}); // a touch
    REQUIRE(roots::quadratic(-1, 0, 1) == std::vector<double>{0.5}); // a straight line
    REQUIRE(roots::quadratic(1, 1, 1).empty());
    REQUIRE(roots::quadratic(0, 0, 0).empty());
    REQUIRE(roots::quadratic(1, -3, 1).size() == 2);
}

TEST_CASE("Roots of a cubic: crossings, touches, ends and none", "[boolean][roots]")
{
    const auto three = roots::cubic(-1, 3, -3, 1);
    REQUIRE(three.size() == 3);
    REQUIRE(near(three[1], 0.5, 1e-9));
    // (t - 0.5)^2 touches zero without crossing it.
    const auto touch = roots::cubic(0.25, -1.0 / 12, -1.0 / 12, 0.25);
    REQUIRE(touch.size() == 1);
    REQUIRE(near(touch[0], 0.5, 1e-6));
    REQUIRE(roots::cubic(0, 1, 1, 0) == std::vector<double>{0.0, 1.0});
    REQUIRE(roots::cubic(1, 2, 3, 4).empty());
    REQUIRE(roots::cubic(0, 0, 0, 0).empty());
    // The size of the numbers does not matter.
    REQUIRE(roots::cubic(-1e-8, 3e-8, -3e-8, 1e-8).size() == 3);
    REQUIRE(roots::cubic(-1e8, 3e8, -3e8, 1e8).size() == 3);
}

TEST_CASE("Splitting a curve keeps its shape and joins exactly", "[boolean][bezier]")
{
    const auto parts = bezier::splitAt(kWave, {0.7, 0.2, 0.2, 0.0, 1.0, -3.0});
    REQUIRE(parts.size() == 3);
    REQUIRE(parts.front().p0 == kWave.p0);
    REQUIRE(parts.back().p3 == kWave.p3);
    const double from[] = {0.0, 0.2, 0.7}, to[] = {0.2, 0.7, 1.0};
    for (std::size_t i = 0; i < 3; ++i)
    {
        if (i > 0)
            REQUIRE(parts[i].p0 == parts[i - 1].p3);
        for (const double t : {0.0, 0.3, 0.5, 1.0})
            REQUIRE(samePoint(parts[i].at(t), kWave.at(from[i] + (to[i] - from[i]) * t)));
    }
}

TEST_CASE("A straight segment splits into straight segments", "[boolean][bezier]")
{
    const Cubic line{{0, 0}, {0, 0}, {10, 0}, {10, 0}};
    for (const Cubic& part : bezier::splitAt(line, {0.25, 0.5}))
        REQUIRE(part.isStraight());
    REQUIRE(bezier::monotoneParams(line).empty());
}

TEST_CASE("Monotone pieces turn back on neither axis", "[boolean][bezier]")
{
    const Cubic loop{{0, 0}, {150, 100}, {-50, 100}, {100, 0}};
    for (const Cubic& c : {kWave, loop})
        for (const Cubic& part : bezier::splitAt(c, bezier::monotoneParams(c)))
        {
            const Bounds box = bezier::bounds(part), ends = Bounds::fromCorners(part.p0, part.p3);
            REQUIRE(near(box.x0, ends.x0, 1e-6));
            REQUIRE(near(box.x1, ends.x1, 1e-6));
            REQUIRE(near(box.y0, ends.y0, 1e-6));
            REQUIRE(near(box.y1, ends.y1, 1e-6));
        }
}

TEST_CASE("Boolean operations on inside and outside", "[boolean]")
{
    using boolean::combine;
    REQUIRE(combine(BooleanOp::Unite, false, true));
    REQUIRE_FALSE(combine(BooleanOp::Subtract, true, true));
    REQUIRE(combine(BooleanOp::Intersect, true, true));
    REQUIRE_FALSE(combine(BooleanOp::Exclude, true, true));
    REQUIRE(boolean::filled(-2, ShapeFillRule::NonZero));
    REQUIRE_FALSE(boolean::filled(-2, ShapeFillRule::EvenOdd));
    REQUIRE(boolean::filled(-1, ShapeFillRule::EvenOdd));
}

TEST_CASE("The oracle accepts right results and rejects wrong ones", "[boolean][oracle]")
{
    const BooleanOperand a{{shape::rectPath({0, 0, 10, 10})}}, b{{shape::rectPath({20, 0, 30, 10})}};
    const std::vector<Path> both{a.paths[0], b.paths[0]};
    REQUIRE(oracle::judge(a, b, BooleanOp::Unite, both).ok());
    REQUIRE(oracle::judge(a, b, BooleanOp::Exclude, both).ok());
    REQUIRE(oracle::judge(a, b, BooleanOp::Subtract, a.paths).ok());
    REQUIRE(oracle::judge(a, b, BooleanOp::Unite, a.paths).wrong > 0); // a shape lost
    REQUIRE(oracle::judge(a, b, BooleanOp::Intersect, both).wrong > 0); // too much
    REQUIRE(oracle::judge(a, b, BooleanOp::Unite, {}).wrong > 0);
    REQUIRE_FALSE(oracle::judge({}, {}, BooleanOp::Unite, {}).ok()); // nothing to judge
}

TEST_CASE("The oracle reads each operand with its fill rule", "[boolean][oracle]")
{
    // Two squares, one inside the other, running the same way.
    const std::vector<Path> nested{shape::rectPath({0, 0, 30, 30}), shape::rectPath({10, 10, 20, 20})};
    const BooleanOperand solid{nested, ShapeFillRule::NonZero}, holed{nested, ShapeFillRule::EvenOdd};
    const std::vector<Path> middle{shape::rectPath({10, 10, 20, 20})};
    REQUIRE(oracle::judge(solid, holed, BooleanOp::Subtract, middle).ok());
    REQUIRE_FALSE(oracle::judge(holed, solid, BooleanOp::Subtract, middle).ok());
}
