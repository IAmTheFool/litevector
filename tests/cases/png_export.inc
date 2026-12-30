// The rasterizer (core/raster) and Export PNG (state/png_export.hpp).

namespace
{
// A document with the given SVG body, for tests that read better as SVG.
Document rasterDoc(const std::string& body, int width = 20, int height = 20)
{
    auto parsed = svgimport::parse("<svg width='" + std::to_string(width) + "' height='" + std::to_string(height) +
                                   "'>" + body + "</svg>");
    if (!parsed)
        throw std::runtime_error("bad test picture: " + body);
    Drawing d;
    d.setDocument(std::move(parsed->document.layers), std::move(parsed->document.artboards));
    return d.document();
}

raster::Image rendered(const Document& doc, double scale = 1.0, bool transparent = false)
{
    auto image = raster::render(doc, {scale, transparent});
    if (!image)
        throw std::runtime_error("not rendered");
    return std::move(*image);
}

std::array<int, 4> pixelAt(const raster::Image& image, int x, int y)
{
    const auto i = (static_cast<std::size_t>(y) * static_cast<std::size_t>(image.width) + static_cast<std::size_t>(x)) * 4;
    return {image.rgba[i], image.rgba[i + 1], image.rgba[i + 2], image.rgba[i + 3]};
}

using Rgba = std::array<int, 4>;
} // namespace

TEST_CASE("Raster: the page is white unless the export is transparent", "[raster]")
{
    const Document doc = rasterDoc("<rect x='5' y='5' width='10' height='10' fill='#f00'/>");
    REQUIRE(pixelAt(rendered(doc), 0, 0) == Rgba{255, 255, 255, 255});
    REQUIRE(pixelAt(rendered(doc, 1, true), 0, 0) == Rgba{0, 0, 0, 0});
    REQUIRE(pixelAt(rendered(doc, 1, true), 10, 10) == Rgba{255, 0, 0, 255});
}

TEST_CASE("Raster: scale sets the size and the places", "[raster]")
{
    const Document doc = rasterDoc("<rect x='5' y='5' width='10' height='10'/>", 20, 30);
    const raster::Image big = rendered(doc, 3);
    REQUIRE(big.width == 60);
    REQUIRE(big.height == 90);
    REQUIRE(big.rgba.size() == std::size_t{60} * 90 * 4);
    REQUIRE(pixelAt(big, 15, 15) == Rgba{0, 0, 0, 255});
    REQUIRE(pixelAt(big, 14, 15) == Rgba{255, 255, 255, 255});
}

TEST_CASE("Raster: a half covered pixel is half painted", "[raster]")
{
    const Document doc = rasterDoc("<rect x='2.5' y='2' width='4' height='4.5'/>");
    const raster::Image image = rendered(doc, 1, true);
    REQUIRE(pixelAt(image, 2, 3)[3] == 128);
    REQUIRE(pixelAt(image, 3, 6)[3] == 128);
    REQUIRE(pixelAt(image, 3, 3)[3] == 255);
}

TEST_CASE("Raster: fill rules", "[raster]")
{
    const std::string rings = "M2 2H18V18H2Z M6 6H14V14H6Z";
    REQUIRE(pixelAt(rendered(rasterDoc("<path fill-rule='evenodd' d='" + rings + "'/>"), 1, true), 10, 10)[3] == 0);
    REQUIRE(pixelAt(rendered(rasterDoc("<path d='" + rings + "'/>"), 1, true), 10, 10)[3] == 255);
}

TEST_CASE("Raster: a stroke that overlaps itself is painted once", "[raster]")
{
    const Document doc = rasterDoc("<path d='M2 10H18V4H10V16' fill='none' stroke='red' stroke-width='4' "
                                   "stroke-opacity='0.5'/>");
    const raster::Image image = rendered(doc, 1, true);
    REQUIRE(pixelAt(image, 10, 10)[3] == pixelAt(image, 4, 10)[3]); // where it crosses
    REQUIRE(pixelAt(image, 10, 4)[3] == pixelAt(image, 4, 10)[3]);  // at a corner
}

TEST_CASE("Raster: dashes and caps", "[raster]")
{
    const std::string line = "<path d='M2 10H18' stroke='black' stroke-width='2' stroke-dasharray='4'";
    const raster::Image butt = rendered(rasterDoc(line + "/>"), 1, true);
    REQUIRE(pixelAt(butt, 3, 10)[3] == 255);
    REQUIRE(pixelAt(butt, 7, 10)[3] == 0);
    REQUIRE(pixelAt(butt, 11, 10)[3] == 255);
    const raster::Image square = rendered(rasterDoc(line + " stroke-linecap='square'/>"), 1, true);
    REQUIRE(pixelAt(square, 6, 10)[3] == 255); // the cap reaches one past the dash
}

