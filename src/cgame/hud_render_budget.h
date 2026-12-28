#pragma once
#include "hud_layout.h"
#include <initializer_list>

namespace XmodHud {
void Init2DBudget();
void Begin2DFrame(bool stereo);
void BeginEditorSamples(int selected, int reserve);
void BeginEditorSample(int component);
void BeginEditorControls();
void CoverEditorControls(Rect panel);
void End2DFrame(int debug);

// Each list starts with a color command. This slightly overestimates the
// cost when two consecutive components share their first/last color.
constexpr int ColorBytes = sizeof(void *) == 8 ? 24 : 20;
constexpr int PictureBytes = sizeof(void *) == 8 ? 64 : 52;
constexpr int PolyBytes = sizeof(void *) == 8 ? 32 : 16;
struct PreviewCost {
    int full, plain;
    enum Quality { Full, Plain, Hidden } quality;
    int bytes() const { return quality == Full ? full : quality == Plain ? plain : 0; }
};

// Spend the remaining space on complete components. Keep the selected
// example at full quality when possible. Never truncate a line mid-word.
inline void FitPreviews(PreviewCost *costs, int selected, int available) {
    if (available < 0) available = 0;
    int needed = 0;
    for (int i = 0; i < MaxComponents; ++i) needed += costs[i].full;
    for (auto quality : {PreviewCost::Plain, PreviewCost::Hidden}) {
        while (needed > available) {
            int best = -1, saving = 0;
            for (int i = 0; i < MaxComponents; ++i) {
                if (i == selected) continue;
                const int delta = costs[i].bytes() - (quality == PreviewCost::Plain ? costs[i].plain : 0);
                if (delta > saving) { best = i; saving = delta; }
            }
            if (best < 0) break;
            costs[best].quality = quality;
            needed -= saving;
        }
        if (needed <= available) return;
        if (selected >= 0 && selected < MaxComponents) {
            auto &focus = costs[selected];
            needed -= focus.bytes();
            focus.quality = quality;
            needed += focus.bytes();
        }
    }
}
}
