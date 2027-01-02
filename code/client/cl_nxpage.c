/*
===========================================================================
The Split-Screen page of players 2 to 4, from their pause menus in a match.

It is the same page as in Setup > Split-Screen, with everything it leads to.
The game's menus can only be used by one player at a time, so each of them
gets a copy of the ui module for it, with memory of its own, drawn in their
part of the screen. It is loaded when they first open it.

The copy runs on their turn (CL_Local_Select), when the settings in place are
already theirs. While it does, so are the buttons' binds and the cvars that
the menus and the engine tell each other things with.

"nx_playerpage <player>" is what opens the page in the ui module, and
"nx_playerpage 0" saves and closes it. A mod's own menus don't know it.

This program is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free Software
Foundation; either version 2 of the License, or (at your option) any later
version.
===========================================================================
*/

#include "client.h"

#ifdef __SWITCH__	// split screen

#define PAGE_KEYS		( LOCAL_PAD_KEYS + 10 )
#define PAGE_COMMANDS	1024
#define REPEAT_FIRST	350		// ms the D-pad is held before it repeats
#define REPEAT_NEXT		50
#define CURSOR_SHOWN	3000	// ms without moving before it is hidden
#define UI_OLD_API		4

// what each copy of the menus has for itself, and starts with (NULL: as it is)
static const struct {
	const char	*name, *start;
} menuCvars[] = {
	{ "nx_split_menu", "0" }, { "nx_split_player", "0" }, { "nx_split_editing", "0" },
	{ "nx_cursorImage", "" }, { "nx_cursorx", "320" }, { "nx_cursory", "240" }, { "nx_hidecursor", "1" },
	{ "nx_osk", "1" }, { "nx_textfield", "0" }, { "nx_field", "" }, { "nx_field_max", "0" },
	{ "nx_field_numbers", "0" }, { "nx_field_done", "0" },
	{ "nx_touch", "0" }, { "nx_tap", "0" }, { "nx_xmenu", "0" }, { "ui_waitingforkey", "0" },
	{ "nx_profile_list", "" }, { "nx_profile_name", "" }, { "nx_profile_current", "" },
	{ "nx_profile_changed", "0" }, { "ui_mousePitch", "0" }, { "ui_Name", "" }, { "ui_Q3Model", NULL },
};

#define NUM_MENUCVARS	ARRAY_LEN( menuCvars )

typedef struct {
	char	*string;
	float	value;
	int		integer;
} menuCvar_t;

typedef struct {
	vm_t		*vm;
	qboolean	open;
	menuCvar_t	cvars[NUM_MENUCVARS];	// theirs, or player 1's while theirs are in place

	int			keys[PAGE_KEYS];		// held down
	int			numKeys;
	int			repeating, repeatTime;
	int			shift;					// a SHIFT button held while waiting for a new key
	qboolean	click;
	qboolean	letGo;					// nothing counts until everything has been let go of
	int			dx, dy;					// the pointer has moved this much
	int			shownUntil;
	char		commands[PAGE_COMMANDS];
	cursorStep_t stick;
} playerPage_t;

static playerPage_t	pages[LOCAL_PLAYERS + 1];
static cvar_t		*liveCvars[NUM_MENUCVARS];
static int			inside;		// whose cvars and binds are in place, or 0
static qboolean		outside;	// except for a moment (CL_Page_Outside)
static qboolean		unknown;	// these menus don't have such a page

/*
=============================================================================

SWAPPING

=============================================================================
*/

static void CL_Page_SwapCvars( playerPage_t *p ) {
	int		i;

	for ( i = 0; i < NUM_MENUCVARS; i++ ) {
		cvar_t				*var = liveCvars[i];
		const menuCvar_t	other = p->cvars[i];

		p->cvars[i].string = var->string;
		p->cvars[i].value = var->value;
		p->cvars[i].integer = var->integer;
		var->string = other.string;
		var->value = other.value;
		var->integer = other.integer;
	}
}

