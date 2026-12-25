// Step 1.4: groups selected as a unit, the isolation scope, the active layer, and
// hidden and locked nodes that tools and the clipboard leave alone.

namespace
{
// One layer: s0, a group g1 { s1, a group g2 { s2, s3 } }, s4. Each shape is a 20 x 20
// square, 30 apart: s0 at x 0..20, s1 at 30..50, s2 at 60..80, s3 at 90..110, s4 at 120..140.
struct ScopeRig : ToolRig
{
    NodeId s0 = 0, s1 = 0, s2 = 0, s3 = 0, s4 = 0, g1 = 0, g2 = 0;
    SelectTool select;
    DirectSelectTool direct;
    ScopeRig()
    {
        std::vector<Shape> shapes;
        for (int i = 0; i < 5; ++i)
            shapes.push_back(testRect(i * 30, 0, i * 30 + 20, 20));
        const auto ids = drawing.addShapes(shapes);
        s0 = ids[0], s1 = ids[1], s2 = ids[2], s3 = ids[3], s4 = ids[4];
        g2 = drawing.group({s2, s3});
        g1 = drawing.group({s1, g2});
    }
    const Document& doc() const { return drawing.document(); }
    static Point centerOf(int i) { return Point{i * 30 + 10.0, 10.0}; }
    // Where shape `id` starts, to see whether it moved.
    double left(NodeId id) const { return must(pathsBounds(drawing.find(id)->subpaths)).x0; }
};

Subtree shapeNode(Shape s, bool visible = true, bool locked = false) { return Subtree{0, NodeInfo{"", visible, locked}, std::move(s), {}}; }
Subtree groupNode(std::vector<Subtree> kids, bool visible = true, bool locked = false)
{
    return Subtree{0, NodeInfo{"", visible, locked}, Group{}, std::move(kids)};
}

// One layer: a, a hidden group { b }, a locked group { c }, a locked shape d, a hidden
// shape e, and a group { f, a locked shape h }. Squares 30 apart, as above.
struct HiddenRig : ToolRig
{
    NodeId a = 0, b = 0, c = 0, d = 0, e = 0, f = 0, h = 0, ghid = 0, glock = 0, gmix = 0;
    SelectTool select;
    HiddenRig()
    {
        auto sq = [](int i) { return testRect(i * 30, 0, i * 30 + 20, 20); };
        std::vector<Subtree> kids;
        kids.push_back(shapeNode(sq(0)));
        kids.push_back(groupNode({shapeNode(sq(1))}, false));
        kids.push_back(groupNode({shapeNode(sq(2))}, true, true));
        kids.push_back(shapeNode(sq(3), true, true));
        kids.push_back(shapeNode(sq(4), false));
        kids.push_back(groupNode({shapeNode(sq(5)), shapeNode(sq(6), true, true)}));
        std::vector<Subtree> layers;
        layers.push_back(Subtree{0, NodeInfo{"Layer 1"}, Layer{}, std::move(kids)});
        drawing.setDocument(std::move(layers), {Artboard{"Artboard 1", 0, 0, 816, 1056}});
        const auto& sh = drawing.shapes();
        a = sh[0].id, b = sh[1].id, c = sh[2].id, d = sh[3].id, e = sh[4].id, f = sh[5].id, h = sh[6].id;
        ghid = parentOf(drawing, b), glock = parentOf(drawing, c), gmix = parentOf(drawing, f);
    }
    const Document& doc() const { return drawing.document(); }
};
} // namespace

TEST_CASE("selectionUnit climbs to the outermost group, or to the child of the isolation root", "[scope][group]")
{
    ScopeRig r;
    const Document& doc = r.doc();
    REQUIRE(selectionUnit(doc, r.s0) == r.s0); // not in a group: the shape
    REQUIRE(selectionUnit(doc, r.s1) == r.g1);
    REQUIRE(selectionUnit(doc, r.s2) == r.g1); // nested groups: the outermost
    REQUIRE(selectionUnit(doc, r.g2) == r.g1);
    REQUIRE(selectionUnit(doc, r.g1) == r.g1);
    // inside an isolated group a click works on its direct children
    REQUIRE(selectionUnit(doc, r.s1, r.g1) == r.s1);
    REQUIRE(selectionUnit(doc, r.s2, r.g1) == r.g2);
    REQUIRE(selectionUnit(doc, r.s3, r.g1) == r.g2);
    REQUIRE(selectionUnit(doc, r.s2, r.g2) == r.s2);
    // outside the isolation root there is nothing to select, and the root is not its own child
    REQUIRE(selectionUnit(doc, r.s0, r.g1) == 0);
    REQUIRE(selectionUnit(doc, r.s1, r.g2) == 0);
    REQUIRE(selectionUnit(doc, r.g1, r.g1) == 0);
    REQUIRE(selectionUnit(doc, r.g1, r.g2) == 0);
    // the root, a layer and an unknown id are never selected
    REQUIRE(selectionUnit(doc, doc.root) == 0);
    REQUIRE(selectionUnit(doc, firstLayer(doc)) == 0);
    REQUIRE(selectionUnit(doc, 9999) == 0);
}

