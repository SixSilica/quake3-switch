/*
===========================================================================
Copyright (C) 1999-2005 Id Software, Inc.

This file is part of Quake III Arena source code.

Quake III Arena source code is free software; you can redistribute it
and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.

Quake III Arena source code is distributed in the hope that it will be
useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Quake III Arena source code; if not, write to the Free Software
Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
===========================================================================
*/
// cl_cgame.c  -- client system interaction with client game

#include "client.h"

#include "../botlib/botlib.h"

#ifdef USE_MUMBLE
#include "libmumblelink.h"
#endif

extern	botlib_export_t	*botlib_export;

extern qboolean loadCamera(const char *name);
extern void startCamera(int time);
extern qboolean getCameraInfo(int time, vec3_t *origin, vec3_t *angles);

/*
====================
CL_GetGameState
====================
*/
void CL_GetGameState( gameState_t *gs ) {
	*gs = cl.gameState;
	CL_Icons_GameState( gs );
}

/*
====================
CL_GetGlconfig
====================
*/
void CL_GetGlconfig( glconfig_t *glconfig ) {
	*glconfig = cls.glconfig;
}


/*
====================
CL_GetUserCmd
====================
*/
qboolean CL_GetUserCmd( int cmdNumber, usercmd_t *ucmd ) {
	// cmds[cmdNumber] is the last properly generated command

	// can't return anything that we haven't created yet
	if ( cmdNumber > cl.cmdNumber ) {
		Com_Error( ERR_DROP, "CL_GetUserCmd: %i >= %i", cmdNumber, cl.cmdNumber );
	}

	// the usercmd has been overwritten in the wrapping
	// buffer because it is too far out of date
	if ( cmdNumber <= cl.cmdNumber - CMD_BACKUP ) {
		return qfalse;
	}

	*ucmd = cl.cmds[ cmdNumber & CMD_MASK ];

	return qtrue;
}

int CL_GetCurrentCmdNumber( void ) {
	return cl.cmdNumber;
}


/*
====================
CL_GetParseEntityState
====================
*/
qboolean	CL_GetParseEntityState( int parseEntityNumber, entityState_t *state ) {
	// can't return anything that hasn't been parsed yet
	if ( parseEntityNumber >= cl.parseEntitiesNum ) {
		Com_Error( ERR_DROP, "CL_GetParseEntityState: %i >= %i",
			parseEntityNumber, cl.parseEntitiesNum );
	}

	// can't return anything that has been overwritten in the circular buffer
	if ( parseEntityNumber <= cl.parseEntitiesNum - MAX_PARSE_ENTITIES ) {
		return qfalse;
	}

	*state = cl.parseEntities[ parseEntityNumber & ( MAX_PARSE_ENTITIES - 1 ) ];
	return qtrue;
}

/*
====================
CL_GetCurrentSnapshotNumber
====================
*/
void	CL_GetCurrentSnapshotNumber( int *snapshotNumber, int *serverTime ) {
	*snapshotNumber = cl.snap.messageNum;
	*serverTime = cl.snap.serverTime;
}

/*
====================
CL_GetSnapshot
====================
*/
qboolean	CL_GetSnapshot( int snapshotNumber, snapshot_t *snapshot ) {
	clSnapshot_t	*clSnap;
	int				i, count;

	if ( snapshotNumber > cl.snap.messageNum ) {
		Com_Error( ERR_DROP, "CL_GetSnapshot: snapshotNumber > cl.snapshot.messageNum" );
	}

	// if the frame has fallen out of the circular buffer, we can't return it
	if ( cl.snap.messageNum - snapshotNumber >= PACKET_BACKUP ) {
		return qfalse;
	}

	// if the frame is not valid, we can't return it
	clSnap = &cl.snapshots[snapshotNumber & PACKET_MASK];
	if ( !clSnap->valid ) {
		return qfalse;
	}

	// if the entities in the frame have fallen out of their
	// circular buffer, we can't return it
	if ( cl.parseEntitiesNum - clSnap->parseEntitiesNum >= MAX_PARSE_ENTITIES ) {
		return qfalse;
	}

	// write the snapshot
	snapshot->snapFlags = clSnap->snapFlags;
	snapshot->serverCommandSequence = clSnap->serverCommandNum;
	snapshot->ping = clSnap->ping;
	snapshot->serverTime = clSnap->serverTime;
	Com_Memcpy( snapshot->areamask, clSnap->areamask, sizeof( snapshot->areamask ) );
	snapshot->ps = clSnap->ps;
	count = clSnap->numEntities;
	if ( count > MAX_ENTITIES_IN_SNAPSHOT ) {
		Com_DPrintf( "CL_GetSnapshot: truncated %i entities to %i\n", count, MAX_ENTITIES_IN_SNAPSHOT );
		count = MAX_ENTITIES_IN_SNAPSHOT;
	}
	snapshot->numEntities = count;
	for ( i = 0 ; i < count ; i++ ) {
		snapshot->entities[i] = 
			cl.parseEntities[ ( clSnap->parseEntitiesNum + i ) & (MAX_PARSE_ENTITIES-1) ];
	}

	// FIXME: configstring changes and server commands!!!

	return qtrue;
}

/*
=====================
CL_SetUserCmdValue
=====================
*/
void CL_SetUserCmdValue( int userCmdValue, float sensitivityScale ) {
	cl.cgameUserCmdValue = userCmdValue;
	cl.cgameSensitivity = sensitivityScale;
}

/*
=====================
CL_AddCgameCommand
=====================
*/
void CL_AddCgameCommand( const char *cmdName ) {
	Cmd_AddCommand( cmdName, NULL );
}


/*
=====================
CL_ConfigstringModified
=====================
*/
void CL_ConfigstringModified( void ) {
	char		*old, *s;
	int			i, index;
	char		*dup;
	gameState_t	oldGs;
	int			len;

	index = atoi( Cmd_Argv(1) );
	if ( index < 0 || index >= MAX_CONFIGSTRINGS ) {
		Com_Error( ERR_DROP, "CL_ConfigstringModified: bad index %i", index );
	}
	// get everything after "cs <num>"
	s = Cmd_ArgsFrom(2);

	old = cl.gameState.stringData + cl.gameState.stringOffsets[ index ];
	if ( !strcmp( old, s ) ) {
		return;		// unchanged
	}

#ifdef __SWITCH__	// split screen
	CL_Local_ConfigChanged();
#endif

	// build the new gameState_t
	oldGs = cl.gameState;

	Com_Memset( &cl.gameState, 0, sizeof( cl.gameState ) );

	// leave the first 0 for uninitialized strings
	cl.gameState.dataCount = 1;
		
	for ( i = 0 ; i < MAX_CONFIGSTRINGS ; i++ ) {
		if ( i == index ) {
			dup = s;
		} else {
			dup = oldGs.stringData + oldGs.stringOffsets[ i ];
		}
		if ( !dup[0] ) {
			continue;		// leave with the default empty string
		}

		len = strlen( dup );

		if ( len + 1 + cl.gameState.dataCount > MAX_GAMESTATE_CHARS ) {
			Com_Error( ERR_DROP, "MAX_GAMESTATE_CHARS exceeded" );
		}

		// append it to the gameState string buffer
		cl.gameState.stringOffsets[ i ] = cl.gameState.dataCount;
		Com_Memcpy( cl.gameState.stringData + cl.gameState.dataCount, dup, len + 1 );
		cl.gameState.dataCount += len + 1;
	}

	if ( index == CS_SYSTEMINFO ) {
		// parse serverId and other cvars
		CL_SystemInfoChanged();
	}

}


// a long configstring arriving in pieces
#ifdef __SWITCH__	// split screen
static char	bigConfigStrings[LOCAL_PLAYERS][BIG_INFO_STRING];
#define	bigConfigString	bigConfigStrings[CL_Local_Current() - 1]
#else
static char	bigConfigString[BIG_INFO_STRING];
#endif

/*
===================
CL_IsCPMA, CL_CPMAArena

Challenge ProMode Arena can have several matches on a map, each in an arena with a
game type and votes of its own. This is a value from the player's arena. The score
is kept apart from the rest: "sb" and "sr", and in a duel who has them ("c1", "c2")
===================
*/
#define CPMA_CS_ARENAS		672
#define CPMA_CS_SCORES		710
#define CPMA_MAX_ARENAS		38

qboolean CL_IsCPMA( void ) {
	return !Q_stricmp( FS_GetCurrentGameDir(), "cpma" );
}

const char *CL_CPMAArena( const char *key ) {
	const char	*player = cl.gameState.stringData + cl.gameState.stringOffsets[CS_PLAYERS + clc.clientNum];
	const int	arena = Com_Clamp( 0, CPMA_MAX_ARENAS - 1, atoi( Info_ValueForKey( player, "a" ) ) );
	const int	first = !strcmp( key, "sb" ) || !strcmp( key, "sr" ) || !strcmp( key, "c1" ) || !strcmp( key, "c2" )
		? CPMA_CS_SCORES : CPMA_CS_ARENAS;

	return Info_ValueForKey( cl.gameState.stringData + cl.gameState.stringOffsets[first + arena], key );
}

