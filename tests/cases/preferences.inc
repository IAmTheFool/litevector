// Saved settings and recent files (io/preferences_file.hpp, state/preferences.hpp).

TEST_CASE("Preferences: what is written is read back, and junk is ignored", "[io]")
{
    Preferences p;
    p.grid = true;
    p.gridSpacing = 25;
    p.recent = {"a b.litevector", "c=d.litevector"};
    std::istringstream in(p.text() + "nonsense\nsnap=maybe\ngridSpacing=-4\n");
    const Preferences q = Preferences::parse(in);
    REQUIRE(q.text() == p.text());
}

TEST_CASE("Preferences: recent files are newest first and kept between runs", "[io]")
{
    const std::string file = (std::filesystem::temp_directory_path() / "litevector-test-preferences.txt").string();
    std::filesystem::remove(file);
    {
        AppState s;
        PreferencesStore store(file);
        store.load(s);
        for (const char* path : {"1", "2", "3", "4", "5", "6", "7", "2"})
        {
            s.currentPath = path;
            store.sync(s);
        }
        s.showGrid = true;
        store.sync(s);
    }
    AppState s;
    PreferencesStore store(file);
    store.load(s);
    REQUIRE(s.showGrid);
    REQUIRE(s.recentFiles == std::vector<std::string>{"2", "7", "6", "5", "4", "3"});
    std::filesystem::remove(file);
}
