#include "core/geometry/stroke_outline.hpp"
#include "core/tools/pressure_profile.hpp"
#include "state/stroke_editing.hpp"

namespace
{
Shape widthLine(const WidthProfile& widths)
{
    Shape s;
    Path p;
    p.anchors = {Anchor{{0, 0}, {}, {}, false}, Anchor{{100, 0}, {}, {}, false}};
    s.subpaths = {p};
    s.style.strokeWidth = 10;
    s.style.widths = widths;
    return s;
}
bool painted(const Shape& s, Point p) { return pathsContain(strokeFills(s), ShapeFillRule::NonZero, p); }
} // namespace

TEST_CASE("A width profile never overshoots its points", "[width]")
{
    const WidthProfile p{{0.5f, 3, 1}};
    for (int i = 0; i <= 100; ++i)
    {
        const WidthPoint w = width::sample(p, i / 100.0);
        CHECK(w.left >= 1.0f - 1e-5f);
        CHECK(w.left <= 3.0f + 1e-5f);
        CHECK(w.right == Catch::Approx(1.0f));
    }
    CHECK(width::sample(p, 0.5).left == Catch::Approx(3.0f));
}

TEST_CASE("A stroke follows its profile on each side", "[width]")
{
    const Shape s = widthLine({{0.5f, 2, 0}});
    // 2 * 5 to one side of the middle, nothing on the other
    const bool up = painted(s, {50, -9}), down = painted(s, {50, 9});
    CHECK(up != down);
    CHECK_FALSE(painted(s, {50, up ? 1.0 : -1.0}));
    CHECK(painted(s, {2, 4}));
    CHECK_FALSE(painted(s, {2, 7}));
    CHECK(strokeReach(s) == Catch::Approx(10.0));
}

TEST_CASE("Dashes of a varying stroke keep their place", "[width]")
{
    Shape s = widthLine({{0, 1, 1}, {1, 1, 1}});
    s.style.dash = 10;
    CHECK(painted(s, {5, 0}));
    CHECK_FALSE(painted(s, {15, 0}));
    CHECK(painted(s, {25, 0}));
}

TEST_CASE("Every preset outlines open and closed paths", "[width]")
{
    for (const width::Preset& preset : width::presets())
    {
        Shape s = widthLine(preset.profile);
        CHECK(stroke::outline(s).has_value());
        s.subpaths = {shape::ellipsePath({0, 0, 100, 60})};
        CHECK_FALSE(valueOf(stroke::outline(s)).empty());
    }
}

TEST_CASE("Mirroring a shape swaps the sides of its profile", "[width]")
{
    Shape s = widthLine({{0.5f, 2, 0}});
    transformShape(s, Affine{-1, 0, 0, 1, 0, 0});
    CHECK(s.style.widths[0].left == 0.0f);
    CHECK(s.style.widths[0].right == 2.0f);
}

TEST_CASE("The Width tool adds a point in one undo step", "[width]")
{
    Drawing drawing;
    Selection selection;
    EditScope scope;
    const NodeId id = drawing.addShape(widthLine({}), scope.insertParent(drawing.document()));
    const ShapeStyle style;
    ToolContext ctx{drawing, selection, style, scope, 1.0, false, {}, {}};
    WidthTool tool;
    const PointerInfo info;
    tool.pointerDown(ctx, {50, 0}, info);
    tool.pointerMove(ctx, {50, 15}, info);
    tool.pointerUp(ctx, {50, 15}, info);
    REQUIRE(drawing.find(id)->style.widths.size() == 1);
    CHECK(drawing.find(id)->style.widths[0].left == Catch::Approx(3.0f));
    CHECK(drawing.find(id)->style.widths[0].right == Catch::Approx(3.0f));
    PointerInfo alt;
    alt.mods.alt = true;
    tool.pointerDown(ctx, {50, 0}, alt); // removes it
    tool.pointerUp(ctx, {50, 0}, alt);
    CHECK(drawing.find(id)->style.widths.empty());
    drawing.undo();
    drawing.undo();
    CHECK(drawing.find(id)->style.widths.empty());
    CHECK(drawing.canRedo());
}

TEST_CASE("Only changing pressure makes a profile", "[width]")
{
    const std::vector<Point> stroke{{0, 0}, {50, 0}, {100, 0}};
    CHECK(pressureProfile(stroke, {0.5f, 0.5f, 0.5f}, 1).empty());
    const WidthProfile p = pressureProfile(stroke, {0.0f, 1.0f, 0.0f}, 1);
    REQUIRE(p.size() == 3);
    CHECK(p[1].left == Catch::Approx(2.0f));
    CHECK(pressureProfile(stroke, {0.0f, 1.0f, 0.0f}, 0).empty());
}

TEST_CASE("A profile is saved, applied to another path and kept", "[width]")
{
    AppState state;
    state.style.widths = {{0.3f, 2, 2}};
    styleedit::toggleSavedProfile(state);
    REQUIRE(state.savedProfiles.size() == 1);
    CHECK(styleedit::profileName(state, state.savedProfiles[0]) == "Saved 1");
    Preferences p;
    p.widthProfiles = state.savedProfiles;
    std::istringstream in(p.text());
    CHECK(Preferences::parse(in).widthProfiles == state.savedProfiles);

    const NodeId id = state.drawing.addShape(widthLine({}), state.scope.insertParent(state.drawing.document()));
    state.selection.only(id);
    styleedit::setWidthProfile(state, state, state.savedProfiles[0]);
    CHECK(state.drawing.find(id)->style.widths == state.savedProfiles[0]);
    std::stringstream file;
    litevector::write(file, state.drawing);
    const std::string text = file.str();
    CHECK(text.find("W 1 ") != std::string::npos);
    Drawing back;
    REQUIRE(litevector::read(file, back));
    std::stringstream again;
    litevector::write(again, back);
    CHECK(again.str() == text);
}
