/*
===========================================================================
Split-screen setup: settings for each player.

Player 1 is the game as it always was (q3config.cfg and nx_settings.cfg).
Players 2 to 4 have their own model, name, controller binds and everything on
the Controls screens. To change them their settings are loaded over player 1's,
the ordinary Player and Controls screens are used, then they are saved and
player 1's are put back. Meanwhile nothing else is written or sent anywhere.

"splitprofile <2-4>" loads a player, "splitprofile 0" is done with them.

Like player 1's, what concerns the Switch itself (gyro, aim assist, rumble,
pointer) is the same in every game, in nx_player<n>.cfg, and the rest is per
game, in <game>/nx_player<n>.cfg.

This program is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free Software
Foundation; either version 2 of the License, or (at your option) any later
version.
===========================================================================
*/

#include "client.h"

#ifdef __SWITCH__	// split screen

#define SPLIT_PLAYERS	4
#define SPLIT_VALUE		256

typedef struct {
	const char	*name;
	const char	*def;		// only for one the game has not made yet
} splitCvar_t;

static const splitCvar_t splitCvars[] = {
	// the Player screens
	{ "name", "UnnamedPlayer" }, { "handicap", "100" }, { "color1", "4" }, { "color2", "5" },
	{ "model", "sarge" }, { "headmodel", "sarge" },
	{ "team_model", "james" }, { "team_headmodel", "*james" },

	// the Controls screens
	{ "cl_run", "1" }, { "cl_freelook", "1" }, { "sensitivity", "5" },
	{ "m_pitch", "0.022" }, { "m_filter", "0" },
	{ "cg_autoswitch", "1" }, { "cg_voipTeamOnly", "0" },
	{ "cg_fov", "90" }, { "cg_zoomfov", "22.5" },
	{ "joy_threshold", "0.15" },
	{ "j_pitch", "0.005" }, { "j_yaw", "-0.0065" }, { "j_zoomScale", "0.5" },

	{ "in_gyromouse", "0" }, { "in_gyromouse_pitch", "-27.0" }, { "in_gyromouse_yaw", "-30.0" },
	{ "in_gyromouse_deadzone", "0.005" }, { "in_gyromouse_wheel", "1" },
	{ "in_gyromouse_settle", "0" }, { "in_gyromouse_gapfill", "1" }, { "in_gyromouse_info", "0" },
	{ "in_gyromouse_mode", "1" }, { "in_gyromouse_freeaim", "0" }, { "in_gyromouse_turndots", "1" },
	{ "in_gyromouse_inner_yaw", "26" }, { "in_gyromouse_inner_pitch", "26" },
	{ "in_gyromouse_zoomscale", "0.78" },
	{ "in_gyromouse_turnspeed_yaw", "260" }, { "in_gyromouse_turnspeed_pitch", "260" },
	{ "in_gyromouse_turnsens_yaw", "0.8" }, { "in_gyromouse_turnsens_pitch", "0.8" },
	{ "in_gyromouse_preset", "0" }, { "in_gyromouse_saved", "80 80 260 260 26 26 78" },
	{ "in_gyromouse_custom", "" },
	{ "in_twist_left", "0" }, { "in_twist_right", "0" },
	{ "in_twist_sens_left", "1" }, { "in_twist_sens_right", "1" },
	{ "in_twist_offset_left", "15" }, { "in_twist_offset_right", "15" },
	{ "in_pointer", "0" },
	{ "in_rumble", "1" }, { "in_rumble_fire", "0.5" }, { "in_rumble_explosion", "1" },
	{ "in_rumble_hit", "0.5" },

	{ "cl_aimAssist", "0" }, { "cl_aimAssistType", "1" }, { "cl_aimAssistRange", "1550" },
	{ "cl_aimAssistStrength", "0.5" }, { "cl_aimAssistAngle", "15" },
	{ "cl_aimAssistSlowdown", "0.5" }, { "cl_aimAssistFollow", "0.6" },
	{ "cl_aimAssistBubble", "1" }, { "cl_aimAssistDebug", "0" },
};

#define NUM_SPLITCVARS	ARRAY_LEN( splitCvars )

typedef struct {
	char	values[NUM_SPLITCVARS][SPLIT_VALUE];
	char	*binds[MAX_KEYS];
} splitSettings_t;

static splitSettings_t	p1;			// player 1's, while someone else's are loaded
static int				editing;	// whose are loaded, or 0
static qboolean			pointerOn[SPLIT_PLAYERS + 1];	// their Joy-Con Pointer settings