TEST_CASE("Hidden and locked are inherited; only a shown, unlocked node can be edited", "[scope][locked]")
{
    HiddenRig r;
    const Document& doc = r.doc();
    REQUIRE(isEditable(doc, r.a));
    REQUIRE_FALSE(isVisible(doc, r.b)); // its group is hidden
    REQUIRE(isLocked(doc, r.c));        // its group is locked
    REQUIRE_FALSE(isEditable(doc, r.d));
    REQUIRE_FALSE(isEditable(doc, r.e));
    REQUIRE(isEditable(doc, r.gmix)); // a group with a locked member can be edited itself
    REQUIRE(isEditable(doc, r.f));
    REQUIRE_FALSE(isEditable(doc, r.h));
    REQUIRE_FALSE(isEditable(doc, 9999));
    REQUIRE(isBelow(doc, r.b, r.ghid));
    REQUIRE_FALSE(isBelow(doc, r.ghid, r.ghid));
    REQUIRE(isSelectable(doc, r.a));
    REQUIRE_FALSE(isSelectable(doc, r.a, r.gmix)); // outside the isolation root
    REQUIRE(isSelectable(doc, r.f, r.gmix));
    REQUIRE_FALSE(isSelectable(doc, r.gmix)); // a group is not a shape
}

TEST_CASE("orderedItems keeps drawing order and drops what lies inside another item", "[scope][group]")
{
    ScopeRig r;
    const Document& doc = r.doc();
    REQUIRE(orderedItems(doc, {r.s4, r.s2, r.g1, r.s0}) == std::vector<NodeId>{r.s0, r.g1, r.s4});
    REQUIRE(orderedItems(doc, {r.g2, r.s1}) == std::vector<NodeId>{r.s1, r.g2});
    REQUIRE(orderedItems(doc, {r.s2}) == std::vector<NodeId>{r.s2});
    REQUIRE(orderedItems(doc, {doc.root, firstLayer(doc), 9999}).empty());
}

TEST_CASE("editableShapesUnder and toEditableSubtree leave out what is hidden or locked", "[scope][locked]")
{
    HiddenRig r;
    const Document& doc = r.doc();
    REQUIRE(editableShapesUnder(doc, r.a) == std::vector<NodeId>{r.a});
    REQUIRE(editableShapesUnder(doc, r.ghid).empty());
    REQUIRE(editableShapesUnder(doc, r.glock).empty());
    REQUIRE(editableShapesUnder(doc, r.gmix) == std::vector<NodeId>{r.f});
    REQUIRE(editableShapesUnder(doc, firstLayer(doc)) == std::vector<NodeId>{r.a, r.f});

    REQUIRE_FALSE(toEditableSubtree(doc, r.d).has_value());
    REQUIRE_FALSE(toEditableSubtree(doc, r.ghid).has_value()); // nothing left of it
    const Subtree mix = must(toEditableSubtree(doc, r.gmix));
    REQUIRE(isGroup(mix.content));
    REQUIRE(mix.children.size() == 1);
    REQUIRE(mix.id == 0); // no ids: a copy
}

TEST_CASE("emptiedGroups names the outermost groups that would be left with nothing", "[scope][group]")
{
    ScopeRig r;
    const Document& doc = r.doc();
    using Ids = std::vector<NodeId>;
    REQUIRE(emptiedGroups(doc, {r.s2, r.s3}) == Ids{r.g2});
    REQUIRE(emptiedGroups(doc, {r.s2}).empty());
    REQUIRE(emptiedGroups(doc, {r.s0}).empty());
    REQUIRE(emptiedGroups(doc, {r.s1, r.g2}) == Ids{r.g1});
    REQUIRE(emptiedGroups(doc, {r.s1, r.s2, r.s3}) == Ids{r.g1}); // g2 empties inside g1: only g1
    REQUIRE(emptiedGroups(doc, {r.g1}).empty());                  // a group that moves whole is not emptied
    REQUIRE(emptiedGroups(doc, {r.s2, r.s3}, r.g2).empty());      // something is put into g2 meanwhile
}

TEST_CASE("EditScope: isolation, active layer and where new shapes go", "[scope][editscope]")
{
    ScopeRig r;
    const Document& doc = r.doc();
    EditScope sc;
    REQUIRE(sc.isolation(doc) == 0);
    REQUIRE(sc.layer(doc) == firstLayer(doc));
    REQUIRE(sc.insertParent(doc) == firstLayer(doc));

    REQUIRE(sc.enter(doc, r.g1));
    REQUIRE(sc.isolation(doc) == r.g1);
    REQUIRE(sc.insertParent(doc) == r.g1); // new shapes go into the group being edited
    REQUIRE_FALSE(sc.enter(doc, r.s0));    // not a group
    REQUIRE_FALSE(sc.enter(doc, 9999));
    REQUIRE(sc.isolation(doc) == r.g1);
    REQUIRE(sc.enter(doc, r.g2));
    REQUIRE(sc.leave(doc)); // one level up
    REQUIRE(sc.isolation(doc) == r.g1);
    REQUIRE(sc.leave(doc)); // out of isolation
    REQUIRE(sc.isolation(doc) == 0);
    REQUIRE_FALSE(sc.leave(doc));
}

