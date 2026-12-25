// The Layers panel's commands and rows (step 2.1).
namespace
{
NodeId drawSquare(AppState& s, double x)
{
    Shape shape;
    Path path;
    path.closed = true;
    for (Point p : {Point{x, 0}, Point{x + 10, 0}, Point{x + 10, 10}})
    {
        Anchor a;
        a.pos = p;
        path.anchors.push_back(a);
    }
    shape.subpaths = {path};
    return s.drawing.addShape(std::move(shape), s.scope.insertParent(s.drawing.document()));
}

std::vector<NodeId> layersOf(const AppState& s)
{
    return findNode(s.drawing.document(), s.drawing.document().root)->children;
}

// Runs `edit`, then checks that one undo takes it back and one redo repeats it.
template <class Edit>
void oneStep(AppState& s, Edit edit)
{
    const Document before = s.drawing.document();
    edit();
    const Document after = s.drawing.document();
    REQUIRE_FALSE(after == before);
    REQUIRE_FALSE(validateDocument(after));
    REQUIRE(s.undo());
    REQUIRE(s.drawing.document() == before);
    REQUIRE(s.redo());
    REQUIRE(s.drawing.document() == after);
}
} // namespace

TEST_CASE("Layers: add, rename, move and delete are one undo step each", "[layers]")
{
    AppState s;
    const NodeId first = layersOf(s).front();

    oneStep(s, [&] { layercmd::addLayer(s); });
    const NodeId second = layersOf(s).back();
    REQUIRE(findNode(s.drawing.document(), second)->info.name == "Layer 2");

    layercmd::clickRow(s, second, false);
    oneStep(s, [&] { layercmd::rename(s, second, "Ink"); });
    REQUIRE(findNode(s.drawing.document(), second)->info.name == "Ink");

    oneStep(s, [&] { layercmd::move(s, ZMove::Backward); });
    REQUIRE(layersOf(s) == std::vector<NodeId>{second, first});
    REQUIRE(s.scope.layer(s.drawing.document()) == second);

    oneStep(s, [&] { layercmd::remove(s); });
    REQUIRE(layersOf(s) == std::vector<NodeId>{first});
    REQUIRE(s.scope.layer(s.drawing.document()) == first);
}

TEST_CASE("Layers: the last layer stays, and a locked one is left alone", "[layers]")
{
    AppState s;
    layercmd::remove(s);
    REQUIRE(layersOf(s).size() == 1);
    REQUIRE_FALSE(s.drawing.canUndo());

    s.drawing.setDocument({Subtree{0, NodeInfo{"Locked", true, true}, Layer{}, {}}, Subtree{0, NodeInfo{"Free"}, Layer{}, {}}}, {});
    const NodeId locked = layersOf(s).front();
    layercmd::clickRow(s, locked, false);
    layercmd::remove(s);
    layercmd::move(s, ZMove::Forward);
    layercmd::rename(s, locked, "x");
    layercmd::askRename(s, locked);
    REQUIRE_FALSE(s.drawing.canUndo());
    REQUIRE_FALSE(s.overlays().any());
}

TEST_CASE("Layers: new shapes go to the active layer, rows select and act on them", "[layers]")
{
    AppState s;
    const NodeId bottom = layersOf(s).front();
    layercmd::addLayer(s);
    const NodeId top = layersOf(s).back();
    const NodeId a = drawSquare(s, 0);
    const NodeId b = drawSquare(s, 20);
    REQUIRE(findNode(s.drawing.document(), a)->parent == top);

    layercmd::clickRow(s, bottom, false);
    const NodeId c = drawSquare(s, 40);
    REQUIRE(findNode(s.drawing.document(), c)->parent == bottom);

    layercmd::clickRow(s, a, false);
    REQUIRE(s.scope.layer(s.drawing.document()) == top);
    REQUIRE(layercmd::target(s) == a);
    oneStep(s, [&] { layercmd::move(s, ZMove::Forward); });
    REQUIRE(findNode(s.drawing.document(), top)->children == std::vector<NodeId>{b, a});

    layercmd::clickRow(s, b, true);
    REQUIRE(layercmd::target(s) == 0);
    oneStep(s, [&] { layercmd::remove(s); });
    REQUIRE(findNode(s.drawing.document(), top)->children.empty());
}

TEST_CASE("Layers: rows run from the top of the stack and follow open and closed", "[layers]")
{
    AppState s;
    const NodeId layer = layersOf(s).front();
    const NodeId a = drawSquare(s, 0);
    const NodeId b = drawSquare(s, 20);
    const NodeId c = drawSquare(s, 40);
    const NodeId g = s.drawing.group({a, b});

    auto ids = [&]
    {
        std::vector<NodeId> out;
        for (const LayerRow& r : layerRows(s.drawing.document(), s.layersToggled))
            out.push_back(r.id);
        return out;
    };
    REQUIRE(ids() == std::vector<NodeId>{layer, c, g}); // a group starts closed
    layercmd::toggleOpen(s, g);
    REQUIRE(ids() == std::vector<NodeId>{layer, c, g, b, a});
    layercmd::toggleOpen(s, layer);
    REQUIRE(ids() == std::vector<NodeId>{layer});
}

