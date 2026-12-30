/*
===========================================================================
Switch support for mods that bring their own menus, like Urban Terror. Their
menu code can't be changed, so the engine does the work from outside:

- a settings screen for the Switch features, drawn over the mod's menus
- B goes back, and A doesn't undo a key that was just bound
- in Urban Terror, the d-pad moves the cursor from one label to the next,
  so it can reach every panel

This program is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free Software
Foundation; either version 2 of the License, or (at your option) any later
version.
===========================================================================
*/

#include "client.h"

#ifdef __SWITCH__	// mod menus

#define MAX_QUADS		4096
#define MAX_GLYPHS		16384	// as many as the renderer has shaders
#define MAX_LABELS		512
#define MAX_NXFONTS		8
#define MAX_TEXTS		1024	// in the mod's menu files
#define MAX_RECTS		1024

typedef enum {
	ROW_TOGGLE,		// off / on
	ROW_SLIDER,
	ROW_CHOICE,
	ROW_PRESET,
	ROW_SAVE,
	ROW_BIND
} rowType_t;

#define ROW_SIGNED		1	// shown without its sign, which is kept
#define ROW_NEGATIVE	2	// the sign to use when it has none
#define ROW_PRESETVALUE	4	// part of a wii-style preset
#define ROW_COD			8	// only for the "cod" aim assist
#define ROW_CLASSIC		16	// only for the "classic" aim assist
#define ROW_NOTURT		32	// Urban Terror's event numbers and chat are its own
#define ROW_RUMBLE		64	// felt when changed
#define ROW_NOTCPMA		128	// CPMA's HUD has its own chat
#define ROW_URT			256	// only in Urban Terror

typedef struct {
	rowType_t	type;
	const char	*label;
	const char	*cvar;		// or the command, for ROW_BIND
	int			min, max, step;
	float		scale;		// shown value = cvar * scale
	int			flags;
	const char	*extra;		// choice names, or the kind of rumble
} row_t;

#define TOGGLE( label, cvar )					{ ROW_TOGGLE, label, cvar, 0, 1, 1, 1, 0, NULL }
#define SLIDER( label, cvar, min, max, step, scale, flags )	{ ROW_SLIDER, label, cvar, min, max, step, scale, flags, NULL }
#define RUMBLE( label, cvar, kind, flags )		{ ROW_SLIDER, label, cvar, 0, 100, 10, 100, ( flags ) | ROW_RUMBLE, kind }
#define BIND( label, command )					{ ROW_BIND, label, command, 0, 0, 0, 0, 0, NULL }

static const row_t pageSticks[] = {
	SLIDER( "stick deadzone %",	"joy_threshold",	5, 75, 1, 100, 0 ),
	SLIDER( "stick yaw speed",	"j_yaw",			1, 40, 1, 2000, ROW_SIGNED | ROW_NEGATIVE ),
	SLIDER( "stick pitch speed", "j_pitch",			1, 40, 1, 2000, ROW_SIGNED ),
	SLIDER( "zoom look scale %", "j_zoomScale",		0, 100, 5, 100, 0 ),
	TOGGLE( "joy-con pointer",	"in_pointer" ),
	{ 0 }
};

static const row_t pageGyro[] = {
	TOGGLE( "gyro aiming",		"in_gyromouse" ),
	SLIDER( "gyro yaw speed",	"in_gyromouse_yaw",		1, 60, 1, 1, ROW_SIGNED | ROW_NEGATIVE ),
	SLIDER( "gyro pitch speed",	"in_gyromouse_pitch",	1, 60, 1, 1, ROW_SIGNED | ROW_NEGATIVE ),
	SLIDER( "gyro deadzone",	"in_gyromouse_deadzone", 0, 30, 1, 1000, 0 ),
	TOGGLE( "left twist turn",	"in_twist_left" ),
	TOGGLE( "right twist turn",	"in_twist_right" ),
	SLIDER( "left twist sens %", "in_twist_sens_left",	70, 200, 10, 100, 0 ),
	SLIDER( "left twist offset", "in_twist_offset_left", -45, 45, 1, 1, 0 ),
	SLIDER( "right twist sens %", "in_twist_sens_right", 70, 200, 10, 100, 0 ),
	SLIDER( "right twist offset", "in_twist_offset_right", -45, 45, 1, 1, 0 ),
	TOGGLE( "fill motion gaps",	"in_gyromouse_gapfill" ),
	TOGGLE( "show motion info",	"in_gyromouse_info" ),
	{ 0 }
};

static const row_t pageGyro2[] = {
	TOGGLE( "wii-style turning", "in_gyromouse_mode" ),
	TOGGLE( "wii-style aiming",	"in_gyromouse_freeaim" ),
	TOGGLE( "turn indicator",	"in_gyromouse_turndots" ),
	{ ROW_PRESET, "preset", "in_gyromouse_preset", 0, 3, 1, 1, 0, NULL },
	{ ROW_SAVE, "save preset", "", 0, 0, 0, 0, 0, NULL },
	// in preset order
	SLIDER( "turn yaw sens %",	"in_gyromouse_turnsens_yaw",	40, 300, 10, 100, ROW_PRESETVALUE ),
	SLIDER( "turn pitch sens %", "in_gyromouse_turnsens_pitch",	40, 300, 10, 100, ROW_PRESETVALUE ),
	SLIDER( "turn yaw speed",	"in_gyromouse_turnspeed_yaw",	30, 600, 10, 1, ROW_PRESETVALUE ),
	SLIDER( "turn pitch speed",	"in_gyromouse_turnspeed_pitch",	30, 600, 10, 1, ROW_PRESETVALUE ),
	SLIDER( "yaw dead zone %",	"in_gyromouse_inner_yaw",		0, 90, 1, 1, ROW_PRESETVALUE ),
	SLIDER( "pitch dead zone %", "in_gyromouse_inner_pitch",	0, 90, 1, 1, ROW_PRESETVALUE ),
	SLIDER( "zoom turn speed %", "in_gyromouse_zoomscale",		0, 100, 1, 100, ROW_PRESETVALUE ),
	TOGGLE( "settle center",	"in_gyromouse_settle" ),
	{ 0 }
};

static const row_t pageAssist[] = {
	{ ROW_CHOICE, "aim assist", "cl_aimAssist", 0, 2, 1, 1, 0, "off\0always\0zoomed only\0" },
	{ ROW_CHOICE, "assist style", "cl_aimAssistType", 0, 1, 1, 1, 0, "classic\0cod\0" },
	SLIDER( "assist range",		"cl_aimAssistRange",	150, 4000, 50, 1, 0 ),
	SLIDER( "slowdown %",		"cl_aimAssistSlowdown",	0, 90, 5, 100, ROW_COD ),
	SLIDER( "rotation follow %", "cl_aimAssistFollow",	0, 100, 5, 100, ROW_COD ),
	SLIDER( "bubble size %",	"cl_aimAssistBubble",	50, 200, 10, 100, ROW_COD ),
	SLIDER( "pull strength %",	"cl_aimAssistStrength",	0, 100, 5, 100, ROW_CLASSIC ),
	SLIDER( "pull cone (deg)",	"cl_aimAssistAngle",	1, 45, 1, 1, ROW_CLASSIC ),
	TOGGLE( "show assist info",	"cl_aimAssistDebug" ),
	{ 0 }
};

static const row_t pageRumble[] = {
	RUMBLE( "damage rumble %",		"in_rumble",			"damage", 0 ),
	RUMBLE( "fire rumble %",		"in_rumble_fire",		"fire", 0 ),
	RUMBLE( "explosion rumble %",	"in_rumble_explosion",	"explosion", ROW_NOTURT ),
	RUMBLE( "hit rumble %",			"in_rumble_hit",		"hit", ROW_NOTURT ),
	{ 0 }
};

static const row_t pageButtons[] = {
	BIND( "toggle gyro aim",	"togglegyro" ),
	BIND( "hold gyro aim",		"+gyroaim" ),
	BIND( "center gyro",		"gyrorecenter" ),
	BIND( "center both",		"centerview; gyrorecenter" ),
	BIND( "turn 180",			"turn180" ),
	BIND( "weapon wheel",		"+weaponwheel" ),
	BIND( "command wheel",		"+commandwheel" ),
	BIND( "toggle aim assist",	"toggleaimassist" ),
	{ ROW_BIND, "zoom (hold)", "+zoomhold", 0, 0, 0, 0, ROW_URT, NULL },
	{ ROW_BIND, "zoom (toggle)", "togglezoom", 0, 0, 0, 0, ROW_URT, NULL },
	BIND( "shift (hold)",		"+padshift" ),
	TOGGLE( "shift d-pad",		"in_padshift_dpad" ),
	TOGGLE( "shift a/b/x/y",	"in_padshift_face" ),
	TOGGLE( "shift l/r/zl/zr",	"in_padshift_shoulder" ),
	TOGGLE( "shift side buttons", "in_padshift_side" ),
	TOGGLE( "shift stick clicks", "in_padshift_stick" ),
	{ 0 }
};

