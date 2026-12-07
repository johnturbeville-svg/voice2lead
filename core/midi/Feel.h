#pragma once

namespace v2l
{
enum class FeelGrid { Off, Eighth, Sixteenth, EighthTriplet, SixteenthTriplet, Count };

/** Menu text: "Off", "1/8", "1/16", "1/8T", "1/16T". */
const char* feelGridName (FeelGrid);

/** Moves a note-on tick toward the nearest grid point. strength 0..1 (0 = as sung, 1 = on the grid);
    swing 0..1 delays the off-beat points of straight grids by up to a third of a grid step
    (1 = full triplet shuffle). Tick 0 must be a bar start. */
double feelTick (double tick, int ppq, FeelGrid grid, float strength, float swing);
} // namespace v2l
