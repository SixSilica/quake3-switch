/*
===========================================================================
A pause menu for each of players 2 to 4 in a split-screen match.

The game's own menus can only be used by one player at a time, and those are
player 1's. The others get this one, drawn in their part of the screen. Only
the player using it stops: the match goes on.

- it is worked on their turn, with their settings loaded (CL_Local_Select)
- the settings are their Split-Screen page (cl_nxpage.c) or, for mods with their
  own menus, the rows of the screen for those
- leaving the arena takes all of them. Player 1 can leave from their own menu

This program is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free Software
Foundation; either version 2 of the License, or (at your option) any later
version.
===========================================================================
*/

#include "client.h"
#include "../qcommon/qfiles.h"

#ifdef __SWITCH__	// split screen

#define PAUSE_ITEMS		8
#define ITEM_H			32
#define SETTINGS_Y		84
#define SETTINGS_H		28
#define LABEL_X			24
#define BAR_X			318
#define BAR_W			190
#define VALUE_X			524
#define REPEAT_FIRST	450		// ms the stick or d-pad is held before it repeats
#define REPEAT_NEXT		90

// the same in every version of the game
#define PAUSE_CS_VOTE_TIME		8
#define PAUSE_CS_VOTE_STRING	9
#define PAUSE_CS_VOTE_YES		10
#define PAUSE_CS_VOTE_NO		11
#define PAUSE_CS_PLAYERS		544

#define MAX_MAPS		512
#define MAP_NAME		32
#define MAPS_FOOTER		434

// the maps that can be voted for, which are the same for everyone
static struct {
	int			serverId;		// when they were looked up
	int			count;
	char		names[MAX_MAPS][MAP_NAME];
	qboolean	loaded[MAX_MAPS];	// their picture
} maps;

typedef enum { PAGE_MAIN, PAGE_TEAM, PAGE_VOTE, PAGE_SETTINGS, PAGE_MAPS, PAGE_PLAYER } pausePage_t;

typedef enum {
	DO_NOTHING,
	DO_RESUME, DO_TEAMS, DO_VOTES, DO_SETTINGS, DO_LEAVE,
	DO_BACK,
	DO_MAPS,
	DO_COMMAND,		// something for the server, and out of the menu
	DO_FRAGS, DO_TIME, DO_KICK	// the same with a value to pick first
} pauseAction_t;

typedef struct {
	char			text[64];
	pauseAction_t	action;
	const char		*command;
	qboolean		grey;
} pauseItem_t;

static struct {
	qboolean	open;
	pausePage_t	page;
	int			row;
	int			tab;			// of the settings
	qboolean	settle;			// they are to be saved
	qboolean	togglePointer;
	qboolean	leave;			// votes to leave the arena
	int			leaveAsked;		// pressed once, when that would be enough

	int			keys[LOCAL_PAD_KEYS + 1];	// held down
	int			numKeys;
	int			dir[2], repeat[2];			// up-down and left-right

	float		cx, cy;			// their cursor
	qboolean	pointed;		// last got around with it
	qboolean	drag;

	int			frags, time, kick;
	qboolean	wide;			// their view is the whole width of the screen
} pause[LOCAL_PLAYERS + 1];

static const vec4_t pauseColors[LOCAL_PLAYERS + 1] = {
	{ 1, 1, 1, 1 }, { 1, 0, 0, 1 }, { 1, 0.88f, 0, 1 }, { 0, 0.86f, 0, 1 }, { 0.25f, 0.6f, 1, 1 }
};

// the menus' own font: where each letter is in it and how wide
static int	propMap[128][3] = {
{0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1},
{0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1},

{0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1},
{0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1},

{0, 0, 8},		// SPACE
{11, 122, 7},	// !
{154, 181, 14},	// "
{55, 122, 17},	// #
{79, 122, 18},	// $
{101, 122, 23},	// %
{153, 122, 18},	// &
{9, 93, 7},		// '
{207, 122, 8},	// (
{230, 122, 9},	// )
{177, 122, 18},	// *
{30, 152, 18},	// +
{85, 181, 7},	// ,
{34, 93, 11},	// -
{110, 181, 6},	// .
{130, 152, 14},	// /

{22, 64, 17},	// 0
{41, 64, 12},	// 1
{58, 64, 17},	// 2
{78, 64, 18},	// 3
{98, 64, 19},	// 4
{120, 64, 18},	// 5
{141, 64, 18},	// 6
{204, 64, 16},	// 7
{162, 64, 17},	// 8
{182, 64, 18},	// 9
{59, 181, 7},	// :
{35,181, 7},	// ;
{203, 152, 14},	// <
{56, 93, 14},	// =
{228, 152, 14},	// >
{177, 181, 18},	// ?

{28, 122, 22},	// @
{5, 4, 18},		// A
{27, 4, 18},	// B
{48, 4, 18},	// C
{69, 4, 17},	// D
{90, 4, 13},	// E
{106, 4, 13},	// F
{121, 4, 18},	// G
{143, 4, 17},	// H
{164, 4, 8},	// I
{175, 4, 16},	// J
{195, 4, 18},	// K
{216, 4, 12},	// L
{230, 4, 23},	// M
{6, 34, 18},	// N
{27, 34, 18},	// O

{48, 34, 18},	// P
{68, 34, 18},	// Q
{90, 34, 17},	// R
{110, 34, 18},	// S
{130, 34, 14},	// T
{146, 34, 18},	// U
{166, 34, 19},	// V
{185, 34, 29},	// W
{215, 34, 18},	// X
{234, 34, 18},	// Y
{5, 64, 14},	// Z
{60, 152, 7},	// [
{106, 151, 13},	// '\'
{83, 152, 7},	// ]
{128, 122, 17},	// ^
{4, 152, 21},	// _

{134, 181, 5},	// '
{5, 4, 18},		// A
{27, 4, 18},	// B
{48, 4, 18},	// C
{69, 4, 17},	// D
{90, 4, 13},	// E
{106, 4, 13},	// F
{121, 4, 18},	// G
{143, 4, 17},	// H
{164, 4, 8},	// I
{175, 4, 16},	// J
{195, 4, 18},	// K
{216, 4, 12},	// L
{230, 4, 23},	// M
{6, 34, 18},	// N
{27, 34, 18},	// O

{48, 34, 18},	// P
{68, 34, 18},	// Q
{90, 34, 17},	// R
{110, 34, 18},	// S
{130, 34, 14},	// T
{146, 34, 18},	// U
{166, 34, 19},	// V
{185, 34, 29},	// W
{215, 34, 18},	// X
{234, 34, 18},	// Y
{5, 64, 14},	// Z
{153, 152, 13},	// {
{11, 181, 5},	// |
{180, 152, 13},	// }
{79, 93, 17},	// ~
{0, 0, -1}		// DEL
};


