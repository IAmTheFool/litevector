// AppState: tools, undo and the selection, files and the view.

TEST_CASE("AppState starts on the selection tool with nothing selected", "[app]")
{
    AppState s;
    REQUIRE(s.activeTool == ToolId::Select);
    REQUIRE(s.selection.empty());
    REQUIRE_FALSE(s.dirty());
    REQUIRE_FALSE(s.outlineMode);
}

TEST_CASE("selectTool finishes the pen's open path", "[app][tools]")
{
    AppState s;
    s.selectTool(ToolId::Pen);
    ToolContext c = s.toolContext();
    PenTool& pen = static_cast<PenTool&>(s.currentTool());
    pen.pointerDown(c, {0, 0}, PointerInfo{});
    pen.pointerUp(c, {0, 0}, PointerInfo{});
    pen.pointerDown(c, {50, 50}, PointerInfo{});
    pen.pointerUp(c, {50, 50}, PointerInfo{});
    REQUIRE(s.drawing.shapes().empty());
    s.selectTool(ToolId::Select);
    REQUIRE(s.drawing.shapes().size() == 1);
    REQUIRE(s.selection.count() == 1);
    REQUIRE(s.activeTool == ToolId::Select);
}

TEST_CASE("selectTool to the same tool does not finish anything", "[app][tools]")
{
    AppState s;
    s.selectTool(ToolId::Pen);
    ToolContext c = s.toolContext();
    PenTool& pen = static_cast<PenTool&>(s.currentTool());
    pen.pointerDown(c, {0, 0}, PointerInfo{});
    pen.pointerUp(c, {0, 0}, PointerInfo{});
    pen.pointerDown(c, {50, 50}, PointerInfo{});
    pen.pointerUp(c, {50, 50}, PointerInfo{});
    s.selectTool(ToolId::Pen);
    REQUIRE(pen.path().anchors.size() == 2);
    s.finishTool(); // Enter
    REQUIRE(s.drawing.shapes().size() == 1);
}

TEST_CASE("toolContext carries the live zoom", "[app][tools]")
{
    AppState s;
    s.viewport.setViewSize(1000, 700);
    s.viewport.zoomAboutCenter(2.0);
    REQUIRE(s.toolContext().pxScale == s.viewport.pxScale());
}

TEST_CASE("undo and redo prune the selection of shapes that went away", "[app][undo]")
{
    AppState s;
    s.selection.only(s.drawing.addShape(testRect(0, 0, 5, 5)));
    REQUIRE(s.undo());
    REQUIRE(s.selection.empty());
    REQUIRE(s.redo());
    REQUIRE(s.drawing.shapes().size() == 1);
    REQUIRE_FALSE(s.redo());
}

TEST_CASE("undo of a page resize re-fits the view", "[app][undo]")
{
    AppState s;
    s.drawing.setSize(2000, 1000);
    s.syncViewportToDrawing();
    REQUIRE(s.viewport.docW() == 2000.0);
    s.undo();
    REQUIRE(s.viewport.docW() == 816.0);
}

TEST_CASE("New document clears the selection and the drawing", "[app][doc]")
{
    AppState s;
    s.selection.only(s.drawing.addShape(testRect(0, 0, 5, 5)));
    s.resetDocument(300, 200);
    REQUIRE(s.selection.empty());
    REQUIRE(s.drawing.shapes().empty());
    REQUIRE_FALSE(s.dirty());
}

TEST_CASE("Opening a file clears the selection", "[app][doc]")
{
    const std::string path = (std::filesystem::temp_directory_path() / "vector_test_open_sel.litevector").string();
    AppState a;
    a.drawing.addShape(testRect(0, 0, 5, 5));
    REQUIRE(a.saveFile(path));
    AppState b;
    b.selection.only(b.drawing.addShape(testRect(0, 0, 5, 5)));
    REQUIRE(b.openFile(path));
    REQUIRE(b.selection.empty());
    REQUIRE(b.drawing.shapes().size() == 1);
    std::filesystem::remove(path);
}

TEST_CASE("The status line counts shapes and selected shapes", "[app][status]")
{
    AppState s;
    REQUIRE(statusText(s).find("0 shapes") != std::string::npos);
    const auto ids = s.drawing.addShapes({testRect(0, 0, 1, 1), testRect(1, 1, 2, 2)});
    REQUIRE(statusText(s).find("2 shapes") != std::string::npos);
    REQUIRE(statusText(s).find("selected") == std::string::npos);
    s.selection.only(ids[0]);
    REQUIRE(statusText(s).find("(1 selected)") != std::string::npos);
    s.drawing.undo();
    s.drawing.undo();
    s.drawing.addShape(testRect(0, 0, 1, 1));
    REQUIRE(statusText(s).find("1 shape") != std::string::npos);
    REQUIRE(statusText(s).find("selected") == std::string::npos); // the stale id counts for nothing
}

TEST_CASE("The tool context follows outline view", "[app][tools][outline]")
{
    AppState s;
    REQUIRE_FALSE(s.toolContext().outlineView);
    REQUIRE(s.toolContext().hitMode() == HitMode::Painted);
    s.outlineMode = true;
    REQUIRE(s.toolContext().outlineView);
    REQUIRE(s.toolContext().hitMode() == HitMode::Outline);
}
