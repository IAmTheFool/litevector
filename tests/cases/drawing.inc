// Drawing: shapes and ids, the page, edit sessions, ordering, and revisions.
// Every edit is ONE undo step.

namespace
{
std::vector<ShapeId> orderOf(const Drawing& d)
{
    std::vector<ShapeId> ids;
    for (const Shape& s : d.shapes())
        ids.push_back(s.id);
    return ids;
}
} // namespace

TEST_CASE("Drawing starts empty on the default page", "[drawing]")
{
    const Drawing d;
    REQUIRE(d.shapes().empty());
    REQUIRE(d.width() == 816);
    REQUIRE(d.height() == 1056);
    REQUIRE(d.revision() == 0);
    REQUIRE_FALSE(d.canUndo());
    REQUIRE_FALSE(d.canRedo());
    REQUIRE_FALSE(d.editOpen());
}

TEST_CASE("addShape gives every shape its own id and ignores the one it had", "[drawing]")
{
    Drawing d;
    Shape s = testRect(0, 0, 1, 1);
    s.id = 99;
    const ShapeId a = d.addShape(s);
    const ShapeId b = d.addShape(s);
    REQUIRE(a != b);
    REQUIRE(a != 99);
    REQUIRE(d.find(a) != nullptr);
    REQUIRE(d.find(12345) == nullptr);
    REQUIRE(d.shapes().size() == 2);
}

TEST_CASE("addShape is one undo step and redo puts it back", "[drawing]")
{
    Drawing d;
    const unsigned r0 = d.revision();
    const ShapeId id = d.addShape(testRect(0, 0, 4, 4));
    REQUIRE(d.revision() != r0);
    REQUIRE(d.canUndo());
    REQUIRE(d.undo());
    REQUIRE(d.shapes().empty());
    REQUIRE(d.canRedo());
    REQUIRE(d.redo());
    REQUIRE(d.shapes().size() == 1);
    REQUIRE(d.shapes()[0].id == id);
    REQUIRE(d.undo());
    REQUIRE_FALSE(d.undo()); // nothing left to undo
}

TEST_CASE("addShapes adds a batch as one step with fresh ids in order", "[drawing]")
{
    Drawing d;
    const auto ids = d.addShapes({testRect(0, 0, 1, 1), testRect(2, 2, 3, 3), testRect(4, 4, 5, 5)});
    REQUIRE(ids.size() == 3);
    REQUIRE(orderOf(d) == ids);
    d.undo();
    REQUIRE(d.shapes().empty());
    REQUIRE_FALSE(d.canUndo());
    d.redo();
    REQUIRE(orderOf(d) == ids);
}

TEST_CASE("A new edit discards the redo history", "[drawing]")
{
    Drawing d;
    d.addShape(testRect(0, 0, 1, 1));
    d.undo();
    REQUIRE(d.canRedo());
    d.addShape(testRect(2, 2, 3, 3));
    REQUIRE_FALSE(d.canRedo());
}

TEST_CASE("removeShapes puts every shape back where it was on undo", "[drawing]")
{
    Drawing d;
    const ShapeId a = d.addShape(testRect(0, 0, 1, 1)), b = d.addShape(testRect(1, 1, 2, 2));
    const ShapeId c = d.addShape(testRect(2, 2, 3, 3)), e = d.addShape(testRect(3, 3, 4, 4));
    d.removeShapes({a, c, 777}); // 777 does not exist: ignored
    REQUIRE(orderOf(d) == std::vector<ShapeId>{b, e});
    d.undo();
    REQUIRE(orderOf(d) == std::vector<ShapeId>{a, b, c, e});
    d.redo();
    REQUIRE(orderOf(d) == std::vector<ShapeId>{b, e});
}