/*
===================
CL_NoteChat, CL_IsChat

Picks out what players say from everything else the game prints, for
con_chatPosition and con_killPosition. The game prints chat just after reading it from the server, so
this works with any game code. A game may leave it out (cg_teamChatsOnly), so the
text has to match too, or the next kill would be taken for it
===================
*/
#define CHAT_MATCH	64		// games cut long messages short

static char	cl_chatText[CHAT_MATCH];

static void CL_NoteChat( const char *cmd ) {
	char	text[MAX_STRING_CHARS];

	cl_chatText[0] = '\0';
	if ( !strcmp( cmd, "chat" ) || !strcmp( cmd, "tchat" ) ) {
		Q_strncpyz( text, Cmd_Argv( 1 ), sizeof( text ) );
		Q_strncpyz( cl_chatText, Q_CleanStr( text ), sizeof( cl_chatText ) );
	}
}

static qboolean CL_IsChat( const char *print ) {
	char		text[MAX_STRING_CHARS];
	const char	*name, *s;
	int			i, len;

	if ( cl_chatText[0] ) {
		Q_strncpyz( text, print, sizeof( text ) );
		if ( strstr( Q_CleanStr( text ), cl_chatText ) ) {
			cl_chatText[0] = '\0';
			return qtrue;
		}
	}

	// Team Arena's voice chat waits its turn to be heard, and is printed then:
	// "name: ^5text", with the name in () for the team or [] for one player
	if ( Q_stricmp( Cvar_VariableString( "fs_game" ), "missionpack" ) || !strstr( print, ": ^" ) ) {
		return qfalse;
	}
	for ( i = 0; i < MAX_CLIENTS; i++ ) {
		s = cl.gameState.stringData + cl.gameState.stringOffsets[CS_PLAYERS + i];
		if ( !s[0] ) {
			continue;
		}
		name = Info_ValueForKey( s, "n" );
		len = strlen( name );
		s = print + ( print[0] == '(' || print[0] == '[' );
		s += CL_Icons_Skip( s );
		if ( !len || strncmp( s, name, len ) ) {
			continue;
		}
		s += len;
		s += CL_Icons_Skip( s );
		if ( *s == ')' || *s == ']' ) {
			s++;
		}
		if ( !strncmp( s, ": ^", 3 ) ) {
			return qtrue;
		}
	}
	return qfalse;
}

/*
===================
CL_GetServerCommand

Set up argc/argv for the given command
===================
*/
qboolean CL_GetServerCommand( int serverCommandNumber ) {
	char	*s;
	char	*cmd;
	int argc;
	int index = serverCommandNumber & ( MAX_RELIABLE_COMMANDS - 1 );

	// if we have irretrievably lost a reliable command, drop the connection
	if ( serverCommandNumber <= clc.serverCommandSequence - MAX_RELIABLE_COMMANDS ) {
		// when a demo record was started after the client got a whole bunch of
		// reliable commands then the client never got those first reliable commands
		if ( clc.demoplaying )
			return qfalse;
		Com_Error( ERR_DROP, "CL_GetServerCommand: a reliable command was cycled out" );
		return qfalse;
	}

	if ( serverCommandNumber > clc.serverCommandSequence ) {
		Com_Error( ERR_DROP, "CL_GetServerCommand: requested a command not received" );
		return qfalse;
	}

	s = clc.serverCommands[ index ];
	clc.lastExecutedServerCommand = serverCommandNumber;

	Com_DPrintf( "serverCommand: %i : %s\n", serverCommandNumber, s );

	if ( clc.serverCommandsIgnore[ index ] ) {
		Cmd_TokenizeString( "" );
		return qfalse;
	}

rescan:
	Cmd_TokenizeString( s );
	cmd = Cmd_Argv(0);
	argc = Cmd_Argc();

#ifdef __SWITCH__	// split screen
	if ( CL_Local_Current() <= 1 )	// only player 1's game prints
#endif
	CL_NoteChat( cmd );

#ifdef __SWITCH__	// split screen
	if ( !strcmp( cmd, "disconnect" ) && CL_Local_Current() > 1 ) {
		CL_Local_Dropped( Cmd_Argv( 1 ) );
		return qfalse;
	}
	// for the spare quarter with three players
	if ( !strcmp( cmd, "scores" ) ) {
		CL_Local_Scores();
	} else if ( CL_IsCPMA() && ( !strcmp( cmd, "xscores" ) || !strcmp( cmd, "dmscores" ) ) ) {
		CL_Local_CPMAScores();
	}
#endif

	if ( !strcmp( cmd, "disconnect" ) ) {
		// https://zerowing.idsoftware.com/bugzilla/show_bug.cgi?id=552
		// allow server to indicate why they were disconnected
		if ( argc >= 2 )
			Com_Error( ERR_SERVERDISCONNECT, "Server disconnected - %s", Cmd_Argv( 1 ) );
		else
			Com_Error( ERR_SERVERDISCONNECT, "Server disconnected" );
	}

	if ( !strcmp( cmd, "bcs0" ) ) {
		Com_sprintf( bigConfigString, BIG_INFO_STRING, "cs %s \"%s", Cmd_Argv(1), Cmd_Argv(2) );
		return qfalse;
	}

	if ( !strcmp( cmd, "bcs1" ) ) {
		s = Cmd_Argv(2);
		if( strlen(bigConfigString) + strlen(s) >= BIG_INFO_STRING ) {
			Com_Error( ERR_DROP, "bcs exceeded BIG_INFO_STRING" );
		}
		strcat( bigConfigString, s );
		return qfalse;
	}

	if ( !strcmp( cmd, "bcs2" ) ) {
		s = Cmd_Argv(2);
		if( strlen(bigConfigString) + strlen(s) + 1 >= BIG_INFO_STRING ) {
			Com_Error( ERR_DROP, "bcs exceeded BIG_INFO_STRING" );
		}
		strcat( bigConfigString, s );
		strcat( bigConfigString, "\"" );
		s = bigConfigString;
		goto rescan;
	}

	if ( !strcmp( cmd, "cs" ) ) {
		CL_ConfigstringModified();
		// reparse the string, because CL_ConfigstringModified may have done another Cmd_TokenizeString()
		Cmd_TokenizeString( s );
		return qtrue;
	}

	if ( !strcmp( cmd, "map_restart" ) ) {
		// clear notify lines and outgoing commands before passing
		// the restart to the cgame
		Con_ClearNotify();
		// reparse the string, because Con_ClearNotify() may have done another Cmd_TokenizeString()
		Cmd_TokenizeString( s );
		Com_Memset( cl.cmds, 0, sizeof( cl.cmds ) );
		return qtrue;
	}

	// the clientLevelShot command is used during development
	// to generate 128*128 screenshots from the intermission
	// point of levels for the menu system to use
	// we pass it along to the cgame to make appropriate adjustments,
	// but we also clear the console and notify lines here
	if ( !strcmp( cmd, "clientLevelShot" ) ) {
		// don't do it if we aren't running the server locally,
		// otherwise malicious remote servers could overwrite
		// the existing thumbnails
		if ( !com_sv_running->integer ) {
			return qfalse;
		}
		// close the console
		Con_Close();
		// take a special screenshot next frame
		Cbuf_AddText( "wait ; wait ; wait ; wait ; screenshot levelshot\n" );
		return qtrue;
	}

	// we may want to put a "connect to other server" command here

	// cgame can now act on the command
	return qtrue;
}


/*
====================
CL_CM_LoadMap

Just adds default parameters that cgame doesn't need to know about
====================
*/
void CL_CM_LoadMap( const char *mapname ) {
	int		checksum;

	CM_LoadMap( mapname, qtrue, &checksum );
}

/*
===============================================================================

THE GAME'S WEAPONS

The weapon list is read from the item table inside the game module, so the
weapon wheel fits whatever weapons a mod has. The pictures the module draws are
watched too, so a tap finds a weapon's icon wherever the mod's HUD puts it

===============================================================================
*/

// gitem_t (bg_public.h) as it is laid out inside a game module
#define ITEM_SIZE		52
#define ITEM_ICON		24
#define ITEM_NAME		28
#define ITEM_TYPE		36
#define ITEM_TAG		40

// Urban Terror's table is laid out differently
#define UT_ITEM_ICON	28		// the plain white picture its weapon bar uses
#define UT_ITEM_NAME	36
#define UT_ITEM_TYPE	48
#define UT_ITEM_TAG		52
#define MAX_GAME_WEAPONS	48	// Urban Terror numbers its weapons past MAX_WEAPONS

#define MAX_ICON_DRAWS	48
#define ICON_DRAWN_MS	200		// an icon drawn this lately is still on screen

static clWeapon_t	gameWeapons[MAX_GAME_WEAPONS];
static int			numGameWeapons;

static qhandle_t	weaponShaders[MAX_WEAPONS];	// by number, as the game registers them
static struct {
	int		weapon, time;
	float	x, y, w, h;
} iconDraws[MAX_ICON_DRAWS];
static int			nextIconDraw;

