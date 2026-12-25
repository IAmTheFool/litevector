#pragma once
#include <cstddef>
#include <deque>
#include <memory>
#include <utility>
#include <vector>
#include "core/document/document.hpp"

// One undoable edit. apply() does it, revert() takes it back; both must leave
// the document exactly as it was before the matching call. A command owns whatever
// it removed from the document, so shapes are moved, never copied. The concrete
// commands are in commands.hpp.
class Command
{
public:
    virtual ~Command() = default;
    virtual void apply(Document& doc) = 0;
    virtual void revert(Document& doc) = 0;
};

// The undo and redo stacks. It does not know what a Drawing is: it applies
// commands to a Document it is handed.
class History
{
public:
    History() = default;
    // Commands are owned, so a History moves but is never copied. Spelled out
    // because std::deque<unique_ptr> still reports itself copyable to
    // std::is_copy_constructible: the error would only show where it is used.
    History(const History&) = delete;
    History& operator=(const History&) = delete;
    History(History&&) noexcept = default;
    History& operator=(History&&) noexcept = default;

    // The most undo steps kept. The oldest is dropped past this, which is safe
    // because a command only needs the document as the step after it left it.
    static constexpr std::size_t kMaxSteps = 1000;

    bool canUndo() const { return !undo_.empty(); }
    bool canRedo() const { return !redo_.empty(); }

    // Applies `cmd` to the document and records it. Discards the redo steps.
    void execute(Document& doc, std::unique_ptr<Command> cmd)
    {
        cmd->apply(doc);
        record(std::move(cmd));
    }

    // Records an edit that is already on the document (a live drag that just ended).
    // Discards the redo steps.
    void record(std::unique_ptr<Command> cmd)
    {
        redo_.clear();
        undo_.push_back(std::move(cmd));
        if (undo_.size() > kMaxSteps)
            undo_.pop_front();
    }

    bool undo(Document& doc)
    {
        if (undo_.empty())
            return false;
        std::unique_ptr<Command> cmd = std::move(undo_.back());
        undo_.pop_back();
        cmd->revert(doc);
        redo_.push_back(std::move(cmd));
        return true;
    }

    bool redo(Document& doc)
    {
        if (redo_.empty())
            return false;
        std::unique_ptr<Command> cmd = std::move(redo_.back());
        redo_.pop_back();
        cmd->apply(doc);
        undo_.push_back(std::move(cmd));
        return true;
    }

    void reset()
    {
        undo_.clear();
        redo_.clear();
    }

    std::size_t undoSteps() const { return undo_.size(); }
    std::size_t redoSteps() const { return redo_.size(); }

private:
    std::deque<std::unique_ptr<Command>> undo_;
    std::vector<std::unique_ptr<Command>> redo_;
};
