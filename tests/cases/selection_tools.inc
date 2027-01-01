// Group Selection, Lasso, Magic Wand and selecting a segment.

namespace
{
// Drags a tool through the points, as one gesture.
void lassoThrough(Tool& tool, ToolRig& rig, const std::vector<Point>& points, PointerInfo info = {})
{
    ToolContext c = rig.ctx();
    tool.pointerDown(c, points.front(), info);
    for (const Point p : points)
        tool.pointerMove(c, p, info);
    tool.pointerUp(c, points.back(), info);
}

std::vector<Point> boxLoop(double x0, double y0, double x1, double y1)
{
    return {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
}
} // namespace

TEST_CASE("Group Selection: each click takes in one more level of group", "[selecttools]")
{
    ToolRig r;
    const NodeId a = r.drawing.addShape(testRect(0, 0, 100, 100));
    const NodeId b = r.drawing.addShape(testRect(200, 0, 300, 100));
    const NodeId c = r.drawing.addShape(testRect(400, 0, 500, 100));
    Selection sel = selectionOf({a, b});
    const NodeId inner = selops::group(r.drawing, sel);
    sel = selectionOf({inner, c});
    const NodeId outer = selops::group(r.drawing, sel);

    GroupSelectTool tool;
    clickWith(tool, r, {50, 50});
    REQUIRE(r.selection.ids() == std::vector<NodeId>{a});
    clickWith(tool, r, {50, 50});
    REQUIRE(r.selection.ids() == std::vector<NodeId>{inner});
    clickWith(tool, r, {50, 50});
    REQUIRE(r.selection.ids() == std::vector<NodeId>{outer});
    clickWith(tool, r, {50, 50});
    REQUIRE(r.selection.ids() == std::vector<NodeId>{outer});
}

TEST_CASE("Group Selection: a drag moves what is selected and Shift takes one out of a group", "[selecttools]")
{
    ToolRig r;
    const NodeId a = r.drawing.addShape(testRect(0, 0, 100, 100));
    const NodeId b = r.drawing.addShape(testRect(200, 0, 300, 100));
    Selection sel = selectionOf({a, b});
    const NodeId g = selops::group(r.drawing, sel);

    GroupSelectTool tool;
    dragWith(tool, r, {50, 50}, {50, 90});
    REQUIRE(r.selection.ids() == std::vector<NodeId>{a});
    REQUIRE(r.drawing.find(a)->subpaths.front().anchors[0].pos.y == 40);
    REQUIRE(r.drawing.find(b)->subpaths.front().anchors[0].pos.y == 0);

    r.selection.only(g);
    clickWith(tool, r, {250, 50}, withMods(true));
    REQUIRE(r.selection.ids() == std::vector<NodeId>{a});
}

TEST_CASE("Lasso: anchors inside the loop, with Shift to add and Alt to take out", "[selecttools]")
{
    ToolRig r;
    const NodeId a = r.drawing.addShape(testRect(0, 0, 100, 100));
    const NodeId b = r.drawing.addShape(testRect(300, 0, 400, 100));
    LassoTool tool;

    lassoThrough(tool, r, boxLoop(-10, -10, 10, 10));
    REQUIRE(r.selection.ids() == std::vector<NodeId>{a});
    REQUIRE(r.selection.anchors().size() == 1);

    lassoThrough(tool, r, boxLoop(290, -10, 410, 10), withMods(true));
    REQUIRE(r.selection.count() == 2);
    REQUIRE(r.selection.anchors().size() == 3);

    lassoThrough(tool, r, boxLoop(-10, -10, 10, 10), withMods(false, true));
    REQUIRE(r.selection.ids() == std::vector<NodeId>{b});
    REQUIRE(r.selection.anchors().size() == 2);

    clickWith(tool, r, {200, 200});
    REQUIRE(r.selection.empty());
}

TEST_CASE("Lasso: a loop across a segment selects its ends; one inside a fill selects nothing", "[selecttools]")
{
    ToolRig r;
    r.drawing.addShape(testRect(0, 0, 100, 100));
    LassoTool tool;
    lassoThrough(tool, r, boxLoop(40, -10, 60, 10));
    REQUIRE(r.selection.anchors().size() == 2);
    lassoThrough(tool, r, boxLoop(40, 40, 60, 60));
    REQUIRE(r.selection.empty());
}

TEST_CASE("Magic Wand: shapes that look alike within the tolerance", "[selecttools]")
{
    ToolRig r;
    const auto add = [&r](double x, Rgba8 fill, float width)
    {
        Shape s = testRect(x, 0, x + 50, 50);
        s.style.fill = Paint{fill};
        s.style.strokeWidth = width;
        return r.drawing.addShape(s);
    };
    const NodeId a = add(0, {200, 0, 0, 255}, 2);
    const NodeId b = add(100, {220, 10, 0, 255}, 9);
    const NodeId c = add(200, {0, 0, 200, 255}, 2);

    MagicWandTool tool;
    clickWith(tool, r, {25, 25});
    REQUIRE(r.selection.ids() == std::vector<NodeId>{a, b});

    r.options.wandTolerance = 0;
    clickWith(tool, r, {25, 25});
    REQUIRE(r.selection.ids() == std::vector<NodeId>{a});

    clickWith(tool, r, {225, 25}, withMods(true));
    REQUIRE(r.selection.ids() == std::vector<NodeId>{a, c});
    clickWith(tool, r, {25, 25}, withMods(false, true));
    REQUIRE(r.selection.ids() == std::vector<NodeId>{c});

    r.options.wandFill = false;
    r.options.wandWidth = true;
    clickWith(tool, r, {25, 25});
    REQUIRE(r.selection.ids() == std::vector<NodeId>{a, c});
}

TEST_CASE("Direct Selection: a segment selects and drags its two ends", "[selecttools]")
{
    ToolRig r;
    const NodeId a = r.drawing.addShape(testRect(0, 0, 100, 100));
    DirectSelectTool tool;
    dragWith(tool, r, {50, 0}, {50, -20});
    REQUIRE(r.selection.anchors().size() == 2);
    const auto& anchors = r.drawing.find(a)->subpaths.front().anchors;
    REQUIRE(anchors[0].pos == Point{0, -20});
    REQUIRE(anchors[1].pos == Point{100, -20});
    REQUIRE(anchors[2].pos == Point{100, 100});

    clickWith(tool, r, {50, 100}, withMods(true));
    REQUIRE(r.selection.anchors().size() == 4);
    clickWith(tool, r, {50, 100}, withMods(true));
    REQUIRE(r.selection.anchors().size() == 2);
}
