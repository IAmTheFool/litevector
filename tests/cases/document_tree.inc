// The tree of layers, groups and shapes: its rules, and the edits that change it.

namespace
{
// Three shapes in the first layer, grouped as the test needs.
struct TreeRig
{
    Drawing d;
    std::vector<NodeId> ids;
    TreeRig(int n = 4)
    {
        std::vector<Shape> shapes;
        for (int i = 0; i < n; ++i)
            shapes.push_back(testRect(i * 10, 0, i * 10 + 5, 5));
        ids = d.addShapes(shapes);
    }
    const Document& doc() const { return d.document(); }
};

std::vector<NodeId> drawingOrder(const Drawing& d)
{
    std::vector<NodeId> out;
    for (const Shape& s : d.shapes())
        out.push_back(s.id);
    return out;
}
} // namespace

TEST_CASE("A new document has a root, one layer and one artboard, and is sound", "[tree]")
{
    const Drawing d;
    REQUIRE(treeProblem(d) == "");
    REQUIRE(d.document().artboards.size() == 1);
    REQUIRE(findNode(d.document(), firstLayer(d.document()))->info.name == "Layer 1");
    REQUIRE(d.shapes().empty());
}

TEST_CASE("validateDocument names each rule that is broken", "[tree]")
{
    auto problem = [](const std::function<void(Document&)>& spoil)
    {
        Document doc = makeDocument(100, 100, 1, 2);
        attachSubtree(doc, 2, 0, Subtree{3, {}, Group{}, {Subtree{4, {}, testRect(0, 0, 1, 1), {}}}});
        REQUIRE_FALSE(validateDocument(doc).has_value());
        spoil(doc);
        return validateDocument(doc).value_or("");
    };
    REQUIRE(problem([](Document& d) { d.nodes.erase(1); d.root = 0; }) == "no root");
    REQUIRE(problem([](Document& d) { d.artboards.clear(); }) == "no artboard");
    REQUIRE(problem([](Document& d) { d.artboards[0].width = 0; }) == "bad artboard");
    REQUIRE(problem([](Document& d) { d.nodes[1].children.clear(); }) == "no layer");
    REQUIRE(problem([](Document& d) { d.nodes[3].children.clear(); d.nodes.erase(4); }) == "an empty group");
    REQUIRE(problem([](Document& d) { d.nodes[4].parent = 2; }) == "a child names another parent");
    REQUIRE(problem([](Document& d) { d.nodes[3].children.push_back(99); }) == "a child is missing");
    REQUIRE(problem([](Document& d) { d.nodes[2].info.name = "a\nb"; }) == "bad name");
    REQUIRE(problem([](Document& d) { std::get<Shape>(d.nodes[4].content).id = 77; }) == "a shape's id differs from its node's");
    REQUIRE(problem([](Document& d) { d.nodes[3].children.push_back(4); }) == "a node is reachable twice");
    REQUIRE(problem([](Document& d) { d.nodes[5] = Node{5, 2, {}, {}, Group{}}; }) == "a node is not reachable from the root");
    REQUIRE(problem([](Document& d) { Shape s = testRect(0, 0, 1, 1); s.id = 3; d.nodes[3].content = s; }) ==
            "a node is in a parent that cannot hold it"); // a shape that holds a shape
}

TEST_CASE("canContain is the one rule of what holds what", "[tree]")
{
    const NodeContent root = Root{}, layer = Layer{}, group = Group{}, shape = Shape{};
    REQUIRE(canContain(root, layer));
    REQUIRE_FALSE(canContain(root, group));
    REQUIRE_FALSE(canContain(root, shape));
    for (const NodeContent& parent : {layer, group})
    {
        REQUIRE(canContain(parent, group));
        REQUIRE(canContain(parent, shape));
        REQUIRE(canContain(parent, layer) == isLayer(parent)); // sublayers
        REQUIRE_FALSE(canContain(parent, root));
    }
    REQUIRE_FALSE(canContain(shape, shape));
    REQUIRE_FALSE(canContain(shape, group));
}

