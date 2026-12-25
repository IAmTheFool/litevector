// The Edit and Object menu commands.

namespace
{
struct EditRig
{
    AppState s;
    std::vector<NodeId> ids;
    EditRig() { ids = s.drawing.addShapes({testRect(0, 0, 10, 10), testRect(40, 40, 60, 60), testRect(100, 0, 110, 10)}); }
};
} // namespace

TEST_CASE("Select all and deselect", "[edit]")
{
    EditRig r;
    editcmd::selectAll(r.s);
    REQUIRE(r.s.selection.count() == 3);
    REQUIRE(editcmd::hasSelection(r.s));
    editcmd::deselect(r.s);
    REQUIRE_FALSE(editcmd::hasSelection(r.s));
}

TEST_CASE("Delete removes selected shapes, or selected anchors with the Direct Selection tool", "[edit]")
{
    EditRig r;
    r.s.selection.only(r.ids[0]);
    editcmd::deleteSelection(r.s);
    REQUIRE(r.s.drawing.shapes().size() == 2);

    r.s.selectTool(ToolId::DirectSelect);
    r.s.selection.addAnchor({r.ids[1], 0, 0});
    editcmd::deleteSelection(r.s);
    REQUIRE(r.s.drawing.shapes().size() == 2); // the shape stays
    REQUIRE(r.s.drawing.find(r.ids[1])->subpaths.front().anchors.size() == 3);

    r.s.selection.only(r.ids[1]); // shape selected, no anchors: delete the shape
    editcmd::deleteSelection(r.s);
    REQUIRE(r.s.drawing.find(r.ids[1]) == nullptr);
}

TEST_CASE("Copy, paste and paste in place", "[edit][clipboard]")
{
    EditRig r;
    REQUIRE_FALSE(editcmd::canPaste(r.s));
    r.s.selection.only(r.ids[0]);
    editcmd::copy(r.s);
    REQUIRE(editcmd::canPaste(r.s));
    editcmd::paste(r.s);
    REQUIRE(r.s.drawing.shapes().size() == 4);
    REQUIRE(r.s.drawing.shapes().back().subpaths.front().anchors[0].pos == Point{clipops::kPasteOffset, clipops::kPasteOffset});
    editcmd::pasteInPlace(r.s);
    REQUIRE(r.s.drawing.shapes().back().subpaths.front().anchors[0].pos == Point{0, 0});
    REQUIRE(r.s.selection.count() == 1);
}

TEST_CASE("Cut removes and keeps; copy with nothing selected keeps the old clipboard", "[edit][clipboard]")
{
    EditRig r;
    r.s.selection.only(r.ids[2]);
    editcmd::cut(r.s);
    REQUIRE(r.s.drawing.shapes().size() == 2);
    REQUIRE(r.s.clipboard.items.size() == 1);
    r.s.selection.clear();
    editcmd::copy(r.s);
    REQUIRE(r.s.clipboard.items.size() == 1);
    editcmd::pasteInPlace(r.s);
    REQUIRE(r.s.drawing.shapes().size() == 3);
}

TEST_CASE("The clipboard survives New", "[edit][clipboard]")
{
    EditRig r;
    r.s.selection.only(r.ids[0]);
    editcmd::copy(r.s);
    r.s.resetDocument(100, 100);
    editcmd::paste(r.s);
    REQUIRE(r.s.drawing.shapes().size() == 1);
}

TEST_CASE("Duplicate and nudge", "[edit]")
{
    EditRig r;
    r.s.selection.only(r.ids[0]);
    editcmd::duplicate(r.s);
    REQUIRE(r.s.drawing.shapes().size() == 4);
    editcmd::nudge(r.s, 3, -2);
    REQUIRE(r.s.drawing.shapes().back().subpaths.front().anchors[0].pos == Point{clipops::kPasteOffset + 3, clipops::kPasteOffset - 2});
    r.s.selection.clear();
    const unsigned rev = r.s.drawing.revision();
    editcmd::nudge(r.s, 1, 1); // nothing selected: nothing happens
    REQUIRE(r.s.drawing.revision() == rev);
}

TEST_CASE("Group needs two shapes; the menu predicate says so", "[edit][group]")
{
    EditRig r;
    r.s.selection.only(r.ids[0]);
    REQUIRE_FALSE(editcmd::canGroup(r.s));
    r.s.selection.set({r.ids[0], r.ids[1]});
    REQUIRE(editcmd::canGroup(r.s));
    editcmd::group(r.s);
    REQUIRE(inGroup(r.s.drawing, r.ids[0]));
    REQUIRE(parentOf(r.s.drawing, r.ids[0]) == parentOf(r.s.drawing, r.ids[1]));
    editcmd::ungroup(r.s);
    REQUIRE_FALSE(inGroup(r.s.drawing, r.ids[0]));
    REQUIRE(treeProblem(r.s.drawing) == "");
}

TEST_CASE("Arrange, align, flip, rotate and close through the commands", "[edit]")
{
    EditRig r;
    r.s.selection.only(r.ids[0]);
    editcmd::arrange(r.s, ZMove::ToFront);
    REQUIRE(r.s.drawing.shapes().back().id == r.ids[0]);
    editcmd::align(r.s, Alignment::Right);
    REQUIRE(must(pathBounds(r.s.drawing.find(r.ids[0])->subpaths.front())).x1 == 816.0);
    editcmd::flip(r.s, true);
    editcmd::rotate90(r.s, true);
    REQUIRE(r.s.drawing.canUndo());
    Shape open;
    open.subpaths = {shape::linePath({0, 0}, {5, 5})};
    r.s.selection.only(r.s.drawing.addShape(open));
    editcmd::closePaths(r.s);
    REQUIRE(r.s.drawing.shapes().back().subpaths.front().closed);
}

TEST_CASE("Every command is undone through AppState and the selection stays valid", "[edit][undo]")
{
    EditRig r;
    r.s.selection.only(r.ids[0]);
    editcmd::duplicate(r.s);
    const NodeId copy = r.s.selection.ids()[0];
    r.s.undo();
    REQUIRE(r.s.drawing.find(copy) == nullptr);
    REQUIRE(r.s.selection.empty()); // the copy it held is gone
}
