// The registry and the shape tools: rectangle, ellipse, line, polygon, star, hand.

TEST_CASE("The tool table has one row per tool, in enum order, with distinct letters", "[tools]")
{
    REQUIRE(kToolCount == 16);
    REQUIRE(kAllTools.size() == kToolCount);
    for (std::size_t i = 0; i < kToolCount; ++i)
    {
        REQUIRE(kAllTools[i] == kToolInfos[i].id);
        REQUIRE(std::string(toolName(kAllTools[i])).size() > 0);
        REQUIRE(toolKey(kAllTools[i]) == kToolInfos[i].key);
    }
    REQUIRE(std::string(toolName(ToolId::Count)).empty());
    REQUIRE(toolKey(ToolId::Count) == '\0');
    REQUIRE(toolKey(ToolId::Select) == 'V');
    REQUIRE(toolKey(ToolId::DirectSelect) == 'A');
    REQUIRE(toolKey(ToolId::Pen) == 'P');
}

TEST_CASE("ToolSet keeps one instance of every tool; only the hand pans", "[tools]")
{
    ToolSet set;
    for (ToolId id : kAllTools)
        REQUIRE(&set.get(id) == &set.get(id));
    REQUIRE(&set.get(ToolId::Rect) != &set.get(ToolId::Ellipse));
    for (ToolId id : kAllTools)
        REQUIRE(set.get(id).pansView() == (id == ToolId::Hand));
}

TEST_CASE("RectTool makes a closed four-corner shape, selected, in the current style", "[tools][shape]")
{
    ToolRig rig;
    rig.style.fill = Rgba8{1, 2, 3, 255};
    RectTool tool;
    dragWith(tool, rig, {10, 20}, {110, 70});
    REQUIRE(rig.drawing.shapes().size() == 1);
    const Shape& s = rig.drawing.shapes()[0];
    REQUIRE(s.subpaths.front().closed);
    REQUIRE(s.subpaths.front().anchors.size() == 4);
    REQUIRE(must(pathBounds(s.subpaths.front())) == Bounds{10, 20, 110, 70});
    REQUIRE(s.style == rig.style);
    REQUIRE(rig.selection.ids() == std::vector<NodeId>{s.id});
    rig.drawing.undo();
    REQUIRE(rig.drawing.shapes().empty()); // one step
}

TEST_CASE("A shape tool ignores a drag that is too small", "[tools][shape]")
{
    ToolRig rig;
    RectTool rect;
    EllipseTool ell;
    clickWith(rect, rig, {10, 10});
    dragWith(rect, rig, {10, 10}, {11, 11});
    dragWith(ell, rig, {10, 10}, {10, 200}); // no width
    REQUIRE(rig.drawing.shapes().empty());
    rig.px = 0.1; // zoomed far out: 3 screen units are 30 document units
    dragWith(rect, rig, {0, 0}, {20, 20});
    REQUIRE(rig.drawing.shapes().empty());
    dragWith(rect, rig, {0, 0}, {40, 40});
    REQUIRE(rig.drawing.shapes().size() == 1);
}

TEST_CASE("Shift makes a square and Alt draws from the centre", "[tools][shape]")
{
    ToolRig rig;
    RectTool tool;
    dragWith(tool, rig, {0, 0}, {100, 40}, withMods(true));
    REQUIRE(must(pathBounds(rig.drawing.shapes()[0].subpaths.front())) == Bounds{0, 0, 100, 100});
    dragWith(tool, rig, {50, 50}, {70, 60}, withMods(false, true));
    REQUIRE(must(pathBounds(rig.drawing.shapes()[1].subpaths.front())) == Bounds{30, 40, 70, 60});
}

TEST_CASE("EllipseTool makes four smooth anchors", "[tools][shape]")
{
    ToolRig rig;
    EllipseTool tool;
    dragWith(tool, rig, {0, 0}, {80, 40});
    const Path& p = rig.drawing.shapes()[0].subpaths.front();
    REQUIRE(p.anchors.size() == 4);
    REQUIRE(p.anchors[0].smooth);
    REQUIRE(near(must(pathBounds(p)).width(), 80.0, 0.01));
}