static void CL_Pause_Sound( const char *name ) {
	S_StartLocalSound( S_RegisterSound( name, qfalse ), CHAN_LOCAL_SOUND );
}

/*
=============================================================================

ITEMS

=============================================================================
*/

static const char *CL_Pause_Config( int index ) {
	return cl.gameState.stringData + cl.gameState.stringOffsets[index];
}

static int CL_Pause_ServerInt( const char *key ) {
	return atoi( Info_ValueForKey( CL_Pause_Config( CS_SERVERINFO ), key ) );
}

static const char *CL_Pause_MapName( void ) {
	return Info_ValueForKey( CL_Pause_Config( CS_SERVERINFO ), "mapname" );
}

// CPMA's are for each arena
static int CL_Pause_GameType( void ) {
	return CL_IsCPMA() ? atoi( CL_CPMAArena( "t" ) ) : CL_Pause_ServerInt( "g_gametype" );
}

static qboolean CL_Pause_Voting( void ) {
	return CL_IsCPMA() ? atoi( CL_CPMAArena( "vt" ) ) != 0 : CL_Pause_Config( PAUSE_CS_VOTE_TIME )[0] != 0;
}

// the name of someone who can be voted out, or NULL
static const char *CL_Pause_PlayerName( int client ) {
	const char	*info;
	static char	name[MAX_NAME_LENGTH];

	if ( client < 0 || client >= MAX_CLIENTS || client == clc.clientNum ) {
		return NULL;
	}
	info = CL_Pause_Config( PAUSE_CS_PLAYERS + client );
	if ( !info[0] ) {
		return NULL;
	}
	Q_strncpyz( name, Info_ValueForKey( info, "n" ), sizeof( name ) );
	Q_CleanStr( name );
	return name;
}

static int CL_Pause_NextPlayer( int client, int dir ) {
	int		i;

	for ( i = 0; i < MAX_CLIENTS; i++ ) {
		client = ( client + dir + MAX_CLIENTS ) % MAX_CLIENTS;
		if ( CL_Pause_PlayerName( client ) ) {
			return client;
		}
	}
	return -1;
}

// how many have asked to leave, of how many have to
static int CL_Pause_LeaveVotes( int *needed ) {
	int		i, votes = 0;

	*needed = 0;
	for ( i = 2; i <= LOCAL_PLAYERS; i++ ) {
		if ( CL_Local_Active( i ) ) {
			++*needed;
			votes += pause[i].leave;
		}
	}
	return votes;
}

static void CL_Pause_Add( pauseItem_t *items, int *count, const char *text, pauseAction_t action,
		const char *command, qboolean grey ) {
	pauseItem_t	*item = &items[*count];

	Q_strncpyz( item->text, text, sizeof( item->text ) );
	item->action = action;
	item->command = command;
	item->grey = grey;
	++*count;
}

static int CL_Pause_Items( int player, pauseItem_t *items ) {
	const qboolean	voting = CL_Pause_Voting();
	const qboolean	cpma = CL_IsCPMA();		// has names of its own for some votes
	const int		gametype = CL_Pause_GameType();
	const char		*name;
	int				count = 0, votes, needed;

	switch ( pause[player].page ) {
	case PAGE_MAIN:
		CL_Pause_Add( items, &count, "RESUME GAME", DO_RESUME, NULL, qfalse );
		CL_Pause_Add( items, &count, "JOIN / SPECTATE", DO_TEAMS, NULL, qfalse );
		CL_Pause_Add( items, &count, voting ? "CAST VOTE" : "CALL VOTE", DO_VOTES, NULL, qfalse );
		CL_Pause_Add( items, &count, "SETTINGS", DO_SETTINGS, NULL, qfalse );
		votes = CL_Pause_LeaveVotes( &needed );
		CL_Pause_Add( items, &count, pause[player].leaveAsked ? "PRESS AGAIN TO LEAVE"
			: va( "LEAVE ARENA  %i/%i", votes, needed ), DO_LEAVE, NULL, qfalse );
		CL_Pause_Add( items, &count, "EXIT GAME", DO_NOTHING, NULL, qtrue );
		break;

	case PAGE_TEAM:
		if ( gametype >= 3 ) {
			CL_Pause_Add( items, &count, "JOIN RED", DO_COMMAND, "team red", qfalse );
			CL_Pause_Add( items, &count, "JOIN BLUE", DO_COMMAND, "team blue", qfalse );
			CL_Pause_Add( items, &count, "AUTO JOIN", DO_COMMAND, "team auto", qfalse );
		} else {
			CL_Pause_Add( items, &count, "JOIN GAME", DO_COMMAND, "team free", qfalse );
		}
		CL_Pause_Add( items, &count, "SPECTATE", DO_COMMAND, "team spectator", qfalse );
		CL_Pause_Add( items, &count, "BACK", DO_BACK, NULL, qfalse );
		break;

	case PAGE_VOTE:
		if ( voting ) {
			CL_Pause_Add( items, &count, va( "YES  %s", cpma ? CL_CPMAArena( "vf" ) : CL_Pause_Config( PAUSE_CS_VOTE_YES ) ),
				DO_COMMAND, "vote yes", qfalse );
			CL_Pause_Add( items, &count, va( "NO  %s", cpma ? CL_CPMAArena( "va" ) : CL_Pause_Config( PAUSE_CS_VOTE_NO ) ),
				DO_COMMAND, "vote no", qfalse );
		} else {
			CL_Pause_Add( items, &count, "RESTART MAP", DO_COMMAND,
				cpma ? "callvote restart" : "callvote map_restart", qfalse );
			if ( !cpma ) {
				CL_Pause_Add( items, &count, "NEXT MAP", DO_COMMAND, "callvote nextmap", qfalse );
			}
			CL_Pause_Add( items, &count, "SELECT MAP", DO_MAPS, NULL, qfalse );
			CL_Pause_Add( items, &count, va( cpma ? "SCORE LIMIT  < %i >" : "FRAG LIMIT  < %i >", pause[player].frags ), DO_FRAGS, NULL, qfalse );
			CL_Pause_Add( items, &count, va( "TIME LIMIT  < %i >", pause[player].time ), DO_TIME, NULL, qfalse );
			name = CL_Pause_PlayerName( pause[player].kick );
			CL_Pause_Add( items, &count, name ? va( "KICK  < %s >", name ) : "KICK", DO_KICK, NULL, !name );
		}
		CL_Pause_Add( items, &count, "BACK", DO_BACK, NULL, qfalse );
		break;

	default:
		break;
	}
	return count;
}

