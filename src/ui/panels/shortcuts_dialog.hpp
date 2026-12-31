#pragma once
// The modal dialog of Edit > Keyboard Shortcuts (Overlay::Shortcuts): every
// command with its key. Click a key, then press the new one. Esc stops
// recording, Backspace removes the key. The keys themselves arrive through the
// window's key grab (ui/text_input.hpp).

#include <string>
#include "liteui.hpp"
#include "state/shortcut_editing.hpp"
#include "ui/widgets/button.hpp"

class ShortcutsDialog
{
public:
    explicit ShortcutsDialog(AppState& state) : state_(state)
    {
        overlay_.style.position = Position::Absolute;
        overlay_.style.left = 0.0f;
        overlay_.style.top = 0.0f;
        overlay_.style.right = 0.0f;
        overlay_.style.bottom = 0.0f;
        overlay_.style.zIndex = 180;
        overlay_.style.display = [this] { return state_.overlays().isOpen(Overlay::Shortcuts) ? Display::Flex : Display::None; };
        overlay_.style.backgroundColor = Color{0, 0, 0, 140};
        overlay_.style.justifyContent = Justify::Center;
        overlay_.style.alignItems = Align::Center;
        overlay_.onPointerDown = [](PointerEvent& e) { e.stopPropagation(); }; // modal
        overlay_.onWheel = [](WheelEvent& e) { e.stopPropagation(); };

        View panel;
        panel.style.direction = FlexDirection::Column;
        panel.style.gap = 10;
        panel.style.width = Size::pixel(460);
        panel.style.padding = EdgeInsets{18, 20, 18, 20};
        panel.style.backgroundColor = Color{45, 45, 48, 255};
        panel.style.borderRadius = 10.0f;
        panel.addChild(makeText([] { return std::string("Keyboard Shortcuts"); }, 18, Color{240, 240, 242}));
        panel.addChild(makeText(
            [this]
            {
                if (shortcutcmd::recording(state_))
                    return std::string("Press the new key.  Esc: keep  Backspace: none");
                return state_.shortcutMessage.empty() ? std::string("Click a key to change it.") : state_.shortcutMessage;
            },
            13, Color{170, 170, 175}));

        View list;
        list.style.direction = FlexDirection::Column;
        list.style.height = Size::pixel(380);
        list.style.overflowY = Overflow::Scroll;
        list.style.backgroundColor = Color{36, 36, 39, 255};
        std::string category;
        for (const commands::Command& c : commands::all())
        {
            if (c.category != category)
            {
                category = c.category;
                View heading = makeRow();
                heading.addChild(makeText([category] { return category; }, 14, Color{120, 170, 240}));
                list.addChild(std::move(heading));
            }
            list.addChild(makeCommandRow(c));
        }
        panel.addChild(std::move(list));

        View buttons;
        buttons.style.direction = FlexDirection::Row;
        buttons.style.gap = 10;
        const Color grey{70, 70, 75}, greyHover{90, 90, 96};
        buttons.addChild(makeButton("LiteVector keys", grey, greyHover, [this] { preset(false); }));
        buttons.addChild(makeButton("Illustrator keys", grey, greyHover, [this] { preset(true); }));
        buttons.addChild(makeButton("Close", Color{0, 110, 200}, Color{20, 130, 225}, [this]
                                    {
                                        shortcutcmd::cancel(state_);
                                        state_.closeOverlay(Overlay::Shortcuts);
                                    }));
        panel.addChild(std::move(buttons));
        overlay_.addChild(std::move(panel));
    }
    ShortcutsDialog(const ShortcutsDialog&) = delete;
    ShortcutsDialog& operator=(const ShortcutsDialog&) = delete;

    View& view() { return overlay_; }

private:
    void preset(bool illustrator)
    {
        shortcutcmd::cancel(state_);
        if (illustrator)
            state_.keys.useIllustrator();
        else
            state_.keys.reset();
        state_.shortcutMessage = illustrator ? "Illustrator keys set." : "LiteVector keys set.";
    }

    static View makeRow()
    {
        View row;
        row.style.direction = FlexDirection::Row;
        row.style.alignItems = Align::Center;
        row.style.justifyContent = Justify::SpaceBetween;
        row.style.height = Size::pixel(26);
        row.style.flexShrink = 0;
        row.style.padding = EdgeInsets{0, 14, 0, 8};
        return row;
    }
    static Text makeText(std::function<std::string()> label, float size, Color color)
    {
        Text t;
        t.label = std::move(label);
        t.fontSize = size;
        t.color = color;
        return t;
    }
    View makeCommandRow(const commands::Command& c)
    {
        View row = makeRow();
        row.style.hoverColor = Color{9, 71, 113};
        row.style.cursor = Cursor::Pointer;
        row.addChild(makeText([title = c.title] { return title; }, 13, Color{225, 225, 225}));
        row.addChild(makeText(
            [this, id = c.id]
            {
                if (state_.recordingCommand == id)
                    return std::string("...");
                const std::string key = state_.keys.chordFor(id).text();
                return key.empty() ? std::string("-") : key;
            },
            13, Color{170, 170, 175}));
        row.onPointerDown = [](PointerEvent& e) { e.stopPropagation(); };
        row.onClick = [this, id = c.id]
        {
            state_.releaseFocus();
            state_.shortcutMessage.clear();
            state_.recordingCommand = id;
        };
        return row;
    }

    AppState& state_;
    View overlay_;
};
