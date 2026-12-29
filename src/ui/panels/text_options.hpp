// The options bar while there is text to set: font, size, bold, italic. Shown
// with the Text tool, and with the Selection tool when a text is selected.
#pragma once
#include <cmath>
#include <string>
#include "liteui.hpp"
#include "state/option_editing.hpp"
#include "state/text_commands.hpp"
#include "ui/damage_poller.hpp"
#include "ui/widgets/button.hpp"
#include "ui/widgets/slider.hpp"

inline constexpr double kBarMinFontSize = 6, kBarMaxFontSize = 400; // the slider's range

inline bool showsTextOptions(AppState& state)
{
    if (state.activeTool == ToolId::Text)
        return true;
    if (state.activeTool != ToolId::Select)
        return false;
    for (NodeId id : state.selection.shapeIds(state.drawing.document()))
        if (const Shape* s = state.drawing.find(id); s && isText(*s))
            return true;
    return false;
}

inline View makeTextOptions(AppState& state, DamagePoller& damage)
{
    const Color off{62, 62, 68}, hover{85, 85, 92}, on{0, 110, 200};
    View group;
    group.style.direction = FlexDirection::Row;
    group.style.alignItems = Align::Center;
    group.style.gap = 8;
    group.style.flexShrink = 0;
    group.style.display = [&state] { return showsTextOptions(state) ? Display::Flex : Display::None; };

    group.addChild(makeButton(
        [&state]
        {
            const std::string family = textcmd::shownFont(state).family;
            return family.empty() ? std::string("Default font") : family;
        },
        off, hover, [&state](PointerEvent&) { state.openOverlay(Overlay::FontPicker); }));

    group.addChild(makeSlider(
        damage, 140,
        [&state]
        { return static_cast<float>((textcmd::shownFont(state).size - kBarMinFontSize) / (kBarMaxFontSize - kBarMinFontSize)); },
        [&state](float t)
        {
            const double size = std::round(kBarMinFontSize + static_cast<double>(t) * (kBarMaxFontSize - kBarMinFontSize));
            textcmd::changeFont(state, [size](FontSpec& f) { f.size = size; });
        },
        [&state] { optionedit::beginGesture(state); }, [&state] { optionedit::endGesture(state); }));

    Text size;
    size.label = std::function<std::string()>(
        [&state] { return std::to_string(std::lround(textcmd::shownFont(state).size)) + " px"; });
    size.fontSize = 13;
    size.color = Color{220, 220, 225};
    View sizeBox;
    sizeBox.style.width = Size::pixel(52);
    sizeBox.style.flexShrink = 0;
    sizeBox.addChild(size);
    group.addChild(std::move(sizeBox));

    View bold = makeButton("Bold", off, hover, [&state](PointerEvent&)
    {
        const int weight = textcmd::shownFont(state).weight >= 600 ? 400 : 700;
        textcmd::changeFont(state, [weight](FontSpec& f) { f.weight = weight; });
    });
    bold.style.backgroundColor = [&state, off, on] { return textcmd::shownFont(state).weight >= 600 ? on : off; };
    group.addChild(std::move(bold));

    View italic = makeButton("Italic", off, hover, [&state](PointerEvent&)
    {
        const bool slant = !textcmd::shownFont(state).italic;
        textcmd::changeFont(state, [slant](FontSpec& f) { f.italic = slant; });
    });
    italic.style.backgroundColor = [&state, off, on] { return textcmd::shownFont(state).italic ? on : off; };
    group.addChild(std::move(italic));
    return group;
}