TEST_CASE("removeShapes of nothing present records no step and no revision", "[drawing]")
{
    Drawing d;
    d.addShape(testRect(0, 0, 1, 1));
    d.undo();
    d.redo(); // the add is the last step again
    const unsigned r = d.revision();
    d.removeShapes({});
    d.removeShapes({4242});
    REQUIRE(d.revision() == r);
    d.undo();
    REQUIRE(d.shapes().empty()); // the add was still the last step
}

TEST_CASE("clear removes everything as one step and does nothing on an empty page", "[drawing]")
{
    Drawing d;
    d.clear();
    REQUIRE_FALSE(d.canUndo());
    const auto ids = d.addShapes({testRect(0, 0, 1, 1), testRect(1, 1, 2, 2)});
    d.clear();
    REQUIRE(d.shapes().empty());
    d.undo();
    REQUIRE(orderOf(d) == ids);
}

TEST_CASE("An edit session is one undo step however many times the shape changes", "[drawing][edit]")
{
    Drawing d;
    const ShapeId id = d.addShape(testRect(0, 0, 10, 10));
    d.beginEdit({id});
    REQUIRE(d.editOpen());
    REQUIRE_FALSE(d.canUndo()); // a drag in progress is not an undo step yet
    for (int step = 1; step <= 5; ++step)
    {
        const auto dx = static_cast<double>(step);
        Shape s = *d.editStart(id);
        s.subpaths = {transformed(s.subpaths.front(), Affine::translation({dx, 0}))};
        REQUIRE(d.editShape(s));
    }
    REQUIRE(d.find(id)->subpaths.front().anchors[0].pos.x == 5.0);
    REQUIRE(d.editStart(id)->subpaths.front().anchors[0].pos.x == 0.0); // the start is remembered
    REQUIRE(d.commitEdit());
    REQUIRE_FALSE(d.editOpen());
    d.undo();
    REQUIRE(d.find(id)->subpaths.front().anchors[0].pos.x == 0.0);
    d.redo();
    REQUIRE(d.find(id)->subpaths.front().anchors[0].pos.x == 5.0);
    d.undo(); // that was the only step beyond the add
    d.undo();
    REQUIRE(d.shapes().empty());
}

TEST_CASE("An edit that changes nothing records nothing", "[drawing][edit]")
{
    Drawing d;
    const ShapeId id = d.addShape(testRect(0, 0, 1, 1));
    d.beginEdit({id});
    d.editShape(*d.find(id)); // the same shape
    REQUIRE_FALSE(d.commitEdit());
    d.undo(); // undoes the add: no extra step in between
    REQUIRE(d.shapes().empty());
}

TEST_CASE("cancelEdit puts the shapes back and records nothing", "[drawing][edit]")
{
    Drawing d;
    const ShapeId id = d.addShape(testRect(0, 0, 10, 10));
    d.beginEdit({id});
    Shape s = *d.find(id);
    s.subpaths = {transformed(s.subpaths.front(), Affine::translation({50, 50}))};
    d.editShape(s);
    d.cancelEdit();
    REQUIRE_FALSE(d.editOpen());
    REQUIRE(d.find(id)->subpaths.front().anchors[0].pos == Point{0, 0});
    d.undo();
    REQUIRE(d.shapes().empty()); // only the add was a step
}

TEST_CASE("editShape only accepts shapes that are part of the open edit", "[drawing][edit]")
{
    Drawing d;
    const ShapeId a = d.addShape(testRect(0, 0, 1, 1)), b = d.addShape(testRect(5, 5, 6, 6));
    Shape moved = *d.find(b);
    moved.subpaths = {transformed(moved.subpaths.front(), Affine::translation({1, 1}))};
    REQUIRE_FALSE(d.editShape(moved)); // no edit open
    d.beginEdit({a});
    REQUIRE_FALSE(d.editShape(moved)); // b is not in it
    REQUIRE(d.find(b)->subpaths.front().anchors[0].pos == Point{5, 5});
    d.beginEdit({4242}); // unknown ids: nothing to edit
    REQUIRE_FALSE(d.editOpen());
}

