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

#include "client.h"

#include "../botlib/botlib.h"

extern	botlib_export_t	*botlib_export;

vm_t *uivm;

/*
====================
GetClientState
====================
*/
static void GetClientState( uiClientState_t *state ) {
	state->connectPacketCount = clc.connectPacketCount;
	state->connState = clc.state;
	Q_strncpyz( state->servername, clc.servername, sizeof( state->servername ) );
	Q_strncpyz( state->updateInfoString, cls.updateInfoString, sizeof( state->updateInfoString ) );
	Q_strncpyz( state->messageString, clc.serverMessage, sizeof( state->messageString ) );
	state->clientNum = cl.snap.ps.clientNum;
}

/*
====================
LAN_LoadCachedServers
====================
*/
void LAN_LoadCachedServers( void ) {
	int size;
	fileHandle_t fileIn;
	cls.numglobalservers = cls.numfavoriteservers = 0;
	cls.numGlobalServerAddresses = 0;
	if (FS_SV_FOpenFileRead("servercache.dat", &fileIn)) {
		FS_Read(&cls.numglobalservers, sizeof(int), fileIn);
		FS_Read(&cls.numfavoriteservers, sizeof(int), fileIn);
		FS_Read(&size, sizeof(int), fileIn);
		if (size == sizeof(cls.globalServers) + sizeof(cls.favoriteServers)) {
			FS_Read(&cls.globalServers, sizeof(cls.globalServers), fileIn);
			FS_Read(&cls.favoriteServers, sizeof(cls.favoriteServers), fileIn);
		} else {
			cls.numglobalservers = cls.numfavoriteservers = 0;
			cls.numGlobalServerAddresses = 0;
		}
		FS_FCloseFile(fileIn);
	}
}

/*
====================
LAN_SaveServersToCache
====================
*/
void LAN_SaveServersToCache( void ) {
	int size;
	fileHandle_t fileOut = FS_SV_FOpenFileWrite("servercache.dat");
	FS_Write(&cls.numglobalservers, sizeof(int), fileOut);
	FS_Write(&cls.numfavoriteservers, sizeof(int), fileOut);
	size = sizeof(cls.globalServers) + sizeof(cls.favoriteServers);
	FS_Write(&size, sizeof(int), fileOut);
	FS_Write(&cls.globalServers, sizeof(cls.globalServers), fileOut);
	FS_Write(&cls.favoriteServers, sizeof(cls.favoriteServers), fileOut);
	FS_FCloseFile(fileOut);
}


/*
====================
LAN_ResetPings
====================
*/
static void LAN_ResetPings(int source) {
	int count,i;
	serverInfo_t *servers = NULL;
	count = 0;

	switch (source) {
		case AS_LOCAL :
			servers = &cls.localServers[0];
			count = MAX_OTHER_SERVERS;
			break;
		case AS_MPLAYER:
		case AS_GLOBAL :
			servers = &cls.globalServers[0];
			count = MAX_GLOBAL_SERVERS;
			break;
		case AS_FAVORITES :
			servers = &cls.favoriteServers[0];
			count = MAX_OTHER_SERVERS;
			break;
	}
	if (servers) {
		for (i = 0; i < count; i++) {
			servers[i].ping = -1;
		}
	}
}

/*
====================
LAN_AddServer
====================
*/
static int LAN_AddServer(int source, const char *name, const char *address) {
	int max, *count, i;
	netadr_t adr;
	serverInfo_t *servers = NULL;
	max = MAX_OTHER_SERVERS;
	count = NULL;

	switch (source) {
		case AS_LOCAL :
			count = &cls.numlocalservers;
			servers = &cls.localServers[0];
			break;
		case AS_MPLAYER:
		case AS_GLOBAL :
			max = MAX_GLOBAL_SERVERS;
			count = &cls.numglobalservers;
			servers = &cls.globalServers[0];
			break;
		case AS_FAVORITES :
			count = &cls.numfavoriteservers;
			servers = &cls.favoriteServers[0];
			break;
	}
	if (servers && *count < max) {
		NET_StringToAdr( address, &adr, NA_UNSPEC );
		for ( i = 0; i < *count; i++ ) {
			if (NET_CompareAdr(servers[i].adr, adr)) {
				break;
			}
		}
		if (i >= *count) {
			servers[*count].adr = adr;
			name += CL_Icons_Skip( name );
			Q_strncpyz(servers[*count].hostName, name, sizeof(servers[*count].hostName));
			servers[*count].visible = qtrue;
			(*count)++;
			return 1;
		}
		return 0;
	}
	return -1;
}

/*
====================
LAN_RemoveServer
====================
*/
static void LAN_RemoveServer(int source, const char *addr) {
	int *count, i;
	serverInfo_t *servers = NULL;
	count = NULL;
	switch (source) {
		case AS_LOCAL :
			count = &cls.numlocalservers;
			servers = &cls.localServers[0];
			break;
		case AS_MPLAYER:
		case AS_GLOBAL :
			count = &cls.numglobalservers;
			servers = &cls.globalServers[0];
			break;
		case AS_FAVORITES :
			count = &cls.numfavoriteservers;
			servers = &cls.favoriteServers[0];
			break;
	}
	if (servers) {
		netadr_t comp;
		NET_StringToAdr( addr, &comp, NA_UNSPEC );
		for (i = 0; i < *count; i++) {
			if (NET_CompareAdr( comp, servers[i].adr)) {
				int j = i;
				while (j < *count - 1) {
					Com_Memcpy(&servers[j], &servers[j+1], sizeof(servers[j]));
					j++;
				}
				(*count)--;
				break;
			}
		}
	}
}


/*
====================
LAN_GetServerCount
====================
*/
static int LAN_GetServerCount( int source ) {
	switch (source) {
		case AS_LOCAL :
			return cls.numlocalservers;
			break;
		case AS_MPLAYER:
		case AS_GLOBAL :
			return cls.numglobalservers;
			break;
		case AS_FAVORITES :
			return cls.numfavoriteservers;
			break;
	}
	return 0;
}

/*
====================
LAN_GetLocalServerAddressString
====================
*/
static void LAN_GetServerAddressString( int source, int n, char *buf, int buflen ) {
	switch (source) {
		case AS_LOCAL :
			if (n >= 0 && n < MAX_OTHER_SERVERS) {
				Q_strncpyz(buf, NET_AdrToStringwPort( cls.localServers[n].adr) , buflen );
				return;
			}
			break;
		case AS_MPLAYER:
		case AS_GLOBAL :
			if (n >= 0 && n < MAX_GLOBAL_SERVERS) {
				Q_strncpyz(buf, NET_AdrToStringwPort( cls.globalServers[n].adr) , buflen );
				return;
			}
			break;
		case AS_FAVORITES :
			if (n >= 0 && n < MAX_OTHER_SERVERS) {
				Q_strncpyz(buf, NET_AdrToStringwPort( cls.favoriteServers[n].adr) , buflen );
				return;
			}
			break;
	}
	buf[0] = '\0';
}

