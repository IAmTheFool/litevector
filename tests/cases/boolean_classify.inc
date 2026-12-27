// Which edges bound the result of each operation.

namespace
{
constexpr BooleanOp kBooleanOps[] = {BooleanOp::Unite, BooleanOp::Subtract, BooleanOp::Intersect, BooleanOp::Exclude};

std::vector<boolean::BoundaryEdge> boundaryOf(const BooleanOperand& a, const BooleanOperand& b, BooleanOp op,
                                              const boolean::Graph& g)
{
    auto kept = boolean::boundary(g, op, a.fillRule, b.fillRule);
    REQUIRE(oracle::openVertices(g, kept) == 0);
    const oracle::Verdict verdict = oracle::judgeBoundary(a, b, op, g, kept);
    REQUIRE(verdict.wrong == 0);
    return kept;
}

// How many edges each operation keeps.
std::vector<std::size_t> keptCounts(const BooleanOperand& a, const BooleanOperand& b)
{
    const boolean::Graph g = graphOf(a, b);
    std::vector<std::size_t> out;
    for (const BooleanOp op : kBooleanOps)
        out.push_back(boundaryOf(a, b, op, g).size());
    return out;
}
} // namespace

TEST_CASE("Each operation keeps its own edges", "[boolean][classify]")
{
    // Unite, subtract, intersect, exclude.
    REQUIRE(keptCounts(square(0, 0, 20, 20), square(10, 10, 30, 30)) == std::vector<std::size_t>{8, 6, 4, 12});
    REQUIRE(keptCounts(square(0, 0, 10, 10), square(20, 0, 30, 10)) == std::vector<std::size_t>{8, 4, 0, 8});
    REQUIRE(keptCounts(square(0, 0, 30, 30), square(10, 10, 20, 20)) == std::vector<std::size_t>{4, 8, 4, 8});
    REQUIRE(keptCounts(square(0, 0, 10, 10), square(0, 0, 10, 10)) == std::vector<std::size_t>{4, 0, 4, 0});
    REQUIRE(keptCounts(square(0, 0, 10, 10), square(10, 0, 20, 10)) == std::vector<std::size_t>{6, 4, 0, 6});
}

TEST_CASE("Fill rules decide what each operand covers", "[boolean][classify]")
{
    BooleanOperand nested{{shape::rectPath({0, 0, 30, 30}), shape::rectPath({10, 10, 20, 20})}};
    const boolean::Graph g = graphOf(nested, {});
    REQUIRE(boundaryOf(nested, {}, BooleanOp::Unite, g).size() == 4);
    nested.fillRule = ShapeFillRule::EvenOdd;
    REQUIRE(boundaryOf(nested, {}, BooleanOp::Unite, g).size() == 8);
}

// Two shared sides that start at one corner and end at different points were
// once left lying on each other.
TEST_CASE("Sides that share a corner and part of their length", "[boolean][classify]")
{
    const BooleanOperand a{{shape::rectPath({30, 30, 40, 40}), shape::rectPath({30, 30, 50, 50})}};
    const BooleanOperand b{{shape::rectPath({0, 30, 30, 60})}};
    const boolean::Graph g = graphOf(a, b);
    for (const BooleanOp op : kBooleanOps)
        boundaryOf(a, b, op, g);
}

TEST_CASE("Copies that differ by about the tolerance", "[boolean][classify]")
{
    std::mt19937 rng(21);
    std::uniform_real_distribution<double> nudge(-1.0, 1.0);
    for (const double size : {1e-5, 1e-6, 1e-7, 1e-8})
        for (int n = 0; n < 15; ++n)
        {
            const BooleanOperand a{{shape::ellipsePath({0, 0, 40, 40}), shape::rectPath({20, 20, 60, 50})}};
            BooleanOperand b = a;
            for (Path& p : b.paths)
                for (Anchor& anchor : p.anchors)
                {
                    anchor.pos.x += nudge(rng) * size;
                    anchor.pos.y += nudge(rng) * size;
                }
            const boolean::Graph g = must(boolean::buildGraph(a, b));
            for (const BooleanOp op : kBooleanOps)
                boundaryOf(a, b, op, g);
        }
}

TEST_CASE("Random shapes give a right and closed boundary", "[boolean][classify]")
{
    std::mt19937 rng(31);
    auto number = [&](int lo, int hi) { return std::uniform_int_distribution<int>(lo, hi)(rng); };
    auto gridShape = [&]
    {
        const double x = number(0, 4) * 10, y = number(0, 4) * 10, r = number(1, 3) * 10;
        return number(0, 1) != 0 ? shape::ellipsePath({x, y, x + r, y + r}) : shape::rectPath({x, y, x + r, y + r});
    };
    for (int n = 0; n < 60; ++n)
    {
        const BooleanOperand a{{gridShape(), gridShape()}, n % 2 != 0 ? ShapeFillRule::EvenOdd : ShapeFillRule::NonZero};
        const BooleanOperand b{{gridShape()}};
        const boolean::Graph g = graphOf(a, b);
        for (const BooleanOp op : kBooleanOps)
            boundaryOf(a, b, op, g);
    }
}