TEST_CASE("Starting another edit or another operation commits the open one", "[drawing][edit]")
{
    Drawing d;
    const ShapeId id = d.addShape(testRect(0, 0, 10, 10));
    d.beginEdit({id});
    Shape s = *d.find(id);
    s.subpaths = {transformed(s.subpaths.front(), Affine::translation({7, 0}))};
    d.editShape(s);
    d.addShape(testRect(20, 20, 30, 30)); // commits the drag first
    REQUIRE_FALSE(d.editOpen());
    d.undo();
    REQUIRE(d.shapes().size() == 1);
    d.undo();
    REQUIRE(d.find(id)->subpaths.front().anchors[0].pos.x == 0.0); // the drag was its own step
}

TEST_CASE("replaceShapes changes several shapes in one step", "[drawing][edit]")
{
    Drawing d;
    const ShapeId a = d.addShape(testRect(0, 0, 1, 1)), b = d.addShape(testRect(2, 2, 3, 3));
    Shape sa = *d.find(a), sb = *d.find(b);
    sa.style.strokeWidth = 9;
    sb.style.strokeWidth = 9;
    d.replaceShapes({sa, sb});
    REQUIRE(d.find(a)->style.strokeWidth == 9.0f);
    REQUIRE(d.find(b)->style.strokeWidth == 9.0f);
    d.undo();
    REQUIRE(d.find(a)->style.strokeWidth == 2.0f);
    REQUIRE(d.find(b)->style.strokeWidth == 2.0f);
}

TEST_CASE("reorder: to front, to back, forward, backward", "[drawing][arrange]")
{
    Drawing d;
    const auto ids = d.addShapes({testRect(0, 0, 1, 1), testRect(1, 1, 2, 2), testRect(2, 2, 3, 3), testRect(3, 3, 4, 4)});
    const ShapeId a = ids[0], b = ids[1], c = ids[2], e = ids[3];

    d.reorder({a}, ZMove::ToFront);
    REQUIRE(orderOf(d) == std::vector<ShapeId>{b, c, e, a});
    d.reorder({a}, ZMove::ToBack);
    REQUIRE(orderOf(d) == std::vector<ShapeId>{a, b, c, e});
    d.reorder({a}, ZMove::Forward);
    REQUIRE(orderOf(d) == std::vector<ShapeId>{b, a, c, e});
    d.reorder({e}, ZMove::Backward);
    REQUIRE(orderOf(d) == std::vector<ShapeId>{b, a, e, c});
    d.undo();
    REQUIRE(orderOf(d) == std::vector<ShapeId>{b, a, c, e});
    d.redo();
    REQUIRE(orderOf(d) == std::vector<ShapeId>{b, a, e, c});
}

TEST_CASE("reorder moves a block together and holds at the ends", "[drawing][arrange]")
{
    Drawing d;
    const auto ids = d.addShapes({testRect(0, 0, 1, 1), testRect(1, 1, 2, 2), testRect(2, 2, 3, 3), testRect(3, 3, 4, 4)});
    d.reorder({ids[1], ids[2]}, ZMove::Forward);
    REQUIRE(orderOf(d) == std::vector<ShapeId>{ids[0], ids[3], ids[1], ids[2]}); // the block passed one shape
    d.reorder({ids[1], ids[2]}, ZMove::Forward); // already on top: nothing to do
    d.reorder({ids[1], ids[2]}, ZMove::ToFront);
    REQUIRE(orderOf(d) == std::vector<ShapeId>{ids[0], ids[3], ids[1], ids[2]});
    d.undo(); // the only real step: a no-op recorded nothing
    REQUIRE(orderOf(d) == ids);
}

