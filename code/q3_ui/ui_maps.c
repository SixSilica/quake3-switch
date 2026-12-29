/*
=======================================================================

MAP BROWSER

Maps from lvlworld.com in a grid, a page for each with "send to Switch" and
share, and the same for the installed maps with "delete", where "share" hands
over the file itself. "Upload map" on
the grid takes any map file. The engine does the
fetching (client/cl_maps.c): this asks with the
"maps_*" commands and reads the answers from the "maps_*" cvars.

OpenArena's menus compile this file too (oa/q3_ui/ui_maps.c), so keep to
what both sets of menus have.

=======================================================================
*/

#include "ui_local.h"

#define ID_ADD			9

#ifdef MAPS_OPENARENA
#define ART_DIR			"menu/art_blueish/"
#define GAME_FOLDER		"baseoa"
#else
#define ART_DIR			"menu/art/"
#define GAME_FOLDER		"baseq3"
#endif
#define ART_BACK0		ART_DIR "back_0"
#define ART_BACK1		ART_DIR "back_1"
#define ART_ARROWS		ART_DIR "gs_arrows_0"
#define ART_ARROWSL		ART_DIR "gs_arrows_l"
#define ART_ARROWSR		ART_DIR "gs_arrows_r"

#define MAP_COLS		4
#define MAP_SLOTS		12
#define PIC_WIDTH		128
#define PIC_HEIGHT		96
#define GRID_X			40
#define GRID_Y			76
#define CELL_WIDTH		144
#define CELL_HEIGHT		114

#define ID_SORT			10
#define ID_ORDER		11
#define ID_PREVPAGE		12
#define ID_NEXTPAGE		13
#define ID_BACK			14
#define ID_SEND			15
#define ID_SHARE		16
#define ID_LINK			17
#define ID_INSTALLED	18
#define ID_DELETE		19
#define ID_CELL			20		// to 31
#define ID_PREVPIC		32
#define ID_NEXTPIC		33
#define ID_TYPE			34

#define SEARCH_DELAY	800
#define MAX_PICTURES	900		// the renderer only holds so many images

#define SHARE_URL		"https://lvlworld.com/review/id:%d"
#define GET_URL			"https://lvlworld.com/download/id:%d"

static vec4_t	mapDimColor	= { 0.0f, 0.0f, 0.0f, 0.75f };
static vec4_t	mapBoxColor	= { 0.0f, 0.0f, 0.0f, 0.55f };
static vec4_t	mapShadeColor	= { 0.0f, 0.0f, 0.0f, 0.95f };
static vec4_t	mapWhiteColor	= { 1.0f, 1.0f, 1.0f, 1.0f };
static vec4_t	mapBlackColor	= { 0.0f, 0.0f, 0.0f, 1.0f };

static const char *sort_items[] = { "Date added", "Rating", "Featured", NULL };
// in the order of TYPES in misc/switch/map-index/build_map_index.py
static const char *type_items[] = { "All", "Free For All", "Tournament", "Team Deathmatch", "Capture the Flag",
	"Team Arena", "CPMA", "Rocket Arena 3", NULL };
static const char *order_items[] = { "Descending", "Ascending", NULL };

typedef struct {
	menuframework_s	menu;
	menutext_s		banner;
	menulist_s		type;
	menulist_s		sort;
	menulist_s		order;
	menufield_s		search;
	menubitmap_s	cells[MAP_SLOTS];
	menubitmap_s	arrows;
	menubitmap_s	prevpage;
	menubitmap_s	nextpage;
	menubitmap_s	back;
	menutext_s		toggle;				// installed maps or all maps
	menutext_s		add;				// any map from a phone or PC

	qboolean		installedView;
	int				page;
	int				total;
	char			slots[MAP_SLOTS][MAX_CVAR_VALUE_STRING];
	char			typed[32];			// in the search box
	char			sent[32];			// and last searched for
	int				typedTime;
	qboolean		focusGrid;			// move to the maps when they first arrive
} mapsmenu_t;

typedef struct {
	menuframework_s	menu;
	menutext_s		back;
	menutext_s		send;
	menutext_s		share;
	menubitmap_s	prevpic;			// for a pack with several maps
	menubitmap_s	nextpic;
	int				pic;				// which of its pictures is shown
	int				numPics;
	int				shots;				// how many of those are LvL's screenshots
	int				askedShot;			// the last one asked for
	byte			shotSeen[16];		// which have been drawn, for counting them
	char			info[MAX_CVAR_VALUE_STRING];
	char			info2[MAX_CVAR_VALUE_STRING];
	char			info3[MAX_CVAR_VALUE_STRING];	// about an installed map's file
	char			status[128];
	qboolean		mine;				// an installed map
	int				deletes;
	char			question[32];
} mappage_t;

typedef struct {
	menuframework_s	menu;
	menutext_s		back;
	unsigned char	modules[QR_SIZE][QR_SIZE];
	qboolean		valid;
	char			url[64];
} mapshare_t;

typedef struct {
	menuframework_s	menu;
	menutext_s		back;
	menutext_s		link;
	unsigned char	modules[QR_SIZE][QR_SIZE];
	qboolean		valid;
	char			url[64];		// what the QR code holds
	qboolean		showLink;		// LvL's download page, not the Switch's
	qboolean		noWifi;			// and it was shown for that reason once
	int				id;
	qboolean		share;			// handing an installed map's file out
} mapsend_t;

static mapsmenu_t	s_maps;
static mappage_t	s_mappage;
static mapshare_t	s_mapshare;
static mapsend_t	s_mapsend;

static int			installs;		// how many installs we have caught up with
static qboolean		installed;		// the map selection screen is out of date
static byte			pictureSeen[8192];
static int			pictures;


// picks up maps that were installed while the browser was open
static void Maps_CheckInstalls( void ) {
	int count = trap_Cvar_VariableValue( "maps_installs" );

	if( count != installs ) {
		installs = count;
		installed = qtrue;
		UI_InitGameinfo();
	}
}

static qhandle_t Maps_Picture( int id, qboolean large ) {
	int key = id * 2 + ( large ? 1 : 0 );

	if( key < 0 || key >= ARRAY_LEN( pictureSeen ) * 8 ) {
		return 0;
	}
	if( !( pictureSeen[key / 8] & ( 1 << ( key & 7 ) ) ) ) {
		if( pictures >= MAX_PICTURES ) {
			return 0;
		}
		pictureSeen[key / 8] |= 1 << ( key & 7 );
		pictures++;
	}
	return trap_R_RegisterShaderNoMip( va( large ? "mapcache/%d_l" : "mapcache/%d", id ) );
}

