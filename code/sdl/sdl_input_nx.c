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

#ifdef USE_LOCAL_HEADERS
#	include "SDL.h"
#else
#	include <SDL.h>
#endif

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <switch.h>

#include "../client/client.h"
#include "../sys/sys_local.h"

static cvar_t *in_keyboardDebug     = NULL;
static char keyboardShiftMap[K_LAST_KEY];

static SDL_GameController *gamepad = NULL;
static SDL_Joystick *stick = NULL;

static qboolean mouseAvailable = qfalse;
static qboolean mouseActive = qfalse;

static cvar_t *in_mouse             = NULL;
static cvar_t *in_nograb;

static cvar_t *in_gyromouse          = NULL;
static cvar_t *in_gyromouse_pitch    = NULL; // Negative values invert
static cvar_t *in_gyromouse_yaw      = NULL; // Negative values invert
static cvar_t *in_gyromouse_pitch_ui = NULL; // Negative values invert (in-menu)
static cvar_t *in_gyromouse_yaw_ui   = NULL; // Negative values invert (in-menu)
static cvar_t *in_gyromouse_debug    = NULL;
static HidSixAxisSensorHandle sixAxisSensorHandles[4];
static PadState gyroPad;

#define GYRO_SAMPLES        16
#define GYRO_REFERENCE_FPS  60.0f

extern float cl_gyroX, cl_gyroY;
extern float cl_gyroTurnYaw, cl_gyroTurnPitch; // degrees, applied straight to the view

static cvar_t *in_gyromouse_mode      = NULL; // 0 = normal, 1 = pointer style: the further off centre, the faster it turns
static cvar_t *in_gyromouse_edge      = NULL; // pointer style: degrees from centre to the edge of the screen
static cvar_t *in_gyromouse_inner_yaw       = NULL; // percent of the way to the edge that does not turn
static cvar_t *in_gyromouse_inner_pitch     = NULL;
static cvar_t *in_gyromouse_zoomscale       = NULL; // turn speed while zoomed, as a fraction of normal
static cvar_t *in_gyromouse_turnspeed_yaw   = NULL; // pointer style: turn speed at the edge, degrees per second
static cvar_t *in_gyromouse_turnspeed_pitch = NULL;
static cvar_t *in_gyromouse_turnsens_yaw    = NULL; // pointer style: 2 = half the movement reaches the edge
static cvar_t *in_gyromouse_turnsens_pitch  = NULL;
static float gyroPtrX = 0.0f, gyroPtrY = 0.0f; // pointer offset in turns, +x right, +y down

static cvar_t *in_twist_left   = NULL; // 1 = twisting the left Joy-Con turns you
static cvar_t *in_twist_right  = NULL; // 1 = twisting the right Joy-Con turns you
static cvar_t *in_twist_angle  = NULL; // degrees of twist that count; negative flips the direction, 0 = off
static cvar_t *in_twist_debug  = NULL;
static cvar_t *in_twist_sens[2]   = { NULL, NULL }; // left, right Joy-Con: 2 = half the twist is needed
static cvar_t *in_twist_offset[2] = { NULL, NULL }; // degrees the twist centre is turned toward the wrist's resting position
                                                    // (counter-clockwise for the right, mirrored for the left)
static cvar_t *in_joycon_aim_angle = NULL; // tilts the Joy-Con laser from its long axis towards the buttons
static cvar_t *in_twist_speed  = NULL; // turn speed at the twist angle, degrees per second; grows the further you twist
static cvar_t *in_flick_speed_left  = NULL; // degrees per second a flick has to reach
static cvar_t *in_flick_speed_right = NULL;

static cvar_t *in_gyromouse_settle = NULL;  // ease the centre over while held still
static cvar_t *in_gyromouse_gapfill = NULL; // put back turning that samples missed
static cvar_t *in_gyromouse_info = NULL;    // on-screen readout for the two above
static cvar_t *in_gyromouse_deadzone = NULL; // resting drift to ignore, in turns per second
static u64 gyroLastSample = 0;
static qboolean gyroHaveLast = qfalse;
static int gyroHandle = -1;
static float gyroAim[3];          // which way the "laser" leaves the controller, in the sensor's own axes
static qboolean gyroHaveAim = qfalse;
static float gyroUiX = 0.0f, gyroUiY = 0.0f;

// true while keyboard/mouse was the last input used; read by the aim assist
qboolean in_kbmActive = qfalse;
static int padsWait = 0;	// until when to wait for buttons to be let go (IN_PadsWaiting)

static cvar_t *in_joystickThreshold = NULL;
static cvar_t *in_joystickNo        = NULL;
static cvar_t *in_joystickUseAnalog = NULL;
static cvar_t *in_joystickSnap      = NULL;
static cvar_t *in_rumble            = NULL;
static cvar_t *in_rumble_levels[RUMBLE_KINDS];	// in_rumble and its companions

// each controller has its own, as each local player has their own rumble
typedef struct {
	HidVibrationDeviceHandle handles[2];
	int count;
	u32 style;
	qboolean active;
	// one rumble of each kind can be going at once, and the strongest is felt
	struct { float low, high; int until; } kinds[RUMBLE_KINDS];
} rumblePad_t;

static rumblePad_t rumblePads[4];
static rumblePad_t *rumble = &rumblePads[0];	// the one being worked on
static u32 rumbleRc = 0;
static void IN_RumbleFrame( void );

// SL/SR aren't exposed by the SDL gamepad layer, so read them from libnx directly
static PadState sidePad;
static const struct { u64 mask; int key; } sideButtons[] = {
	{ HidNpadButton_LeftSL,  K_AUX1 + 12 },
	{ HidNpadButton_LeftSR,  K_AUX1 + 13 },
	{ HidNpadButton_RightSL, K_AUX1 + 14 },
	{ HidNpadButton_RightSR, K_AUX1 + 15 },
};

static int vidRestartTime = 0;

static int in_eventTime = 0;

static SDL_Window *SDL_window = NULL;

#define CTRL(a) ((a)-'a'+1)

static void IN_CopyToClipboard_f( void );

/*
===============
IN_PrintKey
===============
*/
static void IN_PrintKey( const SDL_Keysym *keysym, keyNum_t key, qboolean down )
{
	if( down )
		Com_Printf( "+ " );
	else
		Com_Printf( "  " );

	Com_Printf( "Scancode: 0x%02x(%s) Sym: 0x%02x(%s)",
			keysym->scancode, SDL_GetScancodeName( keysym->scancode ),
			keysym->sym, SDL_GetKeyName( keysym->sym ) );

	if( keysym->mod & KMOD_LSHIFT )   Com_Printf( " KMOD_LSHIFT" );
	if( keysym->mod & KMOD_RSHIFT )   Com_Printf( " KMOD_RSHIFT" );
	if( keysym->mod & KMOD_LCTRL )    Com_Printf( " KMOD_LCTRL" );
	if( keysym->mod & KMOD_RCTRL )    Com_Printf( " KMOD_RCTRL" );
	if( keysym->mod & KMOD_LALT )     Com_Printf( " KMOD_LALT" );
	if( keysym->mod & KMOD_RALT )     Com_Printf( " KMOD_RALT" );
	if( keysym->mod & KMOD_LGUI )     Com_Printf( " KMOD_LGUI" );
	if( keysym->mod & KMOD_RGUI )     Com_Printf( " KMOD_RGUI" );
	if( keysym->mod & KMOD_NUM )      Com_Printf( " KMOD_NUM" );
	if( keysym->mod & KMOD_CAPS )     Com_Printf( " KMOD_CAPS" );
	if( keysym->mod & KMOD_MODE )     Com_Printf( " KMOD_MODE" );
	if( keysym->mod & KMOD_RESERVED ) Com_Printf( " KMOD_RESERVED" );

	Com_Printf( " Q:0x%02x(%s)\n", key, Key_KeynumToString( key ) );
}

#define MAX_CONSOLE_KEYS 16

/*
===============
IN_IsConsoleKey

TODO: If the SDL_Scancode situation improves, use it instead of
      both of these methods
===============
*/
static qboolean IN_IsConsoleKey( keyNum_t key, int character )
{
	typedef struct consoleKey_s
	{
		enum
		{
			QUAKE_KEY,
			CHARACTER
		} type;

		union
		{
			keyNum_t key;
			int character;
		} u;
	} consoleKey_t;

	static consoleKey_t consoleKeys[ MAX_CONSOLE_KEYS ];
	static int numConsoleKeys = 0;
	int i;

	// Only parse the variable when it changes
	if( cl_consoleKeys->modified )
	{
		char *text_p, *token;

		cl_consoleKeys->modified = qfalse;
		text_p = cl_consoleKeys->string;
		numConsoleKeys = 0;

		while( numConsoleKeys < MAX_CONSOLE_KEYS )
		{
			consoleKey_t *c = &consoleKeys[ numConsoleKeys ];
			int charCode = 0;

			token = COM_Parse( &text_p );
			if( !token[ 0 ] )
				break;

			charCode = Com_HexStrToInt( token );

			if( charCode > 0 )
			{
				c->type = CHARACTER;
				c->u.character = charCode;
			}
			else
			{
				c->type = QUAKE_KEY;
				c->u.key = Key_StringToKeynum( token );

				// 0 isn't a key
				if( c->u.key <= 0 )
					continue;
			}

			numConsoleKeys++;
		}
	}

	// If the character is the same as the key, prefer the character
	if( key == character )
		key = 0;

	for( i = 0; i < numConsoleKeys; i++ )
	{
		consoleKey_t *c = &consoleKeys[ i ];

		switch( c->type )
		{
			case QUAKE_KEY:
				if( key && c->u.key == key )
					return qtrue;
				break;

			case CHARACTER:
				if( c->u.character == character )
					return qtrue;
				break;
		}
	}

	return qfalse;
}

/*
===============
IN_TranslateSDLToQ3Key
===============
*/
static keyNum_t IN_TranslateSDLToQ3Key( SDL_Keysym *keysym, qboolean down )
{
	keyNum_t key = 0;

	if( keysym->scancode >= SDL_SCANCODE_1 && keysym->scancode <= SDL_SCANCODE_0 )
	{
		// Always map the number keys as such even if they actually map
		// to other characters (eg, "1" is "&" on an AZERTY keyboard).
		// This is required for SDL before 2.0.6, except on Windows
		// which already had this behavior.
		if( keysym->scancode == SDL_SCANCODE_0 )
			key = '0';
		else
			key = '1' + keysym->scancode - SDL_SCANCODE_1;
	}
	else if( keysym->sym >= SDLK_SPACE && keysym->sym < SDLK_DELETE )
	{
		// These happen to match the ASCII chars
		key = (int)keysym->sym;
	}
	else
	{
		switch( keysym->sym )
		{
			case SDLK_PAGEUP:       key = K_PGUP;          break;
			case SDLK_KP_9:         key = K_KP_PGUP;       break;
			case SDLK_PAGEDOWN:     key = K_PGDN;          break;
			case SDLK_KP_3:         key = K_KP_PGDN;       break;
			case SDLK_KP_7:         key = K_KP_HOME;       break;
			case SDLK_HOME:         key = K_HOME;          break;
			case SDLK_KP_1:         key = K_KP_END;        break;
			case SDLK_END:          key = K_END;           break;
			case SDLK_KP_4:         key = K_KP_LEFTARROW;  break;
			case SDLK_LEFT:         key = K_LEFTARROW;     break;
			case SDLK_KP_6:         key = K_KP_RIGHTARROW; break;
			case SDLK_RIGHT:        key = K_RIGHTARROW;    break;
			case SDLK_KP_2:         key = K_KP_DOWNARROW;  break;
			case SDLK_DOWN:         key = K_DOWNARROW;     break;
			case SDLK_KP_8:         key = K_KP_UPARROW;    break;
			case SDLK_UP:           key = K_UPARROW;       break;
			case SDLK_ESCAPE:       key = K_ESCAPE;        break;
			case SDLK_KP_ENTER:     key = K_KP_ENTER;      break;
			case SDLK_RETURN:       key = K_ENTER;         break;
			case SDLK_TAB:          key = K_TAB;           break;
			case SDLK_F1:           key = K_F1;            break;
			case SDLK_F2:           key = K_F2;            break;
			case SDLK_F3:           key = K_F3;            break;
			case SDLK_F4:           key = K_F4;            break;
			case SDLK_F5:           key = K_F5;            break;
			case SDLK_F6:           key = K_F6;            break;
			case SDLK_F7:           key = K_F7;            break;
			case SDLK_F8:           key = K_F8;            break;
			case SDLK_F9:           key = K_F9;            break;
			case SDLK_F10:          key = K_F10;           break;
			case SDLK_F11:          key = K_F11;           break;
			case SDLK_F12:          key = K_F12;           break;
			case SDLK_F13:          key = K_F13;           break;
			case SDLK_F14:          key = K_F14;           break;
			case SDLK_F15:          key = K_F15;           break;

			case SDLK_BACKSPACE:    key = K_BACKSPACE;     break;
			case SDLK_KP_PERIOD:    key = K_KP_DEL;        break;
			case SDLK_DELETE:       key = K_DEL;           break;
			case SDLK_PAUSE:        key = K_PAUSE;         break;

			case SDLK_LSHIFT:
			case SDLK_RSHIFT:       key = K_SHIFT;         break;

			case SDLK_LCTRL:
			case SDLK_RCTRL:        key = K_CTRL;          break;

#ifdef __APPLE__
			case SDLK_RGUI:
			case SDLK_LGUI:         key = K_COMMAND;       break;
#else
			case SDLK_RGUI:
			case SDLK_LGUI:         key = K_SUPER;         break;
#endif

			case SDLK_RALT:
			case SDLK_LALT:         key = K_ALT;           break;

			case SDLK_KP_5:         key = K_KP_5;          break;
			case SDLK_INSERT:       key = K_INS;           break;
			case SDLK_KP_0:         key = K_KP_INS;        break;
			case SDLK_KP_MULTIPLY:  key = K_KP_STAR;       break;
			case SDLK_KP_PLUS:      key = K_KP_PLUS;       break;
			case SDLK_KP_MINUS:     key = K_KP_MINUS;      break;
			case SDLK_KP_DIVIDE:    key = K_KP_SLASH;      break;

			case SDLK_MODE:         key = K_MODE;          break;
			case SDLK_HELP:         key = K_HELP;          break;
			case SDLK_PRINTSCREEN:  key = K_PRINT;         break;
			case SDLK_SYSREQ:       key = K_SYSREQ;        break;
			case SDLK_MENU:         key = K_MENU;          break;
			case SDLK_APPLICATION:	key = K_MENU;          break;
			case SDLK_POWER:        key = K_POWER;         break;
			case SDLK_UNDO:         key = K_UNDO;          break;
			case SDLK_SCROLLLOCK:   key = K_SCROLLOCK;     break;
			case SDLK_NUMLOCKCLEAR: key = K_KP_NUMLOCK;    break;
			case SDLK_CAPSLOCK:     key = K_CAPSLOCK;      break;

			default:
				if( !( keysym->sym & SDLK_SCANCODE_MASK ) && keysym->scancode <= 95 )
				{
					// Map Unicode characters to 95 world keys using the key's scan code.
					// FIXME: There aren't enough world keys to cover all the scancodes.
					// Maybe create a map of scancode to quake key at start up and on
					// key map change; allocate world key numbers as needed similar
					// to SDL 1.2.
					key = K_WORLD_0 + (int)keysym->scancode;
				}
				break;
		}
	}

	if( in_keyboardDebug->integer )
		IN_PrintKey( keysym, key, down );

	if( IN_IsConsoleKey( key, 0 ) )
	{
		// Console keys can't be bound or generate characters
		key = K_CONSOLE;
	}

	return key;
}

/*
===============
IN_GobbleMotionEvents
===============
*/
static void IN_GobbleMotionEvents( void )
{
	SDL_Event dummy[ 1 ];
	int val = 0;

	// Gobble any mouse motion events
	SDL_PumpEvents( );
	while( ( val = SDL_PeepEvents( dummy, 1, SDL_GETEVENT,
		SDL_MOUSEMOTION, SDL_MOUSEMOTION ) ) > 0 ) { }

	if ( val < 0 )
		Com_Printf( "IN_GobbleMotionEvents failed: %s\n", SDL_GetError( ) );
}

/*
===============
IN_ActivateMouse
===============
*/
static void IN_ActivateMouse( qboolean isFullscreen )
{
	if (!mouseAvailable || !SDL_WasInit( SDL_INIT_VIDEO ) )
		return;

	if( !mouseActive )
	{
		SDL_SetRelativeMouseMode( SDL_TRUE );
		SDL_SetWindowGrab( SDL_window, SDL_TRUE );

		IN_GobbleMotionEvents( );
	}

	// in_nograb makes no sense in fullscreen mode
	if( !isFullscreen )
	{
		if( in_nograb->modified || !mouseActive )
		{
			if( in_nograb->integer ) {
				SDL_SetRelativeMouseMode( SDL_FALSE );
				SDL_SetWindowGrab( SDL_window, SDL_FALSE );
			} else {
				SDL_SetRelativeMouseMode( SDL_TRUE );
				SDL_SetWindowGrab( SDL_window, SDL_TRUE );
			}

			in_nograb->modified = qfalse;
		}
	}

	mouseActive = qtrue;
}

/*
===============
IN_DeactivateMouse
===============
*/
static void IN_DeactivateMouse( qboolean isFullscreen )
{
	if( !SDL_WasInit( SDL_INIT_VIDEO ) )
		return;

	// Always show the cursor when the mouse is disabled,
	// but not when fullscreen
	if( !isFullscreen )
		SDL_ShowCursor( SDL_TRUE );

	if( !mouseAvailable )
		return;

	if( mouseActive )
	{
		IN_GobbleMotionEvents( );

		SDL_SetWindowGrab( SDL_window, SDL_FALSE );
		SDL_SetRelativeMouseMode( SDL_FALSE );

		// Don't warp the mouse unless the cursor is within the window
		if( SDL_GetWindowFlags( SDL_window ) & SDL_WINDOW_MOUSE_FOCUS )
			SDL_WarpMouseInWindow( SDL_window, cls.glconfig.vidWidth / 2, cls.glconfig.vidHeight / 2 );

		mouseActive = qfalse;
	}
}

// We translate axes movement into keypresses
static int joy_keys[16] = {
	K_LEFTARROW, K_RIGHTARROW,
	K_UPARROW, K_DOWNARROW,
	K_JOY17, K_JOY18,
	K_JOY19, K_JOY20,
	K_JOY21, K_JOY22,
	K_JOY23, K_JOY24,
	K_JOY25, K_JOY26,
	K_JOY27, K_JOY28
};

// translate hat events into keypresses
// the 4 highest buttons are used for the first hat ...
static int hat_keys[16] = {
	K_JOY29, K_JOY30,
	K_JOY31, K_JOY32,
	K_JOY25, K_JOY26,
	K_JOY27, K_JOY28,
	K_JOY21, K_JOY22,
	K_JOY23, K_JOY24,
	K_JOY17, K_JOY18,
	K_JOY19, K_JOY20
};

struct
{
	qboolean buttons[SDL_CONTROLLER_BUTTON_MAX + 1]; // +1 because old max was 16, current SDL_CONTROLLER_BUTTON_MAX is 15
	unsigned int oldaxes;
	int oldaaxes[MAX_JOYSTICK_AXIS];
	unsigned int oldhats;
} stick_state;

/*
==============
IN_InitKeyMaps
==============
*/
static void IN_InitKeys( void )
{
	// Not calling SDL_StartTextInput() here: on Switch SDL answers it by launching a
	// hidden inline swkbd applet that stays alive until SDL_Quit, next to the swkbd
	// that IN_SwitchKeyboard opens on demand. The L-button keyboard is the only one used.
	int i;
	for (i = 0; i < K_LAST_KEY; i++)
		keyboardShiftMap[i] = i;

	for (i='a' ; i<='z' ; i++)
		keyboardShiftMap[i] = i - 'a' + 'A';

	keyboardShiftMap['1'] = '!';
	keyboardShiftMap['2'] = '@';
	keyboardShiftMap['3'] = '#';
	keyboardShiftMap['4'] = '$';
	keyboardShiftMap['5'] = '%';
	keyboardShiftMap['6'] = '^';
	keyboardShiftMap['7'] = '&';
	keyboardShiftMap['8'] = '*';
	keyboardShiftMap['9'] = '(';
	keyboardShiftMap['0'] = ')';
	keyboardShiftMap['-'] = '_';
	keyboardShiftMap['='] = '+';
	keyboardShiftMap[','] = '<';
	keyboardShiftMap['.'] = '>';
	keyboardShiftMap['/'] = '?';
	keyboardShiftMap[';'] = ':';
	keyboardShiftMap['\''] = '"';
	keyboardShiftMap['['] = '{';
	keyboardShiftMap[']'] = '}';
	keyboardShiftMap['`'] = '~';
	keyboardShiftMap['\\'] = '|';
}

/*
===============
IN_InitJoystick
===============
*/
static void IN_InitJoystick( void )
{
	int i = 0;
	int total = 0;
	char buf[16384] = "";

	if (gamepad)
		SDL_GameControllerClose(gamepad);

	if (stick != NULL)
		SDL_JoystickClose(stick);

	stick = NULL;
	gamepad = NULL;
	memset(&stick_state, '\0', sizeof (stick_state));

	// SDL 2.0.4 requires SDL_INIT_JOYSTICK to be initialized separately from
	// SDL_INIT_GAMECONTROLLER for SDL_JoystickOpen() to work correctly,
	// despite https://wiki.libsdl.org/SDL_Init (retrieved 2016-08-16)
	// indicating SDL_INIT_JOYSTICK should be initialized automatically.
	if (!SDL_WasInit(SDL_INIT_JOYSTICK))
	{
		Com_DPrintf("Calling SDL_Init(SDL_INIT_JOYSTICK)...\n");
		if (SDL_Init(SDL_INIT_JOYSTICK) != 0)
		{
			Com_DPrintf("SDL_Init(SDL_INIT_JOYSTICK) failed: %s\n", SDL_GetError());
			return;
		}
		Com_DPrintf("SDL_Init(SDL_INIT_JOYSTICK) passed.\n");
	}

	if (!SDL_WasInit(SDL_INIT_GAMECONTROLLER))
	{
		Com_DPrintf("Calling SDL_Init(SDL_INIT_GAMECONTROLLER)...\n");
		if (SDL_Init(SDL_INIT_GAMECONTROLLER) != 0)
		{
			Com_DPrintf("SDL_Init(SDL_INIT_GAMECONTROLLER) failed: %s\n", SDL_GetError());
			return;
		}
		Com_DPrintf("SDL_Init(SDL_INIT_GAMECONTROLLER) passed.\n");
	}

	total = SDL_NumJoysticks();
	Com_DPrintf("%d possible joysticks\n", total);

	// Print list and build cvar to allow ui to select joystick.
	for (i = 0; i < total; i++)
	{
		Q_strcat(buf, sizeof(buf), SDL_JoystickNameForIndex(i));
		Q_strcat(buf, sizeof(buf), "\n");
	}

	Cvar_Get( "in_availableJoysticks", buf, CVAR_ROM );

	in_joystickNo = Cvar_Get( "in_joystickNo", "0", CVAR_ARCHIVE );
	if( in_joystickNo->integer < 0 || in_joystickNo->integer >= total )
		Cvar_Set( "in_joystickNo", "0" );

	in_joystickUseAnalog = Cvar_Get( "in_joystickUseAnalog", "1", CVAR_ARCHIVE );

	stick = SDL_JoystickOpen( in_joystickNo->integer );

	if (stick == NULL) {
		Com_DPrintf( "No joystick opened: %s\n", SDL_GetError() );
		return;
	}

	if (SDL_IsGameController(in_joystickNo->integer))
		gamepad = SDL_GameControllerOpen(in_joystickNo->integer);

	Com_DPrintf( "Joystick %d opened\n", in_joystickNo->integer );
	Com_DPrintf( "Name:       %s\n", SDL_JoystickNameForIndex(in_joystickNo->integer) );
	Com_DPrintf( "Axes:       %d\n", SDL_JoystickNumAxes(stick) );
	Com_DPrintf( "Hats:       %d\n", SDL_JoystickNumHats(stick) );
	Com_DPrintf( "Buttons:    %d\n", SDL_JoystickNumButtons(stick) );
	Com_DPrintf( "Balls:      %d\n", SDL_JoystickNumBalls(stick) );
	Com_DPrintf( "Use Analog: %s\n", in_joystickUseAnalog->integer ? "Yes" : "No" );
	Com_DPrintf( "Is gamepad: %s\n", gamepad ? "Yes" : "No" );

	SDL_JoystickEventState(SDL_QUERY);
	SDL_GameControllerEventState(SDL_QUERY);
}

