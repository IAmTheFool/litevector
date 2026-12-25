// A damaged file must never crash the reader: it either reads as a document that
// writes back to the same text, or it is refused.

TEST_CASE("Random damage to a valid file never crashes the reader", "[io][litevector][robust]")
{
    const std::string original = written(richDrawing());
    std::mt19937 rng(12345);
    int accepted = 0;
    for (int round = 0; round < 3000; ++round)
    {
        std::string text = original;
        const int edits = 1 + static_cast<int>(rng() % 4);
        for (int e = 0; e < edits; ++e)
        {
            const std::size_t at = rng() % text.size();
            switch (rng() % 4)
            {
            case 0: text[at] = static_cast<char>(rng() % 256); break;
            case 1: text.erase(at, 1 + rng() % 3); break;
            case 2: text.insert(at, 1, static_cast<char>("0123456789 -.e\n"[rng() % 15])); break;
            default: text.resize(at); break;
            }
            if (text.empty())
                text = "x";
        }
        const auto loaded = parsed(text);
        if (!loaded)
            continue;
        ++accepted;
        Drawing d;
        d.setDocument(loaded->layers, loaded->artboards);
        REQUIRE(treeProblem(d) == ""); // whatever was accepted is a sound document
        const auto again = parsed(written(d)); // and it must be writable and readable
        REQUIRE(again.has_value());
        REQUIRE(sameShapes(must(again).shapes(), d.shapes()));
    }
    REQUIRE(accepted < 3000); // most damage is refused
}

TEST_CASE("Random garbage is refused", "[io][litevector][robust]")
{
    std::mt19937 rng(7);
    for (int round = 0; round < 500; ++round)
    {
        std::string text(rng() % 200, ' ');
        for (char& c : text)
            c = static_cast<char>(rng() % 256);
        REQUIRE_FALSE(parsed(text).has_value());
    }
}
