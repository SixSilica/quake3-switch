/*
===========================================================================
A menu cursor for each split-screen player.

A menu only has one cursor of its own, so these are drawn here instead, and
the menu's one is moved (unseen) to whichever player is using theirs, which is
what makes it highlight and click for them. Player 1 is red, then yellow,
green and blue, made from the menu's own cursor picture.

On the list of players everyone has a highlight of their own as well: the menu
is told whose input it is getting (nx_split_player) and the menu's own cursor
stays with player 1.

The UI says which picture that is (nx_cursorImage), where its cursor is
(nx_cursorx, nx_cursory) and whose screen is up (nx_split_menu). A UI that
says nothing, such as a mod's, keeps its own cursor as it was.

This program is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free Software
Foundation; either version 2 of the License, or (at your option) any later
version.
===========================================================================
*/

#ifdef __SWITCH__	// split screen cursors

#include "client.h"

#define CURSOR_PLAYERS	4
#define CURSOR_SIZE		32.0f	// as the menus draw theirs, in 640x480 units
#define CURSOR_FAINT	0.6f	// a player who can't use this screen
#define CURSOR_SHOWN	3000	// ms without moving before one is hidden
#define CURSOR_BUSY		250		// ms a moving cursor keeps the highlight
#define CURSOR_NUDGE	4		// this much travel is moving, not a shaky hand
#define MENU_ALL		5		// nx_split_menu: everyone's screen

static const byte cursorColors[CURSOR_PLAYERS + 1][3] = {
	{ 0, 0, 0 }, { 255, 0, 0 }, { 255, 225, 0 }, { 0, 220, 0 }, { 40, 130, 255 }
};

typedef struct {
	float		x, y;		// where it is while the menu's cursor is elsewhere
	qboolean	placed;
	int			travel;
	int			travelStart;
	int			moved;		// when it last moved on purpose
	qboolean	keys;		// last got around with the D-pad
	int			shownUntil;	// hidden from then, unless it moves
	cursorStep_t stick;
} playerCursor_t;

typedef struct {
	char		image[MAX_QPATH];
	qhandle_t	shader;
} cursorShader_t;

static playerCursor_t	cursors[CURSOR_PLAYERS + 1];	// [0] is not used
static cursorShader_t	menuShaders[CURSOR_PLAYERS + 1];
static cursorShader_t	aimShaders[CURSOR_PLAYERS + 1];
static int				owner = 1;	// whose cursor the menu's own is standing in for
static int				holder;		// who is holding a click down
static int				clicker;	// whose press is on its way to the menu
static int				clickerTime;

static qhandle_t CL_Cursor_Tinted( cursorShader_t *s, const char *image, int player ) {
	static int	serial;

	if ( strcmp( s->image, image ) ) {
		Q_strncpyz( s->image, image, sizeof( s->image ) );
		s->shader = re.RegisterTintedShader( image, va( "*nxcursor%i", serial++ ), cursorColors[player] );
	}
	return s->shader;
}

// the crosshair of wii-style aiming in a match
qhandle_t CL_Cursor_AimShader( int player ) {
	return CL_Cursor_Tinted( &aimShaders[player], "menu/art/3_cursor2", player );
}

// the renderer was restarted, and took its shaders with it
void CL_Cursor_Reset( void ) {
	int		player;

	Com_Memset( menuShaders, 0, sizeof( menuShaders ) );
	Com_Memset( aimShaders, 0, sizeof( aimShaders ) );
	// now, rather than in the middle of a match
	for ( player = 1; player <= CURSOR_PLAYERS; player++ ) {
		CL_Cursor_AimShader( player );
	}
}

// the menus are being unloaded
void CL_Cursor_UIShutdown( void ) {
	Cvar_Set( "nx_cursorImage", "" );
	Cvar_Set( "nx_hidecursor", "0" );
	Cvar_Set( "nx_split_menu", "0" );
	Com_Memset( cursors, 0, sizeof( cursors ) );
	owner = 1;
	holder = clicker = 0;
}

// whether a menu with these cursors is up
qboolean CL_Cursor_Handles( void ) {
	const int	catcher = Key_GetCatcher();

	return !CL_Lobby_Open() && uivm && menuShaders[1].shader && ( catcher & KEYCATCH_UI ) && !( catcher & KEYCATCH_CONSOLE );
}

// whether a player can highlight and click on the screen that is up
qboolean CL_Cursor_CanAct( int player ) {
	const int	menu = Cvar_VariableIntegerValue( "nx_split_menu" );

	return player == 1 || menu == MENU_ALL || menu == player;
}

