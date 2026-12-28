/*
===========================================================================
Setup > Split-Screen, for Quake 3 and OpenArena (oa/q3_ui/ui_splitscreen.c
includes this file).

The main screen connects controllers and lists the players. Each player has a
page leading to the ordinary Player and Controls screens. For players 2 to 4
the engine loads their settings first ("splitprofile") and saves them on the
way back (cl_nxsplit.c).

This program is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free Software
Foundation; either version 2 of the License, or (at your option) any later
version.
===========================================================================
*/

#include "ui_local.h"

#ifdef SPLIT_OPENARENA
#define ART_DIR			"menu/art_blueish/"
#else
#define ART_DIR			"menu/art/"
#endif

#define ART_BACK0		ART_DIR "back_0"
#define ART_BACK1		ART_DIR "back_1"
#define ART_FRAMEL		ART_DIR "frame2_l"
#define ART_FRAMER		ART_DIR "frame1_r"

#define PLAYERS			4
#define ROW_Y			192
#define ROW_HEIGHT		50

#define ID_CONNECT		10
#define ID_KEYBOARD		11
#define ID_PLAYERSETUP	12
#define ID_CONTROLSETUP	13
#define ID_BACK			14
#define ID_DEFAULTS		15
#define ID_DISCONNECT	16
#define ID_PLAYER1		20		// to ID_PLAYER1 + PLAYERS - 1

typedef struct {
	menuframework_s	menu;
	menubitmap_s	framel;
	menubitmap_s	framer;
	menutext_s		connect;
	menulist_s		keyboard;
	menutext_s		players[PLAYERS];
	menubitmap_s	back;

	char			names[PLAYERS][12];
	char			devices[PLAYERS][32];
} splitMenu_t;

typedef struct {
	menuframework_s	menu;
	menubitmap_s	framel;
	menubitmap_s	framer;
	menutext_s		setupplayer;
	menutext_s		setupcontrols;
	menutext_s		defaults;
	menutext_s		disconnect;
	menubitmap_s	back;

	int				player;
	char			title[12];
} splitPlayerMenu_t;

static splitMenu_t			s_split;
static splitPlayerMenu_t	s_splitplayer;

static const char *split_devices[] = { "Controller", "Keyboard and Mouse", NULL };

// each player's color, as their cursor has it (cl_nxcursor.c)
static vec4_t	split_colors[PLAYERS] = {
	{ 1.00f, 0.00f, 0.00f, 1.00f },		// red
	{ 1.00f, 0.88f, 0.00f, 1.00f },		// yellow
	{ 0.00f, 0.86f, 0.00f, 1.00f },		// green
	{ 0.16f, 0.51f, 1.00f, 1.00f }		// blue
};

static void Split_InitFrame( menuframework_s *menu, menubitmap_s *framel, menubitmap_s *framer,
		menubitmap_s *back, void (*callback)( void *, int ) ) {
	framel->generic.type		= MTYPE_BITMAP;
	framel->generic.name		= ART_FRAMEL;
	framel->generic.flags		= QMF_INACTIVE;
	framel->generic.x			= 0;
	framel->generic.y			= 78;
	framel->width				= 256;
	framel->height				= 329;

	framer->generic.type		= MTYPE_BITMAP;
	framer->generic.name		= ART_FRAMER;
	framer->generic.flags		= QMF_INACTIVE;
	framer->generic.x			= 376;
	framer->generic.y			= 76;
	framer->width				= 256;
	framer->height				= 334;

	back->generic.type			= MTYPE_BITMAP;
	back->generic.name			= ART_BACK0;
	back->generic.flags			= QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS;
	back->generic.id			= ID_BACK;
	back->generic.callback		= callback;
	back->generic.x				= 0;
	back->generic.y				= 480-64;
	back->width					= 128;
	back->height				= 64;
	back->focuspic				= ART_BACK1;

	Menu_AddItem( menu, framel );
	Menu_AddItem( menu, framer );
}

static void Split_InitText( menuframework_s *menu, menutext_s *t, char *string, int id, int y,
		void (*callback)( void *, int ) ) {
	t->generic.type			= MTYPE_PTEXT;
	t->generic.flags		= QMF_CENTER_JUSTIFY|QMF_PULSEIFFOCUS;
	t->generic.id			= id;
	t->generic.callback		= callback;
	t->generic.x			= 320;
	t->generic.y			= y;
	t->string				= string;
	t->color				= color_red;
	t->style				= UI_CENTER;
	Menu_AddItem( menu, t );
}

// whose screen is up, for the controllers' cursors: 0 not one of these,
// 1 to 4 that player's, 5 the list of players, which is everyone's
int UI_SplitScreen_Cursors( void ) {
	int		i, whose = 0;

	for ( i = 0; i < uis.menusp; i++ ) {
		if ( uis.stack[i] == &s_split.menu ) {
			whose = 5;
		} else if ( uis.stack[i] == &s_splitplayer.menu ) {
			whose = s_splitplayer.player;
		}
	}
	return whose;
}