static void CL_Page_FindCvars( playerPage_t *p ) {
	int		i;

	for ( i = 0; i < NUM_MENUCVARS; i++ ) {
		if ( !liveCvars[i] ) {
			liveCvars[i] = Cvar_Get( menuCvars[i].name, menuCvars[i].start ? menuCvars[i].start : "0", 0 );
		}
		if ( !p->cvars[i].string ) {
			p->cvars[i].string = CopyString( menuCvars[i].start ? menuCvars[i].start : liveCvars[i]->string );
			p->cvars[i].value = atof( p->cvars[i].string );
			p->cvars[i].integer = atoi( p->cvars[i].string );
		}
	}
}

// on their turn
static void CL_Page_Enter( int player ) {
	inside = player;
	CL_Page_SwapCvars( &pages[player] );
	CL_Local_SwapBinds( player );
}

// also when their turn ends in the middle of it, as an error does
void CL_Page_Leave( void ) {
	const int	player = inside;

	if ( !player || outside ) {
		return;
	}
	inside = 0;
	CL_Local_SwapBinds( player );
	CL_Page_SwapCvars( &pages[player] );
}

// whether what is going on now was asked for by one of these
qboolean CL_Page_Running( void ) {
	return inside != 0;
}

qboolean CL_Page_AnyOpen( void ) {
	int		i;

	for ( i = 2; i <= LOCAL_PLAYERS; i++ ) {
		if ( pages[i].open ) {
			return qtrue;
		}
	}
	return qfalse;
}

/*
=============================================================================

THE COPY OF THE MENUS

=============================================================================
*/

// something that works on a player's settings while they aren't in place
static void CL_Page_Outside( const char *command ) {
	const int	player = inside;

	CL_Local_SwapBinds( player );
	outside = qtrue;
	CL_Local_Select( 1 );
	Cmd_ExecuteString( command );
	CL_Local_Select( player );
	outside = qfalse;
	CL_Local_SwapBinds( player );
}

static void CL_Page_Command( const char *command ) {
	static const char *const settings[] = { "nx_profile", "nx_profiles", "splitprofile", "nx_disconnect" };
	char	name[64];
	int		i;

	while ( *command == ' ' || *command == '\t' ) {
		command++;
	}
	if ( !command[0] ) {
		return;
	}
	Q_strncpyz( name, command, sizeof( name ) );
	name[strcspn( name, " \t" )] = '\0';

	for ( i = 0; i < ARRAY_LEN( settings ); i++ ) {
		if ( !Q_stricmp( name, settings[i] ) ) {
			CL_Page_Outside( command );
			return;
		}
	}
	if ( !Q_stricmp( name, "showosk" ) ) {
		// what closes the keyboard isn't meant for the menu
		pages[inside].letGo = qtrue;
	} else if ( !CL_Local_Allowed( command ) ) {
		return;
	}
	Cmd_ExecuteString( command );
}

static void CL_Page_Commands( const char *text ) {
	char		buffer[PAGE_COMMANDS];
	char		*start, *s;
	qboolean	quoted = qfalse;

	Q_strncpyz( buffer, text, sizeof( buffer ) );
	for ( start = s = buffer; ; s++ ) {
		if ( *s == '"' ) {
			quoted = !quoted;
		}
		if ( !*s || *s == '\n' || ( *s == ';' && !quoted ) ) {
			const qboolean	end = !*s;

			*s = '\0';
			CL_Page_Command( start );
			if ( end ) {
				break;
			}
			start = s + 1;
			quoted = qfalse;
		}
	}
}

// what they asked for to be done once the menus are finished
static void CL_Page_RunCommands( playerPage_t *p ) {
	char	commands[PAGE_COMMANDS];

	if ( p->commands[0] ) {
		Q_strncpyz( commands, p->commands, sizeof( commands ) );
		p->commands[0] = '\0';
		CL_Page_Commands( commands );
	}
}

