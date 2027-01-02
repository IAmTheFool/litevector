// SVG import (io/svg_import): parsing, mapping to the document model, and what
// is reported as skipped.

namespace
{
// A whole document that must import. (It throws rather than REQUIREs: the
// optional-access check of clang-tidy can follow a throw.)
svgimport::Imported parsedSvg(const std::string& text)
{
    auto r = svgimport::parse(text);
    if (!r)
        throw std::runtime_error("not imported: " + text);
    return std::move(*r);
}

svgimport::Imported imported(const std::string& body, const std::string& attrs = "width=\"200\" height=\"100\"")
{
    return parsedSvg("<svg xmlns=\"http://www.w3.org/2000/svg\" " + attrs + ">" + body + "</svg>");
}

// A fill or stroke that must be there.
Paint paintOf(const std::optional<Paint>& paint)
{
    REQUIRE(paint.has_value());
    return paint.value_or(Paint{});
}

std::vector<Shape> svgShapes(const std::string& body) { return imported(body).document.shapes(); }

Shape onlyShape(const std::string& body)
{
    const auto shapes = svgShapes(body);
    REQUIRE(shapes.size() == 1);
    return shapes.front();
}

Bounds boxOf(const Shape& s)
{
    const auto box = pathsBounds(s.subpaths);
    REQUIRE(box.has_value());
    return box.value_or(Bounds{});
}

void requireBox(const Shape& s, double x0, double y0, double x1, double y1)
{
    const Bounds b = boxOf(s);
    REQUIRE(b.x0 == Catch::Approx(x0).margin(0.02));
    REQUIRE(b.y0 == Catch::Approx(y0).margin(0.02));
    REQUIRE(b.x1 == Catch::Approx(x1).margin(0.02));
    REQUIRE(b.y1 == Catch::Approx(y1).margin(0.02));
}

// The imported document is valid and survives the .litevector format unchanged.
void requireSavable(const svgimport::Imported& in)
{
    Drawing d;
    auto copy = in.document;
    d.setDocument(std::move(copy.layers), std::move(copy.artboards));
    REQUIRE_FALSE(validateDocument(d.document()).has_value());
    std::stringstream file;
    litevector::write(file, d);
    Drawing back;
    REQUIRE(litevector::read(file, back));
    REQUIRE(back.document() == d.document());
}
} // namespace

TEST_CASE("SVG import: what is not an SVG document is refused", "[svg][import]")
{
    for (const char* text : {"", "hello", "<html></html>", "<svg><rect></svg>", "<svg><g></g>", "<svg/><svg/>",
                             "<svg width=1/>", "<svg><!-- never closed </svg>"})
    {
        INFO(text);
        REQUIRE_FALSE(svgimport::parse(text).has_value());
    }
    std::string deep = "<svg>";
    for (int i = 0; i < 1000; ++i)
        deep += "<g>";
    REQUIRE_FALSE(svgimport::parse(deep).has_value());
}

TEST_CASE("SVG import: prolog, DOCTYPE entities and references", "[svg][import]")
{
    const auto r = parsedSvg("\xEF\xBB\xBF<?xml version=\"1.0\"?><!-- c -->\n"
                              "<!DOCTYPE svg PUBLIC \"a\" \"b\" [ <!ENTITY ink \"#ff0000\"> ]>\n"
                              "<svg:svg width=\"10\" height=\"10\">"
                              "<svg:rect id=\"a&#66;\" width=\"5\" height=\"5\" fill=\"&ink;\"/></svg:svg>");
    const auto shapes = r.document.shapes();
    REQUIRE(shapes.size() == 1);
    REQUIRE(paintOf(shapes[0].style.fill) == Rgba8{255, 0, 0, 255});
    REQUIRE(r.document.layers[0].children[0].info.name == "aB");
}

