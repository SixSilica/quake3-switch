/*
===========================================================================
Split-screen: players 2 to 4 in a match.

Each extra player is a second (third, fourth) client in the same program. They
connect to this console's own server over the loopback, run their own copy of
the game's cgame module and are drawn into their own part of the screen. The
game modules don't know about it, so it works with any of them.

"cl", "clc", "cgvm" and everything else that is a player's own is swapped in
for whoever's turn it is with CL_Local_Select. Player 1 is in place the rest of
the time. Their settings come from the Split-Screen menu (cl_nxsplit.c).

Only matches this console is hosting can be joined so far.

This program is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free Software
Foundation; either version 2 of the License, or (at your option) any later
version.
===========================================================================
*/

#include "client.h"

#ifdef __SWITCH__	// split screen

#define MAX_LOCAL_CVARS		128
#define MAX_SCORE_ROWS		14
#define COMMAND_QUEUE		1024

typedef struct {
	char	*string;
	float	value;
	int		integer;
} localCvar_t;

typedef struct {
	qboolean			joined;			// connecting or in the match
	qboolean			dropped;		// to be taken out on the next frame
	qboolean			refused;		// not let back until the match or their controller goes
	int					retryTime;
	int					timeouts;

	clientActive_t		*active;
	clientConnection_t	*connection;
	vm_t				*vm;			// their copy of the game's cgame
	qboolean			vmRunning;
	qboolean			needCGame;		// a gamestate has come in
	qboolean			teamSent;
	qboolean			unsaved;		// a menu may have changed their settings

	byte				*state;			// the rest of what is their own
	localCvar_t			cvars[MAX_LOCAL_CVARS];
	char				*saved[MAX_LOCAL_CVARS];	// as last read or written
	char				*binds[MAX_KEYS];

	int					keys[LOCAL_PAD_KEYS];		// what they are holding down
	int					numKeys;
	int					ignore[LOCAL_PAD_KEYS];		// held since a menu was up
	int					numIgnore;
	int					axes[6];
	int					triggers[2];	// ZL and ZR: the second key they were pressed as, or 0

	int					userinfoTime;
	char				userinfo[MAX_INFO_STRING];	// what the server was last told
	char				commands[COMMAND_QUEUE];	// sent by their cgame, run after it
	int					catcher;			// what gets their buttons, see Key_SwapCatcher
} localPlayer_t;

static localPlayer_t	players[LOCAL_PLAYERS + 1];	// [1] only keeps player 1's while another has a turn
static int				current = 1;

static cvar_t			*localCvars[MAX_LOCAL_CVARS];
static int				numLocalCvars;
static byte				*pristine;		// the state before anyone played
static int				stateSize;

static struct {
	qboolean	drawing;
	float		x, y, w, h;				// the part of the screen
	float		ox, oy, scale;			// and where its 2D goes
	void		(*stretchPic)( float x, float y, float w, float h,
					float s1, float t1, float s2, float t2, qhandle_t hShader );
} view;

static struct {
	int		time, requested;
	int		count, red, blue, roster;
	struct { int client, score, accuracy; } rows[MAX_CLIENTS];
} scores;

static cvar_t *in_splitPanel;
static struct {
	int target, rendered;
	unsigned since;
	qboolean collecting;
} camera;

static void CL_Local_ResetPanel( void ) {
	Com_Memset( &scores, 0, sizeof( scores ) );
	Com_Memset( &camera, 0, sizeof( camera ) );
}

/*
=============================================================================

SWAPPING

=============================================================================
*/

typedef const clState_t *( *stateList_t )( int *count );

static const stateList_t stateLists[] = { CL_Input_State, IN_Gyro_State };

// copies everything that is a player's own to or from a buffer
static int CL_Local_State( byte *buffer, qboolean save ) {
	int		i, j, size = 0;

	for ( i = 0; i < ARRAY_LEN( stateLists ); i++ ) {
		int				count;
		const clState_t	*vars = stateLists[i]( &count );

		for ( j = 0; j < count; j++ ) {
			if ( buffer ) {
				if ( save ) {
					Com_Memcpy( buffer + size, vars[j].data, vars[j].size );
				} else {
					Com_Memcpy( vars[j].data, buffer + size, vars[j].size );
				}
			}
			size += vars[j].size;
		}
	}
	return size;
}

// trades player 1's settings for a player's, or back again
static void CL_Local_SwapCvars( localPlayer_t *p ) {
	int		i;

	for ( i = 0; i < numLocalCvars; i++ ) {
		cvar_t		*var = localCvars[i];
		localCvar_t	other = p->cvars[i];

		p->cvars[i].string = var->string;
		p->cvars[i].value = var->value;
		p->cvars[i].integer = var->integer;
		var->string = other.string;
		var->value = other.value;
		var->integer = other.integer;
	}
}

void CL_Local_Select( int player ) {
	localPlayer_t	*p;

	CL_Page_Leave();
	if ( player == current ) {
		return;
	}

	p = &players[current];
	p->vm = cgvm;
	p->catcher = Key_SwapCatcher( players[player].catcher );
	CL_Local_State( p->state, qtrue );
	if ( current > 1 ) {
		CL_Local_SwapCvars( p );
	}

	p = &players[player];
	cl_p = p->active;
	clc_p = p->connection;
	cgvm = p->vm;
	CL_Local_State( p->state, qfalse );
	if ( player > 1 ) {
		CL_Local_SwapCvars( p );
	}
	current = player;
}

int CL_Local_Current( void ) {
	return current;
}

// how many besides player 1
int CL_Local_Count( void ) {
	int		i, count = 0;

	for ( i = 2; i <= LOCAL_PLAYERS; i++ ) {
		count += players[i].joined;
	}
	return count;
}

qboolean CL_Local_Active( int player ) {
	return player == 1 || ( player >= 2 && player <= LOCAL_PLAYERS && players[player].joined );
}

// whether everyone has their own part of the screen at the moment
qboolean CL_Local_Shared( void ) {
	return players[1].connection && players[1].connection->state == CA_ACTIVE && CL_Local_Count();
}

/*
=============================================================================

SETTINGS

=============================================================================
*/

static void CL_Local_FindCvars( void ) {
	int		i;

	if ( numLocalCvars ) {
		return;
	}
	for ( i = 0; i < CL_Split_NumCvars() && i < MAX_LOCAL_CVARS - 1; i++ ) {
		localCvars[numLocalCvars++] = CL_Split_Cvar( i );
	}
	// holding the gyro aim button is each player's own, but never saved
	localCvars[numLocalCvars++] = Cvar_Get( "in_gyromouse_held", "0", CVAR_TEMP );
}

static void CL_Local_SetCvar( localCvar_t *cvar, char *string ) {
	if ( cvar->string ) {
		Z_Free( cvar->string );
	}
	cvar->string = string;
	cvar->value = atof( string );
	cvar->integer = atoi( string );
}

// reads what a player saved in the Split-Screen menu. Not on their turn
static void CL_Local_LoadSettings( int player ) {
	localPlayer_t	*p = &players[player];
	char			*values[MAX_LOCAL_CVARS];
	char			*binds[MAX_KEYS];
	const int		count = numLocalCvars - 1;
	int				i;

	CL_Split_Load( player, values, binds );

	for ( i = 0; i < count; i++ ) {
		if ( p->saved[i] ) {
			Z_Free( p->saved[i] );
		}
		p->saved[i] = CopyString( values[i] );
		CL_Local_SetCvar( &p->cvars[i], values[i] );
	}
	CL_Local_SetCvar( &p->cvars[count], CopyString( "0" ) );

	for ( i = 0; i < MAX_KEYS; i++ ) {
		if ( p->binds[i] ) {
			Z_Free( p->binds[i] );
		}
		p->binds[i] = binds[i];
	}
}

