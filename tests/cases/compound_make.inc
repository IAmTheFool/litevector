// Make and Release Compound Path (step 2.4).
namespace
{
NodeId box(AppState& s, double x, double y, double size, Rgba8 fill)
{
    Shape shape;
    Path path;
    path.closed = true;
    for (Point p : {Point{x, y}, Point{x + size, y}, Point{x + size, y + size}, Point{x, y + size}})
    {
        Anchor a;
        a.pos = p;
        path.anchors.push_back(a);
    }
    shape.subpaths = {path};
    shape.style.fill = fill;
    return s.drawing.addShape(std::move(shape), s.scope.insertParent(s.drawing.document()));
}
const Rgba8 kRed{200, 30, 30, 255};
const Rgba8 kBlue{30, 30, 200, 255};
} // namespace

TEST_CASE("Compound: Make joins shapes into the lowest one, with a hole", "[compound]")
{
    AppState s;
    const NodeId outer = box(s, 0, 0, 100, kRed);
    const NodeId inner = box(s, 30, 30, 40, kBlue);
    s.selection.set({outer, inner});

    oneStep(s, [&] { REQUIRE(selops::makeCompound(s.drawing, s.selection)); });
    REQUIRE(s.drawing.find(inner) == nullptr);
    const Shape* made = s.drawing.find(outer);
    REQUIRE(made != nullptr);
    REQUIRE(made->subpaths.size() == 2);
    REQUIRE(made->style.fill == kRed); // the lowest shape's look
    REQUIRE(pathsContain(made->subpaths, made->fillRule, Point{10, 10}));
    REQUIRE_FALSE(pathsContain(made->subpaths, made->fillRule, Point{50, 50})); // the hole
    REQUIRE(s.selection.ids() == std::vector<NodeId>{outer});
}

TEST_CASE("Compound: Make takes the shapes of groups, and drops groups it empties", "[compound]")
{
    AppState s;
    const NodeId a = box(s, 0, 0, 100, kRed);
    const NodeId b = box(s, 120, 0, 10, kBlue);
    const NodeId c = box(s, 140, 0, 10, kBlue);
    const NodeId g = s.drawing.group({b, c});
    s.selection.set({a, g});
    oneStep(s, [&] { selops::makeCompound(s.drawing, s.selection); });
    REQUIRE(s.drawing.find(a)->subpaths.size() == 3);
    REQUIRE(findNode(s.drawing.document(), g) == nullptr);
    REQUIRE(allShapes(s.drawing.document()).size() == 1);
}

TEST_CASE("Compound: Make needs two editable shapes", "[compound]")
{
    AppState s;
    const NodeId a = box(s, 0, 0, 10, kRed);
    const NodeId b = box(s, 20, 0, 10, kRed);
    s.selection.set({a, b});
    REQUIRE(selops::canMakeCompound(s.drawing, s.selection));
    layercmd::toggleLocked(s, b); // out of the selection
    REQUIRE_FALSE(selops::canMakeCompound(s.drawing, s.selection));
    REQUIRE_FALSE(selops::makeCompound(s.drawing, s.selection));
    REQUIRE(s.drawing.find(b)->subpaths.size() == 1);
}

TEST_CASE("Compound: Release gives one shape per path, in place, with the same look", "[compound]")
{
    AppState s;
    const NodeId below = box(s, 200, 0, 10, kBlue);
    const NodeId outer = box(s, 0, 0, 100, kRed);
    const NodeId inner = box(s, 30, 30, 40, kBlue);
    const NodeId above = box(s, 300, 0, 10, kBlue);
    s.selection.set({outer, inner});
    selops::makeCompound(s.drawing, s.selection);
    REQUIRE(selops::canReleaseCompound(s.drawing, s.selection));

    std::vector<NodeId> selected;
    oneStep(s, [&] { REQUIRE(selops::releaseCompound(s.drawing, s.selection)); selected = s.selection.ids(); });
    REQUIRE(allShapes(s.drawing.document()).size() == 4);
    const Node& layer = *findNode(s.drawing.document(), findNode(s.drawing.document(), outer)->parent);
    REQUIRE(layer.children.size() == 4);
    REQUIRE(layer.children[0] == below);
    REQUIRE(layer.children[1] == outer);
    REQUIRE(layer.children[3] == above);
    const NodeId second = layer.children[2];
    REQUIRE(s.drawing.find(outer)->subpaths.size() == 1);
    REQUIRE(s.drawing.find(second)->subpaths.size() == 1);
    REQUIRE(s.drawing.find(second)->style.fill == kRed);
    REQUIRE(selected == std::vector<NodeId>{outer, second}); // every piece is selected
    s.selection.set({outer, second});
    REQUIRE_FALSE(selops::canReleaseCompound(s.drawing, s.selection));
    REQUIRE_FALSE(selops::releaseCompound(s.drawing, s.selection)); // nothing left to split
}

TEST_CASE("Compound: Release inside a group keeps the pieces in the group", "[compound]")
{
    AppState s;
    const NodeId a = box(s, 0, 0, 100, kRed);
    const NodeId b = box(s, 30, 30, 40, kRed);
    s.selection.set({a, b});
    selops::makeCompound(s.drawing, s.selection);
    const NodeId other = box(s, 200, 0, 10, kRed);
    const NodeId g = s.drawing.group({a, other});
    s.selection.only(g);
    oneStep(s, [&] { selops::releaseCompound(s.drawing, s.selection); });
    REQUIRE(findNode(s.drawing.document(), g)->children.size() == 3);
}

TEST_CASE("Compound: a compound path survives save and open and is painted with holes in the export", "[compound]")
{
    AppState s;
    const NodeId a = box(s, 0, 0, 100, kRed);
    const NodeId b = box(s, 30, 30, 40, kBlue);
    s.selection.set({a, b});
    selops::makeCompound(s.drawing, s.selection);
    std::stringstream ss;
    litevector::write(ss, s.drawing);
    const auto loaded = litevector::parse(ss);
    REQUIRE(loaded.has_value());
    REQUIRE(must(loaded).layers.at(0).children.at(0).children.empty());
    const std::string svg = svg::toString(s.drawing);
    REQUIRE(svg.find("evenodd") != std::string::npos);
}