TEST_CASE("SVG import: path commands, absolute and relative", "[svg][import]")
{
    const Shape s = onlyShape("<path d='M10 10h20v20H10z m40,0 l10 0 0 10'/>");
    REQUIRE(s.subpaths.size() == 2);
    REQUIRE(s.subpaths[0].closed);
    REQUIRE(s.subpaths[0].anchors.size() == 4);
    REQUIRE_FALSE(s.subpaths[1].closed);
    REQUIRE(s.subpaths[1].anchors.front().pos == Point{50, 10}); // relative to where the closed one began
    REQUIRE(s.subpaths[1].anchors.back().pos == Point{60, 20});
}

TEST_CASE("SVG import: curves, their shorthands and quadratics", "[svg][import]")
{
    const Shape c = onlyShape("<path d='M0 0C0 10 10 10 10 0S20-10 20 0'/>");
    const Path& p = c.subpaths[0];
    REQUIRE(p.anchors.size() == 3);
    REQUIRE(p.anchors[1].smooth);
    REQUIRE(p.segment(1).p1 == Point{10, -10}); // the reflection of 10,10

    const Shape q = onlyShape("<path d='M0 0Q15 30 30 0T60 0'/>");
    REQUIRE(q.subpaths[0].segment(0).p1.x == Catch::Approx(10));
    REQUIRE(q.subpaths[0].segment(0).p1.y == Catch::Approx(20));
    REQUIRE(q.subpaths[0].segment(1).p1.y == Catch::Approx(-20));
}

TEST_CASE("SVG import: arcs become cubics on the ellipse", "[svg][import]")
{
    const Shape s = onlyShape("<path d='M10 50A40 40 0 0150 10'/>"); // flags written together
    const Path& p = s.subpaths[0];
    REQUIRE(p.anchors.back().pos == Point{50, 10});
    for (double t : {0.25, 0.5, 0.75})
        REQUIRE(distance(bezier::piece(p.segment(0), 0, t).p3, {50, 50}) == Catch::Approx(40).epsilon(0.001));
    // radii too small for the chord are grown to reach it
    requireBox(onlyShape("<path d='M0 0A1 1 0 0 1 20 0'/>"), 0, -10, 20, 0);
}

TEST_CASE("SVG import: damaged path data keeps what came before", "[svg][import]")
{
    const auto r = imported("<path d='M0 0L10 0L10'/><path d='L5 5'/>");
    REQUIRE(r.document.shapes().size() == 1);
    REQUIRE(r.report.count("damaged path data") == 2);
}

TEST_CASE("SVG import: the basic shapes", "[svg][import]")
{
    const auto s = svgShapes("<rect x='10' y='20' width='30' height='40'/>"
                             "<rect width='40' height='20' rx='50'/>"
                             "<circle cx='50' cy='50' r='10'/><ellipse cx='50' cy='50' rx='20' ry='5'/>"
                             "<line x1='1' y1='2' x2='3' y2='4'/><polyline points='0,0 10,0 10,10'/>"
                             "<polygon points='0 0 10 0 10 10'/><rect width='0' height='5'/>");
    REQUIRE(s.size() == 7);
    requireBox(s[0], 10, 20, 40, 60);
    requireBox(s[1], 0, 0, 40, 20);
    requireBox(s[2], 40, 40, 60, 60);
    requireBox(s[3], 30, 45, 70, 55);
    requireBox(s[4], 1, 2, 3, 4);
    REQUIRE_FALSE(s[5].subpaths[0].closed);
    REQUIRE(s[6].subpaths[0].closed);
}

TEST_CASE("SVG import: SVG's default paint, not LiteVector's", "[svg][import]")
{
    const Shape s = onlyShape("<rect width='5' height='5'/>");
    REQUIRE(paintOf(s.style.fill) == Rgba8{0, 0, 0, 255});
    REQUIRE_FALSE(s.style.stroke.has_value());
}