// a string in the module's memory, NULL if there isn't a sensible one there
static const char *CL_ModuleString( const byte *data, int length, int offset ) {
	int		i;

	if ( offset <= 0 || offset >= length ) {
		return NULL;
	}
	for ( i = offset; i < length && i < offset + MAX_QPATH; i++ ) {
		if ( !data[i] ) {
			return (const char *)data + offset;
		}
		if ( data[i] < ' ' ) {
			break;
		}
	}
	return NULL;
}

static int CL_ModuleInt( const byte *data, int offset ) {
	int		value;

	Com_Memcpy( &value, data + offset, sizeof( value ) );
	return value;
}

static void CL_LoadUrTWeapons( const byte *data, int length ) {
	static clWeapon_t	found[MAX_GAME_WEAPONS];
	const char	*classname, *icon, *name;
	int			i, number;

	Com_Memset( found, 0, sizeof( found ) );
	for ( i = 0; data && i + UT_ITEM_TAG + 4 <= length; i += 4 ) {
		if ( CL_ModuleInt( data, i + UT_ITEM_TYPE ) != IT_WEAPON ) {
			continue;
		}
		number = CL_ModuleInt( data, i + UT_ITEM_TAG );
		if ( number <= 0 || number >= MAX_GAME_WEAPONS || found[number].number ) {
			continue;
		}
		classname = CL_ModuleString( data, length, CL_ModuleInt( data, i ) );
		if ( !classname || Q_stricmpn( classname, "ut_weapon_", 10 ) ) {
			continue;
		}
		icon = CL_ModuleString( data, length, CL_ModuleInt( data, i + UT_ITEM_ICON ) );
		name = CL_ModuleString( data, length, CL_ModuleInt( data, i + UT_ITEM_NAME ) );
		if ( !icon || !icon[0] || !name ) {
			continue;
		}
		found[number].number = number;
		COM_StripExtension( icon, found[number].icon, sizeof( found[number].icon ) );
		Q_strncpyz( found[number].name, name, sizeof( found[number].name ) );
		Q_strncpyz( found[number].classname, classname, sizeof( found[number].classname ) );
	}

	for ( i = 1; i < MAX_GAME_WEAPONS; i++ ) {
		if ( found[i].number ) {
			gameWeapons[numGameWeapons++] = found[i];
		}
	}
}

static void CL_LoadGameWeapons( void ) {
	// used when the game's own list can't be read
	static const char *const stock[][2] = {
		{ "gauntlet", "Gauntlet" },	{ "machinegun", "Machinegun" },
		{ "shotgun", "Shotgun" },	{ "grenade", "Grenade Launcher" },
		{ "rocket", "Rocket Launcher" },	{ "lightning", "Lightning Gun" },
		{ "railgun", "Railgun" },	{ "plasma", "Plasma Gun" },
		{ "bfg", "BFG10K" },
	};
	static clWeapon_t	found[MAX_WEAPONS];
	const byte	*data;
	const char	*classname, *icon, *name;
	int			length, i, number;

	Com_Memset( found, 0, sizeof( found ) );
	Com_Memset( weaponShaders, 0, sizeof( weaponShaders ) );
	Com_Memset( iconDraws, 0, sizeof( iconDraws ) );
	numGameWeapons = 0;

	data = VM_Data( cgvm, &length );
	if ( !Q_stricmp( Cvar_VariableString( "fs_game" ), "q3ut4" ) ) {
		// no stand-ins: an empty list just means an empty wheel
		CL_LoadUrTWeapons( data, length );
		return;
	}
	for ( i = 0; data && i + ITEM_SIZE <= length; i += 4 ) {
		if ( CL_ModuleInt( data, i + ITEM_TYPE ) != IT_WEAPON ) {
			continue;
		}
		number = CL_ModuleInt( data, i + ITEM_TAG );
		if ( number <= WP_NONE || number >= MAX_WEAPONS || found[number].number ) {
			continue;
		}
		classname = CL_ModuleString( data, length, CL_ModuleInt( data, i ) );
		if ( !classname || Q_stricmpn( classname, "weapon_", 7 ) ) {
			continue;
		}
		icon = CL_ModuleString( data, length, CL_ModuleInt( data, i + ITEM_ICON ) );
		name = CL_ModuleString( data, length, CL_ModuleInt( data, i + ITEM_NAME ) );
		if ( !icon || !icon[0] || !name ) {
			continue;
		}
		found[number].number = number;
		COM_StripExtension( icon, found[number].icon, sizeof( found[number].icon ) );
		Q_strncpyz( found[number].name, name, sizeof( found[number].name ) );
		Q_strncpyz( found[number].classname, classname, sizeof( found[number].classname ) );
	}

	for ( i = 1; i < MAX_WEAPONS; i++ ) {
		if ( found[i].number ) {
			gameWeapons[numGameWeapons++] = found[i];
		}
	}

	if ( numGameWeapons < 2 ) {
		for ( numGameWeapons = 0; numGameWeapons < ARRAY_LEN( stock ); numGameWeapons++ ) {
			clWeapon_t	*w = &gameWeapons[numGameWeapons];

			w->number = WP_GAUNTLET + numGameWeapons;
			Com_sprintf( w->icon, sizeof( w->icon ), "icons/iconw_%s", stock[numGameWeapons][0] );
			Com_sprintf( w->classname, sizeof( w->classname ), "weapon_%s", stock[numGameWeapons][0] );
			Q_strncpyz( w->name, stock[numGameWeapons][1], sizeof( w->name ) );
			w->onMap = qfalse;
		}
	}
}

// once the map is in: which weapons it has lying about
static void CL_FindMapWeapons( void ) {
	const char	*entities = CM_EntityString();
	int			i;

	for ( i = 0; i < numGameWeapons; i++ ) {
		gameWeapons[i].onMap = entities
			&& Q_stristr( entities, va( "\"%s\"", gameWeapons[i].classname ) ) != NULL;
	}
}

// all of the game's weapons, in number order
int CL_GameWeapons( const clWeapon_t **list ) {
	*list = gameWeapons;
	return numGameWeapons;
}

static qhandle_t	backTileShader;		// goes around the view when cg_viewsize is under 100
static qhandle_t	plainShaders[2];	// a flat color, such as a team's behind the HUD

static qhandle_t CL_NoteShader( const char *name, qhandle_t handle ) {
	char	stripped[MAX_QPATH];
	int		i;

	COM_StripExtension( name, stripped, sizeof( stripped ) );
	CL_Icons_NoteShader( stripped, handle );
	if ( !Q_stricmp( stripped, "gfx/2d/backtile" ) ) {
		backTileShader = handle;
	} else if ( !Q_stricmp( stripped, "white" ) ) {
		plainShaders[0] = handle;
	} else if ( !Q_stricmp( stripped, "gfx/2d/colorbar" ) ) {
		plainShaders[1] = handle;
	}
	for ( i = 0; i < numGameWeapons; i++ ) {
		if ( gameWeapons[i].number < MAX_WEAPONS && !Q_stricmp( stripped, gameWeapons[i].icon ) ) {
			weaponShaders[gameWeapons[i].number] = handle;
		}
	}
	return handle;
}

static void CL_NoteIconDraw( float x, float y, float w, float h, qhandle_t shader ) {
	int		i;

	if ( !shader ) {
		return;
	}
	for ( i = 1; i < MAX_WEAPONS; i++ ) {
		if ( weaponShaders[i] == shader ) {
			iconDraws[nextIconDraw].weapon = i;
			iconDraws[nextIconDraw].time = cls.realtime;
			iconDraws[nextIconDraw].x = x + w * 0.5f;
			iconDraws[nextIconDraw].y = y + h * 0.5f;
			iconDraws[nextIconDraw].w = w;
			iconDraws[nextIconDraw].h = h;
			nextIconDraw = ( nextIconDraw + 1 ) % MAX_ICON_DRAWS;
			return;
		}
	}
}

/*
=================
CL_WeaponIconAt

The weapon whose icon the game has on screen at x, y (in pixels), 0 for none.
qfalse if there are no weapon icons it knows on screen at all
=================
*/
qboolean CL_WeaponIconAt( float x, float y, int *weapon ) {
	const float	least = 16.0f * cls.glconfig.vidHeight / 480.0f;
	float		dx, dy, best = 3.0f;
	qboolean	any = qfalse;
	int			i;

	*weapon = WP_NONE;
#ifdef __SWITCH__	// split screen
	CL_Local_Unmap( &x, &y );
#endif
	for ( i = 0; i < MAX_ICON_DRAWS; i++ ) {
		if ( !iconDraws[i].weapon || cls.realtime - iconDraws[i].time > ICON_DRAWN_MS ) {
			continue;
		}
		any = qtrue;
		// a little more than the icon itself, up and down most of all
		dx = fabs( x - iconDraws[i].x ) / ( MAX( fabs( iconDraws[i].w ), least ) * 0.65f );
		dy = fabs( y - iconDraws[i].y ) / MAX( fabs( iconDraws[i].h ), least );
		if ( dx <= 1.0f && dy <= 1.0f && dx * dx + dy * dy < best ) {
			best = dx * dx + dy * dy;
			*weapon = iconDraws[i].weapon;
		}
	}
	return any;
}

