// Stroke alignment, more dashes, the offset and dashes fitted to corners.

namespace
{
Shape strokedRect(StrokeAlign align, float width, double w = 100, double h = 100)
{
    Shape s = testRect(0, 0, w, h);
    s.style.align = align;
    s.style.strokeWidth = width;
    return s;
}

bool inStroke(const Shape& s, Point p)
{
    const auto area = stroke::outline(s);
    return area.has_value() && pathsContain(*area, ShapeFillRule::NonZero, p);
}

double lengthOf(const Path& p)
{
    double total = 0;
    for (std::size_t i = 0; i < p.segmentCount(); ++i)
        total += distance(p.segment(i).p0, p.segment(i).p3); // straight paths only
    return total;
}

std::vector<Path> cutLine(const Path& p, const std::vector<float>& pattern, double offset = 0, bool fit = false)
{
    return must(dashing::cut(p, pattern, offset, fit, 1000));
}
} // namespace

TEST_CASE("The dash pattern has up to three pairs", "[stroke]")
{
    ShapeStyle s;
    s.dash2 = 3;
    REQUIRE(dashPatternOf(s).empty()); // no first dash: solid
    s.dash = 8;
    REQUIRE(dashPatternOf(s) == std::vector<float>{8, 8, 3, 3});
    s.dash2 = 0;
    s.dash3 = 2;
    s.gap3 = 5;
    REQUIRE(dashPatternOf(s) == std::vector<float>{8, 8, 2, 5});
}

TEST_CASE("Cutting dashes follows the pattern and the offset", "[stroke]")
{
    const Path line = shape::linePath({0, 0}, {100, 0});
    const auto two = cutLine(line, {20, 10, 5, 5});
    REQUIRE(two.size() == 5); // 0-20 30-35 40-60 70-75 80-100
    REQUIRE(lengthOf(two[0]) == Catch::Approx(20));
    REQUIRE(two[1].anchors.front().pos.x == Catch::Approx(30));
    REQUIRE(lengthOf(two[1]) == Catch::Approx(5));

    const auto shifted = cutLine(line, {20, 10}, 25); // starts 5 before the next dash
    REQUIRE(shifted.front().anchors.front().pos.x == Catch::Approx(5));
    REQUIRE(lengthOf(shifted.front()) == Catch::Approx(20));
    REQUIRE_FALSE(dashing::cut(line, {0.01f, 0.01f}, 0, false, 1000).has_value()); // too many
}

TEST_CASE("A dash through the start of a closed path is one piece", "[stroke]")
{
    const Path box = shape::rectPath({0, 0, 100, 100});
    const auto dashes = cutLine(box, {30, 10}, 10); // starts inside a dash, ends inside one
    std::size_t atStart = 0;
    for (const Path& d : dashes)
        for (std::size_t i = 1; i + 1 < d.anchors.size(); ++i)
            atStart += distance(d.anchors[i].pos, box.anchors.front().pos) < 1e-6 ? 1U : 0U;
    REQUIRE(atStart == 1);
    const auto whole = cutLine(box, {500, 10});
    REQUIRE(whole.size() == 1);
    REQUIRE(whole.front().closed);
}

TEST_CASE("Fitted dashes are centred on corners and ends", "[stroke]")
{
    // 100 a side, period 30: three periods of 33.3 a side
    const auto box = cutLine(shape::rectPath({0, 0, 100, 100}), {20, 10}, 0, true);
    REQUIRE(box.size() == 12);
    for (const Anchor& corner : shape::rectPath({0, 0, 100, 100}).anchors)
    {
        std::size_t through = 0;
        for (const Path& d : box)
            for (std::size_t i = 1; i + 1 < d.anchors.size(); ++i)
                if (distance(d.anchors[i].pos, corner.pos) < 1e-6)
                {
                    ++through;
                    REQUIRE(lengthOf(d) == Catch::Approx(200.0 / 9)); // 20 stretched by 10/9
                }
        REQUIRE(through == 1);
    }
    const auto line = cutLine(shape::linePath({0, 0}, {100, 0}), {20, 10}, 0, true);
    REQUIRE(line.size() == 4);
    REQUIRE(line.front().anchors.front().pos.x == Catch::Approx(0));
    REQUIRE(lengthOf(line.front()) == Catch::Approx(100.0 / 9)); // half a dash
    REQUIRE(line.back().anchors.back().pos.x == Catch::Approx(100));
}

TEST_CASE("Inside and outside strokes stay on their side", "[stroke]")
{
    const Shape in = strokedRect(StrokeAlign::Inside, 10), out = strokedRect(StrokeAlign::Outside, 10);
    REQUIRE(inStroke(in, {9, 50}));
    REQUIRE(inStroke(in, {0.5, 0.5})); // a sharp corner
    REQUIRE_FALSE(inStroke(in, {-1, 50}));
    REQUIRE_FALSE(inStroke(in, {11, 50}));
    REQUIRE(inStroke(out, {-9, 50}));
    REQUIRE(inStroke(out, {-9.5, -9.5}));
    REQUIRE_FALSE(inStroke(out, {1, 50}));
    REQUIRE_FALSE(inStroke(out, {-11, 50}));
}