TEST_CASE("SVG import: colors in every spelling", "[svg][import]")
{
    REQUIRE(svgimport::parseColor("#f80") == Rgba8{255, 136, 0, 255});
    REQUIRE(svgimport::parseColor("#FF880080") == Rgba8{255, 136, 0, 128});
    REQUIRE(svgimport::parseColor("rgb(100%, 0%, 50%)") == Rgba8{255, 0, 128, 255});
    REQUIRE(svgimport::parseColor("rgba(1 2 3 / 50%)") == Rgba8{1, 2, 3, 128});
    REQUIRE(svgimport::parseColor("hsl(120, 100%, 25%)") == Rgba8{0, 128, 0, 255});
    REQUIRE(svgimport::parseColor("RebeccaPurple") == Rgba8{102, 51, 153, 255});
    REQUIRE_FALSE(svgimport::parseColor("#12").has_value());
    REQUIRE_FALSE(svgimport::parseColor("blurple").has_value());
    for (std::size_t i = 1; i < svgimport::kNamedColors.size(); ++i)
        REQUIRE(svgimport::kNamedColors[i - 1].name < svgimport::kNamedColors[i].name);
}

TEST_CASE("SVG import: stroke settings and opacity", "[svg][import]")
{
    const Shape s = onlyShape("<path d='M0 0H10' fill='none' stroke='red' stroke-opacity='.5' opacity='0.4' "
                              "stroke-width='3' stroke-linecap='round' stroke-linejoin='bevel' "
                              "stroke-miterlimit='99' stroke-dasharray='6'/>");
    REQUIRE_FALSE(s.style.fill.has_value());
    REQUIRE(paintOf(s.style.stroke) == Rgba8{255, 0, 0, 128});
    REQUIRE(s.style.opacity == Catch::Approx(0.4f));
    REQUIRE(s.style.strokeWidth == 3.0f);
    REQUIRE(s.style.cap == StrokeCap::Round);
    REQUIRE(s.style.join == StrokeJoin::Bevel);
    REQUIRE(s.style.miterLimit == kMaxMiterLimit);
    REQUIRE(s.style.dash == 6.0f);
    REQUIRE(s.style.gap == 6.0f);
}

TEST_CASE("SVG import: dashes LiteVector cannot hold", "[svg][import]")
{
    const auto r = imported("<path d='M0 0H10' stroke='red' stroke-dasharray='4 2 1 2 3 1 5 5' stroke-dashoffset='1'/>"
                            "<path d='M0 0H10' stroke='red' stroke-dasharray='0 5'/>"
                            "<path d='M0 0H10' stroke='red' stroke-dasharray='5 0'/>");
    const auto s = r.document.shapes();
    REQUIRE(s[0].style.dash == 4.0f);
    REQUIRE(r.report.count("dash pattern") == 1);
    REQUIRE(s[0].style.dashOffset == 1.0f);
    REQUIRE(s[1].style.dash == Catch::Approx(0.01f)); // dots stay dots
    REQUIRE(s[2].style.dash == 0.0f);                 // no gaps: solid
}

TEST_CASE("SVG import: dash pairs and a negative offset", "[svg][import][stroke]")
{
    const auto r = imported("<path d='M0 0H10' stroke='red' stroke-dasharray='4 2 1 2' stroke-dashoffset='-1'/>"
                            "<path d='M0 0H10' stroke='red' stroke-dasharray='3 1 3 1 3 1 3 1'/>");
    const auto s = r.document.shapes();
    REQUIRE(s[0].style.dash == 4.0f);
    REQUIRE(s[0].style.gap == 2.0f);
    REQUIRE(s[0].style.dash2 == 1.0f);
    REQUIRE(s[0].style.gap2 == 2.0f);
    REQUIRE(s[0].style.dash3 == 0.0f);
    REQUIRE(s[0].style.dashOffset == 8.0f); // the same place in a pattern of 9
    REQUIRE(s[1].style.dash == 3.0f);
    REQUIRE(s[1].style.dash2 == 0.0f); // one pair, repeated
    REQUIRE(r.report.count("dash pattern") == 0);
}

