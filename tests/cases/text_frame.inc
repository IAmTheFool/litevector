// Text in a shape and along a path. BoxFont (text_tool.inc): at size 20 a
// character is 10 wide and a line 20 tall, the baseline 16 down.

namespace
{
Path polyline(std::initializer_list<Point> points, bool closed)
{
    Path path;
    for (const Point p : points)
        path.anchors.push_back(Anchor{p, {}, {}, false});
    path.closed = closed;
    return path;
}

struct FrameRig : TextRig
{
    FrameRig() { textcmd::useFonts(state, fonts); }
    NodeId add(Path path)
    {
        Shape s;
        s.subpaths.push_back(std::move(path));
        return state.drawing.addShape(s);
    }
    void drag(Point a, Point b)
    {
        ToolContext ctx = state.toolContext();
        state.currentTool().pointerDown(ctx, a, PointerInfo{});
        state.currentTool().pointerMove(ctx, b, PointerInfo{});
        state.currentTool().pointerUp(ctx, b, PointerInfo{});
    }
};

Bounds drawnInk(const Shape& s)
{
    const DrawnPaths drawn = drawnPaths(s);
    return pathsBounds(drawn.get()).value_or(Bounds{});
}

std::vector<std::string> linesOf(const std::string& text, const std::vector<Path>& frame)
{
    const BoxFont fonts;
    std::vector<std::string> out;
    for (const FlowLine& l : flowArea(fonts, text, FontSpec{"", 20, 400, false}, frame, ShapeFillRule::NonZero).lines)
        out.push_back(text.substr(l.start, l.end - l.start));
    return out;
}
} // namespace

TEST_CASE("Flow: lines break between words, and long words between letters", "[text]")
{
    const std::vector<Path> box{polyline({{0, 0}, {60, 0}, {60, 100}, {0, 100}}, true)};
    REQUIRE(linesOf("aa bb cc", box) == std::vector<std::string>{"aa bb ", "cc"});
    REQUIRE(linesOf("abcdefgh x", box) == std::vector<std::string>{"abcdef", "gh x"});
    REQUIRE(linesOf("a\n\nb\n", box) == std::vector<std::string>{"a", "", "b", ""});
    REQUIRE(linesOf("", box) == std::vector<std::string>{""});
}

TEST_CASE("Flow: a triangle gives each line the room it has", "[text]")
{
    const std::vector<Path> triangle{polyline({{100, 0}, {200, 100}, {0, 100}}, true)};
    const BoxFont fonts;
    const AreaFlow flow = flowArea(fonts, "aaaa bbbbbbbb cc", FontSpec{"", 20, 400, false}, triangle, ShapeFillRule::NonZero);
    REQUIRE_FALSE(flow.overflow);
    REQUIRE(flow.lines.size() >= 2);
    REQUIRE(flow.lines[0].top > 0); // no room at the point
    REQUIRE(flow.lines[1].x < flow.lines[0].x); // wider lower down
}

TEST_CASE("Area text: a drag makes a box, and the letters follow its shape", "[text]")
{
    FrameRig r;
    r.drag({0, 0}, {100, 100});
    REQUIRE(r.state.drawing.shapes().empty());
    r.type("aaaa bbbb");
    Shape s = r.only();
    REQUIRE(isFrameText(s));
    REQUIRE(textIn(s).flow == TextFlow::Area);
    REQUIRE(inkOf(s).x1 == 100); // the frame is the shape
    REQUIRE(drawnInk(s).y1 == 16); // one line
    r.state.finishTool();

    s.subpaths[0] = polyline({{0, 0}, {50, 0}, {50, 100}, {0, 100}}, true); // narrower
    r.state.drawing.replaceShapes({s});
    REQUIRE(drawnInk(r.only()).y1 == 36); // two lines now
    REQUIRE(r.state.undo());
    REQUIRE(drawnInk(r.only()).y1 == 16);
}

TEST_CASE("Area text: a clicked closed path is filled, as one undo step", "[text]")
{
    FrameRig r;
    const NodeId id = r.add(polyline({{0, 0}, {100, 0}, {100, 50}, {0, 50}}, true));
    const Shape plain = r.only();
    r.click({50, 0});
    REQUIRE(r.only() == plain); // untouched until something is typed
    r.type("hi");
    REQUIRE(r.only().id == id);
    REQUIRE(isFrameText(r.only()));
    REQUIRE(r.state.drawing.shapes()[0].subpaths == plain.subpaths);
    textcmd::key(r.state, TextKey::SelectAll, false, false);
    textcmd::key(r.state, TextKey::Delete, false, false);
    REQUIRE(r.only() == plain); // emptied: the path is back as it was
    r.type("yo");
    REQUIRE(r.state.undo());
    REQUIRE(r.only() == plain);
}

TEST_CASE("Area text: what does not fit is marked, and the caret stays usable", "[text]")
{
    FrameRig r;
    r.drag({0, 0}, {30, 30});
    r.type("aaa bbb");
    REQUIRE(textIn(r.only()).overflow);
    REQUIRE(textIn(r.only()).glyphs.size() == 3);
    textcmd::key(r.state, TextKey::End, false, false);
    textcmd::key(r.state, TextKey::Down, false, false);
    ToolOverlay o;
    r.state.currentTool().overlay(o);
    REQUIRE(o.textCaret);
    REQUIRE(o.textInFrame);
}

TEST_CASE("Path text: letters stand on the path and turn with it", "[text]")
{
    FrameRig r;
    r.add(polyline({{0, 0}, {0, 200}}, false)); // downwards
    r.click({0, 50});
    r.type("ab");
    const Shape& s = r.only();
    REQUIRE(textIn(s).flow == TextFlow::Path);
    REQUIRE(textIn(s).start == 0.25);
    const Bounds ink = drawnInk(s);
    REQUIRE(ink.x0 == Catch::Approx(0)); // on the line, standing to its right
    REQUIRE(ink.x1 == Catch::Approx(10));
    REQUIRE(ink.y0 == Catch::Approx(50));
    REQUIRE(ink.y1 == Catch::Approx(70));
    REQUIRE_FALSE(textIn(s).overflow);

    Shape shorter = s;
    shorter.subpaths[0] = polyline({{0, 0}, {0, 16}}, false);
    r.state.drawing.replaceShapes({shorter});
    REQUIRE(textIn(r.only()).overflow);
    REQUIRE(textIn(r.only()).glyphs.size() == 1);
}

TEST_CASE("Frame text: rotating turns the letters, the file keeps everything", "[text][file]")
{
    FrameRig r;
    r.drag({0, 0}, {100, 100});
    r.type("abc");
    r.state.finishTool();
    Shape turnedShape = r.only();
    transformShape(turnedShape, Affine{0, 1, -1, 0, 0, 0}); // a quarter turn
    r.state.drawing.replaceShapes({turnedShape});
    const Bounds ink = drawnInk(r.only());
    REQUIRE(ink.y1 - ink.y0 == Catch::Approx(30)); // the line now runs downwards

    std::stringstream file;
    litevector::write(file, r.state.drawing);
    const auto loaded = litevector::parse(file);
    if (!loaded)
    {
        FAIL("the file did not open");
        return;
    }
    Drawing back; // no fonts at all
    back.setDocument(loaded->layers, loaded->artboards);
    REQUIRE(back.shapes().size() == 1);
    REQUIRE(back.shapes()[0].text == r.only().text);
    REQUIRE(back.shapes()[0].subpaths == r.only().subpaths);
}