/*
====================
CL_ShutdonwCGame

====================
*/
void CL_ShutdownCGame( void ) {
#ifdef __SWITCH__	// split screen
	CL_Local_ShutdownCGames();
#endif
	Key_SetCatcher( Key_GetCatcher( ) & ~KEYCATCH_CGAME );
	cls.cgameStarted = qfalse;
	if ( !cgvm ) {
		return;
	}
	VM_Call( cgvm, CG_SHUTDOWN );
	VM_Free( cgvm );
	cgvm = NULL;
}

static int	FloatAsInt( float f ) {
	floatint_t fi;
	fi.f = f;
	return fi.i;
}

/*
====================
Wii-style aiming: the game draws the view along the aim (cl_input.c). Turn the
camera back to where the player is looking, move the crosshair to where the
aim is and point the gun at it.
====================
*/
#define	MAX_POINTER_HELD	32

static refEntity_t	pointerHeld[MAX_POINTER_HELD];	// the view weapon, until the camera is known
static int			numPointerHeld;
static int			drawCrosshairHandle = -1;

static qboolean CL_PointerTurned( void ) {
	return cl_pointerAim[PITCH] != 0.0f || cl_pointerAim[YAW] != 0.0f;
}

// "in" looks along the aim. "keep" is how much of that turn to leave in: 0 is the view
static void CL_PointerAxis( vec3_t in[3], float keep, vec3_t out[3] ) {
	vec3_t	angles, level[3];

	vectoangles( in[0], angles );
	angles[PITCH] = AngleNormalize180( angles[PITCH] );
	angles[ROLL] = 0.0f;
	AnglesToAxis( angles, level );
	angles[ROLL] = RAD2DEG( atan2( DotProduct( in[1], level[2] ), DotProduct( in[1], level[1] ) ) );

	angles[PITCH] -= ( 1.0f - keep ) * cl_pointerAim[PITCH];
	angles[YAW] -= ( 1.0f - keep ) * cl_pointerAim[YAW];
	AnglesToAxis( angles, out );
}

// what was at "in" relative to the axis "from", placed the same relative to "to"
static void CL_PointerRemap( const vec3_t in, vec3_t from[3], vec3_t to[3], vec3_t out ) {
	float	a = DotProduct( in, from[0] );
	float	b = DotProduct( in, from[1] );
	float	c = DotProduct( in, from[2] );
	int		i;

	for ( i = 0; i < 3; i++ ) {
		out[i] = a * to[0][i] + b * to[1][i] + c * to[2][i];
	}
}

static void CL_PointerAddEntity( const refEntity_t *ent ) {
	int		i;

	if ( CL_PointerTurned() && numPointerHeld < MAX_POINTER_HELD ) {
		if ( ent->renderfx & RF_FIRST_PERSON ) {
			pointerHeld[numPointerHeld++] = *ent;
			return;
		}
		// the lightning gun's beam starts at the muzzle but isn't marked
		if ( ent->reType == RT_LIGHTNING ) {
			for ( i = 0; i < numPointerHeld; i++ ) {
				if ( DistanceSquared( ent->origin, pointerHeld[i].origin ) < 1.0f ) {
					pointerHeld[numPointerHeld++] = *ent;
					return;
				}
			}
		}
	}

	re.AddRefEntityToScene( ent );
}

// the menus' cursor, at the same size and in the player's colour, where the shots go
static void CL_PointerCursor( const refdef_t *fd ) {
	float	size, x, y;

	if ( !cl_pointerActive || ( Key_GetCatcher( ) & KEYCATCH_UI )
		|| !Cvar_VariableIntegerValue( "cg_draw2D" ) ) {
		return;
	}

	size = 32.0f * cls.glconfig.vidHeight / 480.0f;
#ifdef __SWITCH__	// split screen
	size *= CL_Local_ViewScale();
#endif
	x = fd->x + fd->width * 0.5f * ( 1.0f + cl_pointerCrossX ) - size * 0.5f;
	y = fd->y + fd->height * 0.5f * ( 1.0f + cl_pointerCrossY ) - size * 0.5f;

	re.SetColor( NULL );
#ifdef __SWITCH__	// split screen
	CL_Local_ScreenPic( x, y, size, size, CL_Cursor_AimShader( CL_Local_Current() ) );
#else
	re.DrawStretchPic( x, y, size, size, 0, 0, 1, 1, CL_Cursor_AimShader( 1 ) );
#endif
}

// Zooming narrows the view around its middle. Turn the view as it does, so what
// is under the crosshair stays there and the zoom closes in on it
static void CL_PointerZoom( const refdef_t *fd ) {
	vec3_t	angles, offset;
	float	pitch, view;
	int		i;

	// the underwater wobble changes the fov too, but only very slightly
	if ( !cl_pointerActive || CL_IsPaused() || cl_pointerFovX <= 0.0f
		|| fabs( fd->fov_x - cl_pointerFovX ) < 0.5f ) {
		return;
	}

	vectoangles( fd->viewaxis[0], angles );	// where the aim is
	pitch = AngleNormalize180( angles[PITCH] );

	view = pitch - cl_pointerAim[PITCH];
	for ( i = 0; i < 30; i++ ) {
		CL_PointerOffset( view, cl_pointerCrossX, cl_pointerCrossY, fd->fov_x, fd->fov_y, offset );
		view = pitch - offset[PITCH];
	}

	cl.viewangles[PITCH] += cl_pointerAim[PITCH] - offset[PITCH];
	cl.viewangles[YAW] += AngleSubtract( cl_pointerAim[YAW], offset[YAW] );
	VectorCopy( offset, cl_pointerAim );
}

static void CL_PointerRenderScene( const refdef_t *fd ) {
	static cvar_t	*gunFollow;
	refdef_t	view;
	vec3_t		aimAxis[3], gunAxis[3], posAxis[3];
	vec3_t		pivot, moved, offset, turned;
	float		follow;
	int			i, j;

	// HUD models are drawn with their own little scenes
	if ( fd->rdflags & RDF_NOWORLDMODEL ) {
		re.RenderScene( fd );
		return;
	}

	CL_PointerZoom( fd );
	cl_pointerFovX = fd->fov_x;
	cl_pointerFovY = fd->fov_y;

	view = *fd;
	if ( CL_PointerTurned() ) {
		for ( i = 0; i < 3; i++ ) {
			VectorCopy( fd->viewaxis[i], aimAxis[i] );
		}
		CL_PointerAxis( aimAxis, 0.0f, view.viewaxis );

		// the gun turns to the aim around the grip, and leans part of the way over
		if ( !gunFollow ) {
			// only once: each Cvar_Get of an archived cvar makes the config save again
			gunFollow = Cvar_Get( "in_gyromouse_gunfollow", "1", CVAR_ARCHIVE );
		}
		follow = Com_Clamp( 0.0f, 1.0f, gunFollow->value );
		CL_PointerAxis( aimAxis, follow, gunAxis );
		CL_PointerAxis( aimAxis, follow * 0.35f, posAxis );

		for ( i = 0; i < 3; i++ ) {
			// roughly the grip: forward, right and down from the eyes
			pivot[i] = 12.0f * aimAxis[0][i] - 6.0f * aimAxis[1][i] - 8.0f * aimAxis[2][i];
		}
		CL_PointerRemap( pivot, aimAxis, posAxis, moved );

		for ( i = 0; i < numPointerHeld; i++ ) {
			refEntity_t	ent = pointerHeld[i];

			VectorSubtract( ent.origin, fd->vieworg, offset );
			if ( ent.reType == RT_SPRITE ) {
				// screen effects stay in front of the camera
				CL_PointerRemap( offset, aimAxis, view.viewaxis, turned );
				VectorAdd( fd->vieworg, turned, ent.origin );
			} else {
				VectorSubtract( offset, pivot, offset );
				CL_PointerRemap( offset, aimAxis, gunAxis, turned );
				VectorAdd( fd->vieworg, moved, ent.origin );
				VectorAdd( ent.origin, turned, ent.origin );
			}

			if ( ent.reType != RT_LIGHTNING ) {	// its other end stays on the target
				for ( j = 0; j < 3; j++ ) {
					CL_PointerRemap( pointerHeld[i].axis[j], aimAxis, gunAxis, ent.axis[j] );
				}
				VectorCopy( ent.origin, ent.oldorigin );
			}
			re.AddRefEntityToScene( &ent );
		}
	}
	numPointerHeld = 0;

	re.RenderScene( &view );
	CL_PointerCursor( &view );
}

static void CL_PointerRespatialize( int entityNum, const vec3_t origin, vec3_t axis[3], int inwater ) {
	vec3_t	view[3];

	if ( CL_PointerTurned() ) {
		CL_PointerAxis( axis, 0.0f, view );
		S_Respatialize( entityNum, origin, view, inwater );
		return;
	}
	S_Respatialize( entityNum, origin, axis, inwater );
}

