// Copy and paste with other programs (state/system_clipboard.hpp). The system
// clipboard is a string here.

TEST_CASE("System clipboard: copy gives SVG, and pasting it back uses the shapes themselves", "[state]")
{
    AppState s;
    std::string system;
    s.writeSystemClipboard = [&](const std::string& text) { system = text; };
    s.readSystemClipboard = [&] { return system; };
    Shape square;
    square.subpaths.push_back(Path{});
    for (const Point p : {Point{100, 100}, Point{200, 100}, Point{200, 200}})
        square.subpaths[0].anchors.push_back(Anchor{p, {}, {}, false});
    s.selection.set({s.drawing.addShape(square)});

    editcmd::copy(s);
    REQUIRE(system.find("<svg") != std::string::npos);
    REQUIRE(svgimport::parse(system).has_value());
    editcmd::pasteInPlace(s);
    REQUIRE(s.drawing.shapes().size() == 2);
    REQUIRE(s.drawing.shapes()[1].subpaths == s.drawing.shapes()[0].subpaths);

    system = R"(<svg xmlns="http://www.w3.org/2000/svg" width="50" height="50"><rect width="10" height="10"/><circle cx="30" cy="30" r="5"/></svg>)";
    editcmd::paste(s);
    REQUIRE(s.drawing.shapes().size() == 4);
    REQUIRE(s.selection.count() == 2);

    system = "just some words";
    editcmd::paste(s);
    REQUIRE(s.drawing.shapes().size() == 5); // the app's own shapes
}

TEST_CASE("System clipboard: Copy as Image draws only the selection, at twice its size", "[state]")
{
    AppState s;
    raster::Image got;
    s.writeSystemImage = [&](const raster::Image& image) { got = image; return true; };
    Shape square;
    square.style.stroke.reset();
    square.subpaths.push_back(Path{});
    for (const Point p : {Point{100, 100}, Point{150, 100}, Point{150, 130}, Point{100, 130}})
        square.subpaths[0].anchors.push_back(Anchor{p, {}, {}, false});
    square.subpaths[0].closed = true;
    REQUIRE_FALSE(sysclip::copyAsImage(s)); // nothing selected
    s.selection.set({s.drawing.addShape(square)});
    REQUIRE(sysclip::copyAsImage(s));
    REQUIRE(got.width == 100);
    REQUIRE(got.height == 60);
}
