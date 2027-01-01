// Select Same, Select Inverse and saved selections.

namespace
{
NodeId addFilled(Drawing& d, double x, Rgba8 fill)
{
    Shape s = testRect(x, 0, x + 50, 50);
    s.style.fill = Paint{fill};
    return d.addShape(s);
}
} // namespace

TEST_CASE("Select Same takes what matches any selected shape", "[selectsame]")
{
    AppState s;
    const NodeId a = addFilled(s.drawing, 0, {200, 0, 0, 255});
    const NodeId b = addFilled(s.drawing, 100, {200, 0, 0, 255});
    const NodeId c = addFilled(s.drawing, 200, {201, 0, 0, 255});
    s.selection.only(a);
    selectcmd::same(s, selops::SameBy::Fill);
    REQUIRE(s.selection.ids() == std::vector<NodeId>{a, b});
    selectcmd::same(s, selops::SameBy::StrokeWidth);
    REQUIRE(s.selection.ids() == std::vector<NodeId>{a, b, c});
}

TEST_CASE("Select Inverse keeps a group whole unless part of it was selected", "[selectsame]")
{
    AppState s;
    const NodeId a = addFilled(s.drawing, 0, {});
    const NodeId b = addFilled(s.drawing, 100, {});
    const NodeId c = addFilled(s.drawing, 200, {});
    Selection both = selectionOf({a, b});
    const NodeId g = selops::group(s.drawing, both);
    s.selection.only(c);
    selectcmd::inverse(s);
    REQUIRE(s.selection.ids() == std::vector<NodeId>{g});
    s.selection.only(a);
    selectcmd::inverse(s);
    REQUIRE(s.selection.count() == 2);
    REQUIRE(s.selection.has(b));
    REQUIRE(s.selection.has(c));
}

TEST_CASE("Saved selections: save, recall, replace, delete, undo", "[selectsame]")
{
    AppState s;
    const NodeId a = addFilled(s.drawing, 0, {});
    const NodeId b = addFilled(s.drawing, 100, {});
    s.selection.only(a);
    REQUIRE_FALSE(selectcmd::save(s, "  "));
    REQUIRE(selectcmd::save(s, "left"));
    s.selection.only(b);
    REQUIRE(selectcmd::save(s, "left"));
    REQUIRE(selectcmd::saved(s).size() == 1);
    s.selection.clear();
    selectcmd::recall(s, 0);
    REQUIRE(s.selection.ids() == std::vector<NodeId>{b});
    REQUIRE(selectcmd::removeCurrent(s));
    REQUIRE(selectcmd::saved(s).empty());
    s.undo();
    REQUIRE(selectcmd::saved(s).size() == 1);
}

TEST_CASE("Saved selections survive a save and load, whatever the ids were", "[selectsame]")
{
    AppState s;
    const NodeId gone = addFilled(s.drawing, 0, {});
    const NodeId a = addFilled(s.drawing, 100, {});
    const NodeId b = addFilled(s.drawing, 200, {});
    Selection both = selectionOf({a, b});
    const NodeId g = selops::group(s.drawing, both);
    s.selection.set({gone, g});
    REQUIRE(selectcmd::save(s, "two words"));
    s.selection.only(gone);
    editcmd::deleteSelection(s);

    std::stringstream file;
    litevector::write(file, s.drawing);
    Drawing back;
    REQUIRE(litevector::read(file, back));
    const auto& sets = back.document().savedSelections;
    REQUIRE(sets.size() == 1);
    CHECK(sets[0].name == "two words");
    REQUIRE(sets[0].ids.size() == 1);
    CHECK(editableShapesUnder(back.document(), sets[0].ids[0]).size() == 2);
}

TEST_CASE("A saved selection that names no such node is refused", "[selectsame]")
{
    Drawing d;
    d.addShape(testRect(0, 0, 10, 10));
    std::stringstream file;
    litevector::write(file, d);
    std::stringstream bad(file.str() + "N 1\n1 x 1 99\n");
    Drawing back;
    REQUIRE_FALSE(litevector::read(bad, back));
}
