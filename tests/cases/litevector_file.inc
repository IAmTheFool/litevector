// The .litevector file: round trips, the exact bytes, and strict reading.

namespace
{
Drawing richDrawing()
{
    Drawing d;
    d.reset(640, 480);
    Shape ell;
    ell.subpaths = {shape::ellipsePath({1.25f, 2.5f, 100.125f, 50.0625f})};
    ell.style.fill = Rgba8{10, 20, 30, 128};
    ell.style.stroke.reset();
    ell.style.opacity = 0.35f;
    Shape line;
    line.subpaths = {shape::linePath({0.1f, -7}, {1e6f, 3.3333333f})};
    line.style.fill.reset();
    line.style.strokeWidth = 12.5f;
    line.style.cap = StrokeCap::Square;
    line.style.join = StrokeJoin::Round;
    line.group = 4;
    Shape pen;
    pen.subpaths.emplace_back();
    pen.subpaths.front().anchors.push_back(Anchor{{0, 0}, {-3, 1}, {3, -1}, true});
    pen.subpaths.front().anchors.push_back(Anchor{{9, 9}, {}, {2, 2}, false});
    pen.subpaths.front().anchors.push_back(Anchor{{-5, 8}, {1, 1}, {}, false});
    pen.group = 4;
    d.setDocument({ell, line, pen}, 640, 480);
    return d;
}

std::string written(const Drawing& d)
{
    std::ostringstream out;
    litevector::write(out, d);
    return out.str();
}

std::optional<litevector::Loaded> parsed(const std::string& text)
{
    std::istringstream in(text);
    return litevector::parse(in);
}
} // namespace

TEST_CASE("litevector writes the exact documented bytes", "[io][litevector]")
{
    Drawing d;
    Shape s = testRect(0, 0, 10, 5);
    s.style.fill = Rgba8{1, 2, 3, 255};
    s.style.stroke.reset();
    s.style.strokeWidth = 1.5f;
    s.style.cap = StrokeCap::Round;
    s.style.join = StrokeJoin::Bevel;
    s.style.opacity = 0.5f;
    d.setDocument({s}, 640, 480);
    REQUIRE(written(d) ==
            "LITEVECTOR1\n"
            "640 480\n"
            "1\n"
            "0 0 1 1 2 3 255 0 0 0 0 255 1.5 1 2 0.5 1\n"
            "1 4\n"
            "0 0 0 0 0 0 0\n"
            "10 0 0 0 0 0 0\n"
            "10 5 0 0 0 0 0\n"
            "0 5 0 0 0 0 0\n");
}

TEST_CASE("litevector round trips every field exactly", "[io][litevector]")
{
    const Drawing a = richDrawing();
    const auto loaded = parsed(written(a));
    REQUIRE(loaded.has_value());
    REQUIRE(must(loaded).width == 640);
    REQUIRE(must(loaded).height == 480);
    REQUIRE(sameShapes(must(loaded).shapes, a.shapes()));
    Drawing b;
    REQUIRE(b.shapes().empty());
    std::istringstream in(written(a));
    REQUIRE(litevector::read(in, b));
    REQUIRE(written(b) == written(a)); // the same bytes again
}

TEST_CASE("litevector round trips an empty drawing", "[io][litevector]")
{
    Drawing a;
    a.reset(33, 77);
    const auto loaded = parsed(written(a));
    REQUIRE(loaded.has_value());
    REQUIRE(must(loaded).shapes.empty());
    REQUIRE(must(loaded).width == 33);
}

TEST_CASE("A snapshot writes the same bytes as the drawing", "[io][litevector]")
{
    const Drawing d = richDrawing();
    std::ostringstream out;
    litevector::write(out, d.snapshot());
    REQUIRE(out.str() == written(d));
}

