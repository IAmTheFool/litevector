// The real glyph outlines, from the platform's fonts through liteui. No window
// is opened. Its own executable, because it links liteui and the unit tests do
// not. The checks hold for any ordinary sans font (the platform default).
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <limits>
#include <string>

#include "ui/text/liteui_glyph_outliner.hpp"

using Catch::Approx;

namespace
{
struct Box
{
    double left = std::numeric_limits<double>::max(), top = left;
    double right = std::numeric_limits<double>::lowest(), bottom = right;
};

// Of the anchors: enough for outlines, which have them at their extremes.
Box boxOf(const PlacedGlyph& g)
{
    Box box;
    for (const Path& path : g.paths)
        for (const Anchor& a : path.anchors)
        {
            box.left = std::min(box.left, a.pos.x);
            box.top = std::min(box.top, a.pos.y);
            box.right = std::max(box.right, a.pos.x);
            box.bottom = std::max(box.bottom, a.pos.y);
        }
    return box;
}

TextOutlines outline(const std::string& text, double size = 100)
{
    const LiteUiGlyphOutliner outliner;
    return outliner.outline(text, FontSpec{"", size, 400, false});
}
} // namespace

TEST_CASE("Glyphs: a capital stands on the baseline", "[glyphs]")
{
    const TextOutlines text = outline("H");
    REQUIRE(text.glyphs.size() == 1);
    REQUIRE(text.glyphs[0].paths.size() == 1);
    REQUIRE(text.glyphs[0].paths[0].closed);
    const Box box = boxOf(text.glyphs[0]);
    CHECK(box.bottom == Approx(text.firstBaseline).margin(1.0));
    CHECK(box.bottom - box.top > 60);
    CHECK(box.bottom - box.top < 85);
    CHECK(text.glyphs[0].origin.y == Approx(text.firstBaseline).margin(0.01));
    CHECK(text.glyphs[0].advance > box.right - box.left);
}

TEST_CASE("Glyphs: a round letter has a hole and curves", "[glyphs]")
{
    const TextOutlines text = outline("O");
    REQUIRE(text.glyphs.size() == 1);
    REQUIRE(text.glyphs[0].paths.size() == 2);
    const Path& outer = text.glyphs[0].paths[0];
    CHECK(std::any_of(outer.anchors.begin(), outer.anchors.end(), [](const Anchor& a) { return a.smooth; }));
}

TEST_CASE("Glyphs: placed where the layout puts the caret", "[glyphs]")
{
    const std::string s = "H HI";
    const TextOutlines text = outline(s);
    REQUIRE(text.glyphs.size() == 3); // the space draws nothing
    CHECK(text.glyphs[1].start == 2);
    CHECK(text.glyphs[2].start == 3);

    liteui_text::TextFont font;
    font.size = 100;
    const liteui_text::TextLayout layout(s, font);
    for (const PlacedGlyph& g : text.glyphs)
        CHECK(g.origin.x == Approx(layout.caretRect({g.start, false}).x).margin(0.1));
}

TEST_CASE("Glyphs: start offsets are bytes", "[glyphs]")
{
    const TextOutlines text = outline("\xC3\xA9H"); // e-acute, two bytes
    REQUIRE(text.glyphs.size() >= 2);
    CHECK(text.glyphs.front().start == 0);
    CHECK(text.glyphs.back().start == 2);
}

TEST_CASE("Glyphs: a new line goes below", "[glyphs]")
{
    const TextOutlines text = outline("H\n\nH");
    REQUIRE(text.glyphs.size() == 2);
    CHECK(text.glyphs[1].start == 3);
    CHECK(text.glyphs[1].origin.x == Approx(text.glyphs[0].origin.x).margin(0.01));
    CHECK(text.glyphs[1].origin.y - text.glyphs[0].origin.y > 200);
}

TEST_CASE("Glyphs: the same shape at every size", "[glyphs]")
{
    const TextOutlines small = outline("g", 2);
    const TextOutlines large = outline("g", 2000);
    REQUIRE(small.glyphs.size() == 1);
    REQUIRE(large.glyphs.size() == 1);
    REQUIRE(small.glyphs[0].paths.size() == large.glyphs[0].paths.size());
    for (std::size_t p = 0; p < small.glyphs[0].paths.size(); ++p)
    {
        const Path& a = small.glyphs[0].paths[p];
        const Path& b = large.glyphs[0].paths[p];
        REQUIRE(a.anchors.size() == b.anchors.size());
    }
    const Box a = boxOf(small.glyphs[0]);
    const Box b = boxOf(large.glyphs[0]);
    CHECK((a.right - a.left) * 1000 == Approx(b.right - b.left).epsilon(0.01));
    CHECK((a.bottom - a.top) * 1000 == Approx(b.bottom - b.top).epsilon(0.01));
}

TEST_CASE("Glyphs: bold and italic change the outline", "[glyphs]")
{
    const LiteUiGlyphOutliner outliner;
    const auto width = [&](int weight, bool italic)
    {
        const TextOutlines t = outliner.outline("I", FontSpec{"", 100, weight, italic});
        REQUIRE(t.glyphs.size() == 1);
        const Box box = boxOf(t.glyphs[0]);
        return box.right - box.left;
    };
    CHECK(width(700, false) > width(400, false) + 1);
    CHECK(width(400, true) > width(400, false) + 5);
}

TEST_CASE("Glyphs: nothing to draw and bad input", "[glyphs]")
{
    CHECK(outline("").glyphs.empty());
    CHECK(outline("   \n ").glyphs.empty());
    CHECK_NOTHROW(outline("A\xFF\xC3")); // not UTF-8
    CHECK_NOTHROW(outline(std::string("A\0B", 3)));
    CHECK_NOTHROW(outline("\xF4\x8F\xBF\xBD")); // no font has it
}

TEST_CASE("Glyphs: the geometry agrees with the outlines", "[glyphs]")
{
    const LiteUiGlyphOutliner outliner;
    const FontSpec font{"", 100, 400, false};
    const auto geometry = outliner.geometry("HI\nI", font);
    const TextOutlines laid = outliner.outline("HI\nI", font);
    CHECK(geometry->firstBaseline() == Approx(laid.firstBaseline));
    CHECK(geometry->caret(1).x == Approx(laid.glyphs[1].origin.x).margin(0.1));
    CHECK(geometry->hit({0, 10}) == 0);
    CHECK(geometry->move(0, CaretMove::Right, 0) == 1);
    CHECK(geometry->move(0, CaretMove::Down, 0) == 3);
    CHECK(geometry->move(0, CaretMove::LineEnd, 0) == 2);
    CHECK(geometry->highlight(0, 2).size() == 1);
    CHECK(outliner.geometry("", font)->caret(0).height > 50);
}
