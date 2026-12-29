#pragma once

// The order and visibility of a page's parts or of the face styles, as the setup portal sets
// them (Settings::ClockOrder and the like): the order is a list of part numbers in 3-bit fields
// (the first part in the lowest bits, up to eight), the hidden ones a bit mask. A value that is
// not a permutation (0, the default) means the natural order. Plain C++ for the host tests.
class PartOrder
{
public:
    static const int MaxParts = 8;

    // Writes the parts to show, in order, to `parts` and returns how many; at least one, even if
    // everything is hidden. `alwaysShown`: a part that cannot be hidden (-1: none).
    static int decode( int order, int hidden, int count, int alwaysShown, int parts[MaxParts] );

    // Puts `part` at place `place` (0 first; at most the end) of the `shown` entries of `parts`, which
    // needs room for one more; returns the new count. For the launcher's pages past the eighth, which the
    // saved order has no number for: each has its place in a setting of its own.
    static int insert( int *parts, int shown, int part, int place );

    // The part `steps` places after `current` in `parts` (wrapping); `current` when it is not
    // there.
    static int step( const int *parts, int shown, int current, int steps );

    // The position of `part` in `parts`, -1 when it is not shown.
    static int position( const int *parts, int shown, int part );

    // `part` while it is shown, else the first part shown (a page built again after its parts
    // were hidden in the portal).
    static int keep( const int *parts, int shown, int part );
};
