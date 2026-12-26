#pragma once

#include "Screen.h"

// The cycle page's places that both its drawing (CycleParts.cpp) and its taps (CyclePages.cpp)
// use, on the screen: the upright picture's, or the turned one's.
class CycleLayout
{
public:
    // The drawings keep the upright picture's width, a column in the middle of the turned one.
    static constexpr int Left = ( Screen::Width - 410 ) / 2;
    static constexpr int End = Left + 410;
    static constexpr int Centre = Screen::Width / 2;

    // The spiral's centre and its legend's "?"; turned, the spiral is on the left and its texts
    // from TextLeft on are on its right.
    static constexpr int SpiralX = Screen::fit( 205, 195 );
    static constexpr int SpiralY = Screen::fit( 236, 214 );
    static constexpr int HelpX = Screen::fit( 342, 424 );
    static constexpr int HelpY = Screen::fit( 76, 104 );
    static constexpr int TextLeft = 366;

    // The calendar: the first cell's number (its middle and line) and the distances of the cells.
    static constexpr int DayX = Left + 60;
    static constexpr int DayY = Screen::fit( 132, 108 );
    static constexpr int DayStepX = 48;
    static constexpr int DayStepY = Screen::fit( 56, 46 );

    // The settings rows.
    static constexpr int RowTop = Screen::fit( 80, 44 );
    static constexpr int RowStep = Screen::fit( 64, 58 );
    static constexpr int RowHeight = Screen::fit( 56, 50 );

    // A day's entry: the flow keys, the two keys under them, Cancel and OK.
    static constexpr int FlowLeft = Left + 44;
    static constexpr int FlowStep = 82;
    static constexpr int FlowTop = Screen::fit( 134, 102 );
    static constexpr int FlowBottom = Screen::fit( 222, 190 );
    static constexpr int MarkTop = Screen::fit( 276, 222 );
    static constexpr int MarkBottom = Screen::fit( 350, 290 );
    static constexpr int DoneTop = Screen::fit( 390, 312 );
    static constexpr int DoneBottom = Screen::fit( 450, 368 );

    // The keypad under the PIN's title and dots.
    static constexpr int KeypadY = Screen::fit( 150, 116 );
};