static const row_t pageScreen[] = {
	{ ROW_CHOICE, "chat", "con_chatPosition", 0, 2, 1, 1, ROW_NOTURT | ROW_NOTCPMA, "top\0bottom\0hidden\0" },
	{ ROW_CHOICE, "kill feed", "con_killPosition", 0, 2, 1, 1, ROW_NOTURT | ROW_NOTCPMA, "top\0bottom\0hidden\0" },
	SLIDER( "chat scale %",		"con_scale",		100, 400, 25, 100, ROW_NOTCPMA ),
	{ ROW_CHOICE, "controller icons", "cl_controllerIcons", 0, 3, 1, 1, 0, "off\0all\0scoreboard only\0nametag only\0" },
	TOGGLE( "send my icon",		"cl_controllerTag" ),
	TOGGLE( "widescreen hud",	"cl_widescreenHud" ),
	TOGGLE( "wider view",		"cl_widescreenFov" ),
	{ ROW_CHOICE, "frame pacing", "cl_framePacing", 0, 2, 1, 1, 0, "off\0split-screen\0always\0" },
	{ ROW_CHOICE, "extra cpu core", "r_smp", 0, 2, 1, 1, 0, "off\0when needed\0always\0" },
	TOGGLE( "show fps",			"cl_showTimes" ),
	TOGGLE( "console keyboard",	"con_autoKeyboard" ),
	{ 0 }
};

static const row_t pageMisc[] = {
	BIND( "voice chat (hold)",	"+voiprecord" ),
	BIND( "voice chat (toggle)", "togglevoiprecord" ),
	TOGGLE( "controller-only servers", "ui_browserControllerOnly" ),
	{ 0 }
};

static const row_t pageSound[] = {
	TOGGLE( "custom music",		"s_userMusic" ),
	TOGGLE( "custom sounds",	"s_userSounds" ),
	TOGGLE( "distance fade",	"s_alFalloff" ),
	TOGGLE( "only list servers with voice", "ui_browserVoiceOnly" ),
	{ 0 }
};

static const struct {
	const char	*name;
	const row_t	*rows;
} pages[] = {
	{ "STICKS", pageSticks },
	{ "GYRO", pageGyro },
	{ "GYRO 2", pageGyro2 },
	{ "ASSIST", pageAssist },
	{ "RUMBLE", pageRumble },
	{ "BUTTONS", pageButtons },
	{ "SCREEN", pageScreen },
	{ "SOUND", pageSound },
	{ "MISC", pageMisc },
};

#define NUM_PAGES		( (int)ARRAY_LEN( pages ) )

// the wii-style presets, as in the Controls menu
#define PRESET_GYRO		0
#define PRESET_WII		1
#define PRESET_SAVED	2
#define PRESET_CUSTOM	3
#define PRESET_VALUES	7

static const char *const presetNames[] = { "gyro turn", "wii turn", "saved", "custom" };
static const int presetGyroTurn[PRESET_VALUES] = { 80, 80, 260, 260, 26, 26, 78 };
static const int presetWiiTurn[PRESET_VALUES] = { 160, 160, 320, 300, 16, 16, 78 };

// layout, in a 640x480 screen centred on the real one
#define TAB_Y			50
#define TAB_W			80
#define ROW_Y			88
#define ROW_H			24		// less if they wouldn't fit
#define LABEL_X			60
#define BAR_X			350
#define BAR_W			150
#define VALUE_X			512
#define CLOSE_X			520
#define CLOSE_Y			440
#define HINT_W			( 19 * 8 )
#define HINT_X			( 320 - HINT_W / 2 )
#define HINT_Y			462
// menus that keep to the middle of the screen have room beside them instead
#define HINT_SIDE_W		( 9 * 8 )
#define HINT_SIDE_Y		442

typedef struct { float x, y, w, h; int menu; } rect_t;

static struct {
	qboolean	modMenus;	// the mod's own ui.qvm is running
	qboolean	open;
	int			page, row;
	int			drag;		// the row whose slider is being dragged, or -1
	int			userSounds;	// s_userSounds when it was opened
	qboolean	waiting;	// for a button to bind
	qboolean	noHint;		// the "Switch settings" hint isn't shown here
	float		cx, cy;		// this screen's cursor
	float		mx, my;		// where the mod's cursor is
	qboolean	onOption;	// it is on something that can be chosen
	qboolean	wasOn;		// or was: it stays highlighted when the cursor drifts off
	float		wasX, wasY;	// where it was on it
	float		seenX, seenY;	// the place this is about
	int			lookUntil;	// the screen may be changing

	// what the d-pad and buttons are doing
	qboolean	held[4];	// d-pad up, down, left, right
	qboolean	heldA, heldB;
	qboolean	bIsEscape, aIsClick;
	int			padFrame, swallowFrame;
	qboolean	padInMenu;	// and whether a menu was open for it
	int			scrollTime, stickY;	// the right stick's height

	// text drawn by the mod's menus this frame
	byte		isGlyph[( MAX_GLYPHS + 7 ) / 8];
	struct { float x1, y1, x2, y2, s, t; qhandle_t shader; } quads[MAX_QUADS];
	int			numQuads;

	// which part of a font's image is which character
	struct { qhandle_t shader; float s, t; } fonts[MAX_NXFONTS][128];
	int			numFonts;

	// from the mod's menu files: the words on them, and where things can be chosen.
	// The d-pad passes over words that are only there to be read
	struct { unsigned hash; short len, menu; qboolean usable; rect_t rect; } texts[MAX_TEXTS];
	int			numTexts;
	rect_t		rects[MAX_RECTS];
	int			numRects;
} nxm;

static qboolean NxMenu_IsUrT( void ) {
	return !Q_stricmp( Cvar_VariableString( "fs_game" ), "q3ut4" );
}

// Urban Terror's menus fill the screen, and only text in them can be found
static qboolean NxMenu_Hops( void ) {
	return nxm.modMenus && NxMenu_IsUrT();
}

qboolean CL_NxMenu_IsOpen( void ) {
	return nxm.open;
}

// the mod's own menus are in use, not ours
qboolean CL_NxMenu_ModMenus( void ) {
	return nxm.modMenus;
}

qboolean CL_NxMenu_WaitingForKey( void ) {
	const int	catcher = Key_GetCatcher();

	if ( !( catcher & KEYCATCH_UI ) || ( catcher & KEYCATCH_CONSOLE ) ) {
		return qfalse;
	}
	return nxm.open ? nxm.waiting : Cvar_VariableIntegerValue( "ui_waitingforkey" ) != 0;
}

// where the cursor is in the mod's menus
void CL_NxMenu_CursorAt( float *x, float *y ) {
	*x = nxm.mx;
	*y = nxm.my;
}

// whether the cursor's 640x480 is stretched over the whole screen
qboolean CL_NxMenu_Stretched( void ) {
	return NxMenu_Hops() && !nxm.open;
}

static float NxMenu_Scale( void ) {
	return cls.glconfig.vidHeight / 480.0f;
}

static float NxMenu_Left( void ) {
	return ( cls.glconfig.vidWidth - 640.0f * NxMenu_Scale() ) * 0.5f;
}

// how far past the 640 wide screen the cursor can go, on either side
static float NxMenu_Bias( void ) {
	const float left = NxMenu_Left();

	return left > 0.0f ? left / NxMenu_Scale() : 0.0f;
}

/*
=================
Values
=================
*/
static qboolean NxMenu_RowShown( const row_t *row ) {
	const qboolean cod = Cvar_VariableValue( "cl_aimAssistType" ) != 0;

	if ( ( row->flags & ROW_COD ) && !cod ) {
		return qfalse;
	}
	if ( ( row->flags & ROW_CLASSIC ) && cod ) {
		return qfalse;
	}
	if ( ( row->flags & ROW_NOTURT ) && NxMenu_IsUrT() ) {
		return qfalse;
	}
	if ( ( row->flags & ROW_URT ) && !NxMenu_IsUrT() ) {
		return qfalse;
	}
	if ( ( row->flags & ROW_NOTCPMA ) && CL_IsCPMA() ) {
		return qfalse;
	}
	return qtrue;
}

// the n'th row showing on this page
static const row_t *NxMenu_Row( int n ) {
	const row_t	*row;

	for ( row = pages[nxm.page].rows; row->label; row++ ) {
		if ( NxMenu_RowShown( row ) && n-- == 0 ) {
			return row;
		}
	}
	return NULL;
}

static int NxMenu_NumRows( void ) {
	int		n = 0;

	while ( NxMenu_Row( n ) ) {
		n++;
	}
	return n;
}

static int NxMenu_RowHeight( void ) {
	return MIN( ROW_H, ( CLOSE_Y - 12 - ROW_Y ) / MAX( 1, NxMenu_NumRows() ) );
}

static int NxMenu_Get( const row_t *row ) {
	float	value = Cvar_VariableValue( row->cvar ) * row->scale;

	if ( row->flags & ROW_SIGNED ) {
		value = fabs( value );
	}
	return (int)floor( value + 0.5f );
}