/*
===============
CL_Split_Editing

The player whose settings are loaded in place of player 1's, or 0.
===============
*/
int CL_Split_Editing( void ) {
	return editing;
}

/*
===============
CL_Split_Pad

The controller (0 is the first) of the player whose settings are loaded.
===============
*/
int CL_Split_Pad( void ) {
	// in a match it is whoever's turn it is, whose rumble settings are loaded
	const int	player = CL_Local_Current() > 1 ? CL_Local_Current() : editing;
	const int	pad = player ? CL_Split_PlayerPad( player ) : -1;

	return pad > 0 ? pad : 0;
}

// a player's controller (0 is the first), or -1
int CL_Split_PlayerPad( int player ) {
	const int	pad = player - 1 - ( Cvar_VariableIntegerValue( "in_splitKeyboard" ) ? 1 : 0 );

	return pad >= 0 && pad < SPLIT_PLAYERS ? pad : -1;
}

// whose a controller is, or 0
int CL_Split_PadPlayer( int pad ) {
	const int	player = pad + 1 + ( Cvar_VariableIntegerValue( "in_splitKeyboard" ) ? 1 : 0 );

	return player <= SPLIT_PLAYERS ? player : 0;
}

static int CL_Split_Index( const char *name ) {
	int		i;

	for ( i = 0; i < NUM_SPLITCVARS - 1; i++ ) {
		if ( !strcmp( splitCvars[i].name, name ) ) {
			break;
		}
	}
	return i;
}

// whether a player has the pointer on, whoever's settings are loaded
qboolean CL_Split_Pointer( int player ) {
	if ( player == ( editing ? editing : 1 ) ) {
		return Cvar_VariableIntegerValue( "in_pointer" ) != 0;
	}
	if ( player == 1 ) {
		return atoi( p1.values[CL_Split_Index( "in_pointer" )] ) != 0;
	}
	return pointerOn[player];
}

static void CL_Split_Files( int player, char *shared, char *game, int size ) {
	Com_sprintf( shared, size, "nx_player%i.cfg", player );
	Com_sprintf( game, size, "%s/nx_player%i.cfg", FS_GetCurrentGameDir(), player );
}

static void CL_Split_GetCvars( splitSettings_t *s ) {
	int		i;

	for ( i = 0; i < NUM_SPLITCVARS; i++ ) {
		Cvar_VariableStringBuffer( splitCvars[i].name, s->values[i], SPLIT_VALUE );
	}
}

static void CL_Split_KeepBinds( splitSettings_t *s ) {
	int		key;

	for ( key = 0; key < MAX_KEYS; key++ ) {
		const char *binding = Key_GetBinding( key );

		if ( s->binds[key] ) {
			Z_Free( s->binds[key] );
		}
		s->binds[key] = binding && binding[0] ? CopyString( binding ) : NULL;
	}
}

// reads one of a player's two files over what is loaded now, if it exists
static qboolean CL_Split_Read( const char *filename ) {
	fileHandle_t	f;
	const long		len = FS_SV_FOpenFileRead( filename, &f );
	char			*text, *line, *next;
	int				i;

	if ( !f ) {
		return qfalse;
	}
	if ( len <= 0 || len > 0x10000 ) {
		FS_FCloseFile( f );
		return qfalse;
	}
	text = Z_Malloc( len + 1 );
	FS_Read( text, len, f );
	text[len] = '\0';
	FS_FCloseFile( f );

	for ( line = text; line; line = next ) {
		next = strchr( line, '\n' );
		if ( next ) {
			*next++ = '\0';
		}
		Cmd_TokenizeString( line );
		if ( Cmd_Argc() < 3 ) {
			continue;
		}
		if ( !Q_stricmp( Cmd_Argv( 0 ), "seta" ) ) {
			// only a player's own settings can be in here
			for ( i = 0; i < NUM_SPLITCVARS; i++ ) {
				if ( !Q_stricmp( Cmd_Argv( 1 ), splitCvars[i].name ) ) {
					Cvar_Set( splitCvars[i].name, Cmd_Argv( 2 ) );
					break;
				}
			}
		} else if ( !Q_stricmp( Cmd_Argv( 0 ), "bind" ) ) {
			const int key = Key_StringToKeynum( Cmd_Argv( 1 ) );

			if ( key >= 0 && Key_IsPadKey( key ) ) {
				Key_SetBinding( key, Cmd_Argv( 2 ) );
			}
		}
	}

	Z_Free( text );
	return qtrue;
}

