// Compound shapes: core/document/compound_shape.hpp and its operations.
namespace
{
// Two 100 x 100 squares overlapping in a 50 x 50 corner, as a compound.
struct CompoundRig
{
    Drawing d;
    Selection sel;
    NodeId a, b, group = 0;
    explicit CompoundRig(BooleanOp op)
        : a(d.addShape(testRect(0, 0, 100, 100))), b(d.addShape(testRect(50, 50, 150, 150)))
    {
        sel.set({a, b});
        REQUIRE(selops::compoundShape(d, sel, op));
        group = findNode(d.document(), a)->parent;
    }
    std::vector<const Shape*> painted() const
    {
        std::vector<const Shape*> out;
        for (const PaintStep& step : paintSteps(d.document()))
            if (step.shape)
                out.push_back(step.shape);
        return out;
    }
    bool covers(Point p) const
    {
        const auto shapes = painted();
        return shapes.size() == 1 && pathsContain(shapes[0]->subpaths, shapes[0]->fillRule, p);
    }
};
} // namespace

TEST_CASE("A compound shape paints one result and keeps its members", "[compound]")
{
    const BooleanOp op = GENERATE(BooleanOp::Unite, BooleanOp::Subtract, BooleanOp::Intersect, BooleanOp::Exclude);
    CompoundRig r(op);
    REQUIRE(r.painted().size() == 1);
    CHECK(r.painted()[0]->id == r.group);
    CHECK(r.d.shapes().size() == 2);
    CHECK(r.covers(Point{25, 25}) == (op != BooleanOp::Intersect));
    CHECK(r.covers(Point{75, 75}) == (op == BooleanOp::Unite || op == BooleanOp::Intersect));
    CHECK(r.covers(Point{125, 125}) == (op == BooleanOp::Unite || op == BooleanOp::Exclude));
    CHECK_FALSE(validateDocument(r.d.document()));
}

TEST_CASE("Moving a member updates the compound's result, also through undo", "[compound]")
{
    CompoundRig r(BooleanOp::Subtract);
    REQUIRE_FALSE(r.covers(Point{75, 75}));
    r.sel.set({r.b});
    REQUIRE(selops::transform(r.d, r.sel, Affine::translation(Point{200, 0})));
    CHECK(r.covers(Point{75, 75}));
    r.d.undo();
    CHECK_FALSE(r.covers(Point{75, 75}));
}

TEST_CASE("The operation of a compound can be changed in one step", "[compound]")
{
    CompoundRig r(BooleanOp::Unite);
    REQUIRE(selops::compoundShape(r.d, r.sel, BooleanOp::Intersect));
    CHECK_FALSE(r.covers(Point{25, 25}));
    CHECK(r.covers(Point{75, 75}));
    r.d.undo();
    CHECK(r.covers(Point{25, 25}));
}

TEST_CASE("Expand makes the result a plain shape; Release keeps the members", "[compound]")
{
    CompoundRig r(BooleanOp::Intersect);
    const Document before = r.d.document();
    REQUIRE(selops::expandCompoundShape(r.d, r.sel));
    CHECK(r.d.shapes().size() == 1);
    CHECK(r.covers(Point{75, 75}));
    CHECK_FALSE(validateDocument(r.d.document()));
    r.d.undo();
    CHECK(r.d.document() == before);

    r.sel.only(r.group);
    selops::releaseCompoundShape(r.d, r.sel);
    CHECK(r.painted().size() == 2);
}

TEST_CASE("A member subtracted away is picked by its outline, not in the hole", "[compound][hit]")
{
    CompoundRig r(BooleanOp::Subtract);
    CHECK(hitShape(r.d, Point{25, 25}, 1.0) == r.a);
    CHECK_FALSE(hitShape(r.d, Point{75, 75}, 1.0).has_value());
    CHECK(hitShape(r.d, Point{150, 100}, 1.0) == r.b);
}

TEST_CASE("Compound shapes survive saving and loading", "[compound][io]")
{
    const BooleanOp op = GENERATE(BooleanOp::Unite, BooleanOp::Subtract, BooleanOp::Exclude);
    CompoundRig r(op);
    std::stringstream first;
    litevector::write(first, r.d);
    Drawing back;
    REQUIRE(litevector::read(first, back));
    std::stringstream second;
    litevector::write(second, back);
    CHECK(second.str() == first.str());
    int steps = 0;
    for (const PaintStep& step : paintSteps(back.document()))
        steps += step.shape ? 1 : 0;
    CHECK(steps == 1);
}
