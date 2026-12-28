// The Shape Builder: the areas of the selection, and merging or removing them.

namespace
{
// Two overlapping boxes, both selected, with the tool ready.
struct Builder
{
    AppState s;
    NodeId bottom = addBox(s, {0, 0, 100, 100});
    NodeId top = addBox(s, {50, 50, 150, 150});
    Builder()
    {
        s.selection.set({bottom, top});
        s.selectTool(ToolId::ShapeBuilder);
    }
    void drag(Point from, Point to, bool alt = false)
    {
        ToolContext ctx = s.toolContext();
        PointerInfo info;
        info.mods.alt = alt;
        s.currentTool().pointerDown(ctx, from, info);
        s.currentTool().pointerMove(ctx, to, info);
        s.currentTool().pointerUp(ctx, to, info);
    }
    std::size_t count() const { return s.drawing.shapes().size(); }
    bool anyCovers(Point p) const
    {
        for (const Shape& shape : s.drawing.shapes())
            if (pathsContain(shape.subpaths, shape.fillRule, p))
                return true;
        return false;
    }
};

const Point kOnlyBottom{25, 25}, kShared{75, 75}, kOnlyTop{125, 125};
} // namespace

TEST_CASE("Overlapping shapes cut each other into areas", "[shapebuilder]")
{
    Builder b;
    const auto regions = must(shapebuilder::regionsOf(b.s.drawing, {b.bottom, b.top}));
    REQUIRE(regions.size() == 3);
    REQUIRE(regions[must(shapebuilder::regionAt(regions, kShared))].top == b.top);
    REQUIRE(regions[must(shapebuilder::regionAt(regions, kOnlyBottom))].top == b.bottom);
    REQUIRE_FALSE(shapebuilder::regionAt(regions, {200, 200}).has_value());
}

TEST_CASE("A hole belongs to its area, and separate pieces are separate areas", "[shapebuilder]")
{
    AppState s;
    const NodeId plate = addBox(s, {0, 0, 100, 100}), inner = addBox(s, {20, 20, 40, 40});
    const auto nested = must(shapebuilder::regionsOf(s.drawing, {plate, inner}));
    REQUIRE(nested.size() == 2);
    REQUIRE(nested[must(shapebuilder::regionAt(nested, {10, 10}))].paths.size() == 2);
    const NodeId bar = addBox(s, {-40, 30, 140, 70});
    // The bar cuts the plate in two, and pokes out at both ends.
    REQUIRE(must(shapebuilder::regionsOf(s.drawing, {plate, bar})).size() == 5);
}

TEST_CASE("Dragging across areas merges them", "[shapebuilder]")
{
    Builder b;
    b.drag(kOnlyBottom, kShared);
    // The merged area in the bottom box's place, and what is left of the top one.
    REQUIRE(b.count() == 2);
    REQUIRE(b.s.selection.ids().size() == 2);
    const Shape& merged = shapeOf(b.s, b.bottom);
    REQUIRE(pathsContain(merged.subpaths, merged.fillRule, kShared));
    REQUIRE(pathsContain(merged.subpaths, merged.fillRule, kOnlyBottom));
    const Shape& rest = shapeOf(b.s, b.top);
    REQUIRE_FALSE(pathsContain(rest.subpaths, rest.fillRule, kShared));
    REQUIRE(pathsContain(rest.subpaths, rest.fillRule, kOnlyTop));
    b.s.undo();
    REQUIRE(b.count() == 2);
    REQUIRE(isLive(shapeOf(b.s, b.top)));
}

TEST_CASE("Dragging across everything leaves one shape", "[shapebuilder]")
{
    Builder b;
    b.drag(kOnlyBottom, kOnlyTop);
    REQUIRE(b.count() == 1);
    REQUIRE(b.anyCovers(kOnlyBottom));
    REQUIRE(b.anyCovers(kShared));
    REQUIRE(b.anyCovers(kOnlyTop));
    b.s.undo();
    REQUIRE(b.count() == 2);
}

TEST_CASE("Alt removes the areas dragged over", "[shapebuilder]")
{
    Builder b;
    b.drag(kShared, kShared, true);
    REQUIRE(b.count() == 2);
    REQUIRE_FALSE(b.anyCovers(kShared));
    REQUIRE(b.anyCovers(kOnlyBottom));
    b.s.undo();
    b.s.selection.set({b.bottom, b.top});
    b.drag(kOnlyBottom, kShared, true);
    REQUIRE(b.count() == 1);
    REQUIRE_FALSE(b.anyCovers(kOnlyBottom));
}

TEST_CASE("A click takes one area out as its own shape", "[shapebuilder]")
{
    Builder b;
    b.drag(kShared, kShared);
    REQUIRE(b.count() == 3);
    b.s.undo();
    REQUIRE(b.count() == 2);
}

TEST_CASE("The pointer shades the area under it, and nothing else changes", "[shapebuilder]")
{
    Builder b;
    ToolContext ctx = b.s.toolContext();
    Tool& tool = b.s.currentTool();
    const unsigned before = b.s.drawing.revision();
    tool.hover(ctx, kShared, {});
    ToolOverlay over;
    tool.overlay(over);
    REQUIRE(over.shape.has_value());
    const unsigned shaded = tool.previewRevision();
    tool.hover(ctx, {300, 300}, {});
    REQUIRE(tool.previewRevision() != shaded);
    b.drag({300, 300}, {400, 400}); // over nothing
    REQUIRE(b.s.drawing.revision() == before);
}