/*
====================
LAN_GetServerInfo
====================
*/
static void LAN_GetServerInfo( int source, int n, char *buf, int buflen ) {
	char info[MAX_STRING_CHARS];
	serverInfo_t *server = NULL;
	info[0] = '\0';
	switch (source) {
		case AS_LOCAL :
			if (n >= 0 && n < MAX_OTHER_SERVERS) {
				server = &cls.localServers[n];
			}
			break;
		case AS_MPLAYER:
		case AS_GLOBAL :
			if (n >= 0 && n < MAX_GLOBAL_SERVERS) {
				server = &cls.globalServers[n];
			}
			break;
		case AS_FAVORITES :
			if (n >= 0 && n < MAX_OTHER_SERVERS) {
				server = &cls.favoriteServers[n];
			}
			break;
	}
	if (server && buf) {
		buf[0] = '\0';
		Info_SetValueForKey( info, "hostname", CL_Icons_ServerName( server->hostName,
			server->ping > 0 && server->voip, server->ping > 0 && server->controllerOnly ) );
		if ( server->ping > 0 && server->controllerOnly ) {
			Info_SetValueForKey( info, "sv_controllerOnly", "1" );
		}
		Info_SetValueForKey( info, "mapname", server->mapName);
		Info_SetValueForKey( info, "clients", va("%i",server->clients));
		Info_SetValueForKey( info, "sv_maxclients", va("%i",server->maxClients));
		Info_SetValueForKey( info, "ping", va("%i",server->ping));
		Info_SetValueForKey( info, "minping", va("%i",server->minPing));
		Info_SetValueForKey( info, "maxping", va("%i",server->maxPing));
		Info_SetValueForKey( info, "game", server->game);
		Info_SetValueForKey( info, "gametype", va("%i",server->gameType));
		Info_SetValueForKey( info, "nettype", va("%i",server->netType));
		Info_SetValueForKey( info, "addr", NET_AdrToStringwPort(server->adr));
		Info_SetValueForKey( info, "punkbuster", va("%i", server->punkbuster));
		Info_SetValueForKey( info, "g_needpass", va("%i", server->g_needpass));
		Info_SetValueForKey( info, "g_humanplayers", va("%i", server->g_humanplayers));
		Q_strncpyz(buf, info, buflen);
	} else {
		if (buf) {
			buf[0] = '\0';
		}
	}
}

/*
====================
LAN_GetServerPing
====================
*/
static int LAN_GetServerPing( int source, int n ) {
	serverInfo_t *server = NULL;
	switch (source) {
		case AS_LOCAL :
			if (n >= 0 && n < MAX_OTHER_SERVERS) {
				server = &cls.localServers[n];
			}
			break;
		case AS_MPLAYER:
		case AS_GLOBAL :
			if (n >= 0 && n < MAX_GLOBAL_SERVERS) {
				server = &cls.globalServers[n];
			}
			break;
		case AS_FAVORITES :
			if (n >= 0 && n < MAX_OTHER_SERVERS) {
				server = &cls.favoriteServers[n];
			}
			break;
	}
	if (server) {
		return server->ping;
	}
	return -1;
}

/*
====================
LAN_GetServerPtr
====================
*/
static serverInfo_t *LAN_GetServerPtr( int source, int n ) {
	switch (source) {
		case AS_LOCAL :
			if (n >= 0 && n < MAX_OTHER_SERVERS) {
				return &cls.localServers[n];
			}
			break;
		case AS_MPLAYER:
		case AS_GLOBAL :
			if (n >= 0 && n < MAX_GLOBAL_SERVERS) {
				return &cls.globalServers[n];
			}
			break;
		case AS_FAVORITES :
			if (n >= 0 && n < MAX_OTHER_SERVERS) {
				return &cls.favoriteServers[n];
			}
			break;
	}
	return NULL;
}

/*
====================
LAN_CompareServers
====================
*/
static int LAN_CompareServers( int source, int sortKey, int sortDir, int s1, int s2 ) {
	int res;
	serverInfo_t *server1, *server2;
	int clients1, clients2;

	server1 = LAN_GetServerPtr(source, s1);
	server2 = LAN_GetServerPtr(source, s2);
	if (!server1 || !server2) {
		return 0;
	}

	res = 0;
	switch( sortKey ) {
		case SORT_HOST:
			res = Q_stricmp( server1->hostName, server2->hostName );
			break;

		case SORT_MAP:
			res = Q_stricmp( server1->mapName, server2->mapName );
			break;
		case SORT_CLIENTS:
			// sub sort by max clients
			if ( server1->clients == server2->clients ) {
				clients1 = server1->maxClients;
				clients2 = server2->maxClients;
			} else {
				clients1 = server1->clients;
				clients2 = server2->clients;
			}

			if (clients1 < clients2) {
				res = -1;
			}
			else if (clients1 > clients2) {
				res = 1;
			}
			else {
				res = 0;
			}
			break;
		case SORT_GAME:
			if (server1->gameType < server2->gameType) {
				res = -1;
			}
			else if (server1->gameType > server2->gameType) {
				res = 1;
			}
			else {
				res = 0;
			}
			break;
		case SORT_PING:
			if (server1->ping < server2->ping) {
				res = -1;
			}
			else if (server1->ping > server2->ping) {
				res = 1;
			}
			else {
				res = 0;
			}
			break;
	}

	if (sortDir) {
		if (res < 0)
			return 1;
		if (res > 0)
			return -1;
		return 0;
	}
	return res;
}

/*
====================
LAN_GetPingQueueCount
====================
*/
static int LAN_GetPingQueueCount( void ) {
	return (CL_GetPingQueueCount());
}

/*
====================
LAN_ClearPing
====================
*/
static void LAN_ClearPing( int n ) {
	CL_ClearPing( n );
}

static qboolean CL_ControllerServersOnly( void ) {
	return Cvar_VariableIntegerValue( "ui_browserControllerOnly" ) != 0;
}

static qboolean CL_VoiceServersOnly( void ) {
	return Cvar_VariableIntegerValue( "ui_browserVoiceOnly" ) != 0;
}

/*
====================
LAN_GetPing
====================
*/
static void LAN_GetPing( int n, char *buf, int buflen, int *pingtime ) {
	CL_GetPing( n, buf, buflen, pingtime );

#ifdef __SWITCH__	// mod menus
	// Quake 3 style mod menus discard slow servers.
	if ( *pingtime > 0 && FS_ModMenus() && ( CL_VoiceServersOnly() || CL_ControllerServersOnly() ) ) {
		char	info[MAX_INFO_STRING];

		CL_GetPingInfo( n, info, sizeof( info ) );
		if ( info[0] && ( ( CL_VoiceServersOnly() && !*Info_ValueForKey( info, "voip" ) )
			|| ( CL_ControllerServersOnly() && !atoi( Info_ValueForKey( info, "sv_controllerOnly" ) ) ) ) ) {
			*pingtime = 99999;
		}
	}
#endif
}

/*
====================
LAN_GetPingInfo
====================
*/
static void LAN_GetPingInfo( int n, char *buf, int buflen ) {
	CL_GetPingInfo( n, buf, buflen );
}

