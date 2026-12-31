// Recovery copies (io/recovery.hpp, state/autosave.hpp). No pool: writes happen at once.

namespace
{
std::string freshRecoveryDir(const char* name)
{
    const auto dir = std::filesystem::temp_directory_path() / (std::string("litevector-test-") + name);
    std::filesystem::remove_all(dir);
    return dir.string();
}
} // namespace

TEST_CASE("Autosave: a crash leaves a copy that can be recovered", "[io]")
{
    const std::string dir = freshRecoveryDir("crash");
    {
        AppState s;
        Autosave autosave(dir);
        autosave.tick(s);
        REQUIRE(recovery::findLeftBehind(dir).empty()); // nothing unsaved
        s.drawing.addShape(Shape{});
        autosave.tick(s);
        REQUIRE(recovery::findLeftBehind(dir).empty()); // its owner still runs
    } // gone without discard(): as a crash

    {
        AppState s;
        Autosave autosave(dir);
        autosave.findLeftBehind();
        REQUIRE(autosave.hasLeftBehind());
        REQUIRE(autosave.leftBehindName() == "An untitled drawing");
        REQUIRE(autosave.recover(s));
        REQUIRE(s.drawing.shapes().size() == 1);
        REQUIRE(s.dirty());
        REQUIRE_FALSE(autosave.hasLeftBehind());

        s.markSaved();
        autosave.dropIfSaved(s);
        REQUIRE(recovery::findLeftBehind(dir).empty());
    } // the slot closes: Windows cannot delete a lock file that is still open
    REQUIRE(std::filesystem::is_empty(dir));
    std::filesystem::remove_all(dir);
}

TEST_CASE("Autosave: a normal exit and Discard leave nothing", "[io]")
{
    const std::string dir = freshRecoveryDir("exit");
    {
        AppState s;
        Autosave autosave(dir);
        s.drawing.addShape(Shape{});
        autosave.tick(s);
        autosave.discard();
    }
    REQUIRE(recovery::findLeftBehind(dir).empty());
    {
        AppState s;
        Autosave autosave(dir);
        s.drawing.addShape(Shape{});
        autosave.tick(s);
    }
    Autosave autosave(dir);
    autosave.findLeftBehind();
    REQUIRE(autosave.hasLeftBehind());
    autosave.discardLeftBehind();
    REQUIRE(recovery::findLeftBehind(dir).empty());
    std::filesystem::remove_all(dir);
}
