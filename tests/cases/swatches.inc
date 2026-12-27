// Swatches (document, undo, file) and the Eyedropper.

namespace
{
Gradient placedGradient()
{
    Gradient g;
    g.start = {1, 2};
    g.end = {30, 2};
    return g;
}
NodeId addPainted(Drawing& d, double x, const Paint& fill)
{
    Shape s = testRect(x, 0, x + 10, 10);
    s.style.fill = fill;
    return d.addShape(std::move(s));
}
std::string swatchFile(const Drawing& d)
{
    std::ostringstream out;
    litevector::write(out, d);
    return out.str();
}
// The fill of a shape; a default paint when it has none.
Paint fillOf(const Drawing& d, NodeId id)
{
    return d.find(id)->style.fill.value_or(Paint{});
}
} // namespace

TEST_CASE("Swatches are added, deleted and undone", "[swatch]")
{
    DocumentSession doc;
    ToolState tools;
    tools.style.fill = Paint{Rgba8{10, 20, 30, 255}};

    REQUIRE(swatchcmd::add(doc, tools));
    CHECK_FALSE(swatchcmd::add(doc, tools)); // never twice
    CHECK(swatchcmd::current(doc, tools) == 0u);
    CHECK(doc.dirty());

    REQUIRE(swatchcmd::remove(doc, tools));
    CHECK(doc.drawing.document().swatches.empty());
    REQUIRE(doc.drawing.undo());
    CHECK(doc.drawing.document().swatches.size() == 1);
    REQUIRE(doc.drawing.undo());
    CHECK(doc.drawing.document().swatches.empty());
    REQUIRE(doc.drawing.redo());
    CHECK(doc.drawing.document().swatches.size() == 1);
    CHECK_FALSE(validateDocument(doc.drawing.document()));

    tools.style.fill.reset(); // "none" cannot be saved
    CHECK_FALSE(swatchcmd::add(doc, tools));
}

TEST_CASE("There is a limit to the swatches", "[swatch]")
{
    DocumentSession doc;
    ToolState tools;
    for (std::size_t i = 0; i < kMaxSwatches; ++i)
    {
        tools.style.fill.emplace(Rgba8{static_cast<std::uint8_t>(i), 0, 0, 255});
        REQUIRE(swatchcmd::add(doc, tools));
    }
    tools.style.fill.emplace(Rgba8{0, 9, 0, 255});
    CHECK_FALSE(swatchcmd::add(doc, tools));
}

TEST_CASE("A gradient swatch has no place and takes one on each shape", "[swatch][gradient]")
{
    DocumentSession doc;
    ToolState tools;
    tools.style.fill.emplace(placedGradient());
    REQUIRE(swatchcmd::add(doc, tools));
    CHECK_FALSE(doc.drawing.document().swatches[0].gradient()->placed());

    const NodeId a = addPainted(doc.drawing, 0, Paint{Rgba8{1, 1, 1, 255}});
    const NodeId b = addPainted(doc.drawing, 100, Paint{Rgba8{1, 1, 1, 255}});
    doc.selection.set({a, b});
    swatchcmd::use(doc, tools, 0);
    CHECK(fillOf(doc.drawing, a).gradient()->start.x == 0.0);
    CHECK(fillOf(doc.drawing, b).gradient()->start.x == 100.0);
    swatchcmd::use(doc, tools, 7); // no such swatch
    REQUIRE(doc.drawing.undo());   // both shapes were one step
    CHECK(fillOf(doc.drawing, b) == Rgba8{1, 1, 1, 255});
}

TEST_CASE("Swatches are saved with the file", "[swatch][io]")
{
    Drawing d;
    const std::string without = swatchFile(d);
    REQUIRE(d.setSwatches({Paint{Rgba8{1, 2, 3, 4}}, asSwatch(Paint{placedGradient()})}));
    const std::string text = swatchFile(d);
    CHECK(text == without + "W 2\n1 1 2 3 4\n2 0 0 0 0 2 0 255 255 255 255 1 0 0 0 255\n");

    Drawing back;
    std::istringstream in(text);
    REQUIRE(litevector::read(in, back));
    CHECK(back.document().swatches == d.document().swatches);
    CHECK(swatchFile(back) == text);

    REQUIRE(d.setGuides({Guide{true, 5.0}}));
    std::istringstream both(swatchFile(d));
    REQUIRE(litevector::read(both, back));
    CHECK(back.document().guides.size() == 1);
    CHECK(back.document().swatches.size() == 2);
}