static int CL_Pause_NumRows( int player ) {
	pauseItem_t	items[PAUSE_ITEMS];

	if ( pause[player].page == PAGE_SETTINGS ) {
		return CL_NxMenu_NumRows( pause[player].tab );
	}
	if ( pause[player].page == PAGE_MAPS ) {
		return maps.count;
	}
	return CL_Pause_Items( player, items );
}

/*
=============================================================================

MAPS

=============================================================================
*/

// q3dm2 comes before q3dm10
static int QDECL CL_Pause_CompareMaps( const void *a, const void *b ) {
	const char	*s = (const char *)a, *t = (const char *)b;

	while ( *s && *t ) {
		if ( isdigit( (byte)*s ) && isdigit( (byte)*t ) ) {
			const int	m = strtol( s, (char **)&s, 10 ), n = strtol( t, (char **)&t, 10 );

			if ( m != n ) {
				return m < n ? -1 : 1;
			}
		} else if ( tolower( (byte)*s ) != tolower( (byte)*t ) ) {
			break;
		} else {
			s++;
			t++;
		}
	}
	return tolower( (byte)*s ) - tolower( (byte)*t );
}

static int CL_Pause_FindMap( const char *name ) {
	int		i;

	for ( i = 0; i < maps.count; i++ ) {
		if ( !Q_stricmp( maps.names[i], name ) ) {
			return i;
		}
	}
	return -1;
}

// the game types that a map's description says it is for
static void CL_Pause_ReadArenas( const char *filename, int *types ) {
	static const struct {
		const char	*name;
		int			gametype;
	} known[] = {
		{ "ffa", 0 }, { "tourney", 1 }, { "single", 0 }, { "team", 3 }, { "ctf", 4 },
		{ "oneflag", 5 }, { "overload", 6 }, { "harvester", 7 },
		{ "elimination", 8 }, { "ctfelimination", 9 }, { "lms", 10 }, { "dd", 11 }, { "dom", 12 },
	};
	char	key[MAX_TOKEN_CHARS], map[MAX_QPATH], type[MAX_TOKEN_CHARS];
	char	*text, *at, *token;
	int		i, index;

	FS_ReadFile( filename, (void **)&text );
	if ( !text ) {
		return;
	}
	at = text;
	while ( 1 ) {
		token = COM_ParseExt( &at, qtrue );
		if ( strcmp( token, "{" ) ) {
			break;
		}
		map[0] = type[0] = '\0';
		while ( 1 ) {
			token = COM_ParseExt( &at, qtrue );
			if ( !token[0] || !strcmp( token, "}" ) ) {
				break;
			}
			Q_strncpyz( key, token, sizeof( key ) );
			token = COM_ParseExt( &at, qfalse );
			if ( !Q_stricmp( key, "map" ) ) {
				Q_strncpyz( map, token, sizeof( map ) );
			} else if ( !Q_stricmp( key, "type" ) ) {
				Q_strncpyz( type, token, sizeof( type ) );
			}
		}
		index = CL_Pause_FindMap( map );
		if ( index < 0 ) {
			continue;
		}
		for ( token = strtok( type, " \t" ); token; token = strtok( NULL, " \t" ) ) {
			for ( i = 0; i < ARRAY_LEN( known ); i++ ) {
				if ( !Q_stricmp( token, known[i].name ) ) {
					types[index] |= 1 << known[i].gametype;
				}
			}
		}
	}
	FS_FreeFile( text );
}

// those that suit the match, and those that don't say what they are for
static void CL_Pause_ListMaps( void ) {
	const char	*game = FS_GetCurrentGameDir();
	const int	gametype = CL_Pause_ServerInt( "g_gametype" );
	static int	types[MAX_MAPS];
	char		**files;
	int			i, count, kept = 0;

	if ( maps.count && maps.serverId == cl.serverId ) {
		return;
	}
	Com_Memset( &maps, 0, sizeof( maps ) );
	Com_Memset( types, 0, sizeof( types ) );
	maps.serverId = cl.serverId;

	files = FS_ListFiles( "maps", ".bsp", &count );
	for ( i = 0; i < count && maps.count < MAX_MAPS; i++ ) {
		char	name[MAX_QPATH];

		COM_StripExtension( files[i], name, sizeof( name ) );
		// (a folder in there has things that go inside other maps)
		if ( name[0] && strlen( name ) < MAP_NAME && !strpbrk( name, "/\\ ;\"" ) ) {
			Q_strncpyz( maps.names[maps.count++], name, MAP_NAME );
		}
	}
	FS_FreeFileList( files );
	qsort( maps.names, maps.count, sizeof( maps.names[0] ), CL_Pause_CompareMaps );

	// (a mod can number its game types its own way)
	if ( Q_stricmp( game, "baseq3" ) && Q_stricmp( game, "baseoa" ) && Q_stricmp( game, "missionpack" ) ) {
		return;
	}
	CL_Pause_ReadArenas( "scripts/arenas.txt", types );
	files = FS_ListFiles( "scripts", ".arena", &count );
	for ( i = 0; i < count; i++ ) {
		CL_Pause_ReadArenas( va( "scripts/%s", files[i] ), types );
	}
	FS_FreeFileList( files );

	for ( i = 0; i < maps.count; i++ ) {
		kept += !types[i] || ( types[i] & ( 1 << gametype ) );
	}
	if ( !kept ) {
		return;
	}
	for ( i = kept = 0; i < maps.count; i++ ) {
		if ( !types[i] || ( types[i] & ( 1 << gametype ) ) ) {
			memmove( maps.names[kept++], maps.names[i], MAP_NAME );
		}
	}
	maps.count = kept;
}

