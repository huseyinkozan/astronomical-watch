#pragma once

// The list picker's rules without LVGL, for the host tests (tests/ListPickerTest.cpp).
namespace ListPickerRules
{
// The first row shown when the list opens: `current` visible and, when the list scrolls, the
// second from the top, as the launcher places the last opened part; a `current` outside the
// list shows the top.
int firstVisible( int current, int count, int visibleRows );
}