// the few things that would reach past the player whose menus these are
static intptr_t CL_Page_SystemCalls( intptr_t *args ) {
	playerPage_t	*p = &pages[inside];

	switch ( args[0] ) {
	case UI_PRINT:
		// (while loading, it would show in player 1's view)
		Com_DPrintf( "%s", (const char *)VMA(1) );
		return 0;

	case UI_CVAR_SET:
		if ( !Q_stricmp( VMA(1), "cl_paused" ) ) {
			return 0;
		}
		break;

	case UI_CMD_EXECUTETEXT:
		if ( args[1] == EXEC_NOW ) {
			CL_Page_Commands( VMA(2) );
		} else {
			Q_strcat( p->commands, sizeof( p->commands ), VMA(2) );
			Q_strcat( p->commands, sizeof( p->commands ), "\n" );
		}
		return 0;

	case UI_KEY_ISDOWN:
		return args[1] == K_MOUSE1 && p->click;

	case UI_KEY_SETCATCHER:
		// (the usual way lets go of player 1's keys)
		Key_SwapCatcher( args[1] );
		return 0;

	case UI_KEY_CLEARSTATES:
	case UI_KEY_SETOVERSTRIKEMODE:
	case UI_UPDATESCREEN:
	case UI_LAN_LOADCACHEDSERVERS:
	case UI_LAN_SAVECACHEDSERVERS:
	case UI_S_STOPBACKGROUNDTRACK:
	case UI_S_STARTBACKGROUNDTRACK:
		return 0;

	default:
		break;
	}
	return CL_UISystemCalls( args );
}

static qboolean CL_Page_Load( playerPage_t *p ) {
	vmInterpret_t	interpret = Cvar_VariableValue( "vm_ui" );
	const int		start = Sys_Milliseconds();
	int				version;

	// a native library can only be loaded once
	if ( interpret == VMI_NATIVE ) {
		interpret = VMI_BYTECODE;
	}
	p->vm = VM_CreateInstance( "ui", CL_Page_SystemCalls, interpret );
	if ( !p->vm ) {
		return qfalse;
	}
	version = VM_Call( p->vm, UI_GETAPIVERSION );
	if ( version != UI_API_VERSION && version != UI_OLD_API ) {
		VM_Free( p->vm );
		p->vm = NULL;
		return qfalse;
	}
	VM_Call( p->vm, UI_INIT, qfalse );
	Com_DPrintf( "Loaded the menus for player %i in %i ms\n", inside, Sys_Milliseconds() - start );
	return qtrue;
}

/*
===============
CL_Page_Open

On their turn. qfalse if these menus have no such page
===============
*/
qboolean CL_Page_Open( int player ) {
	playerPage_t	*p;
	qboolean		first;

	if ( player < 2 || player > LOCAL_PLAYERS || unknown ) {
		return qfalse;
	}
	p = &pages[player];
	CL_Page_FindCvars( p );
	CL_Split_ListPlayers();
	CL_Page_Enter( player );
	p->commands[0] = '\0';
	first = !p->vm;
	if ( first && !CL_Page_Load( p ) ) {
		unknown = qtrue;
	} else {
		Cmd_TokenizeString( va( "nx_playerpage %i", player ) );
		if ( !VM_Call( p->vm, UI_CONSOLE_COMMAND, cls.realtime ) ) {
			unknown = qtrue;
			VM_Free( p->vm );
			p->vm = NULL;
		} else if ( first ) {
			// the cursor starts in the corner: move it in, onto the title
			VM_Call( p->vm, UI_MOUSE_EVENT, 320, 16 );
		}
		CL_Page_RunCommands( p );
	}
	CL_Page_Leave();
	Key_SwapCatcher( KEYCATCH_UI );		// (the pause menu's)
	if ( unknown ) {
		return qfalse;
	}

	p->open = qtrue;
	p->letGo = qtrue;
	p->numKeys = 0;
	p->repeating = 0;
	p->shift = 0;
	p->click = qfalse;
	p->dx = p->dy = 0;
	p->shownUntil = 0;
	return qtrue;
}

qboolean CL_Page_IsOpen( int player ) {
	return player >= 2 && player <= LOCAL_PLAYERS && pages[player].open;
}

