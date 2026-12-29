// The list of installed fonts, a popup over the window (Overlay::FontPicker). A
// click on a name uses it and closes; a click outside or Esc only closes. The
// list is painted, so a system with hundreds of fonts costs no more than one
// with ten. Pinned in memory (no copy/move).
#pragma once
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
#include "liteui.hpp"
#include "state/text_commands.hpp"
#include "ui/damage_poller.hpp"

class FontPicker
{
public:
    FontPicker(AppState& state, DamagePoller& damage) : state_(state)
    {
        overlay_.style.position = Position::Absolute;
        overlay_.style.left = 0.0f;
        overlay_.style.top = 0.0f;
        overlay_.style.right = 0.0f;
        overlay_.style.bottom = 0.0f;
        overlay_.style.zIndex = 120;
        overlay_.style.display = [&state] { return state.overlays().isOpen(Overlay::FontPicker) ? Display::Flex : Display::None; };
        overlay_.style.justifyContent = Justify::Center;
        overlay_.style.alignItems = Align::Center;
        overlay_.onPointerDown = [&state](PointerEvent& e)
        {
            e.stopPropagation();
            state.closeOverlay(Overlay::FontPicker);
        };
        overlay_.onWheel = [](WheelEvent& e) { e.stopPropagation(); };

        View list;
        list.isCanvas = true;
        list.style.width = Size::pixel(300);
        list.style.height = Size::pixel(420);
        list.style.backgroundColor = Color{45, 45, 48, 255};
        list.style.borderWidth = 1.0f;
        list.style.borderColor = Color{100, 100, 105, 255};
        list.style.cursor = Cursor::Pointer;
        list.onPaint = [this](CanvasContext& ctx) { paint(ctx); };
        list.canvasDamage = damage.watch(
            [this]
            {
                const unsigned opened = state_.overlays().openings(Overlay::FontPicker);
                const bool stale = opened != seenOpened_ || scroll_ != seenScroll_;
                if (opened != seenOpened_)
                    names_.clear(); // fonts may have been installed since
                seenOpened_ = opened;
                seenScroll_ = scroll_;
                return stale;
            });
        list.onWheel = [this](WheelEvent& e)
        {
            e.stopPropagation();
            scroll_ = std::clamp(scroll_ + static_cast<double>(e.dy), 0.0, maxScroll());
        };
        list.onPointerDown = [this](PointerEvent& e)
        {
            e.stopPropagation();
            const double row = std::floor((static_cast<double>(e.y) + scroll_) / kRow);
            if (e.button != MouseButton::Left || row < 0 || row >= static_cast<double>(names_.size()))
                return;
            const auto i = static_cast<std::size_t>(row);
            const std::string family = i == 0 ? std::string() : names_[i];
            textcmd::changeFont(state_, [&family](FontSpec& f) { f.family = family; });
            state_.closeOverlay(Overlay::FontPicker);
        };
        overlay_.addChild(std::move(list));
    }
    FontPicker(const FontPicker&) = delete;
    FontPicker& operator=(const FontPicker&) = delete;

    View& view() { return overlay_; }

private:
    static constexpr double kRow = 24;
    static constexpr double kHeight = 420;

    double maxScroll() const { return std::max(0.0, static_cast<double>(names_.size()) * kRow - kHeight); }

    void paint(CanvasContext& ctx)
    {
        if (names_.empty())
        {
            names_ = liteui_text::fontFamilies();
            names_.insert(names_.begin(), "Default font");
        }
        scroll_ = std::min(scroll_, maxScroll());
        ctx.setFillColor(Color{45, 45, 48, 255});
        ctx.fillRect(0, 0, ctx.width(), ctx.height());
        const std::string current = textcmd::shownFont(state_).family;
        ctx.setFont("", 13);
        ctx.setTextAlign(TextAlign::Start);
        ctx.setTextBaseline(TextBaseline::Middle);
        const auto first = static_cast<std::size_t>(scroll_ / kRow);
        for (std::size_t i = first; i < names_.size(); ++i)
        {
            const auto top = static_cast<float>(static_cast<double>(i) * kRow - scroll_);
            if (static_cast<double>(top) > kHeight)
                break;
            if (names_[i] == current || (i == 0 && current.empty()))
            {
                ctx.setFillColor(Color{9, 71, 113, 255});
                ctx.fillRect(0, top, ctx.width(), static_cast<float>(kRow));
            }
            ctx.setFillColor(Color{225, 225, 225, 255});
            ctx.fillText(names_[i], 12, top + static_cast<float>(kRow) / 2);
        }
    }

    AppState& state_;
    std::vector<std::string> names_;
    double scroll_ = 0, seenScroll_ = 0;
    unsigned seenOpened_ = 0;
    View overlay_;
};
