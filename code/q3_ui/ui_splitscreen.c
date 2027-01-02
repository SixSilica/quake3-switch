/*
===========================================================================
Setup > Split-Screen, for Quake 3 and OpenArena (oa/q3_ui/ui_splitscreen.c
includes this file).

The main screen connects controllers and lists the players. Each player has a
page leading to the ordinary Player and Controls screens. For players 2 to 4
the engine loads their settings first ("splitprofile") and saves them on the
way back (cl_nxsplit.c). Every player can save theirs under a name, to use on
any controller later ("nx_profile").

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
#define ID_PROFILES		17
#define ID_NEWPROFILE	18
#define ID_USE			19
#define ID_PLAYER1		20		// to ID_PLAYER1 + PLAYERS - 1
#define ID_SAVE			24
#define ID_LOBBY		27
#define ID_PANEL		28
#define ID_OPTIONS		26
#define ID_DELETE		25
#define ID_PROFILE1		30		// to ID_PROFILE1 + MAX_PROFILES - 1

#define MAX_PROFILES	16		// as many as the engine lists
#define PROFILE_NAME	21

typedef struct {
	menuframework_s	menu;
	menubitmap_s	framel;
	menubitmap_s	framer;
	menutext_s		connect;
	menutext_s		options, lobby;
	menutext_s		players[PLAYERS];
	menubitmap_s	back;

	char			names[PLAYERS][12];
	char			devices[PLAYERS][32];

	// players 2 to 4 each have a highlight of their own. Player 1's is the
	// menu's cursor
	int				picked[PLAYERS];		// which item it is on
	int				over[PLAYERS];			// what they are pointing at, -1 = nothing
} splitMenu_t;

typedef struct {
	menuframework_s	menu;
	menubitmap_s	framel;
	menubitmap_s	framer;
	menutext_s		setupplayer;
	menutext_s		setupcontrols;
	menutext_s		profile;
	menutext_s		defaults;
	menutext_s		disconnect;
	menubitmap_s	back;

	int				player;
	char			title[12];
	qboolean		away;			// on a screen that may change their settings
} splitPlayerMenu_t;

// the list of profiles
typedef struct {
	menuframework_s	menu;
	menubitmap_s	framel;
	menubitmap_s	framer;
	menutext_s		rows[MAX_PROFILES];
	menutext_s		add;
	menubitmap_s	back;

	int				count;
	char			names[MAX_PROFILES][PROFILE_NAME];
} splitProfilesMenu_t;

// one of them
typedef struct {
	menuframework_s	menu;
	menubitmap_s	framel;
	menubitmap_s	framer;
	menutext_s		use;
	menutext_s		save;
	menutext_s		remove;
	menubitmap_s	back;

	char			name[PROFILE_NAME];
} splitProfileMenu_t;

// a new one
typedef struct {
	menuframework_s	menu;
	menubitmap_s	framel;
	menubitmap_s	framer;
	menufield_s		name;
	menutext_s		save;
	menubitmap_s	back;
} splitNewMenu_t;

static splitMenu_t			s_split;
static struct {
	menuframework_s	menu;
	menubitmap_s	framel, framer, back;
	menulist_s		keyboard;
	menulist_s		panel;
} s_splitoptions;

static splitPlayerMenu_t	s_splitplayer;
static splitProfilesMenu_t	s_splitprofiles;
static splitProfileMenu_t	s_splitprofile;
static splitNewMenu_t		s_splitnew;

// the profile that player's settings are from, if any
static char		split_profile[PROFILE_NAME];
static qboolean	split_changed;

static const char *split_devices[] = { "Controller", "Keyboard and Mouse", NULL };
static const char *split_panels[] = { "Scoreboard", "Match statistics", "Rotating camera", NULL };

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

// a player's page and the ones it leads to, with their color for the title
static void Split_DrawPage( menuframework_s *menu, const char *title ) {
	Menu_Draw( menu );
	UI_DrawProportionalString( 320, 20, title, UI_CENTER|UI_BIGFONT,
		split_colors[s_splitplayer.player - 1] );
}

// whose screen is up, for the controllers' cursors: 0 not one of these,
// 1 to 4 that player's, 5 the list of players, which is everyone's
int UI_SplitScreen_Cursors( void ) {
	int		i, whose = 0;

	for ( i = 0; i < uis.menusp; i++ ) {
		if ( uis.stack[i] == &s_split.menu ) {
			whose = 5;
		} else if ( uis.stack[i] == &s_splitoptions.menu ) {
			whose = 1;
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
Profiles: sets of settings with a name
=================
*/
static void SplitPlayer_Open( int player );
static void SplitProfiles_Open( void );

