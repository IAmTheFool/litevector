// Layers panel: drag and drop, Merge Down, Flatten, Release to Layers, search,
// Locate and thumbnails.

namespace
{
// Layer "Layer 1" with shapes a, b; layer "Layer 2" above it with shape c.
struct ArrangeRig
{
    AppState s;
    NodeId low = 0, high = 0, a = 0, b = 0, c = 0;
    ArrangeRig()
    {
        low = firstLayer(s.drawing.document());
        a = s.drawing.addShape(testRect(0, 0, 10, 10), low);
        b = s.drawing.addShape(testRect(20, 0, 10, 10), low);
        high = s.drawing.addLayer(low);
        c = s.drawing.addShape(testRect(40, 0, 10, 10), high);
    }
    std::vector<NodeId> in(NodeId id) const { return findNode(s.drawing.document(), id)->children; }
    bool valid() const { return !validateDocument(s.drawing.document()).has_value(); }
};
using Ids = std::vector<NodeId>;
using structure::DropWhere;
} // namespace

TEST_CASE("Layer drop: an object moves to another layer in one undo step", "[layers][drop]")
{
    ArrangeRig r;
    const Document before = r.s.drawing.document();
    REQUIRE(layercmd::drop(r.s, {r.a}, r.high, DropWhere::Into));
    CHECK(r.in(r.low) == Ids{r.b});
    CHECK(r.in(r.high) == Ids{r.c, r.a});
    CHECK(r.s.scope.activeLayer == r.high);
    CHECK(r.valid());
    r.s.undo();
    CHECK(r.s.drawing.document() == before);
}

TEST_CASE("Layer drop: above and below a row, several at once, keeping their order", "[layers][drop]")
{
    ArrangeRig r;
    REQUIRE(layercmd::drop(r.s, {r.b, r.a}, r.c, DropWhere::Below));
    CHECK(r.in(r.high) == Ids{r.a, r.b, r.c});
    REQUIRE(layercmd::drop(r.s, {r.a}, r.c, DropWhere::Above));
    CHECK(r.in(r.high) == Ids{r.b, r.c, r.a});
    REQUIRE(layercmd::drop(r.s, {r.a, r.b}, r.low, DropWhere::Into));
    CHECK(r.in(r.low) == Ids{r.b, r.a});
    CHECK(r.valid());
}

TEST_CASE("Layer drop: refused where it is not allowed or changes nothing", "[layers][drop]")
{
    ArrangeRig r;
    CHECK_FALSE(layercmd::drop(r.s, {r.a}, r.b, DropWhere::Below)); // where it is
    CHECK_FALSE(layercmd::drop(r.s, {r.a}, r.a, DropWhere::Above));
    CHECK_FALSE(layercmd::drop(r.s, {r.a}, r.high, DropWhere::Above)); // a shape beside a top layer
    CHECK_FALSE(layercmd::drop(r.s, {r.high}, r.high, DropWhere::Into));
    r.s.drawing.setNodeFlags(r.high, std::nullopt, true);
    CHECK_FALSE(layercmd::drop(r.s, {r.a}, r.high, DropWhere::Into));
    CHECK_FALSE(layercmd::drop(r.s, {r.c}, r.low, DropWhere::Into)); // out of a locked layer
}

TEST_CASE("Layer drop: layers reorder and nest, never inside themselves", "[layers][drop]")
{
    ArrangeRig r;
    const NodeId root = r.s.drawing.document().root;
    REQUIRE(layercmd::drop(r.s, {r.high}, r.low, DropWhere::Below));
    CHECK(r.in(root) == Ids{r.high, r.low});
    REQUIRE(layercmd::drop(r.s, {r.high}, r.low, DropWhere::Into));
    CHECK(r.in(root) == Ids{r.low});
    CHECK(r.in(r.low) == Ids{r.a, r.b, r.high});
    CHECK_FALSE(layercmd::drop(r.s, {r.low}, r.high, DropWhere::Into));
    CHECK(r.valid());
}

TEST_CASE("Layer drop: emptied groups go and a moved mask stops masking", "[layers][drop]")
{
    ArrangeRig r;
    const NodeId g = r.s.drawing.group({r.a, r.b}, true);
    REQUIRE(g != 0);
    REQUIRE(layercmd::drop(r.s, {r.b}, r.high, DropWhere::Into));
    CHECK_FALSE(findShape(r.s.drawing.document(), r.b)->clipping);
    REQUIRE(layercmd::drop(r.s, {r.a}, r.high, DropWhere::Into));
    CHECK(findNode(r.s.drawing.document(), g) == nullptr);
    CHECK(r.valid());
}

TEST_CASE("Merge Down keeps the order and the hidden state", "[layers][merge]")
{
    ArrangeRig r;
    r.s.drawing.setNodeFlags(r.c, false, std::nullopt);
    r.s.scope.activeLayer = r.high;
    const Document before = r.s.drawing.document();
    layercmd::mergeDown(r.s);
    CHECK(r.in(r.low) == Ids{r.a, r.b, r.c});
    CHECK(findNode(r.s.drawing.document(), r.high) == nullptr);
    CHECK_FALSE(isVisible(r.s.drawing.document(), r.c));
    CHECK(r.s.scope.activeLayer == r.low);
    CHECK(r.valid());
    const unsigned revision = r.s.drawing.revision();
    layercmd::mergeDown(r.s); // nothing below
    CHECK(r.s.drawing.revision() == revision);
    r.s.undo();
    CHECK(r.s.drawing.document() == before);
}