TEST_CASE("toSubtree, detachSubtree and attachSubtree are inverses", "[tree]")
{
    TreeRig r;
    REQUIRE(r.d.group({r.ids[1], r.ids[2]}));
    const NodeId group = parentOf(r.d, r.ids[1]);
    Document doc = r.doc();
    const Document before = doc;
    const std::size_t at = indexInParent(doc, group);
    const Subtree t = detachSubtree(doc, group);
    REQUIRE(doc.nodes.size() == before.nodes.size() - 3);
    REQUIRE(t.id == group);
    REQUIRE(t.children.size() == 2);
    attachSubtree(doc, firstLayer(doc), at, t);
    REQUIRE(doc == before);
    // without ids the copy can be put in again as new nodes
    const Subtree bare = toSubtree(before, group, false);
    REQUIRE(bare.id == 0);
    REQUIRE(std::get<Shape>(bare.children[0].content).id == 0);
}

TEST_CASE("coverRoots stands a whole group for its shapes and leaves a half-chosen one alone", "[tree][group]")
{
    TreeRig r(5);
    REQUIRE(r.d.group({r.ids[1], r.ids[2]}));
    const NodeId g = parentOf(r.d, r.ids[1]);
    auto roots = [&](std::vector<NodeId> chosen) { return coverRoots(r.doc(), {chosen.begin(), chosen.end()}); };
    REQUIRE(roots({r.ids[0]}) == std::vector<NodeId>{r.ids[0]});
    REQUIRE(roots({r.ids[1]}) == std::vector<NodeId>{r.ids[1]}); // half a group: the shape
    REQUIRE(roots({r.ids[1], r.ids[2]}) == std::vector<NodeId>{g});
    REQUIRE(roots({r.ids[4], r.ids[2], r.ids[1], r.ids[0]}) == std::vector<NodeId>{r.ids[0], g, r.ids[4]}); // drawing order
    REQUIRE(roots({}).empty());
    REQUIRE(roots({12345}).empty());
}

TEST_CASE("Group puts the shapes in a new group above the topmost, keeping the drawing order", "[tree][group]")
{
    TreeRig r(5);
    const auto order = drawingOrder(r.d);
    REQUIRE(r.d.group({r.ids[1], r.ids[3]}));
    REQUIRE(treeProblem(r.d) == "");
    REQUIRE(parentOf(r.d, r.ids[1]) == parentOf(r.d, r.ids[3]));
    // shape 2 was between them; it is now below the group, and shape 4 above it
    const Node& layer = *findNode(r.doc(), firstLayer(r.doc()));
    REQUIRE(layer.children.size() == 4);
    REQUIRE(layer.children[0] == r.ids[0]);
    REQUIRE(layer.children[1] == r.ids[2]);
    REQUIRE(layer.children[2] == parentOf(r.d, r.ids[1]));
    REQUIRE(layer.children[3] == r.ids[4]);
    REQUIRE(r.d.undo());
    REQUIRE(drawingOrder(r.d) == order);
    REQUIRE(treeProblem(r.d) == "");
    REQUIRE(r.d.redo());
    REQUIRE(inGroup(r.d, r.ids[3]));
}

TEST_CASE("Group needs two things, and nests a group as one member", "[tree][group]")
{
    TreeRig r(4);
    REQUIRE(r.d.group({r.ids[0]}) == 0);
    REQUIRE(r.d.group({}) == 0);
    REQUIRE(r.d.group({r.ids[0], 4242}) == 0); // an id that is not in the document counts for nothing
    const NodeId inner = r.d.group({r.ids[0], r.ids[1]});
    REQUIRE(inner != 0);
    REQUIRE(r.d.group({inner}) == 0); // one group is one thing
    const NodeId outer = r.d.group({inner, r.ids[2]});
    REQUIRE(outer != 0);
    REQUIRE(parentOf(r.d, inner) == outer);
    REQUIRE(isGroup(findNode(r.doc(), outer)->content));
    REQUIRE(findNode(r.doc(), outer)->children.size() == 2);
    REQUIRE(treeProblem(r.d) == "");
}

TEST_CASE("Group refuses to go deeper than kMaxDepth", "[tree][group]")
{
    TreeRig r(2);
    NodeId top = r.d.group(r.ids);
    int made = 0;
    while (top != 0) // each time the group so far and one new shape make a new group
    {
        REQUIRE(treeProblem(r.d) == "");
        REQUIRE(++made < 200);
        top = r.d.group({top, r.d.addShape(testRect(0, 0, 1, 1))});
    }
    // the layer is at level 1, so the groups can stack until the first shape sits at kMaxDepth
    REQUIRE(made == kMaxDepth - 2);
    REQUIRE(depthOf(r.doc(), r.ids[0]) == kMaxDepth);
    REQUIRE(treeProblem(r.d) == "");
}

