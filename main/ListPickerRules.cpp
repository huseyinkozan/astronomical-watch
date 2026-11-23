#include "ListPickerRules.h"

int ListPickerRules::firstVisible( int current, int count, int visibleRows )
{
    if ( current < 0 || current >= count ) {
        return 0;
    }
    const int last = count > visibleRows ? count - visibleRows : 0;
    const int first = current - 1;
    return first < 0 ? 0 : ( first > last ? last : first );
}
