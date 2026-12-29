/*
===========================================================================
Asking the master servers for the list of servers.

Looking up a master server's address can take many seconds when it is gone, and
the game used to stop for it. By then the menu had given up ("No Response From
Master Server"), whatever the other ones said. Here each is looked up in the
background, from when the game starts, and asked again if it doesn't answer.

A menu waits 5 seconds and then doesn't look anymore, so its clock is slowed down
while there can still be an answer. If there is none it gets the last list there was.

This program is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free Software
Foundation; either version 2 of the License, or (at your option) any later
version.
===========================================================================
*/

#include "client.h"

#ifdef __SWITCH__	// background lookups

#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>
#ifdef __SWITCH__
#include <switch.h>
#endif
#ifdef USE_LOCAL_HEADERS
#	include "SDL.h"
#	include "SDL_thread.h"
#else
#	include <SDL.h>
#	include <SDL_thread.h>
#endif

#define MAX_LOOKUPS			12
#define FAILED_FOR			30000	// ms before one that failed is tried again
#define ASK_AGAIN			1500
#define ASK_TIMES			3
#define WAIT_FOR			20000	// ms at most, for lookups too
#define USE_LAST_AFTER		4000	// ms without an answer
#define LAST_IS_NEW			10000	// ms

typedef enum {
	LOOKUP_UNUSED,
	LOOKUP_BUSY,
	LOOKUP_FOUND,
	LOOKUP_FAILED
} lookupState_t;

typedef struct {
	char			host[MAX_CVAR_VALUE_STRING];
	SDL_Thread		*thread;
	SDL_atomic_t	state;
	SDL_atomic_t	cancel;			// libnx's handle for it
	byte			ip[4];
	int				started, took;

	// what is to be sent to it
	char			command[256];
	int				port;
	int				asked, askTime;	// times, and when last
	qboolean		waiting;		// for an answer
	int				servers;		// in its answers
} lookup_t;

static lookup_t	lookups[MAX_LOOKUPS];

static struct {
	qboolean	active;			// a menu is waiting for a list
	int			time;
	int			held;			// how far the menu's clock is behind
	int			lastClock;
	char		command[256];

	// the last list, kept when changing to another game
	char		lastCommand[256];
	int			lastTime, numLast;
	netadr_t	last[MAX_GLOBAL_SERVERS];
} request;

static qboolean CL_Masters_Waiting( void ) {
	int		i;

	for ( i = 0; i < MAX_LOOKUPS; i++ ) {
		if ( lookups[i].waiting ) {
			return qtrue;
		}
	}
	return qfalse;
}

static void CL_Masters_UseLast( void ) {
	int		i;

	for ( i = 0; i < request.numLast; i++ ) {
		CL_InitServerInfo( &cls.globalServers[i], &request.last[i] );
	}
	cls.numglobalservers = request.numLast;
	cls.numGlobalServerAddresses = 0;
	request.active = qfalse;
}

/*
=================
CL_Masters_MenuTime

What time it is for the menus
=================
*/
int CL_Masters_MenuTime( void ) {
	const int	passed = cls.realtime - request.lastClock;

	request.lastClock = cls.realtime;
	if ( passed < 0 || request.held > cls.realtime ) {
		request.held = 0;		// it was started again
	} else if ( request.active && cls.numglobalservers == -1 && passed > 1 && CL_Masters_Waiting() ) {
		request.held += passed - 1;
	}
	return cls.realtime - request.held;
}

// runs in its own thread
static int CL_LookupThread( void *arg ) {
	lookup_t		*l = arg;
	struct addrinfo	hint, *found = NULL;
	int				state = LOOKUP_FAILED;

#ifdef __SWITCH__
	SDL_AtomicSet( &l->cancel, (int)resolverGetCancelHandle() );
#endif
	memset( &hint, 0, sizeof( hint ) );
	hint.ai_family = AF_INET;
	hint.ai_socktype = SOCK_DGRAM;
	if ( !getaddrinfo( l->host, NULL, &hint, &found ) && found ) {
		memcpy( l->ip, &( (struct sockaddr_in *)found->ai_addr )->sin_addr, 4 );
		state = LOOKUP_FOUND;
	}
	if ( found ) {
		freeaddrinfo( found );
	}
	SDL_AtomicSet( &l->state, state );
	return 0;
}