TEST_CASE("Ungroup dissolves a group one level and puts its children where it was", "[tree][group]")
{
    TreeRig r(5);
    const NodeId inner = r.d.group({r.ids[1], r.ids[2]});
    const NodeId outer = r.d.group({inner, r.ids[3]}); // a group in a group
    const auto order = drawingOrder(r.d);
    REQUIRE(r.d.ungroup({outer}));
    REQUIRE(treeProblem(r.d) == "");
    REQUIRE(inGroup(r.d, r.ids[1])); // the inner group is still there
    REQUIRE_FALSE(inGroup(r.d, r.ids[3]));
    REQUIRE(drawingOrder(r.d) == order);
    REQUIRE(r.d.ungroup({inner}));
    REQUIRE_FALSE(inGroup(r.d, r.ids[1]));
    REQUIRE(findNode(r.doc(), firstLayer(r.doc()))->children == r.ids);
    REQUIRE_FALSE(r.d.ungroup({r.ids[0], r.ids[1]})); // nothing to dissolve
    r.d.undo();
    r.d.undo();
    REQUIRE(drawingOrder(r.d) == order);
    REQUIRE(treeProblem(r.d) == "");
}

TEST_CASE("Ungroup of several groups in one layer keeps their places", "[tree][group]")
{
    TreeRig r(6);
    const NodeId g1 = r.d.group({r.ids[0], r.ids[1]});
    const NodeId g2 = r.d.group({r.ids[2], r.ids[3]});
    const NodeId g3 = r.d.group({r.ids[4], r.ids[5]});
    REQUIRE(r.d.ungroup({g1, g2, g3}));
    REQUIRE(findNode(r.doc(), firstLayer(r.doc()))->children == r.ids);
    REQUIRE(treeProblem(r.d) == "");
}

TEST_CASE("Removing every shape of a group takes the group too; some of them leaves it", "[tree][group]")
{
    TreeRig r(4);
    REQUIRE(r.d.group({r.ids[0], r.ids[1], r.ids[2]}));
    const NodeId g = parentOf(r.d, r.ids[0]);
    r.d.removeShapes({r.ids[0]});
    REQUIRE(findNode(r.doc(), g) != nullptr);
    REQUIRE(treeProblem(r.d) == "");
    r.d.removeShapes({r.ids[1], r.ids[2]});
    REQUIRE(findNode(r.doc(), g) == nullptr); // no empty group is left behind
    REQUIRE(treeProblem(r.d) == "");
    r.d.undo();
    REQUIRE(findNode(r.doc(), g) != nullptr);
    REQUIRE(inGroup(r.d, r.ids[1]));
    REQUIRE(treeProblem(r.d) == "");
    r.d.undo();
    REQUIRE(drawingOrder(r.d) == r.ids);
    REQUIRE(treeProblem(r.d) == "");
}

TEST_CASE("Removing a group's last shapes through nested groups leaves no empty group", "[tree][group]")
{
    TreeRig r(3);
    REQUIRE(r.d.group({r.ids[0], r.ids[1]}));
    REQUIRE(r.d.group({r.ids[0], r.ids[1], r.ids[2]}));
    r.d.removeShapes(r.ids);
    REQUIRE(r.d.shapes().empty());
    REQUIRE(r.doc().nodes.size() == 2); // the root and the layer
    REQUIRE(treeProblem(r.d) == "");
    r.d.undo();
    REQUIRE(r.d.shapes().size() == 3);
    REQUIRE(treeProblem(r.d) == "");
}

TEST_CASE("Arrange moves a whole group among its neighbours", "[tree][group]")
{
    TreeRig r(4);
    const NodeId g = r.d.group({r.ids[1], r.ids[2]});
    r.d.reorder({g}, ZMove::ToFront);
    REQUIRE(drawingOrder(r.d) == std::vector<NodeId>{r.ids[0], r.ids[3], r.ids[1], r.ids[2]});
    r.d.reorder({r.ids[0]}, ZMove::ToFront);
    REQUIRE(drawingOrder(r.d) == std::vector<NodeId>{r.ids[3], r.ids[1], r.ids[2], r.ids[0]});
    r.d.reorder({r.ids[0]}, ZMove::ToFront); // already there: no step
    const bool undone = r.d.undo();
    REQUIRE(undone);
    REQUIRE(drawingOrder(r.d) == std::vector<NodeId>{r.ids[0], r.ids[3], r.ids[1], r.ids[2]});
    REQUIRE(treeProblem(r.d) == "");
}

