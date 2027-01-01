// Length units (core/units/length.hpp) and what uses them.

TEST_CASE("Units: a length is converted and shown in the chosen unit", "[units]")
{
    REQUIRE(units::format(96.0, LengthUnit::In) == "1");
    REQUIRE(units::format(96.0, LengthUnit::Mm) == "25.4");
    REQUIRE(units::format(96.0, LengthUnit::Pt) == "72");
    REQUIRE(units::format(96.0, LengthUnit::Pc) == "6");
    REQUIRE(units::fromName("cm") == LengthUnit::Cm);
    REQUIRE_FALSE(units::fromName("%").has_value());
}

TEST_CASE("Units: typed text is read in the box's unit, and suffixes convert", "[units]")
{
    REQUIRE(valueOf(numinput::evaluate("10", "mm")) == Catch::Approx(10));
    REQUIRE(valueOf(numinput::evaluate("1in+2", "mm")) == Catch::Approx(27.4));
    REQUIRE(valueOf(numinput::evaluate("10mm*2", "mm")) == Catch::Approx(20));
    REQUIRE(valueOf(numinput::evaluate("96px", "in")) == Catch::Approx(1));
}

TEST_CASE("Units: a page size can be typed in any unit", "[units][page]")
{
    REQUIRE(pageLength("210", LengthUnit::Mm) == 794);
    REQUIRE(pageLength("8.5in", LengthUnit::Px) == 816);
    REQUIRE(pageLength("816", LengthUnit::Px) == 816);
    REQUIRE_FALSE(pageLength("3.5", LengthUnit::Px).has_value());
    REQUIRE_FALSE(pageLength("9000mm", LengthUnit::Mm).has_value());
}

TEST_CASE("Units: a size set in mm has that size in the PDF", "[units][pdf]")
{
    AppState s;
    s.newDocument(816, 1056);
    Shape box;
    box.subpaths = {shape::rectPath(Bounds::fromCorners({0, 0}, {10, 10}))};
    const NodeId id = s.drawing.addShape(std::move(box));
    s.selection.only(id);
    const double typed = valueOf(numinput::evaluate("50mm", "mm")) * units::factor(LengthUnit::Mm);
    REQUIRE(xformcmd::apply(s, xform::Field::Width, typed));
    const auto b = valueOf(selops::selectionBounds(s.drawing, s.selection));
    // PDF points: 1/72 inch
    REQUIRE((b.x1 - b.x0) * pdf::kPointsPerUnit == Catch::Approx(50.0 / 25.4 * 72.0));
}

TEST_CASE("Units: scaling scales strokes only when asked to", "[units]")
{
    Shape s;
    s.subpaths = {shape::rectPath(Bounds::fromCorners({0, 0}, {10, 10}))};
    s.style.strokeWidth = 2;
    s.style.dash = 3;
    Shape kept = s;
    transformShape(kept, Affine::scaling({0, 0}, 4, 4));
    REQUIRE(kept.style.strokeWidth == 2);
    Shape scaled = s;
    transformShape(scaled, Affine::scaling({0, 0}, -4, 4), true);
    REQUIRE(scaled.style.strokeWidth == Catch::Approx(8));
    REQUIRE(scaled.style.dash == Catch::Approx(12));
    REQUIRE(scaled.style.gap == 0); // "same as the dash" stays so
}

TEST_CASE("Units: the preferences are kept between runs", "[units][io]")
{
    Preferences p;
    p.units = LengthUnit::Mm;
    p.nudge = 96.0 / 25.4;
    p.scaleStrokes = true;
    std::istringstream in(p.text());
    const Preferences q = Preferences::parse(in);
    REQUIRE(q.units == LengthUnit::Mm);
    REQUIRE(q.nudge == Catch::Approx(p.nudge));
    REQUIRE(q.scaleStrokes);
    std::istringstream junk("units=furlong\nnudge=-1\n");
    const Preferences d = Preferences::parse(junk);
    REQUIRE(d.units == LengthUnit::Px);
    REQUIRE(d.nudge == 1);
}