// one that isn't a map for this game would end the match for everyone
static qboolean CL_Pause_MapWorks( const char *name ) {
	fileHandle_t	f;
	int				start[2] = { 0, 0 };

	if ( FS_FOpenFileRead( va( "maps/%s.bsp", name ), &f, qtrue ) >= sizeof( dheader_t ) ) {
		FS_Read( start, sizeof( start ), f );
	}
	if ( f ) {
		FS_FCloseFile( f );
	}
	if ( LittleLong( start[0] ) == BSP_IDENT && LittleLong( start[1] ) == BSP_VERSION ) {
		return qtrue;
	}
	SCR_ShowToastInfo( va( "%s can't be loaded", name ) );
	return qfalse;
}

static int CL_Pause_MapColumns( int player ) {
	return pause[player].wide ? 4 : 3;
}

static int CL_Pause_MapsPerPage( int player ) {
	return pause[player].wide ? 12 : 6;
}

static int CL_Pause_MapPages( int player ) {
	const int	perPage = CL_Pause_MapsPerPage( player );

	return MAX( 1, ( maps.count + perPage - 1 ) / perPage );
}

// where one of a page's pictures is, and how big
static void CL_Pause_MapPlace( int player, int slot, float *x, float *y, float *w, float *h ) {
	const int	columns = CL_Pause_MapColumns( player );
	const float	across = pause[player].wide ? 152 : 208;
	const float	down = pause[player].wide ? 128 : 188;

	*w = pause[player].wide ? 136 : 196;
	*h = *w * 0.75f;
	*x = 320 + ( slot % columns - columns * 0.5f ) * across + ( across - *w ) * 0.5f;
	*y = 50 + slot / columns * down;
}

// the map their cursor is on, or -1
static int CL_Pause_MapAt( int player ) {
	const int	perPage = CL_Pause_MapsPerPage( player );
	const int	first = pause[player].row / perPage * perPage;
	float		x, y, w, h;
	int			i;

	for ( i = 0; i < perPage && first + i < maps.count; i++ ) {
		CL_Pause_MapPlace( player, i, &x, &y, &w, &h );
		if ( pause[player].cx >= x && pause[player].cx < x + w
			&& pause[player].cy >= y && pause[player].cy < y + h + 20 ) {
			return first + i;
		}
	}
	return -1;
}

static void CL_Pause_MapPage( int player, int dir, int slot ) {
	const int	pages = CL_Pause_MapPages( player );
	const int	perPage = CL_Pause_MapsPerPage( player );
	const int	page = ( pause[player].row / perPage + dir + pages ) % pages;

	pause[player].row = Com_Clamp( 0, MAX( 0, maps.count - 1 ), page * perPage + slot );
}

static void CL_Pause_MapMove( int player, int right, int down ) {
	const int	columns = CL_Pause_MapColumns( player );
	const int	perPage = CL_Pause_MapsPerPage( player );
	const int	slot = pause[player].row % perPage;
	const int	first = pause[player].row - slot;
	const int	last = MIN( perPage, maps.count - first ) - 1;
	int			to = slot;

	if ( maps.count < 1 ) {
		return;
	}
	pause[player].pointed = qfalse;
	if ( right > 0 && ( slot % columns == columns - 1 || slot == last ) ) {
		CL_Pause_MapPage( player, 1, slot - slot % columns );
	} else if ( right < 0 && slot % columns == 0 ) {
		CL_Pause_MapPage( player, -1, slot + columns - 1 );
	} else {
		to += right + down * columns;
		if ( to > last ) {
			to = slot % columns;		// back to the top
		} else if ( to < 0 ) {
			for ( to = slot; to + columns <= last; to += columns )
				;
		}
		pause[player].row = first + to;
	}
	CL_Pause_Sound( "sound/misc/menu2.wav" );
}

/*
=============================================================================

USING IT

=============================================================================
*/

static void CL_Pause_Page( int player, pausePage_t page ) {
	pause[player].page = page;
	pause[player].row = 0;
	pause[player].leaveAsked = 0;
	pause[player].drag = qfalse;
	if ( page == PAGE_VOTE ) {
		pause[player].frags = CL_IsCPMA() ? atoi( CL_CPMAArena( "sl" ) ) : CL_Pause_ServerInt( "fraglimit" );
		pause[player].time = CL_IsCPMA() ? atoi( CL_CPMAArena( "tl" ) ) : CL_Pause_ServerInt( "timelimit" );
		pause[player].kick = CL_Pause_NextPlayer( -1, 1 );
	} else if ( page == PAGE_MAPS ) {
		CL_Pause_ListMaps();
		// starts on the one being played
		pause[player].row = MAX( 0, CL_Pause_FindMap( CL_Pause_MapName() ) );
	}
}

qboolean CL_Pause_IsOpen( int player ) {
	return player >= 2 && player <= LOCAL_PLAYERS && pause[player].open;
}

// on their turn, as are the rest unless it says otherwise
void CL_Pause_Open( int player, const inPad_t *in ) {
	if ( player < 2 || player > LOCAL_PLAYERS || clc.state != CA_ACTIVE ) {
		return;
	}
	pause[player].open = qtrue;
	pause[player].cx = 320;
	pause[player].cy = 240;
	pause[player].pointed = qfalse;
	pause[player].dir[0] = pause[player].dir[1] = 0;
	// what opened it is still held
	pause[player].numKeys = in->numKeys;
	Com_Memcpy( pause[player].keys, in->keys, sizeof( in->keys ) );
	CL_Pause_Page( player, PAGE_MAIN );
	Key_SwapCatcher( KEYCATCH_UI );
	CL_Pause_Sound( "sound/misc/menu3.wav" );
}

void CL_Pause_Close( int player ) {
	if ( !CL_Pause_IsOpen( player ) ) {
		return;
	}
	pause[player].open = qfalse;
	pause[player].settle = qtrue;
	CL_Page_Forget( player );
	Key_SwapCatcher( 0 );
}

// they are leaving, or everyone is. (Not only on their turn)
void CL_Pause_Reset( int player ) {
	if ( player >= 2 && player <= LOCAL_PLAYERS ) {
		CL_Page_Forget( player );
		Com_Memset( &pause[player], 0, sizeof( pause[player] ) );
	}
}

// what has to wait for their turn to be over
void CL_Pause_AfterTurn( int player ) {
	int		votes, needed;

	if ( pause[player].togglePointer ) {
		pause[player].togglePointer = qfalse;
		CL_Split_TogglePointer( player );
	}
	if ( pause[player].settle ) {
		pause[player].settle = qfalse;
		CL_Local_KeepSettings( player );
	}
	// (somebody who hadn't asked may also have left)
	votes = CL_Pause_LeaveVotes( &needed );
	if ( votes && votes >= needed ) {
		int		i;

		for ( i = 2; i <= LOCAL_PLAYERS; i++ ) {
			pause[i].leave = qfalse;
		}
		Cbuf_AddText( "disconnect\n" );
	}
}