TEST_CASE("Arrange inside a group moves one member among its siblings", "[tree][group]")
{
    TreeRig r(3);
    const NodeId g = r.d.group(r.ids);
    r.d.reorder({r.ids[0]}, ZMove::ToFront); // one member of the group: it moves inside it
    REQUIRE(drawingOrder(r.d) == std::vector<NodeId>{r.ids[1], r.ids[2], r.ids[0]});
    r.d.reorder({g}, ZMove::ToFront); // the group, which is alone in its layer: no change
    REQUIRE(drawingOrder(r.d) == std::vector<NodeId>{r.ids[1], r.ids[2], r.ids[0]});
    REQUIRE(r.d.group({r.ids[1], r.ids[2]})); // a group inside the group
    r.d.reorder({r.ids[1]}, ZMove::ToFront);  // and one of its two members
    REQUIRE(drawingOrder(r.d) == std::vector<NodeId>{r.ids[2], r.ids[1], r.ids[0]});
    REQUIRE(treeProblem(r.d) == "");
}

TEST_CASE("shapes() lists the shapes in drawing order through groups and layers, and follows edits", "[tree]")
{
    TreeRig r(3);
    const ShapeList& list = r.d.shapes();
    REQUIRE(list.size() == 3);
    REQUIRE(list.front().id == r.ids[0]);
    REQUIRE(list.back().id == r.ids[2]);
    REQUIRE(std::distance(list.begin(), list.end()) == 3);
    r.d.group({r.ids[0], r.ids[2]});
    REQUIRE(r.d.shapes().size() == 3);
    REQUIRE(r.d.shapes()[1].id == r.ids[0]); // shape 0 joined shape 2 in a group, above shape 1
    REQUIRE(drawingOrder(r.d) == std::vector<NodeId>{r.ids[1], r.ids[0], r.ids[2]});
    r.d.removeShapes({r.ids[1]});
    REQUIRE(r.d.shapes().size() == 2);
}

TEST_CASE("The ids of new nodes are never reused, and undo brings nodes back with their ids", "[tree]")
{
    TreeRig r(3);
    r.d.group({r.ids[0], r.ids[1]});
    const NodeId g = parentOf(r.d, r.ids[0]);
    r.d.undo();
    REQUIRE(findNode(r.doc(), g) == nullptr);
    const NodeId again = r.d.addShape(testRect(0, 0, 1, 1));
    REQUIRE(again != g); // the group's id was used once and is not handed out again
    r.d.undo();
    r.d.redo();
    REQUIRE(findNode(r.doc(), again) != nullptr); // redo makes the same node
}

TEST_CASE("Random edits, undone and redone, keep the tree sound and return exactly", "[tree][random]")
{
    std::mt19937 rng(2024);
    for (int round = 0; round < 40; ++round)
    {
        Drawing d;
        d.setDocument({testRect(0, 0, 1, 1), testRect(1, 1, 2, 2), testRect(2, 2, 3, 3)}, 816, 1056); // a fresh history
        const Document start = d.document();
        for (int i = 0; i < 40; ++i)
        {
            std::vector<NodeId> pick;
            for (const Shape& s : d.shapes())
                if (rng() % 3 == 0)
                    pick.push_back(s.id);
            switch (rng() % 8)
            {
            case 0: d.addShape(testRect(static_cast<double>(rng() % 50), static_cast<double>(rng() % 50), 60, 60)); break;
            case 1: d.group(pick); break;
            case 2: d.ungroup(pick); break;
            case 3: d.removeShapes(pick); break;
            case 4: d.reorder(pick, static_cast<ZMove>(rng() % 4)); break;
            case 5:
            {
                std::vector<Shape> moved;
                for (NodeId id : pick)
                {
                    Shape s = *d.find(id);
                    s.subpaths = transformed(s.subpaths, Affine::translation({3, 4}));
                    moved.push_back(s);
                }
                d.replaceShapes(moved);
                break;
            }
            case 6: d.setSize(100 + static_cast<int>(rng() % 500), 100); break;
            default: d.addShapes({testRect(0, 0, 5, 5), testRect(5, 5, 9, 9)}); break;
            }
            REQUIRE(treeProblem(d) == "");
        }
        const Document end = d.document();
        while (d.undo())
            REQUIRE(treeProblem(d) == "");
        REQUIRE(d.document() == start); // every edit undone: the document as it began
        while (d.redo())
            REQUIRE(treeProblem(d) == "");
        REQUIRE(d.document() == end); // and every one redone: as it ended
    }
}