TEST_CASE("groupOf lists every member, or just the shape on its own", "[drawing][group]")
{
    Drawing d;
    Shape a = testRect(0, 0, 1, 1), b = testRect(1, 1, 2, 2), c = testRect(2, 2, 3, 3);
    a.group = b.group = 5;
    const auto ids = d.addShapes({a, b, c});
    REQUIRE(d.groupOf(ids[0]) == std::vector<ShapeId>{ids[0], ids[1]});
    REQUIRE(d.groupOf(ids[2]) == std::vector<ShapeId>{ids[2]});
    REQUIRE(d.groupOf(999) == std::vector<ShapeId>{999});
    REQUIRE(d.newGroupId() > 5); // adding shapes moved the counter past their group
}

TEST_CASE("setSize is one step, clamps, and skips a no-op", "[drawing][page]")
{
    Drawing d;
    d.setSize(400, 300);
    REQUIRE(d.width() == 400);
    REQUIRE(d.height() == 300);
    d.setSize(400, 300);
    d.setSize(0, 99999);
    REQUIRE(d.width() == kMinPageSize);
    REQUIRE(d.height() == kMaxPageSize);
    d.undo();
    REQUIRE(d.width() == 400);
    d.undo();
    REQUIRE(d.width() == 816); // the no-op between recorded nothing
    REQUIRE_FALSE(d.canUndo());
}

TEST_CASE("setSize keeps shapes outside the smaller page", "[drawing][page]")
{
    Drawing d;
    d.addShape(testRect(900, 1200, 950, 1250));
    d.setSize(100, 100);
    REQUIRE(d.shapes().size() == 1);
    REQUIRE(d.shapes()[0].subpaths.front().anchors[0].pos.x == 900.0);
}

TEST_CASE("setDocument replaces everything, gives ids 1..n and starts a fresh history", "[drawing]")
{
    Drawing d;
    d.addShape(testRect(0, 0, 1, 1));
    Shape a = testRect(0, 0, 1, 1), b = testRect(1, 1, 2, 2);
    a.id = b.id = 777;
    b.group = 3;
    d.setDocument({a, b}, 500, 400);
    REQUIRE(d.shapes().size() == 2);
    REQUIRE(d.shapes()[0].id == 1);
    REQUIRE(d.shapes()[1].id == 2);
    REQUIRE(d.width() == 500);
    REQUIRE_FALSE(d.canUndo());
    REQUIRE(d.newGroupId() > 3);
    d.reset(70000, 0);
    REQUIRE(d.shapes().empty());
    REQUIRE(d.width() == kMaxPageSize);
    REQUIRE(d.height() == kMinPageSize);
}

TEST_CASE("setDocument closes an open edit", "[drawing][edit]")
{
    Drawing d;
    const ShapeId id = d.addShape(testRect(0, 0, 1, 1));
    d.beginEdit({id});
    d.reset(10, 10);
    REQUIRE_FALSE(d.editOpen());
    REQUIRE(d.canUndo() == false);
}

TEST_CASE("snapshot is a copy that later edits do not change", "[drawing]")
{
    Drawing d;
    d.addShape(testRect(0, 0, 1, 1));
    const DrawingSnapshot snap = d.snapshot();
    d.addShape(testRect(1, 1, 2, 2));
    d.setSize(5, 5);
    REQUIRE(snap.page.shapes.size() == 1);
    REQUIRE(snap.page.width == 816);
    REQUIRE(snap.revision != d.revision());
}

TEST_CASE("Every change bumps the revision and a pure read does not", "[drawing]")
{
    Drawing d;
    unsigned r = d.revision();
    auto bumped = [&]
    {
        const bool moved = d.revision() != r;
        r = d.revision();
        return moved;
    };
    const ShapeId id = d.addShape(testRect(0, 0, 1, 1));
    REQUIRE(bumped());
    (void)d.snapshot();
    (void)d.find(id);
    REQUIRE_FALSE(bumped());
    d.beginEdit({id});
    Shape s = *d.find(id);
    s.style.strokeWidth = 7;
    d.editShape(s);
    REQUIRE(bumped());
    d.commitEdit();
    d.undo();
    REQUIRE(bumped());
    d.redo();
    REQUIRE(bumped());
}