/*
====================
Widescreen: the game was made for 4:3 and stretches its HUD to any other shape.
It is told that the screen is 4:3 instead, and what it draws is moved to the
middle of the real one (cl_widescreenHud). That needs nothing from the game's
own code, which servers with sv_pure 1 insist on, and suits mods that already
correct their HUD. The world still fills the screen, and can keep its 4:3 height
and show more to the sides (cl_widescreenFov)
====================
*/
#define	MAX_WIDE_GAMES	5		// each local player runs a copy of the game

static struct {
	float	width;			// of the screen it was told about, in pixels
	float	zoomScale;		// how much less it sees up and down than it thinks
	float	fov;			// what it last drew
} wideGames[MAX_WIDE_GAMES];

static int CL_WideGame( void ) {
#ifdef __SWITCH__	// split screen
	return Com_Clamp( 0, MAX_WIDE_GAMES - 1, CL_Local_Current() );
#else
	return 0;
#endif
}

// the width of a 4:3 screen of this height, or the real one if it is no wider
static float CL_NarrowWidth( void ) {
	return MIN( cls.glconfig.vidWidth, cls.glconfig.vidHeight * 4 / 3 );
}

static float CL_GameWidth( void ) {
	const float width = wideGames[CL_WideGame()].width;

	return width > 0.0f ? width : cls.glconfig.vidWidth;
}

static void CL_GetGameGlconfig( glconfig_t *config ) {
	CL_GetGlconfig( config );
	if ( cl_widescreenHud->integer && CL_NarrowWidth() < config->vidWidth ) {
		config->vidWidth = CL_NarrowWidth();
		config->windowAspect = (float)config->vidWidth / config->vidHeight;
	}
	wideGames[CL_WideGame()].width = config->vidWidth;
	wideGames[CL_WideGame()].zoomScale = 1.0f;
}

// where something the game places on its screen goes on the real one. The setting
// can change during a match, so either may be the wider
static void CL_WidePlace( float *x, float *w, qboolean fill ) {
	const float	full = cls.glconfig.vidWidth;
	const float	from = CL_GameWidth();
	const float	to = cl_widescreenHud->integer ? CL_NarrowWidth() : full;

	if ( fill ) {
		*x *= full / from;
		*w *= full / from;
		return;
	}
	*x = full * 0.5f + ( *x - from * 0.5f ) * to / from;
	*w *= to / from;
}

// from the real screen to the game's 640 across, for telling what a touch is on
float CL_HudX( float x ) {
	return 320.0f + ( x - cls.glconfig.vidWidth * 0.5f ) * 640.0f
		/ ( cl_widescreenHud->integer ? CL_NarrowWidth() : cls.glconfig.vidWidth );
}

static void CL_WidePic( float x, float y, float w, float h,
		float s1, float t1, float s2, float t2, qhandle_t shader ) {
	const float	full = cls.glconfig.vidWidth;
	const float	from = CL_GameWidth();
	float		left, right;
	qboolean	fill;
	float		cut;

	if ( !CL_Icons_Pic( from, &x, &y, &w, &h, &s1, &t1, &s2, &t2, &shader ) ) {
		return;
	}
	left = x;
	right = x + w;

	// a picture of the level or a plain bar still goes right across, but not the
	// frame of a status bar, which has to fit what is in it
	fill = shader && ( shader == backTileShader || ( w >= from * 0.95f
		&& ( h >= cls.glconfig.vidHeight * 0.5f || shader == plainShaders[0] || shader == plainShaders[1] ) ) );

	if ( !fill && w > 0.0f && cl_widescreenHud->integer && CL_NarrowWidth() < full ) {
		// what hangs over the edge of the game's screen was never seen
		if ( left < 0.0f ) {
			cut = MIN( -left, w );
			s1 += ( s2 - s1 ) * cut / w;
			x += cut;
			w -= cut;
		}
		if ( right > from && w > 0.0f ) {
			cut = MIN( right - from, w );
			s2 -= ( s2 - s1 ) * cut / w;
			w -= cut;
		}
		if ( w <= 0.0f ) {
			CL_Icons_PicDone();
			return;
		}
	}
	CL_WidePlace( &x, &w, fill );
	// the sides of a scope and the like reach the edges of the real screen
	if ( !fill && h >= cls.glconfig.vidHeight * 0.95f ) {
		if ( left <= 1.0f ) {
			w += x;
			x = 0.0f;
		}
		if ( right >= from - 1.0f ) {
			w = full - x;
		}
	}

#ifdef __SWITCH__	// split screen
	if ( CL_Local_Current() == 1 )	// only player 1 can tap them
#endif
	CL_NoteIconDraw( x, y, w, h, shader );
	re.DrawStretchPic( x, y, w, h, s1, t1, s2, t2, shader );
	CL_Icons_PicDone();
}

static float CL_ScaleFov( float fov, float scale ) {
	return RAD2DEG( 2.0f * atan( tan( DEG2RAD( fov ) * 0.5f ) * scale ) );
}

static void CL_WideRefdef( refdef_t *fd ) {
	const float	full = cls.glconfig.vidWidth, narrow = CL_NarrowWidth();
	const float	from = CL_GameWidth();
	const float	fovY = fd->fov_y;
	float		x = fd->x, w = fd->width;

	if ( !( fd->rdflags & RDF_NOWORLDMODEL ) ) {
		wideGames[CL_WideGame()].fov = fd->fov_x;
	}
	if ( narrow >= full ) {
		return;
	}
	CL_WidePlace( &x, &w, !( fd->rdflags & RDF_NOWORLDMODEL ) );
	fd->x = (int)( x + 0.5f );
	fd->width = (int)( x + w + 0.5f ) - fd->x;
	if ( fd->rdflags & RDF_NOWORLDMODEL ) {
		return;		// a head or an item on the HUD
	}

	if ( cl_widescreenFov->integer ) {
		fd->fov_x = CL_ScaleFov( fd->fov_x, full / narrow );
		fd->fov_y = CL_ScaleFov( fd->fov_y, from / narrow );
	} else {
		fd->fov_y = CL_ScaleFov( fd->fov_y, from / full );
	}
	if ( fovY > 0.0f ) {
		wideGames[CL_WideGame()].zoomScale = fd->fov_y / fovY;
	}
}

// Whether the game whose turn it is has zoomed in. Games slow aiming down then.
// Urban Terror's view is never narrower than 90 without zoom, so that tells as well
qboolean CL_GameZoomed( void ) {
	const float	fov = wideGames[CL_WideGame()].fov;

	return cl.cgameSensitivity < 0.999f
		|| ( !Q_stricmp( FS_GetCurrentGameDir(), "q3ut4" ) && fov > 1.0f && fov < 80.0f );
}

// the game slows aiming down by how little it sees from top to bottom when zoomed
static float CL_WideSensitivity( float scale ) {
	const float zoomScale = wideGames[CL_WideGame()].zoomScale;

	return scale != 1.0f && zoomScale > 0.0f ? scale * zoomScale : scale;
}

// cg_drawCrosshair is read every frame; hand the game a zero while the cursor
// stands in for its crosshair, without touching the player's setting
static void CL_PointerCrosshair( vmCvar_t *cvar ) {
	if ( !cvar || cvar->handle != drawCrosshairHandle ) {
		return;
	}
	cvar->integer = cl_pointerActive ? 0 : Cvar_VariableIntegerValue( "cg_drawCrosshair" );
}

#ifdef __SWITCH__	// split screen
// Another player's copy of the game is calling: keep it from doing things that
// are player 1's, or that would upset the one already running. qtrue: ignored
static qboolean CL_ExtraSystemCall( intptr_t *args, intptr_t *result ) {
	*result = 0;

	switch ( args[0] ) {
	case CG_PRINT:					// every message would appear once each
	case CG_UPDATESCREEN:
	case CG_R_LOADWORLDMAP:			// it is already loaded
	case CG_S_STARTBACKGROUNDTRACK:
	case CG_S_STOPBACKGROUNDTRACK:
	case CG_S_CLEARLOOPINGSOUNDS:	// player 1's game does that for all
	case CG_ADDCOMMAND:				// added once already
	case CG_REMOVECOMMAND:
	case CG_KEY_SETCATCHER:
	case CG_CIN_STOPCINEMATIC:
	case CG_CIN_RUNCINEMATIC:
	case CG_CIN_DRAWCINEMATIC:
	case CG_CIN_SETEXTENTS:
		return qtrue;
	case CG_CIN_PLAYCINEMATIC:
		*result = -1;
		return qtrue;
	case CG_CVAR_SET:				// only the settings that are their own
		return !CL_Split_IsCvar( VMA(1) );
	case CG_SENDCONSOLECOMMAND:		// run on their turn
		CL_Local_ConsoleCommand( VMA(1) );
		return qtrue;
	case CG_S_RESPATIALIZE:
		CL_Local_Listener( args[1], VMA(2), VMA(3) );
		return qtrue;
	}
	return qfalse;
}
#endif