/*
===============
IN_ShutdownJoystick
===============
*/
static void IN_ShutdownJoystick( void )
{
	if ( !SDL_WasInit( SDL_INIT_GAMECONTROLLER ) )
		return;

	if ( !SDL_WasInit( SDL_INIT_JOYSTICK ) )
		return;

	if (gamepad)
	{
		SDL_GameControllerClose(gamepad);
		gamepad = NULL;
	}

	if (stick)
	{
		SDL_JoystickClose(stick);
		stick = NULL;
	}

	SDL_QuitSubSystem(SDL_INIT_GAMECONTROLLER);
	SDL_QuitSubSystem(SDL_INIT_JOYSTICK);
}


static qboolean BindToAxisAndSign(const char *bind, int *outAxis, int *outSign)
{
	if (!bind || *bind != '+')
		return qfalse;

	*outSign = 0;

	if (Q_stricmp(bind, "+forward") == 0)
	{
		*outAxis = j_forward_axis->integer;
		*outSign = j_forward->value > 0.0f ? 1 : -1;
	}
	else if (Q_stricmp(bind, "+back") == 0)
	{
		*outAxis = j_forward_axis->integer;
		*outSign = j_forward->value > 0.0f ? -1 : 1;
	}
	else if (Q_stricmp(bind, "+moveleft") == 0)
	{
		*outAxis = j_side_axis->integer;
		*outSign = j_side->value > 0.0f ? -1 : 1;
	}
	else if (Q_stricmp(bind, "+moveright") == 0)
	{
		*outAxis = j_side_axis->integer;
		*outSign = j_side->value > 0.0f ? 1 : -1;
	}
	else if (Q_stricmp(bind, "+lookup") == 0)
	{
		*outAxis = j_pitch_axis->integer;
		*outSign = j_pitch->value > 0.0f ? -1 : 1;
	}
	else if (Q_stricmp(bind, "+lookdown") == 0)
	{
		*outAxis = j_pitch_axis->integer;
		*outSign = j_pitch->value > 0.0f ? 1 : -1;
	}
	else if (Q_stricmp(bind, "+left") == 0)
	{
		*outAxis = j_yaw_axis->integer;
		*outSign = j_yaw->value > 0.0f ? 1 : -1;
	}
	else if (Q_stricmp(bind, "+right") == 0)
	{
		*outAxis = j_yaw_axis->integer;
		*outSign = j_yaw->value > 0.0f ? -1 : 1;
	}
	else if (Q_stricmp(bind, "+moveup") == 0)
	{
		*outAxis = j_up_axis->integer;
		*outSign = j_up->value > 0.0f ? 1 : -1;
	}
	else if (Q_stricmp(bind, "+movedown") == 0)
	{
		*outAxis = j_up_axis->integer;
		*outSign = j_up->value > 0.0f ? -1 : 1;
	}

	return *outSign != 0;
}

static qboolean KeyToAxisAndSign(int keynum, int *outAxis, int *outSign)
{
	return keynum && BindToAxisAndSign(Key_GetBinding(keynum), outAxis, outSign);
}

// whether a stick direction bound to this moves or looks as far as it is pushed
qboolean IN_BindAxis( const char *bind, int *outAxis, int *outSign )
{
	return in_joystickUseAnalog->integer && BindToAxisAndSign( bind, outAxis, outSign );
}

static void IN_ProcessLeftStick( int rawX, int rawY, int *outX, int *outY )
{
	const float dead = Com_Clamp( 0.0f, 0.9f, in_joystickThreshold->value );
	const float snap = Com_Clamp( 0.0f, 22.5f, in_joystickSnap->value ) * ( M_PI / 180.0f );
	float v[2] = { rawX / 32767.0f, rawY / 32767.0f };
	float len = sqrtf( v[0] * v[0] + v[1] * v[1] );
	float out[2], scaled, cMaj, cMnr, phi;
	int maj, mnr;

	*outX = *outY = 0;

	if ( len <= dead )
		return;

	scaled = ( ( len > 1.0f ? 1.0f : len ) - dead ) / ( 1.0f - dead );
	v[0] /= len;
	v[1] /= len;

	maj = ( fabsf( v[0] ) >= fabsf( v[1] ) ) ? 0 : 1;
	mnr = 1 - maj;
	cMaj = fabsf( v[maj] );
	cMnr = fabsf( v[mnr] );
	phi = atan2f( cMnr, cMaj );

	if ( snap > 0.0f && phi < 2.0f * snap )
	{
		// fully snapped inside 'snap', blending back to the real angle by 2 * 'snap'
		float t = ( phi <= snap ) ? 0.0f : ( phi - snap ) / snap;
		float nMaj = 1.0f - t + t * cMaj;
		float nMnr = t * cMnr;
		float nLen = sqrtf( nMaj * nMaj + nMnr * nMnr );

		cMaj = nMaj / nLen;
		cMnr = nMnr / nLen;
	}

	out[maj] = ( v[maj] < 0.0f ? -cMaj : cMaj ) * scaled;
	out[mnr] = ( v[mnr] < 0.0f ? -cMnr : cMnr ) * scaled;

	*outX = (int)( 32767.0f * out[0] );
	*outY = (int)( 32767.0f * out[1] );
}

/*
===============
IN_CentreMenuCursor
===============
*/
static void IN_CentreMenuCursor( void )
{
	const float vw = (float)cls.glconfig.vidWidth;
	const float vh = (float)cls.glconfig.vidHeight;
	float bias = 0.0f;

	if ( CL_NxMenu_PlaceCursor( 320, 240 ) ) {
		return;
	}

	// on a wide screen the menu's cursor can also reach into the side bars
	if ( vh > 0.0f && vw * 480.0f > vh * 640.0f && !CL_NxMenu_Stretched( ) ) {
		bias = 0.5f * ( vw - vh * ( 640.0f / 480.0f ) ) / ( vh / 480.0f );
	}

	// to the top left corner and from there to the middle
	CL_MouseEvent( -4096, -4096, in_eventTime );
	CL_MouseEvent( (int)( 320.0f + bias + 0.5f ), 240, in_eventTime );
}

/*
===============
IN_RepeatWhileHeld

Sends a key (or a typed character) again while a button stays held: after
350 ms, then every 50 ms. It only starts if the press itself was seen here.
===============
*/
static void IN_RepeatWhileHeld( qboolean *armed, int *next, qboolean down, qboolean changed, int key, qboolean isChar )
{
	if ( changed ) {
		*armed = down;
		*next = Sys_Milliseconds( ) + 350;
	} else if ( *armed && down ) {
		const int now = Sys_Milliseconds( );

		if ( now >= *next ) {
			if ( isChar )
				Com_QueueEvent( in_eventTime, SE_CHAR, key, 0, 0, NULL );
			else
				Com_QueueEvent( in_eventTime, SE_KEY, key, qtrue, 0, NULL );
			*next = now + 50;
		}
	}
}

/*
===============
Split screen

Controllers 2 to 4, read directly: SDL only has the first one open. Until they
play for themselves they only work the Split-Screen menus (their own pages of
them), so that each person can set up their own settings.
===============
*/
#define SPLIT_PADS	4	// controller 1 (with handheld), 2, 3 and 4

static void IN_StopRumble( void );
static void IN_StopPadRumble( rumblePad_t *pad );

static PadState splitPads[SPLIT_PADS];
static qboolean splitPadsReady = qfalse;
static qboolean splitAllowed[SPLIT_PADS];	// can use the menu that is up
static qboolean splitOwn[SPLIT_PADS];		// has a highlight of its own on it
static qboolean splitPoints[SPLIT_PADS];	// moves a cursor on it
static u64 splitHeld[SPLIT_PADS];			// what each held last frame
static u64 splitIgnored[SPLIT_PADS];		// held since before it could use this menu

// the pointer sensors of controllers 2 to 4: a pair's right Joy-Con, a Pro Controller
static HidSixAxisSensorHandle splitSensors[SPLIT_PADS][3];

// what controllers 2 to 4 are holding
static struct {
	u64 buttons;
	int axes[SDL_CONTROLLER_AXIS_MAX];
} extraPads;

// which of the Switch's buttons is which of SDL's (A-B and X-Y are swapped)
static const u64 extraPadButtons[SDL_CONTROLLER_BUTTON_MAX] = {
	[SDL_CONTROLLER_BUTTON_A] = HidNpadButton_B,
	[SDL_CONTROLLER_BUTTON_B] = HidNpadButton_A,
	[SDL_CONTROLLER_BUTTON_X] = HidNpadButton_Y,
	[SDL_CONTROLLER_BUTTON_Y] = HidNpadButton_X,
	[SDL_CONTROLLER_BUTTON_BACK] = HidNpadButton_Minus,
	[SDL_CONTROLLER_BUTTON_START] = HidNpadButton_Plus,
	[SDL_CONTROLLER_BUTTON_LEFTSTICK] = HidNpadButton_StickL,
	[SDL_CONTROLLER_BUTTON_RIGHTSTICK] = HidNpadButton_StickR,
	[SDL_CONTROLLER_BUTTON_LEFTSHOULDER] = HidNpadButton_L,
	[SDL_CONTROLLER_BUTTON_RIGHTSHOULDER] = HidNpadButton_R,
	[SDL_CONTROLLER_BUTTON_DPAD_UP] = HidNpadButton_Up,
	[SDL_CONTROLLER_BUTTON_DPAD_DOWN] = HidNpadButton_Down,
	[SDL_CONTROLLER_BUTTON_DPAD_LEFT] = HidNpadButton_Left,
	[SDL_CONTROLLER_BUTTON_DPAD_RIGHT] = HidNpadButton_Right,
};

static void IN_InitSplitPads( void )
{
	// SDL allows for eight
	static const HidNpadIdType pads[] = {
		HidNpadIdType_No1, HidNpadIdType_No2, HidNpadIdType_No3, HidNpadIdType_No4, HidNpadIdType_Handheld
	};
	int i;

	hidSetSupportedNpadIdType( pads, ARRAY_LEN( pads ) );

	padInitialize( &splitPads[0], HidNpadIdType_No1, HidNpadIdType_Handheld );
	for ( i = 1; i < SPLIT_PADS; i++ ) {
		HidSixAxisSensorHandle pair[2];

		padInitialize( &splitPads[i], HidNpadIdType_No1 + i );

		hidGetSixAxisSensorHandles( pair, 2, HidNpadIdType_No1 + i, HidNpadStyleTag_NpadJoyDual );
		splitSensors[i][0] = pair[1];
		splitSensors[i][2] = pair[0];	// the left one, for aiming in a match
		hidGetSixAxisSensorHandles( &splitSensors[i][1], 1, HidNpadIdType_No1 + i, HidNpadStyleTag_NpadFullKey );
		hidStartSixAxisSensor( splitSensors[i][0] );
		hidStartSixAxisSensor( splitSensors[i][1] );
		hidStartSixAxisSensor( splitSensors[i][2] );
	}
	splitPadsReady = qtrue;
}

// whether a USB mouse or keyboard was used more recently than a controller
qboolean IN_MouseInUse( void )
{
	return in_kbmActive;
}

static const char *padNames[SPLIT_PADS];	// as they last were

// for the Split-Screen menu: what controller number pad is, or "" if none
const char *IN_SplitPadName( int pad )
{
	u32 style;

	if ( !splitPadsReady || pad < 0 || pad >= SPLIT_PADS ) {
		return "";
	}
	// what the controllers seem to be behind the HOME menu says nothing
	if ( CL_Away( ) ) {
		return padNames[pad] ? padNames[pad] : "";
	}
	padUpdate( &splitPads[pad] );
	if ( !padIsConnected( &splitPads[pad] ) ) {
		padNames[pad] = NULL;
		return "";
	}

	style = padGetStyleSet( &splitPads[pad] );
	if ( style & HidNpadStyleTag_NpadHandheld ) {
		return padNames[pad] = "Handheld";
	} else if ( style & HidNpadStyleTag_NpadJoyDual ) {
		return padNames[pad] = "Joy-Con Pair";
	} else if ( style & HidNpadStyleTag_NpadFullKey ) {
		return padNames[pad] = "Pro Controller";
	} else if ( style & HidNpadStyleTag_NpadJoyLeft ) {
		return padNames[pad] = "Left Joy-Con";
	} else if ( style & HidNpadStyleTag_NpadJoyRight ) {
		return padNames[pad] = "Right Joy-Con";
	}
	return padNames[pad] = "Controller";
}

// a press on a controller, for its player's cursor
static void IN_PadMenuPress( int pad, int player, u64 down )
{
	const int catcher = Key_GetCatcher( );
	const qboolean shared = CL_Cursor_Handles( ); // the players have cursors of their own

	// while the Controls menu waits for a new key, a press is only that key
	if ( !down || ( catcher & KEYCATCH_CONSOLE )
		|| CL_NxMenu_WaitingForKey() ) {
		return;
	}

	if ( down & ( HidNpadButton_Up | HidNpadButton_Down | HidNpadButton_Left | HidNpadButton_Right ) ) {
		CL_Cursor_Navigated( player );
	}
	if ( down & HidNpadButton_A ) {
		CL_Cursor_Press( player, qfalse );
	}
	if ( down & HidNpadButton_ZR ) {
		CL_Cursor_Press( player, qtrue );
	}

	if ( CL_NxMenu_IsOpen( ) ) {
		return;
	}

	// R turns the Joy-Con pointer on or off
	if ( down & HidNpadButton_R ) {
		if ( shared ) {
			CL_Split_TogglePointer( player );
			CL_Cursor_Show( player, CL_Split_Pointer( player ) );
		} else if ( pad == 0 ) {
			Cmd_ExecuteString( "togglepointer" );
		}
	}

	// X puts the pointer's cursor back in the middle. (It deletes while a text
	// box is highlighted, and some screens have their own use for it)
	if ( ( down & HidNpadButton_X ) && ( catcher & KEYCATCH_UI )
		&& !Cvar_VariableIntegerValue( "nx_textfield" ) && !Cvar_VariableIntegerValue( "nx_xmenu" )
		&& ( pad != 0 || !CL_NxMenu_BindOptionsAvailable() ) ) {
		if ( shared ) {
			if ( CL_Split_Pointer( player ) ) {
				CL_Cursor_Centre( player );
			}
		} else if ( pad == 0 && Cvar_VariableIntegerValue( "in_pointer" ) ) {
			IN_CentreMenuCursor( );
		}
	}
}

// a controller working its player's own highlight
static void IN_OwnHighlightKeys( int pad, int player, u64 held, u64 down )
{
	static const struct {
		u64 button;
		int key;
	} keys[] = {
		// (as for controller 1: A selects, B goes back and ZR clicks)
		{ HidNpadButton_Up, K_UPARROW }, { HidNpadButton_Down, K_DOWNARROW },
		{ HidNpadButton_Left, K_LEFTARROW }, { HidNpadButton_Right, K_RIGHTARROW },
		{ HidNpadButton_A, K_ENTER }, { HidNpadButton_ZR, K_MOUSE1 }, { HidNpadButton_B, K_MOUSE2 }
	};
	static u64 repeating[SPLIT_PADS];
	static int next[SPLIT_PADS];
	const int now = Sys_Milliseconds( );
	int i;

	repeating[pad] &= held;
	for ( i = 0; i < ARRAY_LEN( keys ); i++ ) {
		if ( down & keys[i].button ) {
			CL_Cursor_PlayerKey( player, keys[i].key );
			if ( i < 4 ) {
				repeating[pad] = keys[i].button;
				next[pad] = now + 350;
			}
		} else if ( ( repeating[pad] & keys[i].button ) && now - next[pad] >= 0 ) {
			CL_Cursor_PlayerKey( player, keys[i].key );
			next[pad] = now + 50;
		}
	}
	IN_PadMenuPress( pad, player, down & ( HidNpadButton_R | HidNpadButton_X ) );
}

// whether there is a keyboard or mouse to use the menus with. If not, controller 1
// can use them whoever it belongs to, so that nobody is locked out.
// (A keyboard can only be told by its keys)
static qboolean IN_KeyboardHere( void )
{
	static qboolean used = qfalse, mouse = qfalse;
	HidMouseState state;
	qboolean connected;

	memset( &state, 0, sizeof( state ) );
	if ( CL_ControllerOnly() ) {
		used = mouse = in_kbmActive = qfalse;
		return qfalse;
	}
	connected = hidGetMouseStates( &state, 1 ) && ( state.attributes & HidMouseAttribute_IsConnected );
	if ( mouse && !connected ) {
		used = qfalse;	// unplugged, as when undocking
		in_kbmActive = qfalse;
	}
	mouse = connected;
	if ( in_kbmActive ) {
		used = qtrue;
	}
	return mouse || used;
}

// with the keyboard as player 1, controller 1 is someone else's and player 1 takes
// no notice of it, in menus as well
static qboolean IN_NoPad( void )
{
	if ( CL_Split_PlayerPad( 1 ) >= 0 || clc.state == CA_CINEMATIC ) {
		return qfalse;
	}
	// out of a match it is player 2's, who only uses the Split-Screen pages
	if ( clc.state == CA_DISCONNECTED ) {
		return IN_KeyboardHere( ) && !CL_Cursor_CanAct( CL_Split_PadPlayer( 0 ) );
	}
	return CL_Local_Count( ) != 0 || CL_Lobby_KeyboardHost();
}

static void IN_ReadExtraPads( qboolean menu )
{
	int i, a;

	Com_Memset( &extraPads, 0, sizeof( extraPads ) );
	if ( !splitPadsReady ) {
		return;
	}

	for ( i = 0; i < SPLIT_PADS; i++ ) {
		const int player = CL_Split_PadPlayer( i );
		int axes[SDL_CONTROLLER_AXIS_MAX];
		HidAnalogStickState left, right;
		u64 held, down;

		padUpdate( &splitPads[i] );
		held = padIsConnected( &splitPads[i] ) ? padGetButtons( &splitPads[i] ) : 0;
		down = held & ~splitHeld[i];
		splitHeld[i] = held;

		// The lobby reads each pad separately through IN_LocalPad.
		// It can close between two input polls. Wait for a neutral sample
		// before forwarding buttons to the menu underneath it.
		{
			static qboolean lobbyWait[SPLIT_PADS];

			lobbyWait[i] = CL_Lobby_Open() || ( lobbyWait[i] && held );
			if ( lobbyWait[i] ) {
				splitOwn[i] = qtrue;
				splitPoints[i] = splitAllowed[i] = qfalse;
				splitIgnored[i] = held;
				continue;
			}
		}

		// in a match only player 1 uses player 1's menu
		splitPoints[i] = menu && player && padIsConnected( &splitPads[i] )
			&& ( player == 1 || !CL_Local_Shared( ) );

		// on the list of players everyone has a highlight of their own
		splitOwn[i] = splitPoints[i] && CL_Cursor_OwnHighlight( player );
		if ( splitOwn[i] ) {
			IN_OwnHighlightKeys( i, player, held, down );
			splitAllowed[i] = qfalse;
			splitIgnored[i] = held;
			continue;
		}

		// controller 1 can do everything else, unless player 1 has a keyboard
		splitAllowed[i] = splitPoints[i] && ( CL_Cursor_CanAct( player ) || ( i == 0 && !IN_NoPad( ) ) );
		if ( !splitAllowed[i] ) {
			// they can still bring their cursor out, or put it away
			if ( splitPoints[i] && ( down & HidNpadButton_R ) ) {
				IN_PadMenuPress( i, player, HidNpadButton_R );
			}
			splitIgnored[i] = held;
			continue;
		}
		splitIgnored[i] &= held;

		IN_PadMenuPress( i, player, down & ~splitIgnored[i] );
		if ( i == 0 ) {
			continue; // SDL reads the rest of controller 1
		}

		held &= ~splitIgnored[i];
		left = padGetStickPos( &splitPads[i], 0 );
		right = padGetStickPos( &splitPads[i], 1 );
		extraPads.buttons |= held;

		axes[SDL_CONTROLLER_AXIS_LEFTX] = left.x;
		axes[SDL_CONTROLLER_AXIS_LEFTY] = -left.y;
		axes[SDL_CONTROLLER_AXIS_RIGHTX] = right.x;
		axes[SDL_CONTROLLER_AXIS_RIGHTY] = -right.y;
		axes[SDL_CONTROLLER_AXIS_TRIGGERLEFT] = ( held & HidNpadButton_ZL ) ? 32767 : 0;
		axes[SDL_CONTROLLER_AXIS_TRIGGERRIGHT] = ( held & HidNpadButton_ZR ) ? 32767 : 0;
		for ( a = 0; a < SDL_CONTROLLER_AXIS_MAX; a++ ) {
			if ( abs( axes[a] ) > abs( extraPads.axes[a] ) ) {
				extraPads.axes[a] = axes[a];
			}
		}
	}
}

// each controller's left stick moves its own player's cursor
static void IN_SplitSticks( void )
{
	const float dead = in_joystickThreshold->value;
	int i, j;

	for ( i = 0; i < SPLIT_PADS; i++ ) {
		HidAnalogStickState left;
		int move[2];

		if ( !splitPoints[i] ) {
			continue;
		}
		left = padGetStickPos( &splitPads[i], 0 );
		move[0] = left.x;
		move[1] = -left.y;
		for ( j = 0; j < 2; j++ ) {
			// ramped up from the dead zone, as for controller 1 alone
			float f = ( abs( move[j] ) / 32767.0f - dead ) / ( 1.0f - dead );

			if ( f < 0.0f ) {
				f = 0.0f;
			}
			move[j] = (int)( 32767 * ( move[j] < 0 ? -f : f ) ) / 4096;
		}
		if ( move[0] || move[1] ) {
			CL_Cursor_Stick( CL_Split_PadPlayer( i ), move[0], move[1] );
		}
	}
}

