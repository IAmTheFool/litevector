#pragma once
// A small XML reader for SVG import: elements, attributes, text, CDATA,
// comments, processing instructions, character references and the simple
// <!ENTITY> declarations that older Illustrator files put in their DOCTYPE.
// Anything malformed or unfinished is refused, never guessed at.

#include <charconv>
#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace svgimport
{
struct XmlNode
{
    std::string name; // without an "svg:" prefix
    std::map<std::string, std::string, std::less<>> attrs;
    std::vector<XmlNode> children;
    std::string text; // the character data directly inside, joined

    std::string_view attr(std::string_view key) const
    {
        const auto it = attrs.find(key);
        return it == attrs.end() ? std::string_view{} : std::string_view(it->second);
    }
};

class XmlReader
{
public:
    static constexpr int kMaxNesting = 200;
    static constexpr std::size_t kMaxElements = 200'000;

    explicit XmlReader(std::string_view text) : s_(text) {}

    std::optional<XmlNode> read()
    {
        if (s_.starts_with("\xEF\xBB\xBF"))
            i_ = 3;
        XmlNode root;
        if (!skipMisc() || !element(root, 0))
            return std::nullopt;
        if (!skipMisc() || i_ != s_.size())
            return std::nullopt; // something after the document
        return root;
    }

private:
    static bool isSpace(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
    bool at(std::string_view p) const { return s_.substr(i_).starts_with(p); }
    void spaces()
    {
        while (i_ < s_.size() && isSpace(s_[i_]))
            ++i_;
    }
    bool skipPast(std::string_view end)
    {
        const std::size_t p = s_.find(end, i_);
        if (p == std::string_view::npos)
            return false;
        i_ = p + end.size();
        return true;
    }

    // Space, comments, <?...?> and the DOCTYPE, outside the root element.
    bool skipMisc()
    {
        for (;;)
        {
            spaces();
            if (at("<!--"))
            {
                if (!skipPast("-->"))
                    return false;
            }
            else if (at("<?"))
            {
                if (!skipPast("?>"))
                    return false;
            }
            else if (at("<!DOCTYPE"))
            {
                if (!doctype())
                    return false;
            }
            else
                return true;
        }
    }

    bool doctype()
    {
        int brackets = 0;
        while (i_ < s_.size())
        {
            if (at("<!ENTITY"))
            {
                i_ += 8;
                entity();
                continue;
            }
            const char c = s_[i_++];
            if (c == '[')
                ++brackets;
            else if (c == ']')
                --brackets;
            else if (c == '>' && brackets <= 0)
                return true;
        }
        return false;
    }

    // <!ENTITY name "value">. The value is taken as written: an entity that
    // names another is not expanded, so nothing can grow without bound.
    void entity()
    {
        spaces();
        const std::string name = word();
        spaces();
        if (name.empty() || i_ >= s_.size() || (s_[i_] != '"' && s_[i_] != '\''))
            return;
        const char quote = s_[i_++];
        const std::size_t end = s_.find(quote, i_);
        if (end == std::string_view::npos)
            return;
        if (end - i_ <= 1024 && entities_.size() < 256)
            entities_[name] = std::string(s_.substr(i_, end - i_));
        i_ = end + 1;
    }

    std::string word()
    {
        const std::size_t start = i_;
        while (i_ < s_.size() && !isSpace(s_[i_]) && s_[i_] != '>' && s_[i_] != '/' && s_[i_] != '=' && s_[i_] != '<')
            ++i_;
        return std::string(s_.substr(start, i_ - start));
    }

    static void putUtf8(std::string& out, unsigned long cp)
    {
        auto put = [&out](unsigned long b) { out += static_cast<char>(static_cast<unsigned char>(b)); };
        if (cp < 0x80)
            put(cp);
        else if (cp < 0x800)
            put(0xC0 | (cp >> 6)), put(0x80 | (cp & 0x3F));
        else if (cp < 0x10000)
            put(0xE0 | (cp >> 12)), put(0x80 | ((cp >> 6) & 0x3F)), put(0x80 | (cp & 0x3F));
        else if (cp <= 0x10FFFF)
            put(0xF0 | (cp >> 18)), put(0x80 | ((cp >> 12) & 0x3F)), put(0x80 | ((cp >> 6) & 0x3F)),
                put(0x80 | (cp & 0x3F));
    }

    void decode(std::string& out, std::string_view in) const
    {
        for (std::size_t i = 0; i < in.size();)
        {
            const std::size_t semi = in[i] == '&' ? in.find(';', i) : std::string_view::npos;
            if (semi == std::string_view::npos || semi - i > 64)
            {
                out += in[i++];
                continue;
            }
            const std::string_view name = in.substr(i + 1, semi - i - 1);
            if (name == "amp")
                out += '&';
            else if (name == "lt")
                out += '<';
            else if (name == "gt")
                out += '>';
            else if (name == "quot")
                out += '"';
            else if (name == "apos")
                out += '\'';
            else if (name.starts_with('#'))
            {
                const bool hex = name.size() > 1 && name[1] == 'x';
                unsigned long cp = 0;
                std::from_chars(name.data() + (hex ? 2 : 1), name.data() + name.size(), cp, hex ? 16 : 10);
                putUtf8(out, cp);
            }
            else if (const auto it = entities_.find(name); it != entities_.end())
                out += it->second;
            else
                out += in.substr(i, semi - i + 1);
            i = semi + 1;
        }
    }

    bool attributes(XmlNode& node)
    {
        for (;;)
        {
            spaces();
            if (i_ >= s_.size())
                return false;
            if (s_[i_] == '>' || s_[i_] == '/')
                return true;
            const std::string key = word();
            spaces();
            if (key.empty() || i_ >= s_.size() || s_[i_] != '=')
                return false;
            ++i_;
            spaces();
            if (i_ >= s_.size() || (s_[i_] != '"' && s_[i_] != '\''))
                return false;
            const char quote = s_[i_++];
            const std::size_t end = s_.find(quote, i_);
            if (end == std::string_view::npos)
                return false;
            std::string value;
            decode(value, s_.substr(i_, end - i_));
            node.attrs.emplace(key, std::move(value));
            i_ = end + 1;
        }
    }

    bool element(XmlNode& node, int depth)
    {
        if (depth > kMaxNesting || ++count_ > kMaxElements || i_ >= s_.size() || s_[i_] != '<')
            return false;
        ++i_;
        const std::string tag = word();
        if (tag.empty() || !attributes(node))
            return false;
        node.name = tag.starts_with("svg:") ? tag.substr(4) : tag;
        if (at("/>"))
        {
            i_ += 2;
            return true;
        }
        if (!at(">"))
            return false;
        ++i_;
        return content(node, tag, depth);
    }

    bool content(XmlNode& node, const std::string& tag, int depth)
    {
        while (i_ < s_.size())
        {
            if (at("</"))
            {
                i_ += 2;
                if (word() != tag)
                    return false;
                spaces();
                if (!at(">"))
                    return false;
                ++i_;
                return true;
            }
            if (at("<!--"))
            {
                if (!skipPast("-->"))
                    return false;
            }
            else if (at("<![CDATA["))
            {
                i_ += 9;
                const std::size_t end = s_.find("]]>", i_);
                if (end == std::string_view::npos)
                    return false;
                node.text += s_.substr(i_, end - i_);
                i_ = end + 3;
            }
            else if (at("<?"))
            {
                if (!skipPast("?>"))
                    return false;
            }
            else if (at("<"))
            {
                if (!element(node.children.emplace_back(), depth + 1))
                    return false;
            }
            else
            {
                const std::size_t end = s_.find('<', i_);
                if (end == std::string_view::npos)
                    return false;
                decode(node.text, s_.substr(i_, end - i_));
                i_ = end;
            }
        }
        return false; // never closed
    }

    std::string_view s_;
    std::size_t i_ = 0;
    std::size_t count_ = 0;
    std::map<std::string, std::string, std::less<>> entities_;
};
} // namespace svgimport
