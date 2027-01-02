/*
=======================================================================

SERVER OPTIONS

X on a server in the browser opens a pop-up with: server info, player
list, favourite and share IP.

=======================================================================
*/

#include "ui_local.h"

#define FRAME_ART		"menu/art_blueish/cut_frame"
#define ART_BACK0		"menu/art_blueish/back_0"
#define ART_BACK1		"menu/art_blueish/back_1"
#define ART_ARROWS0		"menu/art/arrows_vert_0"
#define ART_ARROWS_UP	"menu/art/arrows_vert_top"
#define ART_ARROWS_DOWN	"menu/art/arrows_vert_bot"

#define ID_INFO			10
#define ID_PLAYERS		11
#define ID_FAVOURITE	12
#define ID_SHARE		13
#define ID_BACK			14
#define ID_COPY			15
#define ID_QR			16
#define ID_SCROLL_UP	17
#define ID_SCROLL_DOWN	18

#define ADDRESS_LENGTH	64
#define MAX_LINES		80	// room for local details above the original settings
#define LINE_LENGTH		64
#define STATUS_LENGTH	4096

static vec4_t	dimColor	= { 0.0f, 0.0f, 0.0f, 0.65f };
static vec4_t	whiteColor	= { 1.0f, 1.0f, 1.0f, 1.0f };
static vec4_t	blackColor	= { 0.0f, 0.0f, 0.0f, 1.0f };

static char		serverAddress[ADDRESS_LENGTH];
static char		serverName[32];

// the pop-up
typedef struct {
	menuframework_s	menu;
	menubitmap_s	frame;
	menutext_s		info;
	menutext_s		players;
	menutext_s		favourite;
	menutext_s		share;
} popup_t;

// server info and the player list
typedef struct {
	menuframework_s	menu;
	menutext_s		banner;
	menulist_s		list;
	menubitmap_s	arrows;
	menubitmap_s	up;
	menubitmap_s	down;
	menubitmap_s	back;
	qboolean		players;
	qboolean		done;
	int				giveUpTime;
	const char		*message;
	char			status[STATUS_LENGTH];
	char			lines[MAX_LINES][LINE_LENGTH];
	int				scores[MAX_LINES];
	const char		*items[MAX_LINES];
} details_t;

// share IP, and its QR code
typedef struct {
	menuframework_s	menu;
	menubitmap_s	frame;
	menutext_s		back;
	menutext_s		copy;
	menutext_s		qr;
	char			ip[ADDRESS_LENGTH];
	char			port[8];
	qboolean		copied;
} share_t;

typedef struct {
	menuframework_s	menu;
	menutext_s		back;
	unsigned char	modules[QR_SIZE][QR_SIZE];
	qboolean		valid;
} qrscreen_t;

static popup_t	s_popup;
static details_t	s_details;
static share_t		s_share;
static qrscreen_t	s_qr;

qboolean UI_ServerPopupActive( void ) {
	return uis.activemenu == &s_popup.menu || uis.activemenu == &s_details.menu
		|| uis.activemenu == &s_share.menu || uis.activemenu == &s_qr.menu;
}


static void InitText( menutext_s *t, const char *string, int id, int x, int y,
	void (*callback)( void *self, int event ) ) {
	t->generic.type		= MTYPE_PTEXT;
	t->generic.flags	= QMF_CENTER_JUSTIFY|QMF_PULSEIFFOCUS;
	t->generic.id		= id;
	t->generic.callback	= callback;
	t->generic.x		= x;
	t->generic.y		= y;
	t->string			= (char *)string;
	t->color			= color_red;
	t->style			= UI_CENTER|UI_SMALLFONT;
}

static void InitFrame( menubitmap_s *b ) {
	b->generic.type		= MTYPE_BITMAP;
	b->generic.flags	= QMF_INACTIVE;
	b->generic.name		= FRAME_ART;
	b->generic.x		= 142;
	b->generic.y		= 118;
	b->width			= 359;
	b->height			= 256;
}