// has the engine look them up for a player, and which they use
static void Split_LookUpProfiles( void ) {
	trap_Cmd_ExecuteText( EXEC_NOW, va( "nx_profiles %i\n", s_splitplayer.player ) );
	trap_Cvar_VariableStringBuffer( "nx_profile_current", split_profile, sizeof( split_profile ) );
	split_changed = trap_Cvar_VariableValue( "nx_profile_changed" ) != 0;
}

static void Split_DrawInUse( int y ) {
	const char	*text = "No profile in use";

	if ( split_profile[0] ) {
		text = va( split_changed ? "Profile: %s (changed since)" : "Profile: %s", split_profile );
	}
	UI_DrawString( 320, y, text, UI_CENTER|UI_SMALLFONT, color_yellow );
}

static void Split_SaveProfile( const char *name ) {
	trap_Cmd_ExecuteText( EXEC_NOW, va( "nx_profile save %i \"%s\"\n", s_splitplayer.player, name ) );
	SplitProfiles_Open();
}

// the page of one of them

static void SplitProfile_ReplaceDraw( void ) {
	UI_DrawProportionalString( 320, 356, va( "With Player %i's settings.", s_splitplayer.player ),
		UI_CENTER|UI_SMALLFONT, color_yellow );
}

static void SplitProfile_ReplaceAction( qboolean result ) {
	if ( result ) {
		Split_SaveProfile( s_splitprofile.name );
	}
}

static void SplitProfile_DeleteDraw( void ) {
	UI_DrawProportionalString( 320, 356, s_splitprofile.name, UI_CENTER|UI_SMALLFONT, color_yellow );
}

static void SplitProfile_DeleteAction( qboolean result ) {
	if ( result ) {
		trap_Cmd_ExecuteText( EXEC_NOW, va( "nx_profile delete \"%s\"\n", s_splitprofile.name ) );
		SplitProfiles_Open();
	}
}

static void SplitProfile_Event( void *ptr, int event ) {
	if ( event != QM_ACTIVATED ) {
		return;
	}

	switch ( ((menucommon_s*)ptr)->id ) {
	case ID_USE:
		trap_Cmd_ExecuteText( EXEC_NOW, va( "nx_profile use %i \"%s\"\n", s_splitplayer.player,
			s_splitprofile.name ) );
		SplitPlayer_Open( s_splitplayer.player );
		break;

	case ID_SAVE:
		// their own is what they mean to change
		if ( !Q_stricmp( split_profile, s_splitprofile.name ) ) {
			Split_SaveProfile( s_splitprofile.name );
		} else {
			UI_ConfirmMenu( "REPLACE?", SplitProfile_ReplaceDraw, SplitProfile_ReplaceAction );
		}
		break;

	case ID_DELETE:
		UI_ConfirmMenu( "DELETE?", SplitProfile_DeleteDraw, SplitProfile_DeleteAction );
		break;

	case ID_BACK:
		UI_PopMenu();
		break;
	}
}

static void SplitProfile_Draw( void ) {
	const menucommon_s	*item = Menu_ItemAtCursor( &s_splitprofile.menu );
	const char			*text = "";

	Split_DrawPage( &s_splitprofile.menu, s_splitprofile.name );
	if ( item && item->id == ID_USE ) {
		text = va( "Player %i gets these settings", s_splitplayer.player );
	} else if ( item && item->id == ID_SAVE ) {
		text = va( "Player %i's settings are saved here", s_splitplayer.player );
	}
	UI_DrawString( 320, 384, text, UI_CENTER|UI_SMALLFONT, color_white );
}

