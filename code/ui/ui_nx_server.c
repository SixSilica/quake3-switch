/*
===========================================================================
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
//
// ui_nx_server.c -- Team Arena's versions of the Switch server screens
//
// X on a server in the browser (info, player list, favorite, share IP and its
// QR code), Server Settings for the host of a match, the offer to turn
// downloading on when a server's map is missing, and pasting an address.
//

#include "ui_local.h"
#include "ui_nx.h"

#define FEEDER_NXMAPS		100
#define FEEDER_NXLINES		101

#define NX_QR_SIZE			29		// as in q3_ui/ui_qr.c
int QR_Encode( const char *text, unsigned char m[NX_QR_SIZE][NX_QR_SIZE] );

#define NX_MAX_LINES		64
#define NX_LINE_LENGTH		64
#define NX_STATUS_LENGTH	4096

static menuDef_t	*nxServer, *nxDetails, *nxShare, *nxQr, *nxHost, *nxMissing;

// the server the pop-up is about
static char			nxAddress[MAX_ADDRESSLENGTH];
static char			nxName[64];
static itemDef_t	*nxServerName, *nxServerFirst, *nxFavorite;

// server info and the player list
static itemDef_t	*nxDetailsTitle, *nxDetailsName, *nxDetailsMessage, *nxDetailsList;
static itemDef_t	*nxDetailsHeader[3];
static qboolean		nxPlayers, nxWaiting;
static int			nxGiveUp;
static int			nxNumLines;
static char			nxLines[NX_MAX_LINES][3][NX_LINE_LENGTH];
static int			nxScores[NX_MAX_LINES];

static itemDef_t	*nxShareIp, *nxSharePort, *nxShareCopied, *nxShareFirst;

static itemDef_t	*nxQrAddress, *nxQrBack;
static unsigned char	nxModules[NX_QR_SIZE][NX_QR_SIZE];
static qboolean		nxQrValid;

// server settings
static itemDef_t	*nxHostMapList, *nxHostGametype, *nxHostShot, *nxHostApply;
static itemDef_t	*nxHostMaxclients, *nxHostFrag, *nxHostCapture, *nxHostTime, *nxHostFriendly;
static int			nxMaps[MAX_MAPS];
static int			nxNumMaps, nxMap;
static int			nxOldGametype, nxOldMaxclients, nxOldFrag, nxOldCapture, nxOldTime, nxOldFriendly;
static int			nxShownGametype;
static char			nxOldMap[MAX_QPATH];
static qboolean		nxConfirm;

static itemDef_t	*nxMissingText, *nxMissingFirst;

/*
=================
Helpers
=================
*/
static itemDef_t *UI_NX_CvarLabel( menuDef_t *menu, float x, float y, float w, float h, const char *cvar )
{
	itemDef_t	*item;

	item = UI_NX_Label( menu, x, y, w, h, NULL );
	if ( item ) {
		item->cvar = String_Alloc( cvar );
		item->textalignment = ITEM_ALIGN_LEFT;
		item->textalignx = 0;
	}
	return item;
}

static void UI_NX_SetText( itemDef_t *item, const char *text )
{
	if ( item ) {
		item->text = String_Alloc( text );
		item->textRect.w = 0;		// so that it is centered again
	}
}

static itemDef_t *UI_NX_List( menuDef_t *menu, float x, float y, float w, float h, int feeder )
{
	itemDef_t		*item;
	listBoxDef_t	*list;

	item = UI_NX_Item( menu, ITEM_TYPE_LISTBOX, x, y, w, h, NULL );
	if ( !item )
		return NULL;
	item->special = feeder;
	item->textscale = 0.22f;
	item->window.style = WINDOW_STYLE_FILLED;
	item->window.border = WINDOW_BORDER_FULL;
	item->window.borderSize = 1;
	UI_NX_Color( item->window.backColor, 0, 0, 0.25f, 0.5f );
	UI_NX_Color( item->window.borderColor, 0.5f, 0.5f, 0.5f, 0.6f );
	UI_NX_Color( item->window.outlineColor, 0.55f, 0.15f, 0.1f, 0.6f );
	list = item->typeData;
	list->elementWidth = w;
	list->elementHeight = 16;
	list->elementStyle = LISTBOX_TEXT;
	return item;
}

static void UI_NX_Columns( itemDef_t *item, int count, int second, int third, int firstChars, int secondChars, int thirdChars )
{
	listBoxDef_t	*list;
	int				i;

	list = item->typeData;
	list->numColumns = count;
	list->columnInfo[0].pos = 0;
	list->columnInfo[1].pos = second;
	list->columnInfo[2].pos = third;
	list->columnInfo[0].maxChars = firstChars;
	list->columnInfo[1].maxChars = secondChars;
	list->columnInfo[2].maxChars = thirdChars;
	for ( i = 0; i < 3; i++ )
		list->columnInfo[i].width = 0;
}

static void UI_NX_ResetList( itemDef_t *item )
{
	listBoxDef_t	*list;

	if ( !item )
		return;
	list = item->typeData;
	list->startPos = 0;
	list->endPos = 0;
	list->cursorPos = 0;
	item->cursorPos = 0;
}

