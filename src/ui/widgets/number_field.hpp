// A number box: type a value or a sum ("10mm+2") and press Enter, step it with
// Up and Down (Shift: ten steps), or drag across it to scrub. Tab and Shift+Tab
// move along a NumberRing, leaving the box applies what was typed, Esc drops it.
#pragma once
#include <algorithm>
#include <cmath>
#include "ui/damage_poller.hpp"
#include "ui/widgets/number_field_state.hpp"

inline View makeNumberField(DamagePoller& damage, float width, const NumberRing& ring, NumberSpec spec, NumberCalls calls)
{
    using number_field_detail::State;
    static constexpr float kHeight = 22, kPad = 5, kFont = 13;
    auto st = std::make_shared<State>();
    st->spec = std::move(spec);
    st->calls = std::move(calls);
    st->ring = ring;
    ring->push_back(st);

    View v;
    v.isCanvas = true;
    v.focusable = true;
    v.ownsKeys = true; // LOCAL PATCH in liteui: letters ("mm") and Tab come here, not to shortcuts
    v.style.width = Size::pixel(width);
    v.style.height = Size::pixel(kHeight);
    v.style.flexShrink = 0;
    v.style.cursor = Cursor::ResizeEW;
    v.style.backgroundColor = Color{30, 30, 32, 255};

    v.onPaint = [st](CanvasContext& ctx)
    {
        const float w = ctx.width(), h = ctx.height();
        st->painted = st->display();
        const std::string& shown = st->focused ? st->text : st->painted;
        ctx.save();
        ctx.beginPath();
        ctx.rect(0, 0, w, h);
        ctx.clip();
        ctx.setFont("", kFont, FontWeight::Regular, FontStyle::Normal);
        ctx.setTextBaseline(TextBaseline::Middle);
        ctx.setTextAlign(TextAlign::Start);
        const float textW = ctx.measureText(shown).width;
        const float caretW = ctx.measureText(shown.substr(0, st->focused ? st->cursor : 0)).width;
        const float scroll = std::max(0.0f, std::min(caretW, textW) - (w - 2 * kPad));
        if (st->focused && st->selected && !shown.empty())
        {
            ctx.setFillColor(Color{0, 110, 200, 255});
            ctx.fillRect(kPad - scroll, 3, textW, h - 6);
        }
        ctx.setFillColor(Color{225, 225, 230, 255});
        ctx.fillText(shown, kPad - scroll, h / 2);
        if (st->focused && !st->selected && st->blinkOn)
            ctx.fillRect(kPad - scroll + caretW, 4, 1.5f, h - 8);
        ctx.beginPath();
        ctx.rect(0.5f, 0.5f, w - 1, h - 1);
        ctx.setStrokeColor(st->focused ? Color{50, 120, 220, 255} : Color{90, 90, 96, 255});
        ctx.setLineWidth(1);
        ctx.stroke();
        ctx.restore();
    };
    v.canvasDamage = damage.watch(
        [st]
        {
            const bool reopened = st->calls.stale && st->calls.stale();
            // The value moved under an untouched box (a shortcut, a new selection).
            if (st->focused && !st->edited && st->text != xform::formatNumber(st->calls.get()))
                st->load();
            const bool changed = st->dirty || reopened || (!st->focused && st->display() != st->painted);
            st->dirty = false;
            return changed;
        });
    v.wantsFocus = [st]
    {
        const bool wanted = st->requestFocus;
        st->requestFocus = false;
        return wanted;
    };
    v.onFocus = [st]
    {
        st->focused = st->fresh = st->blinkOn = true;
        st->load();
        if (st->blink < 0 && LiteUI::current())
            st->blink = LiteUI::current()->addInterval(530,
                                                       [st]
                                                       {
                                                           st->blinkOn = !st->blinkOn;
                                                           st->dirty = true;
                                                       });
    };
    v.onBlur = [st] { st->leave(); };
    v.onKeyDown = [st](KeyEvent e) { number_field_detail::key(st, e); };
    v.onTextInput = [st](uint32_t cp)
    {
        if (cp < 0x80)
            st->insert(std::string(1, static_cast<char>(cp)));
    };

    v.onPointerDown = [st](PointerEvent& e)
    {
        e.stopPropagation();
        if (e.button != MouseButton::Left)
            return;
        st->pressed = true;
        st->pressX = e.x;
        st->pressValue = st->calls.get();
        if (!st->fresh) // a second click places the caret
        {
            TextStyle ts;
            ts.fontSize = kFont;
            st->cursor = liteui_text::caretIndexForX(st->text, ts, kFont, FontWeight::Regular, FontStyle::Normal, e.x - kPad);
            st->selected = false;
            st->dirty = true;
        }
    };
    v.onPointerMove = [st](PointerEvent& e)
    {
        if (!st->pressed || !e.held(MouseButton::Left))
            return;
        const float dx = e.x - st->pressX;
        if (!st->scrubbing)
        {
            if (std::fabs(dx) < 4)
                return;
            st->scrubbing = true;
            st->edited = false;
            if (st->calls.begin)
                st->calls.begin();
        }
        const double steps = std::trunc(static_cast<double>(dx) / 2.0);
        st->calls.set(st->clamp(st->pressValue + steps * st->spec.step * (e.mods.shift ? 10 : 1)));
    };
    auto finish = [st](PointerEvent&)
    {
        const bool scrubbed = st->scrubbing;
        st->endScrub();
        st->fresh = false;
        if (scrubbed)
            st->calls.release();
    };
    v.onPointerUp = finish;
    v.onPointerCancel = finish;
    return v;
}
