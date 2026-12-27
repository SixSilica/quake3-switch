/*
=======================================================================

VOTE MENU

Calls votes and answers them, with the game's own callvote and vote
commands. It opens from the in-game menu.

=======================================================================
*/

#include "ui_local.h"

#define VOTE_FRAME		"menu/art/addbotframe"

#define VOTE_TOP		128
#define VOTE_SPACING	24
#define VOTE_ROWS		7		// to a page of a list
#define VOTE_MAXITEMS	10
#define VOTE_MAXCHOICES	MAX_ARENAS
#define VOTE_TEXT		40

#define ID_VOTE_YES			10
#define ID_VOTE_NO			11
#define ID_VOTE_RESTART		12
#define ID_VOTE_NEXTMAP		13
#define ID_VOTE_MAP			14
#define ID_VOTE_GAMETYPE	15
#define ID_VOTE_KICK		16
#define ID_VOTE_FRAGLIMIT	17
#define ID_VOTE_TIMELIMIT	18
#define ID_VOTE_WARMUP		19
#define ID_VOTE_BACK		20
#define ID_VOTE_MORE		21
#define ID_VOTE_CHOICE		30		// and the rows after it

typedef struct {
	menuframework_s	menu;
	menubitmap_s	frame;
	menutext_s		title;
	menutext_s		items[VOTE_MAXITEMS];
	int				numItems;
} votePage_t;

static votePage_t	s_vote;		// the first page
static votePage_t	s_votelist;	// what to vote for

static char	voteString[MAX_STRING_CHARS];
static char	voteCount[VOTE_TEXT];

// the list on the second page
static char	listTitle[VOTE_TEXT];
static char	listNames[VOTE_MAXCHOICES][VOTE_TEXT];
static char	listCommands[VOTE_MAXCHOICES][VOTE_TEXT];
static int	listCount;
static int	listPage;

static void VoteList_Show( void );

// tells the server, and gets out of the way so that its answer can be read
static void Vote_Send( const char *command ) {
	trap_Cmd_ExecuteText( EXEC_APPEND, va( "%s\n", command ) );
	UI_ForceMenuOff();
}

static void Vote_AddChoice( const char *name, const char *command ) {
	if( listCount >= VOTE_MAXCHOICES ) {
		return;
	}
	Q_strncpyz( listNames[listCount], name, VOTE_TEXT );
	Q_strncpyz( listCommands[listCount], command, VOTE_TEXT );
	listCount++;
}

static int Vote_TypeBits( const char *string ) {
	int		bits;
	char	*p;
	char	*token;

	bits = 0;
	p = (char *)string;
	while( 1 ) {
		token = COM_ParseExt( &p, qfalse );
		if( !token[0] ) {
			break;
		}
		if( !Q_stricmp( token, "ffa" ) ) {
			bits |= 1 << GT_FFA;
		} else if( !Q_stricmp( token, "tourney" ) ) {
			bits |= 1 << GT_TOURNAMENT;
		} else if( !Q_stricmp( token, "single" ) ) {
			bits |= 1 << GT_SINGLE_PLAYER;
		} else if( !Q_stricmp( token, "team" ) ) {
			bits |= 1 << GT_TEAM;
		} else if( !Q_stricmp( token, "ctf" ) ) {
			bits |= 1 << GT_CTF;
		}
	}
	return bits;
}

// the maps for the game being played
static void Vote_ListMaps( void ) {
	char		info[MAX_INFO_STRING];
	char		name[VOTE_TEXT];
	const char	*arena;
	int			gametype;
	int			matchbits;
	int			count;
	int			i;

	trap_GetConfigString( CS_SERVERINFO, info, sizeof( info ) );
	gametype = atoi( Info_ValueForKey( info, "g_gametype" ) );
	matchbits = 1 << gametype;
	if( gametype == GT_FFA ) {
		matchbits |= 1 << GT_SINGLE_PLAYER;
	}

	count = UI_GetNumArenas();
	for( i = 0; i < count; i++ ) {
		arena = UI_GetArenaInfoByNumber( i );
		if( !( Vote_TypeBits( Info_ValueForKey( arena, "type" ) ) & matchbits ) ) {
			continue;
		}
		Q_strncpyz( name, Info_ValueForKey( arena, "map" ), sizeof( name ) );
		Vote_AddChoice( name, va( "callvote map %s", name ) );
		Q_strupr( listNames[listCount - 1] );
	}
}

// everyone else who is in the game
static void Vote_ListPlayers( void ) {
	uiClientState_t	cs;
	char			info[MAX_INFO_STRING];
	char			name[VOTE_TEXT];
	int				i;

	trap_GetClientState( &cs );
	for( i = 0; i < MAX_CLIENTS; i++ ) {
		if( i == cs.clientNum ) {
			continue;
		}
		trap_GetConfigString( CS_PLAYERS + i, info, sizeof( info ) );
		if( !info[0] ) {
			continue;
		}
		Q_strncpyz( name, Info_ValueForKey( info, "n" ), sizeof( name ) );
		Q_CleanStr( name );
		Vote_AddChoice( name, va( "callvote clientkick %i", i ) );
	}
}

