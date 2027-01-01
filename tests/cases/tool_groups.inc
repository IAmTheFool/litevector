// Tool groups and Shift shortcuts, the context menu's rows and place, the right
// click's selection, and the cursors.

TEST_CASE("tool groups partition the tools and a slot remembers its last tool", "[tools][groups]")
{
    std::size_t total = 0;
    for (std::size_t g = 0; g < kToolGroupCount; ++g)
    {
        const auto tools = groupTools(static_cast<ToolGroup>(g));
        CHECK_FALSE(tools.empty());
        total += tools.size();
    }
    CHECK(total == kToolCount);
    CHECK(kToolGroupCount < kToolCount);

    AppState state;
    CHECK(state.shownTool(ToolGroup::Shape) == ToolId::Rect);
    state.selectTool(ToolId::Star);
    CHECK(state.shownTool(ToolGroup::Shape) == ToolId::Star);
    state.selectTool(ToolId::Select);
    CHECK(state.shownTool(ToolGroup::Shape) == ToolId::Star);
    CHECK(state.shownTool(ToolGroup::Pen) == ToolId::Pen);
}

TEST_CASE("a letter with and without Shift are two shortcuts", "[tools][groups]")
{
    auto rows = kToolInfos;
    rows[1].key = rows[0].key;
    CHECK_FALSE(tool_detail::keysValidAndUnique(rows));
    rows[1].shift = true;
    CHECK(tool_detail::keysValidAndUnique(rows));
    CHECK(toolShortcut(ToolId::Pen) == "P");
}

TEST_CASE("popup rows hide unusable items and spare separators", "[popup]")
{
    const std::vector<bool> separator{true, false, true, false, true, false, true};
    CHECK(popupRows(separator, {false, true, false, false, false, true, false}) ==
          std::vector<bool>{false, true, false, false, true, true, false});
    CHECK(popupRows(separator, std::vector<bool>(7, false)) == std::vector<bool>(7, false));
}

TEST_CASE("a popup stays inside the window", "[popup]")
{
    CHECK(placePopup(10, 20, 100, 200, 800, 600).x == 10);
    CHECK(placePopup(750, 500, 100, 200, 800, 600).x == 700);
    CHECK(placePopup(750, 500, 100, 200, 800, 600).y == 400);
    CHECK(placePopup(5, 5, 100, 700, 800, 600).y == 0);
}

TEST_CASE("a right click selects what is under it and keeps a selection it is on", "[popup][app]")
{
    AppState state;
    const NodeId a = state.drawing.addShape(testRect(10, 10, 40, 40));
    const NodeId b = state.drawing.addShape(testRect(100, 10, 140, 40));

    contextcmd::prepare(state, {20, 20});
    CHECK(state.selection.ids() == std::vector<NodeId>{a});
    state.selection.set({a, b});
    contextcmd::prepare(state, {110, 20});
    CHECK(state.selection.ids().size() == 2);
    contextcmd::prepare(state, {400, 400});
    CHECK(state.selection.ids().size() == 2);
    state.selection.only(a);
    contextcmd::prepare(state, {110, 20});
    CHECK(state.selection.ids() == std::vector<NodeId>{b});
}

TEST_CASE("every tool has its own cursor", "[tools][cursor]")
{
    std::vector<std::vector<std::uint8_t>> seen;
    for (ToolId id : kAllTools)
    {
        const CursorPixels c = cursorPixels(id, 1.0);
        if (!isDrawnCursor(cursorArt(id).kind))
        {
            CHECK(c.size == 0);
            continue;
        }
        REQUIRE(c.size == 32);
        REQUIRE(c.rgba.size() == std::size_t{32} * 32 * 4);
        CHECK(c.rgba[static_cast<std::size_t>(c.hotY * c.size + c.hotX) * 4 + 3] > 200); // the hot spot is marked
        CHECK(std::find(seen.begin(), seen.end(), c.rgba) == seen.end());
        seen.push_back(c.rgba);
        CHECK(cursorPixels(id, 2.0).size == 64);
    }
}