static void SplitProfile_Open( const char *name ) {
	memset( &s_splitprofile, 0, sizeof( s_splitprofile ) );
	Q_strncpyz( s_splitprofile.name, name, sizeof( s_splitprofile.name ) );
	s_splitprofile.menu.fullscreen = qtrue;
	s_splitprofile.menu.wrapAround = qtrue;
	s_splitprofile.menu.draw = SplitProfile_Draw;

	Split_InitFrame( &s_splitprofile.menu, &s_splitprofile.framel, &s_splitprofile.framer,
		&s_splitprofile.back, SplitProfile_Event );
	Split_InitText( &s_splitprofile.menu, &s_splitprofile.use, "USE", ID_USE, 190, SplitProfile_Event );
	Split_InitText( &s_splitprofile.menu, &s_splitprofile.save, "SAVE", ID_SAVE, 236, SplitProfile_Event );
	Split_InitText( &s_splitprofile.menu, &s_splitprofile.remove, "DELETE", ID_DELETE, 282,
		SplitProfile_Event );
	Menu_AddItem( &s_splitprofile.menu, &s_splitprofile.back );

	UI_PushMenu( &s_splitprofile.menu );
}

// naming a new one

static void SplitNew_Event( void *ptr, int event ) {
	const char	*from = s_splitnew.name.field.buffer;
	char		name[PROFILE_NAME];
	int			i, length = 0;

	if ( event != QM_ACTIVATED ) {
		return;
	}
	if ( ((menucommon_s*)ptr)->id == ID_BACK ) {
		UI_PopMenu();
		return;
	}

	// what a file can be called
	for ( i = 0; from[i] && length < PROFILE_NAME - 1; i++ ) {
		if ( ( from[i] >= 'a' && from[i] <= 'z' ) || ( from[i] >= 'A' && from[i] <= 'Z' )
			|| ( from[i] >= '0' && from[i] <= '9' ) || from[i] == '-' || from[i] == '_'
			|| ( from[i] == ' ' && length && name[length - 1] != ' ' ) ) {
			name[length++] = from[i];
		}
	}
	while ( length && name[length - 1] == ' ' ) {
		length--;
	}
	name[length] = '\0';
	if ( !length ) {
		trap_S_StartLocalSound( menu_buzz_sound, CHAN_LOCAL_SOUND );
		return;
	}

	for ( i = 0; i < s_splitprofiles.count; i++ ) {
		if ( !Q_stricmp( s_splitprofiles.names[i], name ) ) {
			Q_strncpyz( s_splitprofile.name, name, sizeof( s_splitprofile.name ) );
			UI_ConfirmMenu( "REPLACE?", SplitProfile_ReplaceDraw, SplitProfile_ReplaceAction );
			return;
		}
	}
	Split_SaveProfile( name );
}

static void SplitNew_Draw( void ) {
	Split_DrawPage( &s_splitnew.menu, "NEW PROFILE" );
	UI_DrawString( 320, 384, va( "Saves Player %i's settings", s_splitplayer.player ),
		UI_CENTER|UI_SMALLFONT, color_white );
}

static void SplitNew_Open( void ) {
	memset( &s_splitnew, 0, sizeof( s_splitnew ) );
	s_splitnew.menu.fullscreen = qtrue;
	s_splitnew.menu.wrapAround = qtrue;
	s_splitnew.menu.draw = SplitNew_Draw;

	Split_InitFrame( &s_splitnew.menu, &s_splitnew.framel, &s_splitnew.framer, &s_splitnew.back,
		SplitNew_Event );

	s_splitnew.name.generic.type		= MTYPE_FIELD;
	s_splitnew.name.generic.name		= "Name:";
	s_splitnew.name.generic.flags		= QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_splitnew.name.generic.x			= 256;
	s_splitnew.name.generic.y			= 206;
	s_splitnew.name.field.widthInChars	= PROFILE_NAME - 1;
	s_splitnew.name.field.maxchars		= PROFILE_NAME - 1;
	Menu_AddItem( &s_splitnew.menu, &s_splitnew.name );

	Split_InitText( &s_splitnew.menu, &s_splitnew.save, "SAVE", ID_SAVE, 252, SplitNew_Event );
	Menu_AddItem( &s_splitnew.menu, &s_splitnew.back );

	// (being added clears it)
	trap_Cvar_VariableStringBuffer( "nx_profile_name", s_splitnew.name.field.buffer, PROFILE_NAME );

	UI_PushMenu( &s_splitnew.menu );
	Menu_SetCursorToItem( &s_splitnew.menu, &s_splitnew.save );
}

