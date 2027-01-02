#pragma once
#include <memory>
#include <string>
#include "liteui.hpp"
#include "state/layer_arrange_commands.hpp"
#include "ui/damage_poller.hpp"
#include "ui/panels/layers_list.hpp"
#include "ui/widgets/button.hpp"

// The Layers panel: a search box, the list of layers and what is in them
// (layers_list.hpp), and buttons to add (beside or inside), delete, rename, set
// options, locate the selection, move, merge, flatten and release to layers.
// Pinned in memory: the callbacks capture `this`.
class LayersPanel
{
public:
    LayersPanel(AppState& state, DamagePoller& damage) : state_(state), list_(state)
    {
        panel_.style.direction = FlexDirection::Column;
        panel_.style.width = Size::pixel(kWidth);
        panel_.style.flexShrink = 0;
        panel_.style.backgroundColor = Color{45, 45, 48};

        panel_.addChild(makeSearch(damage));
        panel_.addChild(list_.make(damage));
        panel_.addChild(makeButtons());
    }
    LayersPanel(const LayersPanel&) = delete;
    LayersPanel& operator=(const LayersPanel&) = delete;

    View& view() { return panel_; }

private:
    static constexpr float kWidth = 220;

    // Typing narrows the list to matching names; x clears it. Locate sits here
    // too: the button rows are full.
    View makeSearch(DamagePoller& damage)
    {
        View row = buttonRow();
        row.style.padding = EdgeInsets{4, 4, 4, 4};
        TextInput field;
        field.style.width = Size::pixel(122);
        field.style.flexShrink = 0;
        field.style.height = Size::pixel(24);
        field.style.backgroundColor = Color{30, 30, 32, 255};
        field.fontSize = 13;
        field.placeholder = "Search";
        field.textColor = Color{235, 235, 235, 255};
        field.caretColor = Color{235, 235, 235, 255};
        field.borderColor = Color{90, 90, 96, 255};
        field.onChange = [this](const std::string& text) { search(text); };
        field_ = field.state;
        row.addChild(std::move(field));
        add(row, "x",
            [this]
            {
                search({});
                state_.releaseFocus();
            });
        add(row, "Locate",
            [this] { layercmd::locate(state_, LayersList::kRow, static_cast<double>(list_.height())); });
        row.addChild(makeSearchProbe(damage));
        return row;
    }

    void search(const std::string& text)
    {
        state_.layersSearch = text;
        state_.layersScroll = 0;
        ++state_.layersRevision;
    }

    // A 1 x 1 canvas whose damage watch runs every frame: it keeps the field
    // showing the search that is in force (New, Open, Locate and x clear it).
    View makeSearchProbe(DamagePoller& damage)
    {
        View probe;
        probe.isCanvas = true;
        probe.style.width = Size::pixel(1);
        probe.style.height = Size::pixel(1);
        probe.onPaint = [](CanvasContext&) {};
        probe.canvasDamage = damage.watch(
            [this]
            {
                if (field_->text != state_.layersSearch)
                {
                    field_->text = state_.layersSearch;
                    field_->cursor = field_->text.size();
                    field_->dirty = true;
                }
                return false;
            });
        return probe;
    }

    // Three rows: fewer do not fit the panel's width.
    View makeButtons()
    {
        View box;
        box.style.direction = FlexDirection::Column;
        box.style.gap = 4;
        box.style.padding = EdgeInsets{4, 4, 4, 4};
        View edit = buttonRow();
        add(edit, "New", [this] { layercmd::addLayer(state_); });
        add(edit, "Sublayer", [this] { layercmd::addSublayer(state_); });
        add(edit, "Delete", [this] { layercmd::remove(state_); });
        View about = buttonRow();
        add(about, "Rename", [this] { layercmd::askRename(state_, layercmd::target(state_)); });
        add(about, "Options", [this] { layercmd::askOptions(state_, state_.scope.layer(state_.drawing.document())); });
        add(about, "Up", [this] { layercmd::move(state_, ZMove::Forward); });
        add(about, "Down", [this] { layercmd::move(state_, ZMove::Backward); });
        View arrange = buttonRow();
        add(arrange, "Merge", [this] { layercmd::mergeDown(state_); });
        add(arrange, "Flatten", [this] { layercmd::flatten(state_); });
        add(arrange, "Release", [this] { layercmd::releaseToLayers(state_); });
        box.addChild(std::move(edit));
        box.addChild(std::move(about));
        box.addChild(std::move(arrange));
        return box;
    }

    static View buttonRow()
    {
        View row;
        row.style.direction = FlexDirection::Row;
        row.style.gap = 4;
        return row;
    }

    void add(View& row, const std::string& label, std::function<void()> run)
    {
        View b = makeButton(label, Color{70, 70, 75}, Color{90, 90, 96},
                            [this, run = std::move(run)]
                            {
                                if (!state_.overlays().dialogOpen())
                                    run();
                            });
        b.style.padding = EdgeInsets{5, 4, 5, 4};
        row.addChild(std::move(b));
    }

    AppState& state_;
    LayersList list_;
    std::shared_ptr<TextInputState> field_;
    View panel_;
};