// puts player 1's settings back, if someone else's are still loaded
static void Split_Done( void ) {
	if ( trap_Cvar_VariableValue( "nx_split_editing" ) ) {
		trap_Cmd_ExecuteText( EXEC_NOW, "splitprofile 0\n" );
	}
}

/*
=================
A player's page
=================
*/
static void SplitDefaults_Draw( void ) {
	UI_DrawProportionalString( 320, 356, va( "This only resets Player %i.", s_splitplayer.player ),
		UI_CENTER|UI_SMALLFONT, color_yellow );
}

static void SplitDefaults_Action( qboolean result ) {
	if ( result && s_splitplayer.player > 1 ) {
		trap_Cmd_ExecuteText( EXEC_NOW, va( "splitprofile %i defaults\n", s_splitplayer.player ) );
	}
}

static void SplitDisconnect_Draw( void ) {
	UI_DrawProportionalString( 320, 356, "Press a button on it to reconnect.",
		UI_CENTER|UI_SMALLFONT, color_yellow );
}

static void SplitDisconnect_Action( qboolean result ) {
	if ( result ) {
		trap_Cmd_ExecuteText( EXEC_APPEND, va( "nx_disconnect %i\n", s_splitplayer.player ) );
	}
}

// only a controller that is there and isn't part of the console can be turned off
static qboolean Split_CanDisconnect( const char *device ) {
	return device[0] && strcmp( device, "Handheld" ) && strcmp( device, "Keyboard and Mouse" );
}

static void SplitPlayer_Event( void *ptr, int event ) {
	const int	id = ((menucommon_s*)ptr)->id;

	if ( event != QM_ACTIVATED ) {
		return;
	}

	switch ( id ) {
	case ID_PLAYERSETUP:
	case ID_CONTROLSETUP:
		// player 1's settings are the ones already loaded
		if ( s_splitplayer.player > 1 ) {
			trap_Cmd_ExecuteText( EXEC_NOW, va( "splitprofile %i\n", s_splitplayer.player ) );
		}
		if ( id == ID_PLAYERSETUP ) {
			UI_PlayerSettingsMenu();
		} else {
			UI_ControlsMenu();
		}
		break;

	case ID_DEFAULTS:
		UI_ConfirmMenu( "SET TO DEFAULTS?", SplitDefaults_Draw, SplitDefaults_Action );
		break;

	case ID_DISCONNECT:
		UI_ConfirmMenu( "DISCONNECT?", SplitDisconnect_Draw, SplitDisconnect_Action );
		break;

	case ID_BACK:
		UI_PopMenu();
		break;
	}
}

static void SplitPlayer_Draw( void ) {
	char	device[32];

	// back from the Player or Controls screen: save what was changed there
	Split_Done();

	trap_Cvar_VariableStringBuffer( va( "nx_split_player%i", s_splitplayer.player ),
		device, sizeof( device ) );

	if ( Split_CanDisconnect( device ) ) {
		s_splitplayer.disconnect.generic.flags &= ~(QMF_HIDDEN|QMF_INACTIVE);
	} else {
		s_splitplayer.disconnect.generic.flags |= QMF_HIDDEN|QMF_INACTIVE;
	}

	Menu_Draw( &s_splitplayer.menu );

	UI_DrawProportionalString( 320, 20, s_splitplayer.title, UI_CENTER|UI_BIGFONT,
		split_colors[s_splitplayer.player - 1] );
	UI_DrawString( 320, 60, device[0] ? device : "Not Connected", UI_CENTER|UI_SMALLFONT, color_white );
	UI_DrawString( 320, 384, s_splitplayer.player > 1
		? va( "Saved for Player %i", s_splitplayer.player )
		: "The same settings as Setup > Player and Controls",
		UI_CENTER|UI_SMALLFONT, color_white );
}

static void SplitPlayer_Open( int player ) {
	memset( &s_splitplayer, 0, sizeof( s_splitplayer ) );
	s_splitplayer.player = player;
	Com_sprintf( s_splitplayer.title, sizeof( s_splitplayer.title ), "PLAYER %i", player );
	s_splitplayer.menu.fullscreen = qtrue;
	s_splitplayer.menu.wrapAround = qtrue;
	s_splitplayer.menu.draw = SplitPlayer_Draw;

	Split_InitFrame( &s_splitplayer.menu, &s_splitplayer.framel, &s_splitplayer.framer,
		&s_splitplayer.back, SplitPlayer_Event );
	Split_InitText( &s_splitplayer.menu, &s_splitplayer.setupplayer, "PLAYER",
		ID_PLAYERSETUP, 190, SplitPlayer_Event );
	Split_InitText( &s_splitplayer.menu, &s_splitplayer.setupcontrols, "CONTROLS",
		ID_CONTROLSETUP, 236, SplitPlayer_Event );
	// player 1's are reset by Setup > Defaults
	if ( player > 1 ) {
		Split_InitText( &s_splitplayer.menu, &s_splitplayer.defaults, "DEFAULTS",
			ID_DEFAULTS, 282, SplitPlayer_Event );
	}
	Split_InitText( &s_splitplayer.menu, &s_splitplayer.disconnect, "DISCONNECT CONTROLLER",
		ID_DISCONNECT, player > 1 ? 328 : 282, SplitPlayer_Event );
	Menu_AddItem( &s_splitplayer.menu, &s_splitplayer.back );

	UI_PushMenu( &s_splitplayer.menu );
}