TEST_CASE("SVG import: the style cascade", "[svg][import]")
{
    const auto s = svgShapes("<style>rect { fill: blue } .a { fill: lime } #z{fill:red!important} "
                             "rect.a.b { fill: gray }</style>"
                             "<g fill='yellow' color='#010203'>"
                             "<rect width='1' height='1'/>"
                             "<rect class='a' width='1' height='1' fill='white'/>"
                             "<rect class='b a' width='1' height='1'/>"
                             "<rect class='a' id='z' width='1' height='1'/>"
                             "<rect id='z2' width='1' height='1' style='fill: currentColor'/>"
                             "<circle r='1'/></g>");
    REQUIRE(s.size() == 6);
    REQUIRE(paintOf(s[0].style.fill) == Rgba8{0, 0, 255, 255});
    REQUIRE(paintOf(s[1].style.fill) == Rgba8{0, 255, 0, 255}); // a rule beats the attribute
    REQUIRE(paintOf(s[2].style.fill) == Rgba8{128, 128, 128, 255});
    REQUIRE(paintOf(s[3].style.fill) == Rgba8{255, 0, 0, 255});
    REQUIRE(paintOf(s[4].style.fill) == Rgba8{1, 2, 3, 255});
    REQUIRE(paintOf(s[5].style.fill) == Rgba8{255, 255, 0, 255}); // inherited
}

TEST_CASE("SVG import: transforms are baked into the points", "[svg][import]")
{
    const Shape s = onlyShape("<g transform='translate(10,20) scale(2)'>"
                              "<rect width='5' height='5' stroke='red' transform='rotate(90)'/></g>");
    requireBox(s, 0, 20, 10, 30);
    REQUIRE(s.style.strokeWidth == Catch::Approx(2.0f));
}

TEST_CASE("SVG import: viewBox, units and page size", "[svg][import]")
{
    const auto r = imported("<rect width='50' height='50'/>", "width='2in' height='1in' viewBox='0 0 100 100'");
    REQUIRE(r.document.width() == 192);
    REQUIRE(r.document.height() == 96);
    requireBox(r.document.shapes()[0], 48, 0, 96, 48); // meet, centered

    REQUIRE(imported("", "viewBox='0 0 40 20'").document.width() == 40);
    REQUIRE(imported("", "width='100%' height='100%' viewBox='0 0 40 20'").document.height() == 20);
    const auto sized = imported("<rect width='70' height='30'/>", "");
    REQUIRE(sized.document.width() == 70);
    REQUIRE(sized.document.height() == 30);

    const auto big = imported("<rect width='20000' height='10000'/>", "width='20000' height='10000'");
    REQUIRE(big.document.width() == kMaxPageSize);
    REQUIRE(big.report.count("page shrunk to fit") == 1);
    requireBox(big.document.shapes()[0], 0, 0, 16384, 8192);
}

TEST_CASE("SVG import: groups keep their nesting, names and effects", "[svg][import]")
{
    const auto r = imported("<g id='outer' opacity='0.5'><g inkscape:label='inner' style='mix-blend-mode:multiply'>"
                            "<rect width='1' height='1'/></g><rect width='1' height='1' display='none'/></g>"
                            "<g></g>");
    REQUIRE(r.document.layers.size() == 1);
    const Subtree& layer = r.document.layers[0];
    REQUIRE(layer.children.size() == 1); // the empty group is gone
    const Subtree& outer = layer.children[0];
    REQUIRE(outer.info.name == "outer");
    REQUIRE(std::get<Group>(outer.content).opacity == 0.5f);
    REQUIRE(outer.children.size() == 2);
    REQUIRE(outer.children[0].info.name == "inner");
    REQUIRE(std::get<Group>(outer.children[0].content).blend == BlendMode::Multiply);
    REQUIRE_FALSE(outer.children[1].info.visible);
    requireSavable(r);
}

TEST_CASE("SVG import: Inkscape layers, and loose art between them", "[svg][import]")
{
    const auto r = imported("<rect width='1' height='1'/>"
                            "<g inkscape:groupmode='layer' inkscape:label='Ink' style='display:none' "
                            "sodipodi:insensitive='true'><rect width='1' height='1'/></g>"
                            "<rect width='1' height='1'/><rect width='1' height='1'/>");
    const auto& layers = r.document.layers;
    REQUIRE(layers.size() == 3);
    REQUIRE(layers[1].info.name == "Ink");
    REQUIRE_FALSE(layers[1].info.visible);
    REQUIRE(layers[1].info.locked);
    REQUIRE(layers[2].children.size() == 2);
    requireSavable(r);
}

