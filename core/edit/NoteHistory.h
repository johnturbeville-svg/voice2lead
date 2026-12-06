#pragma once

#include "edit/NoteEdits.h"
#include <deque>

namespace v2l
{
/** Undo/redo stack of whole note lists (takes are short, so whole copies are the simplest correct thing). */
class NoteHistory
{
public:
    static constexpr size_t cap = 100;

    /** Starts a new history (a new take). */
    void reset (Notes n)
    {
        steps.assign (1, n);
        baseline = std::move (n);
        pos = 0;
    }

    /** Adds a step after the current one, dropping any redo steps and the oldest beyond the cap. */
    void push (Notes n)
    {
        if (steps.empty()) { reset (std::move (n)); return; }
        steps.resize (pos + 1);
        steps.push_back (std::move (n));
        while (steps.size() > cap) steps.pop_front();
        pos = steps.size() - 1;
    }

    bool undo() { if (! canUndo()) return false; --pos; return true; }
    bool redo() { if (! canRedo()) return false; ++pos; return true; }
    bool canUndo() const { return pos > 0; }
    bool canRedo() const { return pos + 1 < steps.size(); }

    const Notes& current() const { return steps.empty() ? baseline : steps[pos]; }
    const Notes& first() const { return baseline; } // what was detected for this take

private:
    std::deque<Notes> steps;
    Notes baseline;
    size_t pos = 0;
};
} // namespace v2l