TEST_CASE("LineTool makes an unfilled stroked line, even from a style with no stroke", "[tools][shape]")
{
    ToolRig rig;
    rig.style.stroke.reset();
    LineTool tool;
    dragWith(tool, rig, {0, 0}, {50, 3});
    const Shape& s = rig.drawing.shapes()[0];
    REQUIRE_FALSE(s.subpaths.front().closed);
    REQUIRE(s.subpaths.front().anchors.size() == 2);
    REQUIRE_FALSE(s.style.fill.has_value());
    REQUIRE(s.style.stroke == kDefaultLineColor);
    dragWith(tool, rig, {0, 0}, {50, 3}, withMods(true)); // Shift: horizontal
    REQUIRE(rig.drawing.shapes()[1].subpaths.front().anchors[1].pos.y == 0.0);
    dragWith(tool, rig, {10, 10}, {20, 10}, withMods(false, true)); // Alt: from the middle
    REQUIRE(rig.drawing.shapes()[2].subpaths.front().anchors[0].pos == Point{0, 10});
}

TEST_CASE("PolygonTool and StarTool draw from the centre, upright with Shift", "[tools][shape]")
{
    ToolRig rig;
    PolygonTool poly;
    StarTool star;
    dragWith(poly, rig, {100, 100}, {130, 100});
    const Path& p = rig.drawing.shapes()[0].subpaths.front();
    REQUIRE(p.anchors.size() == static_cast<std::size_t>(ToolOptions{}.polygonSides));
    REQUIRE(near(p.anchors[0].pos.x, 130.0, 1e-3)); // the first corner is where the pointer went
    dragWith(star, rig, {100, 100}, {130, 100}, withMods(true));
    const Path& s = rig.drawing.shapes()[1].subpaths.front();
    REQUIRE(s.anchors.size() == static_cast<std::size_t>(2 * ToolOptions{}.starPoints));
    REQUIRE(near(s.anchors[0].pos.x, 100.0, 1e-3)); // upright: the first tip points up
    REQUIRE(near(s.anchors[0].pos.y, 70.0, 1e-3));
    REQUIRE(near(length(s.anchors[1].pos - Point{100, 100}), 30.0 * ToolOptions{}.starInnerPercent / 100.0, 1e-3));
}

TEST_CASE("A shape tool shows a live preview that follows the pointer and goes away", "[tools][shape]")
{
    ToolRig rig;
    RectTool tool;
    ToolContext c = rig.ctx();
    ToolOverlay o;
    tool.overlay(o);
    REQUIRE_FALSE(o.shape.has_value());
    const unsigned r0 = tool.previewRevision();
    tool.pointerDown(c, {0, 0}, PointerInfo{});
    tool.pointerMove(c, {40, 30}, PointerInfo{});
    REQUIRE(tool.previewRevision() != r0);
    tool.overlay(o);
    REQUIRE(o.shape.has_value());
    REQUIRE(must(pathBounds(must(o.shape).subpaths.front())) == Bounds{0, 0, 40, 30});
    REQUIRE(rig.drawing.shapes().empty()); // the document is untouched until release
    tool.pointerUp(c, {40, 30}, PointerInfo{});
    ToolOverlay gone;
    tool.overlay(gone);
    REQUIRE_FALSE(gone.shape.has_value());
}

TEST_CASE("Cancelling a shape gesture adds nothing", "[tools][shape]")
{
    ToolRig rig;
    EllipseTool tool;
    ToolContext c = rig.ctx();
    tool.pointerDown(c, {0, 0}, PointerInfo{});
    tool.pointerMove(c, {50, 50}, PointerInfo{});
    tool.cancel(c);
    REQUIRE(rig.drawing.shapes().empty());
    ToolOverlay o;
    tool.overlay(o);
    REQUIRE_FALSE(o.shape.has_value());
    tool.pointerUp(c, {50, 50}, PointerInfo{}); // a stray release after cancel: harmless
    REQUIRE(rig.drawing.shapes().empty());
}

TEST_CASE("The shape's style is the one at the press, not at the release", "[tools][shape]")
{
    ToolRig rig;
    RectTool tool;
    ToolContext c = rig.ctx();
    tool.pointerDown(c, {0, 0}, PointerInfo{});
    rig.style.strokeWidth = 40; // changed mid-gesture
    tool.pointerUp(c, {50, 50}, PointerInfo{});
    REQUIRE(rig.drawing.shapes()[0].style.strokeWidth == 2.0f);
}

TEST_CASE("HandTool never changes the document", "[tools]")
{
    ToolRig rig;
    HandTool tool;
    dragWith(tool, rig, {0, 0}, {50, 50});
    REQUIRE(rig.drawing.shapes().empty());
    REQUIRE(rig.selection.empty());
}