TEST_CASE("EditScope stops counting a group or layer that is gone, and prune forgets it", "[scope][editscope]")
{
    ScopeRig r;
    EditScope sc;
    REQUIRE(sc.enter(r.doc(), r.g2));
    sc.activeLayer = 9999; // not a layer
    REQUIRE(sc.layer(r.doc()) == firstLayer(r.doc()));
    REQUIRE(r.drawing.ungroup({r.g2}));
    REQUIRE(sc.isolation(r.doc()) == 0); // g2 is gone: the layer is the place again
    REQUIRE(sc.insertParent(r.doc()) == firstLayer(r.doc()));
    sc.prune(r.doc());
    REQUIRE(sc.isolationRoot == 0);
    REQUIRE(sc.activeLayer == 0);
    r.drawing.undo(); // the group is back, but the scope was forgotten
    REQUIRE(sc.isolation(r.doc()) == 0);
}

TEST_CASE("EditScope: a hidden or locked place takes nothing new, a hidden group is not isolated", "[scope][editscope][locked]")
{
    Drawing d;
    std::vector<Subtree> layers;
    layers.push_back(Subtree{0, NodeInfo{"Layer 1"}, Layer{}, {shapeNode(testRect(0, 0, 5, 5))}});
    layers.push_back(Subtree{0, NodeInfo{"Layer 2", false, false}, Layer{}, {shapeNode(testRect(0, 0, 5, 5))}});
    layers.push_back(Subtree{0, NodeInfo{"Layer 3", true, true}, Layer{}, {shapeNode(testRect(0, 0, 5, 5))}});
    d.setDocument(std::move(layers), {});
    const Node* root = findNode(d.document(), d.document().root);
    REQUIRE(root->children.size() == 3);
    EditScope sc;
    REQUIRE(sc.insertParent(d.document()) == root->children[0]);
    sc.activeLayer = root->children[1];
    REQUIRE(sc.insertParent(d.document()) == 0); // hidden
    sc.activeLayer = root->children[2];
    REQUIRE(sc.insertParent(d.document()) == 0); // locked
    sc.activeLayer = root->children[0];
    REQUIRE(sc.insertParent(d.document()) == root->children[0]);
}

TEST_CASE("Selection holds groups and expands them to shapes where an operation needs shapes", "[scope][selection][group]")
{
    ScopeRig r;
    const Document& doc = r.doc();
    Selection sel;
    sel.only(r.g1);
    REQUIRE(sel.count() == 1); // a group counts as one
    REQUIRE(sel.has(r.g1));
    REQUIRE_FALSE(sel.has(r.s2)); // has() is about the node itself
    REQUIRE(sel.covers(doc, r.s2));
    REQUIRE_FALSE(sel.covers(doc, r.s0));
    REQUIRE(sel.shapeIds(doc) == std::vector<NodeId>{r.s1, r.s2, r.s3});
    REQUIRE(sel.units(doc) == std::vector<std::vector<NodeId>>{{r.s1, r.s2, r.s3}});

    sel.set({r.g2, r.s0});
    REQUIRE(sel.units(doc) == std::vector<std::vector<NodeId>>{{r.s0}, {r.s2, r.s3}}); // drawing order
    sel.set({r.g1, r.s2}); // a shape and its own group
    REQUIRE(sel.shapeIds(doc) == std::vector<NodeId>{r.s1, r.s2, r.s3}); // each shape once
    sel.prune(doc);
    REQUIRE(sel.ids() == std::vector<NodeId>{r.g1}); // the shape was already in the group
}

TEST_CASE("Selection::prune drops what is gone, hidden or locked", "[scope][selection][locked]")
{
    HiddenRig r;
    Selection sel;
    sel.set({r.a, r.ghid, r.d, r.e, r.gmix, 9999, firstLayer(r.doc())});
    sel.prune(r.doc());
    REQUIRE(sel.ids() == std::vector<NodeId>{r.a, r.gmix});
    // the group stands for its editable shapes only
    REQUIRE(sel.shapeIds(r.doc()) == std::vector<NodeId>{r.a, r.f});
}

TEST_CASE("Select: a click on a group selects it as one thing, and dragging moves all its shapes in ONE step", "[scope][select][group]")
{
    ScopeRig r;
    clickWith(r.select, r, ScopeRig::centerOf(2));
    REQUIRE(r.selection.ids() == std::vector<NodeId>{r.g1});
    const double x0 = r.left(r.s0), x4 = r.left(r.s4);
    const double before[] = {r.left(r.s1), r.left(r.s2), r.left(r.s3)};
    dragWith(r.select, r, ScopeRig::centerOf(2), {ScopeRig::centerOf(2).x + 15, 10});
    REQUIRE(near(r.left(r.s1), before[0] + 15));
    REQUIRE(near(r.left(r.s2), before[1] + 15));
    REQUIRE(near(r.left(r.s3), before[2] + 15));
    REQUIRE(r.left(r.s0) == x0);
    REQUIRE(r.left(r.s4) == x4);
    REQUIRE(r.selection.ids() == std::vector<NodeId>{r.g1}); // still the group
    REQUIRE(r.drawing.undo());
    REQUIRE(near(r.left(r.s2), before[1]));
    REQUIRE(near(r.left(r.s3), before[2]));
    REQUIRE(treeProblem(r.drawing) == "");
}

