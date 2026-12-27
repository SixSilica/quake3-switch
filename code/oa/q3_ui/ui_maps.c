// The map browser is Quake 3's (q3_ui/ui_maps.c) with OpenArena's artwork.
// Including ui_local.h here first means the file gets OpenArena's menus: the
// one it asks for has the same include guard.
#include "ui_local.h"

// OpenArena's older shared header has no ARRAY_LEN
#ifndef ARRAY_LEN
#define ARRAY_LEN( x )	( sizeof( x ) / sizeof( *( x ) ) )
#endif

#define MAPS_OPENARENA
#include "../../q3_ui/ui_maps.c"