static void Vote_OpenList( int id ) {
	static const int	fraglimits[] = { 10, 20, 30, 40, 50, 100 };
	static const int	timelimits[] = { 5, 10, 15, 20, 30, 60 };
	int					i;

	listCount = 0;
	listPage = 0;

	switch( id ) {
	case ID_VOTE_MAP:
		Q_strncpyz( listTitle, "CHANGE MAP", sizeof( listTitle ) );
		Vote_ListMaps();
		break;

	case ID_VOTE_KICK:
		Q_strncpyz( listTitle, "KICK PLAYER", sizeof( listTitle ) );
		Vote_ListPlayers();
		break;

	case ID_VOTE_GAMETYPE:
		Q_strncpyz( listTitle, "GAME TYPE", sizeof( listTitle ) );
		Vote_AddChoice( "FREE FOR ALL", va( "callvote g_gametype %i", GT_FFA ) );
		Vote_AddChoice( "TOURNAMENT", va( "callvote g_gametype %i", GT_TOURNAMENT ) );
		Vote_AddChoice( "TEAM DEATHMATCH", va( "callvote g_gametype %i", GT_TEAM ) );
		Vote_AddChoice( "CAPTURE THE FLAG", va( "callvote g_gametype %i", GT_CTF ) );
		break;

	case ID_VOTE_FRAGLIMIT:
		Q_strncpyz( listTitle, "FRAG LIMIT", sizeof( listTitle ) );
		Vote_AddChoice( "NONE", "callvote fraglimit 0" );
		for( i = 0; i < ARRAY_LEN( fraglimits ); i++ ) {
			Vote_AddChoice( va( "%i", fraglimits[i] ), va( "callvote fraglimit %i", fraglimits[i] ) );
		}
		break;

	case ID_VOTE_TIMELIMIT:
		Q_strncpyz( listTitle, "TIME LIMIT", sizeof( listTitle ) );
		Vote_AddChoice( "NONE", "callvote timelimit 0" );
		for( i = 0; i < ARRAY_LEN( timelimits ); i++ ) {
			Vote_AddChoice( va( "%i MINUTES", timelimits[i] ), va( "callvote timelimit %i", timelimits[i] ) );
		}
		break;

	case ID_VOTE_WARMUP:
		Q_strncpyz( listTitle, "WARMUP", sizeof( listTitle ) );
		Vote_AddChoice( "ON", "callvote g_doWarmup 1" );
		Vote_AddChoice( "OFF", "callvote g_doWarmup 0" );
		break;
	}

	VoteList_Show();
}

static void Vote_Event( void *ptr, int notification ) {
	int		id;

	if( notification != QM_ACTIVATED ) {
		return;
	}

	id = ((menucommon_s *)ptr)->id;
	switch( id ) {
	case ID_VOTE_YES:
		Vote_Send( "vote yes" );
		break;

	case ID_VOTE_NO:
		Vote_Send( "vote no" );
		break;

	case ID_VOTE_RESTART:
		Vote_Send( "callvote map_restart" );
		break;

	case ID_VOTE_NEXTMAP:
		Vote_Send( "callvote nextmap" );
		break;

	case ID_VOTE_BACK:
		UI_PopMenu();
		break;

	case ID_VOTE_MORE:
		listPage = ( listPage + 1 ) % ( ( listCount + VOTE_ROWS - 1 ) / VOTE_ROWS );
		// the same menu again, with the next names in it
		VoteList_Show();
		Menu_SetCursorToItem( &s_votelist.menu, &s_votelist.items[s_votelist.numItems - 2] );
		break;

	default:
		if( id >= ID_VOTE_CHOICE ) {
			Vote_Send( listCommands[listPage * VOTE_ROWS + id - ID_VOTE_CHOICE] );
		} else {
			Vote_OpenList( id );
		}
		break;
	}
}

static void Vote_InitPage( votePage_t *page, const char *title ) {
	memset( page, 0, sizeof( *page ) );
	trap_R_RegisterShaderNoMip( VOTE_FRAME );

	page->menu.wrapAround = qtrue;
	page->menu.fullscreen = qfalse;

	page->frame.generic.type	= MTYPE_BITMAP;
	page->frame.generic.flags	= QMF_INACTIVE;
	page->frame.generic.name	= VOTE_FRAME;
	page->frame.generic.x		= 320 - 233;
	page->frame.generic.y		= 240 - 166;
	page->frame.width			= 466;
	page->frame.height			= 332;

	page->title.generic.type	= MTYPE_PTEXT;
	page->title.generic.flags	= QMF_CENTER_JUSTIFY | QMF_INACTIVE;
	page->title.generic.x		= 320;
	page->title.generic.y		= 96;
	page->title.string			= (char *)title;
	page->title.color			= color_white;
	page->title.style			= UI_CENTER | UI_SMALLFONT;

	Menu_AddItem( &page->menu, &page->frame );
	Menu_AddItem( &page->menu, &page->title );
}

