#pragma once

// Development builds: how long each of the watch's computations takes (docs/hardware.md, "Computations").
class ComputeTimes
{
public:
    // Prints a line for each, in a task of its own; about 20 seconds.
    static void print();
};