// controller 1, along with whatever the others are doing in a menu
static qboolean IN_PadButton( int button )
{
	static u32 theirs; // held when a menu came up: nothing until it is let go
	const qboolean down = SDL_GameControllerGetButton( gamepad, button );
	const u32 bit = 1u << button;

	if ( IN_NoPad( ) || splitOwn[0] ) {
		if ( down )
			theirs |= bit;
		return qfalse;
	}
	if ( !down )
		theirs &= ~bit;
	return ( down && !( theirs & bit ) ) || ( extraPads.buttons & extraPadButtons[button] );
}

static int IN_PadAxis( int axis )
{
	const int own = ( IN_NoPad( ) || splitOwn[0] ) ? 0 : SDL_GameControllerGetAxis( gamepad, axis );

	return abs( extraPads.axes[axis] ) > abs( own ) ? extraPads.axes[axis] : own;
}

/*
===============
The Switch's own screen for connecting controllers (press L and R)

SDL puts it up as well, when controller 1 becomes a different one, and asks for
eight players with any kind of controller. Makefile.nx has the linker send
every call here first (--wrap), so it is always for who can play.
===============
*/
Result __real_hidLaShowControllerSupport( HidLaControllerSupportResultInfo *info, const HidLaControllerSupportArg *arg );
Result __real_hidLaShowControllerSupportForSystem( HidLaControllerSupportResultInfo *info, const HidLaControllerSupportArg *arg, bool flag );

static u32 IN_LimitControllers( HidLaControllerSupportArg *arg )
{
	u32 styles = HidNpadStyleSet_NpadStandard;

	IN_StopRumble( );
	// a keyboard and mouse are player 1, which leaves three
	arg->hdr.player_count_max = Cvar_VariableIntegerValue( "in_splitKeyboard" ) ? 3 : 4;

	// Joy-Con pairs and Pro Controllers only: nobody holds one sideways
	hidGetSupportedNpadStyleSet( &styles );
	hidSetSupportedNpadStyleSet( HidNpadStyleSet_NpadFullCtrl );
	return styles;
}

Result __wrap_hidLaShowControllerSupport( HidLaControllerSupportResultInfo *info, const HidLaControllerSupportArg *arg )
{
	HidLaControllerSupportArg limited = *arg;
	const u32 styles = IN_LimitControllers( &limited );
	const Result rc = __real_hidLaShowControllerSupport( info, &limited );

	hidSetSupportedNpadStyleSet( styles );
	return rc;
}

Result __wrap_hidLaShowControllerSupportForSystem( HidLaControllerSupportResultInfo *info, const HidLaControllerSupportArg *arg, bool flag )
{
	HidLaControllerSupportArg limited = *arg;
	const u32 styles = IN_LimitControllers( &limited );
	const Result rc = __real_hidLaShowControllerSupportForSystem( info, &limited, flag );

	hidSetSupportedNpadStyleSet( styles );
	return rc;
}

// Split-Screen's "Connect Controllers"
static void IN_Controllers_f( void )
{
	HidLaControllerSupportArg arg;
	HidLaControllerSupportResultInfo info;

	hidLaCreateControllerSupportArg( &arg );
	hidLaShowControllerSupport( &info, &arg );

	// start controller 1 over: SDL would put this screen up a second time if
	// it is now a different one
	Key_ClearStates( );
	IN_ShutdownJoystick( );
	IN_InitJoystick( );
}

// Split-Screen's "Disconnect Controller", pad 0 to 3
void IN_SplitDisconnect( int pad )
{
	Result rc;

	if ( !splitPadsReady || pad < 0 || pad >= SPLIT_PADS ) {
		return;
	}
	IN_StopPadRumble( &rumblePads[pad] );
	rc = hidDisconnectNpad( HidNpadIdType_No1 + pad );
	if ( R_FAILED( rc ) ) {
		Com_Printf( "Couldn't disconnect controller %i (0x%x)\n", pad + 1, rc );
		return;
	}
	// SDL never sees controller 1's buttons let go once it is gone, so open it
	// again (only that: after a whole restart it would put the pairing screen up
	// when the controller came back)
	if ( pad == 0 ) {
		Key_ClearStates( );
		IN_InitJoystick( );
	}
}

// with a real keyboard, the menus don't bring up the one on the screen
static void IN_RealKeyboard( qboolean used )
{
	Cvar_Set( "nx_osk", used ? "0" : "1" );
}

// after the on-screen keyboard: whether what closed it is still held down. That
// would press whatever is highlighted, which is the box that brings it up
static qboolean IN_PadsWaiting( void )
{
	const u64 buttons = HidNpadButton_A | HidNpadButton_B | HidNpadButton_X | HidNpadButton_Y
		| HidNpadButton_L | HidNpadButton_R | HidNpadButton_ZL | HidNpadButton_ZR
		| HidNpadButton_Plus | HidNpadButton_Minus | HidNpadButton_StickL | HidNpadButton_StickR
		| HidNpadButton_Up | HidNpadButton_Down | HidNpadButton_Left | HidNpadButton_Right;
	int i;

	if ( !padsWait ) {
		return qfalse;
	}
	if ( splitPadsReady && Sys_Milliseconds( ) < padsWait ) {
		for ( i = 0; i < SPLIT_PADS; i++ ) {
			// in a match the others go on playing
			if ( i && CL_Local_Shared( ) ) {
				break;
			}
			padUpdate( &splitPads[i] );
			if ( padGetButtons( &splitPads[i] ) & buttons ) {
				return qtrue;
			}
		}
	}
	padsWait = 0;
	return qfalse;
}

/*
===============
IN_GamepadMove
===============
*/
static void IN_GamepadMove( void )
{
	float lookScale = 1.0f;		// how much of the right stick looks around
	int i;
	int translatedAxes[MAX_JOYSTICK_AXIS];
	qboolean translatedAxesSet[MAX_JOYSTICK_AXIS];
	qboolean changed[SDL_CONTROLLER_BUTTON_MAX] = { qfalse };

	int leftStick[2] = { 0, 0 };
	qboolean menuActive = ( clc.state == CA_DISCONNECTED || clc.state == CA_CINEMATIC || ( Key_GetCatcher( ) & KEYCATCH_UI ) );

	SDL_GameControllerUpdate();
	IN_KeyboardHere( );	// has to see every key
	if ( IN_PadsWaiting( ) )
		return;
	IN_ReadExtraPads( menuActive );

	// while a wheel is up the right stick picks on it instead of looking around
	{
		const float rx = SDL_GameControllerGetAxis( gamepad, SDL_CONTROLLER_AXIS_RIGHTX ) / 32767.0f;
		const float ry = SDL_GameControllerGetAxis( gamepad, SDL_CONTROLLER_AXIS_RIGHTY ) / 32767.0f;

		if ( !menuActive && !IN_NoPad( ) ) {	// or it isn't player 1's
			lookScale = CL_WheelStickLook( rx, ry );
			if ( CL_WheelOpen( ) ) {
				CL_WeaponWheelStick( rx, ry );
			}
		}
	}

	// the stick scrolls the console while it is open, so it must not also walk you around
	if ( !menuActive && !( Key_GetCatcher( ) & KEYCATCH_CONSOLE ) && !IN_NoPad( ) )
		IN_ProcessLeftStick( SDL_GameControllerGetAxis( gamepad, SDL_CONTROLLER_AXIS_LEFTX ),
							 SDL_GameControllerGetAxis( gamepad, SDL_CONTROLLER_AXIS_LEFTY ),
							 &leftStick[0], &leftStick[1] );

	// check buttons
	for (i = 0; i < SDL_CONTROLLER_BUTTON_MAX; i++)
	{
		qboolean pressed = IN_PadButton(SDL_CONTROLLER_BUTTON_A + i);
		if (pressed != stick_state.buttons[i])
		{
			int key = K_PAD0_A + i;

			// In a match, Y pressed while - is held opens the console, for chat
			// (Y alone closes it). Then it isn't the Y button's own bind.
			// SDL calls Y "X"
			if ( i == SDL_CONTROLLER_BUTTON_X )
			{
				static qboolean chatCombo = qfalse;

				if ( pressed && !menuActive && !( Key_GetCatcher( ) & KEYCATCH_CONSOLE )
					&& IN_PadButton( SDL_CONTROLLER_BUTTON_BACK ) )
				{
					chatCombo = qtrue;
					key = K_CONSOLE;
				}
				else if ( chatCombo )
				{
					chatCombo = qfalse;
					key = K_CONSOLE;
				}
			}

			in_kbmActive = qfalse;
			IN_RealKeyboard( qfalse );
			Com_QueueEvent(in_eventTime, SE_KEY, key, pressed, 0, NULL);
			stick_state.buttons[i] = pressed;
			changed[i] = qtrue;
		}
	}

	// must defer translated axes until all real axes are processed
	// must be done this way to prevent a later mapped axis from zeroing out a previous one
	if (in_joystickUseAnalog->integer)
	{
		for (i = 0; i < MAX_JOYSTICK_AXIS; i++)
		{
			translatedAxes[i] = 0;
			translatedAxesSet[i] = qfalse;
		}
	}

	// check axes
	for (i = 0; i < SDL_CONTROLLER_AXIS_MAX; i++)
	{
		int axis = IN_PadAxis(SDL_CONTROLLER_AXIS_LEFTX + i);
		int oldAxis = stick_state.oldaaxes[i];

		if ( i < 2 && !menuActive )
		{
			axis = leftStick[i];
		}
		else
		{
			// Smoothly ramp from dead zone to maximum value
			float f = ((float)abs(axis) / 32767.0f - in_joystickThreshold->value) / (1.0f - in_joystickThreshold->value);

			if (f < 0.0f)
				f = 0.0f;

			axis = (int)(32767 * ((axis < 0) ? -f : f));
		}

		if ( i == SDL_CONTROLLER_AXIS_RIGHTX || i == SDL_CONTROLLER_AXIS_RIGHTY )
		{
			axis = (int)( axis * lookScale );
		}

		if (axis != oldAxis)
		{
			const int negMap[SDL_CONTROLLER_AXIS_MAX] = { K_PAD0_LEFTSTICK_LEFT,  K_PAD0_LEFTSTICK_UP,   K_PAD0_RIGHTSTICK_LEFT,  K_PAD0_RIGHTSTICK_UP, 0, 0 };
			const int posMap[SDL_CONTROLLER_AXIS_MAX] = { K_PAD0_LEFTSTICK_RIGHT, K_PAD0_LEFTSTICK_DOWN, K_PAD0_RIGHTSTICK_RIGHT, K_PAD0_RIGHTSTICK_DOWN, K_PAD0_LEFTTRIGGER, K_PAD0_RIGHTTRIGGER };

			qboolean posAnalog = qfalse, negAnalog = qfalse;
			int negKey = negMap[i];
			int posKey = posMap[i];

			// the dead zone is already applied, so this is real stick/trigger input
			if (axis)
			{
				in_kbmActive = qfalse;
				IN_RealKeyboard( qfalse );
			}

			if (in_joystickUseAnalog->integer)
			{
				int posAxis = 0, posSign = 0, negAxis = 0, negSign = 0;

				// a trigger that moves (ZL jumps) is a button while it is its second key or a
				// menu waits for one, from when it is pressed until it is let go
				static qboolean shifted[SDL_CONTROLLER_AXIS_MAX];
				if (i >= SDL_CONTROLLER_AXIS_TRIGGERLEFT && oldAxis <= 0)
					shifted[i] = Key_ShiftsNow(posKey) || CL_NxMenu_WaitingForKey();

				// get axes and axes signs for keys if available
				posAnalog = !shifted[i] && KeyToAxisAndSign(posKey, &posAxis, &posSign);
				negAnalog = KeyToAxisAndSign(negKey, &negAxis, &negSign);

				// positive to negative/neutral -> keyup if axis hasn't yet been set
				if (posAnalog && !translatedAxesSet[posAxis] && oldAxis > 0 && axis <= 0)
				{
					translatedAxes[posAxis] = 0;
					translatedAxesSet[posAxis] = qtrue;
				}

				// negative to positive/neutral -> keyup if axis hasn't yet been set
				if (negAnalog && !translatedAxesSet[negAxis] && oldAxis < 0 && axis >= 0)
				{
					translatedAxes[negAxis] = 0;
					translatedAxesSet[negAxis] = qtrue;
				}

				// negative/neutral to positive -> keydown
				if (posAnalog && axis > 0)
				{
					translatedAxes[posAxis] = axis * posSign;
					translatedAxesSet[posAxis] = qtrue;
				}

				// positive/neutral to negative -> keydown
				if (negAnalog && axis < 0)
				{
					translatedAxes[negAxis] = -axis * negSign;
					translatedAxesSet[negAxis] = qtrue;
				}
			}

			// keyups first so they get overridden by keydowns later

			// positive to negative/neutral -> keyup
			if (!posAnalog && posKey && oldAxis > 0 && axis <= 0)
				Com_QueueEvent(in_eventTime, SE_KEY, posKey, qfalse, 0, NULL);

			// negative to positive/neutral -> keyup
			if (!negAnalog && negKey && oldAxis < 0 && axis >= 0)
				Com_QueueEvent(in_eventTime, SE_KEY, negKey, qfalse, 0, NULL);

			// negative/neutral to positive -> keydown
			if (!posAnalog && posKey && oldAxis <= 0 && axis > 0)
				Com_QueueEvent(in_eventTime, SE_KEY, posKey, qtrue, 0, NULL);

			// positive/neutral to negative -> keydown
			if (!negAnalog && negKey && oldAxis >= 0 && axis < 0)
				Com_QueueEvent(in_eventTime, SE_KEY, negKey, qtrue, 0, NULL);

			stick_state.oldaaxes[i] = axis;
		}
	}

	// set translated axes
	if (in_joystickUseAnalog->integer)
	{
		for (i = 0; i < MAX_JOYSTICK_AXIS; i++)
		{
			if (translatedAxesSet[i])
				Com_QueueEvent(in_eventTime, SE_JOYSTICK_AXIS, i, translatedAxes[i], 0, NULL);
		}
	}

	// HACK: in menus, also generate mouse events from some of the buttons and left analog
	//       also translate dpad presses into arrow keys because UI progs don't recognize them
	if (clc.state == CA_DISCONNECTED || clc.state == CA_CINEMATIC || ( Key_GetCatcher( ) & KEYCATCH_UI ))
	{
		int mousedx = stick_state.oldaaxes[0];
		int mousedy = stick_state.oldaaxes[1];
		CL_NxMenu_Stick( stick_state.oldaaxes[SDL_CONTROLLER_AXIS_RIGHTY] );
		// while the Controls menu waits for a new key, a press is only that key
		const qboolean binding = CL_NxMenu_WaitingForKey();

		// (releases still go through, so nothing is left held down)
		if ( binding )
		{
			for ( i = 0; i < SDL_CONTROLLER_BUTTON_MAX; i++ )
			{
				if ( stick_state.buttons[i] )
					changed[i] = qfalse;
			}
		}

		if ( CL_Cursor_Handles( ) )
			IN_SplitSticks( );
		else if ( !( Key_GetCatcher( ) & KEYCATCH_CONSOLE ) && ( abs(mousedx) > 32 || abs(mousedy) > 32 ) )
		{
			static cursorStep_t step;
			int dx = mousedx / 4096, dy = mousedy / 4096;

			CL_Cursor_ScaleStick( &step, &dx, &dy );
			if ( dx || dy )
				Com_QueueEvent( in_eventTime, SE_MOUSE, dx, dy, 0, NULL );
		}

		// NOTE: A-B and X-Y are swapped in switch-sdl2, so keep this in mind when reading this code
		// Same as the console: A is enter (it uses whatever is highlighted) and B goes back.
		// X deletes while a text box is highlighted (the menu says so). What else
		// X and R do goes by whose controller it is: IN_PadMenuPress
		// (While the console is open it handles these itself.)
		const qboolean typing = Cvar_VariableIntegerValue( "nx_textfield" ) != 0;
		if (changed[SDL_CONTROLLER_BUTTON_A])
			Com_QueueEvent( in_eventTime, SE_KEY, K_MOUSE2, stick_state.buttons[SDL_CONTROLLER_BUTTON_A], 0, NULL );
		if (!( Key_GetCatcher( ) & KEYCATCH_CONSOLE ) && changed[SDL_CONTROLLER_BUTTON_B])
			Com_QueueEvent( in_eventTime, SE_KEY, K_ENTER, stick_state.buttons[SDL_CONTROLLER_BUTTON_B], 0, NULL );
		if (!( Key_GetCatcher( ) & KEYCATCH_CONSOLE ) && changed[SDL_CONTROLLER_BUTTON_Y] && stick_state.buttons[SDL_CONTROLLER_BUTTON_Y]
			&& typing)
			Com_QueueEvent( in_eventTime, SE_CHAR, CTRL('h'), 0, 0, NULL );

		// Y to bring up console
		if (changed[SDL_CONTROLLER_BUTTON_X])
			Com_QueueEvent( in_eventTime, SE_KEY, K_CONSOLE, stick_state.buttons[SDL_CONTROLLER_BUTTON_X], 0, NULL );

		// show OSK if L is pressed in a menu
		// (the console branch below handles L and R while the console is open)
		if (!( Key_GetCatcher( ) & KEYCATCH_CONSOLE ) && !CL_NxMenu_IsOpen( ) && changed[SDL_CONTROLLER_BUTTON_LEFTSHOULDER] && stick_state.buttons[SDL_CONTROLLER_BUTTON_LEFTSHOULDER])
			Cmd_ExecuteString( "showosk" );
		// RT is a left click
		{
			static qboolean zrDown = qfalse;
			const qboolean zr = IN_PadAxis( SDL_CONTROLLER_AXIS_TRIGGERRIGHT ) > 16384;

			if (Key_GetCatcher( ) & KEYCATCH_CONSOLE)
			{
				if (zrDown)
				{
					Com_QueueEvent( in_eventTime, SE_KEY, K_MOUSE1, qfalse, 0, NULL );
					zrDown = qfalse;
				}
			}
			else if (zr != zrDown)
			{
				if (!( binding && zr ))
					Com_QueueEvent( in_eventTime, SE_KEY, K_MOUSE1, zr, 0, NULL );
				zrDown = zr;
			}
		}
		// use dpad to control menu cursor (not while the console is open)
		if (!( Key_GetCatcher( ) & KEYCATCH_CONSOLE ) && changed[SDL_CONTROLLER_BUTTON_DPAD_UP])
			Com_QueueEvent( in_eventTime, SE_KEY, K_UPARROW, stick_state.buttons[SDL_CONTROLLER_BUTTON_DPAD_UP], 0, NULL );
		if (!( Key_GetCatcher( ) & KEYCATCH_CONSOLE ) && changed[SDL_CONTROLLER_BUTTON_DPAD_DOWN])
			Com_QueueEvent( in_eventTime, SE_KEY, K_DOWNARROW, stick_state.buttons[SDL_CONTROLLER_BUTTON_DPAD_DOWN], 0, NULL );
		if (!( Key_GetCatcher( ) & KEYCATCH_CONSOLE ) && changed[SDL_CONTROLLER_BUTTON_DPAD_LEFT])
			Com_QueueEvent( in_eventTime, SE_KEY, K_LEFTARROW, stick_state.buttons[SDL_CONTROLLER_BUTTON_DPAD_LEFT], 0, NULL );
		if (!( Key_GetCatcher( ) & KEYCATCH_CONSOLE ) && changed[SDL_CONTROLLER_BUTTON_DPAD_RIGHT])
			Com_QueueEvent( in_eventTime, SE_KEY, K_RIGHTARROW, stick_state.buttons[SDL_CONTROLLER_BUTTON_DPAD_RIGHT], 0, NULL );

		// holding the d-pad or X keeps going, like in the console
		if (!( Key_GetCatcher( ) & KEYCATCH_CONSOLE ))
		{
			static qboolean armed[5];
			static int next[5];

			IN_RepeatWhileHeld( &armed[0], &next[0], stick_state.buttons[SDL_CONTROLLER_BUTTON_DPAD_UP], changed[SDL_CONTROLLER_BUTTON_DPAD_UP], K_UPARROW, qfalse );
			IN_RepeatWhileHeld( &armed[1], &next[1], stick_state.buttons[SDL_CONTROLLER_BUTTON_DPAD_DOWN], changed[SDL_CONTROLLER_BUTTON_DPAD_DOWN], K_DOWNARROW, qfalse );
			IN_RepeatWhileHeld( &armed[2], &next[2], stick_state.buttons[SDL_CONTROLLER_BUTTON_DPAD_LEFT], changed[SDL_CONTROLLER_BUTTON_DPAD_LEFT], K_LEFTARROW, qfalse );
			IN_RepeatWhileHeld( &armed[3], &next[3], stick_state.buttons[SDL_CONTROLLER_BUTTON_DPAD_RIGHT], changed[SDL_CONTROLLER_BUTTON_DPAD_RIGHT], K_RIGHTARROW, qfalse );
			IN_RepeatWhileHeld( &armed[4], &next[4], stick_state.buttons[SDL_CONTROLLER_BUTTON_Y] && typing, changed[SDL_CONTROLLER_BUTTON_Y], CTRL('h'), qtrue );
		}
	}
	else
	{
		// In-game, - and Y together open the console (above) and Y alone closes it
		if (( Key_GetCatcher( ) & KEYCATCH_CONSOLE ) && changed[SDL_CONTROLLER_BUTTON_X])
			Com_QueueEvent( in_eventTime, SE_KEY, K_CONSOLE, stick_state.buttons[SDL_CONTROLLER_BUTTON_X], 0, NULL );
	}

	if (Key_GetCatcher( ) & KEYCATCH_CONSOLE)
	{
		// in console: L to show OSK, R to delete
		if (changed[SDL_CONTROLLER_BUTTON_LEFTSHOULDER] && stick_state.buttons[SDL_CONTROLLER_BUTTON_LEFTSHOULDER])
			Cmd_ExecuteString( "showosk" );
		if (changed[SDL_CONTROLLER_BUTTON_RIGHTSHOULDER] && stick_state.buttons[SDL_CONTROLLER_BUTTON_RIGHTSHOULDER])
			Com_QueueEvent( in_eventTime, SE_CHAR, CTRL('h'), 0, 0, NULL );
		// A to enter
		if (changed[SDL_CONTROLLER_BUTTON_B])
			Com_QueueEvent( in_eventTime, SE_KEY, K_ENTER, stick_state.buttons[SDL_CONTROLLER_BUTTON_B], 0, NULL );
		// B to type a space (SDL's A; holding repeats)
		{
			static qboolean armedSpace = qfalse;
			static int nextSpace = 0;

			if (changed[SDL_CONTROLLER_BUTTON_A] && stick_state.buttons[SDL_CONTROLLER_BUTTON_A])
				Com_QueueEvent( in_eventTime, SE_CHAR, ' ', 0, 0, NULL );
			IN_RepeatWhileHeld( &armedSpace, &nextSpace, stick_state.buttons[SDL_CONTROLLER_BUTTON_A], changed[SDL_CONTROLLER_BUTTON_A], ' ', qtrue );
		}
		// X to backspace (SDL's Y, since X and Y are swapped in switch-sdl2)
		if (changed[SDL_CONTROLLER_BUTTON_Y] && stick_state.buttons[SDL_CONTROLLER_BUTTON_Y])
			Com_QueueEvent( in_eventTime, SE_CHAR, CTRL('h'), 0, 0, NULL );
		// holding X keeps deleting
		{
			static int nextBackspace = 0;

			if (stick_state.buttons[SDL_CONTROLLER_BUTTON_Y])
			{
				const int now = Sys_Milliseconds( );

				if (changed[SDL_CONTROLLER_BUTTON_Y])
					nextBackspace = now + 350;
				else if (now >= nextBackspace)
				{
					Com_QueueEvent( in_eventTime, SE_CHAR, CTRL('h'), 0, 0, NULL );
					nextBackspace = now + 50;
				}
			}
		}
		// dpad up/down to go through previous commands
		if (changed[SDL_CONTROLLER_BUTTON_DPAD_UP])
			Com_QueueEvent( in_eventTime, SE_KEY, K_UPARROW, stick_state.buttons[SDL_CONTROLLER_BUTTON_DPAD_UP], 0, NULL );
		if (changed[SDL_CONTROLLER_BUTTON_DPAD_DOWN])
			Com_QueueEvent( in_eventTime, SE_KEY, K_DOWNARROW, stick_state.buttons[SDL_CONTROLLER_BUTTON_DPAD_DOWN], 0, NULL );
		// holding up or down keeps going (only if it was pressed while the console was
		// open, so the press that opened the console does not start it)
		{
			static qboolean armedUp = qfalse, armedDown = qfalse;
			static int nextHistory = 0;

			if (changed[SDL_CONTROLLER_BUTTON_DPAD_UP])
				armedUp = stick_state.buttons[SDL_CONTROLLER_BUTTON_DPAD_UP];
			if (changed[SDL_CONTROLLER_BUTTON_DPAD_DOWN])
				armedDown = stick_state.buttons[SDL_CONTROLLER_BUTTON_DPAD_DOWN];

			if (armedUp != armedDown)
			{
				const int now = Sys_Milliseconds( );

				if (changed[SDL_CONTROLLER_BUTTON_DPAD_UP] || changed[SDL_CONTROLLER_BUTTON_DPAD_DOWN])
					nextHistory = now + 350;
				else if (now >= nextHistory)
				{
					Com_QueueEvent( in_eventTime, SE_KEY, armedUp ? K_UPARROW : K_DOWNARROW, qtrue, 0, NULL );
					nextHistory = now + 50;
				}
			}
		}
		// left/right to move the cursor along the line being typed (holding repeats)
		{
			static int nextRepeat = 0;
			qboolean left = stick_state.buttons[SDL_CONTROLLER_BUTTON_DPAD_LEFT];
			qboolean right = stick_state.buttons[SDL_CONTROLLER_BUTTON_DPAD_RIGHT];

			if (changed[SDL_CONTROLLER_BUTTON_DPAD_LEFT])
				Com_QueueEvent( in_eventTime, SE_KEY, K_LEFTARROW, left, 0, NULL );
			if (changed[SDL_CONTROLLER_BUTTON_DPAD_RIGHT])
				Com_QueueEvent( in_eventTime, SE_KEY, K_RIGHTARROW, right, 0, NULL );

			if (left != right)
			{
				int now = Sys_Milliseconds( );

				if (changed[SDL_CONTROLLER_BUTTON_DPAD_LEFT] || changed[SDL_CONTROLLER_BUTTON_DPAD_RIGHT])
					nextRepeat = now + 350;
				else if (now >= nextRepeat)
				{
					Com_QueueEvent( in_eventTime, SE_KEY, left ? K_LEFTARROW : K_RIGHTARROW, qtrue, 0, NULL );
					nextRepeat = now + 50;
				}
			}
		}
		// ZL/ZR to scroll the console log
		{
			static qboolean zlHeld = qfalse, zrHeld = qfalse;
			qboolean zl = SDL_GameControllerGetAxis( gamepad, SDL_CONTROLLER_AXIS_TRIGGERLEFT ) > 16384;
			qboolean zr = SDL_GameControllerGetAxis( gamepad, SDL_CONTROLLER_AXIS_TRIGGERRIGHT ) > 16384;

			if (zl != zlHeld)
				Com_QueueEvent( in_eventTime, SE_KEY, K_PGUP, zlHeld = zl, 0, NULL );
			if (zr != zrHeld)
				Com_QueueEvent( in_eventTime, SE_KEY, K_PGDN, zrHeld = zr, 0, NULL );
		}
		// left stick up/down to scroll the console log, faster the further you push
		{
			static int nextScroll = 0;
			const int sy = SDL_GameControllerGetAxis( gamepad, SDL_CONTROLLER_AXIS_LEFTY );
			const int mag = abs( sy );

			if (mag > 12000)
			{
				const int now = Sys_Milliseconds( );

				if (now >= nextScroll)
				{
					const int key = ( sy < 0 ) ? K_PGUP : K_PGDN;

					Com_QueueEvent( in_eventTime, SE_KEY, key, qtrue, 0, NULL );
					Com_QueueEvent( in_eventTime, SE_KEY, key, qfalse, 0, NULL );
					nextScroll = now + 130 - ( mag - 12000 ) * 110 / 20768;
				}
			}
			else
				nextScroll = 0;
		}
	}
}