// the same, into a player's own copies rather than the live settings
static qboolean CL_Split_ReadInto( const char *filename, char **values, char **binds ) {
	fileHandle_t	f;
	const long		len = FS_SV_FOpenFileRead( filename, &f );
	char			*text, *line, *next;
	int				i;

	if ( !f ) {
		return qfalse;
	}
	if ( len <= 0 || len > 0x10000 ) {
		FS_FCloseFile( f );
		return qfalse;
	}
	text = Z_Malloc( len + 1 );
	FS_Read( text, len, f );
	text[len] = '\0';
	FS_FCloseFile( f );

	for ( line = text; line; line = next ) {
		next = strchr( line, '\n' );
		if ( next ) {
			*next++ = '\0';
		}
		Cmd_TokenizeString( line );
		if ( Cmd_Argc() < 3 ) {
			continue;
		}
		if ( !Q_stricmp( Cmd_Argv( 0 ), "seta" ) ) {
			for ( i = 0; i < NUM_SPLITCVARS; i++ ) {
				if ( !Q_stricmp( Cmd_Argv( 1 ), splitCvars[i].name ) ) {
					Z_Free( values[i] );
					values[i] = CopyString( Cmd_Argv( 2 ) );
					break;
				}
			}
		} else if ( !Q_stricmp( Cmd_Argv( 0 ), "bind" ) ) {
			const int key = Key_StringToKeynum( Cmd_Argv( 1 ) );

			if ( key >= 0 && Key_IsPadKey( key ) ) {
				if ( binds[key] ) {
					Z_Free( binds[key] );
				}
				binds[key] = CopyString( Cmd_Argv( 2 ) );
			}
		}
	}

	Z_Free( text );
	return qtrue;
}

qboolean CL_Split_IsCvar( const char *name ) {
	int		i;

	for ( i = 0; i < NUM_SPLITCVARS; i++ ) {
		if ( !Q_stricmp( splitCvars[i].name, name ) ) {
			return qtrue;
		}
	}
	return qfalse;
}

int CL_Split_NumCvars( void ) {
	return NUM_SPLITCVARS;
}

cvar_t *CL_Split_Cvar( int i ) {
	return Cvar_Get( splitCvars[i].name, splitCvars[i].def, CVAR_ARCHIVE );
}

/*
===============
CL_Split_Load

A player's settings for a match, without loading them over player 1's. The
strings are the caller's to free.
===============
*/
void CL_Split_Load( int player, char **values, char **binds ) {
	char	shared[MAX_QPATH], game[MAX_QPATH];
	int		i;

	// a new player starts on the defaults, with a name of their own
	for ( i = 0; i < NUM_SPLITCVARS; i++ ) {
		values[i] = CopyString( CL_Split_Cvar( i )->resetString );
	}
	i = CL_Split_Index( "name" );
	Z_Free( values[i] );
	values[i] = CopyString( va( "Player %i", player ) );
	Com_Memset( binds, 0, MAX_KEYS * sizeof( *binds ) );

	CL_Split_Files( player, shared, game, sizeof( shared ) );
	CL_Split_ReadInto( shared, values, binds );
	if ( !CL_Split_ReadInto( game, values, binds ) ) {
		Key_PadDefaults( binds );
	}
}

// The pointer can be turned on and off from a controller whoever's settings are
// loaded, so its line in a player's file is read and rewritten on its own.
// value: what to change it to, or NULL to leave it
static qboolean CL_Split_SavedPointer( int player, const char *value ) {
	static const char	key[] = "seta in_pointer ";
	char			shared[MAX_QPATH], game[MAX_QPATH];
	char			*text = NULL, *line, *next;
	fileHandle_t	f;
	long			len;
	qboolean		on = qfalse;

	CL_Split_Files( player, shared, game, sizeof( shared ) );

	len = FS_SV_FOpenFileRead( shared, &f );
	if ( f ) {
		if ( len > 0 && len <= 0x10000 ) {
			text = Z_Malloc( len + 1 );
			FS_Read( text, len, f );
			text[len] = '\0';
		}
		FS_FCloseFile( f );
	}

	f = 0;
	if ( value ) {
		f = FS_SV_FOpenFileWrite( shared );
		if ( !f ) {
			Com_Printf( "Couldn't write %s.\n", shared );
		}
	}

	for ( line = text; line && *line; line = next ) {
		next = strchr( line, '\n' );
		if ( next ) {
			*next++ = '\0';
		}
		if ( !Q_strncmp( line, key, strlen( key ) ) ) {
			const char *number = line + strlen( key );

			on = atoi( *number == '"' ? number + 1 : number ) != 0;
		} else if ( f ) {
			FS_Printf( f, "%s\n", line );
		}
	}

	if ( f ) {
		FS_Printf( f, "%s\"%s\"\n", key, value );
		FS_FCloseFile( f );
		on = atoi( value ) != 0;
	}
	if ( text ) {
		Z_Free( text );
	}
	return on;
}

