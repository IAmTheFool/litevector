// Selection: shapes and anchors by id, revisions, and pruning.

TEST_CASE("Selection selects, toggles and clears shapes", "[selection]")
{
    Selection s;
    REQUIRE(s.empty());
    s.add(3);
    s.add(5);
    REQUIRE(s.count() == 2);
    REQUIRE(s.has(3));
    s.toggle(3);
    REQUIRE_FALSE(s.has(3));
    s.toggle(7);
    REQUIRE(s.ids() == std::vector<NodeId>{5, 7});
    s.only(9);
    REQUIRE(s.ids() == std::vector<NodeId>{9});
    s.set({1, 2, 2});
    REQUIRE(s.count() == 2);
    s.clear();
    REQUIRE(s.empty());
}

TEST_CASE("Selection revision moves only on a real change", "[selection]")
{
    Selection s;
    unsigned r = s.revision();
    auto moved = [&]
    {
        const bool m = s.revision() != r;
        r = s.revision();
        return m;
    };
    s.clear();
    REQUIRE_FALSE(moved()); // already empty
    s.add(1);
    REQUIRE(moved());
    s.add(1);
    REQUIRE_FALSE(moved());
    s.set({1});
    REQUIRE_FALSE(moved());
    s.remove(99);
    REQUIRE_FALSE(moved());
    s.remove(1);
    REQUIRE(moved());
}

TEST_CASE("Selecting an anchor selects its shape; removing the shape drops its anchors", "[selection][anchors]")
{
    Selection s;
    s.addAnchor({4, 0, 1});
    REQUIRE(s.has(4));
    REQUIRE(s.hasAnchor({4, 0, 1}));
    s.addAnchor({4, 0, 2});
    s.onlyAnchor({4, 0, 3});
    REQUIRE(s.anchors().size() == 1);
    s.toggleAnchor({4, 0, 3});
    REQUIRE(s.anchors().empty());
    REQUIRE(s.has(4)); // the shape stays selected
    s.addAnchor({4, 0, 0});
    s.remove(4);
    REQUIRE(s.anchors().empty());
    s.addAnchor({4, 0, 0});
    s.clearAnchors();
    REQUIRE(s.has(4));
    REQUIRE(s.anchors().empty());
}

TEST_CASE("set and clear drop the anchors too", "[selection][anchors]")
{
    Selection s;
    s.addAnchor({1, 0, 0});
    s.set({1, 2});
    REQUIRE(s.anchors().empty());
    s.addAnchor({1, 0, 0});
    s.clear();
    REQUIRE(s.anchors().empty());
    REQUIRE(s.empty());
}

TEST_CASE("prune drops shapes that are gone and anchors that no longer exist", "[selection]")
{
    Drawing d;
    const NodeId a = d.addShape(testRect(0, 0, 1, 1)), b = d.addShape(testRect(1, 1, 2, 2));
    Selection s;
    s.set({a, b, 999});
    s.addAnchor({a, 0, 3});  // the last corner of a rectangle
    s.addAnchor({a, 0, 9});  // there is no such anchor
    s.addAnchor({77, 0, 0}); // there is no such shape
    s.prune(d.document());
    REQUIRE(s.ids() == std::vector<NodeId>{a, b});
    REQUIRE(s.anchors().size() == 1);
    REQUIRE(s.hasAnchor({a, 0, 3}));

    const unsigned r = s.revision();
    s.prune(d.document()); // nothing more to drop
    REQUIRE(s.revision() == r);
    d.removeShapes({b});
    s.prune(d.document());
    REQUIRE(s.ids() == std::vector<NodeId>{a});
    REQUIRE(s.revision() != r);
}