/*
====================
LAN_MarkServerVisible
====================
*/
static void LAN_MarkServerVisible(int source, int n, qboolean visible ) {
	if (n == -1) {
		int count = MAX_OTHER_SERVERS;
		serverInfo_t *server = NULL;
		switch (source) {
			case AS_LOCAL :
				server = &cls.localServers[0];
				break;
			case AS_MPLAYER:
			case AS_GLOBAL :
				server = &cls.globalServers[0];
				count = MAX_GLOBAL_SERVERS;
				break;
			case AS_FAVORITES :
				server = &cls.favoriteServers[0];
				break;
		}
		if (server) {
			for (n = 0; n < count; n++) {
				server[n].visible = visible;
			}
		}

	} else {
		switch (source) {
			case AS_LOCAL :
				if (n >= 0 && n < MAX_OTHER_SERVERS) {
					cls.localServers[n].visible = visible;
				}
				break;
			case AS_MPLAYER:
			case AS_GLOBAL :
				if (n >= 0 && n < MAX_GLOBAL_SERVERS) {
					cls.globalServers[n].visible = visible;
				}
				break;
			case AS_FAVORITES :
				if (n >= 0 && n < MAX_OTHER_SERVERS) {
					cls.favoriteServers[n].visible = visible;
				}
				break;
		}
	}
}


/*
=======================
LAN_ServerMatchesFilters

and has answered
=======================
*/
static qboolean LAN_ServerMatchesFilters( int source, int n ) {
	const serverInfo_t	*server = NULL;

	switch ( source ) {
		case AS_LOCAL:
			if ( n >= 0 && n < MAX_OTHER_SERVERS ) {
				server = &cls.localServers[n];
			}
			break;
		case AS_MPLAYER:
		case AS_GLOBAL:
			if ( n >= 0 && n < MAX_GLOBAL_SERVERS ) {
				server = &cls.globalServers[n];
			}
			break;
		case AS_FAVORITES:
			if ( n >= 0 && n < MAX_OTHER_SERVERS ) {
				server = &cls.favoriteServers[n];
			}
			break;
	}
	return server && server->ping > 0 && ( !CL_VoiceServersOnly() || server->voip )
		&& ( !CL_ControllerServersOnly() || server->controllerOnly );
}

/*
=======================
LAN_ServerIsVisible
=======================
*/
static int LAN_ServerIsVisible(int source, int n ) {
	// Team Arena and Urban Terror skip servers outside the selected filters.
	if ( ( CL_VoiceServersOnly() || CL_ControllerServersOnly() ) && !LAN_ServerMatchesFilters( source, n ) ) {
		return qfalse;
	}
	switch (source) {
		case AS_LOCAL :
			if (n >= 0 && n < MAX_OTHER_SERVERS) {
				return cls.localServers[n].visible;
			}
			break;
		case AS_MPLAYER:
		case AS_GLOBAL :
			if (n >= 0 && n < MAX_GLOBAL_SERVERS) {
				return cls.globalServers[n].visible;
			}
			break;
		case AS_FAVORITES :
			if (n >= 0 && n < MAX_OTHER_SERVERS) {
				return cls.favoriteServers[n].visible;
			}
			break;
	}
	return qfalse;
}

/*
=======================
LAN_UpdateVisiblePings
=======================
*/
qboolean LAN_UpdateVisiblePings(int source ) {
	return CL_UpdateVisiblePings_f(source);
}

#ifdef __SWITCH__	// mod menus
// Snapshot at UI startup. Never scan the SD card or open a path supplied
// by a server while polling a status request.
static char browserMods[32768];
static int browserModCount = -1;
static qboolean browserModsComplete;

static void LAN_IndexMods( void ) {
	const char *p = browserMods;
	int i;

	if ( browserModCount >= 0 )
		return;
	browserModCount = FS_GetModList( browserMods, sizeof( browserMods ) );
	for ( i = 0; i < browserModCount * 2; i++ )
		p += strlen( p ) + 1;
	// FS_GetModList stops if the next name/description pair won't fit.
	browserModsComplete = sizeof( browserMods ) - (p - browserMods) > 2 * MAX_OSPATH + 4;
}

static const char *LAN_ModData( const char *dir, qboolean explicitDir ) {
	const char *p = browserMods;
	int i;

	if ( !*dir || strlen( dir ) >= MAX_QPATH || strpbrk( dir, "/:^" ) || dir[0] == '.' )
		return "Unknown";
	if ( !Q_stricmp( dir, FS_GetCurrentGameDir() ) || !Q_stricmp( dir, com_basegame->string ) )
		return "Active (version unchecked)";
	for ( i = 0; i < browserModCount; i++ ) {
		if ( !Q_stricmp( dir, p ) )
			return "Installed (version unchecked)";
		p += strlen( p ) + 1;
		p += strlen( p ) + 1;
	}
	return explicitDir && browserModsComplete ? "Not installed" : "Unknown";
}

static float LAN_Limit( const char *info, const char *key, float fallback, float min, float max ) {
	const char *s = Info_ValueForKey( info, key );
	return Com_Clamp( min, max, *s ? atof( s ) : fallback );
}

// Match CL_AimAssist and CL_AimAssistCap for a joining player. Off is
// always available. Older servers may only advertise the Classic strength.
static void LAN_AimRules( const char *info, char *rows, int size ) {
	const char *s = Info_ValueForKey( info, "sv_aimAssist" );
	qboolean known = *s != 0;
	float mode = known ? atof( s ) : 1;
	float strength = LAN_Limit( info, "sv_aimAssistStrength", .5f, 0, 1 );
	float angle = LAN_Limit( info, "sv_aimAssistAngle", 15, 0, 45 );
	float slow = LAN_Limit( info, "sv_aimAssistSlowdown", .5f, 0, .9f );
	float follow = LAN_Limit( info, "sv_aimAssistFollow", .6f, 0, 1 );
	float bubble = LAN_Limit( info, "sv_aimAssistBubble", 1, .5f, 2 );
	float range = LAN_Limit( info, "sv_aimAssistRange", 1550, 128, 4096 );
	qboolean weaker = LAN_Limit( info, "sv_aimAssistAllowWeaker", 1, -1, 1 ) != 0;

	if ( mode <= 0 || ( !strength && !*Info_ValueForKey( info, "sv_aimAssistSlowdown" ) ) ) {
		Q_strcat( rows, size, "\\Aim assist\\Off only" );
		return;
	}
	Q_strcat( rows, size, "\\Aim assist\\" );
	Q_strcat( rows, size, !known ? "Unspecified (limits below)" :
		mode >= 2 ? "Off / Zoom only" : weaker ? "Off / Always / Zoom only" : "Off / Always" );
	Q_strcat( rows, size, va( "\\Limits\\%s, range %g", weaker ? "Maximums" : "Fixed when on", range ) );
	Q_strcat( rows, size, "\\Classic\\" );
	Q_strcat( rows, size, strength && angle ? va( "Strength %g, angle %g deg", strength, angle ) : "Disabled" );
	Q_strcat( rows, size, "\\CoD\\" );
	Q_strcat( rows, size, slow || follow ? va( "Slow %g, follow %g, bubble %g", slow, follow, bubble ) : "Disabled" );
}

// Fixed-width fields avoid partial numbers, signs and integer overflow.
static qboolean LAN_ReadHex( const char **p, int digits, unsigned int *out ) {
	unsigned int n = 0;
	while ( digits-- ) {
		char c = **p;
		if ( c >= '0' && c <= '9' )
			n = n * 16 + c - '0';
		else if ( c >= 'a' && c <= 'f' )
			n = n * 16 + c - 'a' + 10;
		else
			return qfalse;
		(*p)++;
	}
	*out = n;
	return qtrue;
}