/*
===============
IN_JoyMove
===============
*/
static void IN_JoyMove( void )
{
	unsigned int axes = 0;
	unsigned int hats = 0;
	int total = 0;
	int i = 0;

	if (gamepad)
	{
		IN_GamepadMove();
		return;
	}

	if (!stick)
		return;

	SDL_JoystickUpdate();

	// update the ball state.
	total = SDL_JoystickNumBalls(stick);
	if (total > 0)
	{
		int balldx = 0;
		int balldy = 0;
		for (i = 0; i < total; i++)
		{
			int dx = 0;
			int dy = 0;
			SDL_JoystickGetBall(stick, i, &dx, &dy);
			balldx += dx;
			balldy += dy;
		}
		if (balldx || balldy)
		{
			// !!! FIXME: is this good for stick balls, or just mice?
			// Scale like the mouse input...
			if (abs(balldx) > 1)
				balldx *= 2;
			if (abs(balldy) > 1)
				balldy *= 2;
			Com_QueueEvent( in_eventTime, SE_MOUSE, balldx, balldy, 0, NULL );
		}
	}

	// now query the stick buttons...
	total = SDL_JoystickNumButtons(stick);
	if (total > 0)
	{
		if (total > ARRAY_LEN(stick_state.buttons))
			total = ARRAY_LEN(stick_state.buttons);
		for (i = 0; i < total; i++)
		{
			qboolean pressed = (SDL_JoystickGetButton(stick, i) != 0);
			if (pressed != stick_state.buttons[i])
			{
				Com_QueueEvent( in_eventTime, SE_KEY, K_JOY1 + i, pressed, 0, NULL );
				stick_state.buttons[i] = pressed;
			}
		}
	}

	// look at the hats...
	total = SDL_JoystickNumHats(stick);
	if (total > 0)
	{
		if (total > 4) total = 4;
		for (i = 0; i < total; i++)
		{
			((Uint8 *)&hats)[i] = SDL_JoystickGetHat(stick, i);
		}
	}

	// update hat state
	if (hats != stick_state.oldhats)
	{
		for( i = 0; i < 4; i++ ) {
			if( ((Uint8 *)&hats)[i] != ((Uint8 *)&stick_state.oldhats)[i] ) {
				// release event
				switch( ((Uint8 *)&stick_state.oldhats)[i] ) {
					case SDL_HAT_UP:
						Com_QueueEvent( in_eventTime, SE_KEY, hat_keys[4*i + 0], qfalse, 0, NULL );
						break;
					case SDL_HAT_RIGHT:
						Com_QueueEvent( in_eventTime, SE_KEY, hat_keys[4*i + 1], qfalse, 0, NULL );
						break;
					case SDL_HAT_DOWN:
						Com_QueueEvent( in_eventTime, SE_KEY, hat_keys[4*i + 2], qfalse, 0, NULL );
						break;
					case SDL_HAT_LEFT:
						Com_QueueEvent( in_eventTime, SE_KEY, hat_keys[4*i + 3], qfalse, 0, NULL );
						break;
					case SDL_HAT_RIGHTUP:
						Com_QueueEvent( in_eventTime, SE_KEY, hat_keys[4*i + 0], qfalse, 0, NULL );
						Com_QueueEvent( in_eventTime, SE_KEY, hat_keys[4*i + 1], qfalse, 0, NULL );
						break;
					case SDL_HAT_RIGHTDOWN:
						Com_QueueEvent( in_eventTime, SE_KEY, hat_keys[4*i + 2], qfalse, 0, NULL );
						Com_QueueEvent( in_eventTime, SE_KEY, hat_keys[4*i + 1], qfalse, 0, NULL );
						break;
					case SDL_HAT_LEFTUP:
						Com_QueueEvent( in_eventTime, SE_KEY, hat_keys[4*i + 0], qfalse, 0, NULL );
						Com_QueueEvent( in_eventTime, SE_KEY, hat_keys[4*i + 3], qfalse, 0, NULL );
						break;
					case SDL_HAT_LEFTDOWN:
						Com_QueueEvent( in_eventTime, SE_KEY, hat_keys[4*i + 2], qfalse, 0, NULL );
						Com_QueueEvent( in_eventTime, SE_KEY, hat_keys[4*i + 3], qfalse, 0, NULL );
						break;
					default:
						break;
				}
				// press event
				switch( ((Uint8 *)&hats)[i] ) {
					case SDL_HAT_UP:
						Com_QueueEvent( in_eventTime, SE_KEY, hat_keys[4*i + 0], qtrue, 0, NULL );
						break;
					case SDL_HAT_RIGHT:
						Com_QueueEvent( in_eventTime, SE_KEY, hat_keys[4*i + 1], qtrue, 0, NULL );
						break;
					case SDL_HAT_DOWN:
						Com_QueueEvent( in_eventTime, SE_KEY, hat_keys[4*i + 2], qtrue, 0, NULL );
						break;
					case SDL_HAT_LEFT:
						Com_QueueEvent( in_eventTime, SE_KEY, hat_keys[4*i + 3], qtrue, 0, NULL );
						break;
					case SDL_HAT_RIGHTUP:
						Com_QueueEvent( in_eventTime, SE_KEY, hat_keys[4*i + 0], qtrue, 0, NULL );
						Com_QueueEvent( in_eventTime, SE_KEY, hat_keys[4*i + 1], qtrue, 0, NULL );
						break;
					case SDL_HAT_RIGHTDOWN:
						Com_QueueEvent( in_eventTime, SE_KEY, hat_keys[4*i + 2], qtrue, 0, NULL );
						Com_QueueEvent( in_eventTime, SE_KEY, hat_keys[4*i + 1], qtrue, 0, NULL );
						break;
					case SDL_HAT_LEFTUP:
						Com_QueueEvent( in_eventTime, SE_KEY, hat_keys[4*i + 0], qtrue, 0, NULL );
						Com_QueueEvent( in_eventTime, SE_KEY, hat_keys[4*i + 3], qtrue, 0, NULL );
						break;
					case SDL_HAT_LEFTDOWN:
						Com_QueueEvent( in_eventTime, SE_KEY, hat_keys[4*i + 2], qtrue, 0, NULL );
						Com_QueueEvent( in_eventTime, SE_KEY, hat_keys[4*i + 3], qtrue, 0, NULL );
						break;
					default:
						break;
				}
			}
		}
	}

	// save hat state
	stick_state.oldhats = hats;

	// finally, look at the axes...
	total = SDL_JoystickNumAxes(stick);
	if (total > 0)
	{
		if (in_joystickUseAnalog->integer)
		{
			if (total > MAX_JOYSTICK_AXIS) total = MAX_JOYSTICK_AXIS;
			for (i = 0; i < total; i++)
			{
				Sint16 axis = SDL_JoystickGetAxis(stick, i);
				float f = ( (float) abs(axis) ) / 32767.0f;
				
				if( f < in_joystickThreshold->value ) axis = 0;

				if ( axis != stick_state.oldaaxes[i] )
				{
					Com_QueueEvent( in_eventTime, SE_JOYSTICK_AXIS, i, axis, 0, NULL );
					stick_state.oldaaxes[i] = axis;
				}
			}
		}
		else
		{
			if (total > 16) total = 16;
			for (i = 0; i < total; i++)
			{
				Sint16 axis = SDL_JoystickGetAxis(stick, i);
				float f = ( (float) axis ) / 32767.0f;
				if( f < -in_joystickThreshold->value ) {
					axes |= ( 1 << ( i * 2 ) );
				} else if( f > in_joystickThreshold->value ) {
					axes |= ( 1 << ( ( i * 2 ) + 1 ) );
				}
			}
		}
	}

	/* Time to update axes state based on old vs. new. */
	if (axes != stick_state.oldaxes)
	{
		for( i = 0; i < 16; i++ ) {
			if( ( axes & ( 1 << i ) ) && !( stick_state.oldaxes & ( 1 << i ) ) ) {
				Com_QueueEvent( in_eventTime, SE_KEY, joy_keys[i], qtrue, 0, NULL );
			}

			if( !( axes & ( 1 << i ) ) && ( stick_state.oldaxes & ( 1 << i ) ) ) {
				Com_QueueEvent( in_eventTime, SE_KEY, joy_keys[i], qfalse, 0, NULL );
			}
		}
	}

	/* Save for future generations. */
	stick_state.oldaxes = axes;
}

/*
===============
Touchscreen

The menus only take relative mouse movement, so a tap is turned into a move
to the top left corner (the cursor can't go past it) followed by a move out to
where the finger is, then a left click. In a match, a tap brings up the
weapon bar instead (see CL_WeaponBarTap).
===============
*/
static cvar_t *in_touchBias = NULL;
static cvar_t *in_touchDebug = NULL;
static qboolean touchHeld = qfalse;
static int touchFireRelease = 0;	// when to let go of the fire button after a tap on the end-of-game scoreboard
static qboolean touchSkipped = qfalse;	// this touch skipped a video, so lifting it must not click
static int touchLastX = -1, touchLastY = -1;
static int touchLastActive = -10000; // when the screen was last touched, in ms

static void IN_TouchCursor( float fx, float fy, qboolean log )
{
	const float vw = (float)cls.glconfig.vidWidth;
	const float vh = (float)cls.glconfig.vidHeight;
	float cx, cy, bias = 0.0f;

	if ( vw <= 0.0f || vh <= 0.0f ) {
		if ( in_touchDebug->integer ) {
			Com_Printf( "touch: no screen size yet\n" );
		}
		return;
	}

	if ( in_touchBias->integer && !CL_NxMenu_Stretched( ) && vw * 480.0f > vh * 640.0f ) {
		// 4:3 menus centred on a wide screen, with the cursor allowed to
		// reach into the bars at the sides
		const float scale = vh / 480.0f;
		const float px = 0.5f * ( vw - vh * ( 640.0f / 480.0f ) );

		bias = px / scale;
		cx = ( fx * vw - px ) / scale;
	} else {
		cx = fx * 640.0f;
	}
	cy = fy * 480.0f;

	if ( log && in_touchDebug->integer ) {
		Com_Printf( "touch: screen %dx%d, cursor %d, %d (bias %d)\n", (int)vw, (int)vh, (int)( cx + 0.5f ), (int)( cy + 0.5f ), (int)bias );
	}

	if ( CL_NxMenu_PlaceCursor( cx, cy ) ) {
		return;
	}

	// These go straight to the menu instead of through the event queue, which adds
	// up mouse events that follow each other and would cancel the move to the corner.
	CL_MouseEvent( -4096, -4096, in_eventTime );
	CL_MouseEvent( (int)floorf( cx + bias + 0.5f ), (int)floorf( cy + 0.5f ), in_eventTime );
}

// where on the menu a finger is, as a fraction of it. In split screen the menu is
// in player 1's part of the screen: qfalse if the finger is somewhere else
static qboolean IN_TouchPoint( int tx, int ty, float *fx, float *fy )
{
	*fx = tx / 1280.0f;
	*fy = ty / 720.0f;
	if ( CL_Local_Shared( ) ) {
		float x = *fx * cls.glconfig.vidWidth;
		float y = *fy * cls.glconfig.vidHeight;

		if ( *fy > 0.5f || ( *fx > 0.5f && CL_Local_Count( ) > 1 ) ) {
			return qfalse;
		}
		CL_Local_Unmap( &x, &y );
		*fx = x / cls.glconfig.vidWidth;
		*fy = y / cls.glconfig.vidHeight;
	}
	return qtrue;
}

// reads the touch screen straight from the console (1280x720 in handheld mode)
static void IN_PollTouch( void )
{
	HidTouchScreenState state;
	const int catcher = Key_GetCatcher( );
	const qboolean menu = ( catcher & KEYCATCH_UI ) && !( catcher & KEYCATCH_CONSOLE );

	if ( touchFireRelease && Sys_Milliseconds( ) >= touchFireRelease ) {
		touchFireRelease = 0;
		Cmd_ExecuteString( "-attack" );
	}

	CL_WeaponBarFrame( );

	memset( &state, 0, sizeof( state ) );
	if ( hidGetTouchScreenStates( &state, 1 ) == 0 ) {
		return;
	}

	if ( state.count > 0 || touchHeld ) {
		touchLastActive = Sys_Milliseconds( );
	}

	if ( state.count > 0 ) {
		const int tx = (int)state.touches[0].x;
		const int ty = (int)state.touches[0].y;
		float fx, fy;

		if ( !touchHeld ) {
			// a touch skips the startup videos and demos the moment the finger lands
			if ( ( ( clc.state == CA_CINEMATIC && cl_startupVideo ) || clc.demoplaying ) && catcher == 0 ) {
				touchHeld = qtrue;
				touchSkipped = qtrue;
				Com_QueueEvent( in_eventTime, SE_KEY, K_MOUSE1, qtrue, 0, NULL );
				Com_QueueEvent( in_eventTime, SE_KEY, K_MOUSE1, qfalse, 0, NULL );
				return;
			}
			// a tap on the end-of-game scoreboard presses fire, which readies up
			if ( clc.state == CA_ACTIVE && catcher == 0 && cl.snap.valid && cl.snap.ps.pm_type == PM_INTERMISSION ) {
				touchHeld = qtrue;
				touchSkipped = qtrue;
				Cmd_ExecuteString( "+attack" );
				touchFireRelease = Sys_Milliseconds( ) + 150;
				return;
			}
			if ( !menu ) {
				// in a match: show the weapon bar, or pick from it
				if ( clc.state == CA_ACTIVE && catcher == 0 ) {
					touchHeld = qtrue;
					touchSkipped = qtrue;
					CL_WeaponBarTap( tx * cls.glconfig.vidWidth / 1280.0f, ty * cls.glconfig.vidHeight / 720.0f );
				}
				return;
			}
			touchHeld = qtrue;
			if ( !IN_TouchPoint( tx, ty, &fx, &fy ) ) {
				touchSkipped = qtrue;
				return;
			}
			IN_RealKeyboard( qfalse );
			touchLastX = tx;
			touchLastY = ty;
			if ( in_touchDebug->integer ) {
				Com_Printf( "touch: %d, %d\n", tx, ty );
			}
			// the finger only points; the click happens when it lifts
			IN_TouchCursor( fx, fy, qtrue );
			// lets the menu drag a slider under the finger
			Cvar_Set( "nx_touch", "1" );
		} else if ( menu && !touchSkipped && abs( tx - touchLastX ) + abs( ty - touchLastY ) >= 3 ) {
			touchLastX = tx;
			touchLastY = ty;
			if ( IN_TouchPoint( tx, ty, &fx, &fy ) ) {
				IN_TouchCursor( fx, fy, qfalse );
			}
		}
	} else if ( touchHeld ) {
		touchHeld = qfalse;
		Cvar_Set( "nx_touch", "0" );
		if ( menu && !touchSkipped ) {
			// lets the menu treat a tap outside its frame as "back"
			Cvar_Set( "nx_tap", "1" );
			Com_QueueEvent( in_eventTime, SE_KEY, K_MOUSE1, qtrue, 0, NULL );
			Com_QueueEvent( in_eventTime, SE_KEY, K_MOUSE1, qfalse, 0, NULL );
		}
		touchSkipped = qfalse;
	}
}

// Filter at the device boundary. Pads, gyro, touch and the software
// keyboard can still generate their normal engine key and mouse events.
static qboolean IN_ControllerOnlyEventBlocked( const SDL_Event *event )
{
	const Uint32 type = event->type;

	if ( !CL_ControllerOnly() ) {
		return qfalse;
	}
	if ( type == SDL_KEYDOWN && !event->key.repeat ) {
		CL_BlockedKeyboard();
	}
	return ( type == SDL_KEYDOWN || type == SDL_KEYUP
		|| type == SDL_TEXTINPUT || type == SDL_TEXTEDITING
		|| type == SDL_MOUSEMOTION || type == SDL_MOUSEBUTTONDOWN
		|| type == SDL_MOUSEBUTTONUP || type == SDL_MOUSEWHEEL );
}

