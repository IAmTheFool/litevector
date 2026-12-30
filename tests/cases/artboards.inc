// Multiple artboards: core/document/artboard_ops.hpp, the Artboard tool, the
// view over them and export of each.

namespace
{
void drag(AppState& s, Point from, Point to, bool shift = false)
{
    ArtboardTool tool;
    ToolContext ctx = s.toolContext();
    ctx.snap.enabled = false;
    PointerInfo info;
    info.mods.shift = shift;
    tool.pointerDown(ctx, from, info);
    tool.pointerMove(ctx, to, info);
    tool.pointerUp(ctx, to, info);
}

const std::vector<Artboard>& boards(const AppState& s) { return s.drawing.document().artboards; }
} // namespace

TEST_CASE("Artboards: add, rename, delete and step, each undoable", "[artboard]")
{
    AppState s;
    artboardcmd::add(s);
    REQUIRE(boards(s).size() == 2);
    REQUIRE(boards(s)[1].name == "Artboard 2");
    REQUIRE(boards(s)[1].x == boards(s)[0].width + 40);
    REQUIRE(s.activeArtboard() == 1);

    artboardcmd::rename(s, "Icon");
    REQUIRE(boards(s)[1].name == "Icon");
    artboardcmd::rename(s, ""); // not a name
    artboardcmd::rename(s, "a\nb");
    REQUIRE(boards(s)[1].name == "Icon");

    artboardcmd::step(s, 1);
    REQUIRE(s.activeArtboard() == 0);
    artboardcmd::step(s, -1);
    REQUIRE(s.activeArtboard() == 1);

    artboardcmd::remove(s);
    REQUIRE(boards(s).size() == 1);
    REQUIRE_FALSE(artboardcmd::canRemove(s));
    artboardcmd::remove(s);
    REQUIRE(boards(s).size() == 1);

    REQUIRE(s.undo()); // the delete
    REQUIRE(boards(s).size() == 2);
    REQUIRE(s.undo()); // the rename
    REQUIRE(s.undo()); // the add
    REQUIRE(boards(s).size() == 1);
    REQUIRE(s.activeArtboard() == 0); // held inside the list
}

TEST_CASE("Artboard tool: drag on empty canvas makes one", "[artboard][tool]")
{
    AppState s;
    s.newDocument(100, 100);
    drag(s, {300, 50}, {220, 10});
    REQUIRE(boards(s).size() == 2);
    REQUIRE(boards(s)[1] == Artboard{"Artboard 2", 220, 10, 80, 40});
    REQUIRE(s.activeArtboard() == 1);
    drag(s, {500, 0}, {520, 60}, true); // Shift: a square
    REQUIRE(boards(s)[2].width == 60);
    REQUIRE(boards(s)[2].height == 60);
    drag(s, {900, 900}, {901, 901}); // too small to be meant
    REQUIRE(boards(s).size() == 3);
}

TEST_CASE("Artboard tool: move, resize and choose", "[artboard][tool]")
{
    AppState s;
    s.newDocument(100, 100);
    s.drawing.addShape(testRect(10, 10, 20, 20));
    drag(s, {50, 50}, {70, 40});
    REQUIRE(boards(s)[0].x == 20);
    REQUIRE(boards(s)[0].y == -10);
    REQUIRE(s.drawing.shapes().front().subpaths.front().anchors.front().pos == Point{10, 10}); // art stays

    drag(s, {120, 90}, {150, 130}); // the bottom right handle
    REQUIRE(boards(s)[0] == Artboard{"Artboard 1", 20, -10, 130, 140});
    drag(s, {20, 60}, {500, 60}); // the left side cannot pass the right
    REQUIRE(boards(s)[0].width == 1);
    REQUIRE(s.undo());

    drag(s, {600, 600}, {700, 700});
    REQUIRE(s.activeArtboard() == 1);
    drag(s, {60, 60}, {60, 60}); // a click chooses, and records nothing
    REQUIRE(s.activeArtboard() == 0);
    REQUIRE(s.undo());
    REQUIRE(boards(s).size() == 1);
}

TEST_CASE("Artboard tool: Delete removes the artboard, not the art", "[artboard][tool]")
{
    AppState s;
    const NodeId id = s.drawing.addShape(testRect(10, 10, 20, 20));
    s.selection.set({id});
    artboardcmd::add(s);
    s.selectTool(ToolId::Artboard);
    REQUIRE(editcmd::canDelete(s));
    editcmd::deleteSelection(s);
    REQUIRE(boards(s).size() == 1);
    REQUIRE(s.drawing.shapes().size() == 1);
}

