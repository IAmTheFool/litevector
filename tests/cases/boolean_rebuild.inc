// The result as paths, through the engine's public function.

namespace
{
std::vector<Path> computed(const BooleanOperand& a, const BooleanOperand& b, BooleanOp op)
{
    std::vector<Path> out = must(boolean::compute(a, b, op));
    REQUIRE(oracle::judge(a, b, op, out).wrong == 0);
    for (const Path& p : out)
    {
        REQUIRE(p.closed);
        REQUIRE(p.anchors.size() >= 2);
    }
    return out;
}

std::vector<std::size_t> anchorCounts(const std::vector<Path>& paths)
{
    std::vector<std::size_t> out;
    for (const Path& p : paths)
        out.push_back(p.anchors.size());
    std::sort(out.begin(), out.end());
    return out;
}

using Counts = std::vector<std::size_t>;
} // namespace

TEST_CASE("Squares combine into clean outlines", "[boolean][rebuild]")
{
    const BooleanOperand a = square(0, 0, 20, 20), b = square(10, 10, 30, 30);
    REQUIRE(anchorCounts(computed(a, b, BooleanOp::Unite)) == Counts{8});
    REQUIRE(anchorCounts(computed(a, b, BooleanOp::Subtract)) == Counts{6});
    REQUIRE(anchorCounts(computed(a, b, BooleanOp::Intersect)) == Counts{4});
    REQUIRE(anchorCounts(computed(a, b, BooleanOp::Exclude)) == Counts{6, 6});
    // Side by side: the corners on the joined sides are not needed any more.
    REQUIRE(anchorCounts(computed(square(0, 0, 10, 10), square(10, 0, 20, 10), BooleanOp::Unite)) == Counts{4});
}

TEST_CASE("A hole is its own path, running the other way", "[boolean][rebuild]")
{
    const auto ring = computed(square(0, 0, 30, 30), square(10, 10, 20, 20), BooleanOp::Subtract);
    REQUIRE(anchorCounts(ring) == Counts{4, 4});
    const oracle::Polygons outline = oracle::polygons(ring, 0.01);
    REQUIRE(oracle::winding(outline, {15, 15}) == 0);
    REQUIRE(std::abs(oracle::winding(outline, {5, 5})) == 1);
}

TEST_CASE("Curves nothing cut come back exactly as they were", "[boolean][rebuild]")
{
    const Path circle = shape::ellipsePath({3.3, 7.7, 40.1, 44.5}), other = shape::ellipsePath({100, 0, 120, 20});
    const auto out = computed({{circle}}, {{other}}, BooleanOp::Unite);
    REQUIRE(anchorCounts(out) == Counts{4, 4});
    for (const Path& original : {circle, other})
        for (const Anchor& anchor : original.anchors)
            REQUIRE(std::any_of(out.begin(), out.end(),
                                [&](const Path& p)
                                {
                                    return std::any_of(p.anchors.begin(), p.anchors.end(),
                                                       [&](const Anchor& x) { return x.pos == anchor.pos; });
                                }));
    // Combined with itself, a circle is still four anchors.
    REQUIRE(anchorCounts(computed({{circle}}, {{circle}}, BooleanOp::Unite)) == Counts{4});
    REQUIRE(computed({{circle}}, {{circle}}, BooleanOp::Subtract).empty());
}

TEST_CASE("Cut circles keep only the anchors they need", "[boolean][rebuild]")
{
    const BooleanOperand a{{shape::ellipsePath({0, 0, 40, 40})}}, b{{shape::ellipsePath({20, 0, 60, 40})}};
    // Three of each circle's anchors are outside the other, plus the two crossings.
    const auto lens = computed(a, b, BooleanOp::Intersect);
    REQUIRE(anchorCounts(lens) == Counts{4});
    REQUIRE(computed(a, b, BooleanOp::Unite).size() == 1);
}

TEST_CASE("A result can be combined again", "[boolean][rebuild]")
{
    BooleanOperand sum = square(0, 0, 10, 10);
    for (int i = 1; i < 12; ++i)
    {
        const BooleanOperand next{{shape::ellipsePath({i * 6.0, i % 3 * 3.0, i * 6.0 + 10, i % 3 * 3.0 + 10})}};
        sum = {computed(sum, next, BooleanOp::Unite)};
    }
    REQUIRE(sum.paths.size() == 1);
}

TEST_CASE("Nothing in gives nothing out", "[boolean][rebuild]")
{
    REQUIRE(computed({}, {}, BooleanOp::Unite).empty());
    REQUIRE(computed(square(0, 0, 10, 10), square(20, 20, 30, 30), BooleanOp::Intersect).empty());
}