TEST_CASE("SVG import: use and symbol", "[svg][import]")
{
    const auto r = imported("<defs><rect id='r' width='4' height='4'/>"
                            "<symbol id='s' viewBox='0 0 2 2'><rect width='2' height='2'/></symbol></defs>"
                            "<use href='#r' x='10' fill='red'/>"
                            "<use xlink:href='#s' x='20' width='10' height='10'/>"
                            "<g id='loop'><use href='#loop'/></g><use href='other.svg#a'/>");
    const auto s = r.document.shapes();
    REQUIRE(s.size() == 2);
    requireBox(s[0], 10, 0, 14, 4);
    REQUIRE(paintOf(s[0].style.fill) == Rgba8{255, 0, 0, 255});
    requireBox(s[1], 20, 0, 30, 10);
    REQUIRE(r.report.count("unresolved <use>") == 2);
}

TEST_CASE("SVG import: a flood of nested use is refused", "[svg][import]")
{
    std::string body = "<defs><g id='a0'/>";
    for (int i = 1; i <= 8; ++i)
    {
        body += "<g id='a" + std::to_string(i) + "'>";
        for (int k = 0; k < 10; ++k)
            body += "<use href='#a" + std::to_string(i - 1) + "'/>";
        body += "</g>";
    }
    REQUIRE_FALSE(svgimport::parse("<svg>" + body + "</defs><use href='#a8'/></svg>").has_value());
}

TEST_CASE("SVG import: nesting past the depth limit is flattened", "[svg][import]")
{
    std::string body;
    for (int i = 0; i < 100; ++i)
        body += "<g>";
    body += "<rect width='1' height='1'/>";
    for (int i = 0; i < 100; ++i)
        body += "</g>";
    const auto r = imported(body);
    REQUIRE(r.document.shapes().size() == 1);
    REQUIRE(r.report.count("too deeply nested group") > 0);
    requireSavable(r);
}

TEST_CASE("SVG import: linear gradients land in document units", "[svg][import]")
{
    const Shape s = onlyShape("<linearGradient id='base'><stop stop-color='red'/>"
                              "<stop offset='100%' style='stop-color:blue;stop-opacity:0'/></linearGradient>"
                              "<linearGradient id='g' href='#base' y2='1'/>"
                              "<rect x='10' y='10' width='20' height='20' fill='url(#g)'/>");
    const Paint fill = paintOf(s.style.fill);
    const Gradient* g = fill.gradient();
    REQUIRE(g);
    REQUIRE(g->stops.size() == 2);
    REQUIRE(g->stops[1].color == Rgba8{0, 0, 255, 0});
    REQUIRE(g->start.x == Catch::Approx(10));
    REQUIRE(g->end.x == Catch::Approx(30));
    REQUIRE(g->end.y == Catch::Approx(30));
}

TEST_CASE("SVG import: radial gradients, and what they lose", "[svg][import]")
{
    const auto r = imported("<radialGradient id='g' fx='10%'><stop stop-color='red'/><stop offset='1'/>"
                            "</radialGradient><rect width='40' height='20' fill='url(#g)'/>");
    const Paint fill = paintOf(r.document.shapes()[0].style.fill);
    const Gradient* g = fill.gradient();
    REQUIRE(g->kind == GradientKind::Radial);
    REQUIRE(g->start.x == Catch::Approx(20));
    REQUIRE(r.report.count("elliptical radial gradient") == 1);
    REQUIRE(r.report.count("off-center radial gradient") == 1);
    requireSavable(r);
}