// the server browser, darkened, behind a pop-up
static void DrawBackdrop( void ) {
	ArenaServers_DrawBehind();
	UI_FillRect( 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, dimColor );
}

/*
=================
UI_SplitAddress

"1.2.3.4:27960" or "[ipv6]:27960" into the address and the port
=================
*/
void UI_SplitAddress( const char *address, char *ip, int ipSize, char *port, int portSize ) {
	const char	*colon, *p;
	int			colons, length;

	colon = NULL;
	colons = 0;
	for( p = address; *p; p++ ) {
		if( *p == ':' ) {
			colon = p;
			colons++;
		}
	}

	// a bare IPv6 address has colons but no port
	if( address[0] == '[' ) {
		if( colon && colon[-1] != ']' ) {
			colon = NULL;
		}
	}
	else if( colons != 1 ) {
		colon = NULL;
	}

	Q_strncpyz( port, colon ? colon + 1 : "27960", portSize );

	length = colon ? colon - address : strlen( address );
	p = address;
	if( p[0] == '[' && length > 2 && p[length - 1] == ']' ) {
		p++;
		length -= 2;
	}
	Q_strncpyz( ip, p, length + 1 < ipSize ? length + 1 : ipSize );
}

/*
=======================================================================
QR CODE
=======================================================================
*/

static void QrScreen_Event( void *ptr, int event ) {
	if( event == QM_ACTIVATED ) {
		UI_PopMenu();
	}
}

static void QrScreen_Draw( void ) {
	int		x, y, left, top;

	// plain black, so nothing gets in a camera's way
	UI_FillRect( 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, blackColor );

	// 8 units a module with the 4 module margin that scanners need
	left = 320 - ( QR_SIZE + 8 ) * 4;
	top = 56;
	if( s_qr.valid ) {
		UI_FillRect( left, top, ( QR_SIZE + 8 ) * 8, ( QR_SIZE + 8 ) * 8, whiteColor );
		for( y = 0; y < QR_SIZE; y++ ) {
			for( x = 0; x < QR_SIZE; x++ ) {
				if( s_qr.modules[y][x] ) {
					UI_FillRect( left + 32 + x * 8, top + 32 + y * 8, 8, 8, blackColor );
				}
			}
		}
	}
	UI_DrawString( 320, 368, s_qr.valid ? serverAddress : "Address too long for a QR code",
		UI_CENTER|UI_SMALLFONT, color_white );

	Menu_Draw( &s_qr.menu );
}

static void QrScreen_Open( void ) {
	memset( &s_qr, 0, sizeof( s_qr ) );
	s_qr.menu.fullscreen = qtrue;
	s_qr.menu.wrapAround = qtrue;
	s_qr.menu.draw = QrScreen_Draw;

	s_qr.valid = QR_Encode( serverAddress, s_qr.modules );

	InitText( &s_qr.back, "BACK", ID_BACK, 320, 404, QrScreen_Event );
	Menu_AddItem( &s_qr.menu, &s_qr.back );

	UI_PushMenu( &s_qr.menu );
}

/*
=======================================================================
SHARE IP
=======================================================================
*/

static void Share_Event( void *ptr, int event ) {
	if( event != QM_ACTIVATED ) {
		return;
	}

	switch( ((menucommon_s*)ptr)->id ) {
	case ID_BACK:
		UI_PopMenu();
		break;

	case ID_COPY:
		// kept by the game; "paste" on the specify server screen uses it
		trap_Cmd_ExecuteText( EXEC_APPEND, va( "copytoclipboard \"%s\"\n", serverAddress ) );
		s_share.copied = qtrue;
		break;

	case ID_QR:
		QrScreen_Open();
		break;
	}
}