/*
====================
CL_CgameSystemCalls

The cgame module is making a system call
====================
*/
intptr_t CL_CgameSystemCalls( intptr_t *args ) {
#ifdef __SWITCH__	// split screen
	if ( CL_Local_Current() > 1 ) {
		intptr_t result;

		if ( CL_ExtraSystemCall( args, &result ) ) {
			return result;
		}
	}
#endif

	switch( args[0] ) {
	case CG_PRINT:
		Con_SetChat( CL_IsChat( VMA(1) ) );
		{
			const char *text = CL_Icons_Print( VMA(1) );

			Com_Printf( "%s", text ? text : (const char*)VMA(1) );
		}
		Con_SetChat( qfalse );
		return 0;
	case CG_ERROR:
		Com_Error( ERR_DROP, "%s", (const char*)VMA(1) );
		return 0;
	case CG_MILLISECONDS:
		return Sys_Milliseconds();
	case CG_CVAR_REGISTER:
		Cvar_Register( VMA(1), VMA(2), VMA(3), args[4] ); 
		if ( args[1] && !Q_stricmp( VMA(2), "cg_drawCrosshair" ) ) {
			drawCrosshairHandle = ((vmCvar_t *)VMA(1))->handle;
		}
		return 0;
	case CG_CVAR_UPDATE:
		Cvar_Update( VMA(1) );
		CL_PointerCrosshair( VMA(1) );
		return 0;
	case CG_CVAR_SET:
		Cvar_SetSafe( VMA(1), VMA(2) );
		return 0;
	case CG_CVAR_VARIABLESTRINGBUFFER:
		Cvar_VariableStringBuffer( VMA(1), VMA(2), args[3] );
		return 0;
	case CG_ARGC:
		return Cmd_Argc();
	case CG_ARGV:
		Cmd_ArgvBuffer( args[1], VMA(2), args[3] );
		return 0;
	case CG_ARGS:
		Cmd_ArgsBuffer( VMA(1), args[2] );
		return 0;
	case CG_FS_FOPENFILE:
		return FS_FOpenFileByMode( VMA(1), VMA(2), args[3] );
	case CG_FS_READ:
		FS_Read( VMA(1), args[2], args[3] );
		return 0;
	case CG_FS_WRITE:
		FS_Write( VMA(1), args[2], args[3] );
		return 0;
	case CG_FS_FCLOSEFILE:
		FS_FCloseFile( args[1] );
		return 0;
	case CG_FS_SEEK:
		return FS_Seek( args[1], args[2], args[3] );
	case CG_SENDCONSOLECOMMAND:
		Cbuf_AddText( VMA(1) );
		return 0;
	case CG_ADDCOMMAND:
		CL_AddCgameCommand( VMA(1) );
		return 0;
	case CG_REMOVECOMMAND:
		Cmd_RemoveCommandSafe( VMA(1) );
		return 0;
	case CG_SENDCLIENTCOMMAND:
		CL_AddReliableCommand(VMA(1), qfalse);
		return 0;
	case CG_UPDATESCREEN:
		// this is used during lengthy level loading, so pump message loop
//		Com_EventLoop();	// FIXME: if a server restarts here, BAD THINGS HAPPEN!
// We can't call Com_EventLoop here, a restart will crash and this _does_ happen
// if there is a map change while we are downloading at pk3.
// ZOID
		SCR_UpdateScreen();
		return 0;
	case CG_CM_LOADMAP:
		CL_CM_LoadMap( VMA(1) );
		return 0;
	case CG_CM_NUMINLINEMODELS:
		return CM_NumInlineModels();
	case CG_CM_INLINEMODEL:
		return CM_InlineModel( args[1] );
	case CG_CM_TEMPBOXMODEL:
		return CM_TempBoxModel( VMA(1), VMA(2), /*int capsule*/ qfalse );
	case CG_CM_TEMPCAPSULEMODEL:
		return CM_TempBoxModel( VMA(1), VMA(2), /*int capsule*/ qtrue );
	case CG_CM_POINTCONTENTS:
		return CM_PointContents( VMA(1), args[2] );
	case CG_CM_TRANSFORMEDPOINTCONTENTS:
		return CM_TransformedPointContents( VMA(1), args[2], VMA(3), VMA(4) );
	case CG_CM_BOXTRACE:
		CM_BoxTrace( VMA(1), VMA(2), VMA(3), VMA(4), VMA(5), args[6], args[7], /*int capsule*/ qfalse );
		return 0;
	case CG_CM_CAPSULETRACE:
		CM_BoxTrace( VMA(1), VMA(2), VMA(3), VMA(4), VMA(5), args[6], args[7], /*int capsule*/ qtrue );
		return 0;
	case CG_CM_TRANSFORMEDBOXTRACE:
		CM_TransformedBoxTrace( VMA(1), VMA(2), VMA(3), VMA(4), VMA(5), args[6], args[7], VMA(8), VMA(9), /*int capsule*/ qfalse );
		return 0;
	case CG_CM_TRANSFORMEDCAPSULETRACE:
		CM_TransformedBoxTrace( VMA(1), VMA(2), VMA(3), VMA(4), VMA(5), args[6], args[7], VMA(8), VMA(9), /*int capsule*/ qtrue );
		return 0;
	case CG_CM_MARKFRAGMENTS:
		return re.MarkFragments( args[1], VMA(2), VMA(3), args[4], VMA(5), args[6], VMA(7) );
	case CG_S_STARTSOUND:
#ifdef __SWITCH__	// split screen
		if ( CL_Local_Heard( VMA(1), args[2], args[4] ) ) {
			return 0;
		}
#endif
		S_StartSound( VMA(1), args[2], args[3], args[4] );
		return 0;
	case CG_S_STARTLOCALSOUND:
#ifdef __SWITCH__	// split screen
		if ( CL_Local_Heard( NULL, -1, args[1] ) ) {
			return 0;
		}
#endif
		S_StartLocalSound( args[1], args[2] );
		return 0;
	case CG_S_CLEARLOOPINGSOUNDS:
		S_ClearLoopingSounds(args[1]);
		return 0;
	case CG_S_ADDLOOPINGSOUND:
		S_AddLoopingSound( args[1], VMA(2), VMA(3), args[4] );
		return 0;
	case CG_S_ADDREALLOOPINGSOUND:
		S_AddRealLoopingSound( args[1], VMA(2), VMA(3), args[4] );
		return 0;
	case CG_S_STOPLOOPINGSOUND:
		S_StopLoopingSound( args[1] );
		return 0;
	case CG_S_UPDATEENTITYPOSITION:
		S_UpdateEntityPosition( args[1], VMA(2) );
		return 0;
	case CG_S_RESPATIALIZE:
		CL_PointerRespatialize( args[1], VMA(2), VMA(3), args[4] );
		return 0;
	case CG_S_REGISTERSOUND:
		return S_RegisterSound( VMA(1), args[2] );
	case CG_S_STARTBACKGROUNDTRACK:
		S_StartBackgroundTrack( VMA(1), VMA(2) );
		return 0;
	case CG_R_LOADWORLDMAP:
		re.LoadWorld( VMA(1) );
		return 0; 
	case CG_R_REGISTERMODEL:
		return re.RegisterModel( VMA(1) );
	case CG_R_REGISTERSKIN:
		return re.RegisterSkin( VMA(1) );
	case CG_R_REGISTERSHADER:
		return CL_NoteShader( VMA(1), re.RegisterShader( VMA(1) ) );
	case CG_R_REGISTERSHADERNOMIP:
		return CL_NoteShader( VMA(1), re.RegisterShaderNoMip( VMA(1) ) );
	case CG_R_REGISTERFONT:
		re.RegisterFont( VMA(1), args[2], VMA(3));
		CL_Icons_Font( VMA(3) );
		return 0;
	case CG_R_CLEARSCENE:
		numPointerHeld = 0;
		re.ClearScene();
		return 0;
	case CG_R_ADDREFENTITYTOSCENE:
		CL_PointerAddEntity( VMA(1) );
		return 0;
	case CG_R_ADDPOLYTOSCENE:
		re.AddPolyToScene( args[1], args[2], VMA(3), 1 );
		return 0;
	case CG_R_ADDPOLYSTOSCENE:
		re.AddPolyToScene( args[1], args[2], VMA(3), args[4] );
		return 0;
	case CG_R_LIGHTFORPOINT:
		return re.LightForPoint( VMA(1), VMA(2), VMA(3), VMA(4) );
	case CG_R_ADDLIGHTTOSCENE:
		re.AddLightToScene( VMA(1), VMF(2), VMF(3), VMF(4), VMF(5) );
		return 0;
	case CG_R_ADDADDITIVELIGHTTOSCENE:
		re.AddAdditiveLightToScene( VMA(1), VMF(2), VMF(3), VMF(4), VMF(5) );
		return 0;
	case CG_R_RENDERSCENE:
#ifdef __SWITCH__	// split screen
		{
			// into this player's part of the screen
			refdef_t fd = *(refdef_t *)VMA(1);

			CL_Icons_Scene( CL_GameWidth(), &fd );
			CL_WideRefdef( &fd );
			CL_Local_Refdef( &fd );
			CL_PointerRenderScene( &fd );
		}
#else
		{
			refdef_t fd = *(refdef_t *)VMA(1);

			CL_Icons_Scene( CL_GameWidth(), &fd );
			CL_WideRefdef( &fd );
			CL_PointerRenderScene( &fd );
		}
#endif
		return 0;
	case CG_R_SETCOLOR:
		re.SetColor( VMA(1) );
		CL_Icons_NoteColor( VMA(1) );
		return 0;
	case CG_R_DRAWSTRETCHPIC:
		CL_WidePic( VMF(1), VMF(2), VMF(3), VMF(4), VMF(5), VMF(6), VMF(7), VMF(8), args[9] );
		return 0;
	case CG_R_MODELBOUNDS:
		re.ModelBounds( args[1], VMA(2), VMA(3) );
		return 0;
	case CG_R_LERPTAG:
		return re.LerpTag( VMA(1), args[2], args[3], args[4], VMF(5), VMA(6) );
	case CG_GETGLCONFIG:
		CL_GetGameGlconfig( VMA(1) );
		return 0;
	case CG_GETGAMESTATE:
		CL_GetGameState( VMA(1) );
		return 0;
	case CG_GETCURRENTSNAPSHOTNUMBER:
		CL_GetCurrentSnapshotNumber( VMA(1), VMA(2) );
		return 0;
	case CG_GETSNAPSHOT:
		return CL_GetSnapshot( args[1], VMA(2) );
	case CG_GETSERVERCOMMAND:
		return CL_GetServerCommand( args[1] );
	case CG_GETCURRENTCMDNUMBER:
		return CL_GetCurrentCmdNumber();
	case CG_GETUSERCMD:
		return CL_GetUserCmd( args[1], VMA(2) );
	case CG_SETUSERCMDVALUE:
		CL_SetUserCmdValue( args[1], CL_WideSensitivity( VMF(2) ) );
		return 0;
	case CG_MEMORY_REMAINING:
		return Hunk_MemoryRemaining();
  case CG_KEY_ISDOWN:
		return Key_IsDown( args[1] );
  case CG_KEY_GETCATCHER:
		return Key_GetCatcher();
  case CG_KEY_SETCATCHER:
		// Don't allow the cgame module to close the console
		Key_SetCatcher( args[1] | ( Key_GetCatcher( ) & KEYCATCH_CONSOLE ) );
    return 0;
  case CG_KEY_GETKEY:
		return Key_GetKey( VMA(1) );



	case CG_MEMSET:
		Com_Memset( VMA(1), args[2], args[3] );
		return 0;
	case CG_MEMCPY:
		Com_Memcpy( VMA(1), VMA(2), args[3] );
		return 0;
	case CG_STRNCPY:
		strncpy( VMA(1), VMA(2), args[3] );
		return args[1];
	case CG_SIN:
		return FloatAsInt( sin( VMF(1) ) );
	case CG_COS:
		return FloatAsInt( cos( VMF(1) ) );
	case CG_ATAN2:
		return FloatAsInt( atan2( VMF(1), VMF(2) ) );
	case CG_SQRT:
		return FloatAsInt( sqrt( VMF(1) ) );
	case CG_FLOOR:
		return FloatAsInt( floor( VMF(1) ) );
	case CG_CEIL:
		return FloatAsInt( ceil( VMF(1) ) );
	case CG_ACOS:
		return FloatAsInt( Q_acos( VMF(1) ) );

	case CG_PC_ADD_GLOBAL_DEFINE:
		return botlib_export->PC_AddGlobalDefine( VMA(1) );
	case CG_PC_LOAD_SOURCE:
		return botlib_export->PC_LoadSourceHandle( VMA(1) );
	case CG_PC_FREE_SOURCE:
		return botlib_export->PC_FreeSourceHandle( args[1] );
	case CG_PC_READ_TOKEN:
		return botlib_export->PC_ReadTokenHandle( args[1], VMA(2) );
	case CG_PC_SOURCE_FILE_AND_LINE:
		return botlib_export->PC_SourceFileAndLine( args[1], VMA(2), VMA(3) );

	case CG_S_STOPBACKGROUNDTRACK:
		S_StopBackgroundTrack();
		return 0;

	case CG_REAL_TIME:
		return Com_RealTime( VMA(1) );
	case CG_SNAPVECTOR:
		Q_SnapVector(VMA(1));
		return 0;

	case CG_CIN_PLAYCINEMATIC:
	  return CIN_PlayCinematic(VMA(1), args[2], args[3], args[4], args[5], args[6]);

	case CG_CIN_STOPCINEMATIC:
	  return CIN_StopCinematic(args[1]);

	case CG_CIN_RUNCINEMATIC:
	  return CIN_RunCinematic(args[1]);

	case CG_CIN_DRAWCINEMATIC:
	  CIN_DrawCinematic(args[1]);
	  return 0;

	case CG_CIN_SETEXTENTS:
	  CIN_SetExtents(args[1], args[2], args[3], args[4], args[5]);
	  return 0;

	case CG_R_REMAP_SHADER:
		re.RemapShader( VMA(1), VMA(2), VMA(3) );
		return 0;

/*
	case CG_LOADCAMERA:
		return loadCamera(VMA(1));

	case CG_STARTCAMERA:
		startCamera(args[1]);
		return 0;

	case CG_GETCAMERAINFO:
		return getCameraInfo(args[1], VMA(2), VMA(3));
*/
	case CG_GET_ENTITY_TOKEN:
		return re.GetEntityToken( VMA(1), args[2] );
	case CG_R_INPVS:
		return re.inPVS( VMA(1), VMA(2) );

	default:
	        assert(0);
		Com_Error( ERR_DROP, "Bad cgame system trap: %ld", (long int) args[0] );
	}
	return 0;
}