// cut to what fits, with ".." to show there is more
static void Maps_Fit( const char *text, char *out, int length ) {
	Q_strncpyz( out, text, length + 1 );
	if( strlen( text ) > length && length > 2 ) {
		strcpy( out + length - 2, ".." );
	}
}

/*
=======================================================================
SHARE
=======================================================================
*/

static void Maps_DrawPage( void );

static void MapShare_Event( void *ptr, int event ) {
	if( event == QM_ACTIVATED ) {
		UI_PopMenu();
	}
}

// 8 units a module with the 4 module margin that scanners need
static void Maps_DrawCode( unsigned char modules[QR_SIZE][QR_SIZE], int top ) {
	int		x, y, left;

	left = 320 - ( QR_SIZE + 8 ) * 4;
	UI_FillRect( left, top, ( QR_SIZE + 8 ) * 8, ( QR_SIZE + 8 ) * 8, mapWhiteColor );
	for( y = 0; y < QR_SIZE; y++ ) {
		for( x = 0; x < QR_SIZE; x++ ) {
			if( modules[y][x] ) {
				UI_FillRect( left + 32 + x * 8, top + 32 + y * 8, 8, 8, mapBlackColor );
			}
		}
	}
}

static void MapShare_Draw( void ) {
	Maps_DrawPage();
	UI_FillRect( 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, mapShadeColor );

	if( s_mapshare.valid ) {
		Maps_DrawCode( s_mapshare.modules, 44 );
	}
	UI_DrawString( 320, 356, s_mapshare.url, UI_CENTER|UI_SMALLFONT, color_white );

	Menu_Draw( &s_mapshare.menu );
}

static void MapShare_Open( int id ) {
	memset( &s_mapshare, 0, sizeof( s_mapshare ) );
	s_mapshare.menu.fullscreen = qtrue;
	s_mapshare.menu.wrapAround = qtrue;
	s_mapshare.menu.draw = MapShare_Draw;

	Com_sprintf( s_mapshare.url, sizeof( s_mapshare.url ), SHARE_URL, id );
	s_mapshare.valid = QR_Encode( s_mapshare.url, s_mapshare.modules );

	s_mapshare.back.generic.type		= MTYPE_PTEXT;
	s_mapshare.back.generic.flags		= QMF_CENTER_JUSTIFY|QMF_PULSEIFFOCUS;
	s_mapshare.back.generic.callback	= MapShare_Event;
	s_mapshare.back.generic.x			= 320;
	s_mapshare.back.generic.y			= 400;
	s_mapshare.back.string				= "BACK";
	s_mapshare.back.color				= color_red;
	s_mapshare.back.style				= UI_CENTER|UI_SMALLFONT;
	Menu_AddItem( &s_mapshare.menu, &s_mapshare.back );

	UI_PushMenu( &s_mapshare.menu );
}

/*
=======================================================================
SEND TO SWITCH
=======================================================================
*/

static void Maps_Request( void );

static void MapSend_Leave( void ) {
	trap_Cmd_ExecuteText( EXEC_APPEND, "maps_send_stop\n" );
	UI_PopMenu();
	// a map may have been added to the installed ones underneath
	if( !s_mapsend.id && !s_mapsend.share && s_maps.installedView ) {
		Maps_Request();
	}
}

static void MapSend_Event( void *ptr, int event ) {
	if( event != QM_ACTIVATED ) {
		return;
	}
	if( ((menucommon_s*)ptr)->id == ID_LINK ) {
		s_mapsend.showLink = !s_mapsend.showLink;
		return;
	}
	MapSend_Leave();
}

static sfxHandle_t MapSend_Key( int key ) {
	if( key == K_ESCAPE || key == K_MOUSE2 ) {
		MapSend_Leave();
		return menu_out_sound;
	}
	return Menu_DefaultKey( &s_mapsend.menu, key );
}

static void MapSend_Draw( void ) {
	char	url[64], status[128], text[80];

	Maps_CheckInstalls();

	trap_Cvar_VariableStringBuffer( "maps_send", url, sizeof( url ) );
	trap_Cvar_VariableStringBuffer( "maps_dl", status, sizeof( status ) );

	// without Wi-Fi there is only LvL's link to offer
	if( s_mapsend.id && !s_mapsend.noWifi && !strcmp( status, "No Wi-Fi connection" ) ) {
		s_mapsend.noWifi = qtrue;
		s_mapsend.showLink = qtrue;
	}
	if( s_mapsend.showLink ) {
		Com_sprintf( url, sizeof( url ), s_mapsend.share ? SHARE_URL : GET_URL, s_mapsend.id );
	}
	if( strcmp( url, s_mapsend.url ) ) {
		Q_strncpyz( s_mapsend.url, url, sizeof( s_mapsend.url ) );
		s_mapsend.valid = url[0] && QR_Encode( url, s_mapsend.modules );
	}

	UI_FillRect( 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, mapShadeColor );
	UI_DrawString( 320, 8, s_mapsend.share ? ( s_mapsend.showLink ? "SHARE THE LVL LINK" : "SHARE THIS MAP" )
		: !s_mapsend.id ? "UPLOAD A MAP"
		: s_mapsend.showLink ? "DOWNLOAD WITH A PHONE OR PC" : "SEND TO SWITCH",
		UI_CENTER|UI_SMALLFONT, color_white );

	if( s_mapsend.valid ) {
		Maps_DrawCode( s_mapsend.modules, 30 );
		UI_DrawString( 320, 336, s_mapsend.url, UI_CENTER|UI_SMALLFONT, color_orange );
	}

	if( s_mapsend.share ) {
		if( s_mapsend.showLink ) {
			UI_DrawString( 320, 358, "Opens this map's page on LvL", UI_CENTER|UI_SMALLFONT, color_white );
			s_mapsend.link.string = "SHARE THE FILE";
		} else if( !strcmp( status, "No Wi-Fi connection" ) ) {
			UI_DrawString( 320, 358, "Connect to Wi-Fi, then try again", UI_CENTER|UI_SMALLFONT, color_white );
		} else {
			UI_DrawString( 320, 358, "Scan with a phone, or type the address on a PC", UI_CENTER|UI_SMALLFONT, color_white );
			UI_DrawString( 320, 376, "on the same network to download the .pk3", UI_CENTER|UI_SMALLFONT, color_white );
			s_mapsend.link.string = "SHOW LVL LINK";
		}
	} else if( s_mapsend.showLink ) {
		UI_DrawString( 320, 358, "Copy the .pk3 from the download", UI_CENTER|UI_SMALLFONT, color_white );
		UI_DrawString( 320, 376, "into " GAME_FOLDER " on your SD card", UI_CENTER|UI_SMALLFONT, color_white );
		s_mapsend.link.string = "SEND TO SWITCH";
	} else if( !s_mapsend.id && !strcmp( status, "No Wi-Fi connection" ) ) {
		UI_DrawString( 320, 358, "Connect to Wi-Fi, then try again", UI_CENTER|UI_SMALLFONT, color_white );
	} else {
		UI_DrawString( 320, 358, "Scan with a phone, or type the address on a PC", UI_CENTER|UI_SMALLFONT, color_white );
		UI_DrawString( 320, 376, s_mapsend.id ? "on the same network"
			: "on the same network, then choose a .zip or .pk3", UI_CENTER|UI_SMALLFONT, color_white );
		s_mapsend.link.string = "SHOW LVL LINK";
	}
	Maps_Fit( status, text, 78 );
	if( !s_mapsend.showLink || s_mapsend.noWifi ) {
		UI_DrawString( 320, 396, text, UI_CENTER|UI_SMALLFONT, color_yellow );
	}

	Menu_Draw( &s_mapsend.menu );
}