static const char *LAN_DownloadPolicy( const char *info ) {
	const char *s = Info_ValueForKey( info, "sv_allowDownload" );
	int client = cl_allowDownload->integer, server;

	if ( !*s || strspn( s, "0123456789" ) != strlen( s ) || strlen( s ) > 9 )
		return client & DLF_ENABLE ? "Server policy unknown" : "Client off, server unknown";
	server = atoi( s );
	if ( !(server & DLF_ENABLE) )
		return "Disabled by server";
	if ( !(client & DLF_ENABLE) )
		return "Disabled by client";
	if ( !((client | server) & DLF_NO_UDP) )
		return "Enabled";
#ifdef USE_CURL
	if ( !((client | server) & DLF_NO_REDIRECT) && *Info_ValueForKey( info, "sv_dlURL" ) )
		return "Redirect only";
#endif
	return "No shared download method";
}

static void LAN_DownloadRows( const char *info, char *rows, int size ) {
	char total[32] = "Unknown", download[32] = "Unknown";
	const char *dir = Info_ValueForKey( info, "fs_game" );
	qboolean indexed = *dir && !Q_stricmp( dir, FS_GetCurrentGameDir() );
	const char *p = Info_ValueForKey( info, "nxPaks" );
	unsigned int count, checksum, bytes;
	unsigned long long sum = 0, missing = 0;
	qboolean manual = qfalse;

	if ( !*p ) {
		// A full list did not fit. A total alone cannot prove a match.
		p = Info_ValueForKey( info, "nxTotal" );
		if ( *p && *p != '0' && strlen( p ) <= 18 && strspn( p, "0123456789" ) == strlen( p ) )
			Com_sprintf( total, sizeof( total ), "%s B", p );
	} else if ( LAN_ReadHex( &p, 2, &count ) && count <= 31 && strlen( p ) == count * 16 ) {
		while ( count ) {
			if ( !LAN_ReadHex( &p, 8, &checksum ) || !LAN_ReadHex( &p, 8, &bytes ) || !(bytes & 0x7fffffffu) )
				break;
			sum += bytes & 0x7fffffffu;
			if ( !FS_StatusHasPak( checksum ) ) {
				if ( bytes & 0x80000000u )
					manual = qtrue;
				else
					missing += bytes;
			}
			count--;
		}
		if ( !count ) {
			Com_sprintf( total, sizeof( total ), "%llu B", sum );
			if ( !sum || indexed ) {
				Com_sprintf( download, sizeof( download ), "%llu B", missing );
				if ( manual && !missing )
					Q_strncpyz( download, "Manual install required", sizeof( download ) );
				else if ( manual )
					Q_strcat( download, sizeof( download ), " + manual install" );
			}
		}
	}
	Q_strcat( rows, size, va( "\\Required packages\\%s\\Download needed\\%s\\Downloads\\%s",
		total, download, LAN_DownloadPolicy( info ) ) );
}

static void LAN_StatusDetails( char *status, int size ) {
	char info[MAX_INFO_STRING], rows[MAX_INFO_STRING], dir[MAX_INFO_STRING], version[MAX_INFO_STRING];
	const char *local;
	const char *end = strstr( status, "\\\\" );
	int len;

	// Never interpret a player name as a setting or truncate a player list.
	if ( !end || end - status >= sizeof( info ) || status[0] != '\\' )
		return;
	Q_strncpyz( info, status, end - status + 1 );
	Q_strncpyz( dir, Info_ValueForKey( info, "fs_game" ), sizeof( dir ) );
	if ( !*dir )
		Q_strncpyz( dir, Info_ValueForKey( info, "game" ), sizeof( dir ) );
	local = LAN_ModData( dir, qtrue );
	if ( !*dir ) {
		// A display name is not proof of a missing directory.
		Q_strncpyz( dir, Info_ValueForKey( info, "gamename" ), sizeof( dir ) );
		// UrT 4.3 can fill the settings line before fs_game fits.
		// Match the stock data folder, never infer a package match.
		if ( !Q_stricmp( dir, "q3urt43" ) ) {
			local = LAN_ModData( "q3ut4", qfalse );
			Q_strncpyz( dir, "q3urt43 (stock folder q3ut4)", sizeof( dir ) );
		} else if ( *dir && !strchr( dir, ' ' ) ) {
			local = LAN_ModData( dir, qfalse );
		}
	}
	Q_strncpyz( version, Info_ValueForKey( info, "modversion" ), sizeof( version ) );
	if ( !*version )
		Q_strncpyz( version, Info_ValueForKey( info, "gameversion" ), sizeof( version ) );
	if ( !*version )
		Q_strncpyz( version, Info_ValueForKey( info, "g_version" ), sizeof( version ) );
	if ( !*version )
		Q_strncpyz( version, Info_ValueForKey( info, "g_modversion" ), sizeof( version ) );
	if ( !*version && !Q_stricmp( dir, "defrag" ) ) {
		const char *df = Info_ValueForKey( info, "defrag_vers" );
		if ( strlen( df ) == 5 && strspn( df, "0123456789" ) == 5 )
			Com_sprintf( version, sizeof( version ), "%c.%.2s.%.2s", df[0], df + 1, df + 3 );
	}
	// "version" identifies the engine. Keep gamename (often includes
	// the release) intact in the original settings as well.
	Q_CleanStr( dir );
	Q_CleanStr( version );
	Com_sprintf( rows, sizeof( rows ), "\\Required mod\\%.35s\\Local data\\%s\\Mod version\\%.35s",
		*dir ? dir : "Unknown", local, *version ? version : "Unknown" );

	if ( !*version ) {
		char game[MAX_INFO_STRING];
		Q_strncpyz( game, Info_ValueForKey( info, "gamename" ), sizeof( game ) );
		Q_CleanStr( game );
		if ( *game && Q_stricmp( game, dir ) )
			Q_strcat( rows, sizeof( rows ), va( "\\Game name\\%.35s", game ) );
	}
	LAN_AimRules( info, rows, sizeof( rows ) );
	LAN_DownloadRows( info, rows, sizeof( rows ) );
	// Don't show compact transport fields as unreadable settings.
	Info_RemoveKey( info, "nxPaks" );
	Info_RemoveKey( info, "nxTotal" );
	len = strlen( rows );
	if ( len + strlen( info ) + strlen( end ) < size ) {
		memmove( status + len + strlen( info ), end, strlen( end ) + 1 );
		memcpy( status, rows, len );
		memcpy( status + len, info, strlen( info ) );
	}
}
#endif

/*
====================
LAN_GetServerStatus
====================
*/
int LAN_GetServerStatus( char *serverAddress, char *serverStatus, int maxLen ) {
	int ready = CL_ServerStatus( serverAddress, serverStatus, maxLen );
#ifdef __SWITCH__	// mod menus
	if ( ready && serverStatus && maxLen > 0 && strlen( serverStatus ) + 1 < maxLen
		&& ( maxLen > MAX_INFO_STRING || Q_stricmp( FS_GetCurrentGameDir(), "missionpack" ) ) )
		LAN_StatusDetails( serverStatus, maxLen );
#endif
	return ready;
}

/*
====================
CL_GetGlConfig
====================
*/
static void CL_GetGlconfig( glconfig_t *config ) {
	*config = cls.glconfig;
#ifdef __SWITCH__	// display brightness
	// The GL1 backend can adjust the completed frame without a display ramp.
	config->deviceSupportsGamma = qtrue;
#endif
}

/*
====================
CL_GetClipboardData
====================
*/
static void CL_GetClipboardData( char *buf, int buflen ) {
	char	*cbd;

	cbd = Sys_GetClipboardData();

	if ( !cbd ) {
		*buf = 0;
		return;
	}

	Q_strncpyz( buf, cbd, buflen );

	Z_Free( cbd );
}