// a menu of theirs was used: it can have changed their binds as well
void CL_Local_Touched( int player ) {
	players[player].unsaved = qtrue;
}

void CL_Local_SwapBinds( int player ) {
	Key_SwapBindings( players[player].binds );
}

// keeps what they changed from their controller, like gyro or aim assist
static void CL_Local_SaveSettings( int player ) {
	localPlayer_t	*p = &players[player];
	char			*values[MAX_LOCAL_CVARS];
	qboolean		changed = p->unsaved;
	int				i;

	// player 1's menu is saving theirs itself
	if ( CL_Split_Editing() == player ) {
		return;
	}
	p->unsaved = qfalse;
	for ( i = 0; i < numLocalCvars - 1; i++ ) {
		values[i] = p->cvars[i].string;
		if ( strcmp( values[i], p->saved[i] ) ) {
			changed = qtrue;
			Z_Free( p->saved[i] );
			p->saved[i] = CopyString( values[i] );
		}
	}
	if ( changed ) {
		CL_Split_Save( player, values, p->binds );
	}
}

// they have finished changing them. Not on their turn
void CL_Local_KeepSettings( int player ) {
	if ( current == 1 && players[player].joined ) {
		CL_Local_SaveSettings( player );
	}
}

/*
===============
CL_Local_KeepCvar

One of a player's settings was changed and saved while it wasn't their turn.
===============
*/
void CL_Local_KeepCvar( int player, const char *name, const char *value ) {
	localPlayer_t	*p;
	int				i;

	if ( player < 2 || player > LOCAL_PLAYERS || current != 1 || !players[player].joined ) {
		return;
	}
	p = &players[player];
	for ( i = 0; i < numLocalCvars - 1; i++ ) {
		if ( !strcmp( localCvars[i]->name, name ) ) {
			CL_Local_SetCvar( &p->cvars[i], CopyString( value ) );
			Z_Free( p->saved[i] );
			p->saved[i] = CopyString( value );
		}
	}
}

/*
===============
CL_Local_ReloadSettings

A player's settings were changed in the menu.
===============
*/
void CL_Local_ReloadSettings( int player ) {
	localPlayer_t	*p;
	char			*before[MAX_LOCAL_CVARS];
	int				i;

	if ( player < 2 || player > LOCAL_PLAYERS || current != 1 || !players[player].joined ) {
		return;
	}
	p = &players[player];
	for ( i = 0; i < numLocalCvars; i++ ) {
		before[i] = CopyString( p->cvars[i].string );
	}
	CL_Local_LoadSettings( player );
	for ( i = 0; i < numLocalCvars; i++ ) {
		// the games only read a setting again when this moves on
		if ( strcmp( before[i], p->cvars[i].string ) ) {
			localCvars[i]->modificationCount++;
		}
		Z_Free( before[i] );
	}
}

/*
=============================================================================

JOINING AND LEAVING

=============================================================================
*/

static void CL_Local_Toast( int player, const char *what ) {
	SCR_ShowToastInfo( va( "Player %i %s", player, what ) );
}

// a controller someone can play on: not a single Joy-Con held sideways
qboolean CL_Local_PadUsable( int pad ) {
	const char	*name = pad >= 0 ? IN_SplitPadName( pad ) : "";

	return name[0] && strcmp( name, "Left Joy-Con" ) && strcmp( name, "Right Joy-Con" );
}

// the single player levels stay single player
static qboolean CL_Local_Campaign( void ) {
	if ( Cvar_VariableIntegerValue( "ui_singlePlayerActive" ) ) {
		return qtrue;
	}
	// (these number a game type of their own the same)
	return Cvar_VariableIntegerValue( "g_gametype" ) == 2
		&& Q_stricmp( Cvar_VariableString( "fs_game" ), "q3ut4" ) && !CL_IsCPMA();
}

/*
===============
CL_Local_Userinfo

What the server is told about the player whose turn it is. Only player 1 has
voice chat, or it would send every voice once for each of them.
===============
*/
const char *CL_Local_Userinfo( void ) {
	static char	info[MAX_INFO_STRING];

	Q_strncpyz( info, Cvar_InfoString( CVAR_USERINFO ), sizeof( info ) );
	if ( current > 1 ) {
		Info_RemoveKey( info, "cl_voipProtocol" );
	}
	CL_Icons_AddTag( info );
	return info;
}

static void CL_Local_Join( int player ) {
	localPlayer_t	*p = &players[player];

	// bots make way for people
	if ( !SV_MakeRoomForLocal() ) {
		if ( !p->retryTime ) {
			CL_Local_Toast( player, "can't join: the server is full" );
		}
		p->retryTime = cls.realtime + 5000;
		return;
	}

	if ( !p->active ) {
		p->active = malloc( sizeof( *p->active ) );
		p->connection = malloc( sizeof( *p->connection ) );
		p->state = malloc( stateSize );
		if ( !p->active || !p->connection || !p->state ) {
			Com_Error( ERR_FATAL, "Out of memory for player %i", player );
		}
	}
	Com_Memset( p->active, 0, sizeof( *p->active ) );
	Com_Memset( p->connection, 0, sizeof( *p->connection ) );
	Com_Memcpy( p->state, pristine, stateSize );

	CL_Local_FindCvars();
	CL_Local_LoadSettings( player );

	p->joined = qtrue;
	p->dropped = qfalse;
	p->vmRunning = qfalse;
	p->needCGame = qfalse;
	p->teamSent = qfalse;
	p->numKeys = p->numIgnore = 0;
	p->commands[0] = '\0';
	p->catcher = 0;
	CL_Pause_Reset( player );
	p->timeouts = 0;
	p->userinfoTime = cls.realtime;
	Com_Memset( p->axes, 0, sizeof( p->axes ) );
	Com_Memset( p->triggers, 0, sizeof( p->triggers ) );

	CL_Local_Select( player );

	clc.state = CA_CHALLENGING;
	Q_strncpyz( clc.servername, "localhost", sizeof( clc.servername ) );
	NET_StringToAdr( clc.servername, &clc.serverAddress, NA_UNSPEC );
	clc.serverAddress.port = player;	// tells the loopback whose a packet is
	clc.challenge = ( ( rand() << 16 ) ^ rand() ) ^ Com_Milliseconds();
	clc.connectTime = -99999;
	clc.lastPacketTime = cls.realtime;
	cl.cgameSensitivity = 1.0f;
	CL_CheckForResend();
	Q_strncpyz( p->userinfo, CL_Local_Userinfo(), sizeof( p->userinfo ) );

	CL_Local_Select( 1 );
}

static void CL_Local_Leave( int player, qboolean shutdownCGame ) {
	localPlayer_t	*p = &players[player];
	const int		was = current;

	if ( !p->joined ) {
		return;
	}

	CL_Local_Select( player );

	if ( shutdownCGame && p->vmRunning && cgvm ) {
		VM_Call( cgvm, CG_SHUTDOWN );
		p->vmRunning = qfalse;
	}
	if ( clc.state >= CA_CONNECTED ) {
		CL_AddReliableCommand( "disconnect", qtrue );
		CL_WritePacket();
		CL_WritePacket();
		CL_WritePacket();
	}
	clc.state = CA_DISCONNECTED;

	CL_Local_Select( was == player ? 1 : was );

	// not on their turn: their settings are only set aside between turns
	CL_Local_SaveSettings( player );

	p->joined = qfalse;
	CL_Lobby_Departed( player );
	CL_Pause_Reset( player );
}