TEST_CASE("Select: Shift-click adds a group and toggles it off from any of its shapes", "[scope][select][group]")
{
    ScopeRig r;
    clickWith(r.select, r, ScopeRig::centerOf(0));
    clickWith(r.select, r, ScopeRig::centerOf(2), withMods(true));
    REQUIRE(r.selection.ids() == std::vector<NodeId>{r.s0, r.g1});
    clickWith(r.select, r, ScopeRig::centerOf(3), withMods(true)); // another shape of the same group
    REQUIRE(r.selection.ids() == std::vector<NodeId>{r.s0});
}

TEST_CASE("Select: a marquee selects a group once, however many of its shapes it touches", "[scope][select][group][marquee]")
{
    ScopeRig r;
    dragWith(r.select, r, {55, -20}, {135, 30}); // touches s2, s3 (g1) and s4
    REQUIRE(r.selection.ids() == std::vector<NodeId>{r.s4, r.g1}); // ids() is in id order
    REQUIRE(r.selection.count() == 2);
}

TEST_CASE("Select inside an isolated group: a click picks its children, nothing outside can be picked", "[scope][select][isolation]")
{
    ScopeRig r;
    REQUIRE(r.scope.enter(r.doc(), r.g1));
    clickWith(r.select, r, ScopeRig::centerOf(2));
    REQUIRE(r.selection.ids() == std::vector<NodeId>{r.g2}); // the subgroup, as one
    clickWith(r.select, r, ScopeRig::centerOf(1));
    REQUIRE(r.selection.ids() == std::vector<NodeId>{r.s1});
    clickWith(r.select, r, ScopeRig::centerOf(0)); // s0 is outside g1: like a click on nothing
    REQUIRE(r.selection.empty());
    dragWith(r.select, r, {-20, -20}, {200, 30}); // a marquee over everything
    REQUIRE(r.selection.ids() == std::vector<NodeId>{r.s1, r.g2});
    r.selection.clear();
    REQUIRE(r.scope.enter(r.doc(), r.g2));
    clickWith(r.select, r, ScopeRig::centerOf(3));
    REQUIRE(r.selection.ids() == std::vector<NodeId>{r.s3});
    clickWith(r.select, r, ScopeRig::centerOf(1)); // in g1 but outside g2
    REQUIRE(r.selection.empty());
}

TEST_CASE("Select: hidden and locked shapes are not hit, not touched by a marquee, not selected by Select All", "[scope][select][locked]")
{
    HiddenRig r;
    clickWith(r.select, r, Point{1 * 30 + 10.0, 10.0}); // inside the hidden group
    REQUIRE(r.selection.empty());
    clickWith(r.select, r, Point{2 * 30 + 10.0, 10.0}); // inside the locked group
    REQUIRE(r.selection.empty());
    clickWith(r.select, r, Point{3 * 30 + 10.0, 10.0}); // the locked shape
    REQUIRE(r.selection.empty());
    clickWith(r.select, r, Point{4 * 30 + 10.0, 10.0}); // the hidden shape
    REQUIRE(r.selection.empty());
    clickWith(r.select, r, Point{0 * 30 + 10.0, 10.0});
    REQUIRE(r.selection.ids() == std::vector<NodeId>{r.a});

    dragWith(r.select, r, {-20, -20}, {300, 30});
    REQUIRE(r.selection.ids() == std::vector<NodeId>{r.a, r.gmix});
    selops::selectAll(r.drawing, r.selection);
    REQUIRE(r.selection.ids() == std::vector<NodeId>{r.a, r.gmix});
}

TEST_CASE("Select: moving a group that has a locked member leaves the member where it is", "[scope][select][locked]")
{
    HiddenRig r;
    const double fx = must(pathsBounds(r.drawing.find(r.f)->subpaths)).x0;
    const double hx = must(pathsBounds(r.drawing.find(r.h)->subpaths)).x0;
    clickWith(r.select, r, Point{5 * 30 + 10.0, 10.0}); // f, in gmix
    REQUIRE(r.selection.ids() == std::vector<NodeId>{r.gmix});
    dragWith(r.select, r, {5 * 30 + 10.0, 10}, {5 * 30 + 30.0, 10});
    REQUIRE(near(must(pathsBounds(r.drawing.find(r.f)->subpaths)).x0, fx + 20));
    REQUIRE(must(pathsBounds(r.drawing.find(r.h)->subpaths)).x0 == hx);
}

TEST_CASE("Direct: a group that is selected is replaced by its shapes; a click on another shape picks it alone", "[scope][direct][group]")
{
    ScopeRig r;
    r.selection.only(r.g1);
    clickWith(r.direct, r, ScopeRig::centerOf(2)); // on a selected shape: the selection stays, as shapes
    REQUIRE_FALSE(r.selection.has(r.g1));
    REQUIRE(r.selection.ids() == std::vector<NodeId>{r.s1, r.s2, r.s3});
    clickWith(r.direct, r, ScopeRig::centerOf(0));
    REQUIRE(r.selection.ids() == std::vector<NodeId>{r.s0});
    r.selection.only(r.g1);
    clickWith(r.direct, r, Point{500, 500}); // empty space
    REQUIRE(r.selection.empty());
    REQUIRE(treeProblem(r.drawing) == "");
}