/*
=================
The X pop-up
=================
*/
qboolean UI_NX_ServerListPicked( itemDef_t *item )
{
	return item && item->type == ITEM_TYPE_LISTBOX && item->special == FEEDER_SERVERS
		&& uiInfo.serverStatus.currentServer >= 0
		&& uiInfo.serverStatus.currentServer < uiInfo.serverStatus.numDisplayServers;
}

static qboolean UI_NX_IsFavorite( void )
{
	char	address[MAX_ADDRESSLENGTH];
	int		i, count;

	count = trap_LAN_GetServerCount( AS_FAVORITES );
	for ( i = 0; i < count; i++ ) {
		trap_LAN_GetServerAddressString( AS_FAVORITES, i, address, sizeof( address ) );
		if ( !Q_stricmp( address, nxAddress ) )
			return qtrue;
	}
	return qfalse;
}

static void UI_NX_FavoriteText( void )
{
	UI_NX_SetText( nxFavorite, UI_NX_IsFavorite() ? "Remove Favorite" : "Favorite" );
}

void UI_NX_OpenServer( void )
{
	char	info[MAX_STRING_CHARS];
	int		server, source;

	if ( !nxServer )
		return;

	// remembered by address, as the list can change while the pop-up is up
	source = UI_SourceForLAN();
	server = uiInfo.serverStatus.displayServers[uiInfo.serverStatus.currentServer];
	trap_LAN_GetServerAddressString( source, server, nxAddress, sizeof( nxAddress ) );
	trap_LAN_GetServerInfo( source, server, info, sizeof( info ) );
	Q_strncpyz( nxName, Info_ValueForKey( info, "hostname" ), sizeof( nxName ) );
	Q_CleanStr( nxName );
	if ( !nxName[0] )
		Q_strncpyz( nxName, nxAddress, sizeof( nxName ) );
	if ( strlen( nxName ) > 28 )
		nxName[28] = '\0';

	trap_Cvar_Set( "nx_servername", nxName );
	UI_NX_Center( nxServerName, 120 );
	UI_NX_FavoriteText();
	UI_NX_Show( nxServer );
	UI_NX_Highlight( nxServer, nxServerFirst );
}

static void UI_NX_ToggleFavorite( void )
{
	char	*script;

	if ( UI_NX_IsFavorite() ) {
		trap_LAN_RemoveServer( AS_FAVORITES, nxAddress );
		if ( UI_SourceForLAN() == AS_FAVORITES ) {
			// show the list without it
			script = "uiScript UpdateFilter ; ";
			script += 9;
			uiInfo.uiDC.runScript( &script );
		}
	} else {
		trap_LAN_AddServer( AS_FAVORITES, nxName, nxAddress );
	}
	trap_LAN_SaveCachedServers();
	UI_NX_FavoriteText();
}

/*
=================
Server info and the player list
=================
*/
static void UI_NX_OpenDetails( qboolean players )
{
	if ( !nxDetails || !nxDetailsList )
		return;

	nxPlayers = players;
	nxWaiting = qtrue;
	nxNumLines = 0;
	nxGiveUp = uiInfo.uiDC.realTime + 4000;
	trap_LAN_ServerStatus( NULL, NULL, 0 );

	UI_NX_SetText( nxDetailsTitle, players ? "Player List" : "Server Info" );
	if ( players )
		UI_NX_Columns( nxDetailsList, 3, 70, 140, 5, 5, 36 );
	else
		UI_NX_Columns( nxDetailsList, 2, 200, 0, 28, 40, 1 );
	if ( nxDetailsHeader[0] ) {
		nxDetailsHeader[0]->window.flags &= ~WINDOW_VISIBLE;
		nxDetailsHeader[1]->window.flags &= ~WINDOW_VISIBLE;
		nxDetailsHeader[2]->window.flags &= ~WINDOW_VISIBLE;
		if ( players ) {
			nxDetailsHeader[0]->window.flags |= WINDOW_VISIBLE;
			nxDetailsHeader[1]->window.flags |= WINDOW_VISIBLE;
			nxDetailsHeader[2]->window.flags |= WINDOW_VISIBLE;
		}
	}
	UI_NX_ResetList( nxDetailsList );

	trap_Cvar_Set( "nx_servername", nxName );
	UI_NX_Center( nxDetailsName, 280 );
	trap_Cvar_Set( "nx_message", "Asking the server..." );
	UI_NX_Center( nxDetailsMessage, 280 );

	UI_NX_Show( nxDetails );
	UI_NX_Highlight( nxDetails, nxDetailsList );
}

// copies up to the next backslash
static const char *UI_NX_Field( const char *p, char *out, int size )
{
	int		n;

	for ( n = 0; *p && *p != '\\'; p++ ) {
		if ( n < size - 1 )
			out[n++] = *p;
	}
	out[n] = '\0';
	return p;
}