void CL_Split_TogglePointer( int player ) {
	const char	*value = CL_Split_Pointer( player ) ? "0" : "1";

	if ( player == ( editing ? editing : 1 ) ) {
		Cvar_Set( "in_pointer", value );
	} else if ( player == 1 ) {
		Q_strncpyz( p1.values[CL_Split_Index( "in_pointer" )], value, SPLIT_VALUE );
	} else {
		CL_Split_SavedPointer( player, value );
		CL_Local_KeepCvar( player, "in_pointer", value );
	}
	pointerOn[player] = atoi( value ) != 0;
}

/*
===============
CL_Split_Save

Writes a player's two files. values is in the order of CL_Split_Cvar, and binds
is by key number.
===============
*/
void CL_Split_Save( int player, char **values, char **binds ) {
	char			shared[MAX_QPATH], game[MAX_QPATH];
	fileHandle_t	f;
	int				i, pass;

	CL_Split_Files( player, shared, game, sizeof( shared ) );
	pointerOn[player] = atoi( values[CL_Split_Index( "in_pointer" )] ) != 0;

	for ( pass = 0; pass < 2; pass++ ) {
		f = FS_SV_FOpenFileWrite( pass ? game : shared );
		if ( !f ) {
			Com_Printf( "Couldn't write %s.\n", pass ? game : shared );
			continue;
		}
		FS_Printf( f, "// split-screen player %i\n", player );
		for ( i = 0; i < NUM_SPLITCVARS; i++ ) {
			if ( Cvar_IsShared( splitCvars[i].name ) == ( pass == 0 ) ) {
				FS_Printf( f, "seta %s \"%s\"\n", splitCvars[i].name, values[i] );
			}
		}
		for ( i = 0; pass && i < MAX_KEYS; i++ ) {
			if ( Key_IsPadKey( i ) && binds[i] && binds[i][0] ) {
				FS_Printf( f, "bind %s \"%s\"\n", Key_KeynumToString( i ), binds[i] );
			}
		}
		FS_FCloseFile( f );
	}
}

// writes what is loaded now as a player's settings
static void CL_Split_Write( int player ) {
	splitSettings_t	*now = Z_Malloc( sizeof( *now ) );
	char			*values[NUM_SPLITCVARS];
	char			*binds[MAX_KEYS];
	int				i;

	CL_Split_GetCvars( now );
	for ( i = 0; i < NUM_SPLITCVARS; i++ ) {
		values[i] = now->values[i];
	}
	for ( i = 0; i < MAX_KEYS; i++ ) {
		binds[i] = (char *)Key_GetBinding( i );
	}
	CL_Split_Save( player, values, binds );
	Z_Free( now );
}

/*
===============
CL_Split_End

Saves the loaded player's settings and puts player 1's back.
===============
*/
void CL_Split_End( void ) {
	const int	player = editing;
	int			i;

	if ( !player ) {
		return;
	}

	CL_Split_Write( player );

	for ( i = 0; i < NUM_SPLITCVARS; i++ ) {
		Cvar_Set( splitCvars[i].name, p1.values[i] );
	}
	for ( i = 0; i < MAX_KEYS; i++ ) {
		Key_SetBinding( i, p1.binds[i] ? p1.binds[i] : "" );
	}

	editing = 0;
	Cvar_Set( "nx_split_editing", "0" );

	// if they are in a match, their new settings count at once
	CL_Local_ReloadSettings( player );
}

