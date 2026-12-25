// Operations on paths, the selection, the clipboard and alignment.

namespace
{
Path threeCorners() // (0,0) (10,10) (20,0), open
{
    Path p;
    for (Point q : {Point{0, 0}, Point{10, 10}, Point{20, 0}})
        p.anchors.push_back(Anchor{q, {}, {}, false});
    return p;
}
Selection selectionOf(const std::vector<NodeId>& ids)
{
    Selection s;
    s.set(ids);
    return s;
}
} // namespace

TEST_CASE("moveAnchors moves the chosen anchors and their handles go along", "[ops][anchors]")
{
    Path p = threeCorners();
    p.anchors[1].out = {3, 0};
    const Path q = anchorops::moveAnchors(p, {1}, {5, 5});
    REQUIRE(q.anchors[0].pos == Point{0, 0});
    REQUIRE(q.anchors[1].pos == Point{15, 15});
    REQUIRE(q.anchors[1].out == Point{3, 0}); // an offset: unchanged
    REQUIRE(p.anchors[1].pos == Point{10, 10}); // the argument is untouched
    REQUIRE(anchorops::moveAnchors(p, {42}, {1, 1}) == p); // out of range: ignored
}

TEST_CASE("withHandle on a smooth anchor turns the other handle and keeps its length", "[ops][anchors]")
{
    Anchor a{{0, 0}, {-4, 0}, {4, 0}, true};
    const Anchor b = anchorops::withHandle(a, HandleSide::Out, {0, 10}, false);
    REQUIRE(b.out == Point{0, 10});
    REQUIRE(near(b.in.x, 0.0, 1e-5));
    REQUIRE(near(b.in.y, -4.0, 1e-5)); // opposite direction, the old length 4
    REQUIRE(b.smooth);
}

TEST_CASE("withHandle: a missing opposite handle takes the dragged one's length; Alt breaks the pair", "[ops][anchors]")
{
    Anchor a{{0, 0}, {}, {}, true};
    const Anchor b = anchorops::withHandle(a, HandleSide::In, {3, 4}, false);
    REQUIRE(b.in == Point{3, 4});
    REQUIRE(near(b.out.x, -3.0, 1e-5));
    REQUIRE(near(b.out.y, -4.0, 1e-5));
    Anchor c{{0, 0}, {-4, 0}, {4, 0}, true};
    const Anchor d = anchorops::withHandle(c, HandleSide::Out, {0, 10}, true);
    REQUIRE(d.in == Point{-4, 0}); // the other did not turn
    REQUIRE_FALSE(d.smooth);       // it is a corner now
    Anchor corner{{0, 0}, {-4, 0}, {4, 0}, false};
    REQUIRE(anchorops::withHandle(corner, HandleSide::Out, {0, 10}, false).in == Point{-4, 0}); // corners move alone
}

TEST_CASE("toggleSmooth makes a corner smooth along its neighbours and back", "[ops][anchors]")
{
    const Path smooth = anchorops::toggleSmooth(threeCorners(), 1);
    const Anchor& a = smooth.anchors[1];
    REQUIRE(a.smooth);
    // Neighbours (0,0) and (20,0): the tangent is horizontal; a third of the way to each.
    REQUIRE(near(a.out.x, distance({10, 10}, {20, 0}) / 3, 1e-3));
    REQUIRE(near(a.out.y, 0.0, 1e-4));
    REQUIRE(near(a.in.x, -a.out.x, 1e-4));
    const Path corner = anchorops::toggleSmooth(smooth, 1);
    REQUIRE(isZero(corner.anchors[1].in));
    REQUIRE(isZero(corner.anchors[1].out));
    REQUIRE_FALSE(corner.anchors[1].smooth);
}

