// Live corners on any path (step 14.2).

namespace
{
Path triangle()
{
    Path p;
    p.closed = true;
    p.anchors = {Anchor{{0, 0}, {}, {}, false}, Anchor{{100, 0}, {}, {}, false}, Anchor{{0, 100}, {}, {}, false}};
    return p;
}

Path withRadius(Path p, double r)
{
    for (Anchor& a : p.anchors)
        a.radius = r;
    return p;
}
} // namespace

TEST_CASE("Live corners: a square gets true quarter circles", "[corners][live]")
{
    const Path source = withRadius(shape::rectPath(Bounds{0, 0, 100, 100}), 20);
    const Path p = livecorner::rounded(source);
    REQUIRE(p.anchors.size() == 8);
    for (const Anchor& a : p.anchors)
    {
        CHECK(a.radius == 0);
        const Point centre{a.pos.x < 50 ? 20.0 : 80.0, a.pos.y < 50 ? 20.0 : 80.0};
        CHECK(distance(a.pos, centre) == Catch::Approx(20));
    }
    CHECK(source.anchors.size() == 4); // the source is untouched
    CHECK(livecorner::rounded(withRadius(source, 0)) == withRadius(source, 0));
}

TEST_CASE("Live corners: too large a radius shrinks to fit", "[corners][live]")
{
    const Path p = livecorner::rounded(withRadius(shape::rectPath(Bounds{0, 0, 100, 100}), 500));
    CHECK(p.anchors.size() == 4); // neighbouring arcs meet: a circle
    for (const Anchor& a : p.anchors)
        CHECK(distance(a.pos, Point{50, 50}) == Catch::Approx(50));
}

TEST_CASE("Live corners: sharp angles, types, curves and open ends", "[corners][live]")
{
    const Path round = livecorner::rounded(withRadius(triangle(), 10));
    CHECK(round.anchors.size() == 8); // the two 135 degree turns take two arcs each

    Path chamfer = withRadius(shape::rectPath(Bounds{0, 0, 100, 100}), 10);
    for (Anchor& a : chamfer.anchors)
        a.corner = shape::CornerType::Chamfer;
    for (const Anchor& a : livecorner::rounded(chamfer).anchors)
        CHECK((isZero(a.in) && isZero(a.out)));

    Path open = withRadius(triangle(), 10);
    open.closed = false;
    const Path cut = livecorner::rounded(open);
    CHECK(cut.anchors.front().pos == Point{0, 0});
    CHECK(cut.anchors.back().pos == Point{0, 100});

    // A smooth path has no corners.
    CHECK(livecorner::corners(shape::ellipsePath(Bounds{0, 0, 40, 20})).empty());

    // A corner between two curves.
    Path curved = triangle();
    curved.anchors[0].out = {30, -20};
    curved.anchors[1].in = {-30, -20};
    curved.anchors[1].radius = 10;
    const Path bent = livecorner::rounded(curved);
    CHECK(bent.anchors.size() == 4);
    for (const Anchor& a : bent.anchors)
        CHECK((std::isfinite(a.pos.x) && std::isfinite(a.out.x)));
}

TEST_CASE("Live corners: scaling, reopening and zero radius", "[corners][live]")
{
    ToolRig rig;
    const NodeId id = rig.drawing.addShape(testRect(0, 0, 100, 100));
    Shape s = *rig.drawing.find(id);
    s.subpaths[0].anchors[2].radius = 12.5;
    s.subpaths[0].anchors[2].corner = shape::CornerType::Inverted;
    rig.drawing.replaceShapes({s});

    std::ostringstream text;
    litevector::write(text, rig.drawing);
    std::istringstream in(text.str());
    Drawing reopened;
    REQUIRE(litevector::read(in, reopened));
    CHECK(reopened.shapes().front().subpaths == s.subpaths);

    transformShape(s, Affine{2, 0, 0, 2, 0, 0});
    CHECK(s.subpaths[0].anchors[2].radius == Catch::Approx(25));
    s.subpaths[0].anchors[2].radius = 0;
    CHECK(drawnPaths(s).begin()->anchors.size() == 4);
}

TEST_CASE("Live corners: dragging a widget with Direct Select", "[corners][live][direct]")
{
    ToolRig rig;
    const NodeId id = rig.drawing.addShape(testRect(0, 0, 100, 100));
    rig.selection.only(id);
    DirectSelectTool tool;
    const auto radius = [&](std::size_t i) { return rig.drawing.find(id)->subpaths[0].anchors[i].radius; };
    auto all = cornerops::widgets(rig.drawing, rig.selection, rig.px);
    REQUIRE(all.size() == 4);

    dragWith(tool, rig, all[0].at, all[0].at + Point{20, 20});
    CHECK(radius(0) == Catch::Approx(20)); // the ring follows the pointer
    CHECK(radius(2) == radius(0)); // no anchor chosen: all corners
    CHECK(rig.drawing.find(id)->subpaths[0].anchors[0].pos == Point{0, 0});

    all = cornerops::widgets(rig.drawing, rig.selection, rig.px);
    clickWith(tool, rig, all[0].at, withMods(false, true));
    CHECK(rig.drawing.find(id)->subpaths[0].anchors[3].corner == shape::CornerType::Inverted);

    all = cornerops::widgets(rig.drawing, rig.selection, rig.px);
    dragWith(tool, rig, all[0].at, Point{-50, -50});
    CHECK(radius(0) == 0);
    CHECK(radius(3) == 0);

    rig.selection.addAnchor(AnchorRef{id, 0, 1});
    all = cornerops::widgets(rig.drawing, rig.selection, rig.px);
    REQUIRE(all.size() == 1);
    dragWith(tool, rig, all[0].at, all[0].at + Point{-10, 10});
    CHECK(radius(1) > 0);
    CHECK(radius(0) == 0);
}
