// Object > Create Outlines.

TEST_CASE("Create Outlines: a group with a path per letter, in one step", "[text]")
{
    TextRig r;
    r.click({0, 100});
    r.type("ab c");
    r.state.finishTool();
    const Shape before = r.only();
    REQUIRE(editcmd::canCreateOutlines(r.state));
    editcmd::createOutlines(r.state);

    const auto& shapes = r.state.drawing.shapes();
    REQUIRE(shapes.size() == 3); // the space is no letter
    std::vector<Path> all;
    for (const Shape& s : shapes)
    {
        REQUIRE_FALSE(s.text.has_value());
        REQUIRE(s.style == before.style);
        all.insert(all.end(), s.subpaths.begin(), s.subpaths.end());
    }
    REQUIRE(all == before.subpaths); // nothing moved
    REQUIRE(r.state.selection.ids().size() == 1); // the group
    REQUIRE_FALSE(editcmd::canCreateOutlines(r.state));

    REQUIRE(r.state.undo());
    REQUIRE(r.state.drawing.shapes().size() == 1);
    REQUIRE(r.only() == before);
    REQUIRE(r.state.redo());
    REQUIRE(r.state.drawing.shapes().size() == 3);
}

TEST_CASE("Create Outlines: opacity goes to the group, and it keeps its place", "[text]")
{
    TextRig r;
    r.click({0, 100});
    r.type("ab");
    r.state.finishTool();
    Shape faded = r.only();
    faded.style.opacity = 0.5f;
    r.state.drawing.replaceShapes({faded});
    Shape top;
    top.subpaths = faded.subpaths;
    const NodeId above = r.state.drawing.addShape(top);
    r.state.selection.set({faded.id});
    editcmd::createOutlines(r.state);

    const auto& shapes = r.state.drawing.shapes();
    REQUIRE(shapes.size() == 3);
    REQUIRE(shapes[2].id == above); // still under it
    REQUIRE(shapes[0].style.opacity == 1.0f);
    const Node* group = findNode(r.state.drawing.document(), r.state.selection.ids()[0]);
    REQUIRE(group != nullptr);
    REQUIRE(std::get<Group>(group->content).opacity == 0.5f);
}

TEST_CASE("Create Outlines: without the fonts the look stays, as one path", "[text]")
{
    TextRig r;
    r.click({0, 100});
    r.type("abc");
    r.state.finishTool();
    const std::vector<Path> before = r.only().subpaths;
    r.state.fonts = nullptr;
    editcmd::createOutlines(r.state);
    REQUIRE(r.only().subpaths == before);
    REQUIRE_FALSE(r.only().text.has_value());
}

TEST_CASE("Create Outlines: frame text gives its letters, not its frame", "[text]")
{
    FrameRig r;
    r.drag({0, 0}, {100, 100});
    r.type("abc");
    r.state.finishTool();
    const DrawnPaths drawn = drawnPaths(r.only());
    const std::vector<Path> letters = drawn.get();
    editcmd::createOutlines(r.state);
    const auto& shapes = r.state.drawing.shapes();
    REQUIRE(shapes.size() == 3);
    for (std::size_t i = 0; i < shapes.size(); ++i)
        REQUIRE(shapes[i].subpaths == std::vector<Path>{letters[i]});
}
