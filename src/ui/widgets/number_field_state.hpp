// The editing state of a number box and what its keys do; the view is in
// number_field.hpp.
#pragma once
#include <algorithm>
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include "liteui.hpp"
#include "core/ops/transform_ops.hpp" // xform::formatNumber
#include "core/text/number_input.hpp"

struct NumberSpec
{
    double min = 0, max = 100;
    double step = 1;       // one arrow press, or two pixels of scrubbing
    std::string unit{};     // "px" for a length, "%" or ""
    std::string zeroText{}; // shown instead of 0 ("solid")
    bool hideUnit = false;  // the box is too narrow to show it; typing it still works
};

struct NumberCalls
{
    std::function<double()> get{};           // polled every frame
    std::function<void(double)> set{};       // already within the limits
    std::function<void()> begin{}, end{};      // bracket a scrub: one undo step
    std::function<void()> release{};         // gives the keyboard back
    std::function<bool()> shown{};           // false: Tab skips the box (empty: always shown)
    std::function<bool()> stale{};           // a repaint the value cannot tell of (a popup reopened)
    std::function<bool()> enabled{};           // false: the box is empty and does nothing (empty: always on)
    // For a length: the unit to show and type it in. get, set and the limits
    // stay in document units. Empty: px.
    std::function<LengthUnit()> units{};
};

namespace number_field_detail
{
struct State;
}
// The boxes Tab moves between, in the order they were made.
using NumberRing = std::shared_ptr<std::vector<std::weak_ptr<number_field_detail::State>>>;
inline NumberRing makeNumberRing() { return std::make_shared<NumberRing::element_type>(); }

namespace number_field_detail
{
struct State
{
    NumberSpec spec;
    NumberCalls calls;
    NumberRing ring;
    std::string text, painted; // being typed; last drawn while not focused
    std::size_t cursor = 0;
    bool focused = false, fresh = false; // fresh: the current press gave the focus
    bool selected = false;               // all of it: typing replaces it
    bool edited = false, dirty = true, blinkOn = true, requestFocus = false;
    bool pressed = false, scrubbing = false;
    float pressX = 0;
    double pressValue = 0;
    int blink = -1;

    bool on() const { return !calls.enabled || calls.enabled(); }
    // The value as it is typed over, without the unit.
    std::string number() const { return on() ? formatted(calls.get()) : std::string(); }
    LengthUnit unit() const { return spec.unit == "px" && calls.units ? calls.units() : LengthUnit::Px; }
    std::string formatted(double v) const
    {
        return spec.unit == "px" ? units::format(v, unit()) : xform::formatNumber(v);
    }
    // One arrow press, in document units.
    double step() const
    {
        const LengthUnit u = unit();
        return u == LengthUnit::Px ? spec.step : spec.step * units::info(u).stepScale * units::factor(u);
    }
    // What `typed` means, in document units.
    std::optional<double> parse(const std::string& typed) const
    {
        if (spec.unit != "px")
            return numinput::evaluate(typed, spec.unit);
        const auto v = numinput::evaluate(typed, units::name(unit()));
        return v ? std::optional<double>(*v * units::factor(unit())) : std::nullopt;
    }
    double clamp(double v) const { return std::clamp(v, spec.min, spec.max); }
    std::string display() const
    {
        if (!on())
            return {};
        const double v = calls.get();
        if (v == 0.0 && !spec.zeroText.empty())
            return spec.zeroText;
        return formatted(v) + (spec.unit.empty() || spec.hideUnit ? "" : spec.unit == "%" ? "%" : " " + units::name(unit()));
    }
    void load() // the current value, ready to be typed over
    {
        text = number();
        cursor = text.size();
        selected = true;
        edited = false;
        dirty = true;
    }
    // Applies typed text as one undo step. Text that is not a number is dropped.
    // Untouched boxes set nothing, so focusing one never changes a mixed selection.
    void commit()
    {
        if (!edited)
            return;
        edited = false;
        if (const auto v = parse(text); v && on())
            calls.set(clamp(*v));
        load();
    }
    void endScrub()
    {
        pressed = false;
        if (!scrubbing)
            return;
        scrubbing = false;
        if (calls.end)
            calls.end();
    }
    void leave()
    {
        endScrub();
        commit();
        focused = fresh = false;
        dirty = true;
        if (blink >= 0 && LiteUI::current())
            LiteUI::current()->removeInterval(blink);
        blink = -1;
    }
    void insert(const std::string& s)
    {
        if (!on())
            return;
        if (selected)
        {
            text.clear();
            cursor = 0;
            selected = false;
        }
        for (char c : s)
            if (c >= 0x20 && c < 0x7f && text.size() < 40)
            {
                text.insert(cursor++, 1, c);
                edited = dirty = true;
            }
    }
};

// Commits, then focuses the next (or previous) shown box of the ring.
inline void tab(const std::shared_ptr<State>& st, bool back)
{
    st->commit();
    const auto& ring = *st->ring;
    const std::size_t n = ring.size();
    std::size_t at = 0;
    while (at < n && ring[at].lock() != st)
        ++at;
    for (std::size_t i = 1; i < n; ++i)
        if (auto next = ring[(at + (back ? n - i : i)) % n].lock(); next && (!next->calls.shown || next->calls.shown()))
        {
            st->leave();
            next->requestFocus = true;
            return;
        }
    st->load(); // alone in its ring: stays
}

inline void key(const std::shared_ptr<State>& st, const KeyEvent& e)
{
    const auto done = [&st] { st->dirty = st->blinkOn = true; };
    switch (e.key)
    {
    case Key::Enter:
        st->commit();
        st->calls.release();
        return;
    case Key::Escape:
        st->edited = false;
        st->calls.release();
        return;
    case Key::Tab:
        tab(st, e.mods.shift);
        return;
    case Key::Up:
    case Key::Down:
    {
        if (!st->on())
            return;
        const double from = st->edited ? st->parse(st->text).value_or(st->calls.get()) : st->calls.get();
        const double by = st->step() * (e.mods.shift ? 10 : 1);
        st->calls.set(st->clamp(from + (e.key == Key::Up ? by : -by)));
        st->load();
        return;
    }
    case Key::Left: st->cursor = st->selected ? 0 : st->cursor - (st->cursor > 0); break;
    case Key::Right: st->cursor = st->selected ? st->text.size() : std::min(st->cursor + 1, st->text.size()); break;
    case Key::Home: st->cursor = 0; break;
    case Key::End: st->cursor = st->text.size(); break;
    case Key::Backspace:
    case Key::Delete:
        if (st->selected)
        {
            st->text.clear();
            st->cursor = 0;
            st->edited = true;
        }
        else if (e.key == Key::Backspace ? st->cursor > 0 : st->cursor < st->text.size())
        {
            if (e.key == Key::Backspace)
                --st->cursor;
            st->text.erase(st->cursor, 1);
            st->edited = true;
        }
        break;
    case Key::A:
        if (!e.mods.ctrl)
            return; // the letter arrives as text
        st->selected = true;
        done();
        return;
    case Key::C:
    case Key::X:
        if (e.mods.ctrl && st->selected)
        {
            liteui_clipboard::setTextWithFallback(st->text);
            if (e.key == Key::X)
            {
                st->text.clear();
                st->cursor = 0;
                st->edited = true;
                break;
            }
        }
        return;
    case Key::V:
        if (!e.mods.ctrl)
            return;
        st->insert(liteui_clipboard::getTextWithFallback());
        done();
        return;
    default:
        return;
    }
    st->selected = false;
    done();
}
} // namespace number_field_detail
