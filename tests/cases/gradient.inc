// Gradients: placing and moving them, their stops, styleedit, the Gradient tool,
// the file and SVG.

namespace
{
// The gradient a paint is expected to hold; anything else fails the test.
const Gradient& gradientIn(const std::optional<Paint>& paint)
{
    const Gradient* g = must(paint).gradient();
    if (!g)
        throw std::logic_error("expected a gradient");
    return *g;
}
} // namespace

TEST_CASE("A gradient takes its place from the shape and moves with it", "[gradient]")
{
    DocumentSession doc;
    const NodeId id = doc.drawing.addShape([] {
        Shape s = testRect(0, 0, 10, 20);
        s.style.fill = Paint{Gradient{}};
        return s;
    }());
    Shape s = *doc.drawing.find(id);
    const Gradient& g = gradientIn(s.style.fill);
    REQUIRE(g.start.x == 0);
    REQUIRE(g.end.x == 10);
    REQUIRE(g.end.y == 10);

    transformShape(s, Affine::translation({5, 5}));
    REQUIRE(gradientIn(s.style.fill).start.x == 5);
    REQUIRE(gradientIn(s.style.fill).end.x == 15);
}

TEST_CASE("A linear gradient keeps its bands under a shear", "[gradient]")
{
    Gradient g;
    g.start = {0, 0};
    g.end = {10, 0};
    transformGradient(g, Affine{1, 0, 1, 1, 0, 0}); // x' = x + y: vertical bands lean
    REQUIRE(std::fabs(g.end.x - 5) < 1e-9);
    REQUIRE(std::fabs(g.end.y + 5) < 1e-9); // across the leaning bands, not along x
}

TEST_CASE("Stops are added, moved and removed in order", "[gradient]")
{
    Gradient g; // white to black
    REQUIRE(addStop(g, 0.5f) == 1);
    REQUIRE(g.stops[1].color == Rgba8{128, 128, 128, 255});
    REQUIRE(moveStop(g, 0, 0.75f) == 1);
    REQUIRE(g.stops[1].offset == 0.75f);
    removeStop(g, 0);
    removeStop(g, 0);
    REQUIRE(g.stops.size() == kMinStops);
    reverseStops(g);
    REQUIRE(g.stops[0].color == Rgba8{0, 0, 0, 255});
}

TEST_CASE("Paint kind and picked colors change the selection's gradient", "[gradient][style]")
{
    DocumentSession doc;
    ToolState tools;
    Shape red = testRect(0, 0, 10, 10);
    red.style.fill = Rgba8{255, 0, 0, 255};
    const NodeId id = doc.drawing.addShape(red);
    doc.selection.set({id});
    styleedit::setPaintKind(doc, tools, GradientKind::Radial);
    REQUIRE(gradientIn(doc.drawing.find(id)->style.fill).placed());
    tools.gradientStop = 1;
    styleedit::setPickedColor(doc, tools, Rgba8{0, 0, 255, 255});
    REQUIRE(gradientIn(doc.drawing.find(id)->style.fill).stops[1].color == Rgba8{0, 0, 255, 255});
    styleedit::setPaintKind(doc, tools, std::nullopt);
    REQUIRE(doc.drawing.find(id)->style.fill == Rgba8{255, 0, 0, 255});
}

TEST_CASE("The Gradient tool draws a new line as one undo step", "[gradient][tools]")
{
    AppState s;
    const NodeId id = s.drawing.addShape(testRect(0, 0, 100, 100));
    s.selection.set({id});
    GradientTool tool;
    ToolContext ctx = s.toolContext();
    tool.pointerDown(ctx, {10, 10}, {});
    tool.pointerMove(ctx, {50, 70}, {});
    tool.pointerUp(ctx, {50, 70}, {});
    const Gradient& g = gradientIn(s.drawing.find(id)->style.fill);
    REQUIRE(g.start.x == 10);
    REQUIRE(g.end.y == 70);
    s.drawing.undo();
    REQUIRE(must(s.drawing.find(id)->style.fill).solid());
}

TEST_CASE("Gradients round trip through the file and are written to SVG", "[gradient][io]")
{
    Drawing d;
    Shape s = testRect(0, 0, 10, 10);
    Gradient g;
    g.kind = GradientKind::Radial;
    g.stops = {{0.0f, {255, 0, 0, 255}}, {0.4f, {0, 255, 0, 128}}, {1.0f, {0, 0, 255, 0}}};
    s.style.fill = Paint{g};
    s.style.stroke = Paint{Gradient{}};
    d.addShape(s);
    std::ostringstream out;
    litevector::write(out, d);
    std::istringstream in(out.str());
    const auto loaded = litevector::parse(in);
    REQUIRE(loaded.has_value());
    REQUIRE(must(loaded).shapes()[0].style == d.shapes()[0].style);
    for (std::size_t n = 0; n < out.str().size(); ++n)
    {
        std::istringstream cut(out.str().substr(0, n));
        REQUIRE_FALSE(litevector::parse(cut).has_value());
    }
    const std::string svgText = svg::toString(d);
    REQUIRE(svgText.find("<radialGradient id=\"fill0\"") != std::string::npos);
    REQUIRE(svgText.find("<linearGradient id=\"stroke0\"") != std::string::npos);
    REQUIRE(svgText.find("fill=\"url(#fill0)\"") != std::string::npos);
}