/*
===============
CL_Local_Dropped

The server or their own settings ended the player whose turn it is. They are
taken out once their turn is over.
===============
*/
void CL_Local_Dropped( const char *reason ) {
	if ( current < 2 ) {
		return;
	}
	players[current].dropped = qtrue;
	players[current].refused = qtrue;
	if ( reason && reason[0] ) {
		Com_Printf( "Player %i: %s\n", current, reason );
	}
}

// player 1 is leaving, so everyone is
void CL_Local_Disconnect( void ) {
	int		i;

	if ( current != 1 ) {
		return;
	}
	CL_Local_ResetPanel();
	if ( clc.state >= CA_CONNECTED ) {
		CL_Lobby_Departed( 1 );
	}
	for ( i = 2; i <= LOCAL_PLAYERS; i++ ) {
		CL_Local_Leave( i, qfalse );
		players[i].refused = qfalse;
		players[i].retryTime = 0;
	}
	CL_Local_EndMenu();
	S_SplitListeners( 0 );
}

// before the hunk is cleared, or the renderer restarted
void CL_Local_ShutdownCGames( void ) {
	int		i;

	CL_Local_Select( 1 );
	CL_Page_Shutdown();

	for ( i = 2; i <= LOCAL_PLAYERS; i++ ) {
		localPlayer_t *p = &players[i];

		if ( !p->vm ) {
			continue;
		}
		if ( p->joined && p->vmRunning ) {
			CL_Local_Select( i );
			VM_Call( cgvm, CG_SHUTDOWN );
			// still on the same map: start it again afterwards
			if ( clc.state >= CA_LOADING && cl.gameState.dataCount > 1 ) {
				clc.state = CA_CONNECTED;
				p->needCGame = qtrue;
			}
			CL_Local_Select( 1 );
		}
		VM_Free( p->vm );
		p->vm = NULL;
		p->vmRunning = qfalse;
	}
}

// this console's server is changing map: everyone waits for the new one
void CL_Local_MapLoading( void ) {
	int		i;

	CL_Local_ResetPanel();

	for ( i = 2; i <= LOCAL_PLAYERS; i++ ) {
		localPlayer_t *p = &players[i];

		p->refused = qfalse;
		p->retryTime = 0;
		if ( !p->joined || p->connection->state < CA_CONNECTED ) {
			continue;
		}
		p->connection->state = CA_CONNECTED;
		p->connection->lastPacketSentTime = -9999;
		Com_Memset( &p->active->gameState, 0, sizeof( p->active->gameState ) );
		p->needCGame = qfalse;
		p->timeouts = 0;
	}
}

// the server sent the player whose turn it is everything about the map
void CL_Local_Gamestate( void ) {
	localPlayer_t	*p = &players[current];

	if ( current < 2 ) {
		return;
	}
	if ( p->vmRunning && cgvm ) {
		VM_Call( cgvm, CG_SHUTDOWN );
		p->vmRunning = qfalse;
	}
	clc.state = CA_CONNECTED;
	p->needCGame = qtrue;
	p->teamSent = qfalse;
	CL_Pause_Close( current );
}

static void CL_Local_InitCGame( int player ) {
	localPlayer_t	*p = &players[player];
	const char		*info;

	CL_Local_Select( player );

	info = cl.gameState.stringData + cl.gameState.stringOffsets[CS_SERVERINFO];
	Com_sprintf( cl.mapname, sizeof( cl.mapname ), "maps/%s.bsp", Info_ValueForKey( info, "mapname" ) );

	if ( cgvm ) {
		cgvm = VM_Restart( cgvm, qfalse );
	} else {
		// a native library can only be loaded once
		vmInterpret_t interpret = Cvar_VariableValue( "vm_cgame" );

		if ( interpret == VMI_NATIVE ) {
			interpret = VMI_BYTECODE;
		}
		cgvm = VM_CreateInstance( "cgame", CL_CgameSystemCalls, interpret );
	}
	if ( !cgvm ) {
		Com_Printf( S_COLOR_YELLOW "Couldn't load the game for player %i\n", player );
		CL_Local_Dropped( NULL );
		CL_Local_Select( 1 );
		return;
	}
	p->vm = cgvm;
	p->needCGame = qfalse;
	clc.state = CA_LOADING;
	CL_ResetWeapons();
	VM_Call( cgvm, CG_INIT, clc.serverMessageSequence, clc.lastExecutedServerCommand, clc.clientNum );
	p->vmRunning = qtrue;
	clc.state = CA_PRIMED;
	CL_SendPureChecksums();

	CL_Local_Select( 1 );
}

/*
===============
CL_Local_Frame
===============
*/
void CL_Local_Frame( void ) {
	qboolean	hosting, canJoin;
	int			i;

	CL_Local_Select( 1 );
	CL_Local_EndMenu();	// in case an error interrupted it

	hosting = com_sv_running->integer && clc.state >= CA_CONNECTED && !clc.demoplaying
		&& clc.netchan.remoteAddress.type == NA_LOOPBACK;
	canJoin = hosting && clc.state == CA_ACTIVE && !CL_Local_Campaign();

	for ( i = 2; i <= LOCAL_PLAYERS; i++ ) {
		localPlayer_t	*p = &players[i];
		const qboolean	usable = CL_Lobby_Allows( i ) && CL_Local_PadUsable( CL_Split_PlayerPad( i ) );
		int				state;

		if ( !usable ) {
			if ( p->joined ) {
				CL_Local_Leave( i, qtrue );
				CL_Local_Toast( i, "left" );
			}
			p->refused = qfalse;
			p->retryTime = 0;
			continue;
		}
		if ( p->joined && p->dropped ) {
			CL_Local_Leave( i, qtrue );
			CL_Local_Toast( i, "left" );
			continue;
		}
		if ( !hosting || ( p->joined && CL_Local_Campaign() ) ) {
			CL_Local_Leave( i, qfalse );
			continue;
		}
		if ( !p->joined ) {
			if ( canJoin && !p->refused && cls.realtime >= p->retryTime ) {
				CL_Local_Join( i );
			}
			continue;
		}

		state = p->connection->state;

		// wait for player 1 to have the map up
		if ( p->needCGame && clc.state == CA_ACTIVE ) {
			CL_Local_InitCGame( i );
			continue;
		}

		if ( state == CA_ACTIVE && !p->teamSent ) {
			p->teamSent = qtrue;
			p->retryTime = 0;
			CL_Local_Select( i );
			// team games start a newcomer off watching
			if ( Cvar_VariableIntegerValue( "g_gametype" ) >= 3 ) {
				CL_AddReliableCommand( "team auto", qfalse );
			}
			CL_Local_Select( 1 );
			CL_Local_Toast( i, "joined" );
		}

		// tell the server if their name, model and so on changed
		if ( state >= CA_CONNECTED && cls.realtime - p->userinfoTime > 500 ) {
			const char *info;

			p->userinfoTime = cls.realtime;
			CL_Local_Select( i );
			info = CL_Local_Userinfo();
			if ( strcmp( info, p->userinfo ) ) {
				Q_strncpyz( p->userinfo, info, sizeof( p->userinfo ) );
				CL_AddReliableCommand( va( "userinfo \"%s\"", p->userinfo ), qfalse );
			}
			CL_Local_Select( 1 );
		}

		// never let in, or nothing from the server for a long time: start over
		if ( ( state < CA_CONNECTED && p->connection->connectPacketCount > 3 )
			|| ( clc.state == CA_ACTIVE && !( cl_paused->integer && sv_paused->integer )
			&& cls.realtime - p->connection->lastPacketTime > cl_timeout->value * 1000 ) ) {
			if ( ++p->timeouts > 5 ) {
				CL_Local_Leave( i, qtrue );
				p->retryTime = cls.realtime + 5000;
			}
		} else {
			p->timeouts = 0;
		}
	}
}

