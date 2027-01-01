#pragma once
// Which panel is where: groups of tabbed panels, each docked in the right-hand
// column (top to bottom, in list order) or floating (later ones on top). Every
// panel is in exactly one group. A hidden panel keeps its place, so showing it
// again puts it back.

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include "core/workspace/panel_registry.hpp"

struct DockGroup
{
    std::vector<PanelId> panels; // tab order
    PanelId active{};
    bool floating = false, collapsed = false;
    double x = 0, y = 0; // where it floats, from the top left of the area under the bars
};

// What is being moved: one panel, or the whole group that holds it.
struct DockSource
{
    PanelId panel{};
    bool wholeGroup = false;
};

// Where it goes. `anchor` names the group by one of its panels.
struct DockTarget
{
    enum class Kind
    {
        Float, // at (x, y)
        Tab,   // into the anchor's group
        Dock,  // into the column, above the anchor's group, or at the bottom without one
    } kind = Kind::Float;
    std::optional<PanelId> anchor{};
    double x = 0, y = 0;
};

class DockLayout
{
public:
    // The usual arrangement: Transform and Align sharing a place, Swatches and
    // Pathfinder another, then the Layers.
    DockLayout()
    {
        groups_ = {{{PanelId::Transform, PanelId::Align}, PanelId::Transform},
                   {{PanelId::Swatches, PanelId::Pathfinder}, PanelId::Swatches},
                   {{PanelId::Layers}, PanelId::Layers}};
    }

    const std::vector<DockGroup>& groups() const { return groups_; }
    bool hidden(PanelId p) const { return hidden_[index(p)]; }

    std::size_t groupOf(PanelId p) const
    {
        for (std::size_t g = 0; g < groups_.size(); ++g)
            if (std::ranges::find(groups_[g].panels, p) != groups_[g].panels.end())
                return g;
        return 0; // not reached: every panel is in a group
    }

    // The tabs a group shows.
    std::vector<PanelId> tabs(const DockGroup& g) const
    {
        std::vector<PanelId> out;
        for (PanelId p : g.panels)
            if (!hidden(p))
                out.push_back(p);
        return out;
    }

    // The panel whose content the group shows, if it has a tab at all.
    std::optional<PanelId> shown(const DockGroup& g) const
    {
        if (!hidden(g.active))
            return g.active;
        const auto visible = tabs(g);
        return visible.empty() ? std::nullopt : std::optional(visible.front());
    }

    // Whether the panel's content is on screen.
    bool isFront(PanelId p) const
    {
        const DockGroup& g = groups_[groupOf(p)];
        return !g.collapsed && shown(g) == p;
    }

    void show(PanelId p)
    {
        hidden_[index(p)] = false;
        DockGroup& g = groups_[groupOf(p)];
        g.active = p;
        g.collapsed = false;
    }

    void hide(PanelId p) { hidden_[index(p)] = true; }

    // The Window menu: a panel in front is hidden, any other is brought there.
    void toggle(PanelId p)
    {
        if (isFront(p))
            hide(p);
        else
            show(p);
    }

    void toggleCollapsed(PanelId p)
    {
        DockGroup& g = groups_[groupOf(p)];
        g.collapsed = !g.collapsed;
    }