TEST_CASE("A hole's stroke goes to the filled side", "[stroke]")
{
    for (const bool sameDirection : {false, true})
    {
        Shape s = strokedRect(StrokeAlign::Inside, 5);
        Path hole = shape::rectPath({30, 30, 70, 70});
        if (!sameDirection)
            std::reverse(hole.anchors.begin(), hole.anchors.end());
        s.subpaths.push_back(hole);
        s.fillRule = ShapeFillRule::EvenOdd;
        REQUIRE(inStroke(s, {27, 50}));
        REQUIRE_FALSE(inStroke(s, {33, 50}));
    }
}

TEST_CASE("An inside stroke wider than its shape fills it and no more", "[stroke]")
{
    const Shape s = strokedRect(StrokeAlign::Inside, 40, 100, 10);
    for (const double x : {0.5, 50.0, 99.5})
        for (const double y : {0.5, 5.0, 9.5})
            REQUIRE(inStroke(s, {x, y}));
    REQUIRE_FALSE(inStroke(s, {50, -1}));
    REQUIRE_FALSE(inStroke(s, {101, 5}));
}

TEST_CASE("An open path is stroked centred whatever the alignment", "[stroke]")
{
    Shape s;
    s.subpaths = {shape::linePath({0, 0}, {100, 0})};
    s.style.strokeWidth = 10;
    s.style.align = StrokeAlign::Inside;
    REQUIRE(inStroke(s, {50, 4}));
    REQUIRE(inStroke(s, {50, -4}));
    REQUIRE(strokeReach(s) == 5.0);
}

TEST_CASE("Alignment is seen by clicks, bounds and the PNG", "[stroke]")
{
    Drawing d;
    Shape s = strokedRect(StrokeAlign::Outside, 10);
    s.style.fill.reset();
    d.setDocument({s}, 200, 200);
    REQUIRE(hitShape(d, {-8, 50}, 0.5).has_value());
    REQUIRE_FALSE(hitShape(d, {4, 50}, 0.5).has_value());
    REQUIRE(must(paintBounds(s)).x0 <= -10);

    Shape moved = s;
    transformShape(moved, Affine::translation({20, 20}));
    d.setDocument({moved}, 200, 200);
    const auto image = must(raster::render(d.document(), {1.0, true, 0}));
    const auto alpha = [&image](int x, int y)
    {
        const auto pixel = static_cast<std::size_t>(y) * static_cast<std::size_t>(image.width) +
                           static_cast<std::size_t>(x);
        return image.rgba[pixel * 4 + 3]; // 4 bytes a pixel, alpha last
    };
    REQUIRE(alpha(12, 70) == 255);
    REQUIRE(alpha(24, 70) == 0);
}

TEST_CASE("PDF and SVG draw the same stroke parts", "[stroke]")
{
    Drawing d;
    Shape s = strokedRect(StrokeAlign::Inside, 10);
    s.style.dash = 8;
    s.style.dash2 = 2;
    s.style.dashOffset = 9; // starts in a gap
    d.setDocument({s}, 200, 200);
    const std::string svg = svg::toString(d);
    REQUIRE(svg.find("M5 5 L95 5 L95 95 L5 95") != std::string::npos);
    REQUIRE(svg.find("stroke-dasharray=\"8 8 2 2\" stroke-dashoffset=\"9\"") != std::string::npos);
    const std::string pdfText = pdf::toString(d.document());
    REQUIRE(pdfText.find("[8 8 2 2] 9 d") != std::string::npos);

    s.style.fitDashes = true;
    d.setDocument({s}, 200, 200);
    REQUIRE(svg::toString(d).find("dasharray") == std::string::npos); // the dashes are paths
}

TEST_CASE("A dash through the start is cut for the canvas and PDF", "[stroke]")
{
    Shape s = testRect(0, 0, 100, 100);
    s.style.dash = 30;
    s.style.gap = 10;
    s.style.dashOffset = 10;
    auto parts = strokeParts(s);
    joinStartDashes(parts.front());
    REQUIRE(parts.front().dashes.empty());
    REQUIRE(parts.front().paths.get().size() == 10);
    s.style.dashOffset = 35; // starts in a gap: the renderer can do it
    parts = strokeParts(s);
    joinStartDashes(parts.front());
    REQUIRE(parts.front().dashes.size() == 2);
}

TEST_CASE("Outline Stroke takes the alignment and clears the stroke settings", "[stroke]")
{
    Drawing d;
    Shape s = strokedRect(StrokeAlign::Outside, 10);
    s.style.dash = 20;
    s.style.fitDashes = true;
    d.setDocument({s}, 200, 200);
    Selection sel;
    sel.set({d.shapes()[0].id});
    REQUIRE(selops::outlineStrokes(d, sel) == selops::OutlineOutcome::Done);
    const Shape& line = d.shapes()[1];
    REQUIRE(must(pathsBounds(line.subpaths)).x0 == Catch::Approx(-10));
    REQUIRE(line.style.align == StrokeAlign::Center);
    REQUIRE_FALSE(line.style.fitDashes);
    REQUIRE(line.style.dash == 0.0f);
}