/*
=============================================================================

CONTROLS

=============================================================================
*/

static inPad_t	localPad;		// what the player whose turn it is does with their controller

static qboolean CL_Local_HasKey( const int *keys, int count, int key ) {
	int		i;

	for ( i = 0; i < count; i++ ) {
		if ( keys[i] == key ) {
			return qtrue;
		}
	}
	return qfalse;
}

// commands a player's controller may not give: they would act for everyone
qboolean CL_Local_Allowed( const char *command ) {
	static const char *const blocked[] = {
		"toggleconsole", "messagemode", "messagemode2", "messagemode3", "messagemode4",
		"togglepointer", "quit", "vid_restart", "snd_restart", "in_restart", "map", "devmap",
		"spmap", "spdevmap", "killserver", "connect", "reconnect", "demo", "exec", "toggleconsole",
	};
	char	name[64];
	int		i;

	Q_strncpyz( name, command, sizeof( name ) );
	name[strcspn( name, " \t" )] = '\0';
	for ( i = 0; i < ARRAY_LEN( blocked ); i++ ) {
		if ( !Q_stricmp( name, blocked[i] ) ) {
			return qfalse;
		}
	}
	return qtrue;
}

// runs a command for the player whose turn it is
static void CL_Local_Command( const char *command, int key, qboolean down ) {
	while ( *command == ' ' || *command == '\t' ) {
		command++;
	}
	if ( !command[0] ) {
		return;
	}
	if ( command[0] == '+' ) {
		Cmd_ExecuteString( va( "%c%s %i %i", down ? '+' : '-', command + 1, key, com_frameTime ) );
		return;
	}
	if ( !down || !CL_Local_Allowed( command ) ) {
		return;
	}
	if ( !Q_stricmp( command, "togglemenu" ) ) {
		CL_Pause_Open( current, &localPad );
		return;
	}
	Cmd_ExecuteString( command );
}

// a button of the player whose turn it is: run whatever they bound to it
static void CL_Local_Key( localPlayer_t *p, int key, qboolean down ) {
	char		buffer[MAX_STRING_CHARS];
	char		*start, *s;
	qboolean	quoted = qfalse;

	if ( key < 0 || key >= MAX_KEYS || CL_WheelTrigger( key, p->binds[key], down ) || !p->binds[key] ) {
		return;
	}
	Q_strncpyz( buffer, p->binds[key], sizeof( buffer ) );

	// several commands can be on one key, separated by semicolons
	for ( start = s = buffer; ; s++ ) {
		if ( *s == '"' ) {
			quoted = !quoted;
		}
		if ( *s == '\0' || ( *s == ';' && !quoted ) ) {
			const qboolean end = *s == '\0';

			*s = '\0';
			CL_Local_Command( start, key, down );
			if ( end ) {
				break;
			}
			start = s + 1;
		}
	}
}

// whether they are holding a button bound to SHIFT (a trigger or stick can be one too)
static qboolean CL_Local_ShiftHeld( const localPlayer_t *p, const int *keys, int count, const int *axes,
		const int *negative, const int *positive ) {
	int		i;

	for ( i = 0; i < count; i++ ) {
		if ( Key_IsShiftBind( p->binds[keys[i]] ) ) {
			return qtrue;
		}
	}
	for ( i = 0; i < 6; i++ ) {
		const int	key = axes[i] > 0 ? positive[i] : axes[i] < 0 ? negative[i] : 0;

		if ( key && Key_IsShiftBind( p->binds[key] ) ) {
			return qtrue;
		}
	}
	return qfalse;
}

// the SHIFT layer (see cl_keys.c): whether a button is their second key with SHIFT held
static qboolean CL_Local_Shifts( const localPlayer_t *p, int key ) {
	return Key_ShiftGroupOn( key ) && !Key_IsShiftBind( p->binds[key] )
		&& !Key_ShiftKeeps( key, p->binds[Key_ShiftKey( key )] );
}

// which buttons are. One that is already down stays as it was pressed
static void CL_Local_Shift( const localPlayer_t *p, int *keys, int count, qboolean held ) {
	int		i;

	for ( i = 0; i < count; i++ ) {
		const int	shifted = Key_ShiftKey( keys[i] );

		if ( !shifted || CL_Local_HasKey( p->keys, p->numKeys, keys[i] ) ) {
			continue;
		}
		if ( CL_Local_HasKey( p->keys, p->numKeys, shifted )
			|| ( held && CL_Local_Shifts( p, keys[i] ) ) ) {
			if ( held ) {
				Key_ShiftUsed();
			}
			keys[i] = shifted;
		}
	}
}

