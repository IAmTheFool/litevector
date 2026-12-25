// History and the commands: apply / revert must be exact inverses (rule 17).

namespace
{
// A document with three shapes in its layer, ids 1 to 3 (the root is 100 and the
// layer 101, so they do not clash), and a page of 100 by 80.
std::vector<Shape> sample()
{
    Shape a = testRect(0, 0, 10, 10), b = testRect(20, 20, 30, 30), c = testRect(40, 40, 50, 50);
    a.id = 1;
    b.id = 2;
    c.id = 3;
    b.style.fill.reset();
    return {a, b, c};
}
Document samplePage()
{
    Document d = makeDocument(100, 80, 100, 101);
    std::size_t at = 0;
    for (const Shape& s : sample())
        attachSubtree(d, 101, at++, Subtree{s.id, {}, s, {}});
    return d;
}
std::vector<NodeId> layerOrder(const Document& d) { return findNode(d, 101)->children; }
} // namespace

TEST_CASE("Every command's revert undoes its apply exactly, and apply again redoes it", "[history][commands]")
{
    Shape extra = testRect(60, 60, 70, 70);
    extra.id = 9;
    Shape moved = sample()[1];
    moved.subpaths = {transformed(moved.subpaths.front(), Affine::translation({5, 5}))};

    std::vector<std::unique_ptr<Command>> all;
    all.push_back(std::make_unique<InsertNodesCommand>(101, 3, std::vector<Subtree>{Subtree{9, {}, extra, {}}}));
    all.push_back(std::make_unique<InsertNodesCommand>(101, 1, std::vector<Subtree>{Subtree{9, {}, extra, {}}}));
    all.push_back(std::make_unique<RemoveNodesCommand>(std::vector<NodeId>{1, 3}));
    all.push_back(std::make_unique<RemoveNodesCommand>(std::vector<NodeId>{1, 2, 3}));
    all.push_back(std::make_unique<ModifyShapesCommand>(std::vector<ModifyShapesCommand::Change>{{sample()[1], moved}}));
    all.push_back(std::make_unique<ReorderChildrenCommand>(101, std::vector<NodeId>{1, 2, 3}, std::vector<NodeId>{3, 1, 2}));
    all.push_back(std::make_unique<MoveNodesCommand>(std::vector<MoveNodesCommand::Move>{{1, 101, 2}, {3, 101, 0}}));
    all.push_back(std::make_unique<ResizeCommand>(100, 80, 640, 480));
    {
        std::vector<std::unique_ptr<Command>> parts;
        parts.push_back(std::make_unique<InsertNodesCommand>(101, 3, std::vector<Subtree>{Subtree{20, {}, Group{}, {}}}));
        parts.push_back(std::make_unique<MoveNodesCommand>(std::vector<MoveNodesCommand::Move>{{1, 20, 0}, {2, 20, 1}}));
        all.push_back(std::make_unique<CompositeCommand>(std::move(parts)));
    }

    for (auto& cmd : all)
    {
        Document page = samplePage();
        cmd->apply(page);
        const Document after = page;
        REQUIRE_FALSE(page == samplePage());
        cmd->revert(page);
        REQUIRE(page == samplePage());
        cmd->apply(page);
        REQUIRE(page == after);
        cmd->revert(page);
        REQUIRE(page == samplePage());
    }
}

TEST_CASE("RemoveNodesCommand restores the original order around the survivors", "[history][commands]")
{
    Document page = samplePage();
    RemoveNodesCommand cmd({2});
    cmd.apply(page);
    REQUIRE(layerOrder(page) == std::vector<NodeId>{1, 3});
    // Something added on top meanwhile would be undone first (undo is a stack), so
    // the document seen by revert is the one apply left.
    cmd.revert(page);
    REQUIRE(layerOrder(page) == std::vector<NodeId>{1, 2, 3});
}

TEST_CASE("RemoveNodesCommand takes a group with what is in it, and brings it all back", "[history][commands]")
{
    Document page = samplePage();
    std::vector<std::unique_ptr<Command>> parts;
    parts.push_back(std::make_unique<InsertNodesCommand>(101, 3, std::vector<Subtree>{Subtree{20, {}, Group{}, {}}}));
    parts.push_back(std::make_unique<MoveNodesCommand>(std::vector<MoveNodesCommand::Move>{{1, 20, 0}, {2, 20, 1}}));
    CompositeCommand(std::move(parts)).apply(page);
    REQUIRE_FALSE(validateDocument(page).has_value());
    const Document grouped = page;
    RemoveNodesCommand cmd({20});
    cmd.apply(page);
    REQUIRE(layerOrder(page) == std::vector<NodeId>{3});
    REQUIRE(page.nodes.size() == 3); // the root, the layer and shape 3, and nothing of the group
    cmd.revert(page);
    REQUIRE(page == grouped);
}

TEST_CASE("MoveNodesCommand moves nodes in turn and puts them back in reverse", "[history][commands]")
{
    Document page = samplePage();
    MoveNodesCommand cmd({{1, 101, 2}, {2, 101, 2}});
    cmd.apply(page);
    REQUIRE(layerOrder(page) == std::vector<NodeId>{3, 1, 2}); // 1 to the top, then 2 to the top
    cmd.revert(page);
    REQUIRE(layerOrder(page) == std::vector<NodeId>{1, 2, 3});
}

TEST_CASE("ModifyShapesCommand finds shapes by id wherever they are", "[history][commands]")
{
    Document page = samplePage();
    Shape moved = *findShape(page, 1);
    moved.style.strokeWidth = 8;
    ModifyShapesCommand cmd({{*findShape(page, 1), moved}});
    std::swap(findNode(page, 101)->children.front(), findNode(page, 101)->children.back());
    cmd.apply(page);
    REQUIRE(findShape(page, 1)->style.strokeWidth == 8.0f);
    REQUIRE(findShape(page, 3)->style.strokeWidth == 2.0f);
}

TEST_CASE("History runs undo and redo in order and discards redo on a new edit", "[history]")
{
    Document page = samplePage();
    History h;
    REQUIRE_FALSE(h.canUndo());
    h.execute(page, std::make_unique<ResizeCommand>(100, 80, 10, 10));
    h.execute(page, std::make_unique<ResizeCommand>(10, 10, 20, 20));
    REQUIRE(h.undoSteps() == 2);
    h.undo(page);
    REQUIRE(page.width() == 10);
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