TEST_CASE("Artboards: the view covers them all and fits the active one", "[artboard][viewport]")
{
    Viewport vp{100, 100};
    vp.setViewSize(400, 400);
    vp.showArea(Bounds{-100, 0, 300, 100}, Bounds{200, 0, 300, 100});
    REQUIRE(vp.originX() == -100);
    // the whole focus is on screen (the scroll limits may keep it off centre)
    REQUIRE(vp.toDoc(0, 0).x <= 200);
    REQUIRE(vp.toDoc(400, 400).x >= 300);
    REQUIRE(vp.toDoc(0, 0).y <= 0);
    REQUIRE(vp.toDoc(400, 400).y >= 100);

    // what is on screen stays when the area grows on the left, once there is room to scroll
    vp.zoomAbout(8.0, 200, 200);
    const Point before = vp.toDoc(123, 77);
    vp.keepArea(Bounds{-500, -50, 300, 100});
    const Point after = vp.toDoc(123, 77);
    REQUIRE(after.x == Catch::Approx(before.x).margin(0.01));
    REQUIRE(after.y == Catch::Approx(before.y).margin(0.01));
}

TEST_CASE("Artboards: each exports on its own", "[artboard][raster]")
{
    Drawing d;
    d.reset(20, 20);
    d.setArtboards({Artboard{"A", 0, 0, 20, 20}, Artboard{"B", -50, 30, 10, 8}});
    Shape s = testRect(-50, 30, -45, 38); // the left half of B
    s.style.fill = Paint{Rgba8{255, 0, 0, 255}};
    s.style.stroke.reset();
    d.addShape(s);

    const auto a = raster::render(d.document(), {1.0, true, 0});
    const auto b = raster::render(d.document(), {2.0, true, 1});
    REQUIRE(a.has_value());
    REQUIRE(b.has_value());
    if (!a || !b)
        return;
    REQUIRE(a->width == 20);
    REQUIRE(std::all_of(a->rgba.begin(), a->rgba.end(), [](std::uint8_t v) { return v == 0; }));
    REQUIRE(b->width == 20);
    REQUIRE(b->height == 16);
    REQUIRE(pixelAt(*b, 5, 8) == Rgba{255, 0, 0, 255});
    REQUIRE(pixelAt(*b, 15, 8)[3] == 0);
    REQUIRE_FALSE(raster::render(d.document(), {1.0, true, 2}).has_value());

    std::ostringstream out;
    svg::write(out, d, 1);
    REQUIRE(out.str().find("width=\"10\" height=\"8\" viewBox=\"-50 30 10 8\"") != std::string::npos);
}

TEST_CASE("Artboards: the files of an export of all", "[artboard][png]")
{
    const auto files = artboardPaths("/a.b/icons.png", {"Big", "big", "a/b:c"});
    REQUIRE(files == std::vector<std::string>{"/a.b/icons-Big.png", "/a.b/icons-big 2.png", "/a.b/icons-a_b_c.png"});
    REQUIRE(artboardPaths("/a.b/icons", {"x"}).front() == "/a.b/icons-x.png");

    AppState s;
    artboardcmd::add(s);
    std::vector<std::string> written;
    exportAllPngAsync(s, "/x/p.png", {}, [&written](const std::string& path, const raster::Image&)
                      {
                          written.push_back(path);
                          return true;
                      });
    REQUIRE(written == std::vector<std::string>{"/x/p-Artboard 1.png", "/x/p-Artboard 2.png"});
    REQUIRE(s.notice.current() == "Exported 2 files");
    exportAllPngAsync(s, "/x/p.png", {}, [](const std::string&, const raster::Image&) { return false; });
    REQUIRE(s.notice.current() == "Export stopped after 0 files");
}

TEST_CASE("Artboards: saved, reopened and aligned to", "[artboard]")
{
    AppState s;
    artboardcmd::add(s);
    artboardcmd::rename(s, "Second page");
    std::stringstream file;
    litevector::write(file, s.drawing);
    Drawing back;
    REQUIRE(litevector::read(file, back));
    REQUIRE(back.document().artboards == boards(s));

    const NodeId id = s.drawing.addShape(testRect(0, 0, 10, 10));
    s.selection.set({id});
    editcmd::align(s, Alignment::Left);
    REQUIRE(s.drawing.shapes().front().subpaths.front().anchors.front().pos.x == boards(s)[1].x);
}