// their controller. With live qfalse (a menu is up) everything is let go of, and
// what is still held afterwards does nothing until it is pressed again
static void CL_Local_Input( int player, qboolean live ) {
	static const int negative[6] = { K_PAD0_LEFTSTICK_LEFT, K_PAD0_LEFTSTICK_UP,
		K_PAD0_RIGHTSTICK_LEFT, K_PAD0_RIGHTSTICK_UP, 0, 0 };
	static const int positive[6] = { K_PAD0_LEFTSTICK_RIGHT, K_PAD0_LEFTSTICK_DOWN,
		K_PAD0_RIGHTSTICK_RIGHT, K_PAD0_RIGHTSTICK_DOWN, K_PAD0_LEFTTRIGGER, K_PAD0_RIGHTTRIGGER };
	localPlayer_t	*p = &players[player];
	const int		pad = CL_Split_PlayerPad( player );
	inPad_t			in;
	int				keys[LOCAL_PAD_KEYS], numKeys = 0;
	int				axes[6], joystick[MAX_JOYSTICK_AXIS];
	int				i, count;
	qboolean		shift;

	if ( pad < 0 || !IN_LocalPad( pad, &in ) ) {
		Com_Memset( &in, 0, sizeof( in ) );
	}
	localPad = in;

	if ( !live ) {
		p->numIgnore = 0;
		for ( i = 0; i < in.numKeys; i++ ) {
			p->ignore[p->numIgnore++] = in.keys[i];
		}
		for ( i = 0; i < p->numKeys; i++ ) {
			CL_Local_Key( p, p->keys[i], qfalse );
		}
		p->numKeys = 0;
		Com_Memset( in.move, 0, sizeof( in.move ) );
		Com_Memset( in.look, 0, sizeof( in.look ) );
		Com_Memset( in.triggers, 0, sizeof( in.triggers ) );
		in.numKeys = 0;
	} else {
		// forget those that have been let go
		for ( i = count = 0; i < p->numIgnore; i++ ) {
			if ( CL_Local_HasKey( in.keys, in.numKeys, p->ignore[i] ) ) {
				p->ignore[count++] = p->ignore[i];
			}
		}
		p->numIgnore = count;
	}

	for ( i = 0; i < in.numKeys; i++ ) {
		if ( !CL_Local_HasKey( p->ignore, p->numIgnore, in.keys[i] ) ) {
			keys[numKeys++] = in.keys[i];
		}
	}
	axes[0] = in.move[0];
	axes[1] = in.move[1];
	axes[2] = in.look[0];
	axes[3] = in.look[1];
	axes[4] = in.triggers[0];
	axes[5] = in.triggers[1];
	shift = CL_Local_ShiftHeld( p, keys, numKeys, axes, negative, positive );
	CL_Local_Shift( p, keys, numKeys, shift );
	for ( i = 0; i < p->numKeys; i++ ) {
		if ( !CL_Local_HasKey( keys, numKeys, p->keys[i] ) ) {
			CL_Local_Key( p, p->keys[i], qfalse );
		}
	}
	for ( i = 0; i < numKeys; i++ ) {
		if ( !CL_Local_HasKey( p->keys, p->numKeys, keys[i] ) ) {
			CL_Local_Key( p, keys[i], qtrue );
		}
	}
	Com_Memcpy( p->keys, keys, numKeys * sizeof( keys[0] ) );
	p->numKeys = numKeys;

	// the right stick picks on a wheel while one is up
	{
		const float	x = in.look[0] / 32767.0f, y = in.look[1] / 32767.0f;
		const float	look = CL_WheelStickLook( x, y );

		if ( CL_WheelOpen() ) {
			CL_WeaponWheelStick( x, y );
		}
		axes[2] *= look;
		axes[3] *= look;
	}

	// sticks move and look; anything else bound to them is pressed like a button
	Com_Memset( joystick, 0, sizeof( joystick ) );
	for ( i = 0; i < 6; i++ ) {
		int			side;

		for ( side = 0; side < 2; side++ ) {
			const int	key = side ? positive[i] : negative[i];
			const int	now = side ? axes[i] : -axes[i];
			const int	before = side ? p->axes[i] : -p->axes[i];
			int			axis, sign;

			if ( !key ) {
				continue;
			}
			// with SHIFT a trigger is another button, until it is let go
			if ( i >= 4 ) {
				int		*second = &p->triggers[i - 4];

				if ( now > 0 && before <= 0 ) {
					*second = shift && CL_Local_Shifts( p, key ) ? Key_ShiftKey( key ) : 0;
					if ( *second ) {
						Key_ShiftUsed();
						CL_Local_Key( p, *second, qtrue );
					}
				}
				if ( *second ) {
					if ( now <= 0 ) {
						CL_Local_Key( p, *second, qfalse );
						*second = 0;
					}
					continue;
				}
			}
			if ( IN_BindAxis( p->binds[key], &axis, &sign ) ) {
				if ( now > 0 && axis >= 0 && axis < MAX_JOYSTICK_AXIS ) {
					joystick[axis] = now * sign;
				}
			} else if ( ( now > 0 ) != ( before > 0 ) ) {
				CL_Local_Key( p, key, now > 0 );
			}
		}
		p->axes[i] = axes[i];
	}
	Com_Memcpy( cl.joystickAxis, joystick, sizeof( cl.joystickAxis ) );

	// (with a menu up their motion would move its cursor)
	if ( live && pad >= 0 && clc.state == CA_ACTIVE && !( Key_GetCatcher() & KEYCATCH_UI ) ) {
		IN_LocalGyro( pad );
	}
}

// their cgame asked for these
static void CL_Local_RunCommands( int player ) {
	localPlayer_t	*p = &players[player];
	char			commands[COMMAND_QUEUE];
	char			*line, *next;

	if ( !p->commands[0] ) {
		return;
	}
	Q_strncpyz( commands, p->commands, sizeof( commands ) );
	p->commands[0] = '\0';

	for ( line = commands; line && *line; line = next ) {
		next = strpbrk( line, ";\n" );
		if ( next ) {
			*next++ = '\0';
		}
		if ( CL_Local_Allowed( line ) ) {
			Cmd_ExecuteString( line );
		}
	}
}

void CL_Local_ConsoleCommand( const char *text ) {
	if ( current < 2 ) {
		return;
	}
	Q_strcat( players[current].commands, COMMAND_QUEUE, text );
	Q_strcat( players[current].commands, COMMAND_QUEUE, "\n" );
}

/*
===============
CL_Local_SendCmds

The other players' turn at what CL_SendCmd does for player 1.
===============
*/
void CL_Local_SendCmds( void ) {
	const qboolean	paused = com_sv_running->integer && sv_paused->integer && cl_paused->integer;
	int				i;

	for ( i = 2; i <= LOCAL_PLAYERS; i++ ) {
		localPlayer_t *p = &players[i];

		if ( !p->joined || p->dropped || p->connection->state < CA_CONNECTED ) {
			continue;
		}
		CL_Local_Select( i );
		// someone in their menu doesn't play at the same time
		if ( CL_Pause_IsOpen( i ) ) {
			CL_Local_Input( i, qfalse );
			CL_Pause_Input( i, &localPad );
		} else {
			CL_Local_Input( i, !paused );
		}
		CL_Local_RunCommands( i );
		if ( !paused ) {
			if ( clc.state >= CA_PRIMED ) {
				CL_Input_ExtraCommand();
			}
			if ( CL_ReadyToSendPacket() ) {
				CL_WritePacket();
			}
		}
		CL_Local_Select( 1 );
		CL_Pause_AfterTurn( i );
	}
}

// Only a connection in progress can resend. Leave active players' input and settings in place.
void CL_Local_CheckForResend( void ) {
	int		i;

	for ( i = 2; i <= LOCAL_PLAYERS; i++ ) {
		if ( players[i].joined && !players[i].dropped
			&& ( players[i].connection->state == CA_CONNECTING || players[i].connection->state == CA_CHALLENGING ) ) {
			CL_Local_Select( i );
			CL_CheckForResend();
			CL_Local_Select( 1 );
		}
	}
}

void CL_Local_SetCGameTime( void ) {
	int		i;

	for ( i = 2; i <= LOCAL_PLAYERS; i++ ) {
		if ( players[i].joined && !players[i].dropped && players[i].vmRunning ) {
			CL_Local_Select( i );
			CL_SetCGameTime();
			CL_Local_Select( 1 );
		}
	}
}

// hands a packet from the server to the player it is for
qboolean CL_Local_PacketEvent( netadr_t from, msg_t *msg ) {
	const int	player = from.port;

	if ( from.type != NA_LOOPBACK || !player || current != 1 ) {
		return qfalse;
	}
	if ( player >= 2 && player <= LOCAL_PLAYERS && players[player].joined ) {
		CL_Local_Select( player );
		CL_PacketEvent( from, msg );
		CL_Local_Select( 1 );
	}
	return qtrue;
}

/*
=============================================================================

SOUND

=============================================================================
*/

/*
===============
CL_Local_Heard

Every player's game plays the sounds of whatever it can see, into the same
speakers. True means another player's game has just played this one.
===============
*/
#define	HEARD_SOUNDS	64
#define	HEARD_WORLD		200		// ms: games can be a snapshot apart
#define	HEARD_LOCAL		60		// ms: announcements arrive together

qboolean CL_Local_Heard( const vec_t *origin, int entityNum, int sfx ) {
	static struct {
		vec3_t	origin;
		int		entityNum, sfx, player, time;
	} heard[HEARD_SOUNDS];
	static int	next;
	const int	window = entityNum < 0 ? HEARD_LOCAL : HEARD_WORLD;
	int			i;

	if ( !CL_Local_Count() ) {
		return qfalse;
	}
	for ( i = 0; i < HEARD_SOUNDS; i++ ) {
		if ( heard[i].sfx != sfx || heard[i].entityNum != entityNum || !heard[i].time
			|| cls.realtime - heard[i].time >= window ) {
			continue;
		}
		if ( origin && Distance( origin, heard[i].origin ) > 64 ) {
			continue;	// the same noise somewhere else
		}
		if ( heard[i].player != current ) {
			return qtrue;
		}
		heard[i].time = cls.realtime;
		return qfalse;
	}
	if ( origin ) {
		VectorCopy( origin, heard[next].origin );
	} else {
		VectorClear( heard[next].origin );
	}
	heard[next].entityNum = entityNum;
	heard[next].sfx = sfx;
	heard[next].player = current;
	heard[next].time = cls.realtime;
	next = ( next + 1 ) % HEARD_SOUNDS;
	return qfalse;
}