TEST_CASE("litevector accepts trailing whitespace and any whitespace between numbers", "[io][litevector]")
{
    std::string text = written(richDrawing());
    REQUIRE(parsed(text + "\n\n  \t").has_value());
    std::replace(text.begin(), text.end(), ' ', '\n');
    REQUIRE(parsed(text).has_value());
}

TEST_CASE("litevector refuses what is not a version it knows", "[io][litevector]")
{
    const std::string body = "\n10 10\n0\n";
    for (const char* magic : {"LITEVECTOR0", "LITEVECTOR2", "LITEVECTOR01", "LITEVECTOR", "LITEVECTOR-1", "LITEVECTOR1x",
                              "LITEPAINT3", "litevector1", ""})
        REQUIRE_FALSE(parsed(std::string(magic) + body).has_value());
    REQUIRE(parsed("LITEVECTOR1" + body).has_value());
}

TEST_CASE("litevector refuses page sizes out of range", "[io][litevector]")
{
    for (const char* size : {"0 10", "10 0", "8193 10", "10 8193", "-5 10", "1.5 10", "x 10"})
        REQUIRE_FALSE(parsed(std::string("LITEVECTOR1\n") + size + "\n0\n").has_value());
    REQUIRE(parsed("LITEVECTOR1\n8192 1\n0\n").has_value());
}

TEST_CASE("litevector refuses values this version does not know", "[io][litevector]")
{
    const std::string anchor = "0 0 0 0 0 0 0\n0 0 0 0 0 0 0\n";
    // header: group, fill rule, fill, stroke, width, cap, join, opacity, path count; then the path line
    auto file = [&](const std::string& header, const std::string& pathLine = "0 2")
    { return "LITEVECTOR1\n10 10\n1\n" + header + "\n" + pathLine + "\n" + anchor; };
    REQUIRE(parsed(file("0 0 1 0 0 0 255 1 0 0 0 255 2 0 0 1 1")).has_value());
    REQUIRE(parsed(file("0 1 1 0 0 0 255 1 0 0 0 255 2 0 0 1 1")).has_value());       // even-odd
    REQUIRE_FALSE(parsed(file("0 0 1 0 0 0 255 1 0 0 0 255 2 0 0 1 1", "2 2")).has_value()); // closed flag 2
    REQUIRE_FALSE(parsed(file("0 2 1 0 0 0 255 1 0 0 0 255 2 0 0 1 1")).has_value());  // fill rule 2
    REQUIRE_FALSE(parsed(file("0 0 2 0 0 0 255 1 0 0 0 255 2 0 0 1 1")).has_value());  // fill flag 2
    REQUIRE_FALSE(parsed(file("0 0 1 0 0 0 255 1 0 0 0 255 2 3 0 1 1")).has_value());  // cap 3
    REQUIRE_FALSE(parsed(file("0 0 1 0 0 0 255 1 0 0 0 255 2 0 3 1 1")).has_value());  // join 3
    REQUIRE_FALSE(parsed(file("0 0 1 0 0 0 255 1 0 0 0 255 -2 0 0 1 1")).has_value()); // negative width
    REQUIRE_FALSE(parsed(file("-1 0 1 0 0 0 255 1 0 0 0 255 2 0 0 1 1")).has_value()); // negative group
    REQUIRE_FALSE(parsed(file("0 0 1 0 0 0 255 1 0 0 0 255 nan 0 0 1 1")).has_value());
}

TEST_CASE("litevector clamps colors and opacity instead of refusing", "[io][litevector]")
{
    const auto l = parsed("LITEVECTOR1\n10 10\n1\n0 0 1 999 -5 300 255 0 0 0 0 255 2 0 0 7 1\n0 0\n");
    REQUIRE(l.has_value());
    REQUIRE(must(l).shapes[0].style.fill == Rgba8{255, 0, 255, 255});
    REQUIRE(must(l).shapes[0].style.opacity == 1.0f);
}