/*
====================
CL_InitCGame

Should only be called by CL_StartHunkUsers
====================
*/
void CL_InitCGame( void ) {
	const char			*info;
	const char			*mapname;
	int					t1, t2;
	vmInterpret_t		interpret;

	t1 = Sys_Milliseconds();

	// put away the console
	Con_Close();

	// find the current mapname
	info = cl.gameState.stringData + cl.gameState.stringOffsets[ CS_SERVERINFO ];
	mapname = Info_ValueForKey( info, "mapname" );
	Com_sprintf( cl.mapname, sizeof( cl.mapname ), "maps/%s.bsp", mapname );

	// load the dll or bytecode
	interpret = Cvar_VariableValue("vm_cgame");
	if(cl_connectedToPureServer)
	{
		// if sv_pure is set we only allow qvms to be loaded
		if(interpret != VMI_COMPILED && interpret != VMI_BYTECODE)
			interpret = VMI_COMPILED;
	}

	cgvm = VM_Create( "cgame", CL_CgameSystemCalls, interpret );
	if ( !cgvm ) {
		Com_Error( ERR_DROP, "VM_Create on cgame failed" );
	}
	clc.state = CA_LOADING;

	// before it starts registering the pictures
	CL_LoadGameWeapons();
	CL_ResetWeapons();

	// init for this gamestate
	// use the lastExecutedServerCommand instead of the serverCommandSequence
	// otherwise server commands sent just before a gamestate are dropped
	VM_Call( cgvm, CG_INIT, clc.serverMessageSequence, clc.lastExecutedServerCommand, clc.clientNum );
	CL_FindMapWeapons();

	// reset any CVAR_CHEAT cvars registered by cgame
	if ( !clc.demoplaying && !cl_connectedToCheatServer )
		Cvar_SetCheatState();

	// we will send a usercmd this frame, which
	// will cause the server to send us the first snapshot
	clc.state = CA_PRIMED;

	t2 = Sys_Milliseconds();

	Com_Printf( "CL_InitCGame: %5.2f seconds\n", (t2-t1)/1000.0 );

	// have the renderer touch all its images, so they are present
	// on the card even if the driver does deferred loading
	re.EndRegistration();

	// make sure everything is paged in
	if (!Sys_LowPhysicalMemory()) {
		Com_TouchMemory();
	}

	// clear anything that got printed
	Con_ClearNotify ();
}


/*
====================
CL_GameCommand

See if the current console command is claimed by the cgame
====================
*/
qboolean CL_GameCommand( void ) {
	if ( !cgvm ) {
		return qfalse;
	}

	CL_Icons_Command( Cmd_Argv( 0 ) );
	return VM_Call( cgvm, CG_CONSOLE_COMMAND );
}



/*
=====================
CL_CGameRendering
=====================
*/
void CL_CGameRendering( stereoFrame_t stereo ) {
	CL_Icons_BeginFrame();
	VM_Call( cgvm, CG_DRAW_ACTIVE_FRAME, cl.serverTime, stereo, clc.demoplaying );
	VM_Debug( 0 );
}


