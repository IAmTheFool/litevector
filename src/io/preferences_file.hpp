#pragma once
// The settings kept between runs, as "name=value" lines. Unknown names and bad
// values are ignored, so a damaged or newer file never stops the app.

#include <cstddef>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <system_error>
#include <vector>
#include "io/litevector_file.hpp"

struct Preferences
{
    static constexpr std::size_t kMaxRecent = 6;
    static constexpr std::size_t kMaxDockLines = 32;

    std::vector<std::string> recent; // newest first
    bool rulers = true, guides = true, grid = false, snap = true;
    double gridSpacing = 10;
    std::vector<std::string> dock; // the panel layout, as DockLayout::lines() wrote it

    std::string text() const
    {
        std::ostringstream out;
        out << "rulers=" << rulers << "\nguides=" << guides << "\ngrid=" << grid << "\nsnap=" << snap
            << "\ngridSpacing=" << gridSpacing << '\n';
        for (const std::string& path : recent)
            out << "recent=" << path << '\n';
        for (const std::string& line : dock)
            out << "dock=" << line << '\n';
        return out.str();
    }

    static Preferences parse(std::istream& in)
    {
        Preferences p;
        for (std::string line; std::getline(in, line);)
        {
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            const auto eq = line.find('=');
            if (eq == std::string::npos)
                continue;
            const std::string name = line.substr(0, eq), value = line.substr(eq + 1);
            const auto flag = [&](bool& b)
            {
                if (value == "0" || value == "1")
                    b = value == "1";
            };
            if (name == "rulers")
                flag(p.rulers);
            else if (name == "guides")
                flag(p.guides);
            else if (name == "grid")
                flag(p.grid);
            else if (name == "snap")
                flag(p.snap);
            else if (name == "gridSpacing")
            {
                std::istringstream number(value);
                if (double d = 0; number >> d && d >= 1 && d <= 10000)
                    p.gridSpacing = d;
            }
            else if (name == "dock" && p.dock.size() < kMaxDockLines)
                p.dock.push_back(value);
            else if (name == "recent" && !value.empty() && p.recent.size() < kMaxRecent)
                p.recent.push_back(value);
        }
        return p;
    }

    static Preferences load(const std::string& file)
    {
        std::ifstream in(file, std::ios::binary);
        return parse(in); // no file: the defaults
    }

    bool save(const std::string& file) const
    {
        std::error_code ec;
        std::filesystem::create_directories(std::filesystem::path(file).parent_path(), ec);
        return litevector::detail::saveAtomically(file, [this](std::ostream& out) { out << text(); });
    }
};