/*
===============
IN_ProcessEvents
===============
*/
static void IN_ProcessEvents( void )
{
	SDL_Event e;
	keyNum_t key = 0;
	static keyNum_t lastKeyDown = 0;

	if( !SDL_WasInit( SDL_INIT_VIDEO ) )
			return;

	if ( CL_ControllerOnly() ) {
		in_kbmActive = qfalse;
		lastKeyDown = 0;
	}
	while( SDL_PollEvent( &e ) )
	{
		if ( IN_ControllerOnlyEventBlocked( &e ) ) {
			continue;
		}
		switch( e.type )
		{
			case SDL_KEYDOWN:
				in_kbmActive = qtrue;
				IN_RealKeyboard( qtrue );
				if ( e.key.repeat && Key_GetCatcher( ) == 0 )
					break;

				if( ( key = IN_TranslateSDLToQ3Key( &e.key.keysym, qtrue ) ) ) {
					Com_QueueEvent( in_eventTime, SE_KEY, key, qtrue, 0, NULL );
					if(key >= 32 && key <= 127) {
						if(e.key.keysym.mod & KMOD_LSHIFT || e.key.keysym.mod & KMOD_RSHIFT)
							key = keyboardShiftMap[key];
						Com_QueueEvent( in_eventTime, SE_CHAR, key, 0, 0, NULL );
					}
				}

				if( key == K_BACKSPACE )
					Com_QueueEvent( in_eventTime, SE_CHAR, CTRL('h'), 0, 0, NULL );
				else if( keys[K_CTRL].down && key >= 'a' && key <= 'z' )
					Com_QueueEvent( in_eventTime, SE_CHAR, CTRL(key), 0, 0, NULL );

				lastKeyDown = key;
				break;

			case SDL_KEYUP:
				if( ( key = IN_TranslateSDLToQ3Key( &e.key.keysym, qfalse ) ) )
					Com_QueueEvent( in_eventTime, SE_KEY, key, qfalse, 0, NULL );

				lastKeyDown = 0;
				break;

			case SDL_TEXTINPUT:
				if( lastKeyDown != K_CONSOLE )
				{
					char *c = e.text.text;

					// Quick and dirty UTF-8 to UTF-32 conversion
					while( *c )
					{
						int utf32 = 0;

						if( ( *c & 0x80 ) == 0 )
							utf32 = *c++;
						else if( ( *c & 0xE0 ) == 0xC0 ) // 110x xxxx
						{
							utf32 |= ( *c++ & 0x1F ) << 6;
							utf32 |= ( *c++ & 0x3F );
						}
						else if( ( *c & 0xF0 ) == 0xE0 ) // 1110 xxxx
						{
							utf32 |= ( *c++ & 0x0F ) << 12;
							utf32 |= ( *c++ & 0x3F ) << 6;
							utf32 |= ( *c++ & 0x3F );
						}
						else if( ( *c & 0xF8 ) == 0xF0 ) // 1111 0xxx
						{
							utf32 |= ( *c++ & 0x07 ) << 18;
							utf32 |= ( *c++ & 0x3F ) << 12;
							utf32 |= ( *c++ & 0x3F ) << 6;
							utf32 |= ( *c++ & 0x3F );
						}
						else
						{
							Com_DPrintf( "Unrecognised UTF-8 lead byte: 0x%x\n", (unsigned int)*c );
							c++;
						}

						if( utf32 != 0 )
						{
							if( IN_IsConsoleKey( 0, utf32 ) )
							{
								Com_QueueEvent( in_eventTime, SE_KEY, K_CONSOLE, qtrue, 0, NULL );
								Com_QueueEvent( in_eventTime, SE_KEY, K_CONSOLE, qfalse, 0, NULL );
							}
							else if( utf32 == '\n' )
							{
								Com_QueueEvent( in_eventTime, SE_KEY, K_ENTER, qtrue, 0, NULL );
								Com_QueueEvent( in_eventTime, SE_KEY, K_ENTER, qfalse, 0, NULL );
							}
							else
							{
								Com_QueueEvent( in_eventTime, SE_CHAR, utf32, 0, 0, NULL );
							}
						}
					}
				}
				break;

			case SDL_FINGERDOWN:
			case SDL_FINGERMOTION:
			case SDL_FINGERUP:
				// touches are read in IN_PollTouch
				break;

			case SDL_MOUSEMOTION:
				// touches are handled above; SDL's mouse copies of them are dropped
				if( in_touchDebug->integer > 1 )
					Com_Printf( "mouse motion: which %u, rel %d, %d\n", (unsigned int)e.motion.which, e.motion.xrel, e.motion.yrel );
				if( e.motion.which == SDL_TOUCH_MOUSEID )
					break;
				// the console can also report touches as a mouse; ignore those
				if( Sys_Milliseconds( ) - touchLastActive < 300 )
					break;
				if( e.motion.xrel || e.motion.yrel )
					in_kbmActive = qtrue;
				if( mouseActive )
				{
					if( !e.motion.xrel && !e.motion.yrel )
						break;
					Com_QueueEvent( in_eventTime, SE_MOUSE, e.motion.xrel, e.motion.yrel, 0, NULL );
				}
				break;

			case SDL_MOUSEBUTTONDOWN:
			case SDL_MOUSEBUTTONUP:
				{
					int b;
					if( in_touchDebug->integer > 1 )
						Com_Printf( "mouse button: which %u, button %d\n", (unsigned int)e.button.which, (int)e.button.button );
					if( e.button.which == SDL_TOUCH_MOUSEID || Sys_Milliseconds( ) - touchLastActive < 300 )
						break;
					in_kbmActive = qtrue;
					switch( e.button.button )
					{
						case SDL_BUTTON_LEFT:   b = K_MOUSE1;     break;
						case SDL_BUTTON_MIDDLE: b = K_MOUSE3;     break;
						case SDL_BUTTON_RIGHT:  b = K_MOUSE2;     break;
						case SDL_BUTTON_X1:     b = K_MOUSE4;     break;
						case SDL_BUTTON_X2:     b = K_MOUSE5;     break;
						default:                b = K_AUX1 + ( e.button.button - SDL_BUTTON_X2 + 1 ) % 16; break;
					}
					Com_QueueEvent( in_eventTime, SE_KEY, b,
						( e.type == SDL_MOUSEBUTTONDOWN ? qtrue : qfalse ), 0, NULL );
				}
				break;

			case SDL_MOUSEWHEEL:
				if( e.wheel.which != SDL_TOUCH_MOUSEID )
					in_kbmActive = qtrue;
				if( e.wheel.y > 0 )
				{
					Com_QueueEvent( in_eventTime, SE_KEY, K_MWHEELUP, qtrue, 0, NULL );
					Com_QueueEvent( in_eventTime, SE_KEY, K_MWHEELUP, qfalse, 0, NULL );
				}
				else if( e.wheel.y < 0 )
				{
					Com_QueueEvent( in_eventTime, SE_KEY, K_MWHEELDOWN, qtrue, 0, NULL );
					Com_QueueEvent( in_eventTime, SE_KEY, K_MWHEELDOWN, qfalse, 0, NULL );
				}
				break;

			case SDL_CONTROLLERDEVICEADDED:
			case SDL_CONTROLLERDEVICEREMOVED:
				IN_InitJoystick();
				break;

			case SDL_QUIT:
				Cbuf_ExecuteText(EXEC_NOW, "quit Closed window\n");
				break;

			case SDL_WINDOWEVENT:
				switch( e.window.event )
				{
					case SDL_WINDOWEVENT_RESIZED:
#ifdef __SWITCH__
						// docking: the renderer scales to it (GLimp_CheckDock)
						break;
#endif
						{
							int width, height;

							width = e.window.data1;
							height = e.window.data2;

							// ignore this event on fullscreen
							if( cls.glconfig.isFullscreen )
							{
								break;
							}

							// check if size actually changed
							if( cls.glconfig.vidWidth == width && cls.glconfig.vidHeight == height )
							{
								break;
							}

							Cvar_SetValue( "r_customwidth", width );
							Cvar_SetValue( "r_customheight", height );
							Cvar_Set( "r_mode", "-1" );

							// Wait until user stops dragging for 1 second, so
							// we aren't constantly recreating the GL context while
							// he tries to drag...
							vidRestartTime = Sys_Milliseconds( ) + 1000;
						}
						break;

					case SDL_WINDOWEVENT_MINIMIZED:    Cvar_SetValue( "com_minimized", 1 ); break;
					case SDL_WINDOWEVENT_RESTORED:
					case SDL_WINDOWEVENT_MAXIMIZED:    Cvar_SetValue( "com_minimized", 0 ); break;
					case SDL_WINDOWEVENT_FOCUS_LOST:   Cvar_SetValue( "com_unfocused", 1 ); break;
					case SDL_WINDOWEVENT_FOCUS_GAINED: Cvar_SetValue( "com_unfocused", 0 ); break;
				}
				break;

			default:
				break;
		}
	}
}

/*
===============
IN_ReadMotion

The latest samples of a motion sensor, newest first. hidGetSixAxisSensorStates
starts over whenever two samples in a row aren't numbered one apart. After a
controller misses some, that lasts until enough new ones have come in, and if
none do, the game hangs in it. This stops at whatever it can't use instead
===============
*/
static size_t IN_ReadMotion( HidSixAxisSensorHandle handle, HidSixAxisSensorState *states, size_t count )
{
	const HidSharedMemory *shared = hidGetSharedmemAddr( );
	const int entry = handle.player_number == HidNpadIdType_Handheld ? 8 : handle.player_number;
	const HidNpadInternalState *npad;
	const HidNpadSixAxisSensorLifo *lifo;
	const size_t room = ARRAY_LEN( lifo->storage );
	size_t total, tail, i;

	if ( !shared || entry > 8 ) {
		return 0;
	}
	npad = &shared->npad.entries[entry].internal_state;

	switch ( handle.npad_style_index ) {
		case 3: lifo = &npad->full_key_six_axis_sensor_lifo; break;
		case 4: lifo = &npad->handheld_six_axis_sensor_lifo; break;
		case 5: lifo = handle.device_idx ? &npad->joy_dual_right_six_axis_sensor_lifo
					: &npad->joy_dual_left_six_axis_sensor_lifo; break;
		default: return 0;
	}

	total = __atomic_load_n( &lifo->header.count, __ATOMIC_ACQUIRE );
	tail = __atomic_load_n( &lifo->header.tail, __ATOMIC_ACQUIRE );
	total = MIN( total, MIN( count, room - 1 ) );

	for ( i = 0; i < total; i++ ) {
		const HidSixAxisSensorStateAtomicStorage *from = &lifo->storage[( tail + room - i ) % room];
		const u64 number = __atomic_load_n( &from->sampling_number, __ATOMIC_ACQUIRE );

		states[i] = from->state;
		__atomic_thread_fence( __ATOMIC_ACQUIRE );
		// written over while it was being read, or already by newer ones
		if ( __atomic_load_n( &from->sampling_number, __ATOMIC_RELAXED ) != number
			|| ( i && states[i].sampling_number >= states[i - 1].sampling_number ) ) {
			break;
		}
	}
	return i;
}

/*
===============
IN_InitGyro
===============
*/
void IN_InitGyro( void )
{
  padInitializeDefault(&gyroPad);
  hidGetSixAxisSensorHandles(&sixAxisSensorHandles[0], 2, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyDual);
  hidGetSixAxisSensorHandles(&sixAxisSensorHandles[2], 1, HidNpadIdType_No1, HidNpadStyleTag_NpadFullKey);
  hidGetSixAxisSensorHandles(&sixAxisSensorHandles[3], 1, HidNpadIdType_Handheld, HidNpadStyleTag_NpadHandheld);
  hidStartSixAxisSensor(sixAxisSensorHandles[0]);
  hidStartSixAxisSensor(sixAxisSensorHandles[1]);
  hidStartSixAxisSensor(sixAxisSensorHandles[2]);
  hidStartSixAxisSensor(sixAxisSensorHandles[3]);
}


/*
===============
Laser pointer aiming

Gyro aiming works like holding a laser pointer: what counts is where its dot
on a wall moves, so twisting the wrist changes nothing. down is the direction
gravity pulls and aim is the direction the laser leaves the controller, both
in the sensor's own axes.
===============
*/

// which way gravity pulls, in the sensor's own axes
typedef struct {
  float down[3];
  qboolean have;
  float still; // how long the controller has been held still, in seconds
} gravity_t;

static gravity_t gyroGrav;    // for gyro aiming

// The gyro turns the estimate with the controller. The accelerometer can't tell
// gravity from your arm moving, so it is only really listened to once the
// controller has been still for a moment, and barely at all otherwise
static void IN_TrackGravity( const HidSixAxisSensorState *st, float dt, gravity_t *g )
{
  const float a[3] = { st->acceleration.x, st->acceleration.y, st->acceleration.z };
  const float amag = sqrtf( a[0] * a[0] + a[1] * a[1] + a[2] * a[2] );
  const float wx = st->angular_velocity.x * 6.2831853f * dt; // turns/s to radians
  const float wy = st->angular_velocity.y * 6.2831853f * dt;
  const float wz = st->angular_velocity.z * 6.2831853f * dt;
  float d[3], len, k = 0.0f;
  int i;

  if ( !g->have ) {
    if ( amag > 0.85f && amag < 1.15f ) {
      for ( i = 0; i < 3; i++ )
        g->down[i] = a[i] / amag;
      g->have = qtrue;
      g->still = 0.0f;
    }
    return;
  }

  // gravity stays put in the room, so seen from the controller it turns backwards
  d[0] = g->down[0] - ( wy * g->down[2] - wz * g->down[1] );
  d[1] = g->down[1] - ( wz * g->down[0] - wx * g->down[2] );
  d[2] = g->down[2] - ( wx * g->down[1] - wy * g->down[0] );

  // turning slower than about 10 degrees a second and reading 1G
  if ( sqrtf( wx * wx + wy * wy + wz * wz ) < 0.17f * dt && amag > 0.95f && amag < 1.05f )
    g->still += dt;
  else
    g->still = 0.0f;

  if ( g->still > 0.25f )
    k = dt / 0.3f;
  else if ( amag > 0.95f && amag < 1.05f )
    k = dt / 8.0f; // in case it is never held still

  if ( k > 0.0f ) {
    for ( i = 0; i < 3; i++ )
      d[i] += k * ( a[i] / amag - d[i] );
  }

  len = sqrtf( d[0] * d[0] + d[1] * d[1] + d[2] * d[2] );
  if ( len > 0.0001f ) {
    for ( i = 0; i < 3; i++ )
      g->down[i] = d[i] / len;
  }
}

// take the laser as level and straight out from the controller's sides (its x
// axis), which works for any grip. Rolled onto its side that says nothing, so
// flatten the way the triggers point instead
static qboolean IN_GyroTakeAim( const float down[3], float aim[3] )
{
  float len = sqrtf( down[1] * down[1] + down[2] * down[2] );

  if ( len >= 0.5f ) {
    aim[0] = 0.0f;
    aim[1] = -down[2] / len;
    aim[2] = down[1] / len;
  } else {
    // +y less whatever part of it is vertical
    len = sqrtf( 1.0f - down[1] * down[1] );
    aim[0] = -down[1] * down[0] / len;
    aim[1] = ( 1.0f - down[1] * down[1] ) / len;
    aim[2] = -down[1] * down[2] / len;
  }
  return qtrue;
}

// how fast the dot moves for a spin of w: positive yaw is left, positive pitch is up
static void IN_GyroLaserRates( const float w[3], const float down[3], const float aim[3], float *yaw, float *pitch )
{
  const float elevation = -( down[0] * aim[0] + down[1] * aim[1] + down[2] * aim[2] ); // its sine
  const float flat = 1.0f - elevation * elevation;
  // the level axis running across the laser, to the player's right
  const float rx = down[1] * aim[2] - down[2] * aim[1];
  const float ry = down[2] * aim[0] - down[0] * aim[2];
  const float rz = down[0] * aim[1] - down[1] * aim[0];
  const float rlen = sqrtf( rx * rx + ry * ry + rz * rz );

  // the spin about the vertical, less whatever only rolls the laser about itself
  *yaw = ( -( w[0] * down[0] + w[1] * down[1] + w[2] * down[2] )
         - elevation * ( w[0] * aim[0] + w[1] * aim[1] + w[2] * aim[2] ) ) / ( flat > 0.1f ? flat : 0.1f );
  *pitch = rlen > 0.3f ? ( w[0] * rx + w[1] * ry + w[2] * rz ) / rlen : 0.0f;
}

// A detached Joy-Con's "laser" leaves the end with the triggers, along its
// length, so twisting it can't move the dot. in_joycon_aim_angle tilts it for a
// wrist that twists around a slightly different line. Stood nearly upright that
// direction has no left or right, so it leaves out of the back instead
static void IN_JoyConAim( const float down[3], float aim[3] )
{
  const float a = Com_Clamp( -45.0f, 45.0f, in_joycon_aim_angle->value ) * 0.01745329f;
  const float tilt = fabsf( down[1] * cosf( a ) + down[2] * sinf( a ) );
  qboolean back = aim[2] == -1.0f;

  if ( tilt > 0.94f )      // 70 degrees from level
    back = qtrue;
  else if ( tilt < 0.87f ) // 60
    back = qfalse;

  aim[0] = 0.0f;
  aim[1] = back ? 0.0f : cosf( a );
  aim[2] = back ? -1.0f : sinf( a );
}

// how fast a detached Joy-Con's left-right axis is being tipped, in turns per
// second: twisting does that, pointing hardly does
static float IN_JoyConTwistRate( const float w[3], const float down[3] )
{
  const float len = sqrtf( down[1] * down[1] + down[2] * down[2] );

  return len > 0.5f ? fabsf( down[1] * w[2] - down[2] * w[1] ) / len : 0.0f;
}

/*
===============
Centre settling and gap filling

Two extras for a weak wireless connection, each with its own switch, and a
readout to see what they are doing (in_gyromouse_info).

Gap filling: the sensor also keeps a running total of how far it has turned. If
samples were missed or had to be made up, whatever that total has that adding up
the samples does not is put back.

Settling: with wii-style turning, a controller held still inside the dead middle
has its centre eased to where it is being held, so small errors don't pile up.
===============
*/
// MOTION-HELPERS-BEGIN
#define MOTION_GAP_SEC		0.02	// a sample this long covers missing ones
#define MOTION_MIN_FIX		0.002f	// turns; less than this is rounding
#define MOTION_MAX_FIX		0.25f	// more than this in a frame is a glitch
#define SETTLE_STILL_SEC	0.4f	// held still for this long first
#define SETTLE_TIME_SEC		1.0f	// then most of the way there in about this

static float gyroLastAngle[3];		// the running total at gyroLastSample
static u32   gyroLastAttr;

static struct {
	int   lost;			// samples that were gone before they were read
	int   gaps;			// samples that took much longer than usual
	int   interpolated;	// samples the system made up
	float recovered;	// degrees found by the running total
	float settled;		// degrees the centre has been moved
} motion;

static void IN_MotionStart( const HidSixAxisSensorState *st )
{
	gyroLastAngle[0] = st->angle.x;
	gyroLastAngle[1] = st->angle.y;
	gyroLastAngle[2] = st->angle.z;
	gyroLastAttr = st->attributes;
}

// sum is what the samples of this frame added up to, in turns. Returns qtrue
// with the rest of the turning in missing when the running total shows more
static qboolean IN_MotionMissing( const HidSixAxisSensorState *latest, const float sum[3],
		qboolean suspect, qboolean reconnected, float missing[3] )
{
	const float now[3] = { latest->angle.x, latest->angle.y, latest->angle.z };
	float size = 0.0f;
	int i;

	for ( i = 0; i < 3; i++ ) {
		missing[i] = ( now[i] - gyroLastAngle[i] ) - sum[i];
		size += missing[i] * missing[i];
	}
	size = sqrtf( size );

	// only when something went wrong, so a good connection is left alone
	return suspect && !reconnected && size > MOTION_MIN_FIX && size < MOTION_MAX_FIX;
}

// turn the gravity estimate by a rotation given in turns
static void IN_MotionTurnGravity( float down[3], const float turns[3] )
{
	const float total = sqrtf( turns[0] * turns[0] + turns[1] * turns[1] + turns[2] * turns[2] ) * 6.2831853f;
	const int steps = 1 + (int)( total / 0.02f );
	int s;

	for ( s = 0; s < steps; s++ ) {
		const float wx = turns[0] * 6.2831853f / steps;
		const float wy = turns[1] * 6.2831853f / steps;
		const float wz = turns[2] * 6.2831853f / steps;
		float d[3], len;

		d[0] = down[0] - ( wy * down[2] - wz * down[1] );
		d[1] = down[1] - ( wz * down[0] - wx * down[2] );
		d[2] = down[2] - ( wx * down[1] - wy * down[0] );
		len = sqrtf( d[0] * d[0] + d[1] * d[1] + d[2] * d[2] );
		if ( len < 0.0001f )
			return;
		down[0] = d[0] / len;
		down[1] = d[1] / len;
		down[2] = d[2] / len;
	}
}

// how much of the centre's offset is left after this frame: 1 leaves it alone.
// x and y are the pointer, 1 being the edge; inner is the dead middle's size
static float IN_MotionSettle( float x, float y, float innerX, float innerY, float still, float elapsed )
{
	const float a = x / innerX, b = y / innerY;

	if ( still < SETTLE_STILL_SEC || a * a + b * b > 1.0f )
		return 1.0f;
	return expf( -elapsed / SETTLE_TIME_SEC );
}
// MOTION-HELPERS-END

// Handheld, turning is turning the console about its own height. While it is upright
// that is also the vertical, as the laser has it, but with the screen facing up or
// down the vertical runs through the screen, and turning about it only spins the
// picture. So the closer to flat it is held, the more the console's own turn counts
// GYRO-HANDHELD-BEGIN
static float IN_GyroSmoothStep( float from, float to, float x )
{
  const float t = Com_Clamp( 0.0f, 1.0f, ( x - from ) / ( to - from ) );

  return t * t * ( 3.0f - 2.0f * t );
}

static float IN_GyroHandheldYaw( const float w[3], const float down[3], float laserYaw )
{
  float flat = IN_GyroSmoothStep( 0.6f, 0.95f, sqrtf( down[0] * down[0] + down[2] * down[2] ) );

  // stood on one end is not flat either
  flat *= 1.0f - IN_GyroSmoothStep( 0.85f, 0.97f, fabsf( down[0] ) );
  return laserYaw + flat * ( w[1] - laserYaw );
}
// GYRO-HANDHELD-END

#define WHEEL_PAUSE_MS	200		// no turning for this long after the weapon wheel
#define WHEEL_RAMP_MS	200		// then this long to get back up to speed

static qboolean wheelHad = qfalse;   // the weapon wheel had the gyro
static int wheelEnd = 0;             // and when it let go of it, 0 = a while ago