static void NxMenu_Put( const row_t *row, int value ) {
	float	real = value / row->scale;

	if ( row->flags & ROW_SIGNED ) {
		const float now = Cvar_VariableValue( row->cvar );

		if ( now < 0 || ( now == 0 && ( row->flags & ROW_NEGATIVE ) ) ) {
			real = -real;
		}
	}
	Cvar_SetValue( row->cvar, real );
}

// the seven preset sliders' values as they are now
static void NxMenu_PresetNow( int *values ) {
	const row_t	*row;
	int			i = 0;

	for ( row = pageGyro2; row->label && i < PRESET_VALUES; row++ ) {
		if ( row->flags & ROW_PRESETVALUE ) {
			values[i++] = NxMenu_Get( row );
		}
	}
}

static qboolean NxMenu_PresetValues( int preset, int *values ) {
	char	buffer[128];
	char	*text = buffer;
	int		i;

	if ( preset == PRESET_GYRO || preset == PRESET_WII ) {
		Com_Memcpy( values, preset == PRESET_GYRO ? presetGyroTurn : presetWiiTurn, sizeof( presetGyroTurn ) );
		return qtrue;
	}

	Cvar_VariableStringBuffer( preset == PRESET_SAVED ? "in_gyromouse_saved" : "in_gyromouse_custom",
		buffer, sizeof( buffer ) );
	for ( i = 0; i < PRESET_VALUES; i++ ) {
		const char *token = COM_Parse( &text );

		if ( !token[0] ) {
			return qfalse;
		}
		values[i] = atoi( token );
	}
	return qtrue;
}

static void NxMenu_StorePreset( const char *cvar ) {
	int		v[PRESET_VALUES];

	NxMenu_PresetNow( v );
	Cvar_Set( cvar, va( "%i %i %i %i %i %i %i", v[0], v[1], v[2], v[3], v[4], v[5], v[6] ) );
}

// values changed some other way count as custom
static int NxMenu_Preset( void ) {
	int		preset = Com_Clamp( PRESET_GYRO, PRESET_CUSTOM, Cvar_VariableIntegerValue( "in_gyromouse_preset" ) );
	int		want[PRESET_VALUES], now[PRESET_VALUES];

	if ( preset == PRESET_CUSTOM ) {
		return preset;
	}
	NxMenu_PresetNow( now );
	if ( !NxMenu_PresetValues( preset, want ) || memcmp( want, now, sizeof( now ) ) ) {
		return PRESET_CUSTOM;
	}
	return preset;
}

static void NxMenu_SelectPreset( int preset ) {
	const row_t	*row;
	int			values[PRESET_VALUES];
	int			i = 0;

	if ( NxMenu_Preset() == PRESET_CUSTOM ) {
		NxMenu_StorePreset( "in_gyromouse_custom" );
	}
	if ( NxMenu_PresetValues( preset, values ) ) {
		for ( row = pageGyro2; row->label && i < PRESET_VALUES; row++ ) {
			if ( row->flags & ROW_PRESETVALUE ) {
				NxMenu_Put( row, Com_Clamp( row->min, row->max, values[i++] ) );
			}
		}
	}
	Cvar_SetValue( "in_gyromouse_preset", preset );
}

static void NxMenu_SetSlider( const row_t *row, int value ) {
	value = Com_Clamp( row->min, row->max, value );
	if ( value == NxMenu_Get( row ) ) {
		return;
	}
	NxMenu_Put( row, value );

	if ( row->flags & ROW_PRESETVALUE ) {
		Cvar_SetValue( "in_gyromouse_preset", PRESET_CUSTOM );
		NxMenu_StorePreset( "in_gyromouse_custom" );
	}
	if ( row->flags & ROW_RUMBLE ) {
		const char *command = va( "rumblepreview %s %i\n", row->extra, value );

		// at once if it's another player's turn, so it is their controller
		if ( CL_Local_Current() > 1 ) {
			Cmd_ExecuteString( command );
		} else {
			Cbuf_AddText( command );
		}
	}
}

// the buttons bound to a command, controller ones first
static int NxMenu_Keys( const char *command, int *found, int max ) {
	int		pass, key, num = 0;

	for ( pass = 0; pass < 2; pass++ ) {
		for ( key = 0; key < MAX_KEYS; key++ ) {
			const char *binding = Key_GetBinding( key );

			// SHIFT can have something for a tap as well
			if ( ( key >= K_PAD0_A ) == ( pass == 0 ) && binding && num < max && ( !Q_stricmp( binding, command )
				|| ( Key_IsShiftBind( command ) && Key_ShiftTapCommand( binding ) ) ) ) {
				found[num++] = key;
			}
		}
	}
	return num;
}

static void NxMenu_Unbind( const char *command ) {
	int		found[16];
	int		i, num = NxMenu_Keys( command, found, ARRAY_LEN( found ) );

	for ( i = 0; i < num; i++ ) {
		const char	*tap = Key_ShiftTapCommand( Key_GetBinding( found[i] ) );

		Key_SetBinding( found[i], tap ? tap : "" );
	}
}

// left and right, and A on anything that only has a few values
static void NxMenu_Change( const row_t *row, int dir ) {
	int		value;

	switch ( row->type ) {
		case ROW_TOGGLE:
			Cvar_Set( row->cvar, Cvar_VariableValue( row->cvar ) ? "0" : "1" );
			break;
		case ROW_CHOICE:
			value = NxMenu_Get( row ) + dir;
			value = value > row->max ? row->min : value < row->min ? row->max : value;
			Cvar_SetValue( row->cvar, value );
			break;
		case ROW_SLIDER:
			NxMenu_SetSlider( row, NxMenu_Get( row ) + dir * row->step );
			break;
		case ROW_PRESET:
			NxMenu_SelectPreset( ( NxMenu_Preset() + dir + 4 ) % 4 );
			break;
		default:
			break;
	}
}

static void NxMenu_Activate( const row_t *row ) {
	switch ( row->type ) {
		case ROW_SAVE:
			NxMenu_StorePreset( "in_gyromouse_saved" );
			Cvar_SetValue( "in_gyromouse_preset", PRESET_SAVED );
			break;
		case ROW_BIND:
			nxm.waiting = qtrue;
			break;
		case ROW_SLIDER:
			break;
		default:
			NxMenu_Change( row, 1 );
			break;
	}
}

// X puts a setting back to its default, or unbinds
static void NxMenu_Reset( const row_t *row ) {
	if ( row->type == ROW_BIND ) {
		NxMenu_Unbind( row->cvar );
	} else if ( row->cvar[0] && row->type != ROW_PRESET ) {
		Cvar_Reset( row->cvar );
		if ( row->flags & ROW_PRESETVALUE ) {
			Cvar_SetValue( "in_gyromouse_preset", PRESET_CUSTOM );
			NxMenu_StorePreset( "in_gyromouse_custom" );
		}
	}
}

/*
=================
This screen
=================
*/
static void NxMenu_Open( void ) {
	nxm.open = qtrue;
	nxm.row = 0;
	nxm.drag = -1;
	nxm.waiting = qfalse;
	nxm.cx = 320;
	nxm.cy = 240;
	nxm.userSounds = Cvar_VariableIntegerValue( "s_userSounds" );
}

static void NxMenu_Close( void ) {
	if ( nxm.open && nxm.userSounds != Cvar_VariableIntegerValue( "s_userSounds" ) ) {
		Cbuf_AddText( "snd_restart\n" );	// they are picked when loading
	}
	nxm.open = qfalse;
	nxm.waiting = qfalse;
	nxm.drag = -1;
}

static void NxMenu_Page( int dir ) {
	nxm.page = ( nxm.page + dir + NUM_PAGES ) % NUM_PAGES;
	nxm.row = 0;
	nxm.drag = -1;
	nxm.waiting = qfalse;
}

static int NxMenu_RowAt( float y ) {
	const int n = (int)floor( ( y - ROW_Y ) / NxMenu_RowHeight() );

	return n >= 0 && n < NxMenu_NumRows() ? n : -1;
}

static void NxMenu_Drag( void ) {
	const row_t	*row = NxMenu_Row( nxm.drag );
	float		f;

	if ( !row || row->type != ROW_SLIDER ) {
		nxm.drag = -1;
		return;
	}
	f = Com_Clamp( 0, 1, ( nxm.cx - BAR_X ) / BAR_W );
	NxMenu_SetSlider( row, row->min + (int)floor( f * ( row->max - row->min ) / row->step + 0.5f ) * row->step );
}

// whether the cursor is on a slider's bar, and starts dragging it
static qboolean NxMenu_StartDrag( void ) {
	const int	n = NxMenu_RowAt( nxm.cy );
	const row_t	*row = n >= 0 ? NxMenu_Row( n ) : NULL;

	if ( !row || row->type != ROW_SLIDER || nxm.cx < BAR_X - 10 || nxm.cx > BAR_X + BAR_W + 10 ) {
		return qfalse;
	}
	nxm.row = n;
	nxm.drag = n;
	NxMenu_Drag();
	return qtrue;
}