TEST_CASE("Flatten makes one layer and leaves hidden layers alone", "[layers][flatten]")
{
    ArrangeRig r;
    const NodeId sub = r.s.drawing.addSublayer(r.low);
    const NodeId d = r.s.drawing.addShape(testRect(0, 20, 5, 5), sub);
    const NodeId hidden = r.s.drawing.addLayer(r.high);
    r.s.drawing.setNodeFlags(hidden, false, std::nullopt);
    r.s.scope.activeLayer = r.low;
    const Document before = r.s.drawing.document();
    layercmd::flatten(r.s);
    CHECK(r.in(r.s.drawing.document().root) == Ids{r.low, hidden});
    CHECK(r.in(r.low) == Ids{r.a, r.b, d, r.c});
    CHECK(r.valid());
    r.s.undo();
    CHECK(r.s.drawing.document() == before);
}

TEST_CASE("Release to Layers gives each object a sublayer in place", "[layers][release]")
{
    ArrangeRig r;
    r.s.scope.activeLayer = r.low;
    const Document before = r.s.drawing.document();
    layercmd::releaseToLayers(r.s);
    const Ids subs = r.in(r.low);
    REQUIRE(subs.size() == 2);
    CHECK(r.in(subs[0]) == Ids{r.a});
    CHECK(r.in(subs[1]) == Ids{r.b});
    CHECK(findNode(r.s.drawing.document(), subs[0])->info.name !=
          findNode(r.s.drawing.document(), subs[1])->info.name);
    CHECK(r.valid());
    r.s.undo();
    CHECK(r.s.drawing.document() == before);
}

TEST_CASE("Layer search shows matches with the rows above them", "[layers][search]")
{
    ArrangeRig r;
    const NodeId g = r.s.drawing.group({r.a, r.b});
    r.s.drawing.rename(r.a, "Wheel");
    const auto rows = layerRows(r.s.drawing.document(), {}, "whEE");
    REQUIRE(rows.size() == 3);
    CHECK(rows[0].id == r.low);
    CHECK(rows[1].id == g);
    CHECK(rows[2].id == r.a);
    CHECK(layerRows(r.s.drawing.document(), {}, "nothing").empty());
}

TEST_CASE("Locate opens the groups above the selection and scrolls to it", "[layers][locate]")
{
    ArrangeRig r;
    r.s.drawing.group({r.a, r.b});
    r.s.selection.only(r.a);
    r.s.layersSearch = "nothing";
    layercmd::locate(r.s, 24, 24);
    CHECK(r.s.layersSearch.empty());
    const auto rows = layerRows(r.s.drawing.document(), r.s.layersToggled);
    const double at = r.s.layersScroll / 24;
    REQUIRE(at < static_cast<double>(rows.size()));
    CHECK(rows[static_cast<std::size_t>(at)].id == r.a);
}

TEST_CASE("Layer drop places: halves of a shape, middle of a container", "[layers][drop]")
{
    ArrangeRig r;
    const Document& doc = r.s.drawing.document();
    const auto rows = layerRows(doc, {}); // high, c, low, b, a
    REQUIRE(rows.size() == 5);
    const auto where = [](const std::optional<LayerDropTarget>& t)
    { return t ? std::optional<DropWhere>(t->where) : std::nullopt; };
    const auto at = [&](double row) { return where(layerDropAt(doc, rows, row)); };
    const auto moved = [&](double row) { return where(layerDropFor(r.s, rows, {r.high}, row)); };
    CHECK(at(1.2) == DropWhere::Above);
    CHECK(at(1.8) == DropWhere::Below);
    CHECK(at(2.1) == DropWhere::Above);
    CHECK(at(2.5) == DropWhere::Into);
    CHECK(at(2.9) == DropWhere::Into); // open: below is inside
    CHECK_FALSE(layerDropAt(doc, rows, 5.0));
    CHECK_FALSE(layerDropAt(doc, rows, -0.1));
    // A layer on the middle of a shape's layer goes inside; on a shape, beside it.
    CHECK(moved(2.5) == DropWhere::Into);
    CHECK(moved(4.9) == DropWhere::Below);
    CHECK_FALSE(layerDropFor(r.s, rows, {r.a}, 0.1)); // a shape beside a top layer
}

TEST_CASE("Thumbnails draw the node alone, hidden or not", "[layers][thumbnail]")
{
    ArrangeRig r;
    r.s.drawing.setNodeFlags(r.low, false, std::nullopt);
    const auto picture = raster::thumbnail(r.s.drawing.document(), r.low, 16);
    REQUIRE(picture.has_value());
    const raster::Image image = picture.value_or(raster::Image{});
    CHECK(image.rgba.size() == std::size_t{16} * 16 * 4);
    CHECK(std::any_of(image.rgba.begin(), image.rgba.end(), [](std::uint8_t v) { return v != 255; }));
    const NodeId empty = r.s.drawing.addLayer(r.high);
    CHECK_FALSE(raster::thumbnail(r.s.drawing.document(), empty, 16));
}