// the list of players is everyone's at once: players 2 to 4 don't share the
// menu's own highlight there, but have one each
qboolean CL_Cursor_OwnHighlight( int player ) {
	return player > 1 && CL_Cursor_Handles() && Cvar_VariableIntegerValue( "nx_split_menu" ) == MENU_ALL;
}

// whether a player's cursor is out, although it may be hidden until it moves
static qboolean CL_Cursor_Out( int player ) {
	int		pad;

	// a mouse or keyboard brings player 1's out
	if ( player == 1 && ( Cvar_VariableIntegerValue( "in_splitKeyboard" ) || IN_MouseInUse() ) ) {
		return qtrue;
	}
	// and so does a finger on the touchscreen, for a while
	if ( player == 1 && ( Cvar_VariableIntegerValue( "nx_touch" ) || cursors[1].shownUntil > Sys_Milliseconds() ) ) {
		return qtrue;
	}
	// in a match the others are playing, and have menus of their own
	if ( player > 1 && CL_Local_Shared() ) {
		return qfalse;
	}
	pad = CL_Split_PlayerPad( player );
	return pad >= 0 && IN_SplitPadName( pad )[0]
		&& ( CL_Split_Pointer( player ) || cursors[player].shownUntil > Sys_Milliseconds() );
}

static qboolean CL_Cursor_Visible( int player ) {
	return CL_Cursor_Out( player ) && ( player == 1 || cursors[player].shownUntil > Sys_Milliseconds() );
}

// brings a cursor out for a while, or puts it away
void CL_Cursor_Show( int player, qboolean show ) {
	cursors[player].shownUntil = show ? Sys_Milliseconds() + CURSOR_SHOWN : 0;
}

// how far a cursor can go past each side of the 4:3 screen on a wide one
static int CL_Cursor_Bias( void ) {
	const float	vw = cls.glconfig.vidWidth;
	const float	vh = cls.glconfig.vidHeight;

	if ( vh > 0.0f && vw * 480.0f > vh * 640.0f ) {
		return (int)( 0.5f * ( vw - vh * ( 640.0f / 480.0f ) ) / ( vh / 480.0f ) );
	}
	return 0;
}

static void CL_Cursor_MenuPosition( float *x, float *y ) {
	*x = Cvar_VariableValue( "nx_cursorx" );
	*y = Cvar_VariableValue( "nx_cursory" );
}

static void CL_Cursor_Place( int player ) {
	playerCursor_t	*c = &cursors[player];

	if ( !c->placed ) {
		c->x = 320 + ( player - 1 ) * 40;
		c->y = 240;
		c->placed = qtrue;
	}
}

// moves the menu's own cursor to a player's (also so it looks at what is there)
static void CL_Cursor_Warp( int player ) {
	float	x, y;

	CL_Cursor_MenuPosition( &x, &y );
	VM_Call( uivm, UI_MOUSE_EVENT, (int)floor( cursors[player].x + 0.5f ) - (int)x,
		(int)floor( cursors[player].y + 0.5f ) - (int)y );
}

// hands the menu's cursor to another player
static void CL_Cursor_Give( int player ) {
	if ( player == owner ) {
		return;
	}
	CL_Cursor_MenuPosition( &cursors[owner].x, &cursors[owner].y );
	cursors[owner].placed = qtrue;
	CL_Cursor_Place( player );
	owner = player;
	CL_Cursor_Warp( player );
}

// passes on what a player with their own highlight did
static void CL_Cursor_Tell( int player, int event, int a, int b ) {
	CL_Cursor_Give( 1 );
	Cvar_SetValue( "nx_split_player", player );
	VM_Call( uivm, event, a, b );
	Cvar_Set( "nx_split_player", "0" );
}

static void CL_Cursor_PointAt( int player ) {
	float	x, y;

	CL_Cursor_Give( 1 );
	CL_Cursor_MenuPosition( &x, &y );
	CL_Cursor_Tell( player, UI_MOUSE_EVENT, (int)floor( cursors[player].x + 0.5f ) - (int)x,
		(int)floor( cursors[player].y + 0.5f ) - (int)y );
}

// a button pressed by a player with their own highlight
void CL_Cursor_PlayerKey( int player, int key ) {
	if ( key == K_MOUSE1 ) {
		// a click is for what they are pointing at
		if ( !CL_Cursor_Out( player ) ) {
			return;
		}
		CL_Cursor_Show( player, qtrue );
		CL_Cursor_Place( player );
		CL_Cursor_PointAt( player );
	}
	CL_Cursor_Tell( player, UI_KEY_EVENT, key, qtrue );
}

