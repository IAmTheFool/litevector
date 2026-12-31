// What is typed into a number box, worked out: "12", "10mm", "2*(3+4)", "50%".
// Lengths come out in document units (px, 1/96 inch). Pure logic, no liteui.
#pragma once
#include <charconv>
#include <cmath>
#include <optional>
#include <string_view>

namespace numinput
{
namespace detail
{
// A recursive-descent parser:  sum := product (+|- product)*,
// product := value (*|/ value)*,  value := -value | +value | (sum) | number [unit]
class Parser
{
public:
    Parser(std::string_view text, std::string_view unit) : text_(text), unit_(unit) {}

    std::optional<double> run()
    {
        const auto v = sum();
        skipSpaces();
        if (!v || pos_ != text_.size() || !std::isfinite(*v))
            return std::nullopt;
        return v;
    }

private:
    static constexpr int kMaxDepth = 32; // "((((((..." must not exhaust the stack

    void skipSpaces()
    {
        while (pos_ < text_.size() && (text_[pos_] == ' ' || text_[pos_] == '\t'))
            ++pos_;
    }
    bool take(std::string_view word)
    {
        skipSpaces();
        if (text_.substr(pos_, word.size()) != word)
            return false;
        pos_ += word.size();
        return true;
    }
    std::optional<double> sum()
    {
        auto v = product();
        while (v)
        {
            const bool plus = take("+");
            if (!plus && !take("-"))
                break;
            const auto next = product();
            if (!next)
                return std::nullopt;
            *v += plus ? *next : -*next;
        }
        return v;
    }
    std::optional<double> product()
    {
        auto v = value();
        while (v)
        {
            const bool times = take("*");
            if (!times && !take("/"))
                break;
            const auto next = value();
            if (!next || (!times && *next == 0.0))
                return std::nullopt;
            *v = times ? *v * *next : *v / *next;
        }
        return v;
    }
    std::optional<double> value()
    {
        if (++depth_ > kMaxDepth)
            return std::nullopt;
        std::optional<double> v;
        if (take("-"))
        {
            v = value();
            if (v)
                v = -*v;
        }
        else if (take("+"))
            v = value();
        else if (take("("))
        {
            v = sum();
            if (!take(")"))
                v.reset();
        }
        else
            v = number();
        --depth_;
        return v;
    }
    std::optional<double> number()
    {
        skipSpaces();
        double v = 0;
        const char* begin = text_.data() + pos_;
        // fixed: no exponents, and from_chars takes no locale
        const auto r = std::from_chars(begin, text_.data() + text_.size(), v, std::chars_format::fixed);
        if (r.ec != std::errc{} || !std::isfinite(v))
            return std::nullopt;
        pos_ += static_cast<std::size_t>(r.ptr - begin);
        if (unit_ == "px") // a length: any length unit is converted
        {
            if (take("px"))
                return v;
            if (take("pt"))
                return v * 96.0 / 72.0;
            if (take("pc"))
                return v * 16.0;
            if (take("mm"))
                return v * 96.0 / 25.4;
            if (take("cm"))
                return v * 96.0 / 2.54;
            if (take("in"))
                return v * 96.0;
        }
        else if (!unit_.empty())
            take(unit_); // "%" after a percentage is fine
        return v;
    }

    std::string_view text_, unit_;
    std::size_t pos_ = 0;
    int depth_ = 0;
};
} // namespace detail

// The value of `text` for a box measured in `unit` ("px", "%" or ""), or nothing
// when it is not a complete, finite expression. Limits are the caller's job.
inline std::optional<double> evaluate(std::string_view text, std::string_view unit = {})
{
    return detail::Parser(text, unit).run();
}
} // namespace numinput
