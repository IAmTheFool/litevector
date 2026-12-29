// What the keys do in a text session. Included at the end of text_tool.hpp.
#pragma once
#include "core/tools/text_tool.hpp"

inline void TextTool::key(ToolContext& ctx, TextKey k, bool shift, bool ctrl)
{
    sync(ctx);
    if (!editing_)
        return;
    switch (k)
    {
    case TextKey::Enter:
        type(ctx, "\n");
        return;
    case TextKey::Backspace:
    case TextKey::Delete:
        if (from() == to()) // one character back (so a mark comes off its letter), or one cluster on
            anchor_ = k == TextKey::Backspace ? prevChar(object_.text, caret_) : view_->move(caret_, CaretMove::Right, 0);
        type(ctx, "");
        return;
    case TextKey::SelectAll:
        anchor_ = 0;
        caret_ = object_.text.size();
        ++preview_;
        return;
    case TextKey::Up:
    case TextKey::Down:
    {
        if (!column_)
            column_ = view_->column(caret_);
        const double x = *column_;
        place(view_->move(caret_, k == TextKey::Up ? CaretMove::Up : CaretMove::Down, x), shift);
        column_ = x;
        return;
    }
    case TextKey::Left:
    case TextKey::Right:
    {
        const bool left = k == TextKey::Left;
        if (!shift && from() != to()) // a selection collapses to its end that way
            place(left ? from() : to(), false);
        else
            place(view_->move(caret_, left ? (ctrl ? CaretMove::WordLeft : CaretMove::Left)
                                           : (ctrl ? CaretMove::WordRight : CaretMove::Right), 0),
                  shift);
        return;
    }
    case TextKey::Home:
    case TextKey::End:
        place(view_->move(caret_, k == TextKey::Home ? CaretMove::LineStart : CaretMove::LineEnd, 0), shift);
        return;
    }
}