// the list of them

static void SplitProfiles_Event( void *ptr, int event ) {
	const int	id = ((menucommon_s*)ptr)->id;

	if ( event != QM_ACTIVATED ) {
		return;
	}
	if ( id >= ID_PROFILE1 && id < ID_PROFILE1 + MAX_PROFILES ) {
		SplitProfile_Open( s_splitprofiles.names[id - ID_PROFILE1] );
	} else if ( id == ID_NEWPROFILE ) {
		SplitNew_Open();
	} else if ( id == ID_BACK ) {
		UI_PopMenu();
	}
}

static void SplitProfiles_Draw( void ) {
	Split_DrawPage( &s_splitprofiles.menu, "PROFILES" );
	UI_DrawString( 320, 60, va( "Player %i", s_splitplayer.player ), UI_CENTER|UI_SMALLFONT, color_white );
	if ( !s_splitprofiles.count ) {
		UI_DrawString( 320, 196, "A profile is all of a player's settings.", UI_CENTER|UI_SMALLFONT,
			color_white );
		UI_DrawString( 320, 216, "Use it on any controller later.", UI_CENTER|UI_SMALLFONT, color_white );
	}
	if ( s_splitprofiles.count >= MAX_PROFILES ) {
		UI_DrawString( 320, 366, "Delete one to add another", UI_CENTER|UI_SMALLFONT, color_white );
	}
	Split_DrawInUse( 384 );
}

