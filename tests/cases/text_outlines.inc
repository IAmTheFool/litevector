// core/text: font outline steps become Paths.

TEST_CASE("Outline builder: a closed contour returns to one anchor", "[text]")
{
    OutlineBuilder b;
    b.moveTo({0, 0});
    b.lineTo({10, 0});
    b.lineTo({10, 10});
    b.lineTo({0, 0}); // fonts often draw the last side themselves
    b.close();
    const std::vector<Path> paths = b.take();
    REQUIRE(paths.size() == 1);
    REQUIRE(paths[0].closed);
    REQUIRE(paths[0].anchors.size() == 3);
    REQUIRE(paths[0].segment(2).isStraight());
}

TEST_CASE("Outline builder: curve handles are offsets, the closing one included", "[text]")
{
    OutlineBuilder b;
    b.moveTo({0, 0});
    b.cubicTo({0, -5}, {10, -5}, {10, 0});
    b.cubicTo({10, 5}, {0, 5}, {0, 0});
    b.close();
    const std::vector<Path> paths = b.take();
    REQUIRE(paths.size() == 1);
    REQUIRE(paths[0].anchors.size() == 2);
    REQUIRE(paths[0].anchors[0].in == Point{0, 5}); // from the dropped end
    REQUIRE(paths[0].anchors[0].out == Point{0, -5});
    REQUIRE(paths[0].anchors[1].in == Point{0, -5});
    REQUIRE(paths[0].anchors[1].out == Point{0, 5});
    REQUIRE(paths[0].anchors[1].smooth); // the handles are on one line
    REQUIRE(paths[0].anchors[0].smooth);
}

TEST_CASE("Outline builder: a loop of one curve keeps its curve", "[text]")
{
    OutlineBuilder b;
    b.moveTo({0, 0});
    b.cubicTo({10, -5}, {10, 5}, {0, 0});
    b.close();
    const std::vector<Path> paths = b.take();
    REQUIRE(paths.size() == 1);
    REQUIRE(paths[0].anchors.size() == 2); // one alone would have no segment
    REQUIRE(paths[0].segment(0).p1 == Point{10, -5});
}

TEST_CASE("Outline builder: the end of a longer curve merges with the start", "[text]")
{
    OutlineBuilder b;
    b.moveTo({0, 0});
    b.lineTo({10, 0});
    b.lineTo({10, 10});
    b.cubicTo({5, 12}, {-2, 5}, {0, 0});
    b.close();
    const std::vector<Path> paths = b.take();
    REQUIRE(paths.size() == 1);
    REQUIRE(paths[0].anchors.size() == 3);
    REQUIRE(paths[0].anchors[0].in == Point{-2, 5});
    REQUIRE(paths[0].segment(2).p1 == Point{5, 12});
    REQUIRE(paths[0].segment(2).p3 == Point{0, 0});
}

TEST_CASE("Outline builder: several contours, empty steps dropped", "[text]")
{
    OutlineBuilder b;
    b.lineTo({5, 5}); // nothing to draw from
    b.moveTo({0, 0});
    b.close();        // a lone point
    b.moveTo({0, 0});
    b.lineTo({0, 0}); // goes nowhere
    b.lineTo({4, 0});
    b.lineTo({4, 4});
    b.moveTo({1, 1}); // a move ends the contour before it
    b.lineTo({2, 1});
    b.lineTo({2, 2});
    b.close();
    b.moveTo({9, 9});
    const std::vector<Path> paths = b.take();
    REQUIRE(paths.size() == 2);
    REQUIRE_FALSE(paths[0].closed);
    REQUIRE(paths[0].anchors.size() == 3);
    REQUIRE(paths[1].closed);
    REQUIRE(b.take().empty());
}
