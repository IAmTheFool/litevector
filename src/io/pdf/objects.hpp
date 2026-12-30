#pragma once
// The bones of a PDF file: numbered objects, the cross-reference table that
// says where each one starts, and content streams that remember which of those
// objects they use. Nothing here knows about documents or shapes.

#include <charconv>
#include <cmath>
#include <cstddef>
#include <ostream>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace pdf
{
// PDF has no exponent notation and no locale: fixed, at most five decimals,
// without trailing zeros. A value that is not finite is written as 0.
inline std::string num(double v)
{
    if (!std::isfinite(v))
        return "0";
    char buf[400];
    const auto res = std::to_chars(buf, buf + sizeof buf, v, std::chars_format::fixed, 5);
    std::string s(buf, res.ptr);
    if (s.find('.') != std::string::npos)
    {
        while (s.back() == '0')
            s.pop_back();
        if (s.back() == '.')
            s.pop_back();
    }
    return s == "-0" ? "0" : s;
}

inline std::string ref(std::size_t id) { return std::to_string(id) + " 0 R"; }

// The operators of one page or form, and the objects they name. A resource is
// named by its object number (/G7, /P7, /S7, /X7), so names never clash.
struct Content
{
    std::string ops;
    std::set<std::size_t> states, patterns, shadings, forms;

    void op(const std::string& line)
    {
        ops += line;
        ops += '\n';
    }
    std::string resources() const
    {
        std::string out = "<<";
        const auto put = [&out](const char* kind, char prefix, const std::set<std::size_t>& ids)
        {
            if (ids.empty())
                return;
            out += std::string(" /") + kind + " <<";
            for (const std::size_t id : ids)
                out += std::string(" /") + prefix + std::to_string(id) + ' ' + ref(id);
            out += " >>";
        };
        put("ExtGState", 'G', states);
        put("Pattern", 'P', patterns);
        put("Shading", 'S', shadings);
        put("XObject", 'X', forms);
        return out + " >>";
    }
};

class Objects
{
public:
    // A number for an object whose body comes later.
    std::size_t reserve()
    {
        bodies_.emplace_back();
        return bodies_.size(); // numbering starts at 1
    }
    void set(std::size_t id, std::string body) { bodies_[id - 1] = std::move(body); }
    std::size_t add(std::string body)
    {
        const std::size_t id = reserve();
        set(id, std::move(body));
        return id;
    }
    // `entries` go into the stream's dictionary, besides the length.
    static std::string stream(const std::string& entries, const std::string& data)
    {
        return "<<" + entries + " /Length " + std::to_string(data.size()) + " >>\nstream\n" + data + "endstream";
    }

    void write(std::ostream& out, std::size_t catalog) const
    {
        std::size_t at = 0;
        const auto put = [&out, &at](const std::string& s)
        {
            out.write(s.data(), static_cast<std::streamsize>(s.size()));
            at += s.size();
        };
        put("%PDF-1.4\n%\xE2\xE3\xCF\xD3\n"); // high bytes: a binary file
        std::vector<std::size_t> offsets;
        for (std::size_t i = 0; i < bodies_.size(); ++i)
        {
            offsets.push_back(at);
            put(std::to_string(i + 1) + " 0 obj\n" + bodies_[i] + "\nendobj\n");
        }
        const std::size_t table = at;
        const std::string count = std::to_string(bodies_.size() + 1);
        put("xref\n0 " + count + "\n0000000000 65535 f \n");
        for (const std::size_t offset : offsets)
        {
            const std::string digits = std::to_string(offset);
            put(std::string(10 - digits.size(), '0') + digits + " 00000 n \n");
        }
        put("trailer\n<< /Size " + count + " /Root " + ref(catalog) + " >>\nstartxref\n" + std::to_string(table) +
            "\n%%EOF\n");
    }

private:
    std::vector<std::string> bodies_;
};
} // namespace pdf
