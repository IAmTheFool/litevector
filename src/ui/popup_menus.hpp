#pragma once
#include <cstddef>
#include <memory>
#include <string_view>
#include <utility>
#include <vector>
#include "liteui.hpp"
#include "core/workspace/popup_place.hpp"
#include "state/app_state.hpp"
#include "ui/app_menus.hpp"
#include "ui/widgets/menu_model.hpp"

// The menus that open where they are asked for: a flyout for every group of the
// tool strip and the canvas's context menu. They are ordinary menus placed after
// those of the bar, so the menu overlay draws them, and a click elsewhere, Esc
// and a shortcut close them like any other. Their keys are bound by the bar.
class PopupMenus
{
public:
    PopupMenus(AppState& state, const std::vector<Menu>& bar)
        : state_(state), all_(bar), rows_(std::make_shared<std::vector<bool>>())
    {
        for (std::size_t g = 0; g < kToolGroupCount; ++g)
        {
            Menu flyout;
            for (ToolId id : groupTools(static_cast<ToolGroup>(g)))
                flyout.items.push_back(makeToolItem(state, id));
            flyoutIndex_[g] = all_.size();
            all_.push_back(std::move(flyout));
        }
        contextIndex_ = all_.size();
        all_.push_back(makeContextMenu(bar));
        menuState_ = std::make_shared<MenuState>(all_.size());
    }
    PopupMenus(const PopupMenus&) = delete;
    PopupMenus& operator=(const PopupMenus&) = delete;

    const std::vector<Menu>& all() const { return all_; } // the bar's first
    std::shared_ptr<MenuState> menuState() const { return menuState_; }
    void setWindowSize(float w, float h) { windowW_ = w, windowH_ = h; }

    void openFlyout(ToolGroup group, float x, float y)
    {
        const std::size_t i = flyoutIndex_[static_cast<std::size_t>(group)];
        open(i, x, y, all_[i].items.size(), 0);
    }

    // At the window point (x, y); the selection decides what it offers.
    void openContext(float x, float y)
    {
        const std::vector<MenuItem>& items = all_[contextIndex_].items;
        std::vector<bool> separator, usable;
        for (std::size_t n = 0; n < items.size(); ++n)
        {
            separator.push_back(items[n].separator);
            const bool fits = forSelection_[n] != state_.selection.empty();
            usable.push_back(fits && menu_detail::isEnabled(items[n]));
        }
        *rows_ = popupRows(separator, usable);
        std::size_t shown = 0, separators = 0;
        for (std::size_t n = 0; n < items.size(); ++n)
            if ((*rows_)[n])
                separator[n] ? ++separators : ++shown;
        if (shown > 0)
            open(contextIndex_, x, y, shown, separators);
    }

private:
    static constexpr float kWidth = 260, kRow = 28, kSeparator = 9, kEdge = 10;

    struct Entry
    {
        std::string_view menu, label; // an item of the bar; an empty menu is a separator
    };

    // The items are the bar's own, so a name, a key and whether it can be used
    // cannot differ between the two.
    Menu makeContextMenu(const std::vector<Menu>& bar)
    {
        static constexpr Entry kSelected[] = {
            {"Edit", "Undo"}, {"Edit", "Redo"}, {},
            {"Edit", "Cut"}, {"Edit", "Copy"}, {"Edit", "Paste"}, {"Edit", "Duplicate"}, {"Edit", "Delete"}, {"Transform", "Transform Again"}, {},
            {"Object", "Group"}, {"Object", "Ungroup"}, {"Object", "Make Clipping Mask"},
            {"Object", "Release Clipping Mask"}, {"Object", "Make Compound Path"}, {"Object", "Release Compound Path"}, {},
            {"Object", "Bring to Front"}, {"Object", "Bring Forward"}, {"Object", "Send Backward"},
            {"Object", "Send to Back"}, {},
            {"Edit", "Deselect"}};
        static constexpr Entry kEmpty[] = {
            {"Edit", "Undo"}, {"Edit", "Redo"}, {},
            {"Edit", "Paste"}, {"Edit", "Paste in Place"}, {"Edit", "Select All"}, {},
            {"View", "Zoom In"}, {"View", "Zoom Out"}, {"View", "Fit Artboard"}, {},
            {"View", "Show Rulers"}, {"View", "Show Grid"}, {"View", "Show Guides"}};

        Menu context;
        auto add = [this, &context, &bar](const Entry& e, bool forSelection)
        {
            MenuItem item = MenuItem::sep();
            if (!e.menu.empty())
            {
                const MenuItem* found = nullptr;
                for (const Menu& m : bar)
                    for (const MenuItem& it : m.items)
                        if (m.title == e.menu && it.label == e.label)
                            found = &it;
                if (!found)
                    return;
                item = *found;
            }
            item.visible = [rows = rows_, n = context.items.size()] { return n < rows->size() && (*rows)[n]; };
            context.items.push_back(std::move(item));
            forSelection_.push_back(forSelection);
        };
        for (const Entry& e : kSelected)
            add(e, true);
        add(Entry{}, true);
        for (const Entry& e : kEmpty)
            add(e, false);
        return context;
    }

    void open(std::size_t index, float x, float y, std::size_t shown, std::size_t separators)
    {
        const float h = static_cast<float>(shown) * kRow + static_cast<float>(separators) * kSeparator + kEdge;
        const PopupPoint at = placePopup(x, y, kWidth, h, windowW_, windowH_);
        menuState_->x[index] = at.x;
        menuState_->y[index] = at.y;
        menuState_->open = static_cast<int>(index);
    }

    AppState& state_;
    std::vector<Menu> all_;
    std::vector<bool> forSelection_; // per context item
    std::shared_ptr<std::vector<bool>> rows_; // which context items show
    std::size_t flyoutIndex_[kToolGroupCount] = {};
    std::size_t contextIndex_ = 0;
    std::shared_ptr<MenuState> menuState_;
    float windowW_ = 0, windowH_ = 0;
};