TEST_CASE("toggleSmooth at the end of an open path uses its one neighbour", "[ops][anchors]")
{
    const Path p = anchorops::toggleSmooth(threeCorners(), 0);
    REQUIRE(p.anchors[0].smooth);
    REQUIRE(isZero(p.anchors[0].in)); // there is no previous anchor
    REQUIRE(near(length(p.anchors[0].out), distance({0, 0}, {10, 10}) / 3, 1e-3));
    Path lone;
    lone.anchors.push_back(Anchor{{1, 1}, {}, {}, false});
    REQUIRE(anchorops::toggleSmooth(lone, 0) == lone); // nothing to follow
    REQUIRE(anchorops::toggleSmooth(lone, 5) == lone); // out of range
}

TEST_CASE("deleteAnchors removes the chosen ones and keeps the closed flag", "[ops][anchors]")
{
    Path p = shape::rectPath({0, 0, 10, 10});
    const Path q = anchorops::deleteAnchors(p, {1, 3});
    REQUIRE(q.anchors.size() == 2);
    REQUIRE(q.closed);
    REQUIRE(q.anchors[0].pos == Point{0, 0});
    REQUIRE(q.anchors[1].pos == Point{10, 10});
}

TEST_CASE("selectedShapes and selectionBounds follow the drawing order", "[ops][selection]")
{
    Drawing d;
    const auto ids = d.addShapes({testRect(0, 0, 10, 10), testRect(20, 20, 30, 40), testRect(50, 50, 60, 60)});
    const Selection sel = selectionOf({ids[2], ids[0]});
    const auto shapes = selops::selectedShapes(d, sel);
    REQUIRE(shapes.size() == 2);
    REQUIRE(shapes[0].id == ids[0]);
    REQUIRE(must(selops::selectionBounds(d, sel)) == Bounds{0, 0, 60, 60});
    REQUIRE_FALSE(selops::selectionBounds(d, Selection{}).has_value());
}

TEST_CASE("selectAll and deleteShapes", "[ops][selection]")
{
    Drawing d;
    Selection sel;
    d.addShapes({testRect(0, 0, 1, 1), testRect(1, 1, 2, 2)});
    selops::selectAll(d, sel);
    REQUIRE(sel.count() == 2);
    selops::deleteShapes(d, sel);
    REQUIRE(d.shapes().empty());
    REQUIRE(sel.empty());
    d.undo();
    REQUIRE(d.shapes().size() == 2);
}

TEST_CASE("transform moves every selected shape in one step and leaves the rest", "[ops][selection]")
{
    Drawing d;
    const auto ids = d.addShapes({testRect(0, 0, 10, 10), testRect(20, 20, 30, 30)});
    REQUIRE(selops::transform(d, selectionOf({ids[0]}), Affine::translation({5, 0})));
    REQUIRE(d.find(ids[0])->subpaths.front().anchors[0].pos.x == 5.0);
    REQUIRE(d.find(ids[1])->subpaths.front().anchors[0].pos.x == 20.0);
    d.undo();
    REQUIRE(d.find(ids[0])->subpaths.front().anchors[0].pos.x == 0.0);
    REQUIRE_FALSE(selops::transform(d, Selection{}, Affine::translation({1, 1}))); // nothing selected
}

TEST_CASE("flip mirrors about the selection's centre and keeps its box", "[ops][selection]")
{
    Drawing d;
    Shape tri;
    tri.subpaths = {shape::linePath({0, 0}, {10, 4})};
    const NodeId id = d.addShape(tri);
    REQUIRE(selops::flip(d, selectionOf({id}), true));
    REQUIRE(d.find(id)->subpaths.front().anchors[0].pos == Point{10, 0});
    REQUIRE(d.find(id)->subpaths.front().anchors[1].pos == Point{0, 4});
    REQUIRE(must(pathBounds(d.find(id)->subpaths.front())) == Bounds{0, 0, 10, 4});
    REQUIRE(selops::flip(d, selectionOf({id}), false));
    REQUIRE(d.find(id)->subpaths.front().anchors[0].pos == Point{10, 4});
}