TEST_CASE("Direct: an isolated group limits what can be picked", "[scope][direct][isolation]")
{
    ScopeRig r;
    REQUIRE(r.scope.enter(r.doc(), r.g2));
    clickWith(r.direct, r, ScopeRig::centerOf(0));
    REQUIRE(r.selection.empty());
    clickWith(r.direct, r, ScopeRig::centerOf(2));
    REQUIRE(r.selection.ids() == std::vector<NodeId>{r.s2});
}

TEST_CASE("Arrange moves a selected group as one thing; inside isolation it moves among the group's children", "[scope][ops][group]")
{
    ScopeRig r;
    Selection sel = selectionOf({r.g1});
    selops::arrange(r.drawing, sel, ZMove::ToFront);
    REQUIRE(drawingOrder(r.drawing) == std::vector<NodeId>{r.s0, r.s4, r.s1, r.s2, r.s3});
    sel.set({r.g2}); // g2 inside g1: only g1's children are its siblings
    selops::arrange(r.drawing, sel, ZMove::ToBack);
    REQUIRE(drawingOrder(r.drawing) == std::vector<NodeId>{r.s0, r.s4, r.s2, r.s3, r.s1});
    REQUIRE(treeProblem(r.drawing) == "");
    r.drawing.undo();
    r.drawing.undo();
    REQUIRE(drawingOrder(r.drawing) == std::vector<NodeId>{r.s0, r.s1, r.s2, r.s3, r.s4});
}

TEST_CASE("Group: groups join as members, and the new group is what is selected", "[scope][ops][group]")
{
    ScopeRig r;
    Selection sel = selectionOf({r.g1, r.s0});
    const NodeId g = selops::group(r.drawing, sel);
    REQUIRE(g != 0);
    REQUIRE(sel.ids() == std::vector<NodeId>{g});
    REQUIRE(parentOf(r.drawing, r.g1) == g);
    REQUIRE(parentOf(r.drawing, r.s0) == g);
    REQUIRE(drawingOrder(r.drawing) == std::vector<NodeId>{r.s0, r.s1, r.s2, r.s3, r.s4});
    REQUIRE(treeProblem(r.drawing) == "");
}

TEST_CASE("Group inside an isolated group puts the new group in it, and the isolation root stays", "[scope][ops][group][isolation]")
{
    ScopeRig r;
    Selection sel = selectionOf({r.s2, r.s3}); // all of g2
    const NodeId g = selops::group(r.drawing, sel);
    REQUIRE(g != 0);
    REQUIRE(parentOf(r.drawing, g) == r.g2); // g2 now holds one group
    REQUIRE(findNode(r.doc(), r.g2) != nullptr);
    REQUIRE(treeProblem(r.drawing) == "");
}

TEST_CASE("Group takes shapes out of their groups and removes the groups it empties", "[scope][ops][group]")
{
    ScopeRig r;
    const Document before = r.doc();
    Selection sel = selectionOf({r.s2, r.s3, r.s4}); // all of g2, and a shape of the layer
    const NodeId g = selops::group(r.drawing, sel);
    REQUIRE(g != 0);
    REQUIRE(findNode(r.doc(), r.g2) == nullptr); // emptied, so removed
    REQUIRE(findNode(r.doc(), r.g1) != nullptr);  // still holds s1
    REQUIRE(findNode(r.doc(), g)->children == std::vector<NodeId>{r.s2, r.s3, r.s4});
    REQUIRE(treeProblem(r.drawing) == "");
    REQUIRE(r.drawing.undo());
    REQUIRE(r.doc() == before); // g2 is back, with the same id and members
    REQUIRE(r.drawing.redo());
    REQUIRE(findNode(r.doc(), r.g2) == nullptr);
    REQUIRE(treeProblem(r.drawing) == "");

    // the whole of g1 leaves, through two levels
    r.drawing.undo();
    Selection all = selectionOf({r.s1, r.s2, r.s3, r.s4});
    REQUIRE(selops::group(r.drawing, all) != 0);
    REQUIRE(findNode(r.doc(), r.g1) == nullptr);
    REQUIRE(findNode(r.doc(), r.g2) == nullptr);
    REQUIRE(treeProblem(r.drawing) == "");
    REQUIRE(r.drawing.undo());
    REQUIRE(r.doc() == before);
}

TEST_CASE("Ungroup selects what was in the group", "[scope][ops][group]")
{
    ScopeRig r;
    Selection sel = selectionOf({r.g1});
    REQUIRE(selops::ungroup(r.drawing, sel));
    REQUIRE(sel.ids() == std::vector<NodeId>{r.s1, r.g2}); // the subgroup stays one thing
    REQUIRE(drawingOrder(r.drawing) == std::vector<NodeId>{r.s0, r.s1, r.s2, r.s3, r.s4});
    REQUIRE(treeProblem(r.drawing) == "");
}