// "host" or "host:port"
static lookup_t *CL_Lookup( const char *address ) {
	char		host[MAX_CVAR_VALUE_STRING], *colon;
	lookup_t	*l = NULL;
	int			i, port = PORT_MASTER;

	Q_strncpyz( host, address, sizeof( host ) );
	colon = strchr( host, ':' );
	if ( colon ) {
		*colon = '\0';
		port = atoi( colon + 1 );
	}

	for ( i = 0; i < MAX_LOOKUPS; i++ ) {
		if ( SDL_AtomicGet( &lookups[i].state ) == LOOKUP_UNUSED ) {
			if ( !l ) {
				l = &lookups[i];
			}
		} else if ( !Q_stricmp( lookups[i].host, host ) ) {
			l = &lookups[i];
			break;
		}
	}
	if ( !l ) {
		return NULL;
	}
	l->port = port;

	switch ( SDL_AtomicGet( &l->state ) ) {
	case LOOKUP_BUSY:
	case LOOKUP_FOUND:
		return l;
	case LOOKUP_FAILED:
		if ( Sys_Milliseconds() - l->started < FAILED_FOR ) {
			return l;
		}
		break;
	default:
		break;
	}

	if ( l->thread ) {
		SDL_WaitThread( l->thread, NULL );		// it's done
	}
	Q_strncpyz( l->host, host, sizeof( l->host ) );
	l->started = Sys_Milliseconds();
	l->took = -1;
	SDL_AtomicSet( &l->cancel, 0 );
	SDL_AtomicSet( &l->state, LOOKUP_BUSY );
	l->thread = SDL_CreateThread( CL_LookupThread, "lookup", l );
	if ( !l->thread ) {
		SDL_AtomicSet( &l->state, LOOKUP_FAILED );
	}
	return l;
}

static const char *CL_MasterName( int number ) {
	return Cvar_VariableString( va( "sv_master%i", number ) );
}

/*
=================
CL_Masters_Request

The rest of "globalservers <master, 0 for all> <protocol> [keywords]"
=================
*/
void CL_Masters_Request( int master, const char *protocol, const char *keywords ) {
	int			i, count = 0;

	NET_CheckSocket();

	for ( i = 0; i < MAX_LOOKUPS; i++ ) {
		lookups[i].waiting = qfalse;
	}
	request.active = qfalse;
	Com_sprintf( request.command, sizeof( request.command ), "%i %s %s", master, protocol, keywords );

	// CPMA asks again at once for as long as the list is empty, several times a second.
	// Master servers don't answer someone who does that
	if ( request.lastTime && Sys_Milliseconds() - request.lastTime < LAST_IS_NEW
		&& !strcmp( request.command, request.lastCommand ) ) {
		cls.pingUpdateSource = AS_GLOBAL;
		CL_Masters_UseLast();
		return;
	}

	for ( i = master ? master : 1; i <= ( master ? master : MAX_MASTER_SERVERS ); i++ ) {
		lookup_t	*l;

		if ( !CL_MasterName( i )[0] || ( l = CL_Lookup( CL_MasterName( i ) ) ) == NULL ) {
			continue;
		}
		if ( !Q_stricmp( com_gamename->string, LEGACY_MASTER_GAMENAME ) ) {
			Com_sprintf( l->command, sizeof( l->command ), "getservers %s", protocol );
		} else {
			Com_sprintf( l->command, sizeof( l->command ), "getservers %s %s", com_gamename->string, protocol );
		}
		if ( keywords[0] ) {
			Q_strcat( l->command, sizeof( l->command ), " " );
			Q_strcat( l->command, sizeof( l->command ), keywords );
		}
		l->waiting = qtrue;
		l->asked = l->servers = 0;
		count++;
	}
	if ( !count ) {
		Com_Printf( "No master server address given.\n" );
		return;
	}

	// -1 is for "no response"
	cls.numglobalservers = -1;
	cls.pingUpdateSource = AS_GLOBAL;
	request.active = qtrue;
	request.time = Sys_Milliseconds();
	CL_Masters_Frame();
}