// without a word to the menus: the match is over, or the player gone
void CL_Page_Forget( int player ) {
	if ( player >= 2 && player <= LOCAL_PLAYERS ) {
		pages[player].open = qfalse;
	}
}

// before the memory they are in is cleared, or the renderer restarted
void CL_Page_Shutdown( void ) {
	int		i;

	for ( i = 2; i <= LOCAL_PLAYERS; i++ ) {
		if ( pages[i].vm ) {
			VM_Free( pages[i].vm );
			pages[i].vm = NULL;
		}
		pages[i].open = qfalse;
	}
	unknown = qfalse;
}

// the menus have closed themselves
static void CL_Page_CheckClosed( playerPage_t *p ) {
	if ( !( Key_GetCatcher() & KEYCATCH_UI ) ) {
		p->open = qfalse;
		Key_SwapCatcher( KEYCATCH_UI );
	}
}

/*
=============================================================================

USING IT

=============================================================================
*/

static qboolean CL_Page_Held( const int *keys, int count, int key ) {
	int		i;

	for ( i = 0; i < count; i++ ) {
		if ( keys[i] == key ) {
			return qtrue;
		}
	}
	return qfalse;
}

// what a button does in a menu, as for controller 1.
// (SDL has the Switch's A and B, and X and Y, the other way around)
static int CL_Page_MenuKey( int key ) {
	switch ( key ) {
	case K_PAD0_B:				return K_ENTER;
	case K_PAD0_A:				return K_MOUSE2;
	case K_PAD0_RIGHTTRIGGER:	return K_MOUSE1;
	case K_PAD0_DPAD_UP:		return K_UPARROW;
	case K_PAD0_DPAD_DOWN:		return K_DOWNARROW;
	case K_PAD0_DPAD_LEFT:		return K_LEFTARROW;
	case K_PAD0_DPAD_RIGHT:		return K_RIGHTARROW;
	default:					return 0;
	}
}

static qboolean CL_Page_Typing( void ) {
	return Cvar_VariableIntegerValue( "nx_textfield" ) != 0;
}

static void CL_Page_Repeat( playerPage_t *p, int key ) {
	if ( key == K_PAD0_Y ) {
		if ( CL_Page_Typing() ) {
			VM_Call( p->vm, UI_KEY_EVENT, ( 'h' - 'a' + 1 ) | K_CHAR_FLAG, qtrue );
		}
	} else {
		VM_Call( p->vm, UI_KEY_EVENT, CL_Page_MenuKey( key ), qtrue );
	}
}

static void CL_Page_Press( playerPage_t *p, int key ) {
	// waiting for a button to bind, it is only that button
	const qboolean	binding = Cvar_VariableIntegerValue( "ui_waitingforkey" ) != 0;
	const int		menuKey = CL_Page_MenuKey( key );

	// SHIFT and a button together are that button's key on the layer. SHIFT let go
	// of by itself is a key like any other (as in CL_KeyEvent)
	if ( binding && Key_IsShiftBind( Key_GetBinding( key ) ) ) {
		p->shift = key;
		return;
	}
	if ( binding && Key_ShiftGroupOn( key ) ) {
		int i;

		// The button which opened the prompt can still be held.
		for ( i = 0; i < p->numKeys; i++ ) {
			if ( Key_IsShiftBind( Key_GetBinding( p->keys[i] ) ) ) {
				VM_Call( p->vm, UI_KEY_EVENT, Key_ShiftKey( key ), qtrue );
				return;
			}
		}
	}

	VM_Call( p->vm, UI_KEY_EVENT, key, qtrue );
	if ( binding ) {
		return;
	}
	if ( menuKey ) {
		if ( menuKey == K_MOUSE1 ) {
			p->click = qtrue;
			p->shownUntil = cls.realtime + CURSOR_SHOWN;
		}
		VM_Call( p->vm, UI_KEY_EVENT, menuKey, qtrue );
	} else if ( key == K_PAD0_LEFTSHOULDER ) {
		CL_Page_Command( "showosk" );
	} else if ( key == K_PAD0_Y ) {
		if ( CL_Page_Typing() ) {
			CL_Page_Repeat( p, key );
		} else if ( !Cvar_VariableIntegerValue( "nx_xmenu" ) ) {
			VM_Call( p->vm, UI_MOUSE_EVENT, 320 - Cvar_VariableIntegerValue( "nx_cursorx" ),
				240 - Cvar_VariableIntegerValue( "nx_cursory" ) );
			p->shownUntil = cls.realtime + CURSOR_SHOWN;
		}
	}
	if ( key == K_PAD0_Y || ( key >= K_PAD0_DPAD_UP && key <= K_PAD0_DPAD_RIGHT ) ) {
		p->repeating = key;
		p->repeatTime = cls.realtime + REPEAT_FIRST;
	}
}