static void MapSend_InitButton( menutext_s *t, char *string, int id, int x ) {
	t->generic.type		= MTYPE_PTEXT;
	t->generic.flags	= QMF_CENTER_JUSTIFY|QMF_PULSEIFFOCUS;
	t->generic.id		= id;
	t->generic.callback	= MapSend_Event;
	t->generic.x		= x;
	t->generic.y		= 428;
	t->string			= string;
	t->color			= color_red;
	t->style			= UI_CENTER|UI_SMALLFONT;
	Menu_AddItem( &s_mapsend.menu, t );
}

// "share" offers the open map's file; otherwise the screen takes a file in
static void MapSend_Open( int id, qboolean share ) {
	memset( &s_mapsend, 0, sizeof( s_mapsend ) );
	s_mapsend.id = id;
	s_mapsend.share = share;
	s_mapsend.menu.fullscreen = qtrue;
	s_mapsend.menu.wrapAround = qtrue;
	s_mapsend.menu.draw = MapSend_Draw;
	s_mapsend.menu.key = MapSend_Key;

	// with no map in mind there is no LvL link to show
	MapSend_InitButton( &s_mapsend.back, "BACK", ID_BACK, id ? 208 : 320 );
	if( id ) {
		MapSend_InitButton( &s_mapsend.link, "SEND TO SWITCH", ID_LINK, 420 );
	}

	trap_Cmd_ExecuteText( EXEC_APPEND, share ? "maps_share\n" : "maps_send\n" );
	UI_PushMenu( &s_mapsend.menu );
}

/*
=======================================================================
ONE MAP
=======================================================================
*/

static void Maps_Request( void );

static void Maps_Leave( void ) {
	trap_Cmd_ExecuteText( EXEC_APPEND, "maps_back\n" );
	UI_PopMenu();
}

static void MapDelete_Draw( void ) {
	char text[80];

	Maps_Fit( Info_ValueForKey( s_mappage.info3, "f" ), text, 40 );
	UI_DrawString( 320, 312, text, UI_CENTER|UI_SMALLFONT, color_white );
}

static void MapDelete_Action( qboolean result ) {
	if( result ) {
		trap_Cmd_ExecuteText( EXEC_APPEND, "maps_delete\n" );
	}
}

// the map is gone: back to what is left
static void Maps_Deleted( void ) {
	UI_PopMenu();
	if( s_maps.page > 0 && s_maps.page * MAP_SLOTS >= s_maps.total - 1 ) {
		s_maps.page--;
	}
	s_maps.total = 0;
	Maps_Request();
}

// one of LvL's screenshots, once it has arrived
static qhandle_t MapPage_Shot( int id, int shot, char *caption, int size ) {
	char	info[MAX_CVAR_VALUE_STRING];
	int		state;

	trap_Cvar_VariableStringBuffer( "maps_shotpic", info, sizeof( info ) );
	state = atoi( Info_ValueForKey( info, "n" ) ) == shot ? atoi( Info_ValueForKey( info, "p" ) ) : 0;
	if( state <= 0 ) {
		Q_strncpyz( caption, state < -1 ? "Not available" : "Loading...", size );
		return 0;
	}
	if( shot < ARRAY_LEN( s_mappage.shotSeen ) * 8 && !( s_mappage.shotSeen[shot / 8] & ( 1 << ( shot & 7 ) ) ) ) {
		if( pictures >= MAX_PICTURES ) {
			return 0;
		}
		s_mappage.shotSeen[shot / 8] |= 1 << ( shot & 7 );
		pictures++;
	}
	return trap_R_RegisterShaderNoMip( va( "mapcache/%d_s%d", id, shot ) );
}

// round to the start again after the last picture
static void MapPage_Turn( int by ) {
	if( s_mappage.numPics > 1 ) {
		s_mappage.pic = ( s_mappage.pic + by + s_mappage.numPics ) % s_mappage.numPics;
		if( s_mappage.shots ) {
			s_mappage.askedShot = s_mappage.pic - 1;
			trap_Cmd_ExecuteText( EXEC_APPEND, va( "maps_shot %d\n", s_mappage.askedShot ) );
		}
	}
}

static void MapPage_Event( void *ptr, int event ) {
	if( event != QM_ACTIVATED ) {
		return;
	}

	switch( ((menucommon_s*)ptr)->id ) {
	case ID_BACK:
		Maps_Leave();
		break;

	case ID_PREVPIC:
		MapPage_Turn( -1 );
		break;

	case ID_NEXTPIC:
		MapPage_Turn( 1 );
		break;

	case ID_DELETE:
		if( s_mappage.info3[0] ) {
			int count = atoi( Info_ValueForKey( s_mappage.info3, "n" ) );

			if( count > 1 ) {
				Com_sprintf( s_mappage.question, sizeof( s_mappage.question ), "DELETE ALL %d MAPS?", count );
			} else {
				Q_strncpyz( s_mappage.question, "DELETE THIS MAP?", sizeof( s_mappage.question ) );
			}
			UI_ConfirmMenu( s_mappage.question, MapDelete_Draw, MapDelete_Action );
		}
		break;

	case ID_SEND:
		if( s_mappage.info[0] ) {
			MapSend_Open( atoi( Info_ValueForKey( s_mappage.info, "i" ) ), qfalse );
		}
		break;

	case ID_SHARE:
		if( s_mappage.info[0] ) {
			// an installed map can be handed over as it is
			if( s_mappage.mine ) {
				MapSend_Open( atoi( Info_ValueForKey( s_mappage.info, "i" ) ), qtrue );
			} else {
				MapShare_Open( atoi( Info_ValueForKey( s_mappage.info, "i" ) ) );
			}
		}
		break;
	}
}