TEST_CASE("A damaged swatch section is refused", "[swatch][io]")
{
    const std::string base = swatchFile(Drawing{});
    for (const char* tail : {"W 0\n", "W 1\n", "W 2\n1 1 2 3 4\n", "W 1\n0 0 0 0 255\n", "W 2\n1 1 2 3 4\n1 1 2 3 4\n",
                             "W 1\n2 1 0 5 0 2 0 0 0 0 255 1 0 0 0 255\n", "W 1\n1 1 2 3 4\nW 1\n1 5 2 3 4\n",
                             "W 1\n1 1 2 3 4\nG 1\nV 3\n", "X 1\n"})
    {
        INFO(tail);
        std::istringstream in(base + tail);
        CHECK_FALSE(litevector::parse(in));
    }
}

TEST_CASE("The Eyedropper gives the selection a shape's whole look", "[eyedropper]")
{
    AppState state;
    Shape source = testRect(0, 0, 10, 10);
    source.style.fill = Paint{Rgba8{200, 0, 0, 255}};
    source.style.stroke.reset();
    source.style.strokeWidth = 7.0f;
    source.style.opacity = 0.5f;
    const NodeId from = state.drawing.addShape(source);
    const NodeId to = addPainted(state.drawing, 100, Paint{Rgba8{0, 0, 200, 255}});
    state.selection.set({to});
    state.selectTool(ToolId::Eyedropper);
    const ShapeStyle before = state.drawing.find(to)->style;

    ToolContext ctx = state.toolContext();
    state.currentTool().pointerDown(ctx, {5, 5}, PointerInfo{});
    CHECK(state.drawing.find(to)->style == state.drawing.find(from)->style);
    CHECK(state.style.strokeWidth == 7.0f);
    CHECK(state.selection.has(to));
    CHECK_FALSE(state.selection.has(from));
    REQUIRE(state.undo());
    CHECK(state.drawing.find(to)->style == before);

    state.currentTool().pointerDown(ctx, {500, 500}, PointerInfo{}); // nothing there
    CHECK(state.drawing.find(to)->style == before);
}

TEST_CASE("Shift makes the Eyedropper take the front paint only", "[eyedropper]")
{
    AppState state;
    Shape source = testRect(0, 0, 10, 10);
    source.style.fill = Paint{Rgba8{200, 0, 0, 255}};
    source.style.strokeWidth = 7.0f;
    state.drawing.addShape(source);
    const NodeId to = addPainted(state.drawing, 100, Paint{Rgba8{0, 0, 200, 255}});
    state.selection.set({to});
    state.selectTool(ToolId::Eyedropper);

    PointerInfo shift;
    shift.mods.shift = true;
    ToolContext ctx = state.toolContext();
    state.currentTool().pointerDown(ctx, {5, 5}, shift);
    CHECK(fillOf(state.drawing, to) == Rgba8{200, 0, 0, 255});
    CHECK(state.drawing.find(to)->style.strokeWidth == 2.0f);
}

TEST_CASE("Picking from a selected shape leaves its gradient where it is", "[eyedropper][gradient]")
{
    AppState state;
    const NodeId id = addPainted(state.drawing, 0, Paint{placedGradient()});
    state.selection.set({id});
    styleedit::adoptStyle(state, state, state.drawing.find(id)->style, false);
    CHECK(fillOf(state.drawing, id).gradient()->end.x == 30.0);
}

TEST_CASE("The swatch panel finds what is under the pointer", "[swatch]")
{
    using namespace swatchgrid;
    CHECK(hit(kAddX + 1, 5, 0).part == Part::Add);
    CHECK(hit(kRemoveX + 1, 5, 0).part == Part::Remove);
    CHECK(hit(cellX(9) + 1, cellY(9) + 1, 10).index == 9);
    CHECK(hit(cellX(9) + 1, cellY(9) + 1, 9).part == Part::None);
    CHECK(height(0) == height(8));
    CHECK(height(9) == height(8) + kCell);
}
