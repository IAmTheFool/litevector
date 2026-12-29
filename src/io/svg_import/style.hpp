#pragma once
// The part of CSS that SVG files use: presentation attributes, <style> rules
// with simple selectors (tag, .class, #id and combinations of them) and
// style="". Later wins in that order; among rules, the more specific one.

#include <algorithm>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include "io/svg_import/color.hpp"
#include "io/svg_import/report.hpp"
#include "io/svg_import/xml.hpp"

namespace svgimport
{
using Decls = std::map<std::string, std::string, std::less<>>;

// "a: b; c: d" into (property, value) pairs. "!important" is dropped.
inline std::vector<std::pair<std::string, std::string>> declarations(std::string_view block)
{
    std::vector<std::pair<std::string, std::string>> out;
    while (!block.empty())
    {
        const std::size_t semi = block.find(';');
        const std::string_view one = block.substr(0, semi);
        block = semi == std::string_view::npos ? std::string_view{} : block.substr(semi + 1);
        const std::size_t colon = one.find(':');
        if (colon == std::string_view::npos)
            continue;
        std::string_view value = one.substr(colon + 1);
        value = trimmed(value.substr(0, value.find('!')));
        const std::string key = lowered(trimmed(one.substr(0, colon)));
        if (!key.empty() && !value.empty())
            out.emplace_back(key, std::string(value));
    }
    return out;
}

class Stylesheet
{
public:
    void add(std::string_view css, Report& report)
    {
        std::string text;
        for (std::size_t i = 0; i < css.size();)
            if (css.substr(i).starts_with("/*"))
            {
                const std::size_t end = css.find("*/", i + 2);
                i = end == std::string_view::npos ? css.size() : end + 2;
            }
            else
                text += css[i++];
        std::string_view rest = text;
        while (!(rest = trimmed(rest)).empty())
        {
            const std::size_t open = rest.find('{');
            if (rest.front() == '@' || open == std::string_view::npos)
            {
                report.add("CSS @-rule"); // @import, @media, @font-face
                rest = afterAtRule(rest);
                continue;
            }
            const std::size_t close = rest.find('}', open);
            const std::size_t end = close == std::string_view::npos ? rest.size() : close;
            addRule(rest.substr(0, open), rest.substr(open + 1, end - open - 1), report);
            rest = rest.substr(std::min(end + 1, rest.size()));
        }
    }

    // Everything that applies to `node`, the winning value per property.
    Decls resolve(const XmlNode& node) const
    {
        Decls out;
        for (const auto& [key, value] : node.attrs)
            if (key != "style")
                out[key] = value;
        std::vector<const Rule*> matched;
        for (const Rule& r : rules_)
            if (matches(r, node))
                matched.push_back(&r);
        std::stable_sort(matched.begin(), matched.end(),
                         [](const Rule* a, const Rule* b) { return a->weight < b->weight; });
        for (const Rule* r : matched)
            for (const auto& [key, value] : r->decls)
                out[key] = value;
        for (auto& [key, value] : declarations(node.attr("style")))
            out[key] = std::move(value);
        return out;
    }

private:
    struct Rule
    {
        std::string tag, id;
        std::vector<std::string> classes;
        int weight = 0;
        std::vector<std::pair<std::string, std::string>> decls;
    };

    static std::string_view afterAtRule(std::string_view s)
    {
        int depth = 0;
        for (std::size_t i = 0; i < s.size(); ++i)
        {
            if (s[i] == '{')
                ++depth;
            else if (s[i] == '}')
                --depth;
            const bool blockEnd = s[i] == '}' && depth <= 0, statementEnd = s[i] == ';' && depth == 0;
            if (blockEnd || statementEnd)
                return s.substr(i + 1);
        }
        return {};
    }

    void addRule(std::string_view selectors, std::string_view body, Report& report)
    {
        const auto decls = declarations(body);
        while (!selectors.empty())
        {
            const std::size_t comma = selectors.find(',');
            std::string_view sel = trimmed(selectors.substr(0, comma));
            selectors = comma == std::string_view::npos ? std::string_view{} : selectors.substr(comma + 1);
            if (sel.empty() || rules_.size() >= 2000)
                continue;
            if (sel.find_first_of(" >+~:[") != std::string_view::npos)
            {
                report.add("CSS selector");
                continue;
            }
            Rule r;
            r.decls = decls;
            while (!sel.empty())
            {
                const char kind = sel.front();
                const std::size_t skip = kind == '.' || kind == '#' ? 1 : 0;
                const std::size_t next = std::min(sel.find_first_of(".#", skip), sel.size());
                const std::string name(sel.substr(skip, next - skip));
                if (kind == '.')
                    r.classes.push_back(name), r.weight += 100;
                else if (kind == '#')
                    r.id = name, r.weight += 10'000;
                else if (name != "*")
                    r.tag = name, r.weight += 1;
                sel = sel.substr(next);
            }
            rules_.push_back(std::move(r));
        }
    }

    static bool matches(const Rule& r, const XmlNode& node)
    {
        if ((!r.tag.empty() && r.tag != node.name) || (!r.id.empty() && r.id != node.attr("id")))
            return false;
        for (const std::string& want : r.classes)
        {
            Scanner in{node.attr("class")};
            bool found = false;
            while (!found && !in.done())
            {
                const std::size_t end = std::min(in.s.find_first_of(" \t\r\n", in.i), in.s.size());
                found = in.s.substr(in.i, end - in.i) == want;
                in.i = end;
            }
            if (!found)
                return false;
        }
        return true;
    }

    std::vector<Rule> rules_;
};
} // namespace svgimport