static void Share_Draw( void ) {
	DrawBackdrop();
	Menu_Draw( &s_share.menu );

	UI_DrawString( 320, 172, "SHARE IP", UI_CENTER|UI_SMALLFONT, color_white );
	UI_DrawString( 320, 212, va( "IP: %s", s_share.ip ), UI_CENTER|UI_SMALLFONT, color_white );
	UI_DrawString( 320, 232, va( "Port: %s", s_share.port ), UI_CENTER|UI_SMALLFONT, color_white );
	if( s_share.copied ) {
		UI_DrawString( 320, 256, "Copied", UI_CENTER|UI_SMALLFONT, color_yellow );
	}
}

static void Share_Open( void ) {
	memset( &s_share, 0, sizeof( s_share ) );
	s_share.menu.fullscreen = qtrue;
	s_share.menu.wrapAround = qtrue;
	s_share.menu.draw = Share_Draw;

	UI_SplitAddress( serverAddress, s_share.ip, sizeof( s_share.ip ), s_share.port, sizeof( s_share.port ) );

	InitFrame( &s_share.frame );
	// OpenArena's frame is thicker: make room for the three buttons
	s_share.frame.generic.x = 100;
	s_share.frame.width = 440;
	InitText( &s_share.back, "BACK", ID_BACK, 228, 280, Share_Event );
	InitText( &s_share.copy, "COPY", ID_COPY, 303, 280, Share_Event );
	InitText( &s_share.qr, "SHARE QR", ID_QR, 398, 280, Share_Event );

	Menu_AddItem( &s_share.menu, &s_share.frame );
	Menu_AddItem( &s_share.menu, &s_share.back );
	Menu_AddItem( &s_share.menu, &s_share.copy );
	Menu_AddItem( &s_share.menu, &s_share.qr );

	UI_PushMenu( &s_share.menu );
}

/*
=======================================================================
SERVER INFO AND PLAYER LIST
=======================================================================
*/

// copies up to the next backslash
static const char *Details_Field( const char *p, char *out, int size ) {
	int		n;

	for( n = 0; *p && *p != '\\'; p++ ) {
		if( n < size - 1 ) {
			out[n++] = *p;
		}
	}
	out[n] = '\0';
	return p;
}

// the reply is "\key\value...\\score ping "name"\...\"
static void Details_Parse( void ) {
	const char	*p;
	char		key[64], value[64], line[128];
	char		*s, *token;
	int			n, i, score, ping;

	p = s_details.status;
	n = 0;

	// the server's settings
	while( *p == '\\' && p[1] && p[1] != '\\' ) {
		p = Details_Field( p + 1, key, sizeof( key ) );
		value[0] = '\0';
		if( *p == '\\' ) {
			p = Details_Field( p + 1, value, sizeof( value ) );
		}
		if( !s_details.players && n < MAX_LINES ) {
			Q_CleanStr( value );
			Com_sprintf( s_details.lines[n++], LINE_LENGTH, "%-24.24s %.35s", key, value );
		}
	}

	// the players, highest score first
	while( s_details.players && *p ) {
		if( *p == '\\' ) {
			p++;
			continue;
		}
		p = Details_Field( p, line, sizeof( line ) );
		if( n >= MAX_LINES ) {
			continue;
		}
		s = line;
		token = COM_Parse( &s );
		score = atoi( token );
		token = COM_Parse( &s );
		ping = atoi( token );
		token = COM_Parse( &s );

		for( i = n; i > 0 && s_details.scores[i - 1] < score; i-- ) {
			s_details.scores[i] = s_details.scores[i - 1];
			strcpy( s_details.lines[i], s_details.lines[i - 1] );
		}
		s_details.scores[i] = score;
		Com_sprintf( s_details.lines[i], LINE_LENGTH, "%5i %5i  %s", score, ping, token );
		n++;
	}

	s_details.list.numitems = n;
	if( !n ) {
		s_details.message = s_details.players ? "No players." : "No information.";
	}
}

