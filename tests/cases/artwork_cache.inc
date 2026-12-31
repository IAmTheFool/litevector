// What the canvas repaints after an edit (core/document/artwork_cache.hpp).

TEST_CASE("Artwork cache: only an edit's area is damaged", "[drawing]")
{
    Drawing d = perftest::bigDrawing(true);
    ArtworkCache cache;
    REQUIRE(cache.update(d.document()).full);
    const auto same = cache.update(d.document());
    REQUIRE_FALSE(same.full);
    REQUIRE_FALSE(same.area.has_value());

    Shape moved = d.shapes().front();
    const Bounds before = paintBounds(moved).value_or(Bounds{});
    transformShape(moved, Affine::translation({500, 300}));
    d.beginEdit({moved.id});
    d.editShape(moved);
    const auto damage = cache.update(d.document());
    REQUIRE_FALSE(damage.full);
    REQUIRE(damage.area.has_value());
    REQUIRE(damage.area.value_or(Bounds{}) == before.united(paintBounds(moved).value_or(Bounds{})));
    d.commitEdit();
}

TEST_CASE("Artwork cache: layers know their end and what they cover", "[drawing]")
{
    const Drawing d = perftest::bigDrawing(true);
    ArtworkCache cache;
    cache.update(d.document());
    std::size_t layers = 0;
    for (const ArtworkCache::Item& item : cache.items())
        if (item.kind == PaintStep::Kind::LayerBegin)
        {
            ++layers;
            REQUIRE(cache.items()[item.end].kind == PaintStep::Kind::LayerEnd);
            REQUIRE(item.box.has_value());
        }
    REQUIRE(layers == 100);
}