TEST_CASE("Raster: a group is faded as one picture, and clipped", "[raster]")
{
    const Document doc = rasterDoc("<clipPath id='c'><rect width='10' height='20'/></clipPath>"
                                   "<g opacity='0.5' clip-path='url(#c)'><rect width='20' height='20' fill='red'/>"
                                   "<rect width='20' height='20' fill='blue'/></g>");
    const raster::Image image = rendered(doc, 1, true);
    REQUIRE(pixelAt(image, 5, 5) == Rgba{0, 0, 255, 128}); // no red shows through
    REQUIRE(pixelAt(image, 15, 5)[3] == 0);
}

TEST_CASE("Raster: blending is among the artwork, not with the page", "[raster]")
{
    const Document doc = rasterDoc("<rect width='10' height='20' fill='#808080'/>"
                                   "<rect width='20' height='20' fill='#808080' style='mix-blend-mode:multiply'/>");
    const raster::Image image = rendered(doc);
    REQUIRE(pixelAt(image, 5, 5) == Rgba{64, 64, 64, 255});
    REQUIRE(pixelAt(image, 15, 5) == Rgba{128, 128, 128, 255});
}

TEST_CASE("Raster: every blend mode keeps a color in range", "[raster]")
{
    for (int mode = 0; mode < kBlendModeCount; ++mode)
        for (const float b : {0.0f, 0.2f, 0.5f, 1.0f})
            for (const float s : {0.0f, 0.3f, 0.5f, 1.0f})
            {
                const float v = raster::mixChannel(static_cast<BlendMode>(mode), b, s);
                REQUIRE(v >= -1e-6f);
                REQUIRE(v <= 1.0f + 1e-6f);
            }
}

TEST_CASE("Raster: hidden shapes are left out", "[raster]")
{
    const Document doc = rasterDoc("<rect width='20' height='20' display='none'/>");
    REQUIRE(pixelAt(rendered(doc, 1, true), 10, 10)[3] == 0);
}

TEST_CASE("Raster: a gradient runs from its start to its end", "[raster]")
{
    const Document doc = rasterDoc("<linearGradient id='g'><stop stop-color='black'/><stop offset='1' "
                                   "stop-color='white'/></linearGradient><rect width='20' height='20' fill='url(#g)'/>");
    const raster::Image image = rendered(doc);
    REQUIRE(pixelAt(image, 0, 0)[0] < 16);
    REQUIRE(pixelAt(image, 19, 19)[0] > 239);
    REQUIRE(pixelAt(image, 9, 0)[0] == pixelAt(image, 9, 19)[0]);
}

TEST_CASE("Raster: bands join without a seam", "[raster]")
{
    // 8192 wide: a band is 128 rows.
    const Document doc = rasterDoc("<rect x='1' y='1' width='8' height='298'/>", 8192, 300);
    const raster::Image image = rendered(doc, 1, true);
    for (int y = 1; y < 299; ++y)
        REQUIRE(pixelAt(image, 4, y)[3] == 255);
}

TEST_CASE("Raster: sizes and their limits", "[raster]")
{
    const Document doc = rasterDoc("", 1000, 500);
    REQUIRE(raster::pixelSize(doc, 2).value_or(raster::Size{}).width == 2000);
    REQUIRE_FALSE(raster::pixelSize(doc, 0).has_value());
    REQUIRE_FALSE(raster::pixelSize(doc, 101).has_value());
    REQUIRE_FALSE(raster::pixelSize(doc, 17).has_value()); // a side over 16384
    REQUIRE_FALSE(raster::pixelSize(doc, 12).has_value()); // 72 megapixels
    REQUIRE_FALSE(raster::render(doc, {12, false}).has_value());
}

TEST_CASE("Export PNG: the scale field", "[raster][png]")
{
    REQUIRE(pngexport::parseScale("2") == 2.0);
    REQUIRE(pngexport::parseScale(" 1.5x ") == 1.5);
    REQUIRE(pngexport::parseScale("250%") == 2.5);
    for (const char* bad : {"", "x", "0", "-1", "2y", "1000", "nan"})
        REQUIRE_FALSE(pngexport::parseScale(bad).has_value());
    const Document doc = rasterDoc("", 100, 50);
    REQUIRE(pngexport::sizeText(doc, "2x") == "200 x 100 px");
    REQUIRE(pngName("logo.svg") == "logo.png");
    REQUIRE(pngName("Untitled") == "untitled.png");
}

TEST_CASE("Export PNG: the writer gets the picture, and failure is said", "[raster][png]")
{
    AppState s;
    s.drawing.addShape(testRect(1, 1, 20, 20));
    int width = 0;
    exportPngAsync(s, "/x/a.png", {2.0, false},
                   [&width](const std::string&, const raster::Image& image)
                   {
                       width = image.width;
                       return true;
                   });
    REQUIRE(width == s.drawing.width() * 2);
    REQUIRE(s.notice.current() == "Exported a.png");
    exportPngAsync(s, "/x/b.png", {}, [](const std::string&, const raster::Image&) { return false; });
    REQUIRE(s.notice.current() == "Could not export b.png");
}