// the reply is "\key\value...\\score ping "name"\...\"
static void UI_NX_ParseStatus( const char *p )
{
	char	key[NX_LINE_LENGTH], value[NX_LINE_LENGTH], line[128];
	char	*text, *token;
	int		n, i, j, score, ping;

	n = 0;

	// the server's settings
	while ( *p == '\\' && p[1] && p[1] != '\\' ) {
		p = UI_NX_Field( p + 1, key, sizeof( key ) );
		value[0] = '\0';
		if ( *p == '\\' )
			p = UI_NX_Field( p + 1, value, sizeof( value ) );
		if ( !nxPlayers && n < NX_MAX_LINES ) {
			Q_CleanStr( value );
			Q_strncpyz( nxLines[n][0], key, NX_LINE_LENGTH );
			Q_strncpyz( nxLines[n][1], value, NX_LINE_LENGTH );
			n++;
		}
	}

	// the players, highest score first
	while ( nxPlayers && *p ) {
		if ( *p == '\\' ) {
			p++;
			continue;
		}
		p = UI_NX_Field( p, line, sizeof( line ) );
		if ( n >= NX_MAX_LINES )
			continue;
		text = line;
		token = COM_Parse( &text );
		score = atoi( token );
		token = COM_Parse( &text );
		ping = atoi( token );
		token = COM_Parse( &text );

		for ( i = n; i > 0 && nxScores[i - 1] < score; i-- ) {
			nxScores[i] = nxScores[i - 1];
			for ( j = 0; j < 3; j++ )
				Q_strncpyz( nxLines[i][j], nxLines[i - 1][j], NX_LINE_LENGTH );
		}
		nxScores[i] = score;
		Com_sprintf( nxLines[i][0], NX_LINE_LENGTH, "%i", score );
		Com_sprintf( nxLines[i][1], NX_LINE_LENGTH, "%i", ping );
		Q_strncpyz( nxLines[i][2], token, NX_LINE_LENGTH );
		n++;
	}

	nxNumLines = n;
}

static void UI_NX_DetailsFrame( void )
{
	static char	status[NX_STATUS_LENGTH];
	const char	*message;

	if ( !nxWaiting )
		return;

	if ( trap_LAN_ServerStatus( nxAddress, status, sizeof( status ) ) ) {
		UI_NX_ParseStatus( status );
		message = nxNumLines ? "" : ( nxPlayers ? "No players." : "No information." );
	} else if ( uiInfo.uiDC.realTime > nxGiveUp ) {
		message = "No response from the server.";
	} else {
		return;
	}
	nxWaiting = qfalse;
	trap_Cvar_Set( "nx_message", message );
	UI_NX_Center( nxDetailsMessage, 280 );
}

/*
=================
Share IP
=================
*/
static void UI_NX_OpenShare( void )
{
	char	ip[MAX_ADDRESSLENGTH];
	char	port[8];
	char	*colon, *end;

	if ( !nxShare )
		return;

	// "1.2.3.4:27960" or "[ipv6]:27960"
	Q_strncpyz( ip, nxAddress, sizeof( ip ) );
	Q_strncpyz( port, "27960", sizeof( port ) );
	colon = strrchr( ip, ':' );
	end = strrchr( ip, ']' );
	if ( colon && ( ( end && colon == end + 1 ) || ( !end && strchr( ip, ':' ) == colon ) ) ) {
		Q_strncpyz( port, colon + 1, sizeof( port ) );
		*colon = '\0';
	}
	if ( ip[0] == '[' && ip[strlen( ip ) - 1] == ']' ) {
		ip[strlen( ip ) - 1] = '\0';
		memmove( ip, ip + 1, strlen( ip ) );
	}

	trap_Cvar_Set( "nx_ip", va( "IP: %s", ip ) );
	UI_NX_Center( nxShareIp, 160 );
	trap_Cvar_Set( "nx_port", va( "Port: %s", port ) );
	UI_NX_Center( nxSharePort, 160 );
	trap_Cvar_Set( "nx_copied", "" );

	UI_NX_Show( nxShare );
	UI_NX_Highlight( nxShare, nxShareFirst );
}

static void UI_NX_Copy( void )
{
	// kept by the game; "Paste" on the New Favorite screen uses it
	trap_Cmd_ExecuteText( EXEC_APPEND, va( "copytoclipboard \"%s\"\n", nxAddress ) );
	trap_Cvar_Set( "nx_copied", "Copied" );
	UI_NX_Center( nxShareCopied, 160 );
}

static void UI_NX_OpenQr( void )
{
	if ( !nxQr )
		return;

	nxQrValid = QR_Encode( nxAddress, nxModules );
	trap_Cvar_Set( "nx_address", nxQrValid ? nxAddress : "Address too long for a QR code" );
	UI_NX_Center( nxQrAddress, 320 );

	UI_NX_Show( nxQr );
	UI_NX_Highlight( nxQr, nxQrBack );
}

// drawn over the menu, after it has been painted
static void UI_NX_DrawQr( void )
{
	static vec4_t	white = { 1, 1, 1, 1 };
	static vec4_t	black = { 0, 0, 0, 1 };
	int				x, y, left, top;

	if ( !nxQrValid )
		return;

	// 8 units a module with the 4 module margin that scanners need
	left = 320 - ( NX_QR_SIZE + 8 ) * 4;
	top = 40;
	UI_FillRect( left, top, ( NX_QR_SIZE + 8 ) * 8, ( NX_QR_SIZE + 8 ) * 8, white );
	for ( y = 0; y < NX_QR_SIZE; y++ ) {
		for ( x = 0; x < NX_QR_SIZE; x++ ) {
			if ( nxModules[y][x] )
				UI_FillRect( left + 32 + x * 8, top + 32 + y * 8, 8, 8, black );
		}
	}
}