    void move(DockSource source, const DockTarget& target)
    {
        const std::size_t from = groupOf(source.panel);
        const bool whole = source.wholeGroup || groups_[from].panels.size() == 1;
        const auto moving = [&](PanelId p) { return whole ? groupOf(p) == from : p == source.panel; };
        if (target.kind == DockTarget::Kind::Tab && (!target.anchor || moving(*target.anchor)))
            return;

        // The group to dock above. Dropped on itself, a group stays in its place.
        std::optional<PanelId> anchor = target.anchor;
        if (target.kind == DockTarget::Kind::Dock && anchor && moving(*anchor))
        {
            anchor.reset();
            for (std::size_t g = from + (whole ? 1 : 0); g < groups_.size() && !anchor; ++g)
                if (!groups_[g].floating)
                    anchor = groups_[g].panels.front();
        }

        DockGroup moved = groups_[from];
        if (whole)
            groups_.erase(groups_.begin() + static_cast<std::ptrdiff_t>(from));
        else
        {
            DockGroup& old = groups_[from];
            std::erase(old.panels, source.panel);
            if (old.active == source.panel)
                old.active = old.panels.front();
            moved = {{source.panel}, source.panel};
        }

        if (target.kind == DockTarget::Kind::Tab && target.anchor) // no anchor: returned above
        {
            DockGroup& into = groups_[groupOf(*target.anchor)];
            into.panels.insert(into.panels.end(), moved.panels.begin(), moved.panels.end());
            into.active = moved.active;
            into.collapsed = false;
            return;
        }

        moved.floating = target.kind == DockTarget::Kind::Float;
        if (moved.floating)
        {
            moved.x = target.x;
            moved.y = target.y;
            groups_.push_back(std::move(moved)); // on top
            return;
        }
        const std::size_t at = anchor ? groupOf(*anchor) : groups_.size();
        groups_.insert(groups_.begin() + static_cast<std::ptrdiff_t>(at), std::move(moved));
    }

    // One line per group: "docked|float,x,y,collapsed,active,panel;panel". A
    // hidden panel has a "!" before its name.
    std::vector<std::string> lines() const
    {
        std::vector<std::string> out;
        for (const DockGroup& g : groups_)
        {
            std::string line = g.floating ? "float" : "docked";
            line += ',' + std::to_string(std::lround(g.x)) + ',' + std::to_string(std::lround(g.y));
            line += g.collapsed ? ",1," : ",0,";
            line += panelInfo(g.active).key;
            char separator = ',';
            for (PanelId p : g.panels)
            {
                line += separator;
                if (hidden(p))
                    line += '!';
                line += panelInfo(p).key;
                separator = ';';
            }
            out.push_back(std::move(line));
        }
        return out;
    }

    // Reads what lines() wrote. Bad lines, unknown names and repeats are
    // skipped; a panel that no line names gets a docked group of its own. No
    // usable line at all gives the usual arrangement.
    static DockLayout parse(const std::vector<std::string>& lines)
    {
        DockLayout out;
        out.groups_.clear();
        std::array<bool, kPanelCount> seen{};
        for (const std::string& line : lines)
        {
            const auto fields = split(line, ',');
            if (fields.size() != 6 || (fields[0] != "docked" && fields[0] != "float"))
                continue;
            DockGroup g;
            g.floating = fields[0] == "float";
            g.x = number(fields[1]);
            g.y = number(fields[2]);
            g.collapsed = fields[3] == "1";
            for (std::string_view name : split(fields[5], ';'))
            {
                const bool hide = name.starts_with('!');
                if (hide)
                    name.remove_prefix(1);
                const auto p = panelFromKey(name);
                if (!p || seen[index(*p)])
                    continue;
                seen[index(*p)] = true;
                out.hidden_[index(*p)] = hide;
                g.panels.push_back(*p);
            }
            if (g.panels.empty())
                continue;
            const auto active = panelFromKey(fields[4]);
            g.active = active && std::ranges::find(g.panels, *active) != g.panels.end() ? *active : g.panels.front();
            out.groups_.push_back(std::move(g));
        }
        if (out.groups_.empty())
            return {};
        for (const PanelInfo& info : kPanelInfos)
            if (!seen[index(info.id)])
                out.groups_.push_back({{info.id}, info.id});
        return out;
    }

private:
    static std::size_t index(PanelId p) { return static_cast<std::size_t>(p); }

    static std::vector<std::string_view> split(std::string_view text, char separator)
    {
        std::vector<std::string_view> out;
        for (std::size_t start = 0;;)
        {
            const std::size_t end = text.find(separator, start);
            out.push_back(text.substr(start, end - start));
            if (end == std::string_view::npos)
                return out;
            start = end + 1;
        }
    }

    static double number(std::string_view text)
    {
        long value = 0;
        std::from_chars(text.data(), text.data() + text.size(), value);
        return static_cast<double>(std::clamp(value, -100000L, 100000L));
    }

    std::vector<DockGroup> groups_;
    std::array<bool, kPanelCount> hidden_{};
};
