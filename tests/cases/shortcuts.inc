// Command names, chords and the key map (core/input/).

TEST_CASE("Shortcuts: chords are read back as written", "[keys]")
{
    for (const char* text : {"V", "Ctrl+Shift+S", "Ctrl+=", "Ctrl+Alt+Shift+8", "Shift+\\", "Del", "F5"})
        REQUIRE(valueOf(Chord::parse(text)).text() == text);
    for (const char* bad : {"", "Ctrl+", "Enter", "Esc", "Ctrl+Space", "Left", "Shift+Ctrl+S", "vv"})
        REQUIRE_FALSE(Chord::parse(bad).has_value());
}

TEST_CASE("Shortcuts: command names are unique and defaults do not clash", "[keys]")
{
    std::set<std::string> ids, keys;
    for (const commands::Command& c : commands::all())
    {
        REQUIRE(ids.insert(c.id).second);
        if (c.key.empty())
            continue;
        REQUIRE(Chord::parse(c.key).has_value());
        REQUIRE(keys.insert(c.key).second);
    }
}

TEST_CASE("Shortcuts: a key belongs to one command", "[keys]")
{
    KeyMap m;
    const Chord ctrlD = valueOf(Chord::parse("Ctrl+D"));
    REQUIRE(m.assign("object.join", ctrlD) == "transform.again");
    REQUIRE(m.commandFor(ctrlD) == "object.join");
    REQUIRE(m.chordFor("transform.again").empty());
    REQUIRE(m.assign("no.such_command", ctrlD).empty());
    m.reset();
    REQUIRE(m.commandFor(ctrlD) == "transform.again");
    REQUIRE(m.lines().empty());
}

TEST_CASE("Shortcuts: the Illustrator keys, without a clash", "[keys]")
{
    KeyMap m;
    m.useIllustrator();
    REQUIRE(m.chordFor("tool.rectangle").text() == "M");
    REQUIRE(m.chordFor("tool.gradient").text() == "G");
    REQUIRE(m.chordFor("tool.scale").text() == "S");
    REQUIRE(m.chordFor("tool.star").empty());
    REQUIRE(m.chordFor("edit.redo").text() == "Ctrl+Shift+Z");
    std::set<std::string> keys;
    for (const commands::Command& c : commands::all())
        if (const Chord k = m.chordFor(c.id); !k.empty())
            REQUIRE(keys.insert(k.text()).second);
}

TEST_CASE("Shortcuts: a remapped key is kept between runs", "[keys][io]")
{
    const std::string file = (std::filesystem::temp_directory_path() / "litevector-test-keys.txt").string();
    std::filesystem::remove(file);
    {
        AppState s;
        PreferencesStore store(file);
        store.load(s);
        shortcutcmd::open(s);
        s.recordingCommand = "view.zoom_in";
        shortcutcmd::record(s, valueOf(Chord::parse("Ctrl+="))); // its own: nothing changes
        s.recordingCommand = "tool.pen";
        shortcutcmd::record(s, valueOf(Chord::parse("V")));
        REQUIRE_FALSE(s.shortcutMessage.empty());
        store.sync(s);
    }
    AppState s;
    PreferencesStore store(file);
    store.load(s);
    REQUIRE(s.keys.chordFor("tool.pen").text() == "V");
    REQUIRE(s.keys.chordFor("tool.selection").empty());
    std::filesystem::remove(file);
}
