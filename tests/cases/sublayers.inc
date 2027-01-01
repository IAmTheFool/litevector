// Sublayers and layer options (step 13.1).
namespace
{
const Node& nodeOf(const AppState& s, NodeId id) { return *findNode(s.drawing.document(), id); }
Layer layerOptionsOf(const AppState& s, NodeId id) { return std::get<Layer>(nodeOf(s, id).content); }

// Opens Layer Options, changes the draft and presses OK.
template <class Change>
void setOptions(AppState& s, NodeId id, Change change)
{
    layercmd::askOptions(s, id);
    change(s.optionsDraft);
    layercmd::confirmOptions(s, nodeOf(s, id).info.name);
}

std::size_t shapeSteps(const Document& doc, PaintTarget target)
{
    const auto steps = paintSteps(doc, target);
    return static_cast<std::size_t>(
        std::count_if(steps.begin(), steps.end(), [](const PaintStep& p) { return p.kind == PaintStep::Kind::Shape; }));
}
} // namespace

TEST_CASE("Sublayers: added inside the active layer, as one undo step", "[sublayers]")
{
    AppState s;
    const NodeId top = layersOf(s).front();

    oneStep(s, [&] { layercmd::addSublayer(s); });
    // (the active layer is session state: the undo above does not bring it back)
    const NodeId sub = nodeOf(s, top).children.front();
    layercmd::clickRow(s, sub, false);
    REQUIRE(nodeOf(s, sub).parent == top);
    REQUIRE(nodeOf(s, sub).info.name == "Layer 2");
    REQUIRE(layerOptionsOf(s, sub).color == layerOptionsOf(s, top).color);

    const NodeId shape = drawSquare(s, 0);
    REQUIRE(nodeOf(s, shape).parent == sub);
    REQUIRE(selectionUnit(s.drawing.document(), shape) == shape);
    layercmd::clickRow(s, shape, false);
    REQUIRE(s.scope.activeLayer == sub);
    s.selection.clear();

    // "New" goes beside the active layer, and takes its parent's color.
    layercmd::clickRow(s, sub, false);
    layercmd::addLayer(s);
    REQUIRE(nodeOf(s, s.scope.activeLayer).parent == top);
    REQUIRE(nodeOf(s, s.scope.activeLayer).info.name == "Layer 3");
    REQUIRE_FALSE(validateDocument(s.drawing.document()));
}

TEST_CASE("Sublayers: a group cannot hold a layer", "[sublayers]")
{
    REQUIRE(canContain(Layer{}, Layer{}));
    REQUIRE_FALSE(canContain(Group{}, Layer{}));
    REQUIRE_FALSE(canContain(Shape{}, Layer{}));
}

TEST_CASE("Sublayers: delete and move work among siblings", "[sublayers]")
{
    AppState s;
    const NodeId top = layersOf(s).front();
    layercmd::addSublayer(s);
    const NodeId low = s.scope.activeLayer;
    layercmd::addLayer(s);
    const NodeId high = s.scope.activeLayer;
    REQUIRE(nodeOf(s, top).children == std::vector<NodeId>{low, high});

    oneStep(s, [&] { layercmd::move(s, ZMove::Backward); });
    REQUIRE(nodeOf(s, top).children == std::vector<NodeId>{high, low});

    oneStep(s, [&] { layercmd::remove(s); });
    REQUIRE(s.scope.layer(s.drawing.document()) == low);
    oneStep(s, [&] { layercmd::remove(s); }); // the only child can go
    REQUIRE(s.scope.layer(s.drawing.document()) == top);
    REQUIRE(nodeOf(s, top).children.empty());
    REQUIRE_FALSE(s.drawing.removeLayer(top)); // the last top-level layer cannot
}

TEST_CASE("Sublayers: none inside a locked layer, and hiding is inherited", "[sublayers]")
{
    AppState s;
    const NodeId top = layersOf(s).front();
    layercmd::addSublayer(s);
    const NodeId shape = drawSquare(s, 0);

    layercmd::toggleVisible(s, top);
    REQUIRE_FALSE(isVisible(s.drawing.document(), shape));
    layercmd::toggleVisible(s, top);

    layercmd::toggleLocked(s, top);
    REQUIRE(isLocked(s.drawing.document(), shape));
    s.scope.activeLayer = top;
    REQUIRE(s.drawing.addSublayer(top) == 0);
}