/*
===============
IN_ProcessGyro
===============
*/
void IN_ProcessGyro( void )
{
  HidSixAxisSensorState states[GYRO_SAMPLES];
  const HidSixAxisSensorState *latest = NULL;
  double yawAngle = 0.0, pitchAngle = 0.0, elapsed = 0.0;
  double elevAngle = 0.0; // how far the laser has tipped up, from gravity
  float yawCounts, pitchCounts;
  qboolean menu, pointing;
  const qboolean wheel = CL_WheelUsesGyro();
  qboolean paused = qfalse;
  float turnScale = 1.0f;
  u32 style;
  int handle = -1;
  size_t count, i;
  u64 newest = 0;
  float sum[3] = { 0.0f, 0.0f, 0.0f };   // turns, as the samples add up
  float missing[3];
  int processed = 0;
  qboolean suspect = qfalse, reconnected = qfalse;

  // player 1 is on the keyboard: this controller's motion is someone else's
  if( CL_Local_Current() == 1 && IN_NoPad() ) {
    gyroHaveLast = qfalse;
    cl_pointerX = cl_pointerY = 0.0f;
    return;
  }

  menu = ( clc.state == CA_DISCONNECTED || clc.state == CA_CINEMATIC || ( Key_GetCatcher( ) & KEYCATCH_UI ) );

  // wii-style turning and wii-style aiming both use the pointer. It stays put
  // while a menu is open in a match, so closing one doesn't move its centre
  pointing = in_gyromouse_mode->integer || Cvar_VariableIntegerValue( "in_gyromouse_freeaim" );

  if( !CL_GyroOn() || !pointing || clc.state != CA_ACTIVE ) {
    gyroPtrX = gyroPtrY = 0.0f;
    cl_pointerX = cl_pointerY = 0.0f;
  }

  if( wheel ) {
    wheelHad = qtrue;
  } else if( wheelHad ) {
    wheelHad = qfalse;
    wheelEnd = Sys_Milliseconds();
  }

  if( !CL_GyroOn() ) {
    wheelEnd = 0;
    gyroHaveLast = qfalse;
    cl_motionInfo[0][0] = cl_motionInfo[1][0] = '\0';
    return;
  }

  padUpdate(&gyroPad);
  style = padGetStyleSet(&gyroPad);

  if ( style & HidNpadStyleTag_NpadHandheld )
    handle = 3;
  else if ( style & HidNpadStyleTag_NpadFullKey )
    handle = 2;
  else if ( style & HidNpadStyleTag_NpadJoyDual ) {
    // prefer the right Joy-Con, fall back to the left one
    handle = ( padGetAttributes(&gyroPad) & HidNpadAttribute_IsRightConnected ) ? 1 : 0;
  }

  if ( handle < 0 ) {
    gyroHaveLast = qfalse;
    return;
  }

  count = IN_ReadMotion(sixAxisSensorHandles[handle], states, GYRO_SAMPLES);
  if ( count == 0 )
    return;

  for ( i = 0; i < count; i++ ) {
    if ( states[i].sampling_number >= newest ) {
      newest = states[i].sampling_number;
      latest = &states[i];
    }
  }

  // first reading, or a different controller or sensor: start from now
  // instead of replaying whatever the sensor had buffered
  if ( !gyroHaveLast || handle != gyroHandle || newest < gyroLastSample ) {
    gyroHaveLast = qtrue;
    gyroGrav.have = qfalse;
    gyroHaveAim = qfalse;
    gyroHandle = handle;
    gyroLastSample = newest;
    if ( latest )
      IN_MotionStart( latest );
    return;
  }

  if ( in_gyromouse_debug->integer && latest ) {
    Com_Printf("Gyroscope:        x=% .4f, y=% .4f, z=% .4f\n", latest->angular_velocity.x, latest->angular_velocity.y, latest->angular_velocity.z);
  }

  // add up every sample since the last frame, weighted by how long each lasted,
  // instead of using only the newest one
  for ( i = 0; i < count; i++ ) {
    // oldest first, as the gravity estimate has to follow along in order
    const HidSixAxisSensorState *st = &states[states[0].sampling_number > states[count - 1].sampling_number ? count - 1 - i : i];
    double dt;

    if ( st->sampling_number <= gyroLastSample )
      continue;

    dt = (double)st->delta_time * 1e-9;
    processed++;
    if ( dt > MOTION_GAP_SEC ) {
      motion.gaps++;
      suspect = qtrue;
    }
    if ( st->attributes & HidSixAxisSensorAttribute_IsInterpolated ) {
      motion.interpolated++;
      suspect = qtrue;
    }
    if ( ( st->attributes ^ gyroLastAttr ) & HidSixAxisSensorAttribute_IsConnected )
      reconnected = qtrue;
    if ( dt <= 0.0 || dt > 0.05 )
      dt = 0.005;

    float w[3], yawRate, pitchRate;
    float down[3];
    const qboolean hadDown = gyroGrav.have;

    VectorCopy( gyroGrav.down, down );
    IN_TrackGravity( st, (float)dt, &gyroGrav );

    w[0] = st->angular_velocity.x;
    w[1] = st->angular_velocity.y;
    w[2] = st->angular_velocity.z;

    yawRate = w[1];
    pitchRate = w[0];

    if ( gyroGrav.have && handle <= 1 ) {
      IN_JoyConAim( gyroGrav.down, gyroAim );
      IN_GyroLaserRates( w, gyroGrav.down, gyroAim, &yawRate, &pitchRate );
    } else if ( gyroGrav.have ) {
      // handheld and Pro Controller: where the laser leaves is taken again in
      // the menus, and if it ends up pointing nearly straight up or down
      if ( menu || !gyroHaveAim ||
           fabsf( gyroGrav.down[0] * gyroAim[0] + gyroGrav.down[1] * gyroAim[1] + gyroGrav.down[2] * gyroAim[2] ) > 0.9f )
        gyroHaveAim = IN_GyroTakeAim( gyroGrav.down, gyroAim );
      IN_GyroLaserRates( w, gyroGrav.down, gyroAim, &yawRate, &pitchRate );
      if ( handle == 3 )
        yawRate = IN_GyroHandheldYaw( w, gyroGrav.down, yawRate );
    }

    // the laser's height can be read off gravity, so the pointer doesn't have to
    // add up rotations for it, which would slowly move its centre
    if ( hadDown && gyroGrav.have ) {
      elevAngle += ( asinf( Com_Clamp( -1.0f, 1.0f, -DotProduct( gyroGrav.down, gyroAim ) ) )
                   - asinf( Com_Clamp( -1.0f, 1.0f, -DotProduct( down, gyroAim ) ) ) ) / 6.2831853f;
    }

    pitchAngle += pitchRate * dt;
    yawAngle += yawRate * dt;
    elapsed += dt;
    sum[0] += w[0] * dt;
    sum[1] += w[1] * dt;
    sum[2] += w[2] * dt;
  }

  // more went by than there were samples to read
  if ( latest && newest - gyroLastSample > (u64)processed ) {
    motion.lost += (int)( newest - gyroLastSample ) - processed;
    suspect = qtrue;
    // a long pause, such as loading: don't swing the view by what moved during it
    if ( newest - gyroLastSample > 100 )
      reconnected = qtrue;
  }

  gyroLastSample = newest;

  if ( elapsed <= 0.0 )
    return;

  // ignore the tiny drift a resting controller reports. Faster movement counts
  // in full, so the aim comes back to where it started
  {
    const double dead = in_gyromouse_deadzone->value;
    const double mag = sqrt( yawAngle * yawAngle + pitchAngle * pitchAngle ) / elapsed;

    if ( mag <= dead )
      yawAngle = pitchAngle = 0.0;
  }

  // put back what the samples missed, if the running total knows about it
  if ( latest && IN_MotionMissing( latest, sum, suspect, reconnected, missing ) ) {
    float yaw = missing[1], pitch = missing[0];

    motion.recovered += sqrtf( DotProduct( missing, missing ) ) * 360.0f;
    if ( in_gyromouse_gapfill->integer ) {
      if ( gyroGrav.have ) {
        const float before = asinf( Com_Clamp( -1.0f, 1.0f, -DotProduct( gyroGrav.down, gyroAim ) ) );

        IN_GyroLaserRates( missing, gyroGrav.down, gyroAim, &yaw, &pitch );
        if ( handle == 3 )
          yaw = IN_GyroHandheldYaw( missing, gyroGrav.down, yaw );
        IN_MotionTurnGravity( gyroGrav.down, missing );
        elevAngle += ( asinf( Com_Clamp( -1.0f, 1.0f, -DotProduct( gyroGrav.down, gyroAim ) ) ) - before ) / 6.2831853f;
      }
      yawAngle += yaw;
      pitchAngle += pitch;
    }
  }
  if ( latest )
    IN_MotionStart( latest );

  // positive yaw is left and positive pitch is up, the wheel's x and y are not
  if( wheel ) {
    CL_WeaponWheelGyro( (float)( -yawAngle * 360.0 ), (float)( -pitchAngle * 360.0 ) );
  }

  // angle is in turns; the speed cvars are per frame at 60fps, so the feel
  // matches what it was but no longer depends on the frame rate
  if( CL_GyroOn() && pointing && clc.state == CA_ACTIVE ) {
    const float edge = Com_Clamp( 5.0f, 90.0f, in_gyromouse_edge->value ) / 360.0f;
    const float yawSign = in_gyromouse_yaw->value < 0.0f ? -1.0f : 1.0f;   // keeps the invert settings
    const float pitchSign = in_gyromouse_pitch->value < 0.0f ? -1.0f : 1.0f;

    gyroPtrX += (float)yawAngle * yawSign;
    gyroPtrY += (float)( gyroGrav.have ? elevAngle : pitchAngle ) * pitchSign;
    // like a laser dot it can leave the screen, and comes back where you point
    gyroPtrX = Com_Clamp( -0.25f, 0.25f, gyroPtrX );
    gyroPtrY = Com_Clamp( -0.25f, 0.25f, gyroPtrY );

    // how far out the pointer is, 1 being the edge
    cl_pointerX = gyroPtrX * in_gyromouse_turnsens_yaw->value / edge;
    cl_pointerY = gyroPtrY * in_gyromouse_turnsens_pitch->value / edge;

    // nothing turns inside the dead middle, so moving the centre there is unseen.
    // Not with wii-style aiming, where holding off the middle is aiming
    if ( in_gyromouse_settle->integer && in_gyromouse_mode->integer && !menu
         && !Cvar_VariableIntegerValue( "in_gyromouse_freeaim" ) && gyroGrav.have ) {
      const float keep = IN_MotionSettle( cl_pointerX, cl_pointerY,
          Com_Clamp( 0.1f, 90.0f, in_gyromouse_inner_yaw->value ) / 100.0f,
          Com_Clamp( 0.1f, 90.0f, in_gyromouse_inner_pitch->value ) / 100.0f,
          gyroGrav.still, (float)elapsed );

      motion.settled += sqrtf( gyroPtrX * gyroPtrX + gyroPtrY * gyroPtrY ) * ( 1.0f - keep ) * 360.0f;
      gyroPtrX *= keep;
      gyroPtrY *= keep;
      cl_pointerX *= keep;
      cl_pointerY *= keep;
    }
  }

  if ( in_gyromouse_info->integer ) {
    Com_sprintf( cl_motionInfo[0], sizeof( cl_motionInfo[0] ), "gyro: lost %d  gaps %d  made up %d  %s %.1f deg",
        motion.lost, motion.gaps, motion.interpolated,
        in_gyromouse_gapfill->integer ? "recovered" : "recoverable", motion.recovered );
    Com_sprintf( cl_motionInfo[1], sizeof( cl_motionInfo[1] ), "center off %.1f, %.1f deg  settled %.1f deg",
        gyroPtrX * 360.0f, gyroPtrY * 360.0f, motion.settled );
  } else {
    cl_motionInfo[0][0] = cl_motionInfo[1][0] = '\0';
  }

  // with wii-style turning, the view holds still for a moment after the wheel,
  // to give your hand time to come back, then turning speeds back up
  if( wheelEnd && !wheel ) {
    const int since = Sys_Milliseconds() - wheelEnd;

    if( menu || !in_gyromouse_mode->integer || since >= WHEEL_PAUSE_MS + WHEEL_RAMP_MS )
      wheelEnd = 0;
    else if( since < WHEEL_PAUSE_MS )
      paused = qtrue;
    else
      turnScale = (float)( since - WHEEL_PAUSE_MS ) / WHEEL_RAMP_MS;
  }

  if( menu ) {
    pitchCounts = (float)( pitchAngle * GYRO_REFERENCE_FPS ) * in_gyromouse_pitch_ui->value;
    yawCounts = (float)( yawAngle * GYRO_REFERENCE_FPS ) * in_gyromouse_yaw_ui->value;

    // menus only take whole mouse counts, so carry the remainder over
    gyroUiX += yawCounts;
    gyroUiY += pitchCounts;
    {
      int dx = (int)gyroUiX;
      int dy = (int)gyroUiY;

      gyroUiX -= dx;
      gyroUiY -= dy;
      if ( ( dx || dy ) && !touchHeld )
        Com_QueueEvent( in_eventTime, SE_MOUSE, dx, dy, 0, NULL );
    }
  } else if ( wheel || paused ) {
    // the view stays where it is
  } else if ( clc.state == CA_ACTIVE && ( in_gyromouse_mode->integer || cl_pointerActive ) ) {
    // pointer style: with wii-style turning the view turns faster the closer the
    // pointer gets to the edge of the screen. With wii-style aiming the crosshair
    // moves instead of the view
    if ( in_gyromouse_mode->integer ) {
      // the dead middle and the edge are ovals. The edge is as wide and tall as
      // the yaw and pitch sensitivity make it, the middle as the dead zones do
      const float innerYaw = Com_Clamp( 0.1f, 90.0f, in_gyromouse_inner_yaw->value ) / 100.0f;
      const float innerPitch = Com_Clamp( 0.1f, 90.0f, in_gyromouse_inner_pitch->value ) / 100.0f;
      const float x = cl_pointerX;
      const float y = cl_pointerY;
      const float r = sqrtf( x * x + y * y );
      float turn[2] = { 0.0f, 0.0f };

      if ( r > 0.0f ) {
        // how far the dead middle reaches in the direction of the pointer
        const float a = x / ( r * innerYaw ), b = y / ( r * innerPitch );
        const float inner = 1.0f / sqrtf( a * a + b * b );

        if ( r > inner ) {
          const float t = ( Com_Clamp( 0.0f, 1.0f, r ) - inner ) / ( 1.0f - inner );
          float scale = t * t * (float)elapsed / r; // turns the way the pointer is

          // zoomed in, use the zoom turn speed instead of the slowing by the
          // zoom itself that CL_MouseMove gives all turning
          if ( cl.cgameSensitivity > 0.001f && cl.cgameSensitivity < 0.999f ) {
            scale *= Com_Clamp( 0.0f, 1.0f, in_gyromouse_zoomscale->value ) / cl.cgameSensitivity;
          }

          turn[0] = x * scale * in_gyromouse_turnspeed_yaw->value;
          turn[1] = y * scale * in_gyromouse_turnspeed_pitch->value;
        }
      }

      // right and down are positive here; the view turns left with positive yaw
      cl_gyroTurnYaw -= turn[0] * turnScale;
      cl_gyroTurnPitch += turn[1] * turnScale;

      // without wii-style aiming the gyro also aims as usual, so small wrist
      // movements move the view and turning it further keeps you turning
      if ( !Cvar_VariableIntegerValue( "in_gyromouse_freeaim" ) ) {
        pitchCounts = (float)( pitchAngle * GYRO_REFERENCE_FPS ) * in_gyromouse_pitch->value;
        yawCounts = (float)( yawAngle * GYRO_REFERENCE_FPS ) * in_gyromouse_yaw->value;
        // pitch the same way as the turning, whichever way the mouse pitch is set
        if ( Cvar_VariableValue( "m_pitch" ) < 0.0f ) {
          pitchCounts = -pitchCounts;
        }
        cl_gyroX += yawCounts;
        cl_gyroY += pitchCounts;
      }
    }
  } else if ( clc.state == CA_ACTIVE ) {
    pitchCounts = (float)( pitchAngle * GYRO_REFERENCE_FPS ) * in_gyromouse_pitch->value;
    yawCounts = (float)( yawAngle * GYRO_REFERENCE_FPS ) * in_gyromouse_yaw->value;

    // in game it goes in as fractions of a mouse count, straight to the view
    cl_gyroX += yawCounts;
    cl_gyroY += pitchCounts;
  }
}

/*
===============
Joy-Con motion gestures

Flicks and wrist twists of each detached Joy-Con are sent as keys (LJC_* and
RJC_*), so they can be bound to anything. A flick taps its key; a twist holds
its key for as long as the controller stays twisted past in_twist_angle.
===============
*/
enum {
	GESTURE_FLICK_UP, GESTURE_FLICK_DOWN, GESTURE_FLICK_LEFT, GESTURE_FLICK_RIGHT,
	GESTURE_TWIST_LEFT, GESTURE_TWIST_RIGHT, GESTURE_COUNT
};

#define GESTURE_SAMPLES   16
#define FLICK_TAP_MS      100
#define FLICK_LOCK_SEC    0.4

typedef struct {
	qboolean haveLast;
	u64 lastSample;
	gravity_t grav;
	float aim[3];
	double clock;           // sensor time in seconds
	double lockUntil;       // no new flick before this
	int releaseAt[4];       // when a tapped flick key lets go, 0 = not held
	int twist;              // -1 left, 0 none, 1 right
} gestureState_t;

static gestureState_t gestures[2];  // 0 = left Joy-Con, 1 = right

static void IN_GestureKey( int hand, int gesture, qboolean down )
{
	Com_QueueEvent( in_eventTime, SE_KEY, K_LJC_FLICK_UP + hand * GESTURE_COUNT + gesture, down, 0, NULL );
}

static void IN_GestureReset( int hand )
{
	gestureState_t *gs = &gestures[hand];
	int i;

	for ( i = 0; i < 4; i++ ) {
		if ( gs->releaseAt[i] ) {
			IN_GestureKey( hand, i, qfalse );
			gs->releaseAt[i] = 0;
		}
	}
	if ( gs->twist ) {
		IN_GestureKey( hand, gs->twist < 0 ? GESTURE_TWIST_LEFT : GESTURE_TWIST_RIGHT, qfalse );
		gs->twist = 0;
	}
	gs->haveLast = qfalse;
	gs->grav.have = qfalse;
}

// degrees of twist that count, after the sensitivity setting
static float IN_TwistLimit( int hand )
{
	return fabsf( in_twist_angle->value ) / Com_Clamp( 0.7f, 2.0f, in_twist_sens[hand]->value );
}

static void IN_ProcessGestures( void )
{
	HidSixAxisSensorState states[GESTURE_SAMPLES];
	const int now = Sys_Milliseconds( );
	qboolean dual;
	u32 attrs;
	int hand;

	static int lastTurnTime = 0;
	float turnSec = ( now - lastTurnTime ) * 0.001f;

	if ( turnSec < 0.0f || turnSec > 0.1f )
		turnSec = 0.0f;
	lastTurnTime = now;

	if ( IN_NoPad( ) ) {
		IN_GestureReset( 0 );
		IN_GestureReset( 1 );
		return;
	}

	padUpdate( &gyroPad );
	dual = ( padGetStyleSet( &gyroPad ) & HidNpadStyleTag_NpadJoyDual ) != 0;
	attrs = padGetAttributes( &gyroPad );

	for ( hand = 0; hand < 2; hand++ ) {
		gestureState_t *gs = &gestures[hand];
		const float flickSpeed = ( hand ? in_flick_speed_right : in_flick_speed_left )->value / 360.0f;   // turns per second
		const qboolean connected = dual && ( attrs & ( hand ? HidNpadAttribute_IsRightConnected : HidNpadAttribute_IsLeftConnected ) );
		const qboolean twistOn = in_twist_angle->value != 0.0f;                              // the keys
		const qboolean twistTurns = ( hand ? in_twist_right : in_twist_left )->integer != 0; // and turning
		size_t count, i;
		u64 newest = 0;
		int newTwist = 0;
		int g;
		float twistDeg = 0.0f;

		for ( g = 0; g < 4; g++ ) {
			if ( gs->releaseAt[g] && now >= gs->releaseAt[g] ) {
				IN_GestureKey( hand, g, qfalse );
				gs->releaseAt[g] = 0;
			}
		}

		if ( !connected ) {
			IN_GestureReset( hand );
			continue;
		}

		count = IN_ReadMotion( sixAxisSensorHandles[hand], states, GESTURE_SAMPLES );
		if ( count == 0 )
			continue;

		for ( i = 0; i < count; i++ ) {
			if ( states[i].sampling_number > newest )
				newest = states[i].sampling_number;
		}

		// first reading: start from now instead of replaying what was buffered
		if ( !gs->haveLast || newest < gs->lastSample ) {
			gs->haveLast = qtrue;
			gs->lastSample = newest;
			gs->grav.have = qfalse;
			continue;
		}

		for ( i = 0; i < count; i++ ) {
			const HidSixAxisSensorState *st = &states[states[0].sampling_number > states[count - 1].sampling_number ? count - 1 - i : i];
			const float omega[3] = { st->angular_velocity.x, st->angular_velocity.y, st->angular_velocity.z };
			float yawRate, pitchRate, ap, ay2, roll;
			double dt;

			if ( st->sampling_number <= gs->lastSample )
				continue;

			dt = (double)st->delta_time * 1e-9;
			if ( dt <= 0.0 || dt > 0.05 )
				dt = 0.005;
			gs->clock += dt;

			IN_TrackGravity( st, (float)dt, &gs->grav );

			// same directions as gyro aiming: positive pitch is up, positive yaw is left
			yawRate = pitchRate = roll = 0.0f;
			if ( gs->grav.have ) {
				IN_JoyConAim( gs->grav.down, gs->aim );
				IN_GyroLaserRates( omega, gs->grav.down, gs->aim, &yawRate, &pitchRate );
				roll = IN_JoyConTwistRate( omega, gs->grav.down );
			}
			ap = fabsf( pitchRate );
			ay2 = fabsf( yawRate );

			// while the wrist is twisting, and just after, nothing is a flick
			if ( roll > 0.4f * flickSpeed && roll > ( ap > ay2 ? ap : ay2 )
				&& gs->lockUntil < gs->clock + 0.25 )
				gs->lockUntil = gs->clock + 0.25;

			if ( gs->clock >= gs->lockUntil ) {
				g = -1;
				if ( ap >= flickSpeed && ap >= ay2 )
					g = pitchRate > 0.0f ? GESTURE_FLICK_UP : GESTURE_FLICK_DOWN;
				else if ( ay2 >= flickSpeed )
					g = yawRate > 0.0f ? GESTURE_FLICK_LEFT : GESTURE_FLICK_RIGHT;

				// a fast twist of the wrist is not a flick
				if ( g >= 0 && roll > ( ap > ay2 ? ap : ay2 ) )
					g = -1;

				// nor is one that is picking on the weapon wheel
				if ( g >= 0 && CL_WheelUsesGyro() ) {
					gs->lockUntil = gs->clock + FLICK_LOCK_SEC;
					g = -1;
				}

				if ( g >= 0 ) {
					if ( !gs->releaseAt[g] ) {
						IN_GestureKey( hand, g, qtrue );
						gs->releaseAt[g] = now + FLICK_TAP_MS;
					}
					gs->lockUntil = gs->clock + FLICK_LOCK_SEC;
				}
			} else if ( ap >= flickSpeed || ay2 >= flickSpeed ) {
				// still swinging: stay locked until it settles
				gs->lockUntil = gs->clock + FLICK_LOCK_SEC;
			}
		}

		gs->lastSample = newest;

		// twist: how far the Joy-Con's left-right axis is tipped from level,
		// which works however it is held
		if ( twistOn && gs->grav.have ) {
			const float limit = IN_TwistLimit( hand );
			const float release = limit - ( limit * 0.5f < 5.0f ? limit * 0.5f : 5.0f );
			// positive = twisted right; negative in_twist_angle flips it
			float deg = atan2f( gs->grav.down[0], sqrtf( gs->grav.down[1] * gs->grav.down[1] + gs->grav.down[2] * gs->grav.down[2] ) ) * 57.29578f;

			// the resting wrist is already a little twisted: move the centre
			// that way (mirrored for the left hand)
			deg += hand ? in_twist_offset[1]->value : -in_twist_offset[0]->value;

			if ( in_twist_angle->value < 0.0f )
				deg = -deg;
			twistDeg = deg;

			if ( in_twist_debug->integer )
				Com_Printf( "twist %s: % .1f\n", hand ? "right" : "left", deg );

			if ( deg > limit || ( gs->twist > 0 && deg > release ) )
				newTwist = 1;
			else if ( deg < -limit || ( gs->twist < 0 && deg < -release ) )
				newTwist = -1;
		}

		// twist aiming: while twisted past the angle (and gyro aiming is on),
		// the view keeps turning, faster the further you twist
		if ( gs->twist && twistTurns && CL_GyroOn() && !CL_WheelUsesGyro() && clc.state == CA_ACTIVE
			&& !( Key_GetCatcher( ) & ( KEYCATCH_UI | KEYCATCH_CONSOLE ) )
			&& hand == ( ( attrs & HidNpadAttribute_IsRightConnected ) ? 1 : 0 ) ) {
			const float limit = IN_TwistLimit( hand );
			float over = fabsf( twistDeg ) - limit;
			float speed;

			if ( over < 0.0f )
				over = 0.0f;
			speed = in_twist_speed->value * ( 1.0f + ( over > 3.0f * limit ? 3.0f : over / limit ) );
			if ( twistDeg > 0.0f )
				cl_gyroTurnYaw -= speed * turnSec;
			else
				cl_gyroTurnYaw += speed * turnSec;
		}

		if ( newTwist != gs->twist ) {
			if ( gs->twist )
				IN_GestureKey( hand, gs->twist < 0 ? GESTURE_TWIST_LEFT : GESTURE_TWIST_RIGHT, qfalse );
			if ( newTwist )
				IN_GestureKey( hand, newTwist < 0 ? GESTURE_TWIST_LEFT : GESTURE_TWIST_RIGHT, qtrue );
			gs->twist = newTwist;
		}
	}
}