TEST_CASE("Select All picks what a click would: groups whole, and inside isolation only its children", "[scope][ops][selection]")
{
    ScopeRig r;
    selops::selectAll(r.drawing, r.selection);
    REQUIRE(r.selection.ids() == std::vector<NodeId>{r.s0, r.s4, r.g1}); // ids() is in id order
    selops::selectAll(r.drawing, r.selection, r.g1);
    REQUIRE(r.selection.ids() == std::vector<NodeId>{r.s1, r.g2});
    selops::selectAll(r.drawing, r.selection, r.g2);
    REQUIRE(r.selection.ids() == std::vector<NodeId>{r.s2, r.s3});
}

TEST_CASE("Align treats a selected group as one object", "[scope][ops][align]")
{
    ScopeRig r;
    const double gap = r.left(r.s3) - r.left(r.s1);
    Selection sel = selectionOf({r.g1, r.s4});
    REQUIRE(alignops::align(r.drawing, sel, Alignment::Left));
    REQUIRE(near(r.left(r.s1), 30)); // g1 is the leftmost, so it stays...
    REQUIRE(near(r.left(r.s4), 30)); // ...and s4 comes to it
    REQUIRE(near(r.left(r.s3) - r.left(r.s1), gap)); // the group kept its shape
    Selection one = selectionOf({r.g1});
    REQUIRE(alignops::align(r.drawing, one, Alignment::Left)); // a single group lines up with the page
    REQUIRE(near(r.left(r.s1), 0));
    REQUIRE(near(r.left(r.s3) - r.left(r.s1), gap));
}

TEST_CASE("Delete removes a selected group with all its shapes; in isolation the last child takes the group", "[scope][ops][group]")
{
    ScopeRig r;
    Selection sel = selectionOf({r.g1});
    selops::deleteShapes(r.drawing, sel);
    REQUIRE(drawingOrder(r.drawing) == std::vector<NodeId>{r.s0, r.s4});
    REQUIRE(sel.empty());
    REQUIRE(treeProblem(r.drawing) == "");
    r.drawing.undo();
    REQUIRE(drawingOrder(r.drawing) == std::vector<NodeId>{r.s0, r.s1, r.s2, r.s3, r.s4});

    Selection kids = selectionOf({r.s2, r.s3}); // everything in g2
    selops::deleteShapes(r.drawing, kids);
    REQUIRE(findNode(r.doc(), r.g2) == nullptr);
    REQUIRE(findNode(r.doc(), r.g1) != nullptr);
    REQUIRE(treeProblem(r.drawing) == "");
}

TEST_CASE("Style and nudge reach every shape of a selected group", "[scope][ops][group]")
{
    DocumentSession doc;
    ToolState tools;
    const auto ids = doc.drawing.addShapes({testRect(0, 0, 10, 10), testRect(20, 0, 30, 10), testRect(40, 0, 50, 10)});
    const NodeId g = doc.drawing.group({ids[0], ids[1]});
    doc.selection.only(g);
    styleedit::setStrokeWidth(doc, tools, 7.0f);
    REQUIRE(doc.drawing.find(ids[0])->style.strokeWidth == 7.0f);
    REQUIRE(doc.drawing.find(ids[1])->style.strokeWidth == 7.0f);
    REQUIRE(doc.drawing.find(ids[2])->style.strokeWidth != 7.0f);
    REQUIRE(selops::transform(doc.drawing, doc.selection, Affine::translation({5, 0})));
    REQUIRE(must(pathsBounds(doc.drawing.find(ids[0])->subpaths)).x0 == 5);
    REQUIRE(must(pathsBounds(doc.drawing.find(ids[1])->subpaths)).x0 == 25);
    REQUIRE(must(pathsBounds(doc.drawing.find(ids[2])->subpaths)).x0 == 40);
}

TEST_CASE("Copy keeps a group whole and without locked shapes; Paste selects the new group as one", "[scope][clipboard][group]")
{
    ScopeRig r;
    Selection sel = selectionOf({r.g1});
    const Clipboard cb = clipops::copy(r.drawing, sel);
    REQUIRE(cb.items.size() == 1);
    REQUIRE(isGroup(cb.items[0].content));
    REQUIRE(cb.items[0].children.size() == 2); // s1 and g2
    REQUIRE(r.drawing.shapes().size() == 5);
    REQUIRE(clipops::paste(r.drawing, sel, cb.items, Point{10, 10}));
    REQUIRE(r.drawing.shapes().size() == 8);
    REQUIRE(sel.count() == 1);
    const NodeId pasted = sel.ids().front();
    REQUIRE(pasted != r.g1);
    REQUIRE(isGroup(findNode(r.doc(), pasted)->content));
    REQUIRE(sel.shapeIds(r.doc()).size() == 3);
    REQUIRE(near(must(pathsBounds(r.drawing.find(sel.shapeIds(r.doc())[0])->subpaths)).x0, 40)); // s1 at 30 + 10
    REQUIRE(treeProblem(r.drawing) == "");
    REQUIRE(r.drawing.undo()); // one step
    REQUIRE(r.drawing.shapes().size() == 5);

    HiddenRig h;
    Selection mixed = selectionOf({h.a, h.glock, h.gmix, h.ghid});
    const Clipboard part = clipops::copy(h.drawing, mixed);
    REQUIRE(part.items.size() == 2);                 // a and gmix
    REQUIRE(part.items[1].children.size() == 1);     // gmix without its locked member
}