/*
=================
CL_AdjustTimeDelta

Adjust the clients view of server time.

We attempt to have cl.serverTime exactly equal the server's view
of time plus the timeNudge, but with variable latencies over
the internet it will often need to drift a bit to match conditions.

Our ideal time would be to have the adjusted time approach, but not pass,
the very latest snapshot.

Adjustments are only made when a new snapshot arrives with a rational
latency, which keeps the adjustment process framerate independent and
prevents massive overadjustment during times of significant packet loss
or bursted delayed packets.
=================
*/

#define	RESET_TIME	500

void CL_AdjustTimeDelta( void ) {
	int		newDelta;
	int		deltaDelta;

	cl.newSnapshots = qfalse;

	// the delta never drifts when replaying a demo
	if ( clc.demoplaying ) {
		return;
	}

	newDelta = cl.snap.serverTime - cls.realtime;
	deltaDelta = abs( newDelta - cl.serverTimeDelta );

	if ( deltaDelta > RESET_TIME ) {
		cl.serverTimeDelta = newDelta;
		cl.oldServerTime = cl.snap.serverTime;	// FIXME: is this a problem for cgame?
		cl.serverTime = cl.snap.serverTime;
		if ( cl_showTimeDelta->integer ) {
			Com_Printf( "<RESET> " );
		}
	} else if ( deltaDelta > 100 ) {
		// fast adjust, cut the difference in half
		if ( cl_showTimeDelta->integer ) {
			Com_Printf( "<FAST> " );
		}
		cl.serverTimeDelta = ( cl.serverTimeDelta + newDelta ) >> 1;
	} else {
		// slow drift adjust, only move 1 or 2 msec

		// if any of the frames between this and the previous snapshot
		// had to be extrapolated, nudge our sense of time back a little
		// the granularity of +1 / -2 is too high for timescale modified frametimes
		if ( com_timescale->value == 0 || com_timescale->value == 1 ) {
			if ( cl.extrapolatedSnapshot ) {
				cl.extrapolatedSnapshot = qfalse;
				cl.serverTimeDelta -= 2;
			} else {
				// otherwise, move our sense of time forward to minimize total latency
				cl.serverTimeDelta++;
			}
		}
	}

	if ( cl_showTimeDelta->integer ) {
		Com_Printf( "%i ", cl.serverTimeDelta );
	}
}


/*
==================
CL_FirstSnapshot
==================
*/
void CL_FirstSnapshot( void ) {
	// ignore snapshots that don't have entities
	if ( cl.snap.snapFlags & SNAPFLAG_NOT_ACTIVE ) {
		return;
	}
	clc.state = CA_ACTIVE;

	// set the timedelta so we are exactly on this first frame
	cl.serverTimeDelta = cl.snap.serverTime - cls.realtime;
	cl.oldServerTime = cl.snap.serverTime;

	clc.timeDemoBaseTime = cl.snap.serverTime;

#ifdef __SWITCH__	// split screen
	if ( CL_Local_Current() > 1 ) {
		return;
	}
#endif

	// if this is the first frame of active play,
	// execute the contents of activeAction now
	// this is to allow scripting a timedemo to start right
	// after loading
	if ( cl_activeAction->string[0] ) {
		Cbuf_AddText( cl_activeAction->string );
		Cvar_Set( "activeAction", "" );
	}

#ifdef USE_MUMBLE
	if ((cl_useMumble->integer) && !mumble_islinked()) {
		int ret = mumble_link(CLIENT_WINDOW_TITLE);
		Com_Printf("Mumble: Linking to Mumble application %s\n", ret==0?"ok":"failed");
	}
#endif

#ifdef USE_VOIP
	if (!clc.voipCodecInitialized) {
		int i;
		int error;

		clc.opusEncoder = opus_encoder_create(48000, 1, OPUS_APPLICATION_VOIP, &error);

		if ( error ) {
			Com_DPrintf("VoIP: Error opus_encoder_create %d\n", error);
			return;
		}

		for (i = 0; i < MAX_CLIENTS; i++) {
			clc.opusDecoder[i] = opus_decoder_create(48000, 1, &error);
			if ( error ) {
				Com_DPrintf("VoIP: Error opus_decoder_create(%d) %d\n", i, error);
				return;
			}
			clc.voipIgnore[i] = qfalse;
			clc.voipGain[i] = 1.0f;
		}
		clc.voipCodecInitialized = qtrue;
		clc.voipMuteAll = qfalse;
		Cmd_AddCommand ("voip", CL_Voip_f);
		Cvar_Set("cl_voipSendTarget", "spatial");
		Com_Memset(clc.voipTargets, ~0, sizeof(clc.voipTargets));
	}
#endif
}

/*
==================
CL_SetCGameTime
==================
*/
void CL_SetCGameTime( void ) {
	// getting a valid frame message ends the connection process
	if ( clc.state != CA_ACTIVE ) {
		if ( clc.state != CA_PRIMED ) {
			return;
		}
		if ( clc.demoplaying ) {
			// we shouldn't get the first snapshot on the same frame
			// as the gamestate, because it causes a bad time skip
			if ( !clc.firstDemoFrameSkipped ) {
				clc.firstDemoFrameSkipped = qtrue;
				return;
			}
			CL_ReadDemoMessage();
		}
		if ( cl.newSnapshots ) {
			cl.newSnapshots = qfalse;
			CL_FirstSnapshot();
		}
		if ( clc.state != CA_ACTIVE ) {
			return;
		}
	}	

	// if we have gotten to this point, cl.snap is guaranteed to be valid
	if ( !cl.snap.valid ) {
		Com_Error( ERR_DROP, "CL_SetCGameTime: !cl.snap.valid" );
	}

	// allow pause in single player
	if ( sv_paused->integer && CL_CheckPaused() && com_sv_running->integer ) {
		// paused
		return;
	}

	if ( cl.snap.serverTime < cl.oldFrameServerTime ) {
		Com_Error( ERR_DROP, "cl.snap.serverTime < cl.oldFrameServerTime" );
	}
	cl.oldFrameServerTime = cl.snap.serverTime;


	// get our current view of time

	if ( clc.demoplaying && cl_freezeDemo->integer ) {
		// cl_freezeDemo is used to lock a demo in place for single frame advances

	} else {
		// cl_timeNudge is a user adjustable cvar that allows more
		// or less latency to be added in the interest of better 
		// smoothness or better responsiveness.
		int tn;
		
		tn = cl_timeNudge->integer;
		if (tn<-30) {
			tn = -30;
		} else if (tn>30) {
			tn = 30;
		}

		cl.serverTime = cls.realtime + cl.serverTimeDelta - tn;

		// guarantee that time will never flow backwards, even if
		// serverTimeDelta made an adjustment or cl_timeNudge was changed
		if ( cl.serverTime < cl.oldServerTime ) {
			cl.serverTime = cl.oldServerTime;
		}
		cl.oldServerTime = cl.serverTime;

		// note if we are almost past the latest frame (without timeNudge),
		// so we will try and adjust back a bit when the next snapshot arrives
		if ( cls.realtime + cl.serverTimeDelta >= cl.snap.serverTime - 5 ) {
			cl.extrapolatedSnapshot = qtrue;
		}
	}

	// if we have gotten new snapshots, drift serverTimeDelta
	// don't do this every frame, or a period of packet loss would
	// make a huge adjustment
	if ( cl.newSnapshots ) {
		CL_AdjustTimeDelta();
	}

	if ( !clc.demoplaying ) {
		return;
	}

	// if we are playing a demo back, we can just keep reading
	// messages from the demo file until the cgame definitely
	// has valid snapshots to interpolate between

	// a timedemo will always use a deterministic set of time samples
	// no matter what speed machine it is run on,
	// while a normal demo may have different time samples
	// each time it is played back
	if ( cl_timedemo->integer ) {
		int now = Sys_Milliseconds( );
		int frameDuration;

		if (!clc.timeDemoStart) {
			clc.timeDemoStart = clc.timeDemoLastFrame = now;
			clc.timeDemoMinDuration = INT_MAX;
			clc.timeDemoMaxDuration = 0;
		}

		frameDuration = now - clc.timeDemoLastFrame;
		clc.timeDemoLastFrame = now;

		// Ignore the first measurement as it'll always be 0
		if( clc.timeDemoFrames > 0 )
		{
			if( frameDuration > clc.timeDemoMaxDuration )
				clc.timeDemoMaxDuration = frameDuration;

			if( frameDuration < clc.timeDemoMinDuration )
				clc.timeDemoMinDuration = frameDuration;

			// 255 ms = about 4fps
			if( frameDuration > UCHAR_MAX )
				frameDuration = UCHAR_MAX;

			clc.timeDemoDurations[ ( clc.timeDemoFrames - 1 ) %
				MAX_TIMEDEMO_DURATIONS ] = frameDuration;
		}

		clc.timeDemoFrames++;
		cl.serverTime = clc.timeDemoBaseTime + clc.timeDemoFrames * 50;
	}

	while ( cl.serverTime >= cl.snap.serverTime ) {
		// feed another messag, which should change
		// the contents of cl.snap
		CL_ReadDemoMessage();
		if ( clc.state != CA_ACTIVE ) {
			return;		// end of demo
		}
	}

}