// a click or tap. Only what is clicked on changes
static void NxMenu_Click( void ) {
	const int	n = NxMenu_RowAt( nxm.cy );
	const row_t	*row;
	const int	tab = (int)floor( ( nxm.cx - ( 320 - TAB_W * NUM_PAGES / 2 ) ) / TAB_W );

	if ( nxm.cy >= TAB_Y - 8 && nxm.cy < TAB_Y + 24 && tab >= 0 && tab < NUM_PAGES ) {
		NxMenu_Page( tab - nxm.page );
		return;
	}
	if ( nxm.cy >= CLOSE_Y - 6 && nxm.cx >= CLOSE_X - 8 && nxm.cx < CLOSE_X + 80 ) {
		NxMenu_Close();
		return;
	}
	if ( n < 0 ) {
		return;
	}
	row = NxMenu_Row( n );
	nxm.row = n;
	if ( row->type == ROW_SLIDER ) {
		NxMenu_StartDrag();
	} else if ( nxm.cx >= BAR_X - 10 || row->type == ROW_SAVE ) {
		NxMenu_Activate( row );
	}
}

static void NxMenu_Key( int key ) {
	const row_t	*row = NxMenu_Row( nxm.row );
	const int	num = NxMenu_NumRows();

	if ( nxm.waiting ) {
		int		found[16];

		if ( key == K_ESCAPE || key == K_PAD0_START ) {
			nxm.waiting = qfalse;
			nxm.swallowFrame = cls.framecount;
		} else if ( key >= K_PAD0_A && row && row->type == ROW_BIND ) {
			// two buttons at most, as in the Controls menu
			if ( NxMenu_Keys( row->cvar, found, ARRAY_LEN( found ) ) >= 2 ) {
				NxMenu_Unbind( row->cvar );
			}
			Key_SetBinding( key, row->cvar );
			nxm.waiting = qfalse;
			nxm.swallowFrame = cls.framecount;
		}
		return;
	}

	switch ( key ) {
		case K_ESCAPE:
		case K_MOUSE2:
		case K_PAD0_A:			// the B button
		case K_PAD0_BACK:
		case K_PAD0_START:
			NxMenu_Close();
			nxm.swallowFrame = cls.framecount;
			break;
		case K_PAD0_LEFTSHOULDER:
			NxMenu_Page( -1 );
			break;
		case K_PAD0_RIGHTSHOULDER:
			NxMenu_Page( 1 );
			break;
		case K_UPARROW:
			nxm.row = ( nxm.row + num - 1 ) % num;
			break;
		case K_DOWNARROW:
			nxm.row = ( nxm.row + 1 ) % num;
			break;
		case K_LEFTARROW:
		case K_RIGHTARROW:
			if ( row ) {
				NxMenu_Change( row, key == K_LEFTARROW ? -1 : 1 );
			}
			break;
		case K_ENTER:
			if ( row ) {
				NxMenu_Activate( row );
			}
			break;
		case K_PAD0_Y:			// the X button
			if ( row ) {
				NxMenu_Reset( row );
			}
			break;
		case K_MOUSE1:
			if ( nxm.drag < 0 ) {
				NxMenu_Click();
			}
			break;
		default:
			break;
	}
	// changing the style changes which rows there are
	if ( nxm.row >= NxMenu_NumRows() ) {
		nxm.row = NxMenu_NumRows() - 1;
	}
}

/*
=================
Moving between labels
=================
*/
typedef struct {
	float	x1, y1, x2, y2;
	int		first, count;	// the glyphs
} label_t;

// puts the glyphs drawn this frame back together into words and lines
static int NxMenu_Labels( label_t *labels ) {
	const float	gap = cls.glconfig.vidHeight / 36.0f;
	int			i, num = 0;

	for ( i = 0; i < nxm.numQuads; i++ ) {
		label_t	*last = num ? &labels[num - 1] : NULL;

		if ( last && nxm.quads[i].y1 < last->y2 + 3 && nxm.quads[i].y2 > last->y1 - 3
			&& nxm.quads[i].x1 < last->x2 + gap && nxm.quads[i].x1 > last->x1 - gap ) {
			last->x1 = MIN( last->x1, nxm.quads[i].x1 );
			last->y1 = MIN( last->y1, nxm.quads[i].y1 );
			last->x2 = MAX( last->x2, nxm.quads[i].x2 );
			last->y2 = MAX( last->y2, nxm.quads[i].y2 );
			last->count++;
		} else if ( num < MAX_LABELS ) {
			labels[num].x1 = nxm.quads[i].x1;
			labels[num].y1 = nxm.quads[i].y1;
			labels[num].x2 = nxm.quads[i].x2;
			labels[num].y2 = nxm.quads[i].y2;
			labels[num].first = i;
			labels[num].count = 1;
			num++;
		}
	}
	return num;
}

// text is compared by its letters and digits alone
static unsigned NxMenu_Hash( unsigned hash, int ch ) {
	return ( hash ^ tolower( ch ) ) * 16777619u;
}

static int NxMenu_Char( int quad ) {
	int		f, ch;

	for ( f = 0; f < nxm.numFonts; f++ ) {
		for ( ch = '0'; ch <= 'z'; ch++ ) {
			if ( nxm.fonts[f][ch].shader == nxm.quads[quad].shader && isalnum( ch )
				&& fabs( nxm.fonts[f][ch].s - nxm.quads[quad].s ) < 0.0001f
				&& fabs( nxm.fonts[f][ch].t - nxm.quads[quad].t ) < 0.0001f ) {
				return ch;
			}
		}
	}
	return 0;
}

/*
Whether words at a place are only there to be read, like a title or the copyright
line: -1 if no menu file has them, so it isn't known
*/
static int NxMenu_Reading( unsigned hash, int len, float x, float y ) {
	int		result = -1;
	int		i, j;

	for ( i = 0; i < nxm.numTexts; i++ ) {
		if ( nxm.texts[i].hash != hash || nxm.texts[i].len != len ) {
			continue;
		}
		if ( nxm.texts[i].usable ) {
			return 0;
		}
		// often the words are only drawn, with an unseen button over them
		for ( j = 0; j < nxm.numRects; j++ ) {
			if ( nxm.rects[j].menu == nxm.texts[i].menu
				&& x >= nxm.rects[j].x - 4 && x <= nxm.rects[j].x + nxm.rects[j].w + 4
				&& y >= nxm.rects[j].y - 4 && y <= nxm.rects[j].y + nxm.rects[j].h + 4 ) {
				return 0;
			}
		}
		result = 1;
	}
	return result;
}

// a label's letters and digits, the shadow left out. Returns how many
static int NxMenu_LabelText( const label_t *label, char *out, int size ) {
	int		i, len = 0;

	for ( i = label->first; i < label->first + label->count && len < size; i++ ) {
		int		ch;

		// the same glyph a pixel or two along is its shadow
		if ( i > label->first && nxm.quads[i].shader == nxm.quads[i - 1].shader
			&& nxm.quads[i].s == nxm.quads[i - 1].s && nxm.quads[i].t == nxm.quads[i - 1].t
			&& fabs( nxm.quads[i].x1 - nxm.quads[i - 1].x1 ) < 2.6f ) {
			continue;
		}
		ch = NxMenu_Char( i );
		if ( ch ) {
			out[len++] = ch;
		}
	}
	return len;
}

static qboolean NxMenu_IsStatic( const label_t *label, float x, float y ) {
	char		text[128];
	const int	len = NxMenu_LabelText( label, text, sizeof( text ) );
	unsigned	hash = 2166136261u;
	int			i;

	// a sentence, like those under the box for your nickname
	if ( len >= 40 ) {
		return qtrue;
	}
	for ( i = 0; i < len; i++ ) {
		hash = NxMenu_Hash( hash, text[i] );

		// a long line may have something after it, like a version number
		if ( i + 1 >= 10 && NxMenu_Reading( hash, i + 1, x, y ) == 1 ) {
			return qtrue;
		}
	}
	return len == 0 || NxMenu_Reading( hash, len, x, y ) == 1;
}