static void CL_Pause_Command( int player, const char *command ) {
	CL_Pause_Close( player );
	Cmd_ExecuteString( command );
}

static void CL_Pause_Leave( int player ) {
	int		votes, needed;

	if ( pause[player].leave ) {
		pause[player].leave = qfalse;
		SCR_ShowToastInfo( va( "Player %i wants to stay", player ) );
		return;
	}
	votes = CL_Pause_LeaveVotes( &needed ) + 1;
	// the last one ends the match, so not by accident
	if ( votes >= needed && !pause[player].leaveAsked ) {
		pause[player].leaveAsked = 1;
		return;
	}
	pause[player].leaveAsked = 0;
	pause[player].leave = qtrue;
	SCR_ShowToastInfo( va( "Player %i wants to leave (%i of %i)", player, votes, needed ) );
}

static void CL_Pause_Activate( int player ) {
	pauseItem_t	items[PAUSE_ITEMS];
	pauseItem_t	*item;

	if ( pause[player].page == PAGE_SETTINGS ) {
		CL_NxMenu_Activate( pause[player].tab, pause[player].row );
		CL_Pause_Sound( "sound/misc/menu1.wav" );
		return;
	}
	if ( pause[player].page == PAGE_MAPS ) {
		if ( CL_Pause_Voting() ) {
			CL_Pause_Page( player, PAGE_VOTE );		// someone else was faster
		} else if ( pause[player].row >= maps.count || !CL_Pause_MapWorks( maps.names[pause[player].row] ) ) {
			CL_Pause_Sound( "sound/misc/menu4.wav" );
		} else {
			CL_Pause_Sound( "sound/misc/menu1.wav" );
			CL_Pause_Command( player, va( "callvote map %s", maps.names[pause[player].row] ) );
		}
		return;
	}
	if ( pause[player].row >= CL_Pause_Items( player, items ) ) {
		return;
	}
	item = &items[pause[player].row];
	if ( item->grey ) {
		CL_Pause_Sound( "sound/misc/menu4.wav" );
		return;
	}
	CL_Pause_Sound( "sound/misc/menu1.wav" );

	switch ( item->action ) {
	case DO_RESUME:
		CL_Pause_Close( player );
		break;
	case DO_TEAMS:
		CL_Pause_Page( player, PAGE_TEAM );
		break;
	case DO_VOTES:
		CL_Pause_Page( player, PAGE_VOTE );
		break;
	case DO_SETTINGS:
		CL_Pause_Page( player, CL_Page_Open( player ) ? PAGE_PLAYER : PAGE_SETTINGS );
		break;
	case DO_LEAVE:
		CL_Pause_Leave( player );
		break;
	case DO_MAPS:
		CL_Pause_Page( player, PAGE_MAPS );
		break;
	case DO_BACK:
		CL_Pause_Page( player, PAGE_MAIN );
		break;
	case DO_COMMAND:
		CL_Pause_Command( player, item->command );
		break;
	case DO_FRAGS:
		CL_Pause_Command( player, va( "callvote %s %i",
			CL_IsCPMA() ? "limit" : "fraglimit", pause[player].frags ) );
		break;
	case DO_TIME:
		CL_Pause_Command( player, va( "callvote timelimit %i", pause[player].time ) );
		break;
	case DO_KICK:
		CL_Pause_Command( player, va( "callvote %s %i",
			CL_IsCPMA() ? "kick" : "clientkick", pause[player].kick ) );
		break;
	default:
		break;
	}
}

static void CL_Pause_Back( int player ) {
	if ( pause[player].page == PAGE_MAIN ) {
		CL_Pause_Close( player );
	} else if ( pause[player].page == PAGE_MAPS ) {
		CL_Pause_Page( player, PAGE_VOTE );
		if ( !CL_Pause_Voting() ) {
			pause[player].row = CL_IsCPMA() ? 1 : 2;	// on what opened it
		}
	} else {
		const pausePage_t from = pause[player].page;

		CL_Pause_Page( player, PAGE_MAIN );
		pause[player].row = from;	// the pages are in the order of what opens them
	}
	CL_Pause_Sound( "sound/misc/menu3.wav" );
}

static void CL_Pause_UpDown( int player, int dir ) {
	const int	rows = CL_Pause_NumRows( player );
	pauseItem_t	items[PAUSE_ITEMS];
	int			i;

	if ( rows < 1 ) {
		return;
	}
	if ( pause[player].page == PAGE_MAPS ) {
		CL_Pause_MapMove( player, 0, dir );
		return;
	}
	pause[player].leaveAsked = 0;
	pause[player].pointed = qfalse;
	for ( i = 0; i < rows; i++ ) {
		pause[player].row = ( pause[player].row + dir + rows ) % rows;
		if ( pause[player].page == PAGE_SETTINGS ) {
			break;
		}
		CL_Pause_Items( player, items );
		if ( !items[pause[player].row].grey ) {
			break;
		}
	}
	CL_Pause_Sound( "sound/misc/menu2.wav" );
}

static void CL_Pause_LeftRight( int player, int dir ) {
	pauseItem_t	items[PAUSE_ITEMS];

	if ( pause[player].page == PAGE_SETTINGS ) {
		CL_NxMenu_Change( pause[player].tab, pause[player].row, dir );
		return;
	}
	if ( pause[player].page == PAGE_MAPS ) {
		CL_Pause_MapMove( player, dir, 0 );
		return;
	}
	if ( pause[player].row >= CL_Pause_Items( player, items ) ) {
		return;
	}
	switch ( items[pause[player].row].action ) {
	case DO_FRAGS:
		pause[player].frags = Com_Clamp( 0, 999, pause[player].frags + dir * 5 );
		break;
	case DO_TIME:
		pause[player].time = Com_Clamp( 0, 999, pause[player].time + dir * 5 );
		break;
	case DO_KICK:
		pause[player].kick = CL_Pause_NextPlayer( pause[player].kick, dir );
		break;
	default:
		break;
	}
}

static void CL_Pause_Tab( int player, int dir ) {
	const int	tabs = CL_NxMenu_NumPages();

	pause[player].tab = ( pause[player].tab + dir + tabs ) % tabs;
	pause[player].row = 0;
	pause[player].drag = qfalse;
	CL_Pause_Sound( "sound/misc/menu2.wav" );
}