// also goes back to it from the pages after it
static void SplitProfiles_Open( void ) {
	char	list[MAX_PROFILES * PROFILE_NAME + 1];
	char	*name, *next;
	int		i, column, rows;

	Split_LookUpProfiles();

	memset( &s_splitprofiles, 0, sizeof( s_splitprofiles ) );
	s_splitprofiles.menu.fullscreen = qtrue;
	s_splitprofiles.menu.wrapAround = qtrue;
	s_splitprofiles.menu.draw = SplitProfiles_Draw;

	trap_Cvar_VariableStringBuffer( "nx_profile_list", list, sizeof( list ) );
	for ( name = list; name && *name && s_splitprofiles.count < MAX_PROFILES; name = next ) {
		next = strchr( name, '/' );
		if ( next ) {
			*next++ = '\0';
		}
		Q_strncpyz( s_splitprofiles.names[s_splitprofiles.count++], name, PROFILE_NAME );
	}

	Split_InitFrame( &s_splitprofiles.menu, &s_splitprofiles.framel, &s_splitprofiles.framer,
		&s_splitprofiles.back, SplitProfiles_Event );

	// one column, or two when there are too many for that
	rows = s_splitprofiles.count > 8 ? ( s_splitprofiles.count + 1 ) / 2 : 8;
	for ( i = 0; i < s_splitprofiles.count; i++ ) {
		menutext_s	*t = &s_splitprofiles.rows[i];

		column = s_splitprofiles.count > 8 ? ( i >= rows ? 100 : -100 ) : 0;
		t->generic.type		= MTYPE_PTEXT;
		t->generic.flags	= QMF_CENTER_JUSTIFY|QMF_PULSEIFFOCUS;
		t->generic.id		= ID_PROFILE1 + i;
		t->generic.callback	= SplitProfiles_Event;
		t->generic.x		= 320 + column;
		t->generic.y		= 92 + ( i % rows ) * 28;
		t->string			= s_splitprofiles.names[i];
		t->color			= color_red;
		t->style			= UI_CENTER|UI_SMALLFONT;
		Menu_AddItem( &s_splitprofiles.menu, t );
	}
	Split_InitText( &s_splitprofiles.menu, &s_splitprofiles.add, "SAVE AS NEW", ID_NEWPROFILE, 332,
		SplitProfiles_Event );
	if ( s_splitprofiles.count >= MAX_PROFILES ) {
		s_splitprofiles.add.generic.flags |= QMF_GRAYED;
	}
	Menu_AddItem( &s_splitprofiles.menu, &s_splitprofiles.back );

	UI_PushMenu( &s_splitprofiles.menu );

	// starts on the one in use
	for ( i = 0; i < s_splitprofiles.count; i++ ) {
		if ( !Q_stricmp( s_splitprofiles.names[i], split_profile ) ) {
			Menu_SetCursorToItem( &s_splitprofiles.menu, &s_splitprofiles.rows[i] );
		}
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
		// nobody can use this page now, so back to the list of players
		UI_PopMenu();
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
		s_splitplayer.away = qtrue;
		if ( id == ID_PLAYERSETUP ) {
			UI_PlayerSettingsMenu();
		} else {
			UI_ControlsMenu();
		}
		break;

	case ID_PROFILES:
		SplitProfiles_Open();
		break;

	case ID_DEFAULTS:
		s_splitplayer.away = qtrue;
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
	if ( s_splitplayer.away ) {
		s_splitplayer.away = qfalse;
		Split_LookUpProfiles();
	}

	trap_Cvar_VariableStringBuffer( va( "nx_split_player%i", s_splitplayer.player ),
		device, sizeof( device ) );

	if ( Split_CanDisconnect( device ) ) {
		s_splitplayer.disconnect.generic.flags &= ~(QMF_HIDDEN|QMF_INACTIVE);
	} else {
		s_splitplayer.disconnect.generic.flags |= QMF_HIDDEN|QMF_INACTIVE;
	}

	Split_DrawPage( &s_splitplayer.menu, s_splitplayer.title );
	UI_DrawString( 320, 60, device[0] ? device : "Not Connected", UI_CENTER|UI_SMALLFONT, color_white );
	Split_DrawInUse( 366 );
	UI_DrawString( 320, 384, s_splitplayer.player > 1
		? va( "Saved for Player %i", s_splitplayer.player )
		: "The same settings as Setup > Player and Controls",
		UI_CENTER|UI_SMALLFONT, color_white );
}

// also goes back to it from the profiles
static void SplitPlayer_Open( int player ) {
	int		y = 168;

	memset( &s_splitplayer, 0, sizeof( s_splitplayer ) );
	s_splitplayer.player = player;
	Split_LookUpProfiles();
	Com_sprintf( s_splitplayer.title, sizeof( s_splitplayer.title ), "PLAYER %i", player );
	s_splitplayer.menu.fullscreen = qtrue;
	s_splitplayer.menu.wrapAround = qtrue;
	s_splitplayer.menu.draw = SplitPlayer_Draw;

	Split_InitFrame( &s_splitplayer.menu, &s_splitplayer.framel, &s_splitplayer.framer,
		&s_splitplayer.back, SplitPlayer_Event );
	Split_InitText( &s_splitplayer.menu, &s_splitplayer.setupplayer, "PLAYER",
		ID_PLAYERSETUP, y, SplitPlayer_Event );
	Split_InitText( &s_splitplayer.menu, &s_splitplayer.setupcontrols, "CONTROLS",
		ID_CONTROLSETUP, y += 38, SplitPlayer_Event );
	Split_InitText( &s_splitplayer.menu, &s_splitplayer.profile, "PROFILE",
		ID_PROFILES, y += 38, SplitPlayer_Event );
	// player 1's are reset by Setup > Defaults
	if ( player > 1 ) {
		Split_InitText( &s_splitplayer.menu, &s_splitplayer.defaults, "DEFAULTS",
			ID_DEFAULTS, y += 38, SplitPlayer_Event );
	}
	Split_InitText( &s_splitplayer.menu, &s_splitplayer.disconnect, "DISCONNECT CONTROLLER",
		ID_DISCONNECT, y += 38, SplitPlayer_Event );
	Menu_AddItem( &s_splitplayer.menu, &s_splitplayer.back );

	UI_PushMenu( &s_splitplayer.menu );
}

/*
=================
The list of players
=================
*/

// whose input this is, if it's from a player with their own highlight
static int Split_Player( void ) {
	const int	player = trap_Cvar_VariableValue( "nx_split_player" );

	return player > 1 && player <= PLAYERS ? player : 0;
}

qboolean UI_SplitScreen_KeyEvent( int key ) {
	menuframework_s	*menu = &s_split.menu;
	const int		player = Split_Player();
	const int		cursor = menu->cursor, cursorPrev = menu->cursor_prev;
	menucommon_s	*item;
	int				*picked, flags;
	sfxHandle_t		sound;

	if ( !player ) {
		return qfalse;
	}
	// (this may have closed since)
	if ( uis.activemenu != menu ) {
		return qtrue;
	}

	picked = &s_split.picked[player - 1];
	if ( key == K_MOUSE1 ) {
		if ( s_split.over[player - 1] < 0 ) {
			return qtrue;
		}
		*picked = s_split.over[player - 1];
	}

	// theirs stands in for the menu's cursor meanwhile
	item = menu->items[*picked];
	flags = item->flags;
	menu->cursor = *picked;
	if ( key == K_MOUSE1 ) {
		item->flags |= QMF_HASMOUSEFOCUS;
	}
	sound = Menu_DefaultKey( menu, key );
	if ( !( flags & QMF_HASMOUSEFOCUS ) ) {
		item->flags &= ~QMF_HASMOUSEFOCUS;
	}
	*picked = menu->cursor;
	menu->cursor = cursor;
	menu->cursor_prev = cursorPrev;

	if ( sound > 0 && sound != menu_null_sound ) {
		trap_S_StartLocalSound( sound, CHAN_LOCAL_SOUND );
	}
	return qtrue;
}

// a player moved their own cursor to x, y
qboolean UI_SplitScreen_MouseEvent( int x, int y ) {
	const int		player = Split_Player();
	menucommon_s	*item;
	int				i;

	if ( !player ) {
		return qfalse;
	}

	s_split.over[player - 1] = -1;
	for ( i = 0; i < s_split.menu.nitems; i++ ) {
		item = (menucommon_s *)s_split.menu.items[i];
		if ( ( item->flags & (QMF_GRAYED|QMF_INACTIVE) ) || x < item->left || x > item->right
			|| y < item->top || y > item->bottom ) {
			continue;
		}
		s_split.over[player - 1] = i;
		if ( s_split.picked[player - 1] != i ) {
			s_split.picked[player - 1] = i;
			trap_S_StartLocalSound( menu_move_sound, CHAN_LOCAL_SOUND );
		}
		break;
	}
	return qtrue;
}

// a box in each player's color around what they have highlighted, one inside
// the other where that's the same thing
static void Split_DrawHighlights( void ) {
	menucommon_s	*item;
	int				on[PLAYERS];
	int				i, j, players = 0;
	float			x, y, w, h, in;

	for ( i = 0; i < PLAYERS; i++ ) {
		on[i] = -1;
		if ( s_split.devices[i][0] ) {
			on[i] = i ? s_split.picked[i] : s_split.menu.cursor;
			players++;
		}
	}
	// alone, player 1's is already easy to tell
	if ( players < 2 ) {
		return;
	}

	for ( i = 0; i < PLAYERS; i++ ) {
		if ( on[i] < 0 ) {
			continue;
		}
		item = (menucommon_s *)s_split.menu.items[on[i]];
		in = 0;
		for ( j = 0; j < i; j++ ) {
			if ( on[j] == on[i] ) {
				in += 3;
			}
		}
		if ( item->type == MTYPE_BITMAP ) {
			in += 5;		// the button has space around it in its picture
			x = item->left;
			y = item->top + 4;
			w = item->right - item->left;
			h = item->bottom - item->top - 8;
		} else {
			// (the name of the controller is right below)
			x = item->left - 10;
			y = item->top - 2;
			w = item->right - item->left + 20;
			h = item->bottom - item->top + 4;
		}
		x += in;
		y += in;
		w -= 2 * in;
		h -= 2 * in;
		UI_FillRect( x, y, w, 2, split_colors[i] );
		UI_FillRect( x, y + h - 2, w, 2, split_colors[i] );
		UI_FillRect( x, y + 2, 2, h - 4, split_colors[i] );
		UI_FillRect( x + w - 2, y + 2, 2, h - 4, split_colors[i] );
	}
}

static void Split_Event( void *ptr, int event );

static void SplitOptions_Update( void ) {
	menulist_s *item = &s_splitoptions.keyboard;

	s_splitoptions.panel.curvalue = (int)UI_ClampCvar( 0, 2, trap_Cvar_VariableValue( "in_splitPanel" ) );

	item->curvalue = trap_Cvar_VariableValue( "in_splitKeyboard" ) != 0;
	if ( trap_Cvar_VariableValue( "cl_controllerOnly" ) ) {
		item->curvalue = 0;
		item->generic.flags |= QMF_GRAYED;
		if ( Menu_ItemAtCursor( &s_splitoptions.menu ) == item ) {
			Menu_SetCursorToItem( &s_splitoptions.menu, &s_splitoptions.panel );
		}
	} else {
		item->generic.flags &= ~QMF_GRAYED;
	}
}

static void SplitOptions_Draw( void ) {
	SplitOptions_Update();
	Menu_Draw( &s_splitoptions.menu );
	UI_DrawBannerString( 320, 16, "OPTIONS", UI_CENTER, color_white );
	UI_DrawString( 320, 262, ( s_splitoptions.keyboard.generic.flags & QMF_GRAYED )
		? "Controller-only server. Unlocks on disconnect." : "Left / Right or A to change",
		UI_CENTER|UI_SMALLFONT, color_white );
	if ( s_splitoptions.panel.curvalue == 2 ) {
		UI_DrawString( 320, 286, "Rotates local views. Scores when unavailable.", UI_CENTER|UI_SMALLFONT, color_white );
	}
}

static sfxHandle_t SplitOptions_Key( int key ) {
	if ( ( key == K_ENTER || key == K_KP_ENTER ) && Menu_ItemAtCursor( &s_splitoptions.menu ) == &s_splitoptions.panel ) {
		s_splitoptions.panel.curvalue = ( s_splitoptions.panel.curvalue + 1 ) % 3;
		Split_Event( &s_splitoptions.panel, QM_ACTIVATED );
		return menu_move_sound;
	}
	if ( ( key == K_ENTER || key == K_KP_ENTER ) && Menu_ItemAtCursor( &s_splitoptions.menu ) == &s_splitoptions.keyboard ) {
		// OpenArena clamps the arrow keys at either end of the list.
		key = s_splitoptions.keyboard.curvalue ? K_LEFTARROW : K_RIGHTARROW;
	}
	return Menu_DefaultKey( &s_splitoptions.menu, key );
}

static void SplitOptions_Open( void ) {
	memset( &s_splitoptions, 0, sizeof( s_splitoptions ) );
	s_splitoptions.menu.fullscreen = qtrue;
	s_splitoptions.menu.wrapAround = qtrue;
	s_splitoptions.menu.draw = SplitOptions_Draw;
	s_splitoptions.menu.key = SplitOptions_Key;
	Split_InitFrame( &s_splitoptions.menu, &s_splitoptions.framel, &s_splitoptions.framer, &s_splitoptions.back, Split_Event );
	s_splitoptions.keyboard.generic.type		= MTYPE_SPINCONTROL;
	s_splitoptions.keyboard.generic.name		= "Player 1 Uses:";
	s_splitoptions.keyboard.generic.flags		= QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_splitoptions.keyboard.generic.id			= ID_KEYBOARD;
	s_splitoptions.keyboard.generic.callback	= Split_Event;
	s_splitoptions.keyboard.generic.x			= 300;
	s_splitoptions.keyboard.generic.y			= 166;
	s_splitoptions.keyboard.itemnames			= split_devices;
	Menu_AddItem( &s_splitoptions.menu, &s_splitoptions.keyboard );
	s_splitoptions.panel.generic.type = MTYPE_SPINCONTROL;
	s_splitoptions.panel.generic.name = "3-player panel:";
	s_splitoptions.panel.generic.flags = QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_splitoptions.panel.generic.id = ID_PANEL;
	s_splitoptions.panel.generic.callback = Split_Event;
	s_splitoptions.panel.generic.x = 300;
	s_splitoptions.panel.generic.y = 210;
	s_splitoptions.panel.itemnames = split_panels;
	Menu_AddItem( &s_splitoptions.menu, &s_splitoptions.panel );
	Menu_AddItem( &s_splitoptions.menu, &s_splitoptions.back );
	SplitOptions_Update();
	UI_PushMenu( &s_splitoptions.menu );
}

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

	case ID_LOBBY:
		trap_Cmd_ExecuteText( EXEC_APPEND, "nx_lobby\n" );
		break;

	case ID_OPTIONS:
		SplitOptions_Open();
		break;

	case ID_PANEL:
		trap_Cvar_SetValue( "in_splitPanel", s_splitoptions.panel.curvalue );
		break;

	case ID_KEYBOARD:
		if ( !trap_Cvar_VariableValue( "cl_controllerOnly" ) ) {
			trap_Cvar_SetValue( "in_splitKeyboard", s_splitoptions.keyboard.curvalue );
		}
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
	Split_DrawHighlights();

	UI_DrawBannerString( SCREEN_WIDTH / 2, 16, "SPLIT-SCREEN", UI_CENTER, color_white );

	for ( i = 0; i < PLAYERS; i++ ) {
		UI_DrawString( 320, ROW_Y + i * ROW_HEIGHT + 30,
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
	Split_InitText( &s_split.menu, &s_split.connect, "CONNECT CONTROLLERS", ID_CONNECT, 72,
		Split_Event );

	Split_InitText( &s_split.menu, &s_split.lobby, "LOBBY", ID_LOBBY, 110, Split_Event );
	Split_InitText( &s_split.menu, &s_split.options, "OPTIONS", ID_OPTIONS, 148, Split_Event );

	for ( i = 0; i < PLAYERS; i++ ) {
		Com_sprintf( s_split.names[i], sizeof( s_split.names[i] ), "PLAYER %i", i + 1 );
		Split_InitText( &s_split.menu, &s_split.players[i], s_split.names[i], ID_PLAYER1 + i,
			ROW_Y + i * ROW_HEIGHT, Split_Event );
		s_split.players[i].generic.ownerdraw = Split_DrawPlayer;
	}

	Menu_AddItem( &s_split.menu, &s_split.back );

	// each starts on their own name
	for ( i = 0; i < PLAYERS; i++ ) {
		s_split.picked[i] = s_split.players[i].generic.menuPosition;
		s_split.over[i] = -1;
	}

	UI_PushMenu( &s_split.menu );
}

/*
=================
UI_SplitScreen_PlayerPage

Only a player's own page, for their pause menu in a match. The engine has given
them a copy of these menus for it (cl_nxpage.c). 0 saves and closes it
=================
*/
void UI_SplitScreen_PlayerPage( int player ) {
	int		i;

	if ( player < 1 || player > PLAYERS ) {
		// back out the way they came in, which is when the screens save
		for ( i = 0; i < 10 && uis.menusp > 0; i++ ) {
			UI_KeyEvent( K_ESCAPE, qtrue );
		}
	}
	UI_ForceMenuOff();
	if ( player >= 1 && player <= PLAYERS ) {
		SplitPlayer_Open( player );
	}
}