/*
=================
Server settings, for the host of a match
=================
*/
static int UI_NX_HostValue( const char *cvar )
{
	float	value;

	value = trap_Cvar_VariableValue( cvar );
	return (int)( value + 0.5f );
}

static qboolean UI_NX_MapFits( int map, int gametype )
{
	// team deathmatch is played on the free for all maps
	if ( gametype == GT_TEAM || gametype == GT_SINGLE_PLAYER )
		gametype = GT_FFA;
	return ( uiInfo.mapList[map].typeBits & ( 1 << gametype ) ) != 0;
}

static void UI_NX_HostPickMap( int number )
{
	mapInfo		*map;

	if ( number < 0 || number >= nxNumMaps )
		return;
	nxMap = number;
	map = &uiInfo.mapList[nxMaps[number]];
	if ( map->levelShot == -1 )
		map->levelShot = trap_R_RegisterShaderNoMip( map->imageName );
	if ( nxHostShot )
		nxHostShot->window.background = map->levelShot;
}

// the maps for the picked game type, keeping the one named if it is among them
static void UI_NX_HostBuildMaps( const char *want )
{
	listBoxDef_t	*list;
	int				gametype, i, pick, rows;

	gametype = UI_NX_HostValue( "nxh_gametype" );
	nxNumMaps = 0;
	pick = -1;
	for ( i = 0; i < uiInfo.mapCount && nxNumMaps < MAX_MAPS; i++ ) {
		// the map being played is always there to stay on
		if ( !UI_NX_MapFits( i, gametype )
			&& !( gametype == nxOldGametype && !Q_stricmp( uiInfo.mapList[i].mapLoadName, nxOldMap ) ) )
			continue;
		if ( !Q_stricmp( uiInfo.mapList[i].mapLoadName, want ) )
			pick = nxNumMaps;
		nxMaps[nxNumMaps++] = i;
	}

	UI_NX_ResetList( nxHostMapList );
	nxMap = 0;
	if ( pick < 0 )
		pick = 0;
	UI_NX_HostPickMap( pick );
	if ( nxHostMapList ) {
		// scrolled so that the picked map shows
		list = nxHostMapList->typeData;
		rows = nxHostMapList->window.rect.h / list->elementHeight;
		nxHostMapList->cursorPos = pick;
		list->cursorPos = pick;
		if ( pick >= rows )
			list->startPos = pick - rows + 1;
	}
}

static void UI_NX_HostSlider( itemDef_t *item, const char *cvar, int value, int min, int max, int step )
{
	editFieldDef_t	*edit;

	trap_Cvar_SetValue( cvar, value );
	if ( !item )
		return;
	edit = item->typeData;
	edit->minVal = min;
	edit->maxVal = value > max ? value : max;
	edit->step = step;
}

static void UI_NX_OpenHost( void )
{
	multiDef_t	*multi;
	menuDef_t	*menu;
	char		info[MAX_INFO_STRING];
	int			i, n, players;
	qboolean	listed;

	if ( !nxHost || !nxHostGametype )
		return;

	nxOldGametype = trap_Cvar_VariableValue( "g_gametype" );
	nxOldMaxclients = trap_Cvar_VariableValue( "sv_maxclients" );
	nxOldFrag = trap_Cvar_VariableValue( "fraglimit" );
	nxOldCapture = trap_Cvar_VariableValue( "capturelimit" );
	nxOldTime = trap_Cvar_VariableValue( "timelimit" );
	nxOldFriendly = trap_Cvar_VariableValue( "g_friendlyfire" ) != 0;
	trap_Cvar_VariableStringBuffer( "mapname", nxOldMap, sizeof( nxOldMap ) );

	// the game types there are, plus the one being played
	multi = nxHostGametype->typeData;
	memset( multi, 0, sizeof( *multi ) );
	listed = qfalse;
	for ( i = 0, n = 0; i < uiInfo.numGameTypes && n < MAX_MULTI_CVARS - 1; i++ ) {
		if ( uiInfo.gameTypes[i].gtEnum == GT_SINGLE_PLAYER )
			continue;
		if ( uiInfo.gameTypes[i].gtEnum == nxOldGametype )
			listed = qtrue;
		multi->cvarList[n] = uiInfo.gameTypes[i].gameType;
		multi->cvarValue[n] = uiInfo.gameTypes[i].gtEnum;
		n++;
	}
	if ( !listed ) {
		multi->cvarList[n] = String_Alloc( nxOldGametype == GT_TOURNAMENT ? "Tournament" : "Current" );
		multi->cvarValue[n] = nxOldGametype;
		n++;
	}
	multi->count = n;
	trap_Cvar_SetValue( "nxh_gametype", nxOldGametype );
	nxShownGametype = nxOldGametype;

	// the server can't go below the highest player slot that is taken
	for ( i = 0, players = 2; i < MAX_CLIENTS; i++ ) {
		trap_GetConfigString( CS_PLAYERS + i, info, sizeof( info ) );
		if ( info[0] && i + 1 > players )
			players = i + 1;
	}

	UI_NX_HostSlider( nxHostMaxclients, "nxh_maxclients", nxOldMaxclients, players, 16, 1 );
	UI_NX_HostSlider( nxHostFrag, "nxh_frag", nxOldFrag, 0, 100, 5 );
	UI_NX_HostSlider( nxHostCapture, "nxh_capture", nxOldCapture, 0, 20, 1 );
	UI_NX_HostSlider( nxHostTime, "nxh_time", nxOldTime, 0, 60, 1 );
	trap_Cvar_SetValue( "nxh_friendly", nxOldFriendly );

	nxConfirm = qfalse;
	UI_NX_SetText( nxHostApply, "Apply" );
	// every map with an arena file, custom ones too
	UI_LoadArenasIntoMapList();
	UI_NX_HostBuildMaps( nxOldMap );

	// opened from the Exit pop-up, which makes way for it
	Menus_CloseByName( "ingame_leave" );
	menu = Menus_FindByName( "ingame" );
	if ( menu && ( menu->window.flags & WINDOW_VISIBLE ) )
		UI_NX_Focus( menu );
	UI_NX_Show( nxHost );
	UI_NX_Highlight( nxHost, nxHostMapList );
}

