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
#define ID_VOTE_ACCEPT		40
#define ID_VOTE_STEP		50		// and the other steps after it

#define VOTE_LIMIT_MAX		999

// the most pictures of maps to a page
#define VOTE_MAXPICS		20
#define VOTE_PIC_LOADS		2		// in one frame, so that it doesn't stop for all of them

#define ART_MAP_SELECT		"menu/art/maps_select"
#define ART_MAP_UNKNOWN		"menu/art/unknownmap"
#define ART_MAP_ARROWS		"menu/art/gs_arrows_0"
#define ART_MAP_ARROWSL		"menu/art/gs_arrows_l"
#define ART_MAP_ARROWSR		"menu/art/gs_arrows_r"

#define ID_VOTE_PREV		22
#define ID_VOTE_NEXT		23
#define ID_VOTE_PIC			60		// and the others after it

static const int	limitSteps[] = { 10, 5, 1, -1, -5, -10 };

typedef struct {
	menuframework_s	menu;
	menubitmap_s	frame;
	menutext_s		title;
	menutext_s		items[VOTE_MAXITEMS];
	int				numItems;
} votePage_t;

static votePage_t	s_vote;		// the first page
static votePage_t	s_votelist;	// what to vote for
static votePage_t	s_votelimit;	// the frag limit

static menufield_s	s_limitfield;
static qboolean		limitFresh;	// the next digit typed replaces the number
static const char	*limitName;	// what the number is for, as callvote knows it
static const char	*limitUnit;

typedef struct {
	menuframework_s	menu;
	menubitmap_s	frame;
	menutext_s		title;
	menubitmap_s	pics[VOTE_MAXPICS];
	menubitmap_s	buttons[VOTE_MAXPICS];
	menubitmap_s	arrows;
	menubitmap_s	prev;
	menubitmap_s	next;
	menutext_s		back;
} voteMaps_t;

static voteMaps_t	s_votemaps;
static int			gridCols;			// of pictures
static int			gridPics;			// to a page
static void			(*mapPicked)( int map );	// what to do with one, or NULL to call a vote
static char			mapsTitle[VOTE_TEXT];
static char			picNames[VOTE_MAXPICS][VOTE_TEXT + 16];

static char	voteString[MAX_STRING_CHARS];
static char	voteCount[VOTE_TEXT];

// the list on the second page
static char	listTitle[VOTE_TEXT];
static char	listNames[VOTE_MAXCHOICES][VOTE_TEXT];
static char	listCommands[VOTE_MAXCHOICES][VOTE_TEXT];
static int	listCount;
static int	listPage;

static void VoteList_Show( void );
static void Vote_Ask( const char *command, const char *what );
static void VoteLimit_Show( const char *title, const char *name, const char *unit );
static void VoteMaps_Show( int map );
static void Vote_StepLimit( int step );

// tells the server, and gets out of the way so that its answer can be read
static void Vote_Send( const char *command ) {
	trap_Cmd_ExecuteText( EXEC_APPEND, va( "%s\n", command ) );
	UI_ForceMenuOff();
}

// the vote waiting for a yes, so that one stray press can't call it
static char	askCommand[VOTE_TEXT];
static char	askWhat[VOTE_TEXT];

static void Vote_AskDraw( void ) {
	UI_DrawString( 320, 232, askWhat, UI_CENTER | UI_SMALLFONT, color_white );
}

static void Vote_AskDone( qboolean yes ) {
	if( yes ) {
		Vote_Send( askCommand );
	}
}