/*
====================
Key_KeynumToStringBuf
====================
*/
static void Key_KeynumToStringBuf( int keynum, char *buf, int buflen ) {
	Q_strncpyz( buf, Key_KeynumToString( keynum ), buflen );
}

/*
====================
Key_GetBindingBuf
====================
*/
static void Key_GetBindingBuf( int keynum, char *buf, int buflen ) {
	char	*value;

	value = Key_GetBinding( keynum );
	if ( value ) {
		Q_strncpyz( buf, value, buflen );
	}
	else {
		*buf = 0;
	}
}

/*
====================
CLUI_GetCDKey
====================
*/
static void CLUI_GetCDKey( char *buf, int buflen ) {
#ifndef STANDALONE
	const char *gamedir;
	gamedir = Cvar_VariableString( "fs_game" );
	if (UI_usesUniqueCDKey() && gamedir[0] != 0) {
		Com_Memcpy( buf, &cl_cdkey[16], 16);
		buf[16] = 0;
	} else {
		Com_Memcpy( buf, cl_cdkey, 16);
		buf[16] = 0;
	}
	// The CD key screens only take small letters as valid, and a key read from a
	// q3key file, such as Steam's, is in capitals
	Q_strlwr( buf );
#else
	*buf = 0;
#endif
}


/*
====================
CLUI_SetCDKey
====================
*/
#ifndef STANDALONE
static void CLUI_SetCDKey( char *buf ) {
	const char *gamedir;
	gamedir = Cvar_VariableString( "fs_game" );
	if (UI_usesUniqueCDKey() && gamedir[0] != 0) {
		Com_Memcpy( &cl_cdkey[16], buf, 16 );
		cl_cdkey[32] = 0;
		// set the flag so the fle will be written at the next opportunity
		cvar_modifiedFlags |= CVAR_ARCHIVE;
	} else {
		Com_Memcpy( cl_cdkey, buf, 16 );
		// set the flag so the fle will be written at the next opportunity
		cvar_modifiedFlags |= CVAR_ARCHIVE;
	}
}
#endif

/*
====================
GetConfigString
====================
*/
static int GetConfigString(int index, char *buf, int size)
{
	int		offset;

	if (index < 0 || index >= MAX_CONFIGSTRINGS)
		return qfalse;

	offset = cl.gameState.stringOffsets[index];
	if (!offset) {
		if( size ) {
			buf[0] = 0;
		}
		return qfalse;
	}

	Q_strncpyz( buf, cl.gameState.stringData+offset, size);
 
	return qtrue;
}

/*
====================
FloatAsInt
====================
*/
static int FloatAsInt( float f ) {
	floatint_t fi;
	fi.f = f;
	return fi.i;
}

#ifdef __SWITCH__	// mod menus
/*
====================
CLUI_FixMenuToken

In some versions of Urban Terror the X on the screens for picking a sidearm or a
secondary weapon closes the main gear menu, which isn't open, and not its own.
Correcting it as it is read also works on pure servers
====================
*/
static void CLUI_FixMenuToken( int handle, pc_token_t *token ) {
	static qboolean	closing;	// the last word was "close"
	const qboolean	name = closing && !strcmp( token->string, "ingame_ut_select_gear" );
	char			filename[1024], *kind, *end;
	int				line;

	CL_TextBox_Token( token );

	closing = !Q_stricmp( token->string, "close" );
	if ( !name || Q_stricmp( Cvar_VariableString( "fs_game" ), "q3ut4" )
		|| !botlib_export->PC_SourceFileAndLine( handle, filename, &line ) ) {
		return;
	}
	// ui/ingame_select_gear_sidearm.menu has ingame_ut_select_gear_sidearm
	kind = strstr( filename, "ingame_select_gear_" );
	end = kind ? strstr( kind, ".menu" ) : NULL;
	if ( end ) {
		*end = '\0';
		Com_sprintf( token->string, sizeof( token->string ), "ingame_ut_select_gear_%s",
			kind + strlen( "ingame_select_gear_" ) );
	}
}

/*
====================
CLUI_ReadServerMenu, CLUI_ServerFilterToken

Add filters to Urban Terror in free spaces level with "View Empty".
====================
*/
#define MENU_ITEMS	96

typedef struct {
	float	x, y, w, h;
	char	cvar[32];
} menuItem_t;

static struct {
	int			handle;			// of ui/joinserver.menu, or 0
	int			depth;			// of brackets
	int			itemDepth;		// outside the item being read, or -1
	menuItem_t	item;
	qboolean	readCvar;
	int			readRect;		// numbers left to read
	float		sign;
	menuItem_t	items[MENU_ITEMS];
	int			numItems;
	char		text[1024];		// the new items, while they are being given
	char		*next;
} serverMenu;

static void CLUI_OpenMenuFile( const char *filename, int handle ) {
	const char	*name = strstr( filename, "joinserver.menu" );

	if ( handle && name && !Q_stricmp( Cvar_VariableString( "fs_game" ), "q3ut4" ) ) {
		Com_Memset( &serverMenu, 0, sizeof( serverMenu ) );
		serverMenu.handle = handle;
		serverMenu.itemDepth = -1;
	} else if ( handle == serverMenu.handle ) {
		serverMenu.handle = 0;		// numbers are used again
	}
}

static qboolean CLUI_MenuPlaceIsFree( float x, float y, float w, float h ) {
	int		i;

	for ( i = 0; i < serverMenu.numItems; i++ ) {
		const menuItem_t	*item = &serverMenu.items[i];

		// (tall ones are the list and what is behind everything)
		if ( item->h <= 40 && x < item->x + item->w && item->x < x + w && y < item->y + item->h && item->y < y + h ) {
			return qfalse;
		}
	}
	return qtrue;
}

static void CLUI_AddServerFilter( const menuItem_t *empty, const char *name, const char *label, const char *cvar ) {
	const float	w = 90;
	int			i, length;

	for ( i = 0; i < serverMenu.numItems; i++ ) {
		if ( !Q_stricmp( serverMenu.items[i].cvar, cvar ) ) {
			return;
		}
	}
	for ( i = 0; i < serverMenu.numItems; i++ ) {
		const menuItem_t *item = &serverMenu.items[i];
		menuItem_t *slot;

		if ( Q_stricmpn( item->cvar, "ui_browser", 10 ) || !CLUI_MenuPlaceIsFree( item->x, empty->y, w, empty->h - 1 ) ) {
			continue;
		}
		if ( serverMenu.numItems >= MENU_ITEMS ) {
			return;
		}
		slot = &serverMenu.items[serverMenu.numItems++];
		*slot = *empty;
		slot->x = item->x;
		slot->w = w;
		Q_strncpyz( slot->cvar, cvar, sizeof( slot->cvar ) );
		length = strlen( serverMenu.text );
		Com_sprintf( serverMenu.text + length, sizeof( serverMenu.text ) - length,
			"itemDef { name %s type 12 text \"%s:\" "
			"cvar \"%s\" cvarFloatList { \"Any\" 0 \"Only\" 1 } textscale .25 rect %i %i %i %i textalignx 10 textaligny 16 "
			"backcolor 0 0 0 0 forecolor 1 1 1 1 visible 1 "
			"action { uiScript RefreshFilter ; play \"sound/misc/kcaction.wav\" } "
			"mouseEnter { setitemcolor backcolor 1.0 0.55 0.0 1 } mouseExit { setitemcolor backcolor 0 0 0 0 } } ",
			name, label, cvar, (int)slot->x, (int)slot->y, (int)slot->w, (int)slot->h );
		serverMenu.next = serverMenu.text;
		return;
	}
}

