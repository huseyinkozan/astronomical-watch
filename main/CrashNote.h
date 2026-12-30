#pragma once

#include <cstdint>

// What the watch was doing, kept in RTC memory through a reset, and after a crash written to the log with the core dump's
// task, reason and addresses. The addresses become lines of code with the version's ELF file:
// xtensa-esp32s3-elf-addr2line -pfiaC -e <elf> <addresses>. Read with tools/read_events.py.
class CrashNote
{
public:
    enum Task
    {
        Main = 0,
        Internet = 1,
        TaskCount = 2
    };

    // The part on the screen (Display's tile and page numbers).
    static void shown( int tile, int page, int part );
    // At most 11 characters; empty: nothing special.
    static void work( Task task, const char *what );
    // The main loop, every second: a watch that hung shows how long it had run before.
    static void alive();

    // At a boot other than a deep-sleep wake, before anything is noted: writes the crash, if it was one, and starts afresh.
    // `utcTime` 0: the time was not read.
    static void begin( uint32_t utcTime );
    // Whether the last reset was a crash (a panic, a watchdog, a brownout).
    static bool crashed();

    // Forgets the crashes and the core dump, once they were looked into.
    static void clear();

    // Every crash kept, oldest first, as "CRASH ..." lines.
    typedef void ( *LineWriter )( const char *line, void *user );
    static void write( int utcOffsetMinutes, LineWriter writer, void *user );
};