// the words and places of every item in the mod's menu files
static void NxMenu_ReadMenuFiles( void ) {
	char	**files;
	int		i, menu = 0, numFiles;

	nxm.numTexts = 0;
	nxm.numRects = 0;
	files = FS_ListFiles( "ui", ".menu", &numFiles );
	for ( i = 0; i < numFiles; i++ ) {
		void		*buffer;
		char		*text;
		// the item or menu being read
		unsigned	hash = 0;
		int			len = 0;
		qboolean	item = qfalse, decoration = qfalse, chosen = qfalse, placed = qfalse;
		float		rect[4], menuX = 0, menuY = 0;

		if ( FS_ReadFile( va( "ui/%s", files[i] ), &buffer ) < 0 ) {
			continue;
		}
		text = buffer;
		while ( 1 ) {
			const char	*token = COM_Parse( &text );
			const qboolean last = !text;

			if ( last || !Q_stricmp( token, "itemDef" ) || !Q_stricmp( token, "menuDef" ) ) {
				const qboolean usable = chosen && !decoration;

				if ( item && len && nxm.numTexts < MAX_TEXTS ) {
					nxm.texts[nxm.numTexts].hash = hash;
					nxm.texts[nxm.numTexts].len = len;
					nxm.texts[nxm.numTexts].menu = menu;
					nxm.texts[nxm.numTexts].usable = usable;
					Com_Memset( &nxm.texts[nxm.numTexts].rect, 0, sizeof( rect_t ) );
					if ( placed ) {
						nxm.texts[nxm.numTexts].rect.x = menuX + rect[0];
						nxm.texts[nxm.numTexts].rect.y = menuY + rect[1];
						nxm.texts[nxm.numTexts].rect.w = rect[2];
						nxm.texts[nxm.numTexts].rect.h = rect[3];
					}
					nxm.numTexts++;
				}
				// only unseen buttons: the bind rows of a hidden tab shouldn't count
				if ( item && usable && placed && !len && nxm.numRects < MAX_RECTS ) {
					nxm.rects[nxm.numRects].x = menuX + rect[0];
					nxm.rects[nxm.numRects].y = menuY + rect[1];
					nxm.rects[nxm.numRects].w = rect[2];
					nxm.rects[nxm.numRects].h = rect[3];
					nxm.rects[nxm.numRects].menu = menu;
					nxm.numRects++;
				}
				if ( last ) {
					break;
				}
				item = !Q_stricmp( token, "itemDef" );
				if ( !item ) {
					menu++;
					menuX = menuY = 0;
				}
				len = 0;
				decoration = chosen = placed = qfalse;
			} else if ( !Q_stricmp( token, "rect" ) ) {
				int		j;

				for ( j = 0; j < 4; j++ ) {
					rect[j] = atof( COM_Parse( &text ) );
				}
				if ( item ) {
					placed = qtrue;
				} else {
					menuX = rect[0];
					menuY = rect[1];
				}
			} else if ( !Q_stricmp( token, "decoration" ) ) {
				decoration = qtrue;
			} else if ( !Q_stricmp( token, "action" ) || !Q_stricmp( token, "cvar" ) ) {
				chosen = qtrue;
			} else if ( !Q_stricmp( token, "text" ) ) {
				const char	*c = COM_Parse( &text );

				for ( hash = 2166136261u, len = 0; *c; c++ ) {
					if ( Q_IsColorString( c ) ) {
						c++;
					} else if ( isalnum( (unsigned char)*c ) ) {
						hash = NxMenu_Hash( hash, *c );
						len++;
					}
				}
			}
		}
		FS_FreeFile( buffer );
	}
	FS_FreeFileList( files );
}

// some words are the caption under an unlabelled button, like the arrow over
// "start server": the button is what has to be clicked
static const rect_t *NxMenu_ButtonAbove( const label_t *label, float x, float y ) {
	char		text[128];
	const int	len = NxMenu_LabelText( label, text, sizeof( text ) );
	unsigned	hash = 2166136261u;
	int			i, j;

	for ( i = 0; i < len; i++ ) {
		hash = NxMenu_Hash( hash, text[i] );
	}
	for ( i = 0; i < nxm.numRects; i++ ) {
		const rect_t	*r = &nxm.rects[i];
		const float		below = y - ( r->y + r->h );

		if ( r->w > 48 || r->h > 48 || x < r->x - 4 || x > r->x + r->w + 4 || below < 0 || below > 24 ) {
			continue;
		}
		// the same menu draws these words without a button of their own
		for ( j = 0; j < nxm.numTexts; j++ ) {
			if ( nxm.texts[j].menu == r->menu && !nxm.texts[j].usable
				&& nxm.texts[j].len == len && nxm.texts[j].hash == hash ) {
				return r;
			}
		}
	}
	return NULL;
}

static qboolean NxMenu_InRect( const rect_t *r, float x, float y, float margin ) {
	return x >= r->x - margin && x <= r->x + r->w + margin && y >= r->y - margin && y <= r->y + r->h + margin;
}

// Whether a place is on what a label belongs to: the whole of its item or button, as
// that is highlighted from anywhere on it. "middle" is where to click it
static qboolean NxMenu_OnLabel( const label_t *label, float atX, float atY, float middle[2] ) {
	const float		sx = 640.0f / cls.glconfig.vidWidth;
	const float		sy = 480.0f / cls.glconfig.vidHeight;
	const rect_t	own = { label->x1 * sx, label->y1 * sy, ( label->x2 - label->x1 ) * sx, ( label->y2 - label->y1 ) * sy, 0 };
	const float		x = own.x + own.w * 0.5f, y = own.y + own.h * 0.5f;
	const rect_t	*button;
	char			text[128];
	unsigned		hash = 2166136261u;
	int				i, j, k, len;

	if ( fabs( atY - y ) > 60 ) {
		return qfalse;
	}
	middle[0] = x;
	middle[1] = y;
	button = NxMenu_ButtonAbove( label, x, y );
	if ( button ) {
		middle[0] = button->x + button->w * 0.5f;
		middle[1] = button->y + button->h * 0.5f;
		return NxMenu_InRect( button, atX, atY, 0 );
	}
	if ( NxMenu_IsStatic( label, x, y ) ) {
		return qfalse;
	}
	if ( NxMenu_InRect( &own, atX, atY, 4 ) ) {
		return qtrue;
	}
	// (a value may come after the words)
	len = NxMenu_LabelText( label, text, sizeof( text ) );
	for ( i = 0; i < len; i++ ) {
		hash = NxMenu_Hash( hash, text[i] );
		for ( j = 0; j < nxm.numTexts; j++ ) {
			if ( nxm.texts[j].hash != hash || nxm.texts[j].len != i + 1 ) {
				continue;
			}
			if ( nxm.texts[j].usable ) {
				if ( NxMenu_InRect( &nxm.texts[j].rect, x, y, 4 ) && NxMenu_InRect( &nxm.texts[j].rect, atX, atY, 0 ) ) {
					return qtrue;
				}
				continue;
			}
			for ( k = 0; k < nxm.numRects; k++ ) {
				// (a tall one is some other menu's, with the same words in it)
				if ( nxm.rects[k].menu == nxm.texts[j].menu && nxm.rects[k].h <= 48 && NxMenu_InRect( &nxm.rects[k], x, y, 4 )
					&& NxMenu_InRect( &nxm.rects[k], atX, atY, 0 ) ) {
					return qtrue;
				}
			}
		}
	}
	return qfalse;
}

// every frame, after the menus have drawn: remembers what the cursor was last on
static void NxMenu_NoteOption( void ) {
	static label_t	labels[MAX_LABELS];
	float			middle[2] = { nxm.mx, nxm.my };
	int				i, num;

	if ( nxm.mx == nxm.seenX && nxm.my == nxm.seenY && cls.realtime > nxm.lookUntil ) {
		return;
	}
	nxm.seenX = nxm.mx;
	nxm.seenY = nxm.my;
	num = NxMenu_Labels( labels );
	for ( i = 0; i < num && !NxMenu_OnLabel( &labels[i], nxm.mx, nxm.my, middle ); i++ )
		;
	nxm.onOption = i < num || CL_TextBox_IsLit();
	if ( nxm.onOption ) {
		nxm.wasOn = qtrue;
		nxm.wasX = i < num ? middle[0] : nxm.mx;
		nxm.wasY = i < num ? middle[1] : nxm.my;
	}
}

// something was chosen, or a menu closed
static void NxMenu_ForgetOption( void ) {
	nxm.wasOn = qfalse;
	nxm.lookUntil = cls.realtime + 500;
}

static void NxMenu_MoveModCursor( float x, float y ) {
	CL_TextBox_StopEditing();		// the menus don't follow the cursor until then
	// to the top left corner and from there, so it can't drift
	CL_MouseEvent( -4096, -4096, cls.realtime );
	CL_MouseEvent( (int)( x + 0.5f ), (int)( y + 0.5f ), cls.realtime );
}

