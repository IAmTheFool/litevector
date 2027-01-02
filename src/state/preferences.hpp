#pragma once
// Carries the settings between the file and the state: load() at start, then
// sync() once per frame, which notes opened and saved files and writes the file
// when something changed.

#include <algorithm>
#include <filesystem>
#include <string>
#include <utility>
#include "io/preferences_file.hpp"
#include "io/recovery.hpp"
#include "state/app_state.hpp"

class PreferencesStore
{
public:
    // Beside the recovery folder; empty (nothing kept) when there is none.
    static std::string defaultFile()
    {
        const std::string dir = recovery::defaultDirectory();
        return dir.empty() ? dir : (std::filesystem::path(dir).parent_path() / "preferences.txt").string();
    }

    explicit PreferencesStore(std::string file) : file_(std::move(file)) {}

    void load(AppState& s)
    {
        if (file_.empty())
            return;
        const Preferences p = Preferences::load(file_);
        s.showRulers = p.rulers;
        s.showGuides = p.guides;
        s.showGrid = p.grid;
        s.snapEnabled = p.snap;
        s.gridSpacing = p.gridSpacing;
        s.units = p.units;
        s.nudgeDistance = p.nudge;
        s.scaleStrokes = p.scaleStrokes;
        s.previewBounds = p.previewBounds;
        s.keys = KeyMap::parse(p.keys);
        s.recentFiles = p.recent;
        s.savedProfiles = p.widthProfiles;
        s.dock = DockLayout::parse(p.dock);
        written_ = p.text();
    }

    void sync(AppState& s)
    {
        if (s.currentPath != noted_)
        {
            noted_ = s.currentPath;
            if (!noted_.empty())
            {
                auto& recent = s.recentFiles;
                std::erase(recent, noted_);
                recent.insert(recent.begin(), noted_);
                recent.resize(std::min(recent.size(), Preferences::kMaxRecent));
            }
        }
        if (file_.empty())
            return;
        const Preferences p{s.recentFiles, s.showRulers, s.showGuides, s.showGrid, s.snapEnabled, s.gridSpacing, s.dock.lines(),
                            s.units,       s.nudgeDistance, s.scaleStrokes, s.keys.lines(), s.previewBounds,
                            s.savedProfiles};
        std::string text = p.text();
        if (text == written_)
            return;
        written_ = std::move(text); // a failed write is tried again at the next change
        p.save(file_);
    }

private:
    std::string file_;
    std::string written_; // what the file holds
    std::string noted_;   // the last path put in the recent list
};