// defaults: ignore what the player has saved
static void CL_Split_Begin( int player, qboolean defaults ) {
	char	shared[MAX_QPATH], game[MAX_QPATH];
	int		i;

	CL_Split_End();

	for ( i = 0; i < NUM_SPLITCVARS; i++ ) {
		Cvar_Get( splitCvars[i].name, splitCvars[i].def, CVAR_ARCHIVE );
	}
	CL_Split_GetCvars( &p1 );
	CL_Split_KeepBinds( &p1 );

	// from here until the end, nothing is saved or sent to a server
	editing = player;
	Cvar_Set( "nx_split_editing", va( "%i", player ) );

	// a new player starts on the defaults, with a name of their own
	for ( i = 0; i < NUM_SPLITCVARS; i++ ) {
		Cvar_Reset( splitCvars[i].name );
	}
	Cvar_Set( "name", va( "Player %i", player ) );

	// only their controller's binds are shown: no keyboard or mouse
	for ( i = 0; i < MAX_KEYS; i++ ) {
		Key_SetBinding( i, "" );
	}

	CL_Split_Files( player, shared, game, sizeof( shared ) );
	if ( !defaults ) {
		CL_Split_Read( shared );
	}
	if ( defaults || !CL_Split_Read( game ) ) {
		Key_ResetPadBinds();
	}
}

static void CL_Split_f( void ) {
	const int		player = atoi( Cmd_Argv( 1 ) );
	const qboolean	defaults = !Q_stricmp( Cmd_Argv( 2 ), "defaults" );

	if ( Cmd_Argc() < 2 || player < 0 || player > SPLIT_PLAYERS ) {
		Com_Printf( "usage: splitprofile <2-%i> [defaults], or 0 when done\n", SPLIT_PLAYERS );
		return;
	}
	// player 1's are the ones that are always loaded
	if ( player < 2 ) {
		CL_Split_End();
		return;
	}
	CL_Split_Begin( player, defaults );
	if ( defaults ) {
		CL_Split_End();		// saves them
	}
}

// which controller is whose, for the menus: "" if a player has none
static void CL_Split_ListPlayers( void ) {
	const int	keyboard = Cvar_VariableIntegerValue( "in_splitKeyboard" ) ? 1 : 0;
	int			player;

	for ( player = 1; player <= SPLIT_PLAYERS; player++ ) {
		const char	*device = player <= keyboard ? "Keyboard and Mouse"
			: IN_SplitPadName( player - 1 - keyboard );
		char		name[32], shown[MAX_QPATH];

		Com_sprintf( name, sizeof( name ), "nx_split_player%i", player );
		Cvar_VariableStringBuffer( name, shown, sizeof( shown ) );
		if ( strcmp( shown, device ) ) {
			Cvar_Set( name, device );
		}
	}
}

// "nx_disconnect <player>": turns their controller off
static void CL_Split_Disconnect_f( void ) {
	const int	player = atoi( Cmd_Argv( 1 ) );
	const int	pad = player >= 1 && player <= SPLIT_PLAYERS ? CL_Split_PlayerPad( player ) : -1;
	const char	*name = pad >= 0 ? IN_SplitPadName( pad ) : "";

	// the Joy-Cons on the console's sides can't be
	if ( name[0] && strcmp( name, "Handheld" ) ) {
		IN_SplitDisconnect( pad );
	}
}

/*
===============
CL_Split_Frame
===============
*/
void CL_Split_Frame( void ) {
	// the menus were closed some other way than back to the player's page
	if ( editing && !( Key_GetCatcher() & KEYCATCH_UI ) ) {
		CL_Split_End();
	}
	if ( Key_GetCatcher() & KEYCATCH_UI ) {
		CL_Split_ListPlayers();
	}
}

/*
===============
CL_Split_Draw

Says whose settings the menus are changing.
===============
*/
void CL_Split_Draw( void ) {
	if ( editing ) {
		SCR_DrawStringExt( 8, 4, SMALLCHAR_WIDTH, va( "Player %i settings", editing ),
			g_color_table[ColorIndex( COLOR_YELLOW )], qtrue, qfalse );
	}
}

void CL_Split_Init( void ) {
	int		player;

	Cvar_Get( "in_splitKeyboard", "0", CVAR_ARCHIVE );
	Cvar_Get( "nx_split_editing", "0", CVAR_ROM );
	for ( player = 1; player <= SPLIT_PLAYERS; player++ ) {
		Cvar_Get( va( "nx_split_player%i", player ), "", CVAR_ROM );
	}
	Cmd_AddCommand( "splitprofile", CL_Split_f );
	Cmd_AddCommand( "nx_disconnect", CL_Split_Disconnect_f );
}

#endif