// to the nearest label in the direction pressed (0 up, 1 down, 2 left, 3 right)
static void NxMenu_Hop( int dir ) {
	static label_t	labels[MAX_LABELS];
	const float		sx = 640.0f / cls.glconfig.vidWidth;
	const float		sy = 480.0f / cls.glconfig.vidHeight;
	const float		s = NxMenu_Scale();
	int				num = NxMenu_Labels( labels );
	float			best = 1e9f, bestX = 0, bestY = 0;
	float			near = 1e9f, nearX = 0, nearY = 0;
	qboolean		onLabel = qfalse;
	int				i;

	// the "Switch settings" hint is a stop too (it has no glyphs, so no count)
	if ( num < MAX_LABELS && !nxm.noHint ) {
		labels[num].x1 = NxMenu_Left() + HINT_X * s;
		labels[num].x2 = labels[num].x1 + HINT_W * s;
		labels[num].y1 = HINT_Y * s;
		labels[num].y2 = ( HINT_Y + 16 ) * s;
		labels[num].first = labels[num].count = 0;
		num++;
	}

	for ( i = 0; i < num; i++ ) {
		float		x1 = labels[i].x1 * sx, x2 = labels[i].x2 * sx;
		float		y1 = labels[i].y1 * sy, y2 = labels[i].y2 * sy;
		float		x = ( x1 + x2 ) * 0.5f, y = ( y1 + y2 ) * 0.5f;
		float		offX, offY, ahead, cost;

		if ( x < 0 || x > 640 || y < 0 || y > 480 ) {
			continue;
		}
		if ( labels[i].count ) {
			const rect_t	*button = NxMenu_ButtonAbove( &labels[i], x, y );

			if ( button ) {
				x1 = button->x;
				x2 = button->x + button->w;
				y1 = button->y;
				y2 = button->y + button->h;
				x = ( x1 + x2 ) * 0.5f;
				y = ( y1 + y2 ) * 0.5f;
			} else if ( NxMenu_IsStatic( &labels[i], x, y ) ) {
				continue;
			}
		}
		// how far the cursor is to the side of it, or above or below it
		offX = nxm.mx < x1 ? x1 - nxm.mx : nxm.mx > x2 ? nxm.mx - x2 : 0;
		offY = fabs( y - nxm.my );
		if ( offX <= 0 && offY <= ( y2 - y1 ) * 0.5f + 4 ) {
			onLabel = qtrue;
		}
		if ( offX + offY < near ) {
			near = offX + offY;
			nearX = x;
			nearY = y;
		}
		if ( dir < 2 ) {
			ahead = dir == 0 ? nxm.my - y : y - nxm.my;
			if ( ahead < 8 ) {
				continue;
			}
			cost = ahead + offX * 3.0f + fabs( x - nxm.mx ) * 0.1f;
		} else {
			// only labels entirely off to that side
			ahead = dir == 2 ? nxm.mx - x2 : x1 - nxm.mx;
			if ( ahead < 4 ) {
				continue;
			}
			cost = ahead + offY * 3.0f;
			// along the bottom of the screen is one row, though not quite level:
			// stay on it while there is something further along it
			if ( nxm.my > 420 ) {
				cost = y > 420 ? ahead + offY : cost + 2000.0f;
			}
		}
		if ( cost < best ) {
			best = cost;
			bestX = x;
			bestY = y;
		}
	}

	if ( best < 1e9f ) {
		NxMenu_MoveModCursor( bestX, bestY );
	} else if ( !onLabel && near < 1e9f ) {
		NxMenu_MoveModCursor( nearX, nearY );
	}
}

/*
=================
Hooks
=================
*/
void CL_NxMenu_InitUI( void ) {
	Com_Memset( &nxm.isGlyph, 0, sizeof( nxm.isGlyph ) );
	nxm.numQuads = 0;
	nxm.modMenus = FS_ModMenus();
	nxm.mx = 320;
	nxm.my = 240;
	nxm.numFonts = 0;
	nxm.numTexts = 0;
	nxm.numRects = 0;
	nxm.onOption = nxm.wasOn = qfalse;
	if ( NxMenu_Hops() ) {
		NxMenu_ReadMenuFiles();
	}
	CL_Q3Menu_Init();
	NxMenu_Close();
}

void CL_NxMenu_Font( const fontInfo_t *font ) {
	int		i;

	for ( i = 0; i < GLYPHS_PER_FONT; i++ ) {
		const qhandle_t h = font->glyphs[i].glyph;

		if ( h > 0 && h < MAX_GLYPHS ) {
			nxm.isGlyph[h >> 3] |= 1 << ( h & 7 );
		}
	}
	if ( nxm.numFonts < MAX_NXFONTS ) {
		for ( i = 0; i < 128; i++ ) {
			nxm.fonts[nxm.numFonts][i].shader = font->glyphs[i].glyph;
			nxm.fonts[nxm.numFonts][i].s = font->glyphs[i].s;
			nxm.fonts[nxm.numFonts][i].t = font->glyphs[i].t;
		}
		nxm.numFonts++;
	}
}

// the menus are about to draw
void CL_NxMenu_BeginFrame( void ) {
	nxm.numQuads = 0;
}

void CL_NxMenu_Quad( float x, float y, float w, float h, float s, float t, qhandle_t shader ) {
	if ( shader <= 0 || shader >= MAX_GLYPHS || !( nxm.isGlyph[shader >> 3] & ( 1 << ( shader & 7 ) ) )
		|| w <= 0 || h <= 0 || nxm.numQuads >= MAX_QUADS ) {
		return;
	}
	nxm.quads[nxm.numQuads].x1 = x;
	nxm.quads[nxm.numQuads].y1 = y;
	nxm.quads[nxm.numQuads].x2 = x + w;
	nxm.quads[nxm.numQuads].y2 = y + h;
	nxm.quads[nxm.numQuads].s = s;
	nxm.quads[nxm.numQuads].t = t;
	nxm.quads[nxm.numQuads].shader = shader;
	nxm.numQuads++;
}

// the mod's menu bound a key
void CL_NxMenu_Bound( void ) {
	if ( nxm.padFrame == cls.framecount ) {
		nxm.swallowFrame = cls.framecount;
	}
}

// Urban Terror's screens for picking gear and a team, which are the ones with
// this on a tab near the top. The hint is left off them, as they are used in play
static qboolean NxMenu_IsGearOrTeam( void ) {
	static const char	tab[] = "weaponsitems";		// "weapons / items"
	const float			top = cls.glconfig.vidHeight * 70 / 480.0f;
	const float			bottom = cls.glconfig.vidHeight * 110 / 480.0f;
	const float			shadow = cls.glconfig.vidWidth * 2.2f / 640.0f;
	int					i, last = -1, matched = 0;

	for ( i = 0; i < nxm.numQuads; i++ ) {
		int		ch;

		if ( nxm.quads[i].y1 < top || nxm.quads[i].y2 > bottom ) {
			continue;
		}
		// the same glyph just beside it is its shadow
		if ( last >= 0 && nxm.quads[i].shader == nxm.quads[last].shader
			&& nxm.quads[i].s == nxm.quads[last].s && nxm.quads[i].t == nxm.quads[last].t
			&& fabs( nxm.quads[i].x1 - nxm.quads[last].x1 ) < shadow ) {
			continue;
		}
		last = i;
		ch = tolower( NxMenu_Char( i ) );
		if ( !ch ) {
			continue;
		}
		// (no part of the word is also how it starts)
		matched = ch == tab[matched] ? matched + 1 : ch == tab[0];
		if ( !tab[matched] ) {
			return qtrue;
		}
	}
	return qfalse;
}

// Quake 3's menus, and most mods', have the copyright where the hint would be, but
// nothing at the sides of a wide screen. Returns where it goes there, or 0
static float NxMenu_HintSide( void ) {
	const float	bias = NxMenu_Bias();

	return !NxMenu_Hops() && bias >= HINT_SIDE_W + 16 ? 640 + ( bias - HINT_SIDE_W ) * 0.5f : 0;
}

/*
=================
CL_NxMenu_PlaceCursor

Puts the mod's cursor somewhere on its 640x480 screen. qfalse if it can only be moved
=================
*/
qboolean CL_NxMenu_PlaceCursor( float x, float y ) {
	if ( nxm.open || !( Key_GetCatcher() & KEYCATCH_UI ) || !CL_Q3Menu_SetCursor( x, y ) ) {
		return qfalse;
	}
	CL_Q3Menu_Cursor( &nxm.mx, &nxm.my );
	return qtrue;
}

// whether a click at the mod's cursor is on the "Switch settings" hint
static qboolean NxMenu_OnHint( void ) {
	const float	s = NxMenu_Scale();
	float		x, y;

	if ( nxm.noHint ) {
		return qfalse;
	}
	if ( NxMenu_HintSide() ) {
		CL_Q3Menu_Cursor( &nxm.mx, &nxm.my );
		// (some stop at the edge of the menu, just short of it)
		return nxm.my >= HINT_SIDE_Y - 8
			&& ( nxm.mx >= NxMenu_HintSide() - 8 || ( nxm.mx >= 639.5f && nxm.mx <= 640.5f ) );
	}
	if ( NxMenu_Hops() ) {
		x = nxm.mx * cls.glconfig.vidWidth / 640.0f;
	} else {
		x = nxm.mx * s + NxMenu_Left();
	}
	y = nxm.my * s;
	return x >= NxMenu_Left() + ( HINT_X - 8 ) * s && x <= NxMenu_Left() + ( HINT_X + HINT_W + 8 ) * s
		&& y >= ( HINT_Y - 8 ) * s;
}