// everything on the page but the buttons
static void Maps_DrawPage( void ) {
	char		text[80], rating[16];
	int			id, votes;
	qhandle_t	pic;

	if( !s_mappage.info[0] ) {
		return;
	}
	id = atoi( Info_ValueForKey( s_mappage.info, "i" ) );

	Maps_Fit( Info_ValueForKey( s_mappage.info, "n" ), text, 38 );
	UI_DrawString( 320, 16, text, UI_CENTER|UI_BIGFONT, color_white );

	// the small picture does until the large one arrives
	pic = 0;
	if( atoi( Info_ValueForKey( s_mappage.info2, "p" ) ) ) {
		pic = Maps_Picture( id, qtrue );
	}
	if( !pic && id ) {
		int i;

		for( i = 0; i < MAP_SLOTS; i++ ) {
			if( atoi( Info_ValueForKey( s_maps.slots[i], "i" ) ) == id
				&& atoi( Info_ValueForKey( s_maps.slots[i], "p" ) ) ) {
				pic = Maps_Picture( id, qfalse );
				break;
			}
		}
	}
	// or an installed map's own
	if( !pic && s_mappage.mine ) {
		pic = trap_R_RegisterShaderNoMip( va( "levelshots/%s", Info_ValueForKey( s_mappage.info3, "l" ) ) );
	}
	// a pack of maps: LvL's picture if it has one, then each map's own
	text[0] = 0;
	if( s_mappage.shots ) {
		if( s_mappage.pic > 0 ) {
			pic = MapPage_Shot( id, s_mappage.pic - 1, text, sizeof( text ) );
		}
	} else if( s_mappage.numPics > 1 ) {
		int map = s_mappage.pic - ( id ? 1 : 0 );

		if( map >= 0 ) {
			trap_Cvar_VariableStringBuffer( va( "maps_pic%d", map ), text, sizeof( text ) );
			pic = trap_R_RegisterShaderNoMip( va( "levelshots/%s", text ) );
		}
	}
	UI_FillRect( 160, 44, 320, 240, mapBoxColor );
	if( pic ) {
		UI_DrawHandlePic( 160, 44, 320, 240, pic );
	}
	if( s_mappage.numPics > 1 ) {
		char caption[64];

		Maps_Fit( text, caption, 28 );
		UI_FillRect( 160, 264, 320, 20, mapShadeColor );
		UI_DrawString( 320, 266, va( "%s%s%d / %d", caption, caption[0] ? "   " : "",
			s_mappage.pic + 1, s_mappage.numPics ), UI_CENTER|UI_SMALLFONT, color_white );
	}

	if( s_mappage.mine ) {
		Q_strncpyz( text, Info_ValueForKey( s_mappage.info3, "f" ), 48 );
		Q_strncpyz( rating, Info_ValueForKey( s_mappage.info3, "k" ), sizeof( rating ) );
		UI_DrawString( 320, 364, va( "%s  %s", text, rating ), UI_CENTER|UI_SMALLFONT, color_orange );
		Maps_Fit( s_mappage.status, text, 78 );
		UI_DrawString( 320, 386, text, UI_CENTER|UI_SMALLFONT, color_yellow );
	}
	if( !id ) {
		UI_DrawString( 320, 292, "Not found on LvL", UI_CENTER|UI_SMALLFONT, color_orange );
		Maps_Fit( Info_ValueForKey( s_mappage.info3, "b" ), text, 60 );
		UI_DrawString( 320, 316, va( "%s: %s", atoi( Info_ValueForKey( s_mappage.info3, "n" ) ) > 1
			? "Maps" : "Map", text ), UI_CENTER|UI_SMALLFONT, color_white );
		return;
	}

	Com_sprintf( text, sizeof( text ), "by %s", Info_ValueForKey( s_mappage.info, "a" ) );
	UI_DrawString( 320, 292, text, UI_CENTER|UI_SMALLFONT, color_orange );

	Q_strncpyz( rating, Info_ValueForKey( s_mappage.info2, "r" ), sizeof( rating ) );
	votes = atoi( Info_ValueForKey( s_mappage.info2, "v" ) );
	if( !rating[0] ) {
		Q_strncpyz( text, "Rating: ...", sizeof( text ) );
	} else if( !strcmp( rating, "-" ) ) {
		Q_strncpyz( text, "No votes yet", sizeof( text ) );
	} else if( votes ) {
		Com_sprintf( text, sizeof( text ), "Rating: %s / 5 (%d votes)", rating, votes );
	} else {
		Com_sprintf( text, sizeof( text ), "Rating: %s / 5", rating );
	}
	UI_DrawString( 320, 310, text, UI_CENTER|UI_SMALLFONT, color_white );

	// Info_ValueForKey only keeps two answers at a time
	Q_strncpyz( text, Info_ValueForKey( s_mappage.info2, "d" ), sizeof( text ) );
	if( text[0] ) {
		Q_strncpyz( rating, Info_ValueForKey( s_mappage.info2, "s" ), sizeof( rating ) );
		UI_DrawString( 320, 328, va( "Added %s    %s", text, rating ), UI_CENTER|UI_SMALLFONT, color_white );
	}
	Maps_Fit( Info_ValueForKey( s_mappage.info2, "t" ), text, 70 );
	UI_DrawString( 320, 346, text, UI_CENTER|UI_SMALLFONT, color_white );

	if( !s_mappage.mine ) {
		Maps_Fit( s_mappage.status, text, 78 );
		UI_DrawString( 320, 374, text, UI_CENTER|UI_SMALLFONT, color_yellow );
	}
}