TEST_CASE("Layers: only the rows in view are painted", "[layers]")
{
    REQUIRE(visibleRows(0, 24, 100, 1000) == std::pair<std::size_t, std::size_t>{0, 5});
    REQUIRE(visibleRows(30, 24, 48, 1000) == std::pair<std::size_t, std::size_t>{1, 4});
    REQUIRE(visibleRows(0, 24, 100, 2) == std::pair<std::size_t, std::size_t>{0, 2});
    REQUIRE(visibleRows(500, 24, 100, 2) == std::pair<std::size_t, std::size_t>{2, 2});
}

TEST_CASE("Layers: typed names are cleaned without cutting a character", "[layers]")
{
    REQUIRE(cleanName("a\tb\nc") == "abc");
    const std::string longName = std::string(kMaxNameBytes - 1, 'x') + "\xC3\xA9";
    REQUIRE(cleanName(longName) == std::string(kMaxNameBytes - 1, 'x'));
    REQUIRE(prevChar("a\xC3\xA9", 3) == 1);
    REQUIRE(nextChar("a\xC3\xA9", 1) == 3);
}

TEST_CASE("Deleting anchors that empties one shape and trims another is one step", "[layers][ops]")
{
    AppState s;
    const NodeId a = drawSquare(s, 0);
    const NodeId b = drawSquare(s, 50);
    s.selection.addAnchor({a, 0, 0});
    for (std::size_t i = 0; i < 3; ++i)
        s.selection.addAnchor({b, 0, i});
    oneStep(s, [&] { selops::deleteAnchors(s.drawing, s.selection); });
    REQUIRE(s.drawing.find(b) == nullptr);
}

TEST_CASE("Layers: an opened document starts on its top layer", "[layers]")
{
    AppState s;
    litevector::Loaded loaded;
    loaded.layers = {Subtree{0, NodeInfo{"Low"}, Layer{}, {}}, Subtree{0, NodeInfo{"High"}, Layer{}, {}}};
    loaded.artboards = {Artboard{"A", 0, 0, 100, 100}};
    s.adoptLoaded(std::move(loaded), "two.litevector");
    REQUIRE(s.scope.layer(s.drawing.document()) == layersOf(s).back());
}

TEST_CASE("Show, hide and lock: one undo step, and what is hidden or locked cannot be edited", "[layers][visibility]")
{
    AppState s;
    const NodeId layer = layersOf(s).front();
    const NodeId a = drawSquare(s, 0);
    const NodeId b = drawSquare(s, 20);
    s.selection.set({a, b});

    oneStep(s, [&] { layercmd::toggleLocked(s, a); });
    REQUIRE(findNode(s.drawing.document(), a)->info.locked);
    REQUIRE(s.selection.ids() == std::vector<NodeId>{b}); // locked: out of the selection
    REQUIRE_FALSE(isSelectable(s.drawing.document(), a));

    // The lock of a layer takes in what is in it; the eye likewise.
    oneStep(s, [&] { layercmd::toggleLocked(s, layer); });
    REQUIRE(s.selection.empty());
    REQUIRE_FALSE(isEditable(s.drawing.document(), b));
    layercmd::toggleLocked(s, layer);
    REQUIRE(isEditable(s.drawing.document(), b)); // unlocking a locked node works

    s.selection.only(b);
    oneStep(s, [&] { layercmd::toggleVisible(s, layer); });
    REQUIRE(s.selection.empty());
    REQUIRE(shownShapes(s.drawing.document()).empty());
    REQUIRE(allShapes(s.drawing.document()).size() == 2);
    layercmd::toggleVisible(s, layer);
    REQUIRE(shownShapes(s.drawing.document()).size() == 2);
}

TEST_CASE("Show, hide and lock: hidden shapes are not exported, locked ones are", "[layers][visibility]")
{
    AppState s;
    const NodeId a = drawSquare(s, 0);
    drawSquare(s, 50);
    const auto count = [&]
    {
        const std::string svg = svg::toString(s.drawing);
        std::size_t n = 0;
        for (std::size_t at = svg.find("<path"); at != std::string::npos; at = svg.find("<path", at + 1))
            ++n;
        return n;
    };
    REQUIRE(count() == 2);
    layercmd::toggleLocked(s, a);
    REQUIRE(count() == 2);
    layercmd::toggleVisible(s, a);
    REQUIRE(count() == 1);
}

TEST_CASE("Show, hide and lock: a hidden or locked layer takes no new shapes, and the file keeps the flags", "[layers][visibility]")
{
    AppState s;
    const NodeId layer = layersOf(s).front();
    layercmd::toggleVisible(s, layer);
    REQUIRE(s.scope.insertParent(s.drawing.document()) == 0);
    layercmd::toggleVisible(s, layer);
    layercmd::toggleLocked(s, layer);
    REQUIRE(s.scope.insertParent(s.drawing.document()) == 0);

    std::stringstream ss;
    litevector::write(ss, s.drawing);
    auto loaded = litevector::parse(ss);
    REQUIRE(loaded.has_value());
    REQUIRE(must(loaded).layers.at(0).info.locked);
}