static float CL_Pause_ItemsTop( int rows ) {
	return 262 - rows * ITEM_H * 0.5f;
}

// the row the cursor is on, or -1
static int CL_Pause_RowAt( int player, float y ) {
	const int	rows = CL_Pause_NumRows( player );
	int			row;

	if ( pause[player].page == PAGE_MAPS ) {
		return CL_Pause_MapAt( player );
	}
	if ( pause[player].page == PAGE_SETTINGS ) {
		row = (int)floor( ( y - SETTINGS_Y ) / SETTINGS_H );
	} else {
		row = (int)floor( ( y - CL_Pause_ItemsTop( rows ) ) / ITEM_H );
	}
	return row >= 0 && row < rows ? row : -1;
}

static void CL_Pause_Drag( int player ) {
	CL_NxMenu_SetFraction( pause[player].tab, pause[player].row,
		Com_Clamp( 0, 1, ( pause[player].cx - BAR_X ) / BAR_W ) );
}

// their pointer moved (not on their turn)
void CL_Pause_Move( int player, int dx, int dy ) {
	pauseItem_t	items[PAUSE_ITEMS];
	int			row;

	if ( pause[player].page == PAGE_PLAYER ) {
		CL_Page_Move( player, dx, dy );
		return;
	}
	pause[player].cx = Com_Clamp( 0, 640, pause[player].cx + dx );
	pause[player].cy = Com_Clamp( 0, 480, pause[player].cy + dy );
	if ( abs( dx ) + abs( dy ) > 1 ) {
		pause[player].pointed = qtrue;
	}
	if ( !pause[player].pointed || pause[player].drag ) {
		return;
	}
	CL_Local_Select( player );
	row = CL_Pause_RowAt( player, pause[player].cy );
	if ( row >= 0 && row != pause[player].row ) {
		const qboolean	listed = pause[player].page != PAGE_SETTINGS && pause[player].page != PAGE_MAPS;

		if ( listed ) {
			CL_Pause_Items( player, items );
		}
		if ( !listed || !items[row].grey ) {
			pause[player].row = row;
			pause[player].leaveAsked = 0;
		}
	}
	CL_Local_Select( 1 );
}

static void CL_Pause_Click( int player ) {
	if ( pause[player].page == PAGE_SETTINGS && pause[player].cy < SETTINGS_Y - 8 ) {
		const int	tabs = CL_NxMenu_NumPages();
		const int	tab = (int)( pause[player].cx * tabs / 640 );

		CL_Pause_Tab( player, Com_Clamp( 0, tabs - 1, tab ) - pause[player].tab );
		return;
	}
	if ( pause[player].page == PAGE_MAPS && pause[player].cy >= MAPS_FOOTER ) {
		CL_Pause_MapPage( player, pause[player].cx < 320 ? -1 : 1, 0 );
		CL_Pause_Sound( "sound/misc/menu2.wav" );
		return;
	}
	if ( CL_Pause_RowAt( player, pause[player].cy ) != pause[player].row ) {
		return;
	}
	if ( pause[player].page == PAGE_SETTINGS && pause[player].cx >= BAR_X - 10
		&& CL_NxMenu_IsSlider( pause[player].tab, pause[player].row ) ) {
		pause[player].drag = qtrue;
		CL_Pause_Drag( player );
		return;
	}
	CL_Pause_Activate( player );
}

static qboolean CL_Pause_Held( const int *keys, int count, int key ) {
	int		i;

	for ( i = 0; i < count; i++ ) {
		if ( keys[i] == key ) {
			return qtrue;
		}
	}
	return qfalse;
}

/*
===============
CL_Pause_Input

What their controller does while it is up
===============
*/
void CL_Pause_Input( int player, const inPad_t *in ) {
	int		keys[LOCAL_PAD_KEYS + 1];
	int		numKeys = in->numKeys;
	int		dir[2], i;

	if ( !CL_Pause_IsOpen( player ) ) {
		return;
	}
	Com_Memcpy( keys, in->keys, sizeof( in->keys ) );
	if ( in->triggers[1] > 16384 ) {
		keys[numKeys++] = K_PAD0_RIGHTTRIGGER;
	}

	if ( pause[player].page == PAGE_PLAYER ) {
		const qboolean	leave = CL_Page_Input( player, in, &pause[player].togglePointer );

		Com_Memcpy( pause[player].keys, keys, sizeof( keys ) );
		pause[player].numKeys = numKeys;
		if ( leave ) {
			CL_Pause_Close( player );
		} else if ( !CL_Page_IsOpen( player ) ) {
			CL_Pause_Page( player, PAGE_MAIN );
			pause[player].row = 3;		// on what opened it
			pause[player].settle = qtrue;
		}
		return;
	}

	dir[0] = CL_Pause_Held( keys, numKeys, K_PAD0_DPAD_DOWN ) - CL_Pause_Held( keys, numKeys, K_PAD0_DPAD_UP );
	dir[1] = CL_Pause_Held( keys, numKeys, K_PAD0_DPAD_RIGHT ) - CL_Pause_Held( keys, numKeys, K_PAD0_DPAD_LEFT );
	if ( !dir[0] && !dir[1] ) {
		const int	x = in->move[0], y = in->move[1];

		if ( abs( y ) > 16384 && abs( y ) >= abs( x ) ) {
			dir[0] = y > 0 ? 1 : -1;
		} else if ( abs( x ) > 16384 ) {
			dir[1] = x > 0 ? 1 : -1;
		}
	}
	for ( i = 0; i < 2; i++ ) {
		if ( dir[i] != pause[player].dir[i] ) {
			pause[player].dir[i] = dir[i];
			pause[player].repeat[i] = cls.realtime + REPEAT_FIRST;
		} else if ( !dir[i] || cls.realtime < pause[player].repeat[i] ) {
			continue;
		} else {
			pause[player].repeat[i] = cls.realtime + REPEAT_NEXT;
		}
		if ( dir[i] && i == 0 ) {
			CL_Pause_UpDown( player, dir[i] );
		} else if ( dir[i] ) {
			CL_Pause_LeftRight( player, dir[i] );
		}
	}

	if ( pause[player].drag ) {
		if ( CL_Pause_Held( keys, numKeys, K_PAD0_RIGHTTRIGGER ) || CL_Pause_Held( keys, numKeys, K_PAD0_B ) ) {
			CL_Pause_Drag( player );
		} else {
			pause[player].drag = qfalse;
		}
	}

	for ( i = 0; i < numKeys && pause[player].open; i++ ) {
		if ( CL_Pause_Held( pause[player].keys, pause[player].numKeys, keys[i] ) ) {
			continue;
		}
		// (SDL has the Switch's A and B, and X and Y, the other way around)
		switch ( keys[i] ) {
		case K_PAD0_B:				// A
			if ( pause[player].pointed ) {
				CL_Pause_Click( player );
			} else {
				CL_Pause_Activate( player );
			}
			break;
		case K_PAD0_RIGHTTRIGGER:	// ZR
			if ( CL_Split_Pointer( player ) ) {
				CL_Pause_Click( player );
			}
			break;
		case K_PAD0_A:				// B
			CL_Pause_Back( player );
			break;
		case K_PAD0_START:			// +
			CL_Pause_Close( player );
			break;
		case K_PAD0_Y:				// X
			if ( pause[player].page == PAGE_SETTINGS ) {
				CL_NxMenu_Reset( pause[player].tab, pause[player].row );
			} else {
				pause[player].cx = 320;
				pause[player].cy = 240;
			}
			break;
		case K_PAD0_LEFTSHOULDER:
			if ( pause[player].page == PAGE_SETTINGS ) {
				CL_Pause_Tab( player, -1 );
			} else if ( pause[player].page == PAGE_MAPS ) {
				CL_Pause_MapPage( player, -1, 0 );
				CL_Pause_Sound( "sound/misc/menu2.wav" );
			}
			break;
		case K_PAD0_RIGHTSHOULDER:
			if ( pause[player].page == PAGE_SETTINGS ) {
				CL_Pause_Tab( player, 1 );
			} else if ( pause[player].page == PAGE_MAPS ) {
				CL_Pause_MapPage( player, 1, 0 );
				CL_Pause_Sound( "sound/misc/menu2.wav" );
			} else {
				pause[player].togglePointer = qtrue;
			}
			break;
		default:
			break;
		}
	}
	Com_Memcpy( pause[player].keys, keys, sizeof( keys ) );
	pause[player].numKeys = numKeys;

	// a vote may have started or ended, or a setting taken others away
	i = CL_Pause_NumRows( player );
	if ( pause[player].row >= i ) {
		pause[player].row = i > 0 ? i - 1 : 0;
	}
}