/*
=================
The list of players
=================
*/
static void Split_Event( void *ptr, int event ) {
	const int	id = ((menucommon_s*)ptr)->id;

	if ( event != QM_ACTIVATED ) {
		return;
	}

	if ( id >= ID_PLAYER1 && id < ID_PLAYER1 + PLAYERS ) {
		SplitPlayer_Open( id - ID_PLAYER1 + 1 );
		return;
	}

	switch ( id ) {
	case ID_CONNECT:
		trap_Cmd_ExecuteText( EXEC_APPEND, "nx_controllers\n" );
		break;

	case ID_KEYBOARD:
		trap_Cvar_SetValue( "in_splitKeyboard", s_split.keyboard.curvalue );
		break;

	case ID_BACK:
		UI_PopMenu();
		break;
	}
}

// a player in the list, in their color: dim without a controller
static void Split_DrawPlayer( void *self ) {
	menutext_s	*t = (menutext_s *)self;
	vec4_t		color;
	int			style = UI_CENTER;

	Vector4Copy( split_colors[t->generic.id - ID_PLAYER1], color );
	if ( t->generic.flags & QMF_GRAYED ) {
		color[3] = 0.35f;
	} else if ( Menu_ItemAtCursor( t->generic.parent ) == t ) {
		style |= UI_PULSE;
	} else {
		style |= UI_INVERSE;
	}
	UI_DrawProportionalString( t->generic.x, t->generic.y, t->string, style, color );
}

static void Split_Draw( void ) {
	int		i;

	Split_Done();

	// controllers come and go
	for ( i = 0; i < PLAYERS; i++ ) {
		trap_Cvar_VariableStringBuffer( va( "nx_split_player%i", i + 1 ),
			s_split.devices[i], sizeof( s_split.devices[i] ) );
		if ( s_split.devices[i][0] ) {
			s_split.players[i].generic.flags &= ~QMF_GRAYED;
		} else {
			s_split.players[i].generic.flags |= QMF_GRAYED;
		}
	}

	Menu_Draw( &s_split.menu );

	// the title font has no hyphen
	UI_DrawBannerString( 310, 16, "SPLIT", UI_RIGHT, color_white );
	UI_FillRect( 312, 31, 14, 5, color_white );
	UI_DrawBannerString( 330, 16, "SCREEN", UI_LEFT, color_white );

	for ( i = 0; i < PLAYERS; i++ ) {
		UI_DrawString( 320, ROW_Y + i * ROW_HEIGHT + 28,
			s_split.devices[i][0] ? s_split.devices[i] : "Not Connected",
			UI_CENTER|UI_SMALLFONT, s_split.devices[i][0] ? color_white : text_color_disabled );
	}
}

void UI_SplitScreenMenu( void ) {
	int		i;

	memset( &s_split, 0, sizeof( s_split ) );
	s_split.menu.fullscreen = qtrue;
	s_split.menu.wrapAround = qtrue;
	s_split.menu.draw = Split_Draw;

	Split_InitFrame( &s_split.menu, &s_split.framel, &s_split.framer, &s_split.back, Split_Event );
	Split_InitText( &s_split.menu, &s_split.connect, "CONNECT CONTROLLERS", ID_CONNECT, 98,
		Split_Event );

	s_split.keyboard.generic.type		= MTYPE_SPINCONTROL;
	s_split.keyboard.generic.name		= "Player 1 Uses:";
	s_split.keyboard.generic.flags		= QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_split.keyboard.generic.id			= ID_KEYBOARD;
	s_split.keyboard.generic.callback	= Split_Event;
	s_split.keyboard.generic.x			= 300;
	s_split.keyboard.generic.y			= 146;
	s_split.keyboard.itemnames			= split_devices;
	s_split.keyboard.curvalue			= trap_Cvar_VariableValue( "in_splitKeyboard" ) != 0;
	Menu_AddItem( &s_split.menu, &s_split.keyboard );

	for ( i = 0; i < PLAYERS; i++ ) {
		Com_sprintf( s_split.names[i], sizeof( s_split.names[i] ), "PLAYER %i", i + 1 );
		Split_InitText( &s_split.menu, &s_split.players[i], s_split.names[i], ID_PLAYER1 + i,
			ROW_Y + i * ROW_HEIGHT, Split_Event );
		s_split.players[i].generic.ownerdraw = Split_DrawPlayer;
	}

	Menu_AddItem( &s_split.menu, &s_split.back );

	UI_PushMenu( &s_split.menu );
}