static void MapPage_Draw( void ) {
	char		info[MAX_CVAR_VALUE_STRING];
	qboolean	have;

	Maps_CheckInstalls();

	if( s_mappage.mine && (int)trap_Cvar_VariableValue( "maps_deletes" ) != s_mappage.deletes ) {
		Maps_Deleted();
		return;
	}

	trap_Cvar_VariableStringBuffer( "maps_info", info, sizeof( info ) );
	Q_strncpyz( s_mappage.info, info, sizeof( s_mappage.info ) );
	trap_Cvar_VariableStringBuffer( "maps_info2", s_mappage.info2, sizeof( s_mappage.info2 ) );
	trap_Cvar_VariableStringBuffer( "maps_info3", s_mappage.info3, sizeof( s_mappage.info3 ) );
	trap_Cvar_VariableStringBuffer( "maps_dl", s_mappage.status, sizeof( s_mappage.status ) );

	// arrows beside the picture when there are several to see
	{
		int maps = trap_Cvar_VariableValue( "maps_pics" );
		int lvl = atoi( Info_ValueForKey( s_mappage.info, "i" ) ) ? 1 : 0;

		s_mappage.numPics = maps > 1 ? maps + lvl : 0;
		// or LvL's screenshots, when the maps' own pictures aren't here
		s_mappage.shots = lvl && maps < 2 ? trap_Cvar_VariableValue( "maps_shots" ) : 0;
		if( s_mappage.shots ) {
			s_mappage.numPics = 1 + s_mappage.shots;
		}
		if( s_mappage.pic >= s_mappage.numPics ) {
			s_mappage.pic = 0;
		}
		if( s_mappage.numPics ) {
			s_mappage.prevpic.generic.flags &= ~( QMF_HIDDEN|QMF_INACTIVE );
			s_mappage.nextpic.generic.flags &= ~( QMF_HIDDEN|QMF_INACTIVE );
		} else {
			s_mappage.prevpic.generic.flags |= QMF_HIDDEN|QMF_INACTIVE;
			s_mappage.nextpic.generic.flags |= QMF_HIDDEN|QMF_INACTIVE;
		}
	}

	if( !s_mappage.mine ) {
		have = atoi( Info_ValueForKey( s_mappage.info2, "h" ) );
		s_mappage.send.string = have ? "INSTALLED" : "SEND TO SWITCH";
		if( have ) {
			s_mappage.send.generic.flags |= QMF_GRAYED;
			if( Menu_ItemAtCursor( &s_mappage.menu ) == &s_mappage.send ) {
				Menu_SetCursorToItem( &s_mappage.menu, &s_mappage.back );
			}
		} else {
			s_mappage.send.generic.flags &= ~QMF_GRAYED;
		}
	}

	Maps_DrawPage();
	Menu_Draw( &s_mappage.menu );
}

static sfxHandle_t MapPage_Key( int key ) {
	void *item;

	if( key == K_ESCAPE || key == K_MOUSE2 ) {
		Maps_Leave();
		return menu_out_sound;
	}
	// pushing towards a highlighted arrow turns the picture
	item = Menu_ItemAtCursor( &s_mappage.menu );
	if( ( item == &s_mappage.prevpic && ( key == K_LEFTARROW || key == K_KP_LEFTARROW ) )
		|| ( item == &s_mappage.nextpic && ( key == K_RIGHTARROW || key == K_KP_RIGHTARROW ) ) ) {
		MapPage_Turn( item == &s_mappage.nextpic ? 1 : -1 );
		return menu_move_sound;
	}
	return Menu_DefaultKey( &s_mappage.menu, key );
}

// the page arrows, split up to sit on either side of the picture
static void MapPage_ArrowDraw( void *self ) {
	menubitmap_s	*b = (menubitmap_s *)self;
	qboolean		right = b->generic.id == ID_NEXTPIC;
	float			x, y, w, h, s1;

	x = b->generic.x;
	y = b->generic.y;
	w = b->width;
	h = b->height;
	// the highlighted art is one arrow; the plain art has both side by side,
	// the right one starting 61 of 128 along
	if( Menu_ItemAtCursor( b->generic.parent ) == self ) {
		UI_DrawHandlePic( x, y, w, h,
			trap_R_RegisterShaderNoMip( right ? ART_ARROWSR : ART_ARROWSL ) );
		return;
	}
	s1 = right ? 61.0f / 128.0f : 0;
	UI_AdjustFrom640( &x, &y, &w, &h );
	trap_R_DrawStretchPic( x, y, w, h, s1, 0, s1 + 0.5f, 1,
		trap_R_RegisterShaderNoMip( ART_ARROWS ) );
}

static void MapPage_InitArrow( menubitmap_s *b, int id, int x ) {
	b->generic.type		= MTYPE_BITMAP;
	b->generic.flags	= QMF_HIDDEN|QMF_INACTIVE;	// until it is a pack
	b->generic.id		= id;
	b->generic.callback	= MapPage_Event;
	b->generic.ownerdraw = MapPage_ArrowDraw;
	b->generic.x		= x;
	b->generic.y		= 148;
	b->width			= 64;
	b->height			= 32;
	Menu_AddItem( &s_mappage.menu, b );
}

static void MapPage_InitButton( menutext_s *t, char *string, int id, int x ) {
	t->generic.type		= MTYPE_PTEXT;
	t->generic.flags	= QMF_CENTER_JUSTIFY|QMF_PULSEIFFOCUS;
	t->generic.id		= id;
	t->generic.callback	= MapPage_Event;
	t->generic.x		= x;
	t->generic.y		= 412;
	t->string			= string;
	t->color			= color_red;
	t->style			= UI_CENTER|UI_SMALLFONT;
	Menu_AddItem( &s_mappage.menu, t );
}

static void MapPage_Open( int slot ) {
	memset( &s_mappage, 0, sizeof( s_mappage ) );
	s_mappage.menu.fullscreen = qtrue;
	s_mappage.menu.wrapAround = qtrue;
	s_mappage.menu.draw = MapPage_Draw;
	s_mappage.menu.key = MapPage_Key;

	s_mappage.mine = s_maps.installedView;
	s_mappage.deletes = trap_Cvar_VariableValue( "maps_deletes" );
	MapPage_InitArrow( &s_mappage.prevpic, ID_PREVPIC, 88 );
	MapPage_InitArrow( &s_mappage.nextpic, ID_NEXTPIC, 488 );
	MapPage_InitButton( &s_mappage.back, "BACK", ID_BACK, 148 );
	if( s_mappage.mine ) {
		MapPage_InitButton( &s_mappage.send, "DELETE", ID_DELETE, 320 );
	} else {
		MapPage_InitButton( &s_mappage.send, "SEND TO SWITCH", ID_SEND, 320 );
	}
	MapPage_InitButton( &s_mappage.share, "SHARE", ID_SHARE, 492 );

	trap_Cmd_ExecuteText( EXEC_APPEND, va( "maps_open %d\n", slot ) );
	UI_PushMenu( &s_mappage.menu );
	// not on DELETE, where a second press would reach it
	Menu_SetCursorToItem( &s_mappage.menu, s_mappage.mine ? &s_mappage.back : &s_mappage.send );
}

/*
=======================================================================
THE GRID
=======================================================================
*/