// where one of the other players is hearing from
void CL_Local_Listener( int entityNum, const vec3_t origin, vec3_t axis[3] ) {
	if ( current > 1 ) {
		S_SplitListener( current - 2, entityNum, origin, axis );
	}
}

/*
=============================================================================

DRAWING

=============================================================================
*/

// the game draws its 2D for the whole screen: fit it into the player's part
static void CL_Local_StretchPic( float x, float y, float w, float h,
		float s1, float t1, float s2, float t2, qhandle_t hShader ) {
	// something covering the screen covers their part of it
	if ( w >= cls.glconfig.vidWidth * 0.95f && h >= cls.glconfig.vidHeight * 0.95f ) {
		view.stretchPic( view.x, view.y, view.w, view.h, s1, t1, s2, t2, hShader );
		return;
	}
	view.stretchPic( view.ox + x * view.scale, view.oy + y * view.scale,
		w * view.scale, h * view.scale, s1, t1, s2, t2, hShader );
}

// a picture placed in real screen pixels, even while a view is being drawn
void CL_Local_ScreenPic( float x, float y, float w, float h, qhandle_t shader ) {
	if ( view.drawing ) {
		view.stretchPic( x, y, w, h, 0, 0, 1, 1, shader );
	} else {
		re.DrawStretchPic( x, y, w, h, 0, 0, 1, 1, shader );
	}
}

float CL_Local_ViewScale( void ) {
	return view.drawing ? view.scale : 1.0f;
}

// puts a scene the game is about to draw into the player's part of the screen
void CL_Local_Refdef( refdef_t *fd ) {
	float	sx, sy;

	if ( !view.drawing ) {
		return;
	}
	// the little scenes for heads and the like on the HUD
	if ( fd->rdflags & RDF_NOWORLDMODEL ) {
		fd->x = view.ox + fd->x * view.scale;
		fd->y = view.oy + fd->y * view.scale;
		fd->width *= view.scale;
		fd->height *= view.scale;
		return;
	}
	sx = view.w / cls.glconfig.vidWidth;
	sy = view.h / cls.glconfig.vidHeight;
	fd->x = view.x + fd->x * sx;
	fd->y = view.y + fd->y * sy;
	fd->width *= sx;
	fd->height *= sy;
	// The widescreen transform may round down by a pixel. Reject reduced
	// view sizes, scene effects, demos, spectators and follow cameras.
	if ( camera.collecting && !( fd->rdflags & RDF_HYPERSPACE )
		&& fd->x == view.x && fd->y == view.y
		&& fabs( fd->width - view.w ) <= 1 && fabs( fd->height - view.h ) <= 1
		&& clc.state == CA_ACTIVE && !clc.demoplaying && clc.netchan.remoteAddress.type == NA_LOOPBACK
		&& cl.snap.valid && cl.snap.ps.clientNum == clc.clientNum && !CL_Following( &cl.snap.ps )
		&& cl.snap.ps.pm_type == PM_NORMAL && cl.snap.ps.persistant[PERS_TEAM] != TEAM_SPECTATOR ) {
		camera.rendered |= 1 << current;
	}
	// a wide half screen sees more to the sides and less up and down
	fd->fov_x = RAD2DEG( 2.0f * atan( tan( DEG2RAD( fd->fov_x ) * 0.5f ) * sqrt( sx / sy ) ) );
	fd->fov_y = RAD2DEG( 2.0f * atan( tan( DEG2RAD( fd->fov_y ) * 0.5f ) * sqrt( sy / sx ) ) );
}

// where on player 1's full screen a touch on their part of it would be
void CL_Local_Unmap( float *x, float *y ) {
	const float	vw = cls.glconfig.vidWidth;

	if ( !CL_Local_Count() ) {
		return;
	}
	// player 1 always has the top half, or the top left quarter
	if ( CL_Local_Count() == 1 ) {
		*x = ( *x - vw * 0.25f ) * 2.0f;
	} else {
		*x *= 2.0f;
	}
	*y *= 2.0f;
}

static void CL_Local_Rect( int slot, int count, float rect[4] ) {
	rect[2] = cls.glconfig.vidWidth * ( count > 2 ? 0.5f : 1.0f );
	rect[3] = cls.glconfig.vidHeight * ( count > 1 ? 0.5f : 1.0f );
	rect[0] = count > 2 && ( slot & 1 ) ? rect[2] : 0;
	rect[1] = ( count > 2 ? slot >> 1 : slot ) * rect[3];
}

// E: physical x, y, width, height, including the full two-player width.
// Player 0 means the unused quarter. Never change the active render state.
qboolean CL_Local_ViewRect( int player, float rect[4] ) {
	int i, count = 1, slot = player == 1 ? 0 : -1;

	if ( !rect ) {
		return qfalse;
	}
	for ( i = 2; i <= LOCAL_PLAYERS; i++ ) {
		if ( players[i].joined && !players[i].dropped ) {
			if ( i == player ) slot = count;
			count++;
		}
	}
	if ( !player && count == 3 ) slot = 3;
	if ( slot < 0 ) {
		return qfalse;
	}
	CL_Local_Rect( slot, count, rect );
	return qtrue;
}

static void CL_Local_SetView( int slot, int count ) {
	float rect[4];

	CL_Local_Rect( slot, count, rect );
	view.scale = 0.5f;
	view.x = rect[0];
	view.y = rect[1];
	view.w = rect[2];
	view.h = rect[3];
	view.ox = count == 2 ? view.w * 0.25f : view.x;	// keep the shape of the HUD
	view.oy = view.y;
}

// draws into a player's part of the screen from here on
static void CL_Local_BeginView( int slot, int count ) {
	CL_Local_SetView( slot, count );
	if ( re.DrawStretchPic != CL_Local_StretchPic ) {
		view.stretchPic = re.DrawStretchPic;
		re.DrawStretchPic = CL_Local_StretchPic;
	}
	view.drawing = qtrue;
}

static void CL_Local_EndView( void ) {
	if ( re.DrawStretchPic == CL_Local_StretchPic ) {
		re.DrawStretchPic = view.stretchPic;
	}
	view.drawing = qfalse;
}

// the menus are player 1's, and go in their part of the screen
void CL_Local_BeginMenu( void ) {
	static const float	black[4] = { 0, 0, 0, 1 };

	if ( !CL_Local_Shared() ) {
		return;
	}
	CL_Local_BeginView( 0, CL_Local_Count() + 1 );
	if ( ( Key_GetCatcher() & KEYCATCH_UI ) && VM_Call( uivm, UI_IS_FULLSCREEN ) ) {
		re.SetColor( black );
		view.stretchPic( view.x, view.y, view.w, view.h, 0, 0, 0, 0, cls.whiteShader );
		re.SetColor( NULL );
	}
}

void CL_Local_EndMenu( void ) {
	CL_Local_EndView();
}

static void CL_Local_Fill( float x, float y, float w, float h, const float *color ) {
	re.SetColor( color );
	CL_Local_ScreenPic( x, y, w, h, cls.whiteShader );
	re.SetColor( NULL );
}

