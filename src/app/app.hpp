#pragma once
#include <string>
#include "liteui.hpp"
#include "state/file_jobs.hpp"
#include "state/app_state.hpp"
#include "state/autosave.hpp"
#include "state/option_editing.hpp"
#include "state/preferences.hpp"
#include "state/style_editing.hpp"
#include "ui/damage_poller.hpp"
#include "ui/paint_log.hpp"
#include "ui/root_view.hpp"
#include "ui/text/liteui_glyph_outliner.hpp"
#include "ui/text_input.hpp"
#include "ui/window_bindings.hpp"
#include "workers/worker_pool.hpp"

// The application: owns the AppState, the worker pool, the root view and the window, and
// connects them (the once-per-frame poll that keeps the style in step with the selection and
// repaints stale canvases, finished background jobs, the close guard, shortcuts). main() makes
// one and calls run(). `openPath`, when given, is opened at start like File > Open.
class App
{
public:
    // `openPath`: a file to open at start (the command line argument, or the file a
    // desktop environment opens with LiteVector); empty for a new document.
    explicit App(const std::string& openPath = {})
        : rootView_(state_, damage_, autosave_)
        , ui_("LiteVector", 1100, 720, true) // true: no native title bar, the top bar replaces it
    {
        // The canvases' "is my picture stale?" checks run here, once per frame,
        // before LiteUI reads any source, and turn a change into damage.
        ui_.setPollHandler(
            [this]
            {
                textcmd::sync(state_); // a text being typed follows undo and the panels
                state_.syncViewportToDrawing(); // the view follows the artboards
                styleedit::syncFromSelection(state_, state_); // the style follows what is selected
                optionedit::syncFromSelection(state_, state_); // and so do the tool options
                autosave_.dropIfSaved(state_);
                preferences_.sync(state_);
                if (boundKeys_ != state_.keys.revision())
                {
                    boundKeys_ = state_.keys.revision();
                    installShortcuts(ui_, state_, rootView_.menus(), rootView_.menuState());
                }
                damage_.poll();
            });
        // Measuring: a timer asks for frame after frame. Not wake() from the poll
        // handler: on Windows its posted messages come before WM_PAINT, so a wake
        // that queues another one means the window never paints.
        if (PaintLog::enabled())
            ui_.addInterval(1, [] {});
        preferences_.load(state_);
        textcmd::useFonts(state_, fonts_);
        state_.readSystemClipboard = [] { return liteui_clipboard::getTextWithFallback(); };
        state_.writeSystemClipboard = [](const std::string& text) { liteui_clipboard::setTextWithFallback(text); };
        state_.writeSystemImage = [](const raster::Image& image)
        {
            CanvasImage pixels(image.width, image.height);
            pixels.pixels.assign(image.rgba.begin(), image.rgba.end());
            return liteui_clipboard::setImageWithFallback(pixels);
        };
        rootView_.setCursors(addToolCursors(ui_));
        ui_.setRoot(rootView_.view());
        installTextInput(ui_, state_, rootView_.menuState());
        state_.releaseFocus = [this] { ui_.clearFocus(); };
        boundKeys_ = state_.keys.revision();
        installWindowBindings(ui_, state_, rootView_.menus(), rootView_.menuState());

        // Background jobs (file save and open). A worker thread finishes a job and
        // calls wake(), the one liteui call that is safe off the UI thread; the
        // UI thread then runs the finished jobs' completions here, before the
        // repaint, and only here: the state is never touched from a worker.
        state_.background.usePool(&workers_);
        workers_.setNotify([this] { ui_.wake(); });
        ui_.setWakeHandler(
            [this]
            {
                if (state_.background.pump() > 0)
                    ui_.requestRepaint(); // a completion may have closed a dialog or changed the title
            });
        // Autosave: a recovery copy of unsaved work, and what a crash left of it.
        autosave_.usePool(&workers_);
        ui_.addInterval(kAutosaveMs, [this] { autosave_.tick(state_); });
        autosave_.findLeftBehind();
        if (autosave_.hasLeftBehind())
            state_.openOverlay(Overlay::Recovery);
        if (!openPath.empty())
            openFileAsync(state_, openPath); // the open runs in the background like any other
    }

    int run()
    {
        ui_.run(); // blocks, pumps the platform event loop
        autosave_.discard(); // a normal exit: saved, or the user chose not to
        return 0;
    }

private:
    static constexpr int kAutosaveMs = 30000;

    // Declaration order matters, because members are destroyed in reverse: state
    // first, then the UI that refers to it, then the window that shows the UI,
    // and the worker pool LAST, so it is joined FIRST. liteui requires every
    // thread that can call wake() to be gone before the window is destroyed, and
    // a running job (a save) is allowed to finish before the app exits.
    LiteUiGlyphOutliner fonts_; // before state_, which points at it
    AppState state_;
    unsigned boundKeys_ = 0; // the key map revision the window has
    PreferencesStore preferences_{PreferencesStore::defaultFile()};
    DamagePoller damage_; // before rootView_ and ui_: both use it, and it is destroyed after them
    Autosave autosave_{recovery::defaultDirectory()}; // before rootView_, which uses it
    RootView rootView_;
    LiteUI ui_;
    workers::WorkerPool workers_{1}; // one thread: file jobs run one after the other
};
