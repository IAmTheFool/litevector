// The Blob Brush.

TEST_CASE("Blob Brush: overlapping strokes become one object", "[blob]")
{
    ToolRig r;
    BlobBrushTool brush;
    sketch(brush, r, along({{0, 50}, {100, 50}}));
    sketch(brush, r, along({{50, 0}, {50, 100}}));
    REQUIRE(r.drawing.shapes().size() == 1);
    REQUIRE_FALSE(r.drawing.shapes()[0].style.stroke);
    sketch(brush, r, along({{0, 300}, {100, 300}})); // apart: its own shape
    REQUIRE(r.drawing.shapes().size() == 2);
    sketch(brush, r, along({{20, 50}, {20, 300}})); // a bridge joins them
    REQUIRE(r.drawing.shapes().size() == 1);
    r.drawing.undo();
    REQUIRE(r.drawing.shapes().size() == 2); // one step
}

TEST_CASE("Blob Brush: another color stays apart", "[blob]")
{
    ToolRig r;
    BlobBrushTool brush;
    sketch(brush, r, along({{0, 0}, {100, 0}}));
    r.style.stroke = Paint{Rgba8{200, 0, 0, 255}};
    sketch(brush, r, along({{50, -40}, {50, 40}}));
    REQUIRE(r.drawing.shapes().size() == 2);
}

TEST_CASE("Blob Brush: pressure changes the width", "[blob]")
{
    std::vector<blob::Dab> dabs;
    for (int i = 0; i <= 20; ++i)
        dabs.push_back({{i * 5.0, 0}, 4 + i * 0.5});
    const auto area = must(blob::area(dabs, 0.5, 8));
    REQUIRE(cutting::islands(area).size() == 1);
    const auto box = must(pathsBounds(area));
    REQUIRE(box.y1 == Catch::Approx(14).margin(0.6));
    REQUIRE(box.x0 == Catch::Approx(-4).margin(0.6));
}