static void CL_Page_Release( playerPage_t *p, int key ) {
	const int	menuKey = CL_Page_MenuKey( key );

	if ( menuKey == K_MOUSE1 ) {
		p->click = qfalse;
	}
	if ( key == p->repeating ) {
		p->repeating = 0;
	}
	if ( key == p->shift ) {
		p->shift = 0;
		if ( !p->letGo && Cvar_VariableIntegerValue( "ui_waitingforkey" ) ) {
			VM_Call( p->vm, UI_KEY_EVENT, key, qtrue );
		}
	}
	VM_Call( p->vm, UI_KEY_EVENT, key, qfalse );
	if ( menuKey ) {
		VM_Call( p->vm, UI_KEY_EVENT, menuKey, qfalse );
	}
}

/*
===============
CL_Page_Input

What their controller does, on their turn. qtrue: out of the pause menu too
===============
*/
qboolean CL_Page_Input( int player, const inPad_t *in, qboolean *togglePointer ) {
	static const int	sticks[2][4] = {
		{ K_PAD0_LEFTSTICK_LEFT, K_PAD0_LEFTSTICK_RIGHT, K_PAD0_LEFTSTICK_UP, K_PAD0_LEFTSTICK_DOWN },
		{ K_PAD0_RIGHTSTICK_LEFT, K_PAD0_RIGHTSTICK_RIGHT, K_PAD0_RIGHTSTICK_UP, K_PAD0_RIGHTSTICK_DOWN }
	};
	playerPage_t	*p = &pages[player];
	int				keys[PAGE_KEYS], old[PAGE_KEYS];
	int				numKeys = in->numKeys, numOld;
	int				dx, dy, i, j;
	qboolean		leave = qfalse;

	Com_Memcpy( keys, in->keys, sizeof( in->keys ) );
	if ( in->triggers[0] > 16384 ) {
		keys[numKeys++] = K_PAD0_LEFTTRIGGER;
	}
	if ( in->triggers[1] > 16384 ) {
		keys[numKeys++] = K_PAD0_RIGHTTRIGGER;
	}

	CL_Page_Enter( player );
#ifdef __SWITCH__	// background
	if ( CL_Keyboard_Collect() ) {
		p->letGo = qtrue;
	}
#endif

	// the sticks are only like buttons while one is being chosen for something
	if ( p->letGo || Cvar_VariableIntegerValue( "ui_waitingforkey" ) ) {
		for ( i = 0; i < 2; i++ ) {
			const int	*stick = i ? in->look : in->move;

			for ( j = 0; j < 4; j++ ) {
				if ( ( j & 1 ? stick[j >> 1] : -stick[j >> 1] ) > 16384 ) {
					keys[numKeys++] = sticks[i][j];
				}
			}
		}
	}
	if ( p->letGo ) {
		for ( i = 0; i < p->numKeys; i++ ) {
			CL_Page_Release( p, p->keys[i] );
		}
		p->numKeys = 0;
		p->letGo = numKeys > 0;
		p->dx = p->dy = 0;
		CL_Page_Leave();
		return qfalse;
	}

	// their cursor
	dx = in->move[0] / 4096;
	dy = in->move[1] / 4096;
	CL_Cursor_ScaleStick( &p->stick, &dx, &dy );
	dx += p->dx;
	dy += p->dy;
	p->dx = p->dy = 0;
	if ( ( dx || dy ) && !Cvar_VariableIntegerValue( "ui_waitingforkey" ) ) {
		if ( abs( dx ) + abs( dy ) > 1 ) {
			p->shownUntil = cls.realtime + CURSOR_SHOWN;
		}
		VM_Call( p->vm, UI_MOUSE_EVENT, dx, dy );
	}

	numOld = p->numKeys;
	Com_Memcpy( old, p->keys, sizeof( old ) );
	Com_Memcpy( p->keys, keys, sizeof( keys ) );
	p->numKeys = numKeys;
	for ( i = 0; i < numOld; i++ ) {
		if ( !CL_Page_Held( keys, numKeys, old[i] ) ) {
			CL_Page_Release( p, old[i] );
		}
	}
	for ( i = 0; i < numKeys && !p->letGo; i++ ) {
		if ( CL_Page_Held( old, numOld, keys[i] ) ) {
			continue;
		}
		CL_Local_Touched( player );
		if ( !Cvar_VariableIntegerValue( "ui_waitingforkey" ) ) {
			if ( keys[i] == K_PAD0_START ) {
				// saves what the open page keeps until it is left
				Cmd_TokenizeString( "nx_playerpage 0" );
				VM_Call( p->vm, UI_CONSOLE_COMMAND, cls.realtime );
				leave = qtrue;
				break;
			}
			if ( keys[i] == K_PAD0_RIGHTSHOULDER ) {
				*togglePointer = qtrue;
				continue;
			}
		}
		CL_Page_Press( p, keys[i] );
	}
	if ( p->repeating && cls.realtime - p->repeatTime >= 0 && !leave && !p->letGo ) {
		p->repeatTime = cls.realtime + REPEAT_NEXT;
		CL_Page_Repeat( p, p->repeating );
	}
	CL_Page_RunCommands( p );

	if ( leave ) {
		p->open = qfalse;
		Key_SwapCatcher( KEYCATCH_UI );
	} else {
		CL_Page_CheckClosed( p );
	}
	CL_Page_Leave();
	return leave;
}