TEST_CASE("Duplicate and paste go where the scope says, and a group is kept", "[scope][clipboard][isolation]")
{
    ScopeRig r;
    Selection sel = selectionOf({r.s1});
    REQUIRE(clipops::duplicate(r.drawing, sel, Point{5, 5}, r.g2));
    REQUIRE(parentOf(r.drawing, sel.ids().front()) == r.g2);
    REQUIRE(treeProblem(r.drawing) == "");
    // a parent that is not a layer or group falls back to the first layer
    REQUIRE(clipops::duplicate(r.drawing, sel, Point{5, 5}, r.s0));
    REQUIRE(parentOf(r.drawing, sel.ids().front()) == firstLayer(r.doc()));
}

TEST_CASE("A paste that would be too deep goes to the first layer instead", "[scope][clipboard][isolation]")
{
    TreeRig r(2);
    NodeId top = r.d.group(r.ids);
    while (top != 0)
        top = r.d.group({top, r.d.addShape(testRect(0, 0, 1, 1))});
    const NodeId deepest = parentOf(r.d, r.ids[0]);
    REQUIRE(depthOf(r.doc(), r.ids[0]) == kMaxDepth);
    const NodeId shape = r.d.addShape(testRect(0, 0, 1, 1), deepest); // one shape fits
    REQUIRE(parentOf(r.d, shape) == deepest);
    REQUIRE(treeProblem(r.d) == "");
    Subtree group{0, {}, Group{}, {}};
    group.children.push_back(Subtree{0, {}, testRect(0, 0, 1, 1), {}});
    const auto ids = r.d.addSubtrees({group}, deepest); // a group of height 1 does not
    REQUIRE(parentOf(r.d, ids.front()) == firstLayer(r.doc()));
    REQUIRE(treeProblem(r.d) == "");
}

TEST_CASE("New shapes go to the isolation root or the active layer", "[scope][tools][isolation]")
{
    ScopeRig r;
    RectTool rect;
    dragWith(rect, r, {300, 300}, {340, 340});
    REQUIRE(r.drawing.shapes().size() == 6);
    REQUIRE(parentOf(r.drawing, r.selection.ids().front()) == firstLayer(r.doc()));

    REQUIRE(r.scope.enter(r.doc(), r.g1));
    dragWith(rect, r, {300, 300}, {340, 340});
    REQUIRE(parentOf(r.drawing, r.selection.ids().front()) == r.g1);
    REQUIRE(r.selection.shapeIds(r.doc()).size() == 1);
    REQUIRE(treeProblem(r.drawing) == "");

    PenTool pen;
    ToolContext c = r.ctx();
    pen.pointerDown(c, {300, 300}, {});
    pen.pointerUp(c, {300, 300}, {});
    pen.pointerDown(c, {360, 300}, {});
    pen.pointerUp(c, {360, 300}, {});
    pen.finish(c);
    REQUIRE(parentOf(r.drawing, r.selection.ids().front()) == r.g1);
}

TEST_CASE("The active layer takes new shapes; a hidden or locked place takes none", "[scope][tools][locked]")
{
    ToolRig r;
    std::vector<Subtree> layers;
    layers.push_back(Subtree{0, NodeInfo{"Layer 1"}, Layer{}, {shapeNode(testRect(0, 0, 5, 5))}});
    layers.push_back(Subtree{0, NodeInfo{"Layer 2"}, Layer{}, {shapeNode(testRect(0, 0, 5, 5))}});
    layers.push_back(Subtree{0, NodeInfo{"Layer 3", true, true}, Layer{}, {shapeNode(testRect(0, 0, 5, 5))}});
    r.drawing.setDocument(std::move(layers), {});
    const std::vector<NodeId> kids = findNode(r.drawing.document(), r.drawing.document().root)->children;
    RectTool rect;
    r.scope.activeLayer = kids[1];
    dragWith(rect, r, {100, 100}, {140, 140});
    REQUIRE(parentOf(r.drawing, r.selection.ids().front()) == kids[1]);

    r.selection.clear();
    r.scope.activeLayer = kids[2]; // locked
    dragWith(rect, r, {100, 100}, {140, 140});
    REQUIRE(r.drawing.shapes().size() == 4);
    REQUIRE(r.selection.empty());
    PenTool pen;
    ToolContext c = r.ctx();
    pen.pointerDown(c, {10, 10}, {});
    pen.pointerDown(c, {60, 10}, {});
    pen.finish(c);
    REQUIRE(r.drawing.shapes().size() == 4);
}

TEST_CASE("AppState: the tool context carries the scope; New and undo reset or prune it", "[scope][app]")
{
    AppState s;
    const auto ids = s.drawing.addShapes({testRect(0, 0, 10, 10), testRect(20, 0, 30, 10)});
    REQUIRE(&s.toolContext().scope == &s.scope);
    const NodeId g = s.drawing.group(ids);
    REQUIRE(s.scope.enter(s.drawing.document(), g));
    REQUIRE(s.toolContext().isolation() == g);
    REQUIRE(s.undo()); // the group never was
    REQUIRE(s.scope.isolationRoot == 0);
    REQUIRE(s.redo());
    REQUIRE(s.scope.enter(s.drawing.document(), g));
    s.newDocument(100, 100);
    REQUIRE(s.scope == EditScope{});
}