static void UI_NX_HostApply( void )
{
	char		map[MAX_QPATH];
	int			gametype, maxclients, frag, capture, time, friendly, autoJoin;
	qboolean	reload;

	gametype = UI_NX_HostValue( "nxh_gametype" );
	maxclients = UI_NX_HostValue( "nxh_maxclients" );
	frag = UI_NX_HostValue( "nxh_frag" );
	capture = UI_NX_HostValue( "nxh_capture" );
	time = UI_NX_HostValue( "nxh_time" );
	friendly = UI_NX_HostValue( "nxh_friendly" );
	if ( nxMap < nxNumMaps )
		Q_strncpyz( map, uiInfo.mapList[nxMaps[nxMap]].mapLoadName, sizeof( map ) );
	else
		Q_strncpyz( map, nxOldMap, sizeof( map ) );

	reload = gametype != nxOldGametype || maxclients != nxOldMaxclients || Q_stricmp( map, nxOldMap );
	if ( reload && !nxConfirm ) {
		nxConfirm = qtrue;
		UI_NX_SetText( nxHostApply, "Restart Match?" );
		return;
	}

	// only what was changed, so that values the sliders can't show are left alone
	if ( frag != nxOldFrag )
		trap_Cvar_SetValue( "fraglimit", frag );
	if ( capture != nxOldCapture )
		trap_Cvar_SetValue( "capturelimit", capture );
	if ( time != nxOldTime )
		trap_Cvar_SetValue( "timelimit", time );
	if ( friendly != nxOldFriendly )
		trap_Cvar_SetValue( "g_friendlyfire", friendly );

	if ( !reload ) {
		UI_NX_Back( nxHost );
		return;
	}

	trap_Key_SetCatcher( trap_Key_GetCatcher() & ~KEYCATCH_UI );
	trap_Key_ClearStates();
	trap_Cvar_Set( "cl_paused", "0" );
	Menus_CloseAll();

	// these two only take effect with the next map. They have to be set with
	// "set": writing them directly from here would upset the running server
	trap_Cmd_ExecuteText( EXEC_APPEND, va( "set g_gametype %i\n", gametype ) );
	trap_Cmd_ExecuteText( EXEC_APPEND, va( "set sv_maxclients %i\n", maxclients ) );

	// a new team game would leave everyone, bots too, as spectators
	if ( gametype != nxOldGametype && gametype >= GT_TEAM ) {
		autoJoin = trap_Cvar_VariableValue( "g_teamAutoJoin" );
		trap_Cmd_ExecuteText( EXEC_APPEND, "set g_teamAutoJoin 1\n" );
		trap_Cmd_ExecuteText( EXEC_APPEND, va( "map %s\n", map ) );
		trap_Cmd_ExecuteText( EXEC_APPEND, va( "wait 5 ; set g_teamAutoJoin %i\n", autoJoin ) );
	} else {
		trap_Cmd_ExecuteText( EXEC_APPEND, va( "map %s\n", map ) );
	}
}