TEST_CASE("Layer options: color, switches and name are one undo step", "[sublayers]")
{
    AppState s;
    const NodeId top = layersOf(s).front();
    const NodeId shape = drawSquare(s, 0);

    oneStep(s, [&] {
        layercmd::askOptions(s, top);
        s.optionsDraft.color = kLayerColors[2];
        s.optionsDraft.printable = false;
        s.optionsDraft.dim = true;
        layercmd::confirmOptions(s, "Sketch");
    });
    REQUIRE(nodeOf(s, top).info.name == "Sketch");
    REQUIRE(layerColorOf(s.drawing.document(), shape) == kLayerColors[2]);
    REQUIRE_FALSE(s.overlays().isOpen(Overlay::LayerOptions));
}

TEST_CASE("Layer options: a template is locked and can be turned off again", "[sublayers]")
{
    AppState s;
    const NodeId top = layersOf(s).front();
    const NodeId shape = drawSquare(s, 0);
    s.selection.only(shape);

    setOptions(s, top, [](Layer& l) { l.isTemplate = true; });
    REQUIRE(nodeOf(s, top).info.locked);
    REQUIRE(s.selection.empty());

    setOptions(s, top, [](Layer& l) { l.isTemplate = false; });
    REQUIRE_FALSE(nodeOf(s, top).info.locked);
}

TEST_CASE("Layer options: what each output paints", "[sublayers]")
{
    AppState s;
    const NodeId top = layersOf(s).front();
    drawSquare(s, 0);
    layercmd::addSublayer(s);
    const NodeId sub = s.scope.activeLayer;
    drawSquare(s, 20);
    const Document& doc = s.drawing.document();

    setOptions(s, sub, [](Layer& l) { l.printable = false; });
    REQUIRE(shapeSteps(doc, PaintTarget::Canvas) == 2);
    REQUIRE(shapeSteps(doc, PaintTarget::Export) == 2);
    REQUIRE(shapeSteps(doc, PaintTarget::Print) == 1);

    setOptions(s, top, [](Layer& l) { l.isTemplate = true; }); // takes the sublayer with it
    REQUIRE(shapeSteps(doc, PaintTarget::Canvas) == 2);
    REQUIRE(shapeSteps(doc, PaintTarget::Export) == 0);
    REQUIRE(shapeSteps(doc, PaintTarget::Print) == 0);
}

TEST_CASE("Layer options: dimming reaches sublayers and repaints the canvas", "[sublayers]")
{
    AppState s;
    const NodeId top = layersOf(s).front();
    layercmd::addSublayer(s);
    drawSquare(s, 0);

    ArtworkCache cache;
    cache.update(s.drawing.document());
    setOptions(s, top, [](Layer& l) { l.dim = true; });
    REQUIRE(cache.update(s.drawing.document()).full);
    REQUIRE(paintSteps(s.drawing.document()).front().dimmed);
}

TEST_CASE("Sublayers: saved and read back with their options", "[sublayers]")
{
    AppState s;
    const NodeId top = layersOf(s).front();
    layercmd::addSublayer(s);
    const NodeId sub = s.scope.activeLayer;
    drawSquare(s, 0);
    setOptions(s, sub, [](Layer& l) {
        l.color = kLayerColors[4];
        l.printable = false;
        l.dim = true;
    });

    std::ostringstream out;
    litevector::write(out, s.drawing);
    std::istringstream in(out.str());
    Drawing read;
    REQUIRE(litevector::read(in, read));
    REQUIRE_FALSE(validateDocument(read.document()));

    const Node& first = *findNode(read.document(), firstLayer(read.document()));
    REQUIRE(std::get<Layer>(first.content) == layerOptionsOf(s, top));
    const Node& inner = *findNode(read.document(), first.children.front());
    REQUIRE(std::get<Layer>(inner.content) == layerOptionsOf(s, sub));

    std::ostringstream again;
    litevector::write(again, read);
    REQUIRE(again.str() == out.str());
}
