// Host test of main/ListPickerRules.cpp: where the list picker opens
// (docs/superpowers/specs/2026-11-23-raise-wake-design.md, "The list picker").
// Build and run: sh tests/run_host_tests.sh

#include <cstdio>

#include "ListPickerRules.h"

static int failures = 0;
static int checks = 0;

static void check( const char *name, int value, int expected )
{
    ++checks;
    if ( value != expected ) {
        printf( "FAIL %s: %d, expected %d\n", name, value, expected );
        ++failures;
    }
}

int main()
{
    check( "fitsAll", ListPickerRules::firstVisible( 3, 5, 6 ), 0 );
    check( "currentSecondFromTop", ListPickerRules::firstVisible( 5, 12, 6 ), 4 );
    check( "firstStaysAtTop", ListPickerRules::firstVisible( 0, 12, 6 ), 0 );
    check( "firstVisibleKeepsLastInView", ListPickerRules::firstVisible( 11, 12, 6 ), 6 );
    check( "outOfRangeCurrent", ListPickerRules::firstVisible( -1, 12, 6 ), 0 );
    printf( "ListPicker: %d checks, %d failures\n", checks, failures );
    return failures == 0 ? 0 : 1;
}