static void IN_GyroRecenter_f( void )
{
	gyroPtrX = gyroPtrY = 0.0f;
	cl_pointerX = cl_pointerY = 0.0f;
	gyroHaveAim = qfalse; // and take the laser again from how it is held now
	memset( &motion, 0, sizeof( motion ) ); // count afresh for testing
}

/*
===============
IN_ShutdownGyro
===============
*/
void IN_ShutdownGyro( void )
{
  hidStopSixAxisSensor(sixAxisSensorHandles[0]);
  hidStopSixAxisSensor(sixAxisSensorHandles[1]);
  hidStopSixAxisSensor(sixAxisSensorHandles[2]);
  hidStopSixAxisSensor(sixAxisSensorHandles[3]);
  for ( int i = 1; i < SPLIT_PADS; i++ ) {
    hidStopSixAxisSensor( splitSensors[i][0] );
    hidStopSixAxisSensor( splitSensors[i][1] );
  }
}

/*
===============
Joy-Con pointer

With both Joy-Cons detached, waving the right one around moves the menu cursor
like a Wii remote. It goes by how fast the controller is turning, so the cursor
moves while you turn it and stays put when you stop (the Joy-Con has no sensor
bar to find an absolute position from). Like gyro aiming it works as a laser
pointer, so it goes where you point however the Joy-Con is tilted.
===============
*/
#define POINTER_SAMPLES 16

static cvar_t *in_pointer = NULL;          // 1 = right Joy-Con moves the menu cursor
static cvar_t *in_pointer_yaw = NULL;      // menu cursor units per full turn, negative inverts
static cvar_t *in_pointer_pitch = NULL;    // menu cursor units per full turn, negative inverts
static cvar_t *in_pointer_deadzone = NULL; // slowest turn that counts, in turns per second
static qboolean pointerCmdAdded = qfalse;

// what each controller's pointer is working from
static struct {
	qboolean haveLast;
	qboolean pro; // which sensor: a Pro Controller's or a right Joy-Con's
	u64 lastSample;
	gravity_t grav;
	float aim[3];
	float remX, remY;
} pointers[SPLIT_PADS];

static void IN_TogglePointer_f( void )
{
	if ( in_pointer->integer ) {
		Cvar_Set( "in_pointer", "0" );
		Com_Printf( "joy-con pointer disabled\n" );
	} else {
		Cvar_Set( "in_pointer", "1" );
		Com_Printf( "joy-con pointer enabled\n" );
	}
}

// how far a controller's pointer has moved since last time, in menu units
static qboolean IN_PadPointer( int pad, int *dx, int *dy )
{
	HidSixAxisSensorState states[POINTER_SAMPLES];
	HidSixAxisSensorHandle handle;
	double yawTurns = 0.0, pitchTurns = 0.0, elapsed = 0.0;
	size_t count, i;
	u64 newest = 0;
	u32 style;
	qboolean pro;

	padUpdate( &splitPads[pad] );
	style = padGetStyleSet( &splitPads[pad] );
	pro = ( style & HidNpadStyleTag_NpadFullKey ) != 0;
	if ( pro ) {
		handle = pad ? splitSensors[pad][1] : sixAxisSensorHandles[2];
	} else if ( ( style & HidNpadStyleTag_NpadJoyDual )
		&& ( padGetAttributes( &splitPads[pad] ) & HidNpadAttribute_IsRightConnected ) ) {
		handle = pad ? splitSensors[pad][0] : sixAxisSensorHandles[1];
	} else {
		pointers[pad].haveLast = qfalse;
		return qfalse;
	}

	count = IN_ReadMotion( handle, states, POINTER_SAMPLES );
	if ( count == 0 ) {
		return qfalse;
	}

	for ( i = 0; i < count; i++ ) {
		if ( states[i].sampling_number > newest ) {
			newest = states[i].sampling_number;
		}
	}

	// first reading: start from now instead of replaying whatever was buffered
	if ( !pointers[pad].haveLast || pro != pointers[pad].pro || newest < pointers[pad].lastSample ) {
		pointers[pad].haveLast = qtrue;
		pointers[pad].pro = pro;
		pointers[pad].grav.have = qfalse;
		pointers[pad].aim[0] = pointers[pad].aim[2] = 0.0f;
		pointers[pad].aim[1] = 1.0f;
		pointers[pad].remX = pointers[pad].remY = 0.0f;
		pointers[pad].lastSample = newest;
		return qfalse;
	}

	for ( i = 0; i < count; i++ ) {
		const HidSixAxisSensorState *st = &states[states[0].sampling_number > states[count - 1].sampling_number ? count - 1 - i : i];
		float omega[3], yawRate, pitchRate;
		double dt;

		if ( st->sampling_number <= pointers[pad].lastSample ) {
			continue;
		}

		dt = (double)st->delta_time * 1e-9;
		if ( dt <= 0.0 || dt > 0.05 ) {
			dt = 0.005;
		}

		IN_TrackGravity( st, (float)dt, &pointers[pad].grav );
		if ( !pointers[pad].grav.have ) {
			continue;
		}

		omega[0] = st->angular_velocity.x;
		omega[1] = st->angular_velocity.y;
		omega[2] = st->angular_velocity.z;

		if ( pro ) {
			IN_GyroTakeAim( pointers[pad].grav.down, pointers[pad].aim );
		} else {
			IN_JoyConAim( pointers[pad].grav.down, pointers[pad].aim );
		}
		IN_GyroLaserRates( omega, pointers[pad].grav.down, pointers[pad].aim, &yawRate, &pitchRate );
		yawTurns += yawRate * dt;
		pitchTurns += pitchRate * dt;
		elapsed += dt;
	}

	pointers[pad].lastSample = newest;

	if ( elapsed <= 0.0 ) {
		return qfalse;
	}

	// ignore slow drift
	{
		const double mag = sqrt( yawTurns * yawTurns + pitchTurns * pitchTurns ) / elapsed;

		if ( mag <= in_pointer_deadzone->value ) {
			yawTurns = pitchTurns = 0.0;
		}
	}

	if ( in_gyromouse_debug->integer ) {
		Com_Printf( "Pointer %i: up=% .2f % .2f % .2f  yaw=% .4f pitch=% .4f turns\n", pad + 1,
			pointers[pad].grav.down[0], pointers[pad].grav.down[1], pointers[pad].grav.down[2],
			yawTurns, pitchTurns );
	}

	// turning left or tipping the end up moves the cursor left or up
	pointers[pad].remX -= (float)( yawTurns * in_pointer_yaw->value );
	pointers[pad].remY -= (float)( pitchTurns * in_pointer_pitch->value );

	// the menu takes whole counts, so carry the remainder over
	*dx = (int)pointers[pad].remX;
	*dy = (int)pointers[pad].remY;
	pointers[pad].remX -= *dx;
	pointers[pad].remY -= *dy;

	return *dx || *dy;
}

static void IN_ProcessPointer( void )
{
	const int catcher = Key_GetCatcher( );
	const qboolean shared = CL_Cursor_Handles( );
	int pad;

	for ( pad = 0; pad < SPLIT_PADS; pad++ ) {
		const int player = CL_Split_PadPlayer( pad );
		qboolean on;
		int dx, dy;

		// in a match, only for their own pause menu
		if ( player > 1 && CL_Local_Shared( ) ) {
			if ( !CL_Pause_IsOpen( player ) || !CL_Split_Pointer( player ) || !splitPadsReady ) {
				pointers[pad].haveLast = qfalse;
			} else if ( IN_PadPointer( pad, &dx, &dy ) ) {
				CL_Pause_Move( player, dx, dy );
			}
			continue;
		}

		// with cursors of their own, each player's pointer goes by their own
		// setting. Otherwise only controller 1 moves the menu's cursor
		if ( shared ) {
			on = player && CL_Split_Pointer( player );
		} else {
			on = pad == 0 && in_pointer && in_pointer->integer
				&& ( catcher & KEYCATCH_UI ) && !( catcher & KEYCATCH_CONSOLE );
		}

		if ( !on || !splitPadsReady ) {
			pointers[pad].haveLast = qfalse;
			continue;
		}
		if ( !IN_PadPointer( pad, &dx, &dy ) ) {
			continue;
		}

		if ( !shared ) {
			if ( !touchHeld ) {
				Com_QueueEvent( in_eventTime, SE_MOUSE, dx, dy, 0, NULL );
			}
		} else if ( !( touchHeld && player == 1 ) ) {
			CL_Cursor_Move( player, dx, dy );
		}
	}
}

/*
===============
IN_LocalPad

What the controller of one of players 2 to 4 is doing, for their turn
===============
*/
qboolean IN_LocalPad( int pad, inPad_t *out )
{
	HidAnalogStickState left, right;
	u64 held;
	int i;

	Com_Memset( out, 0, sizeof( *out ) );
	if ( !splitPadsReady || pad < 0 || pad >= SPLIT_PADS )
		return qfalse;
	if ( CL_Away( ) )
		return padNames[pad] != NULL;	// still there, doing nothing
	padUpdate( &splitPads[pad] );
	if ( !padIsConnected( &splitPads[pad] ) )
		return qfalse;
	held = padGetButtons( &splitPads[pad] );

	// the same key numbers as controller 1's buttons
	for ( i = 0; i < SDL_CONTROLLER_BUTTON_MAX && out->numKeys < LOCAL_PAD_KEYS; i++ ) {
		if ( held & extraPadButtons[i] )
			out->keys[out->numKeys++] = K_PAD0_A + i;
	}
	for ( i = 0; i < ARRAY_LEN( sideButtons ) && out->numKeys < LOCAL_PAD_KEYS; i++ ) {
		if ( held & sideButtons[i].mask )
			out->keys[out->numKeys++] = sideButtons[i].key;
	}

	// libnx has up positive, the game has down
	left = padGetStickPos( &splitPads[pad], 0 );
	right = padGetStickPos( &splitPads[pad], 1 );
	IN_ProcessLeftStick( left.x, -left.y, &out->move[0], &out->move[1] );
	for ( i = 0; i < 2; i++ ) {
		const int raw = i ? -right.y : right.x;
		const float dead = in_joystickThreshold->value;
		float f = ( abs( raw ) / 32767.0f - dead ) / ( 1.0f - dead );

		f = Com_Clamp( 0.0f, 1.0f, f );
		out->look[i] = (int)( 32767 * ( raw < 0 ? -f : f ) );
	}
	out->triggers[0] = ( held & HidNpadButton_ZL ) ? 32767 : 0;
	out->triggers[1] = ( held & HidNpadButton_ZR ) ? 32767 : 0;
	return qtrue;
}

// their gyro, through the same code as player 1's
void IN_LocalGyro( int pad )
{
	HidSixAxisSensorHandle handles[4];
	PadState own;

	if ( !splitPadsReady || pad < 0 || pad >= SPLIT_PADS )
		return;
	// controller 1's is what that code already looks at
	if ( pad == 0 ) {
		IN_ProcessGyro( );
		return;
	}

	own = gyroPad;
	Com_Memcpy( handles, sixAxisSensorHandles, sizeof( handles ) );
	gyroPad = splitPads[pad];
	sixAxisSensorHandles[0] = splitSensors[pad][2];
	sixAxisSensorHandles[1] = splitSensors[pad][0];
	sixAxisSensorHandles[2] = splitSensors[pad][1];
	IN_ProcessGyro( );
	gyroPad = own;
	Com_Memcpy( sixAxisSensorHandles, handles, sizeof( handles ) );
}

// what here is each local player's own, to swap for theirs
const clState_t *IN_Gyro_State( int *count )
{
#define STATE( x ) { (void *)&x, sizeof( x ) }
	static const clState_t state[] = {
		STATE( gyroPtrX ), STATE( gyroPtrY ), STATE( gyroLastSample ), STATE( gyroHaveLast ),
		STATE( gyroHandle ), STATE( gyroAim ), STATE( gyroHaveAim ), STATE( gyroUiX ), STATE( gyroUiY ),
		STATE( gyroGrav ), STATE( gyroLastAngle ), STATE( gyroLastAttr ), STATE( motion ),
		STATE( wheelHad ), STATE( wheelEnd ), STATE( in_kbmActive ),
	};
#undef STATE
	*count = ARRAY_LEN( state );
	return state;
}

/*
===============
IN_Frame
===============
*/
static void IN_ProcessSideButtons( void )
{
	static u64 held;
	u64 now, down, up;
	int i;

	padUpdate( &sidePad );
	now = ( IN_NoPad( ) ? 0 : padGetButtons( &sidePad ) ) | extraPads.buttons;
	down = now & ~held;
	up = held & ~now;
	held = now;

	if ( down || up )
		in_kbmActive = qfalse;

	for ( i = 0; i < ARRAY_LEN( sideButtons ); i++ )
	{
		if ( down & sideButtons[i].mask )
			Com_QueueEvent( in_eventTime, SE_KEY, sideButtons[i].key, qtrue, 0, NULL );
		if ( up & sideButtons[i].mask )
			Com_QueueEvent( in_eventTime, SE_KEY, sideButtons[i].key, qfalse, 0, NULL );
	}
}

/*
===============
IN_Away

While the game runs behind the HOME menu or the keyboard: lets go of everything and
reads nothing. SDL isn't asked either, as a controller that seems to have changed makes
it show the screen for connecting them
===============
*/
static qboolean IN_Away( void )
{
	static qboolean was = qfalse;
	const qboolean now = CL_AwayFrame( ) != AWAY_NOT;
	int i;

	if ( now && !was ) {
		IN_StopRumble( );
		Key_ClearStates( );
		Com_Memset( &stick_state, 0, sizeof( stick_state ) );
		for ( i = 0; i < MAX_JOYSTICK_AXIS; i++ ) {
			Com_QueueEvent( in_eventTime, SE_JOYSTICK_AXIS, i, 0, 0, NULL );
		}
		if ( touchFireRelease ) {
			touchFireRelease = 0;
			Cmd_ExecuteString( "-attack" );
		}
		cl_gyroX = cl_gyroY = 0.0f;
		cl_gyroTurnYaw = cl_gyroTurnPitch = 0.0f;
	} else if ( was && !now ) {
		gyroHaveLast = qfalse;
		IN_KeyboardClosed( );
	}
	was = now;
	return now;
}

/*
===============
IN_DropTwistBinds

Twisting now turns you by itself, so remove the old default binds of the twist
keys to +left/+right (once; anything else you bound stays).
===============
*/
static void IN_DropTwistBinds( void )
{
	static const struct { const char *key; const char *cmd; } old[] = {
		{ "RJC_TWIST_LEFT", "+left" },
		{ "RJC_TWIST_RIGHT", "+right" },
	};
	cvar_t *done = Cvar_Get( "nx_twistbinds", "0", CVAR_ARCHIVE | CVAR_NORESTART );
	int i;

	if ( done->integer )
		return;

	for ( i = 0; i < ARRAY_LEN( old ); i++ ) {
		const int k = Key_StringToKeynum( (char *)old[i].key );
		const char *bound = Key_GetBinding( k );

		if ( k >= 0 && bound && !Q_stricmp( bound, old[i].cmd ) )
			Key_SetBinding( k, "" );
	}
	Cvar_Set( "nx_twistbinds", "1" );
}

void IN_Frame( void )
{
	static qboolean twistBindsChecked = qfalse;
	qboolean loading;

	if ( !twistBindsChecked ) {
		twistBindsChecked = qtrue;
		IN_DropTwistBinds( );
	}

	if ( IN_Away( ) ) {
		in_eventTime = Sys_Milliseconds( );
		return;
	}

	IN_JoyMove( );

	IN_ProcessSideButtons( );

	IN_PollTouch( );

	IN_RumbleFrame( );

	// If not DISCONNECTED (main menu) or ACTIVE (in game), we're loading
	loading = ( clc.state != CA_DISCONNECTED && clc.state != CA_ACTIVE );

	// update isFullscreen since it might of changed since the last vid_restart
	cls.glconfig.isFullscreen = Cvar_VariableIntegerValue( "r_fullscreen" ) != 0;

	if( !cls.glconfig.isFullscreen && ( Key_GetCatcher( ) & KEYCATCH_CONSOLE ) )
	{
		// Console is down in windowed mode
		IN_DeactivateMouse( cls.glconfig.isFullscreen );
	}
	else if( !cls.glconfig.isFullscreen && loading )
	{
		// Loading in windowed mode
		IN_DeactivateMouse( cls.glconfig.isFullscreen );
	}
	else if( !( SDL_GetWindowFlags( SDL_window ) & SDL_WINDOW_INPUT_FOCUS ) )
	{
		// Window not got focus
		IN_DeactivateMouse( cls.glconfig.isFullscreen );
	}
	else
		IN_ActivateMouse( cls.glconfig.isFullscreen );

	IN_ProcessEvents( );

	IN_ProcessGyro( );

	IN_ProcessGestures( );

	IN_ProcessPointer( );

	// Set event time for next frame to earliest possible time an event could happen
	in_eventTime = Sys_Milliseconds( );

	// In case we had to delay actual restart of video system
	if( ( vidRestartTime != 0 ) && ( vidRestartTime < Sys_Milliseconds( ) ) )
	{
		vidRestartTime = 0;
		Cbuf_AddText( "vid_restart\n" );
	}
}

/*
===============
IN_RumbleSetup

Looks up the vibration devices of whatever controller is in use. Redone
whenever the controller type changes (handheld, detached Joy-Cons, Pro).
===============
*/
static void IN_RumbleSetup( void )
{
	const int pad = splitPadsReady ? CL_Split_Pad( ) : 0;
	const HidNpadIdType id = (HidNpadIdType)( HidNpadIdType_No1 + pad );
	u32 style;

	rumble = &rumblePads[pad];

	if ( pad ) {
		padUpdate( &splitPads[pad] );
		style = padGetStyleSet( &splitPads[pad] );
	} else {
		style = padGetStyleSet( &sidePad );
	}

	// (0 before the first time, which no controller has)
	if ( style == rumble->style ) {
		return;
	}

	rumble->style = style;
	rumble->count = 0;

	hidPermitVibration( true );

	if ( style & HidNpadStyleTag_NpadHandheld ) {
		if ( R_SUCCEEDED( hidInitializeVibrationDevices( rumble->handles, 2, HidNpadIdType_Handheld, HidNpadStyleTag_NpadHandheld ) ) ) {
			rumble->count = 2;
		}
	} else if ( style & HidNpadStyleTag_NpadJoyDual ) {
		if ( R_SUCCEEDED( hidInitializeVibrationDevices( rumble->handles, 2, id, HidNpadStyleTag_NpadJoyDual ) ) ) {
			rumble->count = 2;
		}
	} else if ( style & HidNpadStyleTag_NpadFullKey ) {
		if ( R_SUCCEEDED( hidInitializeVibrationDevices( rumble->handles, 2, id, HidNpadStyleTag_NpadFullKey ) ) ) {
			rumble->count = 2;
		}
	} else if ( style & HidNpadStyleTag_NpadJoyLeft ) {
		if ( R_SUCCEEDED( hidInitializeVibrationDevices( rumble->handles, 1, id, HidNpadStyleTag_NpadJoyLeft ) ) ) {
			rumble->count = 1;
		}
	} else if ( style & HidNpadStyleTag_NpadJoyRight ) {
		if ( R_SUCCEEDED( hidInitializeVibrationDevices( rumble->handles, 1, id, HidNpadStyleTag_NpadJoyRight ) ) ) {
			rumble->count = 1;
		}
	}

	Com_DPrintf( "Rumble: controller style 0x%x, %d vibration device(s)\n", style, rumble->count );
}

/*
===============
IN_SendRumble
===============
*/
static void IN_SendRumble( rumblePad_t *to, float ampLow, float ampHigh )
{
	HidVibrationValue values[2];
	int i;

	for ( i = 0; i < 2; i++ ) {
		values[i].amp_low = ampLow;
		values[i].freq_low = 160.0f;
		values[i].amp_high = ampHigh;
		values[i].freq_high = 320.0f;
	}

	rumbleRc = hidSendVibrationValues( to->handles, values, to->count );
}

static void IN_StopPadRumble( rumblePad_t *pad )
{
	if ( pad->active && pad->count > 0 ) {
		IN_SendRumble( pad, 0.0f, 0.0f );
	}
	pad->active = qfalse;
	Com_Memset( pad->kinds, 0, sizeof( pad->kinds ) );
}

/*
===============
IN_StopRumble
===============
*/
static void IN_StopRumble( void )
{
	int i;

	for ( i = 0; i < ARRAY_LEN( rumblePads ); i++ ) {
		IN_StopPadRumble( &rumblePads[i] );
	}
}

/*
===============
IN_RumbleFrame

Keeps a rumble going until its time is up, then ends it. The values are
sent again every frame because the controllers only buzz while they keep
being fed.
===============
*/
static void IN_RumbleFrame( void )
{
	const int now = Sys_Milliseconds( );
	int p, i;

	for ( p = 0; p < ARRAY_LEN( rumblePads ); p++ ) {
		rumblePad_t *pad = &rumblePads[p];
		float low = 0.0f, high = 0.0f;
		qboolean going = qfalse;

		if ( !pad->active ) {
			continue;
		}

		for ( i = 0; i < RUMBLE_KINDS; i++ ) {
			if ( pad->kinds[i].until - now > 0 ) {
				going = qtrue;
				low = MAX( low, pad->kinds[i].low );
				high = MAX( high, pad->kinds[i].high );
			}
		}

		if ( going ) {
			IN_SendRumble( pad, low, high );
		} else {
			IN_StopPadRumble( pad );
		}
	}
}