TEST_CASE("rotate90 turns a wide box into a tall one about the same centre", "[ops][selection]")
{
    Drawing d;
    const NodeId id = d.addShape(testRect(0, 0, 10, 4));
    REQUIRE(selops::rotate90(d, selectionOf({id}), true));
    const Bounds b = must(pathBounds(d.find(id)->subpaths.front()));
    REQUIRE(near(b.width(), 4.0, 1e-3));
    REQUIRE(near(b.height(), 10.0, 1e-3));
    REQUIRE(near(b.center().x, 5.0, 1e-3));
    REQUIRE(near(b.center().y, 2.0, 1e-3));
    selops::rotate90(d, selectionOf({id}), false); // and back
    REQUIRE(near(must(pathBounds(d.find(id)->subpaths.front())).width(), 10.0, 1e-3));
}

TEST_CASE("group needs two things, puts them in one group and selects it; ungroup takes it away", "[ops][group]")
{
    Drawing d;
    const auto ids = d.addShapes({testRect(0, 0, 1, 1), testRect(1, 1, 2, 2), testRect(2, 2, 3, 3)});
    Selection one = selectionOf({ids[0]});
    REQUIRE(selops::group(d, one) == 0);
    Selection sel = selectionOf({ids[0], ids[1]});
    const NodeId g = selops::group(d, sel);
    REQUIRE(g != 0);
    REQUIRE(sel.ids() == std::vector<NodeId>{g}); // the group is what is selected now
    REQUIRE(inGroup(d, ids[0]));
    REQUIRE(parentOf(d, ids[0]) == g);
    REQUIRE(parentOf(d, ids[1]) == g);
    REQUIRE_FALSE(inGroup(d, ids[2]));
    REQUIRE(d.shapes().size() == 3);
    REQUIRE(d.shapes()[0].id == ids[0]); // the drawing order is the same
    REQUIRE(treeProblem(d) == "");
    REQUIRE(selops::ungroup(d, sel));
    REQUIRE(sel.ids() == std::vector<NodeId>{ids[0], ids[1]}); // what was in the group is selected
    REQUIRE_FALSE(inGroup(d, ids[0]));
    REQUIRE(treeProblem(d) == "");
    REQUIRE_FALSE(selops::ungroup(d, sel)); // nothing grouped: no step
    d.undo();
    REQUIRE(inGroup(d, ids[0])); // the ungroup was the last step
    REQUIRE(treeProblem(d) == "");
}

TEST_CASE("closePaths closes open paths only", "[ops]")
{
    Drawing d;
    Shape open;
    open.subpaths = {threeCorners()};
    const NodeId o = d.addShape(open);
    const NodeId c = d.addShape(testRect(0, 0, 1, 1));
    REQUIRE(selops::closePaths(d, selectionOf({o, c})));
    REQUIRE(d.find(o)->subpaths.front().closed);
    REQUIRE_FALSE(selops::closePaths(d, selectionOf({o, c}))); // all closed now
}

TEST_CASE("deleteAnchors removes selected anchors and drops paths left with fewer than two", "[ops][anchors]")
{
    Drawing d;
    Shape tri;
    tri.subpaths = {threeCorners()};
    const NodeId keep = d.addShape(tri);
    Shape seg;
    seg.subpaths = {shape::linePath({0, 0}, {5, 5})};
    const NodeId gone = d.addShape(seg);
    Selection sel;
    sel.addAnchor({keep, 0, 1});
    sel.addAnchor({gone, 0, 0});
    selops::deleteAnchors(d, sel);
    REQUIRE(d.find(keep)->subpaths.front().anchors.size() == 2);
    REQUIRE(d.find(gone) == nullptr);
    REQUIRE(sel.anchors().empty());
    REQUIRE(sel.has(keep));
    d.undo(); // trimming one shape and removing another is one step
    REQUIRE(d.find(keep)->subpaths.front().anchors.size() == 3);
    REQUIRE(d.find(gone) != nullptr);
}

TEST_CASE("arrange moves the selection in the drawing order", "[ops][arrange]")
{
    Drawing d;
    const auto ids = d.addShapes({testRect(0, 0, 1, 1), testRect(1, 1, 2, 2), testRect(2, 2, 3, 3)});
    selops::arrange(d, selectionOf({ids[0]}), ZMove::ToFront);
    REQUIRE(d.shapes().back().id == ids[0]);
}

