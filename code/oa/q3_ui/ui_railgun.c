// Setup > Player > Railgun is Quake 3's (q3_ui/ui_railgun.c) with OpenArena's
// artwork. Including ui_local.h here first means the file gets OpenArena's
// menus: the one it asks for has the same include guard.
#include "ui_local.h"

#define RAILGUN_OPENARENA
#include "../../q3_ui/ui_railgun.c"