/*
=============================================================================

DRAWING

In 640x480 units, in the middle of the player's part of the screen

=============================================================================
*/

static struct {
	float		x, y, scale;
	qhandle_t	font, frame;
} area;

static void CL_Pause_Fill( float x, float y, float w, float h, const float *color ) {
	re.SetColor( color );
	re.DrawStretchPic( area.x + x * area.scale, area.y + y * area.scale, w * area.scale, h * area.scale,
		0, 0, 0, 0, cls.whiteShader );
	re.SetColor( NULL );
}

static void CL_Pause_SmallText( float x, float y, float size, const char *text, const float *color ) {
	const float	h = size * area.scale;

	SCR_DrawToastString( text, area.x + x * area.scale, area.y + y * area.scale, h * 0.62f, h, color );
}

// the menus' font, or the console's in a game that doesn't have it
static void CL_Pause_Text( float y, float size, const char *text, const float *color ) {
	const char	*s;
	float		x, width = 0;

	if ( !area.font ) {
		CL_Pause_SmallText( 320 - strlen( text ) * size * 0.31f, y, size, text, color );
		return;
	}
	size /= 27.0f;
	for ( s = text; *s; s++ ) {
		const int	*letter = propMap[toupper( *s ) & 127];

		width += ( letter[2] < 0 ? 8 : letter[2] ) + 3;
	}
	if ( width * size > 390 ) {
		y += ( size - 390 / width ) * 27 * 0.5f;	// a long name: smaller, to stay in the frame
		size = 390 / width;
	}
	x = 320 - width * size * 0.5f;
	re.SetColor( color );
	for ( s = text; *s; s++ ) {
		const int	*letter = propMap[toupper( *s ) & 127];
		const int	w = letter[2] < 0 ? 8 : letter[2];

		if ( letter[2] >= 0 && *s != ' ' ) {
			re.DrawStretchPic( area.x + x * area.scale, area.y + y * area.scale,
				w * size * area.scale, 27 * size * area.scale,
				letter[0] / 256.0f, letter[1] / 256.0f,
				( letter[0] + w ) / 256.0f, ( letter[1] + 27 ) / 256.0f, area.font );
		}
		x += ( w + 3 ) * size;
	}
	re.SetColor( NULL );
}

static void CL_Pause_DrawSettings( int player, const float *color ) {
	static const vec4_t	dim = { 0.6f, 0.65f, 0.7f, 1.0f };
	static const vec4_t	white = { 1.0f, 1.0f, 1.0f, 1.0f };
	static const vec4_t	lit = { 1.0f, 1.0f, 1.0f, 0.16f };
	const int			tabs = CL_NxMenu_NumPages();
	const int			rows = CL_NxMenu_NumRows( pause[player].tab );
	int					i;

	for ( i = 0; i < tabs; i++ ) {
		const char	*name = CL_NxMenu_PageName( i );
		const float	w = 640.0f / tabs;

		if ( i == pause[player].tab ) {
			CL_Pause_Fill( i * w + 4, 44, w - 8, 28, lit );
		}
		CL_Pause_SmallText( i * w + w * 0.5f - strlen( name ) * 6.8f, 47, 22, name,
			i == pause[player].tab ? color : dim );
	}

	for ( i = 0; i < rows; i++ ) {
		const float		y = SETTINGS_Y + i * SETTINGS_H;
		const float		*rowColor = i == pause[player].row ? white : dim;
		const char		*label, *value;
		float			fraction;

		CL_NxMenu_RowInfo( pause[player].tab, i, &label, &value, &fraction );
		if ( i == pause[player].row ) {
			CL_Pause_Fill( LABEL_X - 12, y, 640 - 2 * ( LABEL_X - 12 ), SETTINGS_H - 2, lit );
		}
		CL_Pause_SmallText( LABEL_X, y + 2, 22, label, rowColor );
		if ( fraction >= 0 ) {
			CL_Pause_Fill( BAR_X, y + 11, BAR_W, 4, dim );
			CL_Pause_Fill( BAR_X + fraction * BAR_W - 4, y + 3, 8, 20, i == pause[player].row ? color : white );
			CL_Pause_SmallText( VALUE_X, y + 2, 22, value, rowColor );
		} else {
			CL_Pause_SmallText( BAR_X, y + 2, 22, value, i == pause[player].row ? color : rowColor );
		}
	}
	CL_Pause_SmallText( LABEL_X, 456, 18, "L/R: page   A: select   B: back   X: default", dim );
}

