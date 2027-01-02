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
    line.style.miterLimit = 7.5f;
    line.style.dash = 6.0f;
    line.style.gap = 2.5f;
    line.style.dash2 = 1.0f;
    line.style.gap3 = 3.5f;
    line.style.dash3 = 0.5f;
    line.style.dashOffset = 4.25f;
    line.style.align = StrokeAlign::Outside;
    line.style.fitDashes = true;
    Shape pen;
    pen.subpaths.emplace_back();
    pen.subpaths.front().anchors.push_back(Anchor{{0, 0}, {-3, 1}, {3, -1}, true});
    pen.subpaths.front().anchors.push_back(Anchor{{9, 9}, {}, {2, 2}, false});
    pen.subpaths.front().anchors.push_back(Anchor{{-5, 8}, {1, 1}, {}, false});
    d.setDocument({ell, line, pen}, 640, 480);
    d.group({d.shapes()[1].id, d.shapes()[2].id}); // the line and the pen are one group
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

// A file with one 10 by 10 artboard (no name) and one layer (no name) that says it
// holds `children` nodes, followed by `nodes`.
std::string fileWith(const std::string& nodes, int children = 1)
{
    return "LITEVECTOR1\n1\n0 0 10 10 0 \n1\nL 1 0 0  " + std::to_string(children) + "\n" + nodes;
}
// A shape node (no name) with this header (fill rule, fill, stroke, width, cap, join,
// miter limit, align, fit, dash offset, three dash and gap pairs, opacity, path count), then this path line and these anchors.
std::string shapeNode(const std::string& header, const std::string& pathLine = "0 2")
{
    return "S 1 0 0  " + header + " 0\n" + pathLine + "\n0 0 0 0 0 0 0\n0 0 0 0 0 0 0\n";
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
            "1\n"
            "0 0 640 480 10 Artboard 1\n"
            "1\n"
            "L 1 0 7 Layer 1 1\n"
            "S 1 0 0  0 1 1 2 3 255 0 0 0 0 255 1.5 1 2 4 0 0 0 0 0 0 0 0 0 0.5 1 0\n"
            "1 4\n"
            "0 0 0 0 0 0 0\n"
            "10 0 0 0 0 0 0\n"
            "10 5 0 0 0 0 0\n"
            "0 5 0 0 0 0 0\n");
}

TEST_CASE("litevector writes a group as a node with its children", "[io][litevector][group]")
{
    Drawing d;
    const auto ids = d.addShapes({testRect(0, 0, 1, 1), testRect(1, 1, 2, 2), testRect(2, 2, 3, 3)});
    d.group({ids[0], ids[1]});
    const std::string text = written(d);
    // the layer holds the group and the shape; the group holds two shapes
    REQUIRE(text.find("L 1 0 7 Layer 1 2\nG 1 0 0  2\nS ") != std::string::npos);
}

TEST_CASE("litevector round trips every field exactly", "[io][litevector]")
{
    const Drawing a = richDrawing();
    REQUIRE(treeProblem(a) == "");
    const auto loaded = parsed(written(a));
    REQUIRE(loaded.has_value());
    REQUIRE(must(loaded).width() == 640);
    REQUIRE(must(loaded).height() == 480);
    REQUIRE(sameShapes(must(loaded).shapes(), a.shapes()));
    Drawing b;
    REQUIRE(b.shapes().empty());
    std::istringstream in(written(a));
    REQUIRE(litevector::read(in, b));
    REQUIRE(treeProblem(b) == "");
    REQUIRE(written(b) == written(a)); // the same bytes again
    REQUIRE(inGroup(b, b.shapes()[1].id)); // and the group is still a group
    REQUIRE_FALSE(inGroup(b, b.shapes()[0].id));
}