static void Vote_Ask( const char *command, const char *what ) {
	Q_strncpyz( askCommand, command, sizeof( askCommand ) );
	Q_strncpyz( askWhat, what, sizeof( askWhat ) );
	UI_ConfirmMenu( "CALL THIS VOTE?", Vote_AskDraw, Vote_AskDone );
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
	listCount = 0;
	listPage = 0;

	switch( id ) {
	case ID_VOTE_MAP:
		Q_strncpyz( listTitle, "CHANGE MAP", sizeof( listTitle ) );
		Vote_ListMaps();
		if( listCount ) {
			mapPicked = NULL;
			VoteMaps_Show( 0 );
			return;
		}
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
		VoteLimit_Show( "FRAG LIMIT", "fraglimit", "" );
		return;

	case ID_VOTE_TIMELIMIT:
		VoteLimit_Show( "TIME LIMIT", "timelimit", "MINUTES" );
		return;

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
	int		i;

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
		Vote_Ask( "callvote map_restart", "RESTART ARENA" );
		break;

	case ID_VOTE_NEXTMAP:
		Vote_Ask( "callvote nextmap", "NEXT MAP" );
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

	case ID_VOTE_ACCEPT:
		i = atoi( s_limitfield.field.buffer );
		Vote_Ask( va( "callvote %s %i", limitName, i ),
			i ? va( "%s: %i %s", s_votelimit.title.string, i, limitUnit )
			: va( "%s: NONE", s_votelimit.title.string ) );
		break;

	default:
		if( id >= ID_VOTE_STEP ) {
			Vote_StepLimit( limitSteps[id - ID_VOTE_STEP] );
		} else if( id >= ID_VOTE_CHOICE ) {
			i = listPage * VOTE_ROWS + id - ID_VOTE_CHOICE;
			Vote_Ask( listCommands[i], va( "%s: %s", listTitle, listNames[i] ) );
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

static void Vote_SetLimit( int value ) {
	value = Com_Clamp( 0, VOTE_LIMIT_MAX, value );
	Com_sprintf( s_limitfield.field.buffer, sizeof( s_limitfield.field.buffer ), "%i", value );
	s_limitfield.field.cursor = strlen( s_limitfield.field.buffer );
	limitFresh = qtrue;
}

static void Vote_StepLimit( int step ) {
	Vote_SetLimit( atoi( s_limitfield.field.buffer ) + step );
}

// brings up the on-screen keyboard
static void Vote_TypeLimit( void ) {
	limitFresh = qtrue;
	MenuField_OpenKeyboard( &s_limitfield );
}

static void Vote_LimitFieldEvent( void *ptr, int notification ) {
	if( notification == QM_GOTFOCUS ) {
		limitFresh = qtrue;
	} else if( notification == QM_ACTIVATED ) {
		Vote_TypeLimit();	// a tap on the box
	}
}

static sfxHandle_t Vote_LimitKey( int key ) {
	int		ch;

	if( Menu_ItemAtCursor( &s_votelimit.menu ) == &s_limitfield ) {
		// A types, rather than moving on as it does in other text boxes
		if( key == K_ENTER || key == K_KP_ENTER ) {
			Vote_TypeLimit();
			return menu_in_sound;
		}
		if( key & K_CHAR_FLAG ) {
			ch = key & ~K_CHAR_FLAG;
			if( ch >= ' ' ) {
				if( ch < '0' || ch > '9' ) {
					return menu_buzz_sound;
				}
				if( limitFresh ) {
					MField_Clear( &s_limitfield.field );
				}
			}
			limitFresh = qfalse;
		}
	}
	return Menu_DefaultKey( &s_votelimit.menu, key );
}

// the number in a box in the middle
static void Vote_DrawLimit( void *self ) {
	static vec4_t	box = { 1, 1, 1, 0.12f };
	menufield_s		*f = (menufield_s *)self;
	qboolean		focus = ( Menu_ItemAtCursor( f->generic.parent ) == f );
	int				x = 320 - (int)strlen( f->field.buffer ) * BIGCHAR_WIDTH / 2;

	UI_FillRect( f->generic.left, f->generic.top - 2, f->generic.right - f->generic.left,
		f->generic.bottom - f->generic.top + 4, focus ? listbar_color : box );
	UI_DrawRect( f->generic.left, f->generic.top - 2, f->generic.right - f->generic.left,
		f->generic.bottom - f->generic.top + 4, focus ? text_color_highlight : color_white );
	UI_DrawString( x, f->generic.y, f->field.buffer, UI_BIGFONT,
		focus ? text_color_highlight : color_white );
	if( focus ) {
		UI_DrawChar( x + f->field.cursor * BIGCHAR_WIDTH, f->generic.y, 10,
			UI_BIGFONT | UI_BLINK, color_white );
	}
	UI_DrawString( f->generic.right + 8, f->generic.y, atoi( f->field.buffer ) ? limitUnit : "NO LIMIT",
		UI_SMALLFONT, color_white );
}

static void VoteLimit_Show( const char *title, const char *name, const char *unit ) {
	static const char	*labels[] = { "+10", "+5", "+1", "-1", "-5", "-10" };
	char				info[MAX_INFO_STRING];
	int					i;
	int					y;

	limitName = name;
	limitUnit = unit;

	Vote_InitPage( &s_votelimit, title );
	s_votelimit.menu.key = Vote_LimitKey;

	y = VOTE_TOP;
	for( i = 0; i < ARRAY_LEN( limitSteps ); i++, y += VOTE_SPACING ) {
		if( i == ARRAY_LEN( limitSteps ) / 2 ) {
			// the box goes between the steps up and the steps down
			memset( &s_limitfield, 0, sizeof( s_limitfield ) );
			s_limitfield.generic.type		= MTYPE_FIELD;
			s_limitfield.generic.flags		= QMF_NUMBERSONLY;
			s_limitfield.generic.x			= 320;
			s_limitfield.generic.y			= y + 4;
			s_limitfield.generic.callback	= Vote_LimitFieldEvent;
			s_limitfield.generic.ownerdraw	= Vote_DrawLimit;
			s_limitfield.field.widthInChars	= 4;
			s_limitfield.field.maxchars		= 3;
			Menu_AddItem( &s_votelimit.menu, &s_limitfield );
			s_limitfield.generic.left		= 320 - 3 * BIGCHAR_WIDTH;
			s_limitfield.generic.right		= 320 + 3 * BIGCHAR_WIDTH;
			y += VOTE_SPACING + 8;
		}
		Vote_AddItem( &s_votelimit, labels[i], ID_VOTE_STEP + i, y );
	}
	Vote_AddItem( &s_votelimit, "ACCEPT", ID_VOTE_ACCEPT, y + 8 );
	Vote_AddItem( &s_votelimit, "BACK", ID_VOTE_BACK, y + 8 + VOTE_SPACING );

	// starting from the limit the game has now
	trap_GetConfigString( CS_SERVERINFO, info, sizeof( info ) );
	Vote_SetLimit( atoi( Info_ValueForKey( info, limitName ) ) );

	UI_PushMenu( &s_votelimit.menu );
	Menu_SetCursorToItem( &s_votelimit.menu, &s_limitfield );
}

// puts the maps of the page that is showing into their places
static void VoteMaps_Update( void ) {
	int		i;
	int		n;

	for( i = 0; i < gridPics; i++ ) {
		n = listPage * gridPics + i;
		if( n < listCount ) {
			Com_sprintf( picNames[i], sizeof( picNames[i] ), "levelshots/%s", listNames[n] );
			s_votemaps.pics[i].generic.name = picNames[i];
			s_votemaps.pics[i].shader = 0;
			s_votemaps.pics[i].generic.flags &= ~QMF_HIDDEN;
			s_votemaps.buttons[i].generic.flags &= ~( QMF_HIDDEN | QMF_INACTIVE );
		} else {
			s_votemaps.pics[i].generic.flags |= QMF_HIDDEN;
			s_votemaps.buttons[i].generic.flags |= QMF_HIDDEN | QMF_INACTIVE;
		}
	}

	if( listCount > gridPics ) {
		Com_sprintf( mapsTitle, sizeof( mapsTitle ), "%s  %i/%i", listTitle, listPage + 1,
			( listCount + gridPics - 1 ) / gridPics );
	} else {
		Q_strncpyz( mapsTitle, listTitle, sizeof( mapsTitle ) );
	}
}

static void VoteMaps_DrawFrame( void *self ) {
	static vec4_t	dark = { 0, 0, 0, 0.8f };
	menubitmap_s	*b = (menubitmap_s *)self;

	UI_FillRect( b->generic.x, b->generic.y, b->width, b->height, dark );
}

// a map's picture with its name under it
static void VoteMaps_DrawPic( void *self ) {
	static int		loadTime, loads;
	menubitmap_s	*b = (menubitmap_s *)self;
	int				slot = b->generic.id - ID_VOTE_PIC;
	char			name[13];

	if( loadTime != uis.realtime ) {
		loadTime = uis.realtime;
		loads = 0;
	}
	if( !b->shader && loads < VOTE_PIC_LOADS ) {
		loads++;
		b->shader = trap_R_RegisterShaderNoMip( b->generic.name );
		if( !b->shader ) {
			b->shader = trap_R_RegisterShaderNoMip( ART_MAP_UNKNOWN );
		}
	}
	if( b->shader ) {
		UI_DrawHandlePic( b->generic.x, b->generic.y, b->width, b->height, b->shader );
	}
	UI_FillRect( b->generic.x, b->generic.y + b->height, b->width, SMALLCHAR_HEIGHT + 2, colorBlack );

	Q_strncpyz( name, listNames[listPage * gridPics + slot], sizeof( name ) );
	UI_DrawString( b->generic.x + b->width / 2, b->generic.y + b->height + 1, name, UI_CENTER | UI_SMALLFONT,
		Menu_ItemAtCursor( b->generic.parent ) == &s_votemaps.buttons[slot] ? text_color_highlight : color_orange );
}

static void VoteMaps_Event( void *ptr, int notification ) {
	int		id;

	if( notification != QM_ACTIVATED ) {
		return;
	}

	id = ((menucommon_s *)ptr)->id;
	switch( id ) {
	case ID_VOTE_PREV:
		if( listPage > 0 ) {
			listPage--;
			VoteMaps_Update();
		}
		break;

	case ID_VOTE_NEXT:
		if( ( listPage + 1 ) * gridPics < listCount ) {
			listPage++;
			VoteMaps_Update();
		}
		break;

	case ID_VOTE_BACK:
		UI_PopMenu();
		break;

	default:
		id = listPage * gridPics + id - ID_VOTE_PIC;
		if( mapPicked ) {
			UI_PopMenu();
			mapPicked( id );
			break;
		}
		Vote_Ask( listCommands[id], va( "CHANGE MAP: %s", listNames[id] ) );
		break;
	}
}

// left and right turn the page at the edges, as in the other lists of maps
static sfxHandle_t VoteMaps_Key( int key ) {
	sfxHandle_t	sound;
	void	*item = Menu_ItemAtCursor( &s_votemaps.menu );

	if( ( item == &s_votemaps.prev && ( key == K_LEFTARROW || key == K_KP_LEFTARROW ) )
		|| ( item == &s_votemaps.next && ( key == K_RIGHTARROW || key == K_KP_RIGHTARROW ) ) ) {
		Menu_SetCursorToItem( &s_votemaps.menu, &s_votemaps.back );
		return menu_move_sound;
	}
	sound = Menu_PageKey( &s_votemaps.menu, key, s_votemaps.buttons, gridCols, gridPics, listCount,
		&listPage, NULL, NULL, VoteMaps_Update );
	if( sound ) {
		return sound;
	}
	return Menu_DefaultKey( &s_votemaps.menu, key );
}

static void VoteMaps_Arrow( menubitmap_s *b, int id, int x, const char *focuspic ) {
	b->generic.type		= MTYPE_BITMAP;
	b->generic.flags	= QMF_LEFT_JUSTIFY | QMF_PULSEIFFOCUS;
	b->generic.id		= id;
	b->generic.callback	= VoteMaps_Event;
	b->generic.x		= x;
	b->generic.y		= 420;
	b->width			= 64;
	b->height			= 32;
	b->focuspic			= (char *)focuspic;
	if( listCount <= gridPics ) {
		b->generic.flags |= QMF_HIDDEN | QMF_INACTIVE;
	}
}

// starts on a map from the list
static void VoteMaps_Show( int map ) {
	const int		players = trap_Cvar_VariableValue( "nx_local_players" );
	int				i;
	int				x, y;
	int				rows, width, height;
	menubitmap_s	*b;

	memset( &s_votemaps, 0, sizeof( s_votemaps ) );

	// bigger pictures, the smaller player 1's part of the screen is
	if( players > 2 ) {
		gridCols = 3;
		rows = 2;
		width = 176;
	} else if( players == 2 ) {
		gridCols = 4;
		rows = 3;
		width = 132;
	} else {
		gridCols = 5;
		rows = 4;
		width = 100;
	}
	gridPics = gridCols * rows;
	height = width * 3 / 4;
	listPage = map / gridPics;

	trap_R_RegisterShaderNoMip( ART_MAP_SELECT );
	trap_R_RegisterShaderNoMip( ART_MAP_ARROWS );
	trap_R_RegisterShaderNoMip( ART_MAP_ARROWSL );
	trap_R_RegisterShaderNoMip( ART_MAP_ARROWSR );

	s_votemaps.menu.wrapAround = qtrue;
	s_votemaps.menu.fullscreen = qfalse;
	s_votemaps.menu.key = VoteMaps_Key;

	s_votemaps.frame.generic.type	= MTYPE_BITMAP;
	s_votemaps.frame.generic.flags	= QMF_INACTIVE;
	s_votemaps.frame.generic.ownerdraw = VoteMaps_DrawFrame;
	s_votemaps.frame.generic.x		= 40;
	s_votemaps.frame.generic.y		= 4;
	s_votemaps.frame.width			= 560;
	s_votemaps.frame.height			= 472;
	Menu_AddItem( &s_votemaps.menu, &s_votemaps.frame );

	s_votemaps.title.generic.type	= MTYPE_PTEXT;
	s_votemaps.title.generic.flags	= QMF_CENTER_JUSTIFY | QMF_INACTIVE;
	s_votemaps.title.generic.x		= 320;
	s_votemaps.title.generic.y		= 10;
	s_votemaps.title.string			= mapsTitle;
	s_votemaps.title.color			= color_white;
	s_votemaps.title.style			= UI_CENTER | UI_SMALLFONT;
	Menu_AddItem( &s_votemaps.menu, &s_votemaps.title );

	for( i = 0; i < gridPics; i++ ) {
		x = 324 - gridCols * ( width + 8 ) / 2 + ( i % gridCols ) * ( width + 8 );
		y = 226 - rows * ( height + 20 ) / 2 + ( i / gridCols ) * ( height + 20 );

		b = &s_votemaps.pics[i];
		b->generic.type			= MTYPE_BITMAP;
		b->generic.flags		= QMF_LEFT_JUSTIFY | QMF_INACTIVE;
		b->generic.id			= ID_VOTE_PIC + i;
		b->generic.x			= x;
		b->generic.y			= y;
		b->generic.ownerdraw	= VoteMaps_DrawPic;
		b->width				= width;
		b->height				= height;
		Menu_AddItem( &s_votemaps.menu, b );

		// the frame that lights up around the picture, sized to fit it
		b = &s_votemaps.buttons[i];
		b->generic.type			= MTYPE_BITMAP;
		b->generic.flags		= QMF_LEFT_JUSTIFY | QMF_PULSEIFFOCUS | QMF_NODEFAULTINIT;
		b->generic.id			= ID_VOTE_PIC + i;
		b->generic.callback		= VoteMaps_Event;
		b->generic.x			= x - width * 23 / 100;
		b->generic.y			= y - width / 4;
		b->width				= width * 2;
		b->height				= width * 192 / 100;
		b->focuspic				= ART_MAP_SELECT;
		b->generic.left			= x;
		b->generic.top			= y;
		b->generic.right		= x + width;
		b->generic.bottom		= y + height + SMALLCHAR_HEIGHT;
		Menu_AddItem( &s_votemaps.menu, b );
	}

	s_votemaps.arrows.generic.type	= MTYPE_BITMAP;
	s_votemaps.arrows.generic.flags	= QMF_LEFT_JUSTIFY | QMF_INACTIVE;
	s_votemaps.arrows.generic.name	= ART_MAP_ARROWS;
	s_votemaps.arrows.generic.x		= 320 - 64;
	s_votemaps.arrows.generic.y		= 420;
	s_votemaps.arrows.width			= 128;
	s_votemaps.arrows.height		= 32;
	if( listCount <= gridPics ) {
		s_votemaps.arrows.generic.flags |= QMF_HIDDEN;
	}
	Menu_AddItem( &s_votemaps.menu, &s_votemaps.arrows );

	VoteMaps_Arrow( &s_votemaps.prev, ID_VOTE_PREV, 320 - 64, ART_MAP_ARROWSL );
	VoteMaps_Arrow( &s_votemaps.next, ID_VOTE_NEXT, 321, ART_MAP_ARROWSR );
	Menu_AddItem( &s_votemaps.menu, &s_votemaps.prev );
	Menu_AddItem( &s_votemaps.menu, &s_votemaps.next );

	s_votemaps.back.generic.type		= MTYPE_PTEXT;
	s_votemaps.back.generic.flags		= QMF_CENTER_JUSTIFY | QMF_PULSEIFFOCUS;
	s_votemaps.back.generic.id			= ID_VOTE_BACK;
	s_votemaps.back.generic.callback	= VoteMaps_Event;
	s_votemaps.back.generic.x			= 320;
	s_votemaps.back.generic.y			= 452;
	s_votemaps.back.string				= "BACK";
	s_votemaps.back.color				= color_red;
	s_votemaps.back.style				= UI_CENTER | UI_SMALLFONT;
	Menu_AddItem( &s_votemaps.menu, &s_votemaps.back );

	VoteMaps_Update();
	UI_PushMenu( &s_votemaps.menu );
	Menu_SetCursorToItem( &s_votemaps.menu, &s_votemaps.buttons[map % gridPics] );
	uis.firstdraw = qfalse;		// not what happens to be under the pointer
}

/*
=================
UI_PickMap

The same screen, to pick one for something else
=================
*/
void UI_PickMap( int count, const char **names, int current, void (*picked)( int map ) ) {
	int		i;

	Q_strncpyz( listTitle, "SELECT MAP", sizeof( listTitle ) );
	listCount = 0;
	for( i = 0; i < count; i++ ) {
		Vote_AddChoice( names[i], "" );
	}
	mapPicked = picked;
	VoteMaps_Show( current );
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