TEST_CASE("Edit commands: delete in isolation leaves it when its group goes, paste goes into the isolation root", "[scope][app][edit]")
{
    AppState s;
    const auto ids = s.drawing.addShapes({testRect(0, 0, 10, 10), testRect(20, 0, 30, 10), testRect(40, 0, 50, 10)});
    const NodeId g = s.drawing.group({ids[0], ids[1]});
    REQUIRE(s.scope.enter(s.drawing.document(), g));
    s.selection.set({ids[0]});
    editcmd::copy(s);
    editcmd::paste(s);
    const NodeId pasted = s.selection.ids().front();
    REQUIRE(parentOf(s.drawing, pasted) == g);
    REQUIRE(s.drawing.shapes().size() == 4);

    editcmd::selectAll(s); // only what is in g
    REQUIRE(s.selection.count() == 3);
    editcmd::deleteSelection(s); // all of g's children: g goes
    REQUIRE(findNode(s.drawing.document(), g) == nullptr);
    REQUIRE(s.scope.isolationRoot == 0);
    REQUIRE(s.drawing.shapes().size() == 1);
    REQUIRE(validateDocument(s.drawing.document()) == std::nullopt);
}

TEST_CASE("Edit commands: Group, Ungroup and Cut work on a selected group", "[scope][app][edit][group]")
{
    AppState s;
    const auto ids = s.drawing.addShapes({testRect(0, 0, 10, 10), testRect(20, 0, 30, 10), testRect(40, 0, 50, 10)});
    s.selection.set({ids[0], ids[1]});
    REQUIRE(editcmd::canGroup(s));
    editcmd::group(s);
    REQUIRE(s.selection.count() == 1);
    REQUIRE_FALSE(editcmd::canGroup(s)); // one group is one thing
    editcmd::cut(s);
    REQUIRE(s.drawing.shapes().size() == 1);
    editcmd::paste(s);
    REQUIRE(s.drawing.shapes().size() == 3);
    REQUIRE(s.selection.count() == 1);
    editcmd::ungroup(s);
    REQUIRE(s.selection.count() == 2);
    REQUIRE(validateDocument(s.drawing.document()) == std::nullopt);
}

TEST_CASE("Edit commands: paste and duplicate do nothing when the place for new shapes is locked", "[scope][app][edit][locked]")
{
    AppState s;
    std::vector<Subtree> layers;
    layers.push_back(Subtree{0, NodeInfo{"Layer 1"}, Layer{}, {shapeNode(testRect(0, 0, 5, 5))}});
    layers.push_back(Subtree{0, NodeInfo{"Layer 2", true, true}, Layer{}, {shapeNode(testRect(0, 0, 5, 5))}});
    s.drawing.setDocument(std::move(layers), {});
    s.selection.only(s.drawing.shapes()[0].id);
    editcmd::copy(s);
    s.scope.activeLayer = findNode(s.drawing.document(), s.drawing.document().root)->children[1];
    const unsigned rev = s.drawing.revision();
    editcmd::paste(s);
    editcmd::duplicate(s);
    REQUIRE(s.drawing.revision() == rev);
    REQUIRE(s.drawing.shapes().size() == 2);
}

TEST_CASE("Random group, ungroup, arrange, delete and paste on groups and shapes keep the tree sound and undo exactly", "[scope][random]")
{
    std::mt19937 rng(77);
    for (int round = 0; round < 40; ++round)
    {
        Drawing d;
        d.setDocument({testRect(0, 0, 1, 1), testRect(1, 1, 2, 2), testRect(2, 2, 3, 3), testRect(3, 3, 4, 4)}, 816, 1056);
        const Document start = d.document();
        Clipboard cb;
        for (int i = 0; i < 40; ++i)
        {
            // any shape or group, not only shapes
            std::vector<NodeId> pick;
            auto visit = [&](const Node& n)
            {
                if ((isShape(n.content) || isGroup(n.content)) && rng() % 4 == 0)
                    pick.push_back(n.id);
            };
            walkNodes(d.document(), d.document().root, visit);
            Selection sel;
            sel.set(pick);
            switch (rng() % 7)
            {
            case 0: d.addShape(testRect(static_cast<double>(rng() % 50), 0, 60, 60)); break;
            case 1: selops::group(d, sel); break;
            case 2: selops::ungroup(d, sel); break;
            case 3: selops::deleteShapes(d, sel); break;
            case 4: selops::arrange(d, sel, static_cast<ZMove>(rng() % 4)); break;
            case 5: cb = clipops::copy(d, sel); break;
            default: clipops::paste(d, sel, cb.items, Point{2, 2}); break;
            }
            REQUIRE(treeProblem(d) == "");
        }
        const Document end = d.document();
        while (d.undo())
            REQUIRE(treeProblem(d) == "");
        REQUIRE(d.document() == start);
        while (d.redo())
            REQUIRE(treeProblem(d) == "");
        REQUIRE(d.document() == end);
    }
}
