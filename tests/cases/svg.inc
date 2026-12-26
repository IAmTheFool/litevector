// SVG export: the viewBox, one <path> per shape, colors, opacity, curves.

namespace
{
std::string svgOf(const Drawing& d) { return svg::toString(d); }
bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
} // namespace

TEST_CASE("SVG: an empty page is just the svg element with its size", "[svg]")
{
    Drawing d;
    d.reset(300, 200);
    REQUIRE(svgOf(d) ==
            "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"300\" height=\"200\" viewBox=\"0 0 300 200\">\n</svg>\n");
}

TEST_CASE("SVG: a line is a straight path with the stroke attributes", "[svg]")
{
    Drawing d;
    Shape line;
    line.subpaths = {shape::linePath({0, 0}, {10, 10})};
    line.style.fill.reset();
    line.style.stroke = Rgba8{255, 0, 0, 255};
    line.style.strokeWidth = 3;
    line.style.cap = StrokeCap::Round;
    line.style.join = StrokeJoin::Round;
    line.style.opacity = 0.5f;
    d.addShape(line);
    REQUIRE(has(svgOf(d),
                "  <path d=\"M0 0 L10 10\" fill=\"none\" stroke=\"#ff0000\" stroke-opacity=\"0.5\" stroke-width=\"3\" "
                "stroke-linecap=\"round\" stroke-linejoin=\"round\"/>\n"));
}

TEST_CASE("SVG: a filled shape with no stroke says stroke none and has fill opacity", "[svg]")
{
    Drawing d;
    Shape r = testRect(0, 0, 4, 2);
    r.style.fill = Rgba8{16, 32, 255, 128};
    r.style.stroke.reset();
    d.addShape(r);
    const std::string s = svgOf(d);
    REQUIRE(has(s, "d=\"M0 0 L4 0 L4 2 L0 2 L0 0 Z\""));
    REQUIRE(has(s, "fill=\"#1020ff\""));
    REQUIRE(has(s, "fill-opacity=\"0.5019608\""));
    REQUIRE(has(s, "stroke=\"none\""));
    REQUIRE_FALSE(has(s, "stroke-width"));
}

TEST_CASE("SVG: curved segments use C and straight ones use L", "[svg]")
{
    Drawing d;
    Shape e;
    e.subpaths = {shape::ellipsePath({0, 0, 10, 20})};
    d.addShape(e);
    Shape mixed;
    mixed.subpaths.emplace_back();
    mixed.subpaths.front().anchors.push_back(Anchor{{0, 0}, {}, {5, 0}, true});
    mixed.subpaths.front().anchors.push_back(Anchor{{10, 10}, {0, -5}, {}, true});
    mixed.subpaths.front().anchors.push_back(Anchor{{20, 10}, {}, {}, false});
    d.addShape(mixed);
    const std::string s = svgOf(d);
    REQUIRE(has(s, "C"));
    REQUIRE(has(s, "M0 0 C5 0 10 5 10 10 L20 10\""));
    REQUIRE_FALSE(has(s, "M0 0 C5 0 10 5 10 10 L20 10 Z")); // open: no Z
}

TEST_CASE("SVG: shapes come out in drawing order and lone points are skipped", "[svg]")
{
    Drawing d;
    Shape first = testRect(0, 0, 1, 1);
    first.style.fill = Rgba8{1, 1, 1, 255};
    Shape second = testRect(0, 0, 1, 1);
    second.style.fill = Rgba8{2, 2, 2, 255};
    Shape dot;
    dot.subpaths.emplace_back();
    dot.subpaths.front().anchors.push_back(Anchor{{5, 5}, {}, {}, false});
    d.addShapes({first, dot, second});
    const std::string s = svgOf(d);
    REQUIRE(s.find("#010101") < s.find("#020202"));
    std::size_t paths = 0;
    for (std::size_t at = s.find("<path"); at != std::string::npos; at = s.find("<path", at + 1))
        ++paths;
    REQUIRE(paths == 2);
}

TEST_CASE("SVG: shapes outside the page are written, the viewBox crops them", "[svg]")
{
    Drawing d;
    d.reset(100, 100);
    d.addShape(testRect(500, 500, 600, 600));
    REQUIRE(has(svgOf(d), "M500 500"));
}

TEST_CASE("SVG: a snapshot gives the same text as the drawing", "[svg]")
{
    const Drawing d = richDrawing();
    std::ostringstream out;
    svg::write(out, d.snapshot());
    REQUIRE(out.str() == svgOf(d));
}

TEST_CASE("SVG: save writes the file atomically and reports failure", "[svg][file]")
{
    const std::string path = (std::filesystem::temp_directory_path() / "vector_test_export.svg").string();
    const Drawing d = richDrawing();
    REQUIRE(svg::save(d.snapshot(), path));
    {
        // Closed before the remove below: Windows will not delete a file that is still open.
        std::ifstream in(path);
        std::stringstream text;
        text << in.rdbuf();
        REQUIRE(text.str() == svgOf(d));
    }
    REQUIRE_FALSE(std::filesystem::exists(path + ".tmp"));
    std::filesystem::remove(path);
    REQUIRE_FALSE(svg::save(d.snapshot(), (std::filesystem::temp_directory_path() / "vector_no_dir_zz" / "x.svg").string()));
}

TEST_CASE("SVG writes dashes, a changed miter limit and see-through colors", "[io][svg]")
{
    Drawing d;
    Shape s = testRect(0, 0, 10, 10);
    s.style.fill = Rgba8{255, 0, 0, 0};
    s.style.miterLimit = 8;
    s.style.dash = 5;
    d.setDocument({s}, 100, 100);
    const std::string out = svg::toString(d);
    REQUIRE(out.find("fill-opacity=\"0\"") != std::string::npos);
    REQUIRE(out.find("stroke-miterlimit=\"8\"") != std::string::npos);
    REQUIRE(out.find("stroke-dasharray=\"5 5\"") != std::string::npos);

    d.setDocument({testRect(0, 0, 10, 10)}, 100, 100);
    REQUIRE(svg::toString(d).find("dasharray") == std::string::npos);
    REQUIRE(svg::toString(d).find("miterlimit") == std::string::npos); // SVG's default
}