// a controller has moved its player's cursor
void CL_Cursor_Move( int player, int dx, int dy ) {
	playerCursor_t	*c = &cursors[player];
	const int		now = Sys_Milliseconds();
	const int		bias = CL_Cursor_Bias();

	if ( !CL_Cursor_Handles() ) {
		return;
	}
	CL_Cursor_Place( player );

	if ( now - c->travelStart > CURSOR_BUSY ) {
		c->travel = 0;
		c->travelStart = now;
	}
	c->travel += abs( dx ) + abs( dy );
	if ( c->travel >= CURSOR_NUDGE ) {
		c->moved = now;
		c->keys = qfalse;
		c->shownUntil = now + CURSOR_SHOWN;
	}

	if ( player == owner && !CL_Cursor_OwnHighlight( player ) ) {
		VM_Call( uivm, UI_MOUSE_EVENT, dx, dy );
		return;
	}

	c->x = Com_Clamp( -bias, 640 + bias, c->x + dx );
	c->y = Com_Clamp( 0, 480, c->y + dy );

	if ( CL_Cursor_OwnHighlight( player ) ) {
		if ( c->moved == now ) {
			CL_Cursor_PointAt( player );
		}
		return;
	}

	// take the highlight, unless someone else is busy with it
	if ( c->moved == now && CL_Cursor_CanAct( player ) && !holder && !Key_IsDown( K_MOUSE1 )
		&& !Cvar_VariableIntegerValue( "nx_touch" ) && now - cursors[owner].moved > CURSOR_BUSY ) {
		CL_Cursor_Give( player );
	}
}

// the left stick moves one too, and shows it for a while if the pointer is off
// A stick reports a speed, unlike mouse and pointer deltas. Preserve the
// old 60 Hz response and keep fractions separately for each cursor.
void CL_Cursor_ScaleStick( cursorStep_t *step, int *dx, int *dy ) {
	const unsigned now = Sys_Milliseconds();
	const unsigned elapsed = now - step->time;
	int *axis[2] = { dx, dy };
	int i;

	if ( !step->active || (unsigned)cls.framecount - step->frame != 1 || elapsed > 100 ) {
		// First motion, missed input or a stall: just one normal step.
		step->remainder[0] = step->remainder[1] = 0;
	} else {
		for ( i = 0; i < 2; i++ ) {
			int delta = *axis[i] * 60 * (int)elapsed;
			int carry = step->remainder[i];

			if ( ( *axis[i] > 0 && carry > 0 ) || ( *axis[i] < 0 && carry < 0 ) ) {
				delta += carry;
			}
			*axis[i] = delta / 1000;
			step->remainder[i] = delta % 1000;
		}
	}
	step->active = *dx || *dy || step->remainder[0] || step->remainder[1];
	step->time = now;
	step->frame = cls.framecount;
}

void CL_Cursor_Stick( int player, int dx, int dy ) {
	CL_Cursor_ScaleStick( &cursors[player].stick, &dx, &dy );
	if ( !dx && !dy ) {
		return;
	}
	CL_Cursor_Show( player, qtrue );
	CL_Cursor_Move( player, dx, dy );
}

void CL_Cursor_Centre( int player ) {
	if ( !CL_Cursor_Handles() ) {
		return;
	}
	cursors[player].x = 320;
	cursors[player].y = 240;
	cursors[player].placed = qtrue;
	CL_Cursor_Show( player, qtrue );
	if ( CL_Cursor_OwnHighlight( player ) ) {
		CL_Cursor_PointAt( player );
	} else if ( player == owner ) {
		CL_Cursor_Warp( player );
	}
}

// a player pressed select, or fire for a click: the key itself follows
void CL_Cursor_Press( int player, qboolean click ) {
	if ( !CL_Cursor_Handles() || !CL_Cursor_CanAct( player ) || !CL_Cursor_Out( player ) ) {
		return;
	}
	// select after the D-pad is for what the D-pad highlighted
	if ( !click && cursors[player].keys ) {
		return;
	}
	clicker = player;
	clickerTime = Sys_Milliseconds();
	CL_Cursor_Show( player, qtrue );
}

void CL_Cursor_Navigated( int player ) {
	cursors[player].keys = qtrue;
}

// a key is about to reach the menu
void CL_Cursor_KeyEvent( int key, qboolean down ) {
	if ( ( key != K_MOUSE1 && key != K_ENTER ) || !CL_Cursor_Handles() ) {
		return;
	}
	if ( !down ) {
		holder = 0;
	} else if ( clicker ) {
		CL_Cursor_Give( clicker );
		holder = clicker;
		clicker = 0;
	}
}

// the mouse or a finger is about to move the menu's cursor: they are player 1's
void CL_Cursor_MouseEvent( void ) {
	if ( !CL_Cursor_Handles() ) {
		return;
	}
	CL_Cursor_Give( 1 );
	CL_Cursor_Show( 1, qtrue );
	cursors[1].moved = Sys_Milliseconds();
	cursors[1].keys = qfalse;
}