/*
===============
IN_RumbleStart
===============
*/
static void IN_RumbleStart( rumbleKind_t kind, float low, float high, int ms )
{
	IN_RumbleSetup( );
	if ( rumble->count <= 0 ) {
		return;
	}

	// a plasma bolt going off shouldn't cut a rocket's blast short
	if ( kind == RUMBLE_EXPLOSION && rumble->kinds[kind].until - Sys_Milliseconds( ) > 0
		&& low + high < rumble->kinds[kind].low + rumble->kinds[kind].high ) {
		return;
	}

	rumble->kinds[kind].low = low;
	rumble->kinds[kind].high = high;
	rumble->kinds[kind].until = Sys_Milliseconds( ) + ms;
	rumble->active = qtrue;
	IN_RumbleFrame( );
}

/*
===============
IN_RumbleDamage

A rumble that fits the amount of health just lost. Harder hits rumble
stronger and longer. level is 0 to 1.
===============
*/
static void IN_RumbleDamage( int damage, float level )
{
	float strength;

	damage = damage < 1 ? 1 : ( damage > 100 ? 100 : damage );

	// 5 damage is a light tap, 100 or more is full strength
	strength = ( 0.15f + 0.85f * sqrtf( damage / 100.0f ) ) * level;

	IN_RumbleStart( RUMBLE_DAMAGE, strength * 0.6f, strength * 0.4f, 80 + damage * 2 );
}

/*
===============
IN_RumbleEffect

The other kinds of rumble. strength is how big the event was, 0 to 1, already
scaled by that kind's setting
===============
*/
static void IN_RumbleEffect( rumbleKind_t kind, float strength, int ms )
{
	if ( strength <= 0.0f ) {
		return;
	}

	switch ( kind ) {
		case RUMBLE_FIRE:		// a short kick
			IN_RumbleStart( kind, strength * 0.7f, strength * 0.7f, ms );
			break;
		case RUMBLE_EXPLOSION:	// a longer, deeper thud
			IN_RumbleStart( kind, strength * 0.8f, strength * 0.3f, ms );
			break;
		case RUMBLE_HIT:		// a light tick
			IN_RumbleStart( kind, strength * 0.1f, strength * 0.6f, ms );
			break;
		default:
			break;
	}
}

// the setting for one kind of rumble, 0 to 1
static float IN_RumbleLevel( rumbleKind_t kind )
{
	return in_rumble_levels[kind] ? Com_Clamp( 0.0f, 1.0f, in_rumble_levels[kind]->value ) : 0.0f;
}

/*
===============
IN_DamageRumble

Called when the local player takes damage. Skipped while the keyboard or
mouse was the last input used.
===============
*/
void IN_DamageRumble( int damage )
{
	if ( in_kbmActive || IN_RumbleLevel( RUMBLE_DAMAGE ) <= 0.0f ) {
		return;
	}

	IN_RumbleDamage( damage, IN_RumbleLevel( RUMBLE_DAMAGE ) );
}

/*
===============
IN_FallRumble

A landing that doesn't hurt: from a faint tick at 0 up to, at 1, two thirds of
what the damage rumble gives for Urban Terror's gentlest fall that does (22
health), in strength and in length
===============
*/
void IN_FallRumble( float hardness )
{
	const float hurts = 0.15f + 0.85f * sqrtf( 22 / 100.0f );
	const float level = IN_RumbleLevel( RUMBLE_DAMAGE );
	float strength;

	if ( in_kbmActive || level <= 0.0f ) {
		return;
	}

	strength = ( 0.15f + ( hurts - 0.15f ) * hardness ) * level * 2.0f / 3.0f;

	// being shot on the way down matters more
	IN_RumbleSetup( );
	if ( rumble->kinds[RUMBLE_DAMAGE].until - Sys_Milliseconds( ) > 0
		&& strength * 0.6f < rumble->kinds[RUMBLE_DAMAGE].low ) {
		return;
	}

	IN_RumbleStart( RUMBLE_DAMAGE, strength * 0.6f, strength * 0.4f, 27 + (int)( 56 * hardness ) );
}

/*
===============
IN_GameRumble

Firing, explosions nearby and landing hits
===============
*/
void IN_GameRumble( rumbleKind_t kind, float strength, int ms )
{
	if ( in_kbmActive ) {
		return;
	}

	IN_RumbleEffect( kind, strength * IN_RumbleLevel( kind ), ms );
}

/*
===============
IN_RumblePreview_f

rumblepreview <damage|fire|explosion|hit> <percent>: the menu plays this as a
rumble slider is moved, so the level can be felt
===============
*/
static void IN_RumblePreview_f( void )
{
	const char *kind = Cmd_Argv( 1 );
	float level;

	if ( Cmd_Argc( ) < 3 ) {
		Com_Printf( "usage: rumblepreview <damage|fire|explosion|hit> <percent>\n" );
		return;
	}
	level = Com_Clamp( 0.0f, 1.0f, atof( Cmd_Argv( 2 ) ) / 100.0f );

	if ( !Q_stricmp( kind, "damage" ) && level > 0.0f ) {
		IN_RumbleDamage( 40, level );
	} else if ( !Q_stricmp( kind, "fire" ) ) {
		IN_RumbleEffect( RUMBLE_FIRE, 0.65f * level, 60 );		// as a rocket
	} else if ( !Q_stricmp( kind, "explosion" ) ) {
		IN_RumbleEffect( RUMBLE_EXPLOSION, 0.7f * level, 220 );	// a few steps away
	} else if ( !Q_stricmp( kind, "hit" ) ) {
		IN_RumbleEffect( RUMBLE_HIT, level, 50 );
	}
}

/*
===============
IN_RumbleTest_f

rumbletest [damage]: feel what taking that much damage rumbles like.
===============
*/
static void IN_RumbleTest_f( void )
{
	int damage = Cmd_Argc( ) > 1 ? atoi( Cmd_Argv( 1 ) ) : 50;

	IN_RumbleSetup( );
	Com_Printf( "rumble: controller style 0x%x, %d vibration device(s), in_rumble %g\n",
		rumble->style, rumble->count, IN_RumbleLevel( RUMBLE_DAMAGE ) );

	IN_RumbleDamage( damage, IN_RumbleLevel( RUMBLE_DAMAGE ) );
	Com_Printf( "rumble: last send result 0x%x\n", rumbleRc );
}

/*
===============
IN_ToggleGyro_f
===============
*/
static void IN_ToggleGyro_f( void )
{
	if ( in_gyromouse->integer ) {
		Cvar_Set( "in_gyromouse", "0" );
	} else {
		Cvar_Set( "in_gyromouse", "1" );
	}
	gyroPtrX = gyroPtrY = 0.0f;
	SCR_ShowToastState( "Gyro Aiming", in_gyromouse->integer != 0 );
}

/*
===============
IN_Init
===============
*/
void IN_Init( void *windowData )
{
	int appState;

	if( !SDL_WasInit( SDL_INIT_VIDEO ) )
	{
		Com_Error( ERR_FATAL, "IN_Init called before SDL_Init( SDL_INIT_VIDEO )" );
		return;
	}

	SDL_window = (SDL_Window *)windowData;

	Com_DPrintf( "\n------- Input Initialization -------\n" );

	if (!in_mouse) // HACK: check if this wasn't already called
	{
		Cvar_Get( "nx_osk", "1", CVAR_ROM );
		Cmd_AddCommand( "copytoclipboard", IN_CopyToClipboard_f );
		Cmd_AddCommand( "togglegyro", IN_ToggleGyro_f );
		Cmd_AddCommand( "gyrorecenter", IN_GyroRecenter_f );
		Cmd_AddCommand( "rumbletest", IN_RumbleTest_f );
		Cmd_AddCommand( "rumblepreview", IN_RumblePreview_f );
		Cmd_AddCommand( "nx_controllers", IN_Controllers_f );
	}

	in_keyboardDebug = Cvar_Get( "in_keyboardDebug", "0", CVAR_ARCHIVE );

	// mouse variables
	in_mouse = Cvar_Get( "in_mouse", "1", CVAR_ARCHIVE );
	in_nograb = Cvar_Get( "in_nograb", "0", CVAR_ARCHIVE );

	// 1 if the menus have bars at the sides on a wide screen, 0 if they are stretched across it
	in_touchBias = Cvar_Get( "in_touchBias", "1", CVAR_ARCHIVE );
	SDL_SetHint( "SDL_TOUCH_MOUSE_EVENTS", "0" );
	in_touchDebug = Cvar_Get( "in_touchDebug", "0", 0 );
	hidInitializeTouchScreen( );

	in_gyromouse = Cvar_Get( "in_gyromouse", "0", CVAR_ARCHIVE );
	in_gyromouse_debug = Cvar_Get( "in_gyromouse_debug", "0", CVAR_ARCHIVE );
	in_gyromouse_pitch = Cvar_Get( "in_gyromouse_pitch", "-27.0", CVAR_ARCHIVE );
	in_gyromouse_yaw = Cvar_Get( "in_gyromouse_yaw", "-30.0", CVAR_ARCHIVE );
	in_gyromouse_pitch_ui = Cvar_Get( "in_gyromouse_pitch_ui", "0.0", CVAR_ARCHIVE );
	in_gyromouse_yaw_ui = Cvar_Get( "in_gyromouse_yaw_ui", "0.0", CVAR_ARCHIVE );
	in_gyromouse_deadzone = Cvar_Get( "in_gyromouse_deadzone", "0.005", CVAR_ARCHIVE );
	in_gyromouse_settle = Cvar_Get( "in_gyromouse_settle", "0", CVAR_ARCHIVE );
	in_gyromouse_gapfill = Cvar_Get( "in_gyromouse_gapfill", "1", CVAR_ARCHIVE );
	in_gyromouse_info = Cvar_Get( "in_gyromouse_info", "0", CVAR_ARCHIVE );

	// the menu's presets for the GYRO 2 sliders. It reads and writes these; they
	// are made here so that they are saved. Values are in slider order: turn sens
	// yaw/pitch (%), turn speed yaw/pitch, dead zone yaw/pitch (%), zoom turn (%)
	Cvar_Get( "in_gyromouse_preset", "0", CVAR_ARCHIVE );
	Cvar_Get( "in_gyromouse_saved", "80 80 260 260 26 26 78", CVAR_ARCHIVE );
	Cvar_Get( "in_gyromouse_custom", "", CVAR_ARCHIVE );
	Cvar_Get( "in_gyromouse_wheel", "1", CVAR_ARCHIVE );	// pick on the weapon wheel with the gyro
	if ( Cvar_Get( "nx_motiondefaults", "0", CVAR_ARCHIVE | CVAR_NORESTART )->integer < 2 ) {
		// configs from earlier versions, once: fill motion gaps was off while being
		// tried out, and settle center is no longer on by default
		if ( !Cvar_VariableIntegerValue( "nx_motiondefaults" ) ) {
			Cvar_Set( "in_gyromouse_gapfill", "1" );
		}
		Cvar_Set( "in_gyromouse_settle", "0" );
		Cvar_Set( "nx_motiondefaults", "2" );
	}
	in_gyromouse_mode = Cvar_Get( "in_gyromouse_mode", "1", CVAR_ARCHIVE );
	in_gyromouse_edge = Cvar_Get( "in_gyromouse_edge", "30", CVAR_ARCHIVE );
	in_gyromouse_inner_yaw = Cvar_Get( "in_gyromouse_inner_yaw", "26", CVAR_ARCHIVE );
	in_gyromouse_inner_pitch = Cvar_Get( "in_gyromouse_inner_pitch", "26", CVAR_ARCHIVE );
	in_gyromouse_zoomscale = Cvar_Get( "in_gyromouse_zoomscale", "0.78", CVAR_ARCHIVE );
	in_gyromouse_turnspeed_yaw = Cvar_Get( "in_gyromouse_turnspeed_yaw", "260", CVAR_ARCHIVE );
	in_gyromouse_turnspeed_pitch = Cvar_Get( "in_gyromouse_turnspeed_pitch", "260", CVAR_ARCHIVE );
	in_gyromouse_turnsens_yaw = Cvar_Get( "in_gyromouse_turnsens_yaw", "0.8", CVAR_ARCHIVE );
	in_gyromouse_turnsens_pitch = Cvar_Get( "in_gyromouse_turnsens_pitch", "0.8", CVAR_ARCHIVE );
	if ( Cvar_Get( "nx_turndefaults", "0", CVAR_ARCHIVE | CVAR_NORESTART )->integer < 3 ) {
		// move a config still on earlier defaults across, once
		cvar_t *const sens[2] = { in_gyromouse_turnsens_yaw, in_gyromouse_turnsens_pitch };
		cvar_t *const speed[2] = { in_gyromouse_turnspeed_yaw, in_gyromouse_turnspeed_pitch };
		cvar_t *const inner[2] = { in_gyromouse_inner_yaw, in_gyromouse_inner_pitch };
		const int done = Cvar_VariableIntegerValue( "nx_turndefaults" );
		const char *oldInner = Cvar_VariableString( "in_gyromouse_inner" );
		int i;

		// the one dead zone setting became one for yaw and one for pitch
		if ( oldInner[0] && !done ) {
			Cvar_Set( "in_gyromouse_inner_yaw", oldInner );
			Cvar_Set( "in_gyromouse_inner_pitch", oldInner );
		}
		for ( i = 0; i < 2; i++ ) {
			// the default sensitivity was 1, then 3, then 1 again
			if ( sens[i]->value == 1.0f || ( done < 2 && sens[i]->value == 3.0f ) ) {
				Cvar_Set( sens[i]->name, "0.8" );
			}
			if ( done < 2 && ( speed[i]->value == 300.0f || speed[i]->value == 180.0f ) ) {
				Cvar_SetValue( speed[i]->name, 260 );
			}
			if ( inner[i]->value == ( done < 2 ? 25.0f : 16.0f ) ) {
				Cvar_SetValue( inner[i]->name, 26 );
			}
		}
		if ( done < 2 ) {
			if ( fabsf( in_gyromouse_zoomscale->value - 0.2f ) < 0.001f ) {
				Cvar_SetValue( in_gyromouse_zoomscale->name, 0.78f );
			}
			if ( !in_gyromouse_mode->integer ) {
				Cvar_Set( "in_gyromouse_mode", "1" );
			}
		}
		Cvar_Set( "nx_turndefaults", "3" );
	}

	in_twist_left = Cvar_Get( "in_twist_left", "0", CVAR_ARCHIVE );
	in_twist_right = Cvar_Get( "in_twist_right", "0", CVAR_ARCHIVE );
	if ( !Cvar_Get( "nx_twistoff", "0", CVAR_ARCHIVE | CVAR_NORESTART )->integer ) {
		// twist turning used to be on by default: turn it off once
		Cvar_Set( "in_twist_left", "0" );
		Cvar_Set( "in_twist_right", "0" );
		Cvar_Set( "nx_twistoff", "1" );
	}
	in_twist_angle = Cvar_Get( "in_twist_angle", "30", CVAR_ARCHIVE );
	in_twist_debug = Cvar_Get( "in_twist_debug", "0", 0 );
	in_twist_speed = Cvar_Get( "in_twist_speed", "196", CVAR_ARCHIVE );
	if ( in_twist_speed->value == 280.0f ) {
		// the old default was too fast
		Cvar_SetValue( "in_twist_speed", 196 );
	}
	in_twist_sens[0] = Cvar_Get( "in_twist_sens_left", "1", CVAR_ARCHIVE );
	in_twist_sens[1] = Cvar_Get( "in_twist_sens_right", "1", CVAR_ARCHIVE );
	in_twist_offset[0] = Cvar_Get( "in_twist_offset_left", "15", CVAR_ARCHIVE );
	in_twist_offset[1] = Cvar_Get( "in_twist_offset_right", "15", CVAR_ARCHIVE );
	if ( !Cvar_Get( "nx_twistsplit", "0", CVAR_ARCHIVE | CVAR_NORESTART )->integer ) {
		// the one sensitivity and offset became one for each Joy-Con
		const char *sens = Cvar_VariableString( "in_twist_sens" );
		const char *offset = Cvar_VariableString( "in_twist_offset" );
		int i;

		// (an offset of 20 that was never converted is the old default)
		if ( atof( offset ) == 20.0 && !Cvar_VariableIntegerValue( "nx_twistoffset" ) ) {
			offset = "15";
		}
		for ( i = 0; i < 2; i++ ) {
			if ( sens[0] ) {
				Cvar_Set( in_twist_sens[i]->name, sens );
			}
			if ( offset[0] ) {
				Cvar_Set( in_twist_offset[i]->name, offset );
			}
		}
		Cvar_Set( "nx_twistsplit", "1" );
	}
	in_joycon_aim_angle = Cvar_Get( "in_joycon_aim_angle", "0", CVAR_ARCHIVE );
	in_flick_speed_left = Cvar_Get( "in_flick_speed_left", "300", CVAR_ARCHIVE );
	in_flick_speed_right = Cvar_Get( "in_flick_speed_right", "420", CVAR_ARCHIVE );

	in_joystickThreshold = Cvar_Get( "joy_threshold", "0.15", CVAR_ARCHIVE );

	in_joystickSnap = Cvar_Get( "in_joystickSnap", "15", CVAR_ARCHIVE );
	in_rumble = Cvar_Get( "in_rumble", "1", CVAR_ARCHIVE );
	in_rumble_levels[RUMBLE_DAMAGE] = in_rumble;
	in_rumble_levels[RUMBLE_FIRE] = Cvar_Get( "in_rumble_fire", "0.5", CVAR_ARCHIVE );
	in_rumble_levels[RUMBLE_EXPLOSION] = Cvar_Get( "in_rumble_explosion", "1", CVAR_ARCHIVE );
	in_rumble_levels[RUMBLE_HIT] = Cvar_Get( "in_rumble_hit", "0.5", CVAR_ARCHIVE );

	mouseAvailable = ( in_mouse->value != 0 );
	IN_DeactivateMouse( Cvar_VariableIntegerValue( "r_fullscreen" ) != 0 );

	appState = SDL_GetWindowFlags( SDL_window );
	Cvar_SetValue( "com_unfocused",	!( appState & SDL_WINDOW_INPUT_FOCUS ) );
	Cvar_SetValue( "com_minimized", appState & SDL_WINDOW_MINIMIZED );

	IN_InitJoystick( );

	IN_InitGyro( );

	in_pointer = Cvar_Get( "in_pointer", "0", CVAR_ARCHIVE );
	in_pointer_yaw = Cvar_Get( "in_pointer_yaw", "10400", CVAR_ARCHIVE );
	in_pointer_pitch = Cvar_Get( "in_pointer_pitch", "10400", CVAR_ARCHIVE );
	in_pointer_deadzone = Cvar_Get( "in_pointer_deadzone", "0.01", CVAR_ARCHIVE );
	if ( !pointerCmdAdded ) {
		Cmd_AddCommand( "togglepointer", IN_TogglePointer_f );
		pointerCmdAdded = qtrue;
	}

	padInitializeDefault( &sidePad );
	IN_InitSplitPads( );

	IN_InitKeys( );

	Com_DPrintf( "------------------------------------\n" );
}

/*
===============
IN_Shutdown
===============
*/
void IN_Shutdown( void )
{
	SDL_StopTextInput( );

	IN_StopRumble( );

	IN_DeactivateMouse( Cvar_VariableIntegerValue( "r_fullscreen" ) != 0 );
	mouseAvailable = qfalse;

	IN_ShutdownJoystick( );

	IN_ShutdownGyro( );

	SDL_window = NULL;
}

/*
===============
IN_Restart
===============
*/
void IN_Restart( void )
{
	// UrT requests in_restart after assigning each key. SDL would
	// otherwise report held buttons (including A and its menu click)
	// as fresh presses, or miss their releases during the restart.
	const qboolean keep = ( Key_GetCatcher() & KEYCATCH_UI ) && CL_NxMenu_ModMenus()
		&& !Q_stricmp( Cvar_VariableString( "fs_game" ), "q3ut4" );
	byte previous[sizeof( stick_state )];

	if ( keep )
		Com_Memcpy( previous, &stick_state, sizeof( stick_state ) );
	IN_ShutdownJoystick( );
	IN_Init( SDL_window );
	if ( keep )
		Com_Memcpy( &stick_state, previous, sizeof( stick_state ) );
	CL_ReleaseStrafe( );	// a mod's controls menu restarts input as it closes
}

/*
===============
IN_SwitchKeyboard

Shows the console's keyboard with the text it is given, and puts what it was
changed to there. qfalse if it was closed without saying OK. In a match with others
this is called on a thread of its own
===============
*/
qboolean IN_SwitchKeyboard( char *text, int size, int maxChars, qboolean numbers, qboolean enter )
{
	static char typed[2048];
	static SwkbdConfig kbd;		// big, for a thread
	Result rc;

	typed[0] = '\0';
	rc = swkbdCreate( &kbd, 0 );
	if ( R_FAILED( rc ) )
		return qfalse;

	swkbdConfigMakePresetDefault( &kbd );	// which starts at the end of the text
	if ( numbers )
		swkbdConfigSetType( &kbd, SwkbdType_NumPad );
	if ( maxChars > 0 )
		swkbdConfigSetStringLenMax( &kbd, maxChars );
	swkbdConfigSetReturnButtonFlag( &kbd, enter );
	swkbdConfigSetInitialText( &kbd, text );
	rc = swkbdShow( &kbd, typed, sizeof( typed ) );
	swkbdClose( &kbd );
	if ( R_FAILED( rc ) )
		return qfalse;

	Q_strncpyz( text, typed, size );
	return qtrue;
}

/*
=============
IN_CopyToClipboard_f

The Switch has no clipboard shared between programs, so this is kept
by the game, for its own "paste".
=============
*/
static void IN_CopyToClipboard_f( void )
{
	SDL_SetClipboardText( Cmd_Argv( 1 ) );
}

/*
=============
IN_KeyboardOpening

Around the console's keyboard, on the main thread (cl_nxaway.c)
=============
*/
void IN_KeyboardOpening( void )
{
	// make sure SDL's inline keyboard applet is not running alongside this one
	if ( SDL_IsTextInputActive( ) )
		SDL_StopTextInput( );
	IN_StopRumble( );
}

void IN_KeyboardClosed( void )
{
	// the button or finger that closed it isn't meant for the menu
	padsWait = Sys_Milliseconds( ) + 2000;
	touchHeld = qtrue;
	touchSkipped = qtrue;
}

// from another thread than the one that waits for it
void IN_CloseKeyboard( void )
{
	appletTerminateAllLibraryApplets( );
}