// a page of maps with their pictures
static void CL_Pause_DrawMaps( int player, const float *color ) {
	static const vec4_t	dim = { 0.6f, 0.65f, 0.7f, 1.0f };
	static const vec4_t	white = { 1.0f, 1.0f, 1.0f, 1.0f };
	static const vec4_t	empty = { 0.12f, 0.14f, 0.18f, 1.0f };
	static int			loadedIn;		// which frame
	const int			perPage = CL_Pause_MapsPerPage( player );
	const int			first = pause[player].row / perPage * perPage;
	char				name[MAP_NAME];
	const char			*text;
	float				x, y, w, h;
	int					i;

	for ( i = 0; i < perPage && first + i < maps.count; i++ ) {
		const int		map = first + i;
		const qboolean	on = map == pause[player].row;
		qhandle_t		shot = 0;

		CL_Pause_MapPlace( player, i, &x, &y, &w, &h );
		if ( on ) {
			CL_Pause_Fill( x - 4, y - 4, w + 8, h + 8, color );
		}
		// loading them all at once would hold up everyone's game
		if ( !maps.loaded[map] && loadedIn != cls.framecount ) {
			loadedIn = cls.framecount;
			maps.loaded[map] = qtrue;
		}
		if ( maps.loaded[map] ) {
			shot = re.RegisterShaderNoMip( va( "levelshots/%s", maps.names[map] ) );
			if ( !shot ) {
				shot = re.RegisterShaderNoMip( "menu/art/unknownmap" );
			}
		}
		if ( shot ) {
			re.DrawStretchPic( area.x + x * area.scale, area.y + y * area.scale, w * area.scale, h * area.scale,
				0, 0, 1, 1, shot );
		} else {
			CL_Pause_Fill( x, y, w, h, empty );
		}
		Q_strncpyz( name, maps.names[map], MIN( sizeof( name ), (int)( w / 10.0f ) + 1 ) );
		CL_Pause_SmallText( x + w * 0.5f - strlen( name ) * 16 * 0.31f, y + h + 4, 16, name, on ? white : dim );
	}

	text = va( "< L   %i / %i   R >", pause[player].row / perPage + 1, CL_Pause_MapPages( player ) );
	CL_Pause_SmallText( 320 - strlen( text ) * 20 * 0.31f, MAPS_FOOTER + 2, 20, text, white );
	text = "A: vote   B: back";
	CL_Pause_SmallText( 320 - strlen( text ) * 16 * 0.31f, MAPS_FOOTER + 26, 16, text, dim );
}

// in the part of the screen given in real pixels, on their turn
void CL_Pause_Draw( int player, float x, float y, float w, float h ) {
	static const vec4_t	shade = { 0.0f, 0.0f, 0.0f, 0.55f };
	static const vec4_t	dark = { 0.02f, 0.03f, 0.06f, 0.9f };
	static const vec4_t	white = { 1.0f, 1.0f, 1.0f, 1.0f };
	static const vec4_t	grey = { 0.5f, 0.5f, 0.5f, 0.7f };
	const float			*color = pauseColors[player];
	pauseItem_t			items[PAUSE_ITEMS];
	vec4_t				soft, pulse;
	float				top;
	int					i, rows;

	if ( !CL_Pause_IsOpen( player ) || pause[player].page == PAGE_PLAYER ) {
		return;
	}

	pause[player].wide = w > h * 2.5f;
	area.scale = h / 480.0f;
	area.x = x + ( w - 640 * area.scale ) * 0.5f;
	area.y = y;
	area.font = re.RegisterShaderNoMip( "menu/art/font1_prop" );
	area.frame = re.RegisterShaderNoMip( "menu/art/addbotframe" );

	re.SetColor( pause[player].page == PAGE_SETTINGS || pause[player].page == PAGE_MAPS ? dark : shade );
	re.DrawStretchPic( x, y, w, h, 0, 0, 0, 0, cls.whiteShader );
	re.SetColor( NULL );

	if ( pause[player].page == PAGE_SETTINGS ) {
		CL_Pause_Text( 8, 27, va( "PLAYER %i", player ), color );
		CL_Pause_DrawSettings( player, color );
	} else if ( pause[player].page == PAGE_MAPS ) {
		CL_Pause_Text( 12, 27, "SELECT MAP", color );
		CL_Pause_DrawMaps( player, color );
	} else {
		if ( area.frame ) {
			re.DrawStretchPic( area.x + 62 * area.scale, area.y + 52 * area.scale, 516 * area.scale, 392 * area.scale,
				0, 0, 1, 1, area.frame );
		}
		rows = CL_Pause_Items( player, items );
		top = CL_Pause_ItemsTop( rows );
		if ( pause[player].page == PAGE_VOTE && CL_Pause_Voting() ) {
			char	vote[64];
			char	*rest;

			// a map vote also has what comes after that map
			Q_strncpyz( vote, CL_IsCPMA() ? CL_CPMAArena( "vs" ) : CL_Pause_Config( PAUSE_CS_VOTE_STRING ), sizeof( vote ) );
			rest = strchr( vote, ';' );
			if ( rest ) {
				*rest = '\0';
			}
			CL_Pause_Text( top - 76, 22, vote, white );
		}
		CL_Pause_Text( top - 44, 30, va( "PLAYER %i", player ), color );

		for ( i = 0; i < 4; i++ ) {
			soft[i] = i < 3 ? color[i] * 0.72f : 1.0f;
			pulse[i] = i < 3 ? 0.85f + 0.15f * sin( cls.realtime * 0.0075f ) : 1.0f;
		}
		for ( i = 0; i < rows; i++ ) {
			CL_Pause_Text( top + i * ITEM_H, 25, items[i].text,
				items[i].grey ? grey : i == pause[player].row ? pulse : soft );
		}
	}

	if ( CL_Split_Pointer( player ) ) {
		const float	size = 36 * area.scale;

		re.DrawStretchPic( area.x + pause[player].cx * area.scale - size * 0.5f,
			area.y + pause[player].cy * area.scale - size * 0.5f, size, size, 0, 0, 1, 1,
			CL_Cursor_AimShader( player ) );
	}
}

#endif