static void Details_Draw( void ) {
	if( !s_details.done ) {
		if( trap_LAN_ServerStatus( serverAddress, s_details.status, sizeof( s_details.status ) ) ) {
			s_details.done = qtrue;
			s_details.message = NULL;
			Details_Parse();
		}
		else if( uis.realtime > s_details.giveUpTime ) {
			s_details.done = qtrue;
			s_details.message = "No response from the server.";
		}
	}

	Menu_Draw( &s_details.menu );

	UI_DrawString( 320, 56, serverName, UI_CENTER|UI_SMALLFONT, color_white );
	if( s_details.players ) {
		UI_DrawString( s_details.list.generic.x, 80, "Score  Ping  Name", UI_LEFT|UI_SMALLFONT, color_red );
	}
	if( s_details.message ) {
		UI_DrawString( 320, 220, s_details.message, UI_CENTER|UI_SMALLFONT, color_white );
	}
}

static void Details_Event( void *ptr, int event ) {
	if( event != QM_ACTIVATED ) {
		return;
	}

	switch( ((menucommon_s*)ptr)->id ) {
	case ID_SCROLL_UP:
		ScrollList_Key( &s_details.list, K_UPARROW );
		break;

	case ID_SCROLL_DOWN:
		ScrollList_Key( &s_details.list, K_DOWNARROW );
		break;

	case ID_BACK:
		UI_PopMenu();
		break;
	}
}

static void Details_Open( qboolean players ) {
	int		i;

	memset( &s_details, 0, sizeof( s_details ) );
	s_details.menu.fullscreen = qtrue;
	s_details.menu.wrapAround = qtrue;
	s_details.menu.draw = Details_Draw;
	s_details.players = players;
	s_details.message = "Asking the server...";
	s_details.giveUpTime = uis.realtime + 4000;

	trap_R_RegisterShaderNoMip( ART_ARROWS_UP );
	trap_R_RegisterShaderNoMip( ART_ARROWS_DOWN );

	s_details.banner.generic.type	= MTYPE_BTEXT;
	s_details.banner.generic.x		= 320;
	s_details.banner.generic.y		= 16;
	s_details.banner.string			= players ? "PLAYER LIST" : "SERVER INFO";
	s_details.banner.color			= color_white;
	s_details.banner.style			= UI_CENTER;

	for( i = 0; i < MAX_LINES; i++ ) {
		s_details.items[i] = s_details.lines[i];
	}
	s_details.list.generic.type		= MTYPE_SCROLLLIST;
	s_details.list.generic.flags	= QMF_HIGHLIGHT_IF_FOCUS;
	s_details.list.generic.x		= 72;
	s_details.list.generic.y		= 100;
	s_details.list.width			= 61;
	s_details.list.height			= 17;
	s_details.list.itemnames		= s_details.items;

	s_details.arrows.generic.type	= MTYPE_BITMAP;
	s_details.arrows.generic.name	= ART_ARROWS0;
	s_details.arrows.generic.flags	= QMF_LEFT_JUSTIFY|QMF_INACTIVE;
	s_details.arrows.generic.x		= 512+48;
	s_details.arrows.generic.y		= 240-64+16;
	s_details.arrows.width			= 64;
	s_details.arrows.height			= 128;

	s_details.up.generic.type		= MTYPE_BITMAP;
	s_details.up.generic.flags		= QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_MOUSEONLY;
	s_details.up.generic.callback	= Details_Event;
	s_details.up.generic.id			= ID_SCROLL_UP;
	s_details.up.generic.x			= 512+48;
	s_details.up.generic.y			= 240-64+16;
	s_details.up.width				= 64;
	s_details.up.height				= 64;
	s_details.up.focuspic			= ART_ARROWS_UP;

	s_details.down.generic.type		= MTYPE_BITMAP;
	s_details.down.generic.flags	= QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_MOUSEONLY;
	s_details.down.generic.callback	= Details_Event;
	s_details.down.generic.id		= ID_SCROLL_DOWN;
	s_details.down.generic.x		= 512+48;
	s_details.down.generic.y		= 240+16;
	s_details.down.width			= 64;
	s_details.down.height			= 64;
	s_details.down.focuspic			= ART_ARROWS_DOWN;

	s_details.back.generic.type		= MTYPE_BITMAP;
	s_details.back.generic.name		= ART_BACK0;
	s_details.back.generic.flags	= QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS;
	s_details.back.generic.callback	= Details_Event;
	s_details.back.generic.id		= ID_BACK;
	s_details.back.generic.x		= 0;
	s_details.back.generic.y		= 480-64;
	s_details.back.width			= 128;
	s_details.back.height			= 64;
	s_details.back.focuspic			= ART_BACK1;

	Menu_AddItem( &s_details.menu, &s_details.banner );
	Menu_AddItem( &s_details.menu, &s_details.arrows );
	Menu_AddItem( &s_details.menu, &s_details.up );
	Menu_AddItem( &s_details.menu, &s_details.down );
	Menu_AddItem( &s_details.menu, &s_details.list );
	Menu_AddItem( &s_details.menu, &s_details.back );

	// drop any older answer
	trap_LAN_ServerStatus( NULL, NULL, 0 );

	UI_PushMenu( &s_details.menu );
}

