// Preview bounds, clip group bounds and the ordered pastes.

namespace
{
NodeId addStroked(Drawing& d, double x, float width)
{
    Shape s = testRect(x, 0, x + 100, 100);
    s.style.stroke = Paint{Rgba8{0, 0, 0, 255}};
    s.style.strokeWidth = width;
    return d.addShape(s);
}
} // namespace

TEST_CASE("Preview bounds include the stroke", "[bounds]")
{
    AppState s;
    s.selection.only(addStroked(s.drawing, 0, 10));
    REQUIRE(valueOf(selops::selectionBounds(s.drawing, s.selection)).width() == Catch::Approx(100));
    REQUIRE(valueOf(selops::selectionBounds(s.drawing, s.selection, true)).width() == Catch::Approx(110));
}

TEST_CASE("A typed width is the painted width with preview bounds", "[bounds]")
{
    AppState s;
    s.previewBounds = true;
    s.selection.only(addStroked(s.drawing, 0, 10));
    REQUIRE(xformcmd::apply(s, xform::Field::Width, 210));
    const auto box = valueOf(selops::selectionBox(s.drawing, s.selection, true));
    REQUIRE(box.visible.width() == Catch::Approx(210));
    REQUIRE(box.geometry.width() == Catch::Approx(200));
    REQUIRE(box.visible.center().x == Catch::Approx(50)); // about the reference point
}

TEST_CASE("Align uses the painted edge with preview bounds", "[bounds]")
{
    AppState s;
    const NodeId a = addStroked(s.drawing, 0, 20);
    const NodeId b = addStroked(s.drawing, 300, 2);
    s.selection.set({a, b});
    alignops::align(s.drawing, s.selection, Alignment::Left, 0, AlignTo::Selection, true);
    REQUIRE(valueOf(pathsBounds(s.drawing.find(b)->subpaths)).x0 == Catch::Approx(-9));
}

TEST_CASE("A clip group is as large as its mask", "[bounds]")
{
    AppState s;
    const NodeId art = s.drawing.addShape(testRect(0, 0, 500, 500));
    const NodeId mask = s.drawing.addShape(testRect(10, 10, 60, 60));
    s.selection.set({art, mask});
    REQUIRE(selops::makeClip(s.drawing, s.selection) != 0);
    REQUIRE(valueOf(selops::selectionBounds(s.drawing, s.selection)) == Bounds{10, 10, 60, 60});
    const SnapTargets t = gatherSnapTargets(s.drawing.document(), {}, SnapSettings{true, false});
    REQUIRE(std::ranges::find(t.xs, 500.0) == t.xs.end());
}

TEST_CASE("Paste in Front and in Back go next to the selection", "[paste]")
{
    AppState s;
    const NodeId a = addStroked(s.drawing, 0, 1);
    const NodeId b = addStroked(s.drawing, 200, 1);
    const NodeId c = addStroked(s.drawing, 400, 1);
    s.selection.only(a);
    editcmd::copy(s);
    const auto order = [&s, a] { return findNode(s.drawing.document(), findNode(s.drawing.document(), a)->parent)->children; };

    s.selection.only(b);
    editcmd::pasteInFront(s);
    const NodeId front = s.selection.ids().front();
    REQUIRE(order() == std::vector<NodeId>{a, b, front, c});
    REQUIRE(valueOf(pathsBounds(s.drawing.find(front)->subpaths)).x0 == 0);
    REQUIRE(s.drawing.undo());

    s.selection.only(b);
    editcmd::pasteInBack(s);
    REQUIRE(order() == std::vector<NodeId>{a, s.selection.ids().front(), b, c});
}

TEST_CASE("Paste on All Artboards keeps the place on each, as one step", "[paste]")
{
    AppState s;
    s.drawing.setArtboards({Artboard{"A", 0, 0, 500, 500}, Artboard{"B", 600, 40, 500, 500}});
    s.selection.only(addStroked(s.drawing, 20, 1));
    editcmd::copy(s);
    editcmd::pasteOnAllArtboards(s);
    REQUIRE(s.selection.count() == 2);
    REQUIRE(valueOf(selops::selectionBounds(s.drawing, s.selection)) == Bounds{20, 0, 720, 140});
    REQUIRE(s.drawing.undo());
    REQUIRE(s.drawing.shapes().size() == 1);
}
