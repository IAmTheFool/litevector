// History and the commands: apply / revert must be exact inverses (rule 17).

namespace
{
std::vector<Shape> sample()
{
    Shape a = testRect(0, 0, 10, 10), b = testRect(20, 20, 30, 30), c = testRect(40, 40, 50, 50);
    a.id = 1;
    b.id = 2;
    c.id = 3;
    b.style.fill.reset();
    return {a, b, c};
}
Page samplePage()
{
    Page p;
    p.shapes = sample();
    p.width = 100;
    p.height = 80;
    return p;
}
bool samePage(const Page& a, const Page& b) { return a.shapes == b.shapes && a.width == b.width && a.height == b.height; }
} // namespace

TEST_CASE("Every command's revert undoes its apply exactly, and apply again redoes it", "[history][commands]")
{
    Shape extra = testRect(60, 60, 70, 70);
    extra.id = 9;
    Shape moved = sample()[1];
    moved.subpaths = {transformed(moved.subpaths.front(), Affine::translation({5, 5}))};

    std::vector<std::unique_ptr<Command>> all;
    all.push_back(std::make_unique<AddShapesCommand>(std::vector<Shape>{extra}));
    all.push_back(std::make_unique<RemoveShapesCommand>(std::vector<ShapeId>{1, 3}));
    all.push_back(std::make_unique<RemoveShapesCommand>(std::vector<ShapeId>{1, 2, 3}));
    all.push_back(std::make_unique<ModifyShapesCommand>(std::vector<ModifyShapesCommand::Change>{{sample()[1], moved}}));
    all.push_back(std::make_unique<ReorderCommand>(std::vector<ShapeId>{1, 2, 3}, std::vector<ShapeId>{3, 1, 2}));
    all.push_back(std::make_unique<ResizeCommand>(100, 80, 640, 480));

    for (auto& cmd : all)
    {
        Page page = samplePage();
        cmd->apply(page);
        const Page after = page;
        REQUIRE_FALSE(samePage(page, samplePage()));
        cmd->revert(page);
        REQUIRE(samePage(page, samplePage()));
        cmd->apply(page);
        REQUIRE(samePage(page, after));
        cmd->revert(page);
        REQUIRE(samePage(page, samplePage()));
    }
}

TEST_CASE("RemoveShapesCommand restores the original order around the survivors", "[history][commands]")
{
    Page page = samplePage();
    RemoveShapesCommand cmd({2});
    cmd.apply(page);
    REQUIRE(page.shapes.size() == 2);
    // Something added on top meanwhile would be undone first (undo is a stack), so
    // the page seen by revert is the one apply left.
    cmd.revert(page);
    REQUIRE(page.shapes[1].id == 2);
}

TEST_CASE("ModifyShapesCommand finds shapes by id even after they were reordered", "[history][commands]")
{
    Page page = samplePage();
    Shape moved = page.shapes[0];
    moved.style.strokeWidth = 8;
    ModifyShapesCommand cmd({{page.shapes[0], moved}});
    std::swap(page.shapes[0], page.shapes[2]);
    cmd.apply(page);
    REQUIRE(page.shapes[2].style.strokeWidth == 8.0f);
    REQUIRE(page.shapes[0].style.strokeWidth == 2.0f);
}

TEST_CASE("History runs undo and redo in order and discards redo on a new edit", "[history]")
{
    Page page = samplePage();
    History h;
    REQUIRE_FALSE(h.canUndo());
    h.execute(page, std::make_unique<ResizeCommand>(100, 80, 10, 10));
    h.execute(page, std::make_unique<ResizeCommand>(10, 10, 20, 20));
    REQUIRE(h.undoSteps() == 2);
    h.undo(page);
    REQUIRE(page.width == 10);
    REQUIRE(h.canRedo());
    h.execute(page, std::make_unique<ResizeCommand>(10, 10, 30, 30));
    REQUIRE_FALSE(h.canRedo());
    REQUIRE(h.undoSteps() == 2);
    h.reset();
    REQUIRE_FALSE(h.canUndo());
    REQUIRE_FALSE(h.canRedo());
    REQUIRE_FALSE(h.undo(page));
    REQUIRE_FALSE(h.redo(page));
}

TEST_CASE("History keeps at most kMaxSteps undo steps, dropping the oldest", "[history]")
{
    Drawing d;
    const std::size_t n = History::kMaxSteps + 25;
    for (std::size_t i = 0; i < n; ++i)
        d.addShape(testRect(0, 0, 1, 1));
    std::size_t undone = 0;
    while (d.undo())
        ++undone;
    REQUIRE(undone == History::kMaxSteps);
    REQUIRE(d.shapes().size() == 25); // the oldest steps fell off, their shapes stay
}

TEST_CASE("History moves but does not copy", "[history]")
{
    static_assert(!std::is_copy_constructible_v<History>);
    static_assert(!std::is_copy_constructible_v<Drawing>);
    static_assert(std::is_nothrow_move_constructible_v<History>);
    Drawing a;
    a.addShape(testRect(0, 0, 1, 1));
    Drawing b = std::move(a);
    REQUIRE(b.canUndo());
}
