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
#include "keycodes.h"

typedef struct {
	qboolean	down;
	int			repeats;		// if > 1, it is autorepeating
	char		*binding;
} qkey_t;

extern	qboolean	key_overstrikeMode;
extern	qkey_t		keys[MAX_KEYS];

// NOTE TTimo the declaration of field_t and Field_Clear is now in qcommon/qcommon.h
void Field_KeyDownEvent( field_t *edit, int key );
void Field_CharEvent( field_t *edit, int ch );
void Field_Draw( field_t *edit, int x, int y, int width, qboolean showCursor, qboolean noColorEscape );
void Field_BigDraw( field_t *edit, int x, int y, int width, qboolean showCursor, qboolean noColorEscape );

#define		COMMAND_HISTORY		32
extern	field_t	historyEditLines[COMMAND_HISTORY];

extern	field_t	g_consoleField;
extern	field_t	chatField;
extern	int				anykeydown;
extern	qboolean	chat_team;
extern	int			chat_playerNum;

void Key_WriteBindings( fileHandle_t f );
void Key_SetBinding( int keynum, const char *binding );
char *Key_GetBinding( int keynum );
qboolean Key_IsDown( int keynum );
qboolean Key_GetOverstrikeMode( void );
void Key_SetOverstrikeMode( qboolean state );
void Key_ClearStates( void );
int Key_GetKey(const char *binding);
int Key_StringToKeynum( char *str );
#ifdef __SWITCH__	// on-screen keyboard
qboolean Key_KeyboardText( char *text, int size, int *maxChars, qboolean *numbers );
void Key_KeyboardDone( const char *text );
#endif
char *Key_KeynumToString( int keynum );
#ifdef __SWITCH__	// split screen
qboolean Key_IsPadKey( int key );		// a controller's button, stick or motion
qboolean Key_RestoreBinds( const char *command );	// NULL for every action
void Key_ResetPadBinds( void );			// the controller layout as it starts out
void Key_PadDefaults( char **binds );	// the same, into another player's binds

// the SHIFT layer: second binds for every button but +, -, and the stick directions
int Key_ShiftKey( int key );			// a button's key number on the layer, or 0
qboolean Key_ShiftGroupOn( int key );	// whether its group uses the layer
qboolean Key_ShiftKeeps( int key, const char *second );	// stays itself with SHIFT held
qboolean Key_ShiftsNow( int key );		// player 1's button would be its second key if pressed now
qboolean Key_IsShiftBind( const char *binding );
const char *Key_ShiftTapCommand( const char *binding );	// what tapping it does, or NULL
void Key_ShiftUsed( void );				// whoever's turn it is pressed a button with SHIFT held
void Key_PadUpgrade( char **binds, int version );	// binds saved before the layout last changed

// a mod's menus only know the first 256 keys, and the controller's come after
// them. There the controller has the numbers of keys the Switch doesn't use
#define PADBINDS_VERSION	16
int Key_ToModMenu( int key );
int Key_FromModMenu( int key );
void Key_ModMenuBinding( int key, char *buf, int size );
void Key_ModMenuBind( int key, const char *binding );
#endif