/*
===============
CL_Local_Scores

The scores the server sent player 1, for the spare quarter with three players.
===============
*/
void CL_Local_Scores( void ) {
	const int	count = atoi( Cmd_Argv( 1 ) );
	int			i, first, fields;

	if ( current != 1 || count < 0 || count > MAX_CLIENTS ) {
		return;
	}
	// OpenArena 0.8.1 sends a round start time before its 15-field rows.
	first = Cmd_Argc() == 5 + count * 15 && !Q_stricmp( FS_GetCurrentGameDir(), "baseoa" ) ? 5 : 4;
	fields = count ? ( Cmd_Argc() - first ) / count : 0;
	if ( count && fields < 2 ) {
		return;
	}
	scores.count = 0;
	scores.red = atoi( Cmd_Argv( 2 ) );
	scores.blue = atoi( Cmd_Argv( 3 ) );
	for ( i = 0; i < count; i++ ) {
		const int row = first + i * fields;
		const int client = atoi( Cmd_Argv( row ) );

		if ( client >= 0 && client < MAX_CLIENTS ) {
			scores.rows[scores.count].client = client;
			scores.rows[scores.count].score = atoi( Cmd_Argv( row + 1 ) );
			scores.rows[scores.count].accuracy = ( first == 5 || Cmd_Argc() == 4 + count * 14 )
				? atoi( Cmd_Argv( row + 6 ) ) : -1;
			scores.count++;
		}
	}
	scores.time = cls.realtime;
}

// CPMA has its own. "xscores" is a list like the usual one, without the team scores.
// "dmscores" is only who is in a duel. The arena has the rest
void CL_Local_CPMAScores( void ) {
	const qboolean	duel = !strcmp( Cmd_Argv( 0 ), "dmscores" );
	const int		count = duel ? 2 : atoi( Cmd_Argv( 1 ) );
	int				i, fields;

	if ( current != 1 || count < 0 || count > MAX_CLIENTS ) {
		return;
	}
	fields = duel || !count ? 0 : ( Cmd_Argc() - 2 ) / count;
	if ( !duel && count && fields < 2 ) {
		return;
	}
	scores.count = 0;
	scores.red = atoi( CL_CPMAArena( "sr" ) );
	scores.blue = atoi( CL_CPMAArena( "sb" ) );
	for ( i = 0; i < count; i++ ) {
		const int client = atoi( Cmd_Argv( duel ? 1 + i : 2 + i * fields ) );

		if ( client >= 0 && client < MAX_CLIENTS ) {
			scores.rows[scores.count].client = client;
			scores.rows[scores.count].accuracy = -1;
			if ( duel ) {
				scores.rows[scores.count].score = client == atoi( CL_CPMAArena( "c1" ) ) ? scores.blue : scores.red;
			} else {
				scores.rows[scores.count].score = atoi( Cmd_Argv( 3 + i * fields ) );
			}
			scores.count++;
		}
	}
	scores.time = cls.realtime;
}

static void CL_Local_RequestScores( void ) {
	if ( (unsigned)cls.realtime - (unsigned)scores.requested > 1000 && !( cl_paused->integer && sv_paused->integer ) ) {
		scores.requested = cls.realtime;
		CL_AddReliableCommand( "score", qfalse );
	}
}

static void CL_Local_DrawScores( void ) {
	const qboolean	teams = ( CL_IsCPMA() ? atoi( CL_CPMAArena( "t" ) )
		: Cvar_VariableIntegerValue( "g_gametype" ) ) >= 3;
	const float		vw = cls.glconfig.vidWidth, vh = cls.glconfig.vidHeight;
	const float		x = vw * 0.56f;
	const float		h = vh / 30.0f;		// square letters
	float			y = vh * 0.53f;
	int				i;

	SCR_DrawToastString( "SCORES", x, y, h, h, g_color_table[ColorIndex( COLOR_YELLOW )] );
	if ( teams ) {
		float next = SCR_DrawToastString( va( "%i ", scores.red ), x + h * 8, y, h, h,
			g_color_table[ColorIndex( COLOR_RED )] );

		SCR_DrawToastString( va( "%i", scores.blue ), next, y, h, h, g_color_table[ColorIndex( COLOR_BLUE )] );
	}
	y += h * 1.5f;

	for ( i = 0; i < scores.count && i < MAX_SCORE_ROWS; i++, y += h ) {
		const char	*info = cl.gameState.stringData
			+ cl.gameState.stringOffsets[CS_PLAYERS + scores.rows[i].client];
		const int	team = atoi( Info_ValueForKey( info, "t" ) );
		char		name[24];
		float		next;

		Q_strncpyz( name, Info_ValueForKey( info, "n" ), sizeof( name ) );
		Q_CleanStr( name );
		SCR_DrawToastString( va( "%3i", scores.rows[i].score ), x, y, h * 0.8f, h * 0.8f, colorWhite );
		CL_Icons_DrawFor( scores.rows[i].client, x + h * 2.7f, y, h * 0.8f );
		next = SCR_DrawToastString( name, x + h * 3.6f, y, h * 0.8f, h * 0.8f,
			teams && team == 1 ? g_color_table[ColorIndex( COLOR_RED )]
			: teams && team == 2 ? g_color_table[ColorIndex( COLOR_BLUE )] : colorWhite );
		CL_Icons_DrawSpeaker( scores.rows[i].client, next + h * 0.1f, y, h * 0.8f );
	}
}

// Never interpret a mod's private scoreboard or persistant[] fields as awards.
static void CL_Local_DrawStats( const int *who, const float *rect ) {
	const char *game = FS_GetCurrentGameDir();
	const qboolean standard = !Q_stricmp( game, "baseq3" ) || !Q_stricmp( game, "baseoa" )
		|| !Q_stricmp( game, "missionpack" );
	const float h = MIN( rect[2] / 30, rect[3] / 14 );
	const float x = rect[0] + ( rect[2] - 27 * h ) / 2;
	const float y = rect[1] + ( rect[3] - 11 * h ) / 2;
	const float *gold = g_color_table[ColorIndex( COLOR_YELLOW )];
	int i, j;

	if ( standard ) CL_Local_RequestScores();
	SCR_DrawToastString( "MATCH STATISTICS", x, y, h, h, gold );
	SCR_DrawToastString( standard ? "     SCORE DEATHS ACC% CAPS" : "     SCORE  SPEED  PING",
		x, y + h * 2, h, h, colorWhite );
	for ( i = 0; i < 3; i++ ) {
		const localPlayer_t *p = &players[who[i]];
		const clSnapshot_t *snap = &p->active->snap;
		const playerState_t *ps = &snap->ps;
		const float row = y + h * ( 4 + 2 * i );
		char line[64];

		SCR_DrawToastString( va( "P%i", who[i] ), x, row, h, h, gold );
		if ( p->connection->state != CA_ACTIVE || !snap->valid || ps->clientNum != p->connection->clientNum
			|| ps->pm_type == PM_SPECTATOR || ps->persistant[PERS_TEAM] == TEAM_SPECTATOR ) {
			Q_strncpyz( line, standard ? "    --     --   --   --" : "    --     --    --", sizeof( line ) );
		} else if ( standard ) {
			const char *accuracy = "--";
			if ( (unsigned)cls.realtime - (unsigned)scores.time < 3000 ) {
				for ( j = 0; j < scores.count; j++ ) {
					if ( scores.rows[j].client == ps->clientNum && scores.rows[j].accuracy >= 0 ) {
						accuracy = va( "%i", scores.rows[j].accuracy );
						break;
					}
				}
			}
			Com_sprintf( line, sizeof( line ), "%6i %6i %4s %4i", ps->persistant[PERS_SCORE],
				ps->persistant[PERS_KILLED], accuracy, ps->persistant[PERS_CAPTURES] );
		} else {
			Com_sprintf( line, sizeof( line ), "%6i %6i %5i", ps->persistant[PERS_SCORE],
				(int)VectorLength( ps->velocity ), snap->ping );
		}
		line[23] = 0;
		SCR_DrawToastString( line, x + 4 * h, row, h, h, colorWhite );
	}
	SCR_DrawToastString( standard ? "ACC% = accuracy" : "Speed in u/s, ping in ms", x, y + 10 * h, h * 0.8f, h * 0.8f, colorWhite );
}