/*
=======================================================================
THE POP-UP
=======================================================================
*/

static void Popup_Event( void *ptr, int event ) {
	if( event != QM_ACTIVATED ) {
		return;
	}

	switch( ((menucommon_s*)ptr)->id ) {
	case ID_INFO:
		Details_Open( qfalse );
		break;

	case ID_PLAYERS:
		Details_Open( qtrue );
		break;

	case ID_FAVOURITE:
		UI_PopMenu();
		ArenaServers_ToggleFavourite( serverAddress );
		break;

	case ID_SHARE:
		Share_Open();
		break;
	}
}

static void Popup_Draw( void ) {
	DrawBackdrop();
	Menu_Draw( &s_popup.menu );
	UI_DrawString( 320, 168, serverName, UI_CENTER|UI_SMALLFONT, color_white );
}

/*
=================
UI_ServerPopupMenu
=================
*/
void UI_ServerPopupMenu( const char *address, const char *name ) {
	const char	*favourite;

	Q_strncpyz( serverAddress, address, sizeof( serverAddress ) );
	Q_strncpyz( serverName, name[0] ? name : address, sizeof( serverName ) );

	memset( &s_popup, 0, sizeof( s_popup ) );
	trap_R_RegisterShaderNoMip( FRAME_ART );
	s_popup.menu.fullscreen = qtrue;
	s_popup.menu.wrapAround = qtrue;
	s_popup.menu.draw = Popup_Draw;

	if( ArenaServers_IsFavourite( serverAddress ) ) {
		favourite = "REMOVE FAVORITE";
	}
	else if( ArenaServers_CanAddFavourite() ) {
		favourite = "FAVORITE";
	}
	else {
		favourite = "FAVORITES FULL";
	}

	InitFrame( &s_popup.frame );
	InitText( &s_popup.info, "SERVER INFO", ID_INFO, 320, 200, Popup_Event );
	InitText( &s_popup.players, "PLAYER LIST", ID_PLAYERS, 320, 228, Popup_Event );
	InitText( &s_popup.favourite, favourite, ID_FAVOURITE, 320, 256, Popup_Event );
	InitText( &s_popup.share, "SHARE IP", ID_SHARE, 320, 284, Popup_Event );
	if( !ArenaServers_IsFavourite( serverAddress ) && !ArenaServers_CanAddFavourite() ) {
		s_popup.favourite.generic.flags |= QMF_GRAYED;
	}

	Menu_AddItem( &s_popup.menu, &s_popup.frame );
	Menu_AddItem( &s_popup.menu, &s_popup.info );
	Menu_AddItem( &s_popup.menu, &s_popup.players );
	Menu_AddItem( &s_popup.menu, &s_popup.favourite );
	Menu_AddItem( &s_popup.menu, &s_popup.share );

	UI_PushMenu( &s_popup.menu );
}