static void CLUI_ReadServerMenu( int handle, const pc_token_t *token ) {
	menuItem_t	*item = &serverMenu.item;

	if ( !serverMenu.handle || handle != serverMenu.handle ) {
		return;
	}
	if ( serverMenu.readCvar ) {
		Q_strncpyz( item->cvar, token->string, sizeof( item->cvar ) );
		serverMenu.readCvar = qfalse;
	} else if ( serverMenu.readRect ) {
		if ( token->string[0] == '-' && !token->string[1] ) {
			serverMenu.sign = -1;
			return;
		}
		( &item->x )[4 - serverMenu.readRect] = atof( token->string ) * serverMenu.sign;
		serverMenu.sign = 1;
		serverMenu.readRect--;
	} else if ( token->type != TT_STRING && !strcmp( token->string, "{" ) ) {
		serverMenu.depth++;
	} else if ( token->type != TT_STRING && !strcmp( token->string, "}" ) ) {
		serverMenu.depth--;
		if ( serverMenu.depth == serverMenu.itemDepth ) {
			serverMenu.itemDepth = -1;
			if ( serverMenu.numItems < MENU_ITEMS ) {
				serverMenu.items[serverMenu.numItems++] = *item;
			}
			if ( !Q_stricmp( item->cvar, "ui_browserShowEmpty" ) ) {
				CLUI_AddServerFilter( item, "viewVoice", "Voice", "ui_browserVoiceOnly" );
				CLUI_AddServerFilter( item, "viewController", "Pad", "ui_browserControllerOnly" );
			}
		}
	} else if ( serverMenu.itemDepth < 0 ) {
		if ( !Q_stricmp( token->string, "itemDef" ) ) {
			Com_Memset( item, 0, sizeof( *item ) );
			serverMenu.itemDepth = serverMenu.depth;
		}
	} else if ( serverMenu.depth == serverMenu.itemDepth + 1 ) {
		if ( !Q_stricmp( token->string, "cvar" ) ) {
			serverMenu.readCvar = qtrue;
		} else if ( !Q_stricmp( token->string, "rect" ) ) {
			serverMenu.readRect = 4;
			serverMenu.sign = 1;
		}
	}
}

// the next word of the new item, if it's being given
static qboolean CLUI_ServerFilterToken( int handle, pc_token_t *token ) {
	const char	*word;

	if ( !serverMenu.next || handle != serverMenu.handle ) {
		return qfalse;
	}
	word = COM_Parse( &serverMenu.next );
	if ( !word[0] ) {
		serverMenu.next = NULL;
		return qfalse;
	}
	Com_Memset( token, 0, sizeof( *token ) );
	Q_strncpyz( token->string, word, sizeof( token->string ) );
	token->floatvalue = atof( word );
	token->intvalue = atoi( word );
	token->type = isdigit( (unsigned char)word[0] ) || word[0] == '.' ? TT_NUMBER
		: word[1] ? TT_NAME : TT_PUNCTUATION;
	return qtrue;
}
#endif