TEST_CASE("litevector keeps names, visibility and locking of layers and groups", "[io][litevector][group]")
{
    std::vector<Subtree> layers;
    Subtree layer{0, NodeInfo{"Background art", false, true}, Layer{}, {}};
    Subtree grp{0, NodeInfo{"two  words\xC3\xA9", true, false}, Group{}, {}};
    grp.children.push_back(Subtree{0, NodeInfo{"a shape", true, true}, testRect(0, 0, 1, 1), {}});
    layer.children.push_back(grp);
    layers.push_back(layer);
    layers.push_back(Subtree{0, NodeInfo{""}, Layer{}, {}}); // an empty layer
    Drawing d;
    d.setDocument(layers, {Artboard{"Page A", 5, -7, 300, 200}});
    const auto loaded = must(parsed(written(d)));
    REQUIRE(loaded.layers.size() == 2);
    REQUIRE(loaded.layers[0].info == NodeInfo{"Background art", false, true});
    REQUIRE(loaded.layers[0].children[0].info.name == "two  words\xC3\xA9");
    REQUIRE(loaded.layers[0].children[0].children[0].info == NodeInfo{"a shape", true, true});
    REQUIRE(loaded.layers[1].children.empty());
    REQUIRE(loaded.artboards == std::vector<Artboard>{Artboard{"Page A", 5, -7, 300, 200}});
}

TEST_CASE("litevector round trips an empty drawing", "[io][litevector]")
{
    Drawing a;
    a.reset(33, 77);
    const auto loaded = parsed(written(a));
    REQUIRE(loaded.has_value());
    REQUIRE(must(loaded).shapes().empty());
    REQUIRE(must(loaded).width() == 33);
    REQUIRE(must(loaded).layers.size() == 1);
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
    // Names are raw bytes, so keep their spaces; every other space becomes a newline.
    for (const auto& [from, to] : {std::pair<std::string, std::string>{"Layer 1", "Layer_1"}, {"Artboard 1", "Artboard_1"}})
        text.replace(text.find(from), from.size(), to);
    std::replace(text.begin(), text.end(), ' ', '\n');
    REQUIRE(parsed(text).has_value());
}

TEST_CASE("litevector refuses what is not a version it knows", "[io][litevector]")
{
    const std::string body = "\n1\n0 0 10 10 0 \n1\nL 1 0 0  0\n";
    for (const char* magic : {"LITEVECTOR0", "LITEVECTOR2", "LITEVECTOR01", "LITEVECTOR", "LITEVECTOR-1", "LITEVECTOR1x",
                              "LITEPAINT3", "litevector1", ""})
        REQUIRE_FALSE(parsed(std::string(magic) + body).has_value());
    REQUIRE(parsed("LITEVECTOR1" + body).has_value());
}

TEST_CASE("litevector refuses page sizes out of range", "[io][litevector]")
{
    for (const char* size : {"0 10", "10 0", "16385 10", "10 16385", "-5 10", "1.5 10", "x 10"})
        REQUIRE_FALSE(parsed(std::string("LITEVECTOR1\n1\n0 0 ") + size + " 0 \n1\nL 1 0 0  0\n").has_value());
    REQUIRE(parsed("LITEVECTOR1\n1\n0 0 8192 1 0 \n1\nL 1 0 0  0\n").has_value());
}