TEST_CASE("SVG import: absurd scales still give a savable drawing", "[svg][import]")
{
    requireSavable(imported("<linearGradient id='g' gradientTransform='scale(1e308) scale(10)'><stop/><stop offset='1'/>"
                            "</linearGradient><path d='M0 0H10' fill='url(#g)' stroke='red' stroke-dasharray='1e300'/>"));
}

TEST_CASE("SVG import: paint that cannot be had", "[svg][import]")
{
    const auto r = imported("<pattern id='p'/><rect width='1' height='1' fill='url(#p) red'/>"
                            "<linearGradient id='one'><stop stop-color='lime'/></linearGradient>"
                            "<rect width='1' height='1' fill='url(#one)'/>");
    REQUIRE(paintOf(r.document.shapes()[0].style.fill) == Rgba8{255, 0, 0, 255});
    REQUIRE(paintOf(r.document.shapes()[1].style.fill) == Rgba8{0, 255, 0, 255});
    REQUIRE(r.report.count("pattern fill") == 1);
}

TEST_CASE("SVG import: clip paths become clipping masks", "[svg][import]")
{
    const auto r = imported("<clipPath id='c'><circle cx='5' cy='5' r='5'/></clipPath>"
                            "<g clip-path='url(#c)'><rect width='9' height='9'/></g>"
                            "<rect width='9' height='9' clip-path='url(#c)'/>"
                            "<clipPath id='empty'/><rect width='9' height='9' clip-path='url(#empty)'/>");
    const Subtree& layer = r.document.layers[0];
    REQUIRE(layer.children.size() == 2); // the empty clip path hides its rect
    for (const Subtree& group : layer.children)
    {
        REQUIRE(group.children.size() == 2);
        REQUIRE(std::get<Shape>(group.children.back().content).clipping);
    }
    requireSavable(r);
}

TEST_CASE("SVG import: skipped features are counted", "[svg][import]")
{
    const auto r = imported("<text>a</text><text>b</text><image href='x.png'/>"
                            "<rect width='1' height='1' filter='url(#f)'/>"
                            "<sodipodi:namedview/><metadata><x/></metadata>");
    REQUIRE(r.report.summary() == "filter (1), image (1), text (2)");
    REQUIRE(r.report.summary(1) == "filter (1) and 2 more");
}

TEST_CASE("SVG import: LiteVector's own export comes back", "[svg][import]")
{
    Drawing d;
    d.reset(300, 200);
    Shape s;
    s.subpaths = svgimport::rectPath(10, 10, 100, 50, 0, 0);
    Gradient g;
    g.start = {10, 10};
    g.end = {110, 60};
    s.style.fill = Paint{g};
    s.style.stroke = Paint{Rgba8{9, 8, 7, 100}};
    s.style.strokeWidth = 4.0f;
    s.style.dash = 8.0f;
    s.style.gap = 3.0f;
    s.style.cap = StrokeCap::Square;
    s.style.blend = BlendMode::Screen;
    d.addShape(s);

    const auto r = parsedSvg(svg::toString(d));
    REQUIRE(r.report.empty());
    REQUIRE(r.document.width() == 300);
    const auto back = r.document.shapes();
    REQUIRE(back.size() == 1);
    REQUIRE(back[0].subpaths == s.subpaths);
    REQUIRE(back[0].style == s.style);
}

TEST_CASE("SVG import: opening one leaves the .svg safe from Save", "[svg][import]")
{
    const auto path = (std::filesystem::temp_directory_path() / "litevector_import.SVG").string();
    std::ofstream(path) << "<svg width='10' height='10'><rect width='5' height='5'/><text/></svg>";
    AppState s;
    openFileAsync(s, path);
    REQUIRE(s.drawing.shapes().size() == 1);
    REQUIRE(s.title == "litevector_import.SVG");
    REQUIRE(s.currentPath.empty());
    REQUIRE_FALSE(s.dirty());
    REQUIRE(s.importReport == "text (1)");
    REQUIRE(s.overlays().isOpen(Overlay::ImportReport));
    REQUIRE(saveName(s.title) == "litevector_import.litevector");
    std::filesystem::remove(path);
}
