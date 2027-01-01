// Transform Again, the transform dialogs, Transform Each and Alt-drag copies.

namespace
{
struct AgainRig
{
    AppState s;
    NodeId id = 0;
    AgainRig()
    {
        s.resetDocument(1000, 1000);
        id = s.drawing.addShape(testRect(90, 10, 110, 50));
        s.selection.only(id);
    }
    std::size_t count() const { return s.drawing.shapes().size(); }
    Bounds box() const { return valueOf(selops::selectionBounds(s.drawing, s.selection)); }
    std::array<std::string, xformcmd::kFields> typed(xformcmd::Command c)
    {
        s.transformCommand = c;
        return xformcmd::fields(s).text;
    }
};

bool sameBox(const Bounds& b, double x0, double y0, double x1, double y1)
{
    const auto near = [](double a, double e) { return std::fabs(a - e) < 1e-6; };
    return near(b.x0, x0) && near(b.y0, y0) && near(b.x1, x1) && near(b.y1, y1);
}
} // namespace

TEST_CASE("Rotate-copy then Transform Again builds a radial pattern", "[transform]")
{
    AgainRig r;
    auto t = r.typed(xformcmd::Command::Rotate);
    t[0] = "90";
    t[1] = "100";
    t[2] = "100";
    REQUIRE(xformcmd::confirm(r.s, t, true));
    REQUIRE(r.count() == 2);
    REQUIRE(sameBox(r.box(), 150, 90, 190, 110));
    xformcmd::again(r.s);
    REQUIRE(sameBox(r.box(), 90, 150, 110, 190));
    xformcmd::again(r.s);
    REQUIRE(sameBox(r.box(), 10, 90, 50, 110));
    REQUIRE(r.count() == 4);
    REQUIRE(r.s.undo()); // one step each
    REQUIRE(r.count() == 3);
}

TEST_CASE("Dialogs transform in place and refuse bad numbers", "[transform]")
{
    AgainRig r;
    auto t = r.typed(xformcmd::Command::Scale);
    t[0] = "0";
    REQUIRE_FALSE(xformcmd::confirm(r.s, t, false));
    t[0] = "200";
    t[1] = "abc";
    REQUIRE_FALSE(xformcmd::confirm(r.s, t, false));
    REQUIRE(sameBox(r.box(), 90, 10, 110, 50));
    t[1] = "50";
    REQUIRE(xformcmd::confirm(r.s, t, false)); // about the untouched center
    REQUIRE(r.count() == 1);
    REQUIRE(sameBox(r.box(), 80, 20, 120, 40));

    t = r.typed(xformcmd::Command::Move);
    t[0] = "5";
    t[1] = "-5";
    REQUIRE(xformcmd::confirm(r.s, t, false));
    REQUIRE(sameBox(r.box(), 85, 15, 125, 35));
}

TEST_CASE("Reflect and shear go the way they say", "[transform]")
{
    const Point flipped = xform::reflection({10, 0}, 90).apply({13, 4});
    REQUIRE(std::fabs(flipped.x - 7) < 1e-9);
    REQUIRE(std::fabs(flipped.y - 4) < 1e-9);
    const Affine lean = xform::shearing({0, 10}, 45, 0);
    REQUIRE(std::fabs(lean.apply({0, 0}).x - 10) < 1e-9); // the top goes right
    REQUIRE(std::fabs(lean.apply({3, 10}).x - 3) < 1e-9); // the axis stays
}

TEST_CASE("Transform Each works about every object's own point", "[transform]")
{
    AgainRig r;
    const NodeId other = r.s.drawing.addShape(testRect(300, 10, 320, 50));
    r.s.selection.set({r.id, other});
    auto t = r.typed(xformcmd::Command::Each);
    t[0] = "50";
    t[1] = "50";
    t[2] = "10";
    REQUIRE(xformcmd::confirm(r.s, t, false));
    REQUIRE(sameBox(valueOf(pathsBounds(r.s.drawing.find(r.id)->subpaths)), 105, 20, 115, 40));
    REQUIRE(sameBox(valueOf(pathsBounds(r.s.drawing.find(other)->subpaths)), 315, 20, 325, 40));
    xformcmd::again(r.s); // again about their new centers, not the first ones
    REQUIRE(sameBox(valueOf(pathsBounds(r.s.drawing.find(r.id)->subpaths)), 117.5, 25, 122.5, 35));
}

TEST_CASE("Alt-drag copies as one step, and Transform Again repeats it", "[transform]")
{
    for (const ToolId tool : {ToolId::Select, ToolId::GroupSelect})
    {
        AgainRig r;
        r.s.snapEnabled = false;
        r.s.selectTool(tool);
        PointerInfo alt;
        alt.mods.alt = true;
        ToolContext ctx = r.s.toolContext();
        Tool& t = r.s.currentTool();
        t.pointerDown(ctx, {100, 30}, alt);
        t.pointerMove(ctx, {160, 30}, alt);
        ToolOverlay o;
        t.overlay(o);
        REQUIRE(o.ghosts.size() == 1);
        REQUIRE(sameBox(r.box(), 90, 10, 110, 50)); // the original stays
        t.pointerUp(ctx, {160, 30}, alt);
        REQUIRE(r.count() == 2);
        REQUIRE(sameBox(r.box(), 150, 10, 170, 50));
        xformcmd::again(r.s);
        REQUIRE(sameBox(r.box(), 210, 10, 230, 50));
        REQUIRE(r.s.undo());
        REQUIRE(r.s.undo());
        REQUIRE(r.count() == 1);
    }
}

TEST_CASE("A cancelled Alt-drag copies nothing; a plain drag is remembered", "[transform]")
{
    AgainRig r;
    r.s.snapEnabled = false;
    PointerInfo alt;
    alt.mods.alt = true;
    ToolContext ctx = r.s.toolContext();
    Tool& t = r.s.currentTool();
    t.pointerDown(ctx, {100, 30}, alt);
    t.pointerMove(ctx, {160, 30}, alt);
    t.cancel(ctx);
    REQUIRE(r.count() == 1);
    REQUIRE_FALSE(r.s.lastTransform.has_value());

    t.pointerDown(ctx, {100, 30}, {});
    t.pointerMove(ctx, {100, 130}, {});
    t.pointerUp(ctx, {100, 130}, {});
    xformcmd::again(r.s);
    REQUIRE(r.count() == 1);
    REQUIRE(sameBox(r.box(), 90, 210, 110, 250));
}