void CL_Masters_Frame( void ) {
	const int	now = Sys_Milliseconds();
	int			i;

	for ( i = 0; i < MAX_LOOKUPS; i++ ) {
		lookup_t	*l = &lookups[i];
		const int	state = SDL_AtomicGet( &l->state );
		netadr_t	to;

		if ( state != LOOKUP_FOUND && state != LOOKUP_FAILED ) {
			continue;
		}
		if ( l->took < 0 ) {
			l->took = now - l->started;
		}
		if ( !l->waiting ) {
			continue;
		}
		if ( state == LOOKUP_FAILED ) {
			Com_Printf( "Couldn't find the address of master server %s\n", l->host );
			l->waiting = qfalse;
			continue;
		}
		if ( l->asked && now - l->askTime < ASK_AGAIN ) {
			continue;
		}
		if ( l->asked == ASK_TIMES ) {
			Com_Printf( "No answer from master server %s\n", l->host );
			l->waiting = qfalse;
			continue;
		}

		Com_Memset( &to, 0, sizeof( to ) );
		to.type = NA_IP;
		Com_Memcpy( to.ip, l->ip, 4 );
		to.port = BigShort( l->port );
		if ( !l->asked ) {
			Com_Printf( "Requesting servers from %s (%s)...\n", l->host, NET_AdrToStringwPort( to ) );
		}
		NET_OutOfBandPrint( NS_SERVER, to, "%s", l->command );
		l->asked++;
		l->askTime = now;
	}

	if ( request.active && cls.numglobalservers == -1 ) {
		if ( request.numLast && !strcmp( request.command, request.lastCommand )
			&& ( now - request.time > USE_LAST_AFTER || !CL_Masters_Waiting() ) ) {
			// (what still comes is added to it)
			Com_Printf( "No answer yet: using the last list of %i servers\n", request.numLast );
			CL_Masters_UseLast();
		} else if ( now - request.time > WAIT_FOR ) {
			request.active = qfalse;
		}
	}
}

// a list has come
void CL_Masters_Answer( const netadr_t *from, int servers ) {
	int		i;

	for ( i = 0; i < MAX_LOOKUPS; i++ ) {
		if ( SDL_AtomicGet( &lookups[i].state ) == LOOKUP_FOUND && from->type == NA_IP
			&& !memcmp( from->ip, lookups[i].ip, 4 ) ) {
			lookups[i].waiting = qfalse;
			lookups[i].servers += servers;
		}
	}

	request.numLast = Com_Clamp( 0, MAX_GLOBAL_SERVERS, cls.numglobalservers );
	for ( i = 0; i < request.numLast; i++ ) {
		request.last[i] = cls.globalServers[i].adr;
	}
	Q_strncpyz( request.lastCommand, request.command, sizeof( request.lastCommand ) );
	request.lastTime = Sys_Milliseconds();
}

// what is known, for when it doesn't work
static void CL_Masters_f( void ) {
	int		i;

	NET_CheckSocket();
	Com_Printf( "Network socket: %s\n", NET_SocketText() );
	for ( i = 1; i <= MAX_MASTER_SERVERS; i++ ) {
		const lookup_t	*l;

		if ( !CL_MasterName( i )[0] || ( l = CL_Lookup( CL_MasterName( i ) ) ) == NULL ) {
			continue;
		}
		switch ( SDL_AtomicGet( (SDL_atomic_t *)&l->state ) ) {
		case LOOKUP_FOUND:
			Com_Printf( "%i. %s: %i.%i.%i.%i (%i ms), asked %i times, %i servers\n", i, l->host,
				l->ip[0], l->ip[1], l->ip[2], l->ip[3], MAX( l->took, 0 ), l->asked, l->servers );
			break;
		case LOOKUP_BUSY:
			Com_Printf( "%i. %s: looking for its address, %i ms so far\n", i, l->host,
				Sys_Milliseconds() - l->started );
			break;
		default:
			Com_Printf( "%i. %s: address not found (%i ms)\n", i, l->host, MAX( l->took, 0 ) );
			break;
		}
	}
}

void CL_Masters_Init( void ) {
	int		i;

	Cmd_AddCommand( "nx_masters", CL_Masters_f );
	for ( i = 1; i <= MAX_MASTER_SERVERS; i++ ) {
		if ( CL_MasterName( i )[0] ) {
			CL_Lookup( CL_MasterName( i ) );
		}
	}
}

// they can't be left running when the game closes
void CL_Masters_Shutdown( qboolean quit ) {
	int		i;

	Cmd_RemoveCommand( "nx_masters" );
	for ( i = 0; i < MAX_LOOKUPS; i++ ) {
		lookups[i].waiting = qfalse;
	}
	for ( i = 0; quit && i < MAX_LOOKUPS; i++ ) {
		lookup_t	*l = &lookups[i];

		if ( !l->thread ) {
			continue;
		}
#ifdef __SWITCH__
		while ( SDL_AtomicGet( &l->state ) == LOOKUP_BUSY ) {
			if ( SDL_AtomicGet( &l->cancel ) ) {
				resolverCancel( (u32)SDL_AtomicGet( &l->cancel ) );
			}
			SDL_Delay( 20 );
		}
#endif
		SDL_WaitThread( l->thread, NULL );
		l->thread = NULL;
		SDL_AtomicSet( &l->state, LOOKUP_UNUSED );
	}
}

#endif
