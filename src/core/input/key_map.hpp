// Which key runs which command: the defaults of core/input/commands.hpp plus what
// the user changed. A chord belongs to one command at a time. Pure logic.
#pragma once
#include <map>
#include <string>
#include <string_view>
#include <vector>
#include "core/input/chord.hpp"
#include "core/input/commands.hpp"

class KeyMap
{
public:
    Chord chordFor(std::string_view id) const
    {
        if (const auto it = changed_.find(std::string(id)); it != changed_.end())
            return Chord::parse(it->second).value_or(Chord{});
        const commands::Command* c = commands::find(id);
        return c ? Chord::parse(c->key).value_or(Chord{}) : Chord{};
    }

    // The command this chord runs, or "".
    std::string commandFor(const Chord& chord) const
    {
        if (!chord.empty())
            for (const commands::Command& c : commands::all())
                if (chordFor(c.id) == chord)
                    return c.id;
        return {};
    }

    // Gives the command this chord (empty: none). Returns the command that lost
    // it, or "". Unknown commands change nothing.
    std::string assign(std::string_view id, const Chord& chord)
    {
        if (!commands::find(id))
            return {};
        std::string loser = commandFor(chord);
        if (loser == id)
            loser.clear();
        if (!loser.empty())
            put(loser, Chord{});
        put(id, chord);
        ++revision_;
        return loser;
    }

    void reset()
    {
        changed_.clear();
        ++revision_;
    }

    // Adobe Illustrator's keys where LiteVector differs.
    void useIllustrator()
    {
        static constexpr struct
        {
            const char* id;
            const char* key;
        } kKeys[] = {
            {"edit.redo", "Ctrl+Shift+Z"},
            {"view.outline", "Ctrl+Y"},
            {"view.snap", "Ctrl+U"},
            {"object.release_compound", "Ctrl+Alt+Shift+8"},
            {"tool.rectangle", "M"},
            {"tool.ellipse", "L"},
            {"tool.line", "\\"},
            {"tool.rotate", "R"},
            {"tool.scale", "S"},
            {"tool.gradient", "G"},
            {"tool.anchor_point", "Shift+C"},
            {"tool.shape_builder", "Shift+M"},
            {"tool.artboard", "Shift+O"},
            {"tool.lasso", "Q"},
            // Illustrator has no key for these, or gives their letter to another tool
            {"tool.polygon", ""},
            {"tool.star", ""},
            {"tool.shear", ""},
            {"tool.group_selection", ""},
            {"tool.arc", ""},
            {"tool.spiral", ""},
            {"tool.rectangular_grid", ""},
            {"tool.polar_grid", ""},
        };
        reset();
        for (const auto& k : kKeys)
            assign(k.id, Chord::parse(k.key).value_or(Chord{}));
    }

    // Counts changes, so the window knows to bind the keys again.
    unsigned revision() const { return revision_; }

    // "id=chord" for each change, "id=none" for a command without a key.
    std::vector<std::string> lines() const
    {
        std::vector<std::string> out;
        for (const auto& [id, key] : changed_)
            out.push_back(id + '=' + (key.empty() ? std::string("none") : key));
        return out;
    }

    // Unknown commands and bad chords are skipped.
    static KeyMap parse(const std::vector<std::string>& lines)
    {
        KeyMap m;
        for (const std::string& line : lines)
        {
            const auto eq = line.find('='); // the first: the chord itself may be "Ctrl+="
            if (eq == std::string::npos)
                continue;
            const std::string id = line.substr(0, eq), key = line.substr(eq + 1);
            if (key == "none")
                m.assign(id, Chord{});
            else if (const auto chord = Chord::parse(key))
                m.assign(id, *chord);
        }
        return m;
    }

private:
    void put(std::string_view id, const Chord& chord)
    {
        const commands::Command* c = commands::find(id);
        if (c && chord.text() == c->key)
            changed_.erase(std::string(id));
        else
            changed_[std::string(id)] = chord.text();
    }

    std::map<std::string, std::string> changed_; // id -> chord text
    unsigned revision_ = 0;
};