static void UI_NX_HostFrame( void )
{
	static int	last;
	int			gametype, now;

	// running a match, which is not one of the single player ones
	trap_Cvar_SetValue( "nx_ishost", trap_Cvar_VariableValue( "sv_running" )
		&& trap_Cvar_VariableValue( "g_gametype" ) != GT_SINGLE_PLAYER );

	if ( Menu_GetFocused() != nxHost ) {
		last = -1;
		return;
	}

	gametype = UI_NX_HostValue( "nxh_gametype" );
	if ( gametype != nxShownGametype ) {
		nxShownGametype = gametype;
		UI_NX_HostBuildMaps( nxNumMaps ? uiInfo.mapList[nxMaps[nxMap]].mapLoadName : nxOldMap );
	}

	// the sliders don't show their values
	trap_Cvar_Set( "nxh_maxclients_text", va( "%i", UI_NX_HostValue( "nxh_maxclients" ) ) );
	trap_Cvar_Set( "nxh_frag_text", va( "%i", UI_NX_HostValue( "nxh_frag" ) ) );
	trap_Cvar_Set( "nxh_capture_text", va( "%i", UI_NX_HostValue( "nxh_capture" ) ) );
	trap_Cvar_Set( "nxh_time_text", va( "%i", UI_NX_HostValue( "nxh_time" ) ) );
	trap_Cvar_SetValue( "nxh_captures", gametype >= GT_CTF );

	// a change after "Restart Match?" asks again
	now = gametype * 1000 + UI_NX_HostValue( "nxh_maxclients" ) + nxMap * 100000;
	if ( nxConfirm && last >= 0 && now != last ) {
		nxConfirm = qfalse;
		UI_NX_SetText( nxHostApply, "Apply" );
	}
	last = now;
}

/*
=================
A server's map is missing
=================
*/
qboolean UI_NX_MissingMap( void )
{
	char	map[MAX_QPATH];

	trap_Cvar_VariableStringBuffer( "cl_missingMap", map, sizeof( map ) );
	if ( !map[0] || !nxMissing )
		return qfalse;
	trap_Cvar_Set( "cl_missingMap", "" );
	trap_Cvar_Set( "com_errorMessage", "" );

	trap_Cvar_Set( "nx_missing", va( "You don't have %s", map ) );
	UI_NX_Center( nxMissingText, 180 );
	UI_NX_Show( nxMissing );
	UI_NX_Highlight( nxMissing, nxMissingFirst );
	return qtrue;
}

static void UI_NX_Download( void )
{
	UI_NX_Back( nxMissing );
	// the same as turning on Automatic Downloading in Game Options
	trap_Cvar_SetValue( "cl_allowDownload", 1 );
	trap_Cvar_SetValue( "sv_allowDownload", 1 );
	trap_Cmd_ExecuteText( EXEC_APPEND, "reconnect\n" );
}

/*
=================
Feeders
=================
*/
int UI_NX_FeederCount( int feeder )
{
	if ( feeder == FEEDER_NXMAPS )
		return nxNumMaps;
	if ( feeder == FEEDER_NXLINES )
		return nxNumLines;
	return 0;
}

const char *UI_NX_FeederText( int feeder, int index, int column )
{
	if ( feeder == FEEDER_NXMAPS && index >= 0 && index < nxNumMaps )
		return uiInfo.mapList[nxMaps[index]].mapName;
	if ( feeder == FEEDER_NXLINES && index >= 0 && index < nxNumLines && column >= 0 && column < 3 )
		return nxLines[index][column];
	return "";
}

void UI_NX_FeederPick( int feeder, int index )
{
	if ( feeder == FEEDER_NXMAPS && index >= 0 && index < nxNumMaps ) {
		if ( index != nxMap && nxConfirm ) {
			nxConfirm = qfalse;
			UI_NX_SetText( nxHostApply, "Apply" );
		}
		UI_NX_HostPickMap( index );
	}
}

/*
=================
Each frame
=================
*/
void UI_NX_ServerFrame( menuDef_t *menu )
{
	UI_NX_HostFrame();
	if ( menu == nxDetails )
		UI_NX_DetailsFrame();
}

void UI_NX_Draw( void )
{
	UI_NX_SplitDraw();
	if ( nxQr && Menu_GetFocused() == nxQr )
		UI_NX_DrawQr();
}

/*
=================
Scripts
=================
*/
qboolean UI_NX_ServerScript( const char *name, char **args )
{
	char	address[MAX_ADDRESSLENGTH];

	if ( !Q_stricmp( name, "nxServerInfo" ) ) {
		UI_NX_OpenDetails( qfalse );
	} else if ( !Q_stricmp( name, "nxPlayers" ) ) {
		UI_NX_OpenDetails( qtrue );
	} else if ( !Q_stricmp( name, "nxFavorite" ) ) {
		UI_NX_ToggleFavorite();
	} else if ( !Q_stricmp( name, "nxShare" ) ) {
		UI_NX_OpenShare();
	} else if ( !Q_stricmp( name, "nxCopy" ) ) {
		UI_NX_Copy();
	} else if ( !Q_stricmp( name, "nxQr" ) ) {
		UI_NX_OpenQr();
	} else if ( !Q_stricmp( name, "nxHost" ) ) {
		UI_NX_OpenHost();
	} else if ( !Q_stricmp( name, "nxApply" ) ) {
		UI_NX_HostApply();
	} else if ( !Q_stricmp( name, "nxDownload" ) ) {
		UI_NX_Download();
	} else if ( !Q_stricmp( name, "nxPaste" ) ) {
		trap_GetClipboardData( address, sizeof( address ) );
		if ( address[0] )
			trap_Cvar_Set( "ui_favoriteAddress", address );
	} else {
		return qfalse;
	}
	return qtrue;
}