/*
Every key press and release comes through here first. Returns qtrue when the
press has been dealt with, and may change the key.
*/
qboolean CL_NxMenu_KeyEvent( int *key, qboolean down ) {
	const int	k = *key;
	const qboolean synthetic = k == K_ENTER || k == K_MOUSE1 || k == K_MOUSE2
		|| k == K_UPARROW || k == K_DOWNARROW || k == K_LEFTARROW || k == K_RIGHTARROW;

	// these come after the button that made them, in the same frame
	switch ( k ) {
		case K_PAD0_DPAD_UP:	nxm.held[0] = down; break;
		case K_PAD0_DPAD_DOWN:	nxm.held[1] = down; break;
		case K_PAD0_DPAD_LEFT:	nxm.held[2] = down; break;
		case K_PAD0_DPAD_RIGHT:	nxm.held[3] = down; break;
		case K_PAD0_A:			nxm.heldB = down; break;
		case K_PAD0_B:			nxm.heldA = down; break;
		default:				break;
	}

	if ( !down ) {
		if ( k == K_MOUSE1 ) {
			nxm.drag = -1;
		} else if ( k == K_MOUSE2 && nxm.bIsEscape ) {
			nxm.bIsEscape = qfalse;
			*key = K_ESCAPE;
		} else if ( k == K_ENTER && nxm.aIsClick ) {
			nxm.aIsClick = qfalse;
			*key = K_MOUSE1;
		}
		return qfalse;
	}

	if ( !synthetic && k >= K_PAD0_A ) {
		nxm.padFrame = cls.framecount;
		nxm.padInMenu = ( Key_GetCatcher() & KEYCATCH_UI ) != 0;
	}
	// In a menu a pad button also sends a mouse button, Enter or an arrow. If the
	// menu has already closed on the button itself, that must not reach the game:
	// B's is strafe in Quake 3's old binds, and nothing would let go of it
	// (only for a press made in a menu: they also skip videos, where there is none)
	if ( synthetic && nxm.padFrame == cls.framecount && nxm.padInMenu
		&& !( Key_GetCatcher() & ( KEYCATCH_UI | KEYCATCH_CONSOLE ) ) ) {
		return qtrue;
	}
	// (the Y button also sends this, which isn't for the console while it is being bound)
	if ( k == K_CONSOLE && nxm.open && ( nxm.waiting || nxm.swallowFrame == cls.framecount ) ) {
		return qtrue;
	}
	if ( k == K_CONSOLE || ( Key_GetCatcher() & KEYCATCH_CONSOLE ) || !( Key_GetCatcher() & KEYCATCH_UI ) ) {
		return qfalse;
	}
	if ( synthetic && nxm.swallowFrame == cls.framecount ) {
		return qtrue;
	}

	if ( nxm.open ) {
		NxMenu_Key( k );
		return qtrue;
	}
	if ( !nxm.modMenus ) {
		return qfalse;
	}

	if ( k == K_PAD0_BACK || ( k == K_MOUSE1 && NxMenu_OnHint() ) ) {
		NxMenu_Open();
		nxm.swallowFrame = cls.framecount;
		return qtrue;
	}
	if ( k == K_MOUSE2 && nxm.heldB ) {
		NxMenu_ForgetOption();
		nxm.bIsEscape = qtrue;
		*key = K_ESCAPE;
		return qfalse;
	}
	if ( NxMenu_Hops() ) {
		if ( k == K_MOUSE1 || k == K_ESCAPE ) {
			NxMenu_ForgetOption();
		}
		// A clicks what the cursor is on, whichever panel it's in
		if ( k == K_ENTER && nxm.heldA && NxMenu_OnHint() ) {
			NxMenu_Open();
			nxm.swallowFrame = cls.framecount;
			return qtrue;
		}
		if ( k == K_ENTER && nxm.heldA ) {
			// A is for what is highlighted, also if the cursor has drifted off it
			if ( !nxm.onOption && nxm.wasOn ) {
				NxMenu_MoveModCursor( nxm.wasX, nxm.wasY );
			}
			NxMenu_ForgetOption();
			nxm.aIsClick = qtrue;
			*key = K_MOUSE1;
		} else if ( ( ( k == K_LEFTARROW && nxm.held[2] ) || ( k == K_RIGHTARROW && nxm.held[3] ) )
			&& CL_TextBox_Arrow( k ) ) {
			return qtrue;
		} else if ( k == K_UPARROW && nxm.held[0] ) {
			NxMenu_Hop( 0 );
			return qtrue;
		} else if ( k == K_DOWNARROW && nxm.held[1] ) {
			NxMenu_Hop( 1 );
			return qtrue;
		} else if ( k == K_LEFTARROW && nxm.held[2] ) {
			NxMenu_Hop( 2 );
			return qtrue;
		} else if ( k == K_RIGHTARROW && nxm.held[3] ) {
			NxMenu_Hop( 3 );
			return qtrue;
		}
	} else if ( k == K_MOUSE1 && ( CL_Q3Menu_Misses() || CL_Q3Menu_OpenBox( qtrue ) ) ) {
		return qtrue;
	} else {
		static const int	arrows[] = { K_UPARROW, K_DOWNARROW, K_LEFTARROW, K_RIGHTARROW };
		int					i;

		for ( i = 0; i < 4; i++ ) {
			if ( k == arrows[i] && nxm.held[i] && CL_Q3Menu_Arrow( i, k ) ) {
				return qtrue;
			}
		}
		if ( k == K_ENTER && nxm.heldA && ( CL_Q3Menu_OpenBox( qfalse ) || CL_Q3Menu_Enter() ) ) {
			return qtrue;
		}
	}
	return qfalse;
}

// qtrue when this screen takes the cursor's movement
qboolean CL_NxMenu_MouseEvent( int dx, int dy ) {
	const float	bias = NxMenu_Bias();
	const qboolean jump = dx <= -4096;	// on the way to a new position

	if ( !( Key_GetCatcher() & KEYCATCH_UI ) ) {
		return qfalse;
	}
	if ( !nxm.open ) {
		const float side = NxMenu_Hops() ? 0 : bias;

		CL_Q3Menu_Moved();

		nxm.mx = Com_Clamp( -side, 640 + side, nxm.mx + dx );
		nxm.my = Com_Clamp( 0, 480, nxm.my + dy );
		return qfalse;
	}

	nxm.cx = Com_Clamp( -bias, 640 + bias, nxm.cx + dx );
	nxm.cy = Com_Clamp( 0, 480, nxm.cy + dy );
	if ( jump ) {
		return qtrue;
	}
	// a slider follows a finger or ZR held on it
	if ( nxm.drag >= 0 ) {
		NxMenu_Drag();
	} else if ( !( Cvar_VariableIntegerValue( "nx_touch" ) && NxMenu_StartDrag() ) && !nxm.waiting ) {
		const int n = NxMenu_RowAt( nxm.cy );

		if ( n >= 0 ) {
			nxm.row = n;
		}
	}
	return qtrue;
}

/*
=================
Drawing
=================
*/
static void NxMenu_Fill( float x, float y, float w, float h, const float *color ) {
	const float	s = NxMenu_Scale();

	re.SetColor( color );
	re.DrawStretchPic( NxMenu_Left() + x * s, y * s, w * s, h * s, 0, 0, 0, 0, cls.whiteShader );
	re.SetColor( NULL );
}

static void NxMenu_Text( float x, float y, float size, const char *text, const float *color ) {
	const float	s = NxMenu_Scale() * size;
	float		px = NxMenu_Left() + x * NxMenu_Scale();

	re.SetColor( color );
	for ( ; *text; text++, px += 8 * s ) {
		const int ch = *text & 255;

		if ( ch != ' ' ) {
			const float fcol = ( ch & 15 ) * 0.0625f, frow = ( ch >> 4 ) * 0.0625f;

			re.DrawStretchPic( px, y * NxMenu_Scale(), 8 * s, 16 * s, fcol, frow,
				fcol + 0.0625f, frow + 0.0625f, cls.charSetShader );
		}
	}
	re.SetColor( NULL );
}

// what a row is set to, in words
static void NxMenu_ValueText( const row_t *row, char *value, int size ) {
	const char	*name;
	int			n;

	switch ( row->type ) {
		case ROW_TOGGLE:
			Q_strncpyz( value, Cvar_VariableValue( row->cvar ) ? "on" : "off", size );
			break;
		case ROW_CHOICE:
			name = row->extra;
			for ( n = Com_Clamp( row->min, row->max, NxMenu_Get( row ) ); n > 0; n-- ) {
				name += strlen( name ) + 1;
			}
			Q_strncpyz( value, name, size );
			break;
		case ROW_PRESET:
			Q_strncpyz( value, presetNames[NxMenu_Preset()], size );
			break;
		case ROW_SLIDER:
			Com_sprintf( value, size, "%i", NxMenu_Get( row ) );
			break;
		default:
			break;
	}
}

