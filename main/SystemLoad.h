#pragma once

#include "Corners.h"

// The chip's own state for the corner gauges (FaceConfig::RamGauge, CpuGauge, TemperatureGauge), read
// only while a gauge shows it, in active mode. The battery's current is not among them: nothing on
// the board measures it (docs/hardware.md, AXP2101).
class SystemLoad
{
public:
    // Fills the context's values that `gauges` (FaceConfig::GaugeItem by corner) ask for.
    static void read( const uint8_t gauges[Corners::CornerCount], Corners::Context &context );
};