void CL_Cursor_Frame( void ) {
	const char	*image = Cvar_VariableString( "nx_cursorImage" );
	qboolean	ready = uivm && image[0];
	int			player;

	for ( player = 1; ready && player <= CURSOR_PLAYERS; player++ ) {
		ready = CL_Cursor_Tinted( &menuShaders[player], image, player ) != 0;
	}
	if ( !ready ) {
		menuShaders[1].shader = 0;
	}
	// without the pictures the menu goes on drawing its own
	if ( ready != ( Cvar_VariableIntegerValue( "nx_hidecursor" ) != 0 ) ) {
		Cvar_Set( "nx_hidecursor", ready ? "1" : "0" );
	}

	if ( !CL_Cursor_Handles() ) {
		holder = clicker = 0;
		return;
	}
	// a press that never became a click (the menu took it for something else)
	if ( clicker && Sys_Milliseconds() - clickerTime > 100 ) {
		clicker = 0;
	}
	// whoever can't use the menu's cursor any more gives it back to player 1
	if ( owner != 1 && ( !CL_Cursor_CanAct( owner ) || CL_Cursor_OwnHighlight( owner ) || CL_Local_Shared()
		|| CL_Split_PlayerPad( owner ) < 0 || !IN_SplitPadName( CL_Split_PlayerPad( owner ) )[0] ) ) {
		holder = 0;
		CL_Cursor_Give( 1 );
	}
}

static void CL_Cursor_Color( float r, float g, float b, float a ) {
	vec4_t	color;

	color[0] = r;
	color[1] = g;
	color[2] = b;
	color[3] = a;
	re.SetColor( color );
}

static void CL_Cursor_Text( float x, float y, float size, const char *s ) {
	for ( ; *s; s++, x += size ) {
		const float	row = ( *s >> 4 ) * 0.0625f;
		const float	col = ( *s & 15 ) * 0.0625f;

		re.DrawStretchPic( x, y, size, size, col, row, col + 0.0625f, row + 0.0625f, cls.charSetShader );
	}
}

// "P2" and so on, beside the cursor
static void CL_Cursor_Label( int player, float x, float y, float scale, float alpha ) {
	const float	size = 10.0f * scale;
	char		text[3];

	text[0] = 'P';
	text[1] = '0' + player;
	text[2] = '\0';
	x = Com_Clamp( 0, cls.glconfig.vidWidth - 2 * size, x );
	y = Com_Clamp( 0, cls.glconfig.vidHeight - size, y );

	CL_Cursor_Color( 0, 0, 0, alpha );
	CL_Cursor_Text( x + scale, y + scale, size, text );

	CL_Cursor_Color( cursorColors[player][0] / 255.0f, cursorColors[player][1] / 255.0f,
		cursorColors[player][2] / 255.0f, alpha );
	CL_Cursor_Text( x, y, size, text );
}

void CL_Cursor_Draw( void ) {
	const float	vw = cls.glconfig.vidWidth;
	const float	vh = cls.glconfig.vidHeight;
	float		xscale, yscale, left = 0.0f;
	int			player;

	if ( !CL_Cursor_Handles() ) {
		return;
	}

	// menus are 4:3, in the middle of a wide screen
	yscale = vh / 480.0f;
	xscale = vw / 640.0f;
	if ( vw * 480.0f > vh * 640.0f ) {
		xscale = yscale;
		left = 0.5f * ( vw - vh * ( 640.0f / 480.0f ) );
	}

	// player 1's last, so it is on top
	for ( player = CURSOR_PLAYERS; player >= 1; player-- ) {
		float	x, y, alpha;

		if ( !CL_Cursor_Visible( player ) ) {
			continue;
		}
		if ( player == owner ) {
			CL_Cursor_MenuPosition( &x, &y );
		} else {
			CL_Cursor_Place( player );
			x = cursors[player].x;
			y = cursors[player].y;
		}
		x = left + x * xscale;
		y *= yscale;

		alpha = CL_Cursor_CanAct( player ) ? 1.0f : CURSOR_FAINT;
		CL_Cursor_Color( 1, 1, 1, alpha );
		re.DrawStretchPic( x - CURSOR_SIZE * 0.5f * xscale, y - CURSOR_SIZE * 0.5f * yscale,
			CURSOR_SIZE * xscale, CURSOR_SIZE * yscale, 0, 0, 1, 1, menuShaders[player].shader );

		if ( player > 1 ) {
			CL_Cursor_Label( player, x + 9 * xscale, y - 19 * yscale, yscale, alpha );
		}
	}
	re.SetColor( NULL );
}

#endif
