// Isolation mode: double-click enters a group, Esc leaves it (step 2.3).
namespace
{
// A layer with a loose shape at x = 100 and a group of two shapes at x = 0 and 20,
// the group inside another group with a shape at x = 40. Returns their ids.
struct Nest
{
    NodeId loose, a, b, inner, c, outer;
};

Nest makeNest(AppState& s)
{
    Nest n{};
    n.loose = drawSquare(s, 100);
    n.a = drawSquare(s, 0);
    n.b = drawSquare(s, 20);
    n.inner = s.drawing.group({n.a, n.b});
    n.c = drawSquare(s, 40);
    n.outer = s.drawing.group({n.inner, n.c});
    s.selection.clear();
    return n;
}
Point inside(double x) { return Point{x + 5, 3}; } // on a square drawn at x
} // namespace

TEST_CASE("Isolation: double-click enters a group and selects what was clicked", "[isolation]")
{
    AppState s;
    const Nest n = makeNest(s);

    REQUIRE_FALSE(isocmd::enterAt(s, inside(100))); // a shape in no group
    REQUIRE_FALSE(isocmd::enterAt(s, Point{500, 500})); // nothing
    REQUIRE(s.scope.isolation(s.drawing.document()) == 0);

    REQUIRE(isocmd::enterAt(s, inside(0)));
    REQUIRE(s.scope.isolation(s.drawing.document()) == n.outer);
    REQUIRE(s.selection.ids() == std::vector<NodeId>{n.inner}); // the unit inside the outer group

    // Nested groups: another double-click goes one level deeper.
    REQUIRE(isocmd::enterAt(s, inside(0)));
    REQUIRE(s.scope.isolation(s.drawing.document()) == n.inner);
    REQUIRE(s.selection.ids() == std::vector<NodeId>{n.a});
    REQUIRE(s.scope.trail(s.drawing.document()).size() == 3); // layer, outer, inner
}

TEST_CASE("Isolation: inside a group only its own contents can be picked or receive shapes", "[isolation]")
{
    AppState s;
    const Nest n = makeNest(s);
    REQUIRE(isocmd::enterAt(s, inside(40))); // the shape c of the outer group
    REQUIRE(s.scope.isolation(s.drawing.document()) == n.outer);

    const ToolContext ctx = s.toolContext();
    REQUIRE_FALSE(ctx.hit(inside(100)).has_value()); // outside: out of reach
    REQUIRE(ctx.hit(inside(40)) == n.c);

    selops::selectAll(s.drawing, s.selection, s.scope.isolation(s.drawing.document()));
    REQUIRE(s.selection.ids() == std::vector<NodeId>{n.inner, n.c});

    const NodeId added = drawSquare(s, 200); // drawSquare asks insertParent
    REQUIRE(findNode(s.drawing.document(), added)->parent == n.outer);
}

TEST_CASE("Isolation: leaving steps out one level and clears the selection", "[isolation]")
{
    AppState s;
    const Nest n = makeNest(s);
    REQUIRE_FALSE(isocmd::leave(s)); // not inside a group
    isocmd::enterAt(s, inside(0));
    isocmd::enterAt(s, inside(0));
    REQUIRE(s.scope.isolation(s.drawing.document()) == n.inner);

    REQUIRE(isocmd::leave(s));
    REQUIRE(s.scope.isolation(s.drawing.document()) == n.outer);
    REQUIRE(s.selection.empty());
    REQUIRE(isocmd::leave(s));
    REQUIRE(s.scope.isolation(s.drawing.document()) == 0);
    REQUIRE_FALSE(isocmd::leave(s));
}

TEST_CASE("Isolation: the breadcrumb goes straight to a level", "[isolation]")
{
    AppState s;
    const Nest n = makeNest(s);
    isocmd::enterAt(s, inside(0));
    isocmd::enterAt(s, inside(0));
    REQUIRE(isocmd::goTo(s, n.outer));
    REQUIRE(s.scope.isolation(s.drawing.document()) == n.outer);
    REQUIRE_FALSE(isocmd::goTo(s, n.outer)); // already there
    REQUIRE(isocmd::goTo(s, 0));
    REQUIRE(s.scope.isolation(s.drawing.document()) == 0);
}

TEST_CASE("Isolation: a group that is deleted, hidden or locked ends it; editing inside is undoable", "[isolation]")
{
    AppState s;
    const Nest n = makeNest(s);
    isocmd::enterAt(s, inside(40));
    layercmd::toggleLocked(s, n.outer);
    REQUIRE(s.scope.isolation(s.drawing.document()) == 0);
    layercmd::toggleLocked(s, n.outer);

    isocmd::enterAt(s, inside(40));
    selops::selectAll(s.drawing, s.selection, s.scope.isolation(s.drawing.document()));
    editcmd::deleteSelection(s); // every child gone: the group goes too
    REQUIRE(findNode(s.drawing.document(), n.outer) == nullptr);
    REQUIRE(s.scope.isolation(s.drawing.document()) == 0);
    REQUIRE(s.undo());
    REQUIRE(findNode(s.drawing.document(), n.outer) != nullptr);
}

TEST_CASE("Isolation: a click on a Layers row outside the group leaves it", "[isolation]")
{
    AppState s;
    const Nest n = makeNest(s);
    isocmd::enterAt(s, inside(0));
    layercmd::clickRow(s, n.c, false); // inside the outer group: stays
    REQUIRE(s.scope.isolation(s.drawing.document()) == n.outer);
    layercmd::clickRow(s, n.loose, false);
    REQUIRE(s.scope.isolation(s.drawing.document()) == 0);
    REQUIRE(s.selection.ids() == std::vector<NodeId>{n.loose});
}
