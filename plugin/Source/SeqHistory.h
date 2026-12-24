// SPDX-License-Identifier: GPL-3.0-or-later
// Undo and redo for the step sequencer. Every pattern has its own history, so undoing in
// one pattern never touches another. Changes with the same group number (one mouse drag,
// one recorded step) count as a single change. JUCE-free, unit tested.
#pragma once

#include "Sequencer.h"
#include <algorithm>
#include <array>
#include <utility>
#include <vector>

namespace p800
{
// Same steps, whatever slots the notes are stored in.
inline bool sameStep (const SeqStep& a, const SeqStep& b)
{
    if (a.probability != b.probability || a.gate != b.gate || a.locks != b.locks) return false;
    auto key = [] (const SeqStep& s)
    {
        std::array<int, kSeqMaxNotes> k {};
        for (size_t i = 0; i < k.size(); ++i)
            k[i] = s.notes[i].used() ? (s.notes[i].note << 16) | (s.notes[i].velocity << 8) | s.notes[i].length : -1;
        std::sort (k.begin(), k.end());
        return k;
    };
    return key (a) == key (b);
}

inline bool samePattern (const SeqPattern& a, const SeqPattern& b)
{
    if (a.length != b.length) return false;
    for (size_t i = 0; i < a.steps.size(); ++i) if (! sameStep (a.steps[i], b.steps[i])) return false;
    return true;
}

class SeqHistory
{
public:
    static constexpr size_t maxChanges = 100;

    // Call after every edit with the data as it was before. Group 0 is always a change of its own.
    void record (const SeqData& before, const SeqData& after, int selectedStep, int group)
    {
        for (size_t i = 0; i < lists.size(); ++i)
        {
            if (samePattern (before.patterns[i], after.patterns[i])) continue;
            auto& l = lists[i];
            l.redo.clear();
            if (group != 0 && group == l.lastGroup && ! l.undo.empty()) continue;
            l.lastGroup = group;
            l.undo.push_back ({ before.patterns[i], selectedStep });
            if (l.undo.size() > maxChanges) l.undo.erase (l.undo.begin());
        }
    }

    bool canUndo (int pattern) const { return ! lists[(size_t) pattern].undo.empty(); }
    bool canRedo (int pattern) const { return ! lists[(size_t) pattern].redo.empty(); }

    // Undo or redo the last change of the current pattern; the selected step moves back with it.
    bool undo (SeqData& d, int& selectedStep) { auto& l = lists[(size_t) d.current]; return move (l, l.undo, l.redo, d, selectedStep); }
    bool redo (SeqData& d, int& selectedStep) { auto& l = lists[(size_t) d.current]; return move (l, l.redo, l.undo, d, selectedStep); }

    void clear() { for (auto& l : lists) l = {}; }

private:
    struct State { SeqPattern pattern; int selectedStep = 0; };
    struct List { std::vector<State> undo, redo; int lastGroup = 0; };

    static bool move (List& l, std::vector<State>& from, std::vector<State>& to, SeqData& d, int& selectedStep)
    {
        if (from.empty()) return false;
        to.push_back ({ d.pat(), selectedStep });
        d.pat() = from.back().pattern;
        selectedStep = std::clamp (from.back().selectedStep, 0, d.pat().length - 1);
        from.pop_back();
        l.lastGroup = 0;
        return true;
    }

    std::array<List, kSeqPatterns> lists;
};
} // namespace p800