// Select from this frame only. Copy the finished picture, including any masks
// the mod drew over the scene. No new point of view, VM call or sound listener.
static qboolean CL_Local_DrawCamera( const float *dest ) {
	static const float black[4] = { 0, 0, 0, 1 };
	const float h = dest[3] / 18;
	float src[4];
	int i;

	if ( !camera.rendered ) {
		camera.target = 0;
		return qfalse;
	}
	if ( !( camera.rendered & ( 1 << camera.target ) ) || (unsigned)cls.realtime - camera.since >= 6000 ) {
		for ( i = 0; i < LOCAL_PLAYERS; i++ ) {
			camera.target = camera.target % LOCAL_PLAYERS + 1;
			if ( camera.rendered & ( 1 << camera.target ) ) break;
		}
		camera.since = cls.realtime;
	}
	if ( !CL_Local_ViewRect( camera.target, src )
		|| !re.CopySplitView( src[0], src[1], src[2], src[3], dest[0], dest[1] ) ) {
		return qfalse;
	}
	CL_Local_Fill( dest[0] + h, dest[1] + h, 7 * h, 1.5f * h, black );
	SCR_DrawToastString( va( "CAM P%i", camera.target ), dest[0] + 1.5f * h, dest[1] + 1.25f * h,
		h, h, g_color_table[ColorIndex( COLOR_YELLOW )] );
	return qtrue;
}

/*
===============
CL_Local_ConfigChanged, CL_Local_LoadModels

A game draws someone who joins or changes model mid-match with another player's
model until you next die, to avoid a stutter. In split screen that's the person
beside you, so each game is told to load them straight away.
===============
*/
static qboolean configChanged[LOCAL_PLAYERS + 1];

void CL_Local_ConfigChanged( void ) {
	if ( CL_Local_Count() ) {
		configChanged[current] = qtrue;
	}
}

// after the game whose turn it is has drawn its view
static void CL_Local_LoadModels( void ) {
	if ( !configChanged[current] ) {
		return;
	}
	configChanged[current] = qfalse;
	// the game answers to one spelling; some mods may only know the other
	Cmd_TokenizeString( "loaddeferred" );
	if ( !VM_Call( cgvm, CG_CONSOLE_COMMAND ) ) {
		Cmd_TokenizeString( "loaddefered" );
		VM_Call( cgvm, CG_CONSOLE_COMMAND );
	}
}

/*
===============
CL_Local_DrawViews

Everyone's view and HUD in their own part of the screen. qfalse if player 1 is
the only one, who then has all of it.
===============
*/
qboolean CL_Local_DrawViews( stereoFrame_t stereo ) {
	static const float	black[4] = { 0, 0, 0, 1 };
	static const float	line[4] = { 0, 0, 0, 1 };
	int			who[LOCAL_PLAYERS], roster = 1 << 1;
	qboolean	collect;
	float		spare[4];
	int			i, count = 0, ears = 0;
	const float	vw = cls.glconfig.vidWidth, vh = cls.glconfig.vidHeight;

	who[count++] = 1;
	for ( i = 2; i <= LOCAL_PLAYERS; i++ ) {
		if ( players[i].joined && !players[i].dropped ) {
			who[count++] = i;
			roster |= 1 << i;
		}
	}
	if ( scores.roster != roster ) {
		scores.roster = roster;
		scores.count = scores.red = scores.blue = 0;
		camera.target = 0;
	}
	// P1 owns the shared UI. Mods may leave an unused UI catcher on guests.
	collect = count == 3 && in_splitPanel->integer == 2 && re.CopySplitView
		&& stereo == STEREO_CENTER && com_sv_running->integer && !cl_paused->integer
		&& !Key_GetCatcher() && !clc.demoplaying && clc.netchan.remoteAddress.type == NA_LOOPBACK;
	camera.rendered = 0;
	if ( !collect ) camera.target = 0;
	if ( count < 2 ) {
		S_SplitListeners( 0 );
		return qfalse;
	}

	// player 1 first: their game clears the looping sounds, then all add theirs
	for ( i = 0; i < count; i++ ) {
		const int		player = who[i];
		localPlayer_t	*p = &players[player];

		CL_Local_BeginView( i, count );

		if ( player == 1 || ( p->vmRunning && p->connection->state == CA_ACTIVE ) ) {
			CL_Local_Select( player );
			camera.collecting = collect;
			CL_CGameRendering( stereo );
			camera.collecting = qfalse;
			CL_Local_LoadModels();
			SCR_DrawPlayerOverlays();
			CL_Page_Draw( player );
			CL_Local_EndView();
			CL_Pause_Draw( player, view.x, view.y, view.w, view.h );
			CL_Local_Select( 1 );
			if ( player > 1 ) {
				ears |= 1 << ( player - 2 );
			}
		} else {
			const char *text = va( "Player %i is joining...", player );

			re.SetColor( black );
			view.stretchPic( view.x, view.y, view.w, view.h, 0, 0, 0, 0, cls.whiteShader );
			re.SetColor( NULL );
			SCR_DrawStringExt( 320 - strlen( text ) * 8, 232, 16, text, colorWhite, qtrue, qfalse );
		}

		CL_Local_EndView();
		SCR_DrawToast( player, view.x, view.y, view.w, view.h );
	}
	S_SplitListeners( ears );

	// three players leave a quarter over
	if ( count == 3 && CL_Local_ViewRect( 0, spare ) && !( collect && CL_Local_DrawCamera( spare ) ) ) {
		CL_Local_Fill( spare[0], spare[1], spare[2], spare[3], black );
		if ( in_splitPanel->integer == 1 ) {
			CL_Local_DrawStats( who, spare );
		} else {
			CL_Local_RequestScores();
			CL_Local_DrawScores();
		}
	}
	CL_Local_Fill( 0, vh * 0.5f - 1, vw, 2, line );
	if ( count > 2 ) {
		CL_Local_Fill( vw * 0.5f - 1, 0, 2, vh, line );
	}
	return qtrue;
}

void CL_Local_Init( void ) {
	in_splitPanel = Cvar_Get( "in_splitPanel", "0", CVAR_ARCHIVE );
	Cvar_CheckRange( in_splitPanel, 0, 2, qtrue );
	CL_Local_ResetPanel();
	Com_Memset( players, 0, sizeof( players ) );
	players[1].active = cl_p;
	players[1].connection = clc_p;
	stateSize = CL_Local_State( NULL, qtrue );
	pristine = malloc( stateSize );
	players[1].state = malloc( stateSize );
	if ( !pristine || !players[1].state ) {
		Com_Error( ERR_FATAL, "Out of memory for split screen" );
	}
	CL_Local_State( pristine, qtrue );
}

#endif