/*
=================
Building the screens
=================
*/
static itemDef_t *UI_NX_HostRow( menuDef_t *menu, int type, float y, const char *text, const char *cvar )
{
	itemDef_t	*item;

	item = UI_NX_Item( menu, type, 250, y, 230, 20, text );
	if ( item ) {
		item->cvar = String_Alloc( cvar );
		item->textalignment = ITEM_ALIGN_RIGHT;
		item->textalignx = 110;
	}
	return item;
}

static void UI_NX_ShowIf( itemDef_t *item, const char *cvar, const char *value )
{
	if ( item ) {
		item->cvarTest = String_Alloc( cvar );
		item->enableCvar = String_Alloc( value );
		item->cvarFlags = CVAR_SHOW;
	}
}

static void UI_NX_BuildServer( void )
{
	menuDef_t	*menu;

	menu = UI_NX_Popup( "nx_server", 200, 110, 240, 232 );
	if ( !menu )
		return;
	nxServer = menu;
	nxServerName = UI_NX_CvarLabel( menu, 0, 10, 240, 20, "nx_servername" );
	nxServerFirst = UI_NX_Button( menu, 40, 40, 160, 24, "Server Info", "nxServerInfo" );
	UI_NX_Button( menu, 40, 70, 160, 24, "Player List", "nxPlayers" );
	nxFavorite = UI_NX_Button( menu, 40, 100, 160, 24, "Favorite", "nxFavorite" );
	UI_NX_Button( menu, 40, 130, 160, 24, "Share IP", "nxShare" );
	UI_NX_Button( menu, 65, 192, 110, 24, "Back", "nxBack" );
	Menu_PostParse( menu );
}

static void UI_NX_BuildDetails( void )
{
	menuDef_t	*menu;

	menu = UI_NX_Popup( "nx_details", 40, 40, 560, 400 );
	if ( !menu )
		return;
	nxDetails = menu;
	nxDetailsTitle = UI_NX_Label( menu, 0, 8, 560, 22, "Server Info" );
	nxDetailsName = UI_NX_CvarLabel( menu, 0, 32, 560, 18, "nx_servername" );
	nxDetailsHeader[0] = UI_NX_Label( menu, 24, 56, 60, 16, "Score" );
	nxDetailsHeader[1] = UI_NX_Label( menu, 94, 56, 60, 16, "Ping" );
	nxDetailsHeader[2] = UI_NX_Label( menu, 164, 56, 60, 16, "Name" );
	nxDetailsList = UI_NX_List( menu, 20, 76, 520, 274, FEEDER_NXLINES );
	if ( nxDetailsList )
		( (listBoxDef_t *)nxDetailsList->typeData )->notselectable = qtrue;
	nxDetailsMessage = UI_NX_CvarLabel( menu, 0, 190, 560, 20, "nx_message" );
	UI_NX_Button( menu, 225, 362, 110, 24, "Back", "nxBack" );
	Menu_PostParse( menu );
}

static void UI_NX_BuildShare( void )
{
	menuDef_t	*menu;

	menu = UI_NX_Popup( "nx_share", 160, 130, 320, 196 );
	if ( !menu )
		return;
	nxShare = menu;
	UI_NX_Label( menu, 0, 10, 320, 22, "Share IP" );
	nxShareIp = UI_NX_CvarLabel( menu, 0, 48, 320, 20, "nx_ip" );
	nxSharePort = UI_NX_CvarLabel( menu, 0, 72, 320, 20, "nx_port" );
	nxShareCopied = UI_NX_CvarLabel( menu, 0, 104, 320, 20, "nx_copied" );
	nxShareFirst = UI_NX_Button( menu, 18, 152, 88, 24, "Back", "nxBack" );
	UI_NX_Button( menu, 116, 152, 88, 24, "Copy", "nxCopy" );
	UI_NX_Button( menu, 214, 152, 88, 24, "Share QR", "nxQr" );
	Menu_PostParse( menu );
}

static void UI_NX_BuildQr( void )
{
	menuDef_t	*menu;

	menu = UI_NX_Popup( "nx_qr", 0, 0, 640, 480 );
	if ( !menu )
		return;
	nxQr = menu;
	// plain black, so nothing gets in a camera's way
	UI_NX_Color( menu->window.backColor, 0, 0, 0, 1 );
	menu->window.border = 0;
	menu->fullScreen = qtrue;
	nxQrAddress = UI_NX_CvarLabel( menu, 0, 352, 640, 20, "nx_address" );
	nxQrBack = UI_NX_Button( menu, 265, 400, 110, 24, "Back", "nxBack" );
	Menu_PostParse( menu );
}