TEST_CASE("litevector refuses every truncated file", "[io][litevector]")
{
    const std::string text = written(richDrawing());
    for (std::size_t n = 0; n < text.size(); ++n)
        REQUIRE_FALSE(parsed(text.substr(0, n)).has_value());
}

TEST_CASE("litevector refuses a file whose counts do not match its content", "[io][litevector]")
{
    const std::string two = written(richDrawing());
    REQUIRE_FALSE(parsed(two + "0 0 0 0 0 0 0\n").has_value()); // data past the last anchor
    std::string fewer = two;
    fewer.replace(fewer.find("\n3\n") + 1, 1, "2"); // says two shapes, holds three
    REQUIRE_FALSE(parsed(fewer).has_value());
    std::string more = two;
    more.replace(more.find("\n3\n") + 1, 1, "4"); // says four, holds three
    REQUIRE_FALSE(parsed(more).has_value());
}

TEST_CASE("litevector does not trust huge counts", "[io][litevector]")
{
    REQUIRE_FALSE(parsed("LITEVECTOR1\n10 10\n99999999999\n").has_value());
    REQUIRE_FALSE(parsed("LITEVECTOR1\n10 10\n4000000000\n0 0 1 0 0 0 255 1 0 0 0 255 2 0 0 1 4000000000\n").has_value());
}

TEST_CASE("litevector save then load, and a failed save leaves the old file alone", "[io][litevector][file]")
{
    const std::string path = (std::filesystem::temp_directory_path() / "vector_test_roundtrip.litevector").string();
    const Drawing a = richDrawing();
    REQUIRE(litevector::save(a, path));
    REQUIRE_FALSE(std::filesystem::exists(path + ".tmp")); // no temporary left behind
    Drawing b;
    REQUIRE(litevector::load(b, path));
    REQUIRE(sameShapes(b.shapes(), a.shapes()));

    const std::string nowhere = (std::filesystem::temp_directory_path() / "vector_no_such_dir_q" / "x.litevector").string();
    REQUIRE_FALSE(litevector::save(a, nowhere));
    REQUIRE_FALSE(litevector::load(b, nowhere));
    REQUIRE(b.shapes().size() == 3); // a failed load changes nothing
    std::filesystem::remove(path);
}

TEST_CASE("litevector load of a damaged file changes nothing", "[io][litevector][file]")
{
    const std::string path = (std::filesystem::temp_directory_path() / "vector_test_damaged.litevector").string();
    {
        std::ofstream out(path);
        out << "LITEVECTOR1\n10 10\n2\n";
    }
    Drawing d = richDrawing();
    REQUIRE_FALSE(litevector::load(d, path));
    REQUIRE(d.shapes().size() == 3);
    REQUIRE(d.width() == 640);
    std::filesystem::remove(path);
}

TEST_CASE("litevector keeps coordinates a float cannot hold", "[io][litevector]")
{
    // At 8000 units a float steps by about 0.0005, so this would not survive one.
    const double x = 8000.000123456789;
    Drawing d;
    d.setDocument({testRect(x, 1.0 / 3.0, x + 1e-7, 2)}, 640, 480);
    const auto loaded = must(parsed(written(d)));
    REQUIRE(loaded.shapes[0].subpaths.front() == d.shapes()[0].subpaths.front()); // exact, not near
}

TEST_CASE("litevector rewrites a float-era file byte for byte", "[io][litevector]")
{
    // Numbers as the float build wrote them must not grow extra digits.
    const std::string old = "LITEVECTOR1\n"
                            "640 480\n"
                            "1\n"
                            "0 0 0 0 0 0 255 1 20 20 20 255 12.5 0 0 0.35 1\n"
                            "0 2\n"
                            "0.1 -7 0 0 0 0 0\n"
                            "1e+06 3.3333333 0 0 0 0 0\n";
    std::istringstream in(old);
    Drawing d;
    REQUIRE(litevector::read(in, d));
    REQUIRE(written(d) == old);
}
