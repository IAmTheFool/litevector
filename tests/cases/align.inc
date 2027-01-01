// Align to a target, distribute, distribute spacing and the key object.

namespace
{
// Three boxes: 0..10, 20..50 and 90..100 across, each 10 tall, 0, 30 and 40 down.
struct AlignRig
{
    AppState s;
    std::vector<NodeId> ids =
        s.drawing.addShapes({testRect(0, 0, 10, 10), testRect(20, 30, 50, 40), testRect(90, 40, 100, 50)});
    AlignRig() { s.selection.set(ids); }
    Bounds box(std::size_t i) const { return must(pathsBounds(s.drawing.find(ids[i])->subpaths)); }
    std::vector<double> lefts() const { return {box(0).x0, box(1).x0, box(2).x0}; }
    std::vector<double> tops() const { return {box(0).y0, box(1).y0, box(2).y0}; }
};
using Positions = std::vector<double>;
} // namespace

TEST_CASE("Distribute spacing: a typed gap is exact", "[ops][align]")
{
    AlignRig r;
    aligncmd::setSpacing(r.s, 5);
    REQUIRE_FALSE(r.s.align.autoSpacing);
    aligncmd::distributeSpacing(r.s, Axis::Horizontal);
    CHECK(r.lefts() == Positions{0, 15, 50});
    CHECK(r.tops() == Positions{0, 30, 40});
    r.s.undo();
    CHECK(r.lefts() == Positions{0, 20, 90});
    CHECK_FALSE(r.s.drawing.find(r.ids[0]) == nullptr);

    aligncmd::setSpacing(r.s, -2);
    aligncmd::distributeSpacing(r.s, Axis::Vertical);
    CHECK(r.tops() == Positions{0, 8, 16});
}

TEST_CASE("Distribute spacing: Auto shares out the room between the ends", "[ops][align]")
{
    AlignRig r;
    aligncmd::distributeSpacing(r.s, Axis::Horizontal);
    CHECK(r.lefts() == Positions{0, 35, 90}); // two gaps of 25
}

TEST_CASE("Distribute objects spaces the chosen side or centre evenly", "[ops][align]")
{
    AlignRig r;
    aligncmd::distribute(r.s, Alignment::Left);
    CHECK(r.lefts() == Positions{0, 45, 90});
    r.s.undo();
    aligncmd::distribute(r.s, Alignment::HCenter);
    CHECK(r.lefts() == Positions{0, 35, 90});
    r.s.undo();
    aligncmd::distribute(r.s, Alignment::Bottom);
    CHECK(r.tops() == Positions{0, 20, 40});
}

TEST_CASE("Align and distribute to the artboard", "[ops][align][artboard]")
{
    AlignRig r;
    const Bounds board = artboardBounds(r.s.currentArtboard());
    aligncmd::setAlignTo(r.s, AlignTo::Artboard);
    aligncmd::align(r.s, Alignment::Left);
    CHECK(r.lefts() == Positions{board.x0, board.x0, board.x0});
    r.s.undo();
    aligncmd::distribute(r.s, Alignment::HCenter);
    CHECK(r.box(0).x0 == board.x0);
    CHECK(r.box(2).x1 == board.x1);
    r.s.undo();
    aligncmd::setSpacing(r.s, 10);
    aligncmd::distributeSpacing(r.s, Axis::Horizontal);
    CHECK(r.lefts() == Positions{board.x0, board.x0 + 20, board.x0 + 60});
}

TEST_CASE("The key object stays put", "[ops][align]")
{
    AlignRig r;
    aligncmd::setAlignTo(r.s, AlignTo::Key);
    CHECK(r.s.selection.key() == r.ids[2]); // the front one to start with
    r.s.selection.setKey(r.ids[1]);

    aligncmd::align(r.s, Alignment::Left);
    CHECK(r.lefts() == Positions{20, 20, 20});
    r.s.undo();
    aligncmd::setSpacing(r.s, 4);
    aligncmd::distributeSpacing(r.s, Axis::Horizontal);
    CHECK(r.lefts() == Positions{6, 20, 54});
    r.s.undo();
    aligncmd::distribute(r.s, Alignment::Left);
    CHECK(r.box(1).x0 == 20.0);
    CHECK(r.box(1).x0 - r.box(0).x0 == r.box(2).x0 - r.box(1).x0);

    aligncmd::setAlignTo(r.s, AlignTo::Selection);
    CHECK(r.s.selection.key() == 0);
}

TEST_CASE("Without a key object nothing moves", "[ops][align]")
{
    AlignRig r;
    r.s.align.to = AlignTo::Key;
    CHECK_FALSE(aligncmd::canAlign(r.s));
    CHECK_FALSE(aligncmd::canDistribute(r.s));
    CHECK_FALSE(aligncmd::canDistributeSpacing(r.s));
    const unsigned revision = r.s.drawing.revision();
    aligncmd::align(r.s, Alignment::Left);
    aligncmd::distribute(r.s, Alignment::Left);
    aligncmd::distributeSpacing(r.s, Axis::Horizontal);
    CHECK(r.s.drawing.revision() == revision);
}

TEST_CASE("The key object is forgotten when it leaves the selection", "[selection][align]")
{
    AlignRig r;
    Selection& sel = r.s.selection;
    sel.setKey(r.ids[1]);
    sel.toggle(r.ids[0]);
    CHECK(sel.key() == r.ids[1]);
    sel.toggle(r.ids[2]); // it is the only one left
    CHECK(sel.key() == 0);
    sel.set(r.ids);
    sel.setKey(r.ids[1]);
    sel.set({r.ids[0], r.ids[2]});
    CHECK(sel.key() == 0);
    sel.setKey(r.ids[1]); // not selected
    CHECK(sel.key() == 0);
}

TEST_CASE("Select tool: a click picks the key object only while aligning to it", "[select][align]")
{
    AlignRig r;
    const auto click = [&r](Point p)
    {
        ToolContext ctx = r.s.toolContext();
        r.s.currentTool().pointerDown(ctx, p, {});
        r.s.currentTool().pointerUp(ctx, p, {});
    };
    r.s.style = {};
    aligncmd::setAlignTo(r.s, AlignTo::Key);
    click({35, 35}); // inside the middle box
    CHECK(r.s.selection.key() == r.ids[1]);
    CHECK(r.s.selection.count() == 3);

    aligncmd::setAlignTo(r.s, AlignTo::Selection);
    click({35, 35});
    CHECK(r.s.selection.ids() == std::vector<NodeId>{r.ids[1]});
}
