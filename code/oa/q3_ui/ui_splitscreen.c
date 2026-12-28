// Setup > Split-Screen is Quake 3's (q3_ui/ui_splitscreen.c) with OpenArena's
// artwork. Including ui_local.h here first means the file gets OpenArena's
// menus: the one it asks for has the same include guard.
#include "ui_local.h"

#define SPLIT_OPENARENA
#include "../../q3_ui/ui_splitscreen.c"