TEST_CASE("copy and paste make new shapes, offset, selected, in one step", "[ops][clipboard]")
{
    Drawing d;
    Selection sel;
    const NodeId id = d.addShape(testRect(0, 0, 10, 10));
    sel.only(id);
    const Clipboard clip = clipops::copy(d, sel);
    REQUIRE(clip.items.size() == 1);
    REQUIRE(clipops::paste(d, sel, clip.items, {12, 12}));
    REQUIRE(d.shapes().size() == 2);
    REQUIRE(sel.ids() == std::vector<NodeId>{d.shapes()[1].id}); // the copy is selected
    REQUIRE(d.shapes()[1].id != id);
    REQUIRE(d.shapes()[1].subpaths.front().anchors[0].pos == Point{12, 12});
    REQUIRE(d.shapes()[0].subpaths.front().anchors[0].pos == Point{0, 0});
    d.undo();
    REQUIRE(d.shapes().size() == 1);
    REQUIRE_FALSE(clipops::paste(d, sel, {}, {0, 0}));
}

TEST_CASE("paste keeps a group together but apart from the original's", "[ops][clipboard]")
{
    Drawing d;
    const auto ids = d.addShapes({testRect(0, 0, 1, 1), testRect(2, 2, 3, 3)});
    REQUIRE(d.group(ids));
    Selection sel;
    selops::selectAll(d, sel);
    REQUIRE(clipops::duplicate(d, sel, {10, 10}));
    REQUIRE(d.shapes().size() == 4);
    const NodeId g1 = parentOf(d, d.shapes()[0].id), g2 = parentOf(d, d.shapes()[2].id);
    REQUIRE(g1 == parentOf(d, d.shapes()[1].id));
    REQUIRE(g2 == parentOf(d, d.shapes()[3].id));
    REQUIRE(g2 != g1);
    REQUIRE(inGroup(d, d.shapes()[2].id));
    REQUIRE(treeProblem(d) == "");
    d.undo(); // the whole paste is one step: the copy and its group go
    REQUIRE(d.shapes().size() == 2);
    REQUIRE(treeProblem(d) == "");
}

TEST_CASE("align lines several shapes up on the selection's box", "[ops][align]")
{
    Drawing d;
    const auto ids = d.addShapes({testRect(10, 0, 20, 10), testRect(50, 30, 90, 40)});
    const Selection sel = selectionOf(ids);
    REQUIRE(alignops::align(d, sel, Alignment::Left));
    REQUIRE(d.find(ids[1])->subpaths.front().anchors[0].pos.x == 10.0);
    REQUIRE_FALSE(alignops::align(d, sel, Alignment::Left)); // already there: no step
    REQUIRE(alignops::align(d, sel, Alignment::Bottom));
    REQUIRE(must(pathBounds(d.find(ids[0])->subpaths.front())).y1 == 40.0);
    REQUIRE(alignops::align(d, sel, Alignment::HCenter));
    REQUIRE(near(must(pathBounds(d.find(ids[0])->subpaths.front())).center().x, must(pathBounds(d.find(ids[1])->subpaths.front())).center().x));
}

TEST_CASE("align with one shape lines it up with the page", "[ops][align]")
{
    Drawing d;
    d.reset(200, 100);
    const NodeId id = d.addShape(testRect(50, 10, 70, 30));
    REQUIRE(alignops::align(d, selectionOf({id}), Alignment::Right));
    REQUIRE(must(pathBounds(d.find(id)->subpaths.front())).x1 == 200.0);
    REQUIRE(alignops::align(d, selectionOf({id}), Alignment::VCenter));
    REQUIRE(near(must(pathBounds(d.find(id)->subpaths.front())).center().y, 50.0));
    REQUIRE_FALSE(alignops::align(d, Selection{}, Alignment::Top));
}