// a line of the page. An id of 0 makes it one that can only be read
static void Vote_AddItem( votePage_t *page, const char *string, int id, int y ) {
	menutext_s	*t;

	if( page->numItems >= VOTE_MAXITEMS ) {
		return;
	}
	t = &page->items[page->numItems++];
	t->generic.type		= MTYPE_PTEXT;
	t->generic.flags	= id ? QMF_CENTER_JUSTIFY | QMF_PULSEIFFOCUS : QMF_CENTER_JUSTIFY | QMF_INACTIVE;
	t->generic.id		= id;
	t->generic.callback	= Vote_Event;
	t->generic.x		= 320;
	t->generic.y		= y;
	t->string			= (char *)string;
	t->color			= id ? color_red : color_white;
	t->style			= UI_CENTER | UI_SMALLFONT;
	Menu_AddItem( &page->menu, t );
}

static void VoteList_Show( void ) {
	int		i;
	int		y;

	Vote_InitPage( &s_votelist, listTitle );

	y = VOTE_TOP;
	for( i = 0; i < VOTE_ROWS && listPage * VOTE_ROWS + i < listCount; i++, y += VOTE_SPACING ) {
		Vote_AddItem( &s_votelist, listNames[listPage * VOTE_ROWS + i], ID_VOTE_CHOICE + i, y );
	}
	if( !listCount ) {
		Vote_AddItem( &s_votelist, "NOTHING TO VOTE FOR", 0, y );
	}
	y = VOTE_TOP + VOTE_ROWS * VOTE_SPACING + 8;
	if( listCount > VOTE_ROWS ) {
		Vote_AddItem( &s_votelist, "MORE", ID_VOTE_MORE, y );
	}
	Vote_AddItem( &s_votelist, "BACK", ID_VOTE_BACK, y + VOTE_SPACING );

	UI_PushMenu( &s_votelist.menu );
}

/*
=================
UI_VoteMenu
=================
*/
void UI_VoteMenu( void ) {
	char	info[MAX_INFO_STRING];
	char	yes[16], no[16];
	int		y;
	int		i;

	Vote_InitPage( &s_vote, "VOTE" );
	y = VOTE_TOP;

	// a vote that is running has to be settled before another can be called
	trap_GetConfigString( CS_VOTE_TIME, info, sizeof( info ) );
	if( atoi( info ) ) {
		trap_GetConfigString( CS_VOTE_STRING, voteString, sizeof( voteString ) );
		Q_CleanStr( voteString );
		// a map vote also carries the command that keeps the map rotation
		if( strchr( voteString, ';' ) ) {
			*strchr( voteString, ';' ) = 0;
		}
		voteString[32] = 0;		// as much as fits across the frame
		trap_GetConfigString( CS_VOTE_YES, yes, sizeof( yes ) );
		trap_GetConfigString( CS_VOTE_NO, no, sizeof( no ) );
		Com_sprintf( voteCount, sizeof( voteCount ), "YES %i   NO %i", atoi( yes ), atoi( no ) );

		Vote_AddItem( &s_vote, voteString, 0, y );
		Vote_AddItem( &s_vote, voteCount, 0, y + VOTE_SPACING );
		Vote_AddItem( &s_vote, "VOTE YES", ID_VOTE_YES, y + 3 * VOTE_SPACING );
		Vote_AddItem( &s_vote, "VOTE NO", ID_VOTE_NO, y + 4 * VOTE_SPACING );
		Vote_AddItem( &s_vote, "BACK", ID_VOTE_BACK, y + 6 * VOTE_SPACING );
	} else {
		static const struct {
			const char	*string;
			int			id;
		} calls[] = {
			{ "RESTART ARENA",	ID_VOTE_RESTART },
			{ "NEXT MAP",		ID_VOTE_NEXTMAP },
			{ "CHANGE MAP",		ID_VOTE_MAP },
			{ "GAME TYPE",		ID_VOTE_GAMETYPE },
			{ "KICK PLAYER",	ID_VOTE_KICK },
			{ "FRAG LIMIT",		ID_VOTE_FRAGLIMIT },
			{ "TIME LIMIT",		ID_VOTE_TIMELIMIT },
			{ "WARMUP",			ID_VOTE_WARMUP },
			{ "BACK",			ID_VOTE_BACK }
		};

		for( i = 0; i < ARRAY_LEN( calls ); i++, y += VOTE_SPACING ) {
			Vote_AddItem( &s_vote, calls[i].string, calls[i].id, y );
		}
	}

	UI_PushMenu( &s_vote.menu );
}