/*
====================
CL_UISystemCalls

The ui module is making a system call
====================
*/
intptr_t CL_UISystemCalls( intptr_t *args ) {
	switch( args[0] ) {
	case UI_ERROR:
		Com_Error( ERR_DROP, "%s", (const char*)VMA(1) );
		return 0;

	case UI_PRINT:
		Com_Printf( "%s", (const char*)VMA(1) );
		return 0;

	case UI_MILLISECONDS:
		return Sys_Milliseconds();

	case UI_CVAR_REGISTER:
		Cvar_Register( VMA(1), VMA(2), VMA(3), args[4] ); 
		return 0;

	case UI_CVAR_UPDATE:
		Cvar_Update( VMA(1) );
		return 0;

	case UI_CVAR_SET:
		Cvar_SetSafe( VMA(1), VMA(2) );
		return 0;

	case UI_CVAR_VARIABLEVALUE:
		return FloatAsInt( Cvar_VariableValue( VMA(1) ) );

	case UI_CVAR_VARIABLESTRINGBUFFER:
#ifdef __SWITCH__	// mod menus
		CL_TextBox_CvarRead( VMA(1) );
#endif
		Cvar_VariableStringBuffer( VMA(1), VMA(2), args[3] );
		return 0;

	case UI_CVAR_SETVALUE:
		Cvar_SetValueSafe( VMA(1), VMF(2) );
		return 0;

	case UI_CVAR_RESET:
		Cvar_Reset( VMA(1) );
		return 0;

	case UI_CVAR_CREATE:
		Cvar_Register( NULL, VMA(1), VMA(2), args[3] );
		return 0;

	case UI_CVAR_INFOSTRINGBUFFER:
		Cvar_InfoStringBuffer( args[1], VMA(2), args[3] );
		return 0;

	case UI_ARGC:
		return Cmd_Argc();

	case UI_ARGV:
		Cmd_ArgvBuffer( args[1], VMA(2), args[3] );
		return 0;

	case UI_CMD_EXECUTETEXT:
		if(args[1] == EXEC_NOW
		&& (!strncmp(VMA(2), "snd_restart", 11)
		|| !strncmp(VMA(2), "vid_restart", 11)
		|| !strncmp(VMA(2), "quit", 5)))
		{
			Com_Printf (S_COLOR_YELLOW "turning EXEC_NOW '%.11s' into EXEC_INSERT\n", (const char*)VMA(2));
			args[1] = EXEC_INSERT;
		}
		Cbuf_ExecuteText( args[1], VMA(2) );
		return 0;

	case UI_FS_FOPENFILE:
		return FS_FOpenFileByMode( VMA(1), VMA(2), args[3] );

	case UI_FS_READ:
		FS_Read( VMA(1), args[2], args[3] );
		return 0;

	case UI_FS_WRITE:
		FS_Write( VMA(1), args[2], args[3] );
		return 0;

	case UI_FS_FCLOSEFILE:
		FS_FCloseFile( args[1] );
		return 0;

	case UI_FS_GETFILELIST:
		return FS_GetFileList( VMA(1), VMA(2), VMA(3), args[4] );

	case UI_FS_SEEK:
		return FS_Seek( args[1], args[2], args[3] );
	
	case UI_R_REGISTERMODEL:
		return re.RegisterModel( VMA(1) );

	case UI_R_REGISTERSKIN:
		return re.RegisterSkin( VMA(1) );

	case UI_R_REGISTERSHADERNOMIP:
		return re.RegisterShaderNoMip( VMA(1) );

	case UI_R_CLEARSCENE:
		re.ClearScene();
		return 0;

	case UI_R_ADDREFENTITYTOSCENE:
		re.AddRefEntityToScene( VMA(1) );
		return 0;

	case UI_R_ADDPOLYTOSCENE:
		re.AddPolyToScene( args[1], args[2], VMA(3), 1 );
		return 0;

	case UI_R_ADDLIGHTTOSCENE:
		re.AddLightToScene( VMA(1), VMF(2), VMF(3), VMF(4), VMF(5) );
		return 0;

	case UI_R_RENDERSCENE:
#ifdef __SWITCH__	// split screen
		{
			refdef_t fd = *(refdef_t *)VMA(1);

			CL_Local_Refdef( &fd );
			re.RenderScene( &fd );
		}
#else
		re.RenderScene( VMA(1) );
#endif
		return 0;

	case UI_R_SETCOLOR:
#ifdef __SWITCH__	// mod menus
		CL_TextBox_Color( VMA(1) );
		CL_NxMenu_Color( VMA(1) );
#endif
		re.SetColor( VMA(1) );
		return 0;

	case UI_R_DRAWSTRETCHPIC:
		re.DrawStretchPic( VMF(1), VMF(2), VMF(3), VMF(4), VMF(5), VMF(6), VMF(7), VMF(8), args[9] );
#ifdef __SWITCH__	// mod menus
		if ( CL_Local_Current() == 1 )
			CL_NxMenu_Quad( VMF(1), VMF(2), VMF(3), VMF(4), VMF(5), VMF(6), args[9] );
#endif
		return 0;

  case UI_R_MODELBOUNDS:
		re.ModelBounds( args[1], VMA(2), VMA(3) );
		return 0;

	case UI_UPDATESCREEN:
		SCR_UpdateScreen();
		return 0;

	case UI_CM_LERPTAG:
		re.LerpTag( VMA(1), args[2], args[3], args[4], VMF(5), VMA(6) );
		return 0;

	case UI_S_REGISTERSOUND:
		return S_RegisterSound( VMA(1), args[2] );

	case UI_S_STARTLOCALSOUND:
#ifdef __SWITCH__	// mod menus
		if ( CL_Q3Menu_Sound( args[1], args[2] ) )
			return 0;
#endif
		S_StartLocalSound( args[1], args[2] );
		return 0;

	case UI_KEY_KEYNUMTOSTRINGBUF:
#ifdef __SWITCH__	// mod menus
		args[1] = Key_FromModMenu( args[1] );
#endif
		Key_KeynumToStringBuf( args[1], VMA(2), args[3] );
		return 0;

	case UI_KEY_GETBINDINGBUF:
#ifdef __SWITCH__	// mod menus
		if ( CL_NxMenu_ModMenus() ) {
			Key_ModMenuBinding( args[1], VMA(2), args[3] );
			return 0;
		}
#endif
		Key_GetBindingBuf( args[1], VMA(2), args[3] );
		return 0;

	case UI_KEY_SETBINDING:
#ifdef __SWITCH__	// mod menus
		Key_ModMenuBind( args[1], VMA(2) );
#else
		Key_SetBinding( args[1], VMA(2) );
#endif
#ifdef __SWITCH__	// mod menus
		if ( CL_Local_Current() == 1 )
			CL_NxMenu_Bound();
#endif
		return 0;

	case UI_KEY_ISDOWN:
#ifdef __SWITCH__	// mod menus
		args[1] = Key_FromModMenu( args[1] );
#endif
		return Key_IsDown( args[1] );

	case UI_KEY_GETOVERSTRIKEMODE:
		return Key_GetOverstrikeMode();

	case UI_KEY_SETOVERSTRIKEMODE:
#ifdef __SWITCH__	// mod menus
		if ( CL_TextBox_Overstrike( args[1] ) ) {
			return 0;
		}
#endif
		Key_SetOverstrikeMode( args[1] );
		return 0;

	case UI_KEY_CLEARSTATES:
		Key_ClearStates();
		return 0;

	case UI_KEY_GETCATCHER:
		return Key_GetCatcher();

	case UI_KEY_SETCATCHER:
		// Don't allow the ui module to close the console
		Key_SetCatcher( args[1] | ( Key_GetCatcher( ) & KEYCATCH_CONSOLE ) );
		return 0;

	case UI_GETCLIPBOARDDATA:
		CL_GetClipboardData( VMA(1), args[2] );
		return 0;

	case UI_GETCLIENTSTATE:
		GetClientState( VMA(1) );
		return 0;		

	case UI_GETGLCONFIG:
		CL_GetGlconfig( VMA(1) );
		return 0;

	case UI_GETCONFIGSTRING:
		return GetConfigString( args[1], VMA(2), args[3] );

	case UI_LAN_LOADCACHEDSERVERS:
		LAN_LoadCachedServers();
		return 0;

	case UI_LAN_SAVECACHEDSERVERS:
		LAN_SaveServersToCache();
		return 0;

	case UI_LAN_ADDSERVER:
		return LAN_AddServer(args[1], VMA(2), VMA(3));

	case UI_LAN_REMOVESERVER:
		LAN_RemoveServer(args[1], VMA(2));
		return 0;

	case UI_LAN_GETPINGQUEUECOUNT:
		return LAN_GetPingQueueCount();

	case UI_LAN_CLEARPING:
		LAN_ClearPing( args[1] );
		return 0;

	case UI_LAN_GETPING:
		LAN_GetPing( args[1], VMA(2), args[3], VMA(4) );
		return 0;

	case UI_LAN_GETPINGINFO:
		LAN_GetPingInfo( args[1], VMA(2), args[3] );
		return 0;

	case UI_LAN_GETSERVERCOUNT:
		return LAN_GetServerCount(args[1]);

	case UI_LAN_GETSERVERADDRESSSTRING:
		LAN_GetServerAddressString( args[1], args[2], VMA(3), args[4] );
		return 0;

	case UI_LAN_GETSERVERINFO:
		LAN_GetServerInfo( args[1], args[2], VMA(3), args[4] );
		return 0;

	case UI_LAN_GETSERVERPING:
		return LAN_GetServerPing( args[1], args[2] );

	case UI_LAN_MARKSERVERVISIBLE:
		LAN_MarkServerVisible( args[1], args[2], args[3] );
		return 0;

	case UI_LAN_SERVERISVISIBLE:
		return LAN_ServerIsVisible( args[1], args[2] );

	case UI_LAN_UPDATEVISIBLEPINGS:
		return LAN_UpdateVisiblePings( args[1] );

	case UI_LAN_RESETPINGS:
		LAN_ResetPings( args[1] );
		return 0;

	case UI_LAN_SERVERSTATUS:
		return LAN_GetServerStatus( VMA(1), VMA(2), args[3] );

	case UI_LAN_COMPARESERVERS:
		return LAN_CompareServers( args[1], args[2], args[3], args[4], args[5] );

	case UI_MEMORY_REMAINING:
		return Hunk_MemoryRemaining();

	case UI_GET_CDKEY:
		CLUI_GetCDKey( VMA(1), args[2] );
		return 0;

	case UI_SET_CDKEY:
#ifndef STANDALONE
		CLUI_SetCDKey( VMA(1) );
#endif
		return 0;
	
	case UI_SET_PBCLSTATUS:
		return 0;	

	case UI_R_REGISTERFONT:
		re.RegisterFont( VMA(1), args[2], VMA(3));
		CL_Icons_MenuFont( VMA(3) );
#ifdef __SWITCH__	// mod menus
		if ( CL_Local_Current() == 1 )
			CL_NxMenu_Font( VMA(3) );
#endif
		return 0;

	case UI_MEMSET:
		Com_Memset( VMA(1), args[2], args[3] );
		return 0;

	case UI_MEMCPY:
		Com_Memcpy( VMA(1), VMA(2), args[3] );
		return 0;

	case UI_STRNCPY:
		strncpy( VMA(1), VMA(2), args[3] );
		return args[1];

	case UI_SIN:
		return FloatAsInt( sin( VMF(1) ) );

	case UI_COS:
		return FloatAsInt( cos( VMF(1) ) );

	case UI_ATAN2:
		return FloatAsInt( atan2( VMF(1), VMF(2) ) );

	case UI_SQRT:
		return FloatAsInt( sqrt( VMF(1) ) );

	case UI_FLOOR:
		return FloatAsInt( floor( VMF(1) ) );

	case UI_CEIL:
		return FloatAsInt( ceil( VMF(1) ) );

	case UI_PC_ADD_GLOBAL_DEFINE:
		return botlib_export->PC_AddGlobalDefine( VMA(1) );
	case UI_PC_LOAD_SOURCE:
#ifdef __SWITCH__	// mod menus
		{
			const int	handle = botlib_export->PC_LoadSourceHandle( VMA(1) );

			CLUI_OpenMenuFile( VMA(1), handle );
			return handle;
		}
#else
		return botlib_export->PC_LoadSourceHandle( VMA(1) );
#endif
	case UI_PC_FREE_SOURCE:
		return botlib_export->PC_FreeSourceHandle( args[1] );
	case UI_PC_READ_TOKEN:
#ifdef __SWITCH__	// mod menus
		{
			int		read;

			if ( CLUI_ServerFilterToken( args[1], VMA(2) ) ) {
				return qtrue;
			}
			read = botlib_export->PC_ReadTokenHandle( args[1], VMA(2) );
			if ( read ) {
				CLUI_FixMenuToken( args[1], VMA(2) );
				CLUI_ReadServerMenu( args[1], VMA(2) );
			}
			return read;
		}
#else
		return botlib_export->PC_ReadTokenHandle( args[1], VMA(2) );
#endif
	case UI_PC_SOURCE_FILE_AND_LINE:
		return botlib_export->PC_SourceFileAndLine( args[1], VMA(2), VMA(3) );

	case UI_S_STOPBACKGROUNDTRACK:
		S_StopBackgroundTrack();
		return 0;
	case UI_S_STARTBACKGROUNDTRACK:
		S_StartBackgroundTrack( VMA(1), VMA(2));
		return 0;

	case UI_REAL_TIME:
		return Com_RealTime( VMA(1) );

	case UI_CIN_PLAYCINEMATIC:
	  Com_DPrintf("UI_CIN_PlayCinematic\n");
	  return CIN_PlayCinematic(VMA(1), args[2], args[3], args[4], args[5], args[6]);

	case UI_CIN_STOPCINEMATIC:
	  return CIN_StopCinematic(args[1]);

	case UI_CIN_RUNCINEMATIC:
	  return CIN_RunCinematic(args[1]);

	case UI_CIN_DRAWCINEMATIC:
	  CIN_DrawCinematic(args[1]);
	  return 0;

	case UI_CIN_SETEXTENTS:
	  CIN_SetExtents(args[1], args[2], args[3], args[4], args[5]);
	  return 0;

	case UI_R_REMAP_SHADER:
		re.RemapShader( VMA(1), VMA(2), VMA(3) );
		return 0;

	case UI_VERIFY_CDKEY:
		return CL_CDKeyValidate(VMA(1), VMA(2));
		
	default:
		Com_Error( ERR_DROP, "Bad UI system trap: %ld", (long int) args[0] );

	}

	return 0;
}