// their pointer moved (not on their turn)
void CL_Page_Move( int player, int dx, int dy ) {
	pages[player].dx += dx;
	pages[player].dy += dy;
}

/*
===============
CL_Page_Draw

On their turn, with their part of the screen set up
===============
*/
void CL_Page_Draw( int player ) {
	static const float	black[4] = { 0, 0, 0, 1 };
	const float			vw = cls.glconfig.vidWidth, vh = cls.glconfig.vidHeight;
	playerPage_t		*p = &pages[player];
	float				scale, left, size;

	if ( !CL_Page_IsOpen( player ) ) {
		return;
	}
	CL_Page_Enter( player );
	if ( VM_Call( p->vm, UI_IS_FULLSCREEN ) ) {
		re.SetColor( black );
		re.DrawStretchPic( 0, 0, vw, vh, 0, 0, 0, 0, cls.whiteShader );
		re.SetColor( NULL );
	}
	VM_Call( p->vm, UI_REFRESH, cls.realtime );
	CL_Page_RunCommands( p );
	CL_Page_CheckClosed( p );

	if ( p->open && ( CL_Split_Pointer( player ) || p->shownUntil > cls.realtime ) ) {
		// the menus are 4:3, in the middle
		scale = vh / 480.0f;
		left = 0.5f * ( vw - 640.0f * scale );
		size = 32.0f * scale;
		re.SetColor( NULL );
		re.DrawStretchPic( left + Cvar_VariableValue( "nx_cursorx" ) * scale - size * 0.5f,
			Cvar_VariableValue( "nx_cursory" ) * scale - size * 0.5f, size, size, 0, 0, 1, 1,
			CL_Cursor_AimShader( player ) );
	}
	CL_Page_Leave();
}

#endif