static void Maps_Request( void ) {
	int i;

	for( i = 0; i < MAP_SLOTS; i++ ) {
		s_maps.slots[i][0] = 0;
	}
	if( s_maps.installedView ) {
		trap_Cmd_ExecuteText( EXEC_APPEND, va( "maps_installed %d\n", s_maps.page ) );
	} else if( s_maps.sent[0] ) {
		trap_Cmd_ExecuteText( EXEC_APPEND, va( "maps_search \"%s\" %d %d\n", s_maps.sent, s_maps.page,
			s_maps.type.curvalue ) );
	} else {
		trap_Cmd_ExecuteText( EXEC_APPEND, va( "maps_list %d %d %d %d\n",
			s_maps.sort.curvalue, s_maps.order.curvalue, s_maps.page, s_maps.type.curvalue ) );
	}
}

static void Maps_Close( void ) {
	trap_Cmd_ExecuteText( EXEC_APPEND, "maps_close\n" );
	UI_PopMenu();
	// leave "get maps" highlighted, wherever the pointer happens to rest
	uis.firstdraw = qfalse;
	if( installed ) {
		installed = qfalse;
		StartServer_Rescan();
	}
}

static void Maps_Search( void ) {
	s_maps.typedTime = 0;
	if( !Q_stricmp( s_maps.typed, s_maps.sent ) ) {
		return;
	}
	Q_strncpyz( s_maps.sent, s_maps.typed, sizeof( s_maps.sent ) );
	s_maps.page = 0;
	s_maps.total = 0;
	Maps_Request();
}

// between LvL's maps and the ones on the SD card
static void Maps_ShowInstalled( qboolean on ) {
	menucommon_s	*hide[4];
	int				i;

	hide[0] = &s_maps.sort.generic;
	hide[1] = &s_maps.order.generic;
	hide[2] = &s_maps.search.generic;
	hide[3] = &s_maps.type.generic;
	for( i = 0; i < 4; i++ ) {
		if( on ) {
			hide[i]->flags |= QMF_HIDDEN|QMF_INACTIVE;
		} else {
			hide[i]->flags &= ~( QMF_HIDDEN|QMF_INACTIVE );
		}
	}
	s_maps.installedView = on;
	s_maps.banner.string = on ? "INSTALLED MAPS" : "MAPS";
	s_maps.toggle.string = on ? "ALL MAPS" : "INSTALLED MAPS";

	MField_Clear( &s_maps.search.field );
	s_maps.typed[0] = s_maps.sent[0] = 0;
	s_maps.typedTime = 0;
	s_maps.page = 0;
	s_maps.total = 0;
	s_maps.focusGrid = qtrue;
	Maps_Request();
}

// notices typing: the search runs once it pauses
static void Maps_CheckSearch( void ) {
	char	text[32];
	int		i, length;

	length = 0;
	for( i = 0; s_maps.search.field.buffer[i] && length < sizeof( text ) - 1; i++ ) {
		char c = s_maps.search.field.buffer[i];

		if( c != '"' && c != ';' && c >= 32 && !( c == ' ' && !length ) ) {
			text[length++] = c;
		}
	}
	text[length] = 0;

	if( strcmp( text, s_maps.typed ) ) {
		Q_strncpyz( s_maps.typed, text, sizeof( s_maps.typed ) );
		s_maps.typedTime = uis.realtime + SEARCH_DELAY;
	}
	if( s_maps.typedTime && uis.realtime >= s_maps.typedTime ) {
		Maps_Search();
	}
}

static void Maps_Event( void *ptr, int event ) {
	int id = ((menucommon_s*)ptr)->id;

	if( event != QM_ACTIVATED ) {
		return;
	}

	if( id >= ID_CELL && id < ID_CELL + MAP_SLOTS ) {
		if( s_maps.slots[id - ID_CELL][0] ) {
			MapPage_Open( id - ID_CELL );
		}
		return;
	}

	switch( id ) {
	case ID_SORT:
	case ID_ORDER:
		// sorting drops the search
		MField_Clear( &s_maps.search.field );
		s_maps.typed[0] = s_maps.sent[0] = 0;
		s_maps.typedTime = 0;
		s_maps.page = 0;
		s_maps.total = 0;
		Maps_Request();
		break;

	case ID_TYPE:
		// within the search too, if there is one
		s_maps.page = 0;
		s_maps.total = 0;
		Maps_Request();
		break;

	case ID_PREVPAGE:
		if( s_maps.page > 0 ) {
			s_maps.page--;
			Maps_Request();
		}
		break;

	case ID_NEXTPAGE:
		if( ( s_maps.page + 1 ) * MAP_SLOTS < s_maps.total ) {
			s_maps.page++;
			Maps_Request();
		}
		break;

	case ID_ADD:
		MapSend_Open( 0, qfalse );
		break;

	case ID_INSTALLED:
		Maps_ShowInstalled( !s_maps.installedView );
		break;

	case ID_BACK:
		Maps_Close();
		break;
	}
}

static void Maps_DrawCell( void *self ) {
	menubitmap_s	*b = (menubitmap_s *)self;
	int				slot = b->generic.id - ID_CELL;
	const char		*info = s_maps.slots[slot];
	int				x = b->generic.x;
	int				y = b->generic.y;
	qboolean		focus = Menu_ItemAtCursor( &s_maps.menu ) == b;
	char			text[32], level[64];
	int				width;
	qhandle_t		pic;

	if( b->generic.flags & QMF_INACTIVE ) {
		return;
	}

	UI_FillRect( x, y, PIC_WIDTH, PIC_HEIGHT, mapBoxColor );
	if( info[0] ) {
		pic = 0;
		if( atoi( Info_ValueForKey( info, "p" ) ) ) {
			pic = Maps_Picture( atoi( Info_ValueForKey( info, "i" ) ), qfalse );
		}
		// an installed map's own picture
		Q_strncpyz( level, Info_ValueForKey( info, "l" ), sizeof( level ) );
		if( !pic && level[0] ) {
			pic = trap_R_RegisterShaderNoMip( va( "levelshots/%s", level ) );
		}
		if( pic ) {
			UI_DrawHandlePic( x, y, PIC_WIDTH, PIC_HEIGHT, pic );
		}

		// the rating, in the corner of the picture
		Q_strncpyz( text, Info_ValueForKey( info, "r" ), sizeof( text ) );
		if( !strcmp( text, "-" ) ) {
			Q_strncpyz( text, "No votes", sizeof( text ) );
		}
		if( text[0] ) {
			width = strlen( text ) * SMALLCHAR_WIDTH + 8;
			UI_FillRect( x + PIC_WIDTH - width, y + PIC_HEIGHT - SMALLCHAR_HEIGHT, width,
				SMALLCHAR_HEIGHT, mapDimColor );
			UI_DrawString( x + PIC_WIDTH - width + 4, y + PIC_HEIGHT - SMALLCHAR_HEIGHT, text,
				UI_LEFT|UI_SMALLFONT, color_white );
		}

		Maps_Fit( Info_ValueForKey( info, "n" ), text, PIC_WIDTH / SMALLCHAR_WIDTH );
		UI_DrawString( x + PIC_WIDTH / 2, y + PIC_HEIGHT, text, UI_CENTER|UI_SMALLFONT,
			focus ? color_yellow : color_orange );
	}

	if( focus ) {
		UI_DrawRect( x - 1, y - 1, PIC_WIDTH + 2, PIC_HEIGHT + 2, color_red );
		UI_DrawRect( x - 2, y - 2, PIC_WIDTH + 4, PIC_HEIGHT + 4, color_red );
		UI_DrawRect( x - 3, y - 3, PIC_WIDTH + 6, PIC_HEIGHT + 6, color_red );
	}
}