TEST_CASE("litevector refuses values this version does not know", "[io][litevector]")
{
    // header: fill rule, fill, stroke, width, cap, join, miter limit, dash, gap, opacity, path count; then the path line
    auto file = [&](const std::string& header, const std::string& pathLine = "0 2")
    { return fileWith(shapeNode(header, pathLine)); };
    REQUIRE(parsed(file("0 1 0 0 0 255 1 0 0 0 255 2 0 0 4 0 0 0 0 0 0 0 0 0 1 1")).has_value());
    REQUIRE(parsed(file("1 1 0 0 0 255 1 0 0 0 255 2 0 0 4 0 0 0 0 0 0 0 0 0 1 1")).has_value());                  // even-odd
    REQUIRE_FALSE(parsed(file("0 1 0 0 0 255 1 0 0 0 255 2 0 0 4 0 0 0 0 0 0 0 0 0 1 1", "2 2")).has_value());     // closed flag 2
    REQUIRE_FALSE(parsed(file("2 1 0 0 0 255 1 0 0 0 255 2 0 0 4 0 0 0 0 0 0 0 0 0 1 1")).has_value());            // fill rule 2
    REQUIRE_FALSE(parsed(file("0 2 0 0 0 255 1 0 0 0 255 2 0 0 4 0 0 0 0 0 0 0 0 0 1 1")).has_value());            // fill flag 2
    REQUIRE_FALSE(parsed(file("0 1 0 0 0 255 1 0 0 0 255 2 3 0 4 0 0 0 0 0 0 0 0 0 1 1")).has_value());            // cap 3
    REQUIRE_FALSE(parsed(file("0 1 0 0 0 255 1 0 0 0 255 2 0 3 4 0 0 0 0 0 0 0 0 0 1 1")).has_value());            // join 3
    REQUIRE_FALSE(parsed(file("0 1 0 0 0 255 1 0 0 0 255 -2 0 0 4 0 0 0 0 0 0 0 0 0 1 1")).has_value());           // negative width
    REQUIRE_FALSE(parsed(file("0 1 0 0 0 255 1 0 0 0 255 nan 0 0 4 0 0 0 0 0 0 0 0 0 1 1")).has_value());
    REQUIRE_FALSE(parsed(file("0 1 0 0 0 255 1 0 0 0 255 2 0 0 0.5 0 0 0 0 0 0 0 0 0 1 1")).has_value());        // miter limit below 1
    REQUIRE_FALSE(parsed(file("0 1 0 0 0 255 1 0 0 0 255 2 0 0 4 0 0 0 -1 0 0 0 0 0 1 1")).has_value());          // negative dash
    REQUIRE_FALSE(parsed(file("0 1 0 0 0 255 1 0 0 0 255 2 0 0 4 0 0 0 0 -1 0 0 0 0 1 1")).has_value());          // negative gap
}

TEST_CASE("litevector refuses bad stroke settings", "[io][litevector][stroke]")
{
    // align, fit, offset, three pairs
    const auto file = [](const std::string& stroke)
    { return fileWith(shapeNode("0 1 0 0 0 255 1 0 0 0 255 2 0 0 4 " + stroke + " 1 1")); };
    REQUIRE(parsed(file("2 1 3 1 2 3 4 5 6")).has_value());
    REQUIRE_FALSE(parsed(file("3 0 0 0 0 0 0 0 0")).has_value());  // align 3
    REQUIRE_FALSE(parsed(file("0 2 0 0 0 0 0 0 0")).has_value());  // fit 2
    REQUIRE_FALSE(parsed(file("0 0 -1 0 0 0 0 0 0")).has_value()); // negative offset
    REQUIRE_FALSE(parsed(file("0 0 0 0 0 0 -1 0 0")).has_value()); // negative gap2
    REQUIRE_FALSE(parsed(file("0 0 0 0 0 0 0 -1 0")).has_value()); // negative dash3
}

TEST_CASE("litevector refuses a tree that breaks the rules", "[io][litevector][group]")
{
    const std::string shape = shapeNode("0 1 0 0 0 255 1 0 0 0 255 2 0 0 4 0 0 0 0 0 0 0 0 0 1 1");
    REQUIRE(parsed(fileWith(shape)).has_value());
    REQUIRE(parsed(fileWith("G 1 0 0  1\n" + shape)).has_value());
    REQUIRE_FALSE(parsed(fileWith("G 1 0 0  0\n")).has_value());            // an empty group
    REQUIRE(parsed(fileWith("L 1 0 0  0\n")).has_value());                  // a sublayer
    REQUIRE_FALSE(parsed(fileWith("G 1 0 0  1\nL 1 0 0  0\n")).has_value()); // a layer in a group
    REQUIRE_FALSE(parsed(fileWith("Y 1 0 0  300 0 0 1 0 0 0\n")).has_value()); // a color out of range
    REQUIRE_FALSE(parsed(fileWith("Y 1 0 0  0 0 0 2 0 0 0\n")).has_value());   // print must be 0 or 1
    REQUIRE_FALSE(parsed(fileWith("Q 1 0 0  0\n")).has_value());            // a kind that does not exist
    REQUIRE_FALSE(parsed(fileWith("G 2 0 0  1\n" + shape)).has_value());    // visible must be 0 or 1
    REQUIRE_FALSE(parsed(fileWith("G 1 0 300  1\n" + shape)).has_value());  // a name over the limit
    REQUIRE_FALSE(parsed(fileWith("G 1 0 2 a\x01  1\n" + shape)).has_value()); // a control character in a name
    REQUIRE_FALSE(parsed("LITEVECTOR1\n1\n0 0 10 10 0 \n0\n").has_value());  // no layer
    REQUIRE_FALSE(parsed("LITEVECTOR1\n0\n1\nL 1 0 0  0\n").has_value());    // no artboard
    // a shape cannot hold anything: the next node is not read as its child
    REQUIRE_FALSE(parsed(fileWith(shape + shape, 1)).has_value());
}

