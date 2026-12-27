/*
===========================================================================
Copyright (C) 2009 Poul Sander

This file is part of the Open Arena source code.

Open Arena source code is free software; you can redistribute it
and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.

Open Arena source code is distributed in the hope that it will be
useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Open Arena source code; if not, write to the Free Software
Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
===========================================================================
*/

#include "ui_local.h"

/*
=================
UI_VoteTimelimitMenu
 *Called from outside. The screen is the frag limit's
=================
*/
void UI_VoteTimelimitMenu( void ) {
    UI_VoteLimitMenu( "CALL VOTE - TIMELIMIT", "timelimit", "g_voteMinTimelimit", "g_voteMaxTimelimit", "MINUTES" );
}