static void Maps_Draw( void ) {
	char	message[MAX_CVAR_VALUE_STRING];
	int		i, pages;

	Maps_CheckInstalls();
	Maps_CheckSearch();

	// only once the engine is on the page we asked for
	if( (int)trap_Cvar_VariableValue( "maps_page" ) == s_maps.page ) {
		int total = trap_Cvar_VariableValue( "maps_total" );

		if( total ) {
			s_maps.total = total;
		}
		for( i = 0; i < MAP_SLOTS; i++ ) {
			trap_Cvar_VariableStringBuffer( va( "maps_e%d", i ), s_maps.slots[i], sizeof( s_maps.slots[i] ) );
		}
	}
	trap_Cvar_VariableStringBuffer( "maps_message", message, sizeof( message ) );
	if( !strcmp( message, "No maps found" ) || !strcmp( message, "No maps installed yet" ) ) {
		s_maps.total = 0;
	}

	for( i = 0; i < MAP_SLOTS; i++ ) {
		if( s_maps.page * MAP_SLOTS + i < s_maps.total ) {
			s_maps.cells[i].generic.flags &= ~QMF_INACTIVE;
		} else {
			s_maps.cells[i].generic.flags |= QMF_INACTIVE;
		}
	}
	if( s_maps.focusGrid && s_maps.slots[0][0] ) {
		s_maps.focusGrid = qfalse;
		if( Menu_ItemAtCursor( &s_maps.menu ) == &s_maps.type
			|| Menu_ItemAtCursor( &s_maps.menu ) == &s_maps.toggle ) {
			Menu_SetCursorToItem( &s_maps.menu, &s_maps.cells[0] );
		}
	}

	Menu_Draw( &s_maps.menu );

	if( message[0] ) {
		UI_DrawString( 320, 232, message, UI_CENTER|UI_SMALLFONT, color_white );
	}
	UI_DrawString( 320, 464, "Map data from ..::LvL (lvlworld.com)", UI_CENTER|UI_SMALLFONT, color_orange );
	pages = ( s_maps.total + MAP_SLOTS - 1 ) / MAP_SLOTS;
	if( pages ) {
		UI_DrawString( 192, 440, va( "Page %d of %d", s_maps.page + 1, pages ),
			UI_CENTER|UI_SMALLFONT, color_white );
	}
}

static sfxHandle_t Maps_Key( int key ) {
	sfxHandle_t	sound;
	void		*item = Menu_ItemAtCursor( &s_maps.menu );
	qboolean	onSearch = item == &s_maps.search;

	if( key == K_ESCAPE || key == K_MOUSE2 ) {
		Maps_Close();
		return menu_out_sound;
	}

	// A or a tap on the search box types, or searches at once with a real keyboard
	if( onSearch && ( key == K_ENTER || key == K_KP_ENTER || ( key == K_MOUSE1
		&& uis.cursorx >= s_maps.search.generic.left && uis.cursorx <= s_maps.search.generic.right
		&& uis.cursory >= s_maps.search.generic.top && uis.cursory <= s_maps.search.generic.bottom ) ) ) {
		if( !MenuField_OpenKeyboard( &s_maps.search ) && Q_stricmp( s_maps.typed, s_maps.sent ) ) {
			Maps_Search();
		}
		return menu_move_sound;
	}

	// left on the left page arrow goes to Back, and right on the right one to the
	// installed maps button
	if( item == &s_maps.prevpage && ( key == K_LEFTARROW || key == K_KP_LEFTARROW ) ) {
		Menu_SetCursorToItem( &s_maps.menu, &s_maps.back );
		return menu_move_sound;
	}
	if( item == &s_maps.nextpage && ( key == K_RIGHTARROW || key == K_KP_RIGHTARROW ) ) {
		Menu_SetCursorToItem( &s_maps.menu, &s_maps.toggle );
		return menu_move_sound;
	}
	sound = Menu_PageKey( &s_maps.menu, key, s_maps.cells, MAP_COLS, MAP_SLOTS, s_maps.total,
		&s_maps.page, NULL, NULL, Maps_Request );
	if( sound ) {
		// the cell we move to may be beyond the old page's end
		int i;

		for( i = 0; i < MAP_SLOTS; i++ ) {
			if( s_maps.page * MAP_SLOTS + i < s_maps.total ) {
				s_maps.cells[i].generic.flags &= ~QMF_INACTIVE;
			}
		}
		return sound;
	}
	return Menu_DefaultKey( &s_maps.menu, key );
}

static void Maps_Cache( void ) {
	trap_R_RegisterShaderNoMip( ART_BACK0 );
	trap_R_RegisterShaderNoMip( ART_BACK1 );
	trap_R_RegisterShaderNoMip( ART_ARROWS );
	trap_R_RegisterShaderNoMip( ART_ARROWSL );
	trap_R_RegisterShaderNoMip( ART_ARROWSR );
}