TEST_CASE("litevector refuses a tree nested deeper than kMaxDepth", "[io][litevector][group]")
{
    auto nested = [](int groups)
    {
        std::string nodes;
        for (int i = 0; i < groups; ++i)
            nodes += "G 1 0 0  1\n";
        return fileWith(nodes + shapeNode("0 1 0 0 0 255 1 0 0 0 255 2 0 0 4 0 0 0 0 0 0 0 0 0 1 1"));
    };
    // layer 1, groups 2..n+1, the shape n+2
    REQUIRE(parsed(nested(kMaxDepth - 2)).has_value());
    REQUIRE_FALSE(parsed(nested(kMaxDepth - 1)).has_value());
    REQUIRE_FALSE(parsed(nested(100000)).has_value()); // and no stack overflow reading it
}

TEST_CASE("litevector clamps colors and opacity instead of refusing", "[io][litevector]")
{
    const auto l = parsed(fileWith("S 1 0 0  0 1 999 -5 300 255 0 0 0 0 255 2 0 0 4 0 0 0 0 0 0 0 0 0 7 1 0\n0 0\n"));
    REQUIRE(l.has_value());
    REQUIRE(must(l).shapes()[0].style.fill == Rgba8{255, 0, 255, 255});
    REQUIRE(must(l).shapes()[0].style.opacity == 1.0f);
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
    const std::string layerLine = "L 1 0 7 Layer 1 ";
    const std::size_t count = two.find(layerLine) + layerLine.size(); // the layer holds two nodes
    std::string fewer = two;
    fewer[count] = '1';
    REQUIRE_FALSE(parsed(fewer).has_value()); // says one, holds two
    std::string more = two;
    more[count] = '3';
    REQUIRE_FALSE(parsed(more).has_value()); // says three, holds two
}

TEST_CASE("litevector does not trust huge counts", "[io][litevector]")
{
    REQUIRE_FALSE(parsed("LITEVECTOR1\n1\n0 0 10 10 0 \n99999999999\n").has_value());
    REQUIRE_FALSE(parsed("LITEVECTOR1\n99999999999\n").has_value());
    REQUIRE_FALSE(parsed(fileWith("G 1 0 0  4000000000\n")).has_value());
    REQUIRE_FALSE(parsed(fileWith("S 1 0 0  0 1 0 0 0 255 1 0 0 0 255 2 0 0 4 0 0 0 0 0 0 0 0 0 1 1 0\n0 4000000000\n")).has_value());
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
        out << "LITEVECTOR1\n1\n0 0 10 10 0 \n2\n";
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
    REQUIRE(loaded.shapes()[0].subpaths.front() == d.shapes()[0].subpaths.front()); // exact, not near
}

TEST_CASE("litevector rewrites a file byte for byte", "[io][litevector]")
{
    // Numbers as they were written must not grow extra digits.
    const std::string old = "LITEVECTOR1\n"
                            "1\n"
                            "0 0 640 480 10 Artboard 1\n"
                            "1\n"
                            "L 1 0 7 Layer 1 1\n"
                            "S 1 0 0  0 0 0 0 0 255 1 20 20 20 255 12.5 0 0 7.5 1 1 4.25 6 2.5 1 0 0.5 3.5 0.35 1 0\n"
                            "0 2\n"
                            "0.1 -7 0 0 0 0 0\n"
                            "1e+06 3.3333333 0 0 0 0 0\n";
    std::istringstream in(old);
    Drawing d;
    REQUIRE(litevector::read(in, d));
    REQUIRE(written(d) == old);
}
