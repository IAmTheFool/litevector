#pragma once
// What an import had to leave out or approximate, counted by kind.

#include <map>
#include <string>

namespace svgimport
{
class Report
{
public:
    void add(const std::string& what) { ++counts_[what]; }
    bool empty() const { return counts_.empty(); }
    int count(const std::string& what) const
    {
        const auto it = counts_.find(what);
        return it == counts_.end() ? 0 : it->second;
    }

    // "filter (1), text (2)"; past `most` kinds the rest are only counted.
    std::string summary(std::size_t most = 4, const std::string& between = ", ") const
    {
        std::string out;
        std::size_t shown = 0;
        for (const auto& [what, n] : counts_)
        {
            if (shown == most)
                return out + " and " + std::to_string(counts_.size() - shown) + " more";
            out += (shown++ ? between : "") + what + " (" + std::to_string(n) + ")";
        }
        return out;
    }

private:
    std::map<std::string, int> counts_;
};
} // namespace svgimport