static void Maps_MenuInit( void ) {
	int i;

	memset( &s_maps, 0, sizeof( s_maps ) );
	Maps_Cache();

	s_maps.menu.wrapAround = qtrue;
	s_maps.menu.fullscreen = qtrue;
	s_maps.menu.draw = Maps_Draw;
	s_maps.menu.key = Maps_Key;
	s_maps.focusGrid = qtrue;

	s_maps.banner.generic.type	= MTYPE_BTEXT;
	s_maps.banner.generic.x		= 320;
	s_maps.banner.generic.y		= 16;
	s_maps.banner.string		= "MAPS";
	s_maps.banner.color			= color_white;
	s_maps.banner.style			= UI_CENTER;

	s_maps.type.generic.type		= MTYPE_SPINCONTROL;
	s_maps.type.generic.name		= "Game Type:";
	s_maps.type.generic.flags		= QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_maps.type.generic.id			= ID_TYPE;
	s_maps.type.generic.callback	= Maps_Event;
	s_maps.type.generic.x			= 96;
	s_maps.type.generic.y			= 24;
	s_maps.type.itemnames			= type_items;

	s_maps.sort.generic.type		= MTYPE_SPINCONTROL;
	s_maps.sort.generic.name		= "Sort:";
	s_maps.sort.generic.flags		= QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_maps.sort.generic.id			= ID_SORT;
	s_maps.sort.generic.callback	= Maps_Event;
	s_maps.sort.generic.x			= 96;
	s_maps.sort.generic.y			= 40;
	s_maps.sort.itemnames			= sort_items;

	s_maps.order.generic.type		= MTYPE_SPINCONTROL;
	s_maps.order.generic.name		= "Order:";
	s_maps.order.generic.flags		= QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_maps.order.generic.id			= ID_ORDER;
	s_maps.order.generic.callback	= Maps_Event;
	s_maps.order.generic.x			= 96;
	s_maps.order.generic.y			= 56;
	s_maps.order.itemnames			= order_items;

	s_maps.search.generic.type		= MTYPE_FIELD;
	s_maps.search.generic.name		= "Search:";
	s_maps.search.generic.flags		= QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_maps.search.generic.x			= 484;
	s_maps.search.generic.y			= 48;
	s_maps.search.field.widthInChars = 18;
	s_maps.search.field.maxchars	= 28;

	Menu_AddItem( &s_maps.menu, &s_maps.banner );
	Menu_AddItem( &s_maps.menu, &s_maps.type );
	Menu_AddItem( &s_maps.menu, &s_maps.sort );
	Menu_AddItem( &s_maps.menu, &s_maps.order );
	Menu_AddItem( &s_maps.menu, &s_maps.search );

	// between the sorting and the search, on both lists
	s_maps.add.generic.type			= MTYPE_PTEXT;
	s_maps.add.generic.flags		= QMF_CENTER_JUSTIFY|QMF_PULSEIFFOCUS;
	s_maps.add.generic.id			= ID_ADD;
	s_maps.add.generic.callback		= Maps_Event;
	s_maps.add.generic.x			= 320;
	s_maps.add.generic.y			= 54;
	s_maps.add.string				= "UPLOAD MAP";
	s_maps.add.color				= color_red;
	s_maps.add.style				= UI_CENTER|UI_SMALLFONT;
	Menu_AddItem( &s_maps.menu, &s_maps.add );

	for( i = 0; i < MAP_SLOTS; i++ ) {
		menubitmap_s *b = &s_maps.cells[i];

		b->generic.type			= MTYPE_BITMAP;
		b->generic.flags		= QMF_LEFT_JUSTIFY|QMF_NODEFAULTINIT|QMF_INACTIVE;
		b->generic.id			= ID_CELL + i;
		b->generic.callback		= Maps_Event;
		b->generic.ownerdraw	= Maps_DrawCell;
		b->generic.x			= GRID_X + ( i % MAP_COLS ) * CELL_WIDTH;
		b->generic.y			= GRID_Y + ( i / MAP_COLS ) * CELL_HEIGHT;
		b->width				= PIC_WIDTH;
		b->height				= PIC_HEIGHT + SMALLCHAR_HEIGHT;
		b->generic.left			= b->generic.x;
		b->generic.top			= b->generic.y;
		b->generic.right		= b->generic.x + b->width;
		b->generic.bottom		= b->generic.y + b->height;
		Menu_AddItem( &s_maps.menu, b );
	}

	s_maps.arrows.generic.type		= MTYPE_BITMAP;
	s_maps.arrows.generic.name		= ART_ARROWS;
	s_maps.arrows.generic.flags		= QMF_INACTIVE;
	s_maps.arrows.generic.x			= 256;
	s_maps.arrows.generic.y			= 432;
	s_maps.arrows.width				= 128;
	s_maps.arrows.height			= 32;

	s_maps.prevpage.generic.type		= MTYPE_BITMAP;
	s_maps.prevpage.generic.flags		= QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS;
	s_maps.prevpage.generic.callback	= Maps_Event;
	s_maps.prevpage.generic.id			= ID_PREVPAGE;
	s_maps.prevpage.generic.x			= 256;
	s_maps.prevpage.generic.y			= 432;
	s_maps.prevpage.width				= 64;
	s_maps.prevpage.height				= 32;
	s_maps.prevpage.focuspic			= ART_ARROWSL;

	s_maps.nextpage.generic.type		= MTYPE_BITMAP;
	s_maps.nextpage.generic.flags		= QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS;
	s_maps.nextpage.generic.callback	= Maps_Event;
	s_maps.nextpage.generic.id			= ID_NEXTPAGE;
	s_maps.nextpage.generic.x			= 317;
	s_maps.nextpage.generic.y			= 432;
	s_maps.nextpage.width				= 64;
	s_maps.nextpage.height				= 32;
	s_maps.nextpage.focuspic			= ART_ARROWSR;

	s_maps.back.generic.type		= MTYPE_BITMAP;
	s_maps.back.generic.name		= ART_BACK0;
	s_maps.back.generic.flags		= QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS;
	s_maps.back.generic.callback	= Maps_Event;
	s_maps.back.generic.id			= ID_BACK;
	s_maps.back.generic.x			= 0;
	s_maps.back.generic.y			= 480-64;
	s_maps.back.width				= 128;
	s_maps.back.height				= 64;
	s_maps.back.focuspic			= ART_BACK1;

	s_maps.toggle.generic.type		= MTYPE_PTEXT;
	s_maps.toggle.generic.flags		= QMF_CENTER_JUSTIFY|QMF_PULSEIFFOCUS;
	s_maps.toggle.generic.id		= ID_INSTALLED;
	s_maps.toggle.generic.callback	= Maps_Event;
	s_maps.toggle.generic.x			= 520;
	s_maps.toggle.generic.y			= 438;
	s_maps.toggle.string			= "INSTALLED MAPS";
	s_maps.toggle.color				= color_red;
	s_maps.toggle.style				= UI_CENTER|UI_SMALLFONT;

	Menu_AddItem( &s_maps.menu, &s_maps.arrows );
	Menu_AddItem( &s_maps.menu, &s_maps.prevpage );
	Menu_AddItem( &s_maps.menu, &s_maps.nextpage );
	Menu_AddItem( &s_maps.menu, &s_maps.back );
	Menu_AddItem( &s_maps.menu, &s_maps.toggle );
}

/*
=================
UI_MapsMenu
=================
*/
void UI_MapsMenu( void ) {
	installs = trap_Cvar_VariableValue( "maps_installs" );
	installed = qfalse;
	Maps_MenuInit();
	Maps_Request();
	UI_PushMenu( &s_maps.menu );
}