static void NxMenu_DrawScreen( void ) {
	static const vec4_t back = { 0.02f, 0.03f, 0.06f, 0.94f };
	static const vec4_t highlight = { 0.1f, 0.2f, 0.55f, 1.0f };
	static const vec4_t dim = { 0.55f, 0.6f, 0.65f, 1.0f };
	static const vec4_t white = { 1.0f, 1.0f, 1.0f, 1.0f };
	static const vec4_t yellow = { 1.0f, 0.85f, 0.2f, 1.0f };
	static const vec4_t red = { 1.0f, 0.2f, 0.2f, 1.0f };
	const float	s = NxMenu_Scale();
	const int	rowH = NxMenu_RowHeight();
	const row_t	*row;
	int			i;

	// over the whole screen, so the menu underneath doesn't show at the sides
	re.SetColor( back );
	re.DrawStretchPic( 0, 0, cls.glconfig.vidWidth, cls.glconfig.vidHeight, 0, 0, 0, 0, cls.whiteShader );
	re.SetColor( NULL );

	NxMenu_Text( 320 - 15 * 6, 12, 1.5f, "SWITCH SETTINGS", white );

	for ( i = 0; i < NUM_PAGES; i++ ) {
		const float x = 320 - TAB_W * NUM_PAGES / 2 + i * TAB_W;

		if ( i == nxm.page ) {
			NxMenu_Fill( x + 2, TAB_Y - 3, TAB_W - 4, 22, highlight );
		}
		NxMenu_Text( x + TAB_W / 2 - strlen( pages[i].name ) * 4, TAB_Y, 1, pages[i].name, i == nxm.page ? white : dim );
	}

	for ( i = 0; ( row = NxMenu_Row( i ) ) != NULL; i++ ) {
		const float		y = ROW_Y + i * rowH;
		const qboolean	selected = i == nxm.row;
		const float		*color = selected ? white : dim;
		char			value[64] = "";

		if ( selected ) {
			NxMenu_Fill( LABEL_X - 12, y, 640 - 2 * ( LABEL_X - 12 ), rowH - 2, highlight );
		}
		NxMenu_Text( LABEL_X, y + 3, 1, row->label, color );

		NxMenu_ValueText( row, value, sizeof( value ) );
		switch ( row->type ) {
			case ROW_SLIDER: {
				const int	v = NxMenu_Get( row );
				const float	f = Com_Clamp( 0, 1, ( v - row->min ) / (float)( row->max - row->min ) );

				NxMenu_Fill( BAR_X, y + 10, BAR_W, 3, dim );
				NxMenu_Fill( BAR_X + f * ( BAR_W - 6 ), y + 3, 6, 17, selected ? yellow : white );
				break;
			}
			case ROW_BIND: {
				int		found[2];
				int		num = NxMenu_Keys( row->cvar, found, 2 );

				if ( selected && nxm.waiting ) {
					Q_strncpyz( value, "press a button (+ cancels)", sizeof( value ) );
				} else if ( !num ) {
					Q_strncpyz( value, "???", sizeof( value ) );
				} else {
					Q_strncpyz( value, Key_KeynumToString( found[0] ), sizeof( value ) );
					if ( num > 1 ) {
						Q_strcat( value, sizeof( value ), va( " or %s", Key_KeynumToString( found[1] ) ) );
					}
				}
				break;
			}
			default:
				break;
		}

		if ( row->type == ROW_SLIDER ) {
			NxMenu_Text( VALUE_X, y + 3, 1, value, color );
		} else if ( row->type == ROW_BIND ) {
			NxMenu_Text( BAR_X - 60, y + 3, 1, value, selected ? yellow : color );
		} else {
			NxMenu_Text( BAR_X, y + 3, 1, value, selected ? yellow : color );
		}
	}

	NxMenu_Text( 36, CLOSE_Y - 8, 1, "D-pad: choose and change   L/R: page", dim );
	NxMenu_Text( 36, CLOSE_Y + 10, 1, "A: select   B: close   X: default/unbind", dim );
	NxMenu_Text( CLOSE_X, CLOSE_Y, 1, "[close]", white );

	// the cursor
	NxMenu_Fill( nxm.cx - 6, nxm.cy - 1, 12, 2, red );
	NxMenu_Fill( nxm.cx - 1.0f / s, nxm.cy - 6, 2, 12, red );
}

// the right stick can be bound to looking, which gives no key events
void CL_NxMenu_Stick( int y ) {
	nxm.stickY = y;
}

// after the menus have drawn
void CL_NxMenu_Draw( void ) {
	static const vec4_t shade = { 0.0f, 0.0f, 0.0f, 0.6f };
	static const vec4_t text = { 1.0f, 1.0f, 1.0f, 0.9f };
	static const vec4_t lit = { 0.0f, 0.15f, 0.7f, 0.9f };

	if ( nxm.modMenus && !NxMenu_Hops() ) {
		CL_Q3Menu_TextFrame( !nxm.open && ( Key_GetCatcher() & KEYCATCH_UI ) );
	} else if ( nxm.modMenus ) {
		CL_TextBox_Frame( !nxm.open && ( Key_GetCatcher() & KEYCATCH_UI ) );
		if ( !nxm.open ) {
			NxMenu_NoteOption();
		}
	}

	if ( !( Key_GetCatcher() & KEYCATCH_UI ) ) {
		NxMenu_Close();
		return;
	}

	if ( nxm.open ) {
		NxMenu_DrawScreen();
		return;
	}

	if ( !nxm.modMenus ) {
		return;
	}
	nxm.noHint = NxMenu_Hops() && NxMenu_IsGearOrTeam();
	if ( !nxm.noHint ) {
		const float	side = NxMenu_HintSide();

		// lit up while the cursor is on it
		if ( side ) {
			NxMenu_Fill( side - 4, HINT_SIDE_Y - 2, HINT_SIDE_W + 8, 36, NxMenu_OnHint() ? lit : shade );
			NxMenu_Text( side, HINT_SIDE_Y, 1, "-: Switch", text );
			NxMenu_Text( side, HINT_SIDE_Y + 16, 1, "settings", text );
		} else {
			NxMenu_Fill( HINT_X - 4, HINT_Y - 2, HINT_W + 8, 20, NxMenu_OnHint() ? lit : shade );
			NxMenu_Text( HINT_X, HINT_Y, 1, "-: Switch settings", text );
		}
	}

	// the right stick scrolls lists
	if ( NxMenu_Hops() && uivm ) {
		const int key = nxm.stickY < -16000 ? K_UPARROW : nxm.stickY > 16000 ? K_DOWNARROW : 0;

		if ( !key ) {
			nxm.scrollTime = 0;
		} else if ( cls.realtime >= nxm.scrollTime ) {
			nxm.scrollTime = cls.realtime + ( nxm.scrollTime ? 100 : 350 );
			VM_Call( uivm, UI_KEY_EVENT, key, qtrue );
			VM_Call( uivm, UI_KEY_EVENT, key, qfalse );
		}
	}
}

/*
=================
The same settings, for a split-screen player's pause menu (cl_nxpause.c). The
last two pages, Sound and Misc, are for player 1 only.
=================
*/
int CL_NxMenu_NumPages( void ) {
	return NUM_PAGES - 2;
}

const char *CL_NxMenu_PageName( int page ) {
	return pages[page].name;
}

static const row_t *NxMenu_PageRow( int page, int n ) {
	const int	was = nxm.page;
	const row_t	*row;

	nxm.page = page;
	row = NxMenu_Row( n );
	nxm.page = was;
	return row;
}

int CL_NxMenu_NumRows( int page ) {
	int		n = 0;

	while ( NxMenu_PageRow( page, n ) ) {
		n++;
	}
	return n;
}

qboolean CL_NxMenu_IsSlider( int page, int n ) {
	const row_t	*row = NxMenu_PageRow( page, n );

	return row && row->type == ROW_SLIDER;
}

void CL_NxMenu_Change( int page, int n, int dir ) {
	const row_t	*row = NxMenu_PageRow( page, n );

	if ( row ) {
		NxMenu_Change( row, dir );
	}
}

void CL_NxMenu_Activate( int page, int n ) {
	const row_t	*row = NxMenu_PageRow( page, n );

	if ( row ) {
		NxMenu_Activate( row );
	}
}

void CL_NxMenu_Reset( int page, int n ) {
	const row_t	*row = NxMenu_PageRow( page, n );

	if ( row ) {
		NxMenu_Reset( row );
	}
}

static int NxMenu_FractionValue( const row_t *row, float f ) {
	return row->min + (int)floor( f * ( row->max - row->min ) / row->step + 0.5f ) * row->step;
}

void CL_NxMenu_SetFraction( int page, int n, float f ) {
	const row_t	*row = NxMenu_PageRow( page, n );

	if ( row && row->type == ROW_SLIDER ) {
		NxMenu_SetSlider( row, NxMenu_FractionValue( row, f ) );
	}
}

// fraction is how far along a slider is, or -1
void CL_NxMenu_RowInfo( int page, int n, const char **label, const char **value, float *fraction ) {
	static char	text[64];
	const row_t	*row = NxMenu_PageRow( page, n );

	*label = row ? row->label : "";
	*value = text;
	*fraction = -1;
	text[0] = '\0';
	if ( !row ) {
		return;
	}
	NxMenu_ValueText( row, text, sizeof( text ) );
	if ( row->type == ROW_SLIDER ) {
		*fraction = Com_Clamp( 0, 1, ( NxMenu_Get( row ) - row->min ) / (float)( row->max - row->min ) );
	}
}

// the nx_settings command
void CL_NxMenu_f( void ) {
	if ( !uivm ) {
		return;
	}
	if ( !( Key_GetCatcher() & KEYCATCH_UI ) && clc.state == CA_ACTIVE ) {
		VM_Call( uivm, UI_SET_ACTIVE_MENU, UIMENU_INGAME );
	}
	Con_Close();
	NxMenu_Open();
}

#endif