/*
====================
CL_ShutdownUI
====================
*/
void CL_ShutdownUI( void ) {
#ifdef __SWITCH__	// split screen
	CL_Split_End();
	CL_Cursor_UIShutdown();
#endif
	Key_SetCatcher( Key_GetCatcher( ) & ~KEYCATCH_UI );
	cls.uiStarted = qfalse;
	if ( !uivm ) {
		return;
	}
	VM_Call( uivm, UI_SHUTDOWN );
	VM_Free( uivm );
	uivm = NULL;
}

/*
====================
CL_InitUI
====================
*/
#define UI_OLD_API_VERSION	4

void CL_InitUI( void ) {
	int		v;
	vmInterpret_t		interpret;

	// load the dll or bytecode
	interpret = Cvar_VariableValue("vm_ui");
	if(cl_connectedToPureServer)
	{
		// if sv_pure is set we only allow qvms to be loaded
		if(interpret != VMI_COMPILED && interpret != VMI_BYTECODE)
			interpret = VMI_COMPILED;
	}

#ifdef __SWITCH__	// mod menus
	// The browser's favourites belong to the player. Register them
	// before any UI, even mods that never register the Quake III slots.
	{
		int i;

		for ( i = 1; i <= 16; i++ ) {
			Cvar_Get( va( "server%d", i ), "", CVAR_ARCHIVE | CVAR_NORESTART );
		}
	}

	LAN_IndexMods();
	CL_NxMenu_InitUI();	// before UI_INIT registers its fonts

	// DeFRaG's server browser starts out sorted by a choice it doesn't have (Quake 3's
	// ping), and mixes the servers up in every frame. Its own is one lower
	if ( !Q_stricmp( Cvar_VariableString( "fs_game" ), "defrag" )
		&& Cvar_Get( "ui_browserSortKey", "3", CVAR_ARCHIVE )->integer > 3 ) {
		Cvar_Set( "ui_browserSortKey", "3" );
	}
#endif

#ifdef __SWITCH__	// on-screen keyboard
	// a mod's menus don't say when a text box is highlighted
	Cvar_Set( "nx_textfield", "0" );
	Cvar_Set( "nx_field", "" );
	Cvar_Set( "nx_field_done", "0" );
#endif
#ifdef __SWITCH__	// mod menus
	CL_TextBox_Reset();
#endif

	uivm = VM_Create( "ui", CL_UISystemCalls, interpret );
	if ( !uivm ) {
		Com_Error( ERR_FATAL, "VM_Create on UI failed" );
	}

	// sanity check
	v = VM_Call( uivm, UI_GETAPIVERSION );
	if (v == UI_OLD_API_VERSION) {
//		Com_Printf(S_COLOR_YELLOW "WARNING: loading old Quake III Arena User Interface version %d\n", v );
		// init for this gamestate
		VM_Call( uivm, UI_INIT, (clc.state >= CA_AUTHORIZING && clc.state < CA_ACTIVE));
	}
	else if (v != UI_API_VERSION) {
		// Free uivm now, so UI_SHUTDOWN doesn't get called later.
		VM_Free( uivm );
		uivm = NULL;

		Com_Error( ERR_DROP, "User Interface is version %d, expected %d", v, UI_API_VERSION );
		cls.uiStarted = qfalse;
	}
	else {
		// init for this gamestate
		VM_Call( uivm, UI_INIT, (clc.state >= CA_AUTHORIZING && clc.state < CA_ACTIVE) );
	}
}

#ifndef STANDALONE
qboolean UI_usesUniqueCDKey( void ) {
	if (uivm) {
		return (VM_Call( uivm, UI_HASUNIQUECDKEY) == qtrue);
	} else {
		return qfalse;
	}
}
#endif

/*
====================
UI_GameCommand

See if the current console command is claimed by the ui
====================
*/
qboolean UI_GameCommand( void ) {
	if ( !uivm ) {
		return qfalse;
	}

	return VM_Call( uivm, UI_CONSOLE_COMMAND, cls.realtime );
}
