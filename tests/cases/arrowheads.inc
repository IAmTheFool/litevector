// Arrowheads: the heads, the shortened line and what each output does with them.

namespace
{
Shape arrowLine(Arrowhead start, Arrowhead end, float width = 10)
{
    Shape s;
    s.subpaths = {shape::linePath({0, 0}, {100, 0})};
    s.style.fill.reset();
    s.style.strokeWidth = width;
    s.style.startArrow = start;
    s.style.endArrow = end;
    return s;
}
} // namespace

TEST_CASE("Every arrowhead is wound the same way as the stroke", "[arrows]")
{
    for (int i = 1; i < kArrowheadCount; ++i)
    {
        const Path head = arrows::detail::unit(static_cast<Arrowhead>(i));
        double area = 0;
        for (std::size_t k = 0; k < head.anchors.size(); ++k)
        {
            const Point a = head.anchors[k].pos, b = head.anchors[(k + 1) % head.anchors.size()].pos;
            area += a.x * b.y - a.y * b.x;
        }
        REQUIRE(area > 0);
        REQUIRE(arrows::inset(static_cast<Arrowhead>(i)) > 0);
    }
}

TEST_CASE("The shortened line ends inside its head, with no gap", "[arrows]")
{
    for (int i = 1; i < kArrowheadCount; ++i)
    {
        const auto kind = static_cast<Arrowhead>(i);
        const std::vector<Path> head{arrows::detail::unit(kind)};
        for (const double side : {-0.49, 0.0, 0.49}) // across the line's width
            REQUIRE(pathsContain(head, ShapeFillRule::NonZero, {-arrows::inset(kind), side}));
    }
}

TEST_CASE("A head's tip is on the end and the line stops inside it", "[arrows]")
{
    const Shape s = arrowLine(Arrowhead::None, Arrowhead::Triangle);
    const auto built = arrows::build(s.subpaths, s.style);
    REQUIRE(built.heads.size() == 1);
    REQUIRE(built.heads[0].anchors[0].pos.x == Catch::Approx(100));
    REQUIRE(built.line.size() == 1);
    REQUIRE(built.line[0].anchors.front().pos.x == Catch::Approx(0));
    REQUIRE(built.line[0].anchors.back().pos.x == Catch::Approx(100 - 39));
    REQUIRE(must(pathsBounds(built.heads)).x0 == Catch::Approx(60));
}

TEST_CASE("A head beyond the end leaves the line whole", "[arrows]")
{
    Shape s = arrowLine(Arrowhead::Triangle, Arrowhead::Triangle);
    s.style.arrowTip = ArrowTip::Beyond;
    s.style.endArrowScale = 2;
    const auto built = arrows::build(s.subpaths, s.style);
    REQUIRE(built.line == s.subpaths);
    const auto box = must(pathsBounds(built.heads));
    REQUIRE(box.x0 == Catch::Approx(-39));
    REQUIRE(box.x1 == Catch::Approx(100 + 78));
}

TEST_CASE("Closed paths have no arrowheads", "[arrows]")
{
    Shape s = testRect(0, 0, 100, 100);
    s.style.startArrow = s.style.endArrow = Arrowhead::Triangle;
    REQUIRE_FALSE(hasArrowheads(s));
    REQUIRE(plainStroke(s));
    REQUIRE(arrows::heads(s).empty());
}

TEST_CASE("Heads longer than their path replace the line", "[arrows]")
{
    const Shape s = arrowLine(Arrowhead::Triangle, Arrowhead::Triangle, 20);
    const auto built = arrows::build(s.subpaths, s.style);
    REQUIRE(built.line.empty());
    REQUIRE(built.heads.size() == 2);
}

TEST_CASE("Clicks, bounds, PNG, SVG and PDF see the arrowheads", "[arrows]")
{
    Drawing d;
    Shape s = arrowLine(Arrowhead::None, Arrowhead::Triangle);
    transformShape(s, Affine::translation({20, 50}));
    d.setDocument({s}, 200, 200);
    REQUIRE(hitShape(d, {82, 66}, 0.5).has_value()); // beside the line, inside the head
    REQUIRE(must(paintBounds(s)).y1 >= 70);

    const auto image = must(raster::render(d.document(), {1.0, true, 0}));
    const auto alpha = [&image](std::size_t x, std::size_t y)
    { return image.rgba[(y * static_cast<std::size_t>(image.width) + x) * 4 + 3]; };
    REQUIRE(alpha(82, 62) == 255); // the head
    REQUIRE(alpha(81, 50) == 255); // where the line meets it
    REQUIRE(alpha(119, 45) == 0);  // the line does not stick out beside the tip

    const std::string svg = svg::toString(d);
    REQUIRE(svg.find("M20 50 L81 50") != std::string::npos);
    REQUIRE(svg.find("M120 50 L80 70 L80 30 L120 50 Z") != std::string::npos);
    const std::string pdfText = pdf::toString(d.document());
    REQUIRE(pdfText.find("120 50 m") != std::string::npos);
}

TEST_CASE("Outline Stroke turns the arrowheads into paths", "[arrows]")
{
    Drawing d;
    d.setDocument({arrowLine(Arrowhead::Triangle, Arrowhead::Triangle)}, 200, 200);
    Selection sel;
    sel.set({d.shapes()[0].id});
    REQUIRE(selops::outlineStrokes(d, sel) == selops::OutlineOutcome::Done);
    const Shape& made = d.shapes()[0];
    REQUIRE(made.style.startArrow == Arrowhead::None);
    REQUIRE(made.style.endArrow == Arrowhead::None);
    const auto box = must(pathsBounds(made.subpaths));
    REQUIRE(box.x0 == Catch::Approx(0).margin(0.01));
    REQUIRE(box.y1 == Catch::Approx(20).margin(0.01));
}

TEST_CASE("Arrowheads are saved and loaded", "[arrows][io]")
{
    Drawing d;
    Shape s = arrowLine(Arrowhead::Barbed, Arrowhead::Circle);
    s.style.startArrowScale = 0.5f;
    s.style.endArrowScale = 3;
    s.style.arrowTip = ArrowTip::Beyond;
    s.style.blend = BlendMode::Multiply;
    d.setDocument({s}, 200, 200);
    const std::string text = written(d);
    REQUIRE(text.find("A 2 4 0.5 3 1 S ") != std::string::npos);
    const auto loaded = must(parsed(text));
    REQUIRE(std::get<Shape>(loaded.layers.at(0).children.at(0).content).style == s.style);
}