static void UI_NX_BuildHost( void )
{
	menuDef_t	*menu;
	itemDef_t	*item;

	menu = UI_NX_Popup( "nx_host", 70, 50, 500, 380 );
	if ( !menu )
		return;
	nxHost = menu;
	UI_NX_Label( menu, 0, 8, 500, 22, "Server Settings" );
	nxHostMapList = UI_NX_List( menu, 16, 40, 210, 290, FEEDER_NXMAPS );

	nxHostShot = UI_NX_Item( menu, ITEM_TYPE_TEXT, 290, 40, 150, 100, NULL );
	if ( nxHostShot ) {
		nxHostShot->window.flags |= WINDOW_DECORATION;
		nxHostShot->window.style = WINDOW_STYLE_SHADER;
	}

	nxHostGametype = UI_NX_HostRow( menu, ITEM_TYPE_MULTI, 154, "Game Type:", "nxh_gametype" );
	nxHostMaxclients = UI_NX_HostRow( menu, ITEM_TYPE_SLIDER, 182, "Player Limit:", "nxh_maxclients" );
	nxHostFrag = UI_NX_HostRow( menu, ITEM_TYPE_SLIDER, 210, "Frag Limit:", "nxh_frag" );
	nxHostCapture = UI_NX_HostRow( menu, ITEM_TYPE_SLIDER, 210, "Capture Limit:", "nxh_capture" );
	nxHostTime = UI_NX_HostRow( menu, ITEM_TYPE_SLIDER, 238, "Time Limit:", "nxh_time" );
	nxHostFriendly = UI_NX_HostRow( menu, ITEM_TYPE_YESNO, 266, "Friendly Fire:", "nxh_friendly" );
	UI_NX_ShowIf( nxHostFrag, "nxh_captures", "\"0\" " );
	UI_NX_ShowIf( nxHostCapture, "nxh_captures", "\"1\" " );

	// the sliders' values, to the right of them
	UI_NX_CvarLabel( menu, 466, 182, 30, 20, "nxh_maxclients_text" );
	item = UI_NX_CvarLabel( menu, 466, 210, 30, 20, "nxh_frag_text" );
	UI_NX_ShowIf( item, "nxh_captures", "\"0\" " );
	item = UI_NX_CvarLabel( menu, 466, 210, 30, 20, "nxh_capture_text" );
	UI_NX_ShowIf( item, "nxh_captures", "\"1\" " );
	UI_NX_CvarLabel( menu, 466, 238, 30, 20, "nxh_time_text" );

	item = UI_NX_Label( menu, 240, 296, 250, 18, "0 = no limit" );
	if ( item )
		item->textscale = 0.2f;

	nxHostApply = UI_NX_Button( menu, 240, 344, 130, 24, "Apply", "nxApply" );
	UI_NX_Button( menu, 120, 344, 110, 24, "Back", "nxBack" );
	Menu_PostParse( menu );
}

static void UI_NX_BuildMissing( void )
{
	menuDef_t	*menu;

	menu = UI_NX_Popup( "nx_missing", 140, 150, 360, 170 );
	if ( !menu )
		return;
	nxMissing = menu;
	UI_NX_Label( menu, 0, 10, 360, 22, "Missing Map" );
	nxMissingText = UI_NX_CvarLabel( menu, 0, 50, 360, 20, "nx_missing" );
	UI_NX_Label( menu, 0, 76, 360, 20, "Turn on downloading and retry?" );
	nxMissingFirst = UI_NX_Button( menu, 70, 122, 100, 24, "Yes", "nxDownload" );
	UI_NX_Button( menu, 190, 122, 100, 24, "No", "nxBack" );
	Menu_PostParse( menu );
}

// buttons added to Team Arena's own pop-ups
static void UI_NX_AddServerButtons( void )
{
	menuDef_t	*menu;
	itemDef_t	*item;

	// Exit, during a match
	menu = Menus_FindByName( "ingame_leave" );
	if ( menu && !Menu_FindItemByName( menu, "nx_hostbutton" ) ) {
		item = UI_NX_Item( menu, ITEM_TYPE_BUTTON, 0, 90, 128, 20, "Server Settings" );
		if ( item ) {
			item->window.name = String_Alloc( "nx_hostbutton" );
			item->window.group = String_Alloc( "grpMenu" );
			item->textalignment = ITEM_ALIGN_CENTER;
			item->textalignx = 64;
			item->textaligny = 18;
			item->action = String_Alloc( "play \"sound/misc/menu1.wav\" ; uiScript nxHost ; " );
			UI_NX_ShowIf( item, "nx_ishost", "\"1\" " );
			Menu_UpdatePosition( menu );
		}
	}

	// New Favorite
	menu = Menus_FindByName( "createfavorite_popmenu" );
	if ( menu && !Menu_FindItemByName( menu, "nx_paste" ) ) {
		item = UI_NX_Button( menu, 138, 160, 46, 22, "Paste", "nxPaste" );
		if ( item ) {
			item->window.name = String_Alloc( "nx_paste" );
			Menu_UpdatePosition( menu );
		}
	}
}

void UI_NX_AddServerMenus( void )
{
	if ( !Menus_FindByName( "nx_server" ) ) {
		nxServer = nxDetails = nxShare = nxQr = nxHost = nxMissing = NULL;
		nxNumLines = nxNumMaps = 0;
		nxWaiting = qfalse;
		UI_NX_BuildServer();
		UI_NX_BuildDetails();
		UI_NX_BuildShare();
		UI_NX_BuildQr();
		UI_NX_BuildHost();
		UI_NX_BuildMissing();
	}
	UI_NX_AddServerButtons();
}
