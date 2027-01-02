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
#include "client.h"

/*

key up events are sent even if in console mode

*/

field_t	historyEditLines[COMMAND_HISTORY];

int			nextHistoryLine;		// the last line in the history buffer, not masked
int			historyLine;	// the line being displayed from history buffer
							// will be <= nextHistoryLine

field_t		g_consoleField;
field_t		chatField;
qboolean	chat_team;

int			chat_playerNum;


qboolean	key_overstrikeMode;

int				anykeydown;
qkey_t		keys[MAX_KEYS];


typedef struct {
	char	*name;
	int		keynum;
} keyname_t;


// names not in this list can either be lowercase ascii, or '0xnn' hex sequences
keyname_t keynames[] =
{
	{"TAB", K_TAB},
	{"ENTER", K_ENTER},
	{"ESCAPE", K_ESCAPE},
	{"SPACE", K_SPACE},
	{"BACKSPACE", K_BACKSPACE},
	{"UPARROW", K_UPARROW},
	{"DOWNARROW", K_DOWNARROW},
	{"LEFTARROW", K_LEFTARROW},
	{"RIGHTARROW", K_RIGHTARROW},

	{"ALT", K_ALT},
	{"CTRL", K_CTRL},
	{"SHIFT", K_SHIFT},

	{"COMMAND", K_COMMAND},

	{"CAPSLOCK", K_CAPSLOCK},

	
	{"F1", K_F1},
	{"F2", K_F2},
	{"F3", K_F3},
	{"F4", K_F4},
	{"F5", K_F5},
	{"F6", K_F6},
	{"F7", K_F7},
	{"F8", K_F8},
	{"F9", K_F9},
	{"F10", K_F10},
	{"F11", K_F11},
	{"F12", K_F12},
	{"F13", K_F13},
	{"F14", K_F14},
	{"F15", K_F15},

	{"INS", K_INS},
	{"DEL", K_DEL},
	{"PGDN", K_PGDN},
	{"PGUP", K_PGUP},
	{"HOME", K_HOME},
	{"END", K_END},

	{"MOUSE1", K_MOUSE1},
	{"MOUSE2", K_MOUSE2},
	{"MOUSE3", K_MOUSE3},
	{"MOUSE4", K_MOUSE4},
	{"MOUSE5", K_MOUSE5},

	{"MWHEELUP",	K_MWHEELUP },
	{"MWHEELDOWN",	K_MWHEELDOWN },

	{"JOY1", K_JOY1},
	{"JOY2", K_JOY2},
	{"JOY3", K_JOY3},
	{"JOY4", K_JOY4},
	{"JOY5", K_JOY5},
	{"JOY6", K_JOY6},
	{"JOY7", K_JOY7},
	{"JOY8", K_JOY8},
	{"JOY9", K_JOY9},
	{"JOY10", K_JOY10},
	{"JOY11", K_JOY11},
	{"JOY12", K_JOY12},
	{"JOY13", K_JOY13},
	{"JOY14", K_JOY14},
	{"JOY15", K_JOY15},
	{"JOY16", K_JOY16},
	{"JOY17", K_JOY17},
	{"JOY18", K_JOY18},
	{"JOY19", K_JOY19},
	{"JOY20", K_JOY20},
	{"JOY21", K_JOY21},
	{"JOY22", K_JOY22},
	{"JOY23", K_JOY23},
	{"JOY24", K_JOY24},
	{"JOY25", K_JOY25},
	{"JOY26", K_JOY26},
	{"JOY27", K_JOY27},
	{"JOY28", K_JOY28},
	{"JOY29", K_JOY29},
	{"JOY30", K_JOY30},
	{"JOY31", K_JOY31},
	{"JOY32", K_JOY32},

	{"AUX1", K_AUX1},
	{"AUX2", K_AUX2},
	{"AUX3", K_AUX3},
	{"AUX4", K_AUX4},
	{"AUX5", K_AUX5},
	{"AUX6", K_AUX6},
	{"AUX7", K_AUX7},
	{"AUX8", K_AUX8},
	{"AUX9", K_AUX9},
	{"AUX10", K_AUX10},
	{"AUX11", K_AUX11},
	{"AUX12", K_AUX12},
	{"AUX13", K_AUX13},
	{"AUX14", K_AUX14},
	{"AUX15", K_AUX15},
	{"AUX16", K_AUX16},

	{"KP_HOME",			K_KP_HOME },
	{"KP_UPARROW",		K_KP_UPARROW },
	{"KP_PGUP",			K_KP_PGUP },
	{"KP_LEFTARROW",	K_KP_LEFTARROW },
	{"KP_5",			K_KP_5 },
	{"KP_RIGHTARROW",	K_KP_RIGHTARROW },
	{"KP_END",			K_KP_END },
	{"KP_DOWNARROW",	K_KP_DOWNARROW },
	{"KP_PGDN",			K_KP_PGDN },
	{"KP_ENTER",		K_KP_ENTER },
	{"KP_INS",			K_KP_INS },
	{"KP_DEL",			K_KP_DEL },
	{"KP_SLASH",		K_KP_SLASH },
	{"KP_MINUS",		K_KP_MINUS },
	{"KP_PLUS",			K_KP_PLUS },
	{"KP_NUMLOCK",		K_KP_NUMLOCK },
	{"KP_STAR",			K_KP_STAR },
	{"KP_EQUALS",		K_KP_EQUALS },

	{"PAUSE", K_PAUSE},
	
	{"SEMICOLON", ';'},	// because a raw semicolon separates commands

	{"WORLD_0", K_WORLD_0},
	{"WORLD_1", K_WORLD_1},
	{"WORLD_2", K_WORLD_2},
	{"WORLD_3", K_WORLD_3},
	{"WORLD_4", K_WORLD_4},
	{"WORLD_5", K_WORLD_5},
	{"WORLD_6", K_WORLD_6},
	{"WORLD_7", K_WORLD_7},
	{"WORLD_8", K_WORLD_8},
	{"WORLD_9", K_WORLD_9},
	{"WORLD_10", K_WORLD_10},
	{"WORLD_11", K_WORLD_11},
	{"WORLD_12", K_WORLD_12},
	{"WORLD_13", K_WORLD_13},
	{"WORLD_14", K_WORLD_14},
	{"WORLD_15", K_WORLD_15},
	{"WORLD_16", K_WORLD_16},
	{"WORLD_17", K_WORLD_17},
	{"WORLD_18", K_WORLD_18},
	{"WORLD_19", K_WORLD_19},
	{"WORLD_20", K_WORLD_20},
	{"WORLD_21", K_WORLD_21},
	{"WORLD_22", K_WORLD_22},
	{"WORLD_23", K_WORLD_23},
	{"WORLD_24", K_WORLD_24},
	{"WORLD_25", K_WORLD_25},
	{"WORLD_26", K_WORLD_26},
	{"WORLD_27", K_WORLD_27},
	{"WORLD_28", K_WORLD_28},
	{"WORLD_29", K_WORLD_29},
	{"WORLD_30", K_WORLD_30},
	{"WORLD_31", K_WORLD_31},
	{"WORLD_32", K_WORLD_32},
	{"WORLD_33", K_WORLD_33},
	{"WORLD_34", K_WORLD_34},
	{"WORLD_35", K_WORLD_35},
	{"WORLD_36", K_WORLD_36},
	{"WORLD_37", K_WORLD_37},
	{"WORLD_38", K_WORLD_38},
	{"WORLD_39", K_WORLD_39},
	{"WORLD_40", K_WORLD_40},
	{"WORLD_41", K_WORLD_41},
	{"WORLD_42", K_WORLD_42},
	{"WORLD_43", K_WORLD_43},
	{"WORLD_44", K_WORLD_44},
	{"WORLD_45", K_WORLD_45},
	{"WORLD_46", K_WORLD_46},
	{"WORLD_47", K_WORLD_47},
	{"WORLD_48", K_WORLD_48},
	{"WORLD_49", K_WORLD_49},
	{"WORLD_50", K_WORLD_50},
	{"WORLD_51", K_WORLD_51},
	{"WORLD_52", K_WORLD_52},
	{"WORLD_53", K_WORLD_53},
	{"WORLD_54", K_WORLD_54},
	{"WORLD_55", K_WORLD_55},
	{"WORLD_56", K_WORLD_56},
	{"WORLD_57", K_WORLD_57},
	{"WORLD_58", K_WORLD_58},
	{"WORLD_59", K_WORLD_59},
	{"WORLD_60", K_WORLD_60},
	{"WORLD_61", K_WORLD_61},
	{"WORLD_62", K_WORLD_62},
	{"WORLD_63", K_WORLD_63},
	{"WORLD_64", K_WORLD_64},
	{"WORLD_65", K_WORLD_65},
	{"WORLD_66", K_WORLD_66},
	{"WORLD_67", K_WORLD_67},
	{"WORLD_68", K_WORLD_68},
	{"WORLD_69", K_WORLD_69},
	{"WORLD_70", K_WORLD_70},
	{"WORLD_71", K_WORLD_71},
	{"WORLD_72", K_WORLD_72},
	{"WORLD_73", K_WORLD_73},
	{"WORLD_74", K_WORLD_74},
	{"WORLD_75", K_WORLD_75},
	{"WORLD_76", K_WORLD_76},
	{"WORLD_77", K_WORLD_77},
	{"WORLD_78", K_WORLD_78},
	{"WORLD_79", K_WORLD_79},
	{"WORLD_80", K_WORLD_80},
	{"WORLD_81", K_WORLD_81},
	{"WORLD_82", K_WORLD_82},
	{"WORLD_83", K_WORLD_83},
	{"WORLD_84", K_WORLD_84},
	{"WORLD_85", K_WORLD_85},
	{"WORLD_86", K_WORLD_86},
	{"WORLD_87", K_WORLD_87},
	{"WORLD_88", K_WORLD_88},
	{"WORLD_89", K_WORLD_89},
	{"WORLD_90", K_WORLD_90},
	{"WORLD_91", K_WORLD_91},
	{"WORLD_92", K_WORLD_92},
	{"WORLD_93", K_WORLD_93},
	{"WORLD_94", K_WORLD_94},
	{"WORLD_95", K_WORLD_95},

	{"WINDOWS", K_SUPER},
	{"COMPOSE", K_COMPOSE},
	{"MODE", K_MODE},
	{"HELP", K_HELP},
	{"PRINT", K_PRINT},
	{"SYSREQ", K_SYSREQ},
	{"SCROLLOCK", K_SCROLLOCK },
	{"BREAK", K_BREAK},
	{"MENU", K_MENU},
	{"POWER", K_POWER},
	{"EURO", K_EURO},
	{"UNDO", K_UNDO},

	{"PAD0_A", K_PAD0_A },
	{"PAD0_B", K_PAD0_B },
	{"PAD0_X", K_PAD0_X },
	{"PAD0_Y", K_PAD0_Y },
	{"PAD0_BACK", K_PAD0_BACK },
	{"PAD0_GUIDE", K_PAD0_GUIDE },
	{"PAD0_START", K_PAD0_START },
	{"PAD0_LEFTSTICK_CLICK", K_PAD0_LEFTSTICK_CLICK },
	{"PAD0_RIGHTSTICK_CLICK", K_PAD0_RIGHTSTICK_CLICK },
	{"PAD0_LEFTSHOULDER", K_PAD0_LEFTSHOULDER },
	{"PAD0_RIGHTSHOULDER", K_PAD0_RIGHTSHOULDER },
	{"PAD0_DPAD_UP", K_PAD0_DPAD_UP },
	{"PAD0_DPAD_DOWN", K_PAD0_DPAD_DOWN },
	{"PAD0_DPAD_LEFT", K_PAD0_DPAD_LEFT },
	{"PAD0_DPAD_RIGHT", K_PAD0_DPAD_RIGHT },

	{"PAD0_LEFTSTICK_LEFT", K_PAD0_LEFTSTICK_LEFT },
	{"PAD0_LEFTSTICK_RIGHT", K_PAD0_LEFTSTICK_RIGHT },
	{"PAD0_LEFTSTICK_UP", K_PAD0_LEFTSTICK_UP },
	{"PAD0_LEFTSTICK_DOWN", K_PAD0_LEFTSTICK_DOWN },
	{"PAD0_RIGHTSTICK_LEFT", K_PAD0_RIGHTSTICK_LEFT },
	{"PAD0_RIGHTSTICK_RIGHT", K_PAD0_RIGHTSTICK_RIGHT },
	{"PAD0_RIGHTSTICK_UP", K_PAD0_RIGHTSTICK_UP },
	{"PAD0_RIGHTSTICK_DOWN", K_PAD0_RIGHTSTICK_DOWN },
	{"PAD0_LEFTTRIGGER", K_PAD0_LEFTTRIGGER },
	{"PAD0_RIGHTTRIGGER", K_PAD0_RIGHTTRIGGER },

	{"LJC_FLICK_UP", K_LJC_FLICK_UP },
	{"LJC_FLICK_DOWN", K_LJC_FLICK_DOWN },
	{"LJC_FLICK_LEFT", K_LJC_FLICK_LEFT },
	{"LJC_FLICK_RIGHT", K_LJC_FLICK_RIGHT },
	{"LJC_TWIST_LEFT", K_LJC_TWIST_LEFT },
	{"LJC_TWIST_RIGHT", K_LJC_TWIST_RIGHT },
	{"RJC_FLICK_UP", K_RJC_FLICK_UP },
	{"RJC_FLICK_DOWN", K_RJC_FLICK_DOWN },
	{"RJC_FLICK_LEFT", K_RJC_FLICK_LEFT },
	{"RJC_FLICK_RIGHT", K_RJC_FLICK_RIGHT },
	{"RJC_TWIST_LEFT", K_RJC_TWIST_LEFT },
	{"RJC_TWIST_RIGHT", K_RJC_TWIST_RIGHT },

	{"PAD0_SHIFT_A", K_PAD0_SHIFT_A },
	{"PAD0_SHIFT_B", K_PAD0_SHIFT_B },
	{"PAD0_SHIFT_X", K_PAD0_SHIFT_X },
	{"PAD0_SHIFT_Y", K_PAD0_SHIFT_Y },
	{"PAD0_SHIFT_DPAD_UP", K_PAD0_SHIFT_DPAD_UP },
	{"PAD0_SHIFT_DPAD_DOWN", K_PAD0_SHIFT_DPAD_DOWN },
	{"PAD0_SHIFT_DPAD_LEFT", K_PAD0_SHIFT_DPAD_LEFT },
	{"PAD0_SHIFT_DPAD_RIGHT", K_PAD0_SHIFT_DPAD_RIGHT },
	{"PAD0_SHIFT_LEFTSTICK_CLICK", K_PAD0_SHIFT_LEFTSTICK_CLICK },
	{"PAD0_SHIFT_RIGHTSTICK_CLICK", K_PAD0_SHIFT_RIGHTSTICK_CLICK },
	{"PAD0_SHIFT_LEFTSHOULDER", K_PAD0_SHIFT_LEFTSHOULDER },
	{"PAD0_SHIFT_RIGHTSHOULDER", K_PAD0_SHIFT_RIGHTSHOULDER },
	{"PAD0_SHIFT_LEFTTRIGGER", K_PAD0_SHIFT_LEFTTRIGGER },
	{"PAD0_SHIFT_RIGHTTRIGGER", K_PAD0_SHIFT_RIGHTTRIGGER },
	{"SHIFT_AUX13", K_SHIFT_AUX13 },
	{"SHIFT_AUX14", K_SHIFT_AUX14 },
	{"SHIFT_AUX15", K_SHIFT_AUX15 },
	{"SHIFT_AUX16", K_SHIFT_AUX16 },

	{NULL,0}
};

/*
=============================================================================

EDIT FIELDS

=============================================================================
*/


/*
===================
Field_Draw

Handles horizontal scrolling and cursor blinking
x, y, and width are in pixels
===================
*/
void Field_VariableSizeDraw( field_t *edit, int x, int y, int width, int size, qboolean showCursor,
		qboolean noColorEscape ) {
	int		len;
	int		drawLen;
	int		prestep;
	int		cursorChar;
	char	str[MAX_STRING_CHARS];
	int		i;

	drawLen = edit->widthInChars - 1; // - 1 so there is always a space for the cursor
	len = strlen( edit->buffer );

	// guarantee that cursor will be visible
	if ( len <= drawLen ) {
		prestep = 0;
	} else {
		if ( edit->scroll + drawLen > len ) {
			edit->scroll = len - drawLen;
			if ( edit->scroll < 0 ) {
				edit->scroll = 0;
			}
		}
		prestep = edit->scroll;
	}

	if ( prestep + drawLen > len ) {
		drawLen = len - prestep;
	}

	// extract <drawLen> characters from the field at <prestep>
	if ( drawLen >= MAX_STRING_CHARS ) {
		Com_Error( ERR_DROP, "drawLen >= MAX_STRING_CHARS" );
	}

	Com_Memcpy( str, edit->buffer + prestep, drawLen );
	str[ drawLen ] = 0;

	// draw it
	if ( size == SMALLCHAR_WIDTH ) {
		float	color[4];

		color[0] = color[1] = color[2] = color[3] = 1.0;
		SCR_DrawSmallStringExt( x, y, str, color, qfalse, noColorEscape );
	} else {
		// draw big string with drop shadow
		SCR_DrawBigString( x, y, str, 1.0, noColorEscape );
	}

	// draw the cursor
	if ( showCursor ) {
		if ( (int)( cls.realtime >> 8 ) & 1 ) {
			return;		// off blink
		}

		if ( key_overstrikeMode ) {
			cursorChar = 11;
		} else {
			cursorChar = 10;
		}

		i = drawLen - strlen( str );

		if ( size == SMALLCHAR_WIDTH ) {
			SCR_DrawSmallChar( x + ( edit->cursor - prestep - i ) * Con_CharWidth(), y, cursorChar );
		} else {
			str[0] = cursorChar;
			str[1] = 0;
			SCR_DrawBigString( x + ( edit->cursor - prestep - i ) * size, y, str, 1.0, qfalse );

		}
	}
}

void Field_Draw( field_t *edit, int x, int y, int width, qboolean showCursor, qboolean noColorEscape ) 
{
	Field_VariableSizeDraw( edit, x, y, width, SMALLCHAR_WIDTH, showCursor, noColorEscape );
}

void Field_BigDraw( field_t *edit, int x, int y, int width, qboolean showCursor, qboolean noColorEscape ) 
{
	Field_VariableSizeDraw( edit, x, y, width, BIGCHAR_WIDTH, showCursor, noColorEscape );
}

/*
================
Field_Paste
================
*/
void Field_Paste( field_t *edit ) {
	char	*cbd;
	int		pasteLen, i;

	cbd = Sys_GetClipboardData();

	if ( !cbd ) {
		return;
	}

	// send as if typed, so insert / overstrike works properly
	pasteLen = strlen( cbd );
	for ( i = 0 ; i < pasteLen ; i++ ) {
		Field_CharEvent( edit, cbd[i] );
	}

	Z_Free( cbd );
}

/*
=================
Field_KeyDownEvent

Performs the basic line editing functions for the console,
in-game talk, and menu fields

Key events are used for non-printable characters, others are gotten from char events.
=================
*/
void Field_KeyDownEvent( field_t *edit, int key ) {
	int		len;

	// shift-insert is paste
	if ( ( ( key == K_INS ) || ( key == K_KP_INS ) ) && keys[K_SHIFT].down ) {
		Field_Paste( edit );
		return;
	}

	key = tolower( key );
	len = strlen( edit->buffer );

	switch ( key ) {
		case K_DEL:
			if ( edit->cursor < len ) {
				memmove( edit->buffer + edit->cursor, 
					edit->buffer + edit->cursor + 1, len - edit->cursor );
			}
			break;

		case K_RIGHTARROW:
			if ( edit->cursor < len ) {
				edit->cursor++;
			}
			break;

		case K_LEFTARROW:
			if ( edit->cursor > 0 ) {
				edit->cursor--;
			}
			break;

		case K_HOME:
			edit->cursor = 0;
			break;

		case K_END:
			edit->cursor = len;
			break;

		case K_INS:
			key_overstrikeMode = !key_overstrikeMode;
			break;

		default:
			break;
	}

	// Change scroll if cursor is no longer visible
	if ( edit->cursor < edit->scroll ) {
		edit->scroll = edit->cursor;
	} else if ( edit->cursor >= edit->scroll + edit->widthInChars && edit->cursor <= len ) {
		edit->scroll = edit->cursor - edit->widthInChars + 1;
	}
}

#ifdef __SWITCH__	// on-screen keyboard
/*
==================
The Switch's on-screen keyboard

It starts with the text that is already in the line or box it is for, and what
comes back replaces that text. Our menus put the highlighted box in cvars:
	nx_textfield		whether a text box is highlighted
	nx_field			its text, and afterwards the new one
	nx_field_max		how long it can be
	nx_field_numbers	whether it only takes numbers
	nx_field_done		the new text is there (the menu clears it again)
==================
*/
static field_t	*keyboardLine;		// the console or chat, or NULL for a menu's box

// qfalse: nobody knows what is there. A mod's menu, which can only be typed into
qboolean Key_KeyboardText( char *text, int size, int *maxChars, qboolean *numbers ) {
	const int	catcher = Key_GetCatcher();

	keyboardLine = NULL;
	*maxChars = 0;
	*numbers = qfalse;
	text[0] = '\0';

	if ( catcher & ( KEYCATCH_CONSOLE | KEYCATCH_MESSAGE ) ) {
		keyboardLine = ( catcher & KEYCATCH_CONSOLE ) ? &g_consoleField : &chatField;
		Q_strncpyz( text, keyboardLine->buffer, size );
		*maxChars = MAX_EDIT_LINE - 1;
		return qtrue;
	}
	if ( ( catcher & KEYCATCH_UI ) && Cvar_VariableIntegerValue( "nx_textfield" ) ) {
		Cvar_VariableStringBuffer( "nx_field", text, size );
		*maxChars = Cvar_VariableIntegerValue( "nx_field_max" );
		*numbers = Cvar_VariableIntegerValue( "nx_field_numbers" ) != 0;
		return qtrue;
	}
	return qfalse;
}

void Key_KeyboardDone( const char *text ) {
	if ( keyboardLine ) {
		Q_strncpyz( keyboardLine->buffer, text, sizeof( keyboardLine->buffer ) );
		keyboardLine->scroll = 0;
		Field_KeyDownEvent( keyboardLine, K_END );
	} else {
		Cvar_Set( "nx_field", text );
		Cvar_Set( "nx_field_done", "1" );
	}
}
#endif

/*
==================
Field_CharEvent
==================
*/
void Field_CharEvent( field_t *edit, int ch ) {
	int		len;

	if ( ch == 'v' - 'a' + 1 ) {	// ctrl-v is paste
		Field_Paste( edit );
		return;
	}

	if ( ch == 'c' - 'a' + 1 ) {	// ctrl-c clears the field
		Field_Clear( edit );
		return;
	}

	len = strlen( edit->buffer );

	if ( ch == 'h' - 'a' + 1 )	{	// ctrl-h is backspace
		if ( edit->cursor > 0 ) {
			memmove( edit->buffer + edit->cursor - 1, 
				edit->buffer + edit->cursor, len + 1 - edit->cursor );
			edit->cursor--;
			if ( edit->cursor < edit->scroll )
			{
				edit->scroll--;
			}
		}
		return;
	}

	if ( ch == 'a' - 'a' + 1 ) {	// ctrl-a is home
		edit->cursor = 0;
		edit->scroll = 0;
		return;
	}

	if ( ch == 'e' - 'a' + 1 ) {	// ctrl-e is end
		edit->cursor = len;
		edit->scroll = edit->cursor - edit->widthInChars;
		return;
	}

	//
	// ignore any other non printable chars
	//
	if ( ch < 32 ) {
		return;
	}

	if ( key_overstrikeMode ) {	
		// - 2 to leave room for the leading slash and trailing \0
		if ( edit->cursor == MAX_EDIT_LINE - 2 )
			return;
		edit->buffer[edit->cursor] = ch;
		edit->cursor++;
	} else {	// insert mode
		// - 2 to leave room for the leading slash and trailing \0
		if ( len == MAX_EDIT_LINE - 2 ) {
			return; // all full
		}
		memmove( edit->buffer + edit->cursor + 1, 
			edit->buffer + edit->cursor, len + 1 - edit->cursor );
		edit->buffer[edit->cursor] = ch;
		edit->cursor++;
	}


	if ( edit->cursor >= edit->widthInChars ) {
		edit->scroll++;
	}

	if ( edit->cursor == len + 1) {
		edit->buffer[edit->cursor] = 0;
	}
}

/*
=============================================================================

CONSOLE LINE EDITING

==============================================================================
*/

/*
====================
Console_Key

Handles history and console scrollback
====================
*/
void Console_Key (int key) {
	// ctrl-L clears screen
	if ( key == 'l' && keys[K_CTRL].down ) {
		Cbuf_AddText ("clear\n");
		return;
	}

	// enter finishes the line
	if ( key == K_ENTER || key == K_KP_ENTER ) {
		// if not in the game explicitly prepend a slash if needed
		if ( clc.state != CA_ACTIVE && con_autochat->integer &&
				g_consoleField.buffer[0] &&
				g_consoleField.buffer[0] != '\\' &&
				g_consoleField.buffer[0] != '/' ) {
			char	temp[MAX_EDIT_LINE-1];

			Q_strncpyz( temp, g_consoleField.buffer, sizeof( temp ) );
			Com_sprintf( g_consoleField.buffer, sizeof( g_consoleField.buffer ), "\\%s", temp );
			g_consoleField.cursor++;
		}

		Com_Printf ( "]%s\n", g_consoleField.buffer );

		// leading slash is an explicit command
		if ( g_consoleField.buffer[0] == '\\' || g_consoleField.buffer[0] == '/' ) {
			Cbuf_AddText( g_consoleField.buffer+1 );	// valid command
			Cbuf_AddText ("\n");
		} else {
			// other text will be chat messages
			if ( !g_consoleField.buffer[0] ) {
				return;	// empty lines just scroll the console without adding to history
			} else {
				if ( con_autochat->integer ) {
					Cbuf_AddText ("cmd say ");
				}

				Cbuf_AddText( g_consoleField.buffer );
				Cbuf_AddText ("\n");
			}
		}

		// copy line to history buffer
		historyEditLines[nextHistoryLine % COMMAND_HISTORY] = g_consoleField;
		nextHistoryLine++;
		historyLine = nextHistoryLine;

		Field_Clear( &g_consoleField );

		g_consoleField.widthInChars = g_console_field_width;

		CL_SaveConsoleHistory( );

		if ( clc.state == CA_DISCONNECTED ) {
			SCR_UpdateScreen ();	// force an update, because the command
		}							// may take some time
		return;
	}

	// command completion

	if (key == K_TAB) {
		Field_AutoComplete(&g_consoleField);
		return;
	}

	// command history (ctrl-p ctrl-n for unix style)

	if ( (key == K_MWHEELUP && keys[K_SHIFT].down) || ( key == K_UPARROW ) || ( key == K_KP_UPARROW ) ||
		 ( ( tolower(key) == 'p' ) && keys[K_CTRL].down ) ) {
		if ( nextHistoryLine - historyLine < COMMAND_HISTORY 
			&& historyLine > 0 ) {
			historyLine--;
		}
		g_consoleField = historyEditLines[ historyLine % COMMAND_HISTORY ];
		return;
	}

	if ( (key == K_MWHEELDOWN && keys[K_SHIFT].down) || ( key == K_DOWNARROW ) || ( key == K_KP_DOWNARROW ) ||
		 ( ( tolower(key) == 'n' ) && keys[K_CTRL].down ) ) {
		historyLine++;
		if (historyLine >= nextHistoryLine) {
			historyLine = nextHistoryLine;
			Field_Clear( &g_consoleField );
			g_consoleField.widthInChars = g_console_field_width;
			return;
		}
		g_consoleField = historyEditLines[ historyLine % COMMAND_HISTORY ];
		return;
	}

	// console scrolling
	if ( key == K_PGUP ) {
		Con_PageUp();
		return;
	}

	if ( key == K_PGDN) {
		Con_PageDown();
		return;
	}

	if ( key == K_MWHEELUP) {	//----(SA)	added some mousewheel functionality to the console
		Con_PageUp();
		if(keys[K_CTRL].down) {	// hold <ctrl> to accelerate scrolling
			Con_PageUp();
			Con_PageUp();
		}
		return;
	}

	if ( key == K_MWHEELDOWN) {	//----(SA)	added some mousewheel functionality to the console
		Con_PageDown();
		if(keys[K_CTRL].down) {	// hold <ctrl> to accelerate scrolling
			Con_PageDown();
			Con_PageDown();
		}
		return;
	}

	// ctrl-home = top of console
	if ( key == K_HOME && keys[K_CTRL].down ) {
		Con_Top();
		return;
	}

	// ctrl-end = bottom of console
	if ( key == K_END && keys[K_CTRL].down ) {
		Con_Bottom();
		return;
	}

	// pass to the normal editline routine
	Field_KeyDownEvent( &g_consoleField, key );
}

//============================================================================


/*
================
Message_Key

In game talk message
================
*/
void Message_Key( int key ) {

	char	buffer[MAX_STRING_CHARS];


	if (key == K_ESCAPE) {
		Key_SetCatcher( Key_GetCatcher( ) & ~KEYCATCH_MESSAGE );
		Field_Clear( &chatField );
		return;
	}

	if ( key == K_ENTER || key == K_KP_ENTER )
	{
		if ( chatField.buffer[0] && clc.state == CA_ACTIVE ) {
			if (chat_playerNum != -1 )

				Com_sprintf( buffer, sizeof( buffer ), "tell %i \"%s\"\n", chat_playerNum, chatField.buffer );

			else if (chat_team)

				Com_sprintf( buffer, sizeof( buffer ), "say_team \"%s\"\n", chatField.buffer );
			else
				Com_sprintf( buffer, sizeof( buffer ), "say \"%s\"\n", chatField.buffer );



			CL_AddReliableCommand(buffer, qfalse);
		}
		Key_SetCatcher( Key_GetCatcher( ) & ~KEYCATCH_MESSAGE );
		Field_Clear( &chatField );
		return;
	}

	Field_KeyDownEvent( &chatField, key );
}

//============================================================================


qboolean Key_GetOverstrikeMode( void ) {
	return key_overstrikeMode;
}


void Key_SetOverstrikeMode( qboolean state ) {
	key_overstrikeMode = state;
}


/*
===================
Key_IsDown
===================
*/
qboolean Key_IsDown( int keynum ) {
	if ( keynum < 0 || keynum >= MAX_KEYS ) {
		return qfalse;
	}

	return keys[keynum].down;
}

/*
===================
Key_StringToKeynum

Returns a key number to be used to index keys[] by looking at
the given string.  Single ascii characters return themselves, while
the K_* names are matched up.

0x11 will be interpreted as raw hex, which will allow new controlers

to be configured even if they don't have defined names.
===================
*/
int Key_StringToKeynum( char *str ) {
	keyname_t	*kn;
	int			n;
	
	if ( !str || !str[0] ) {
		return -1;
	}
	if ( !str[1] ) {
		return tolower( str[0] );
	}

	// check for hex code
	n = Com_HexStrToInt( str );
	if ( n >= 0 && n < MAX_KEYS ) {
		return n;
	}

	// scan for a text match
	for ( kn=keynames ; kn->name ; kn++ ) {
		if ( !Q_stricmp( str,kn->name ) )
			return kn->keynum;
	}

	return -1;
}

/*
===================
Key_KeynumToString

Returns a string (either a single ascii char, a K_* name, or a 0x11 hex string) for the
given keynum.
===================
*/
char *Key_KeynumToString( int keynum ) {
	keyname_t	*kn;	
	static	char	tinystr[5];
	int			i, j;

	if ( keynum == -1 ) {
		return "<KEY NOT FOUND>";
	}

	if ( keynum < 0 || keynum >= MAX_KEYS ) {
		return "<OUT OF RANGE>";
	}

	// check for printable ascii (don't use quote)
	if ( keynum > 32 && keynum < 127 && keynum != '"' && keynum != ';' ) {
		tinystr[0] = keynum;
		tinystr[1] = 0;
		return tinystr;
	}

	// check for a key string
	for ( kn=keynames ; kn->name ; kn++ ) {
		if (keynum == kn->keynum) {
			return kn->name;
		}
	}

	// make a hex string
	i = keynum >> 4;
	j = keynum & 15;

	tinystr[0] = '0';
	tinystr[1] = 'x';
	tinystr[2] = i > 9 ? i - 10 + 'a' : i + '0';
	tinystr[3] = j > 9 ? j - 10 + 'a' : j + '0';
	tinystr[4] = 0;

	return tinystr;
}


/*
===================
Key_SetBinding
===================
*/
void Key_SetBinding( int keynum, const char *binding ) {
	if ( keynum < 0 || keynum >= MAX_KEYS ) {
		return;
	}

	// free old bindings
	if ( keys[ keynum ].binding ) {
		Z_Free( keys[ keynum ].binding );
	}
		
	// allocate memory for new binding
	keys[keynum].binding = CopyString( binding );

	// consider this like modifying an archived cvar, so the
	// file write will be triggered at the next opportunity
	cvar_modifiedFlags |= CVAR_ARCHIVE;
}


/*
===================
Key_GetBinding
===================
*/
char *Key_GetBinding( int keynum ) {
	if ( keynum < 0 || keynum >= MAX_KEYS ) {
		return "";
	}

	return keys[ keynum ].binding;
}

/* 
===================
Key_GetKey
===================
*/

int Key_GetKey(const char *binding) {
  int i;

  if (binding) {
  	for (i=0 ; i < MAX_KEYS ; i++) {
      if (keys[i].binding && Q_stricmp(binding, keys[i].binding) == 0) {
        return i;
      }
    }
  }
  return -1;
}

/*
===================
Key_Unbind_f
===================
*/
void Key_Unbind_f (void)
{
	int		b;

	if (Cmd_Argc() != 2)
	{
		Com_Printf ("unbind <key> : remove commands from a key\n");
		return;
	}
	
	b = Key_StringToKeynum (Cmd_Argv(1));
	if (b==-1)
	{
		Com_Printf ("\"%s\" isn't a valid key\n", Cmd_Argv(1));
		return;
	}

	Key_SetBinding (b, "");
}

/*
===================
Key_Unbindall_f
===================
*/
void Key_Unbindall_f (void)
{
	int		i;
	
	for (i=0 ; i < MAX_KEYS; i++)
		if (keys[i].binding)
			Key_SetBinding (i, "");
}


/*
===================
Key_Bind_f
===================
*/
void Key_Bind_f (void)
{
	int			i, c, b;
	char		cmd[1024];
	
	c = Cmd_Argc();

	if (c < 2)
	{
		Com_Printf ("bind <key> [command] : attach a command to a key\n");
		return;
	}
	b = Key_StringToKeynum (Cmd_Argv(1));
	if (b==-1)
	{
		Com_Printf ("\"%s\" isn't a valid key\n", Cmd_Argv(1));
		return;
	}

	if (c == 2)
	{
		if (keys[b].binding && keys[b].binding[0])
			Com_Printf ("\"%s\" = \"%s\"\n", Key_KeynumToString(b), keys[b].binding );
		else
			Com_Printf ("\"%s\" is not bound\n", Key_KeynumToString(b) );
		return;
	}
	
// copy the rest of the command line
	cmd[0] = 0;		// start out with a null string
	for (i=2 ; i< c ; i++)
	{
		strcat (cmd, Cmd_Argv(i));
		if (i != (c-1))
			strcat (cmd, " ");
	}

	Key_SetBinding (b, cmd);
}

/*
============
Key_WriteBindings

Writes lines containing "bind key value"
============
*/
void Key_WriteBindings( fileHandle_t f ) {
	int		i;

	FS_Printf (f, "unbindall\n" );

	for (i=0 ; i<MAX_KEYS ; i++) {
		if (keys[i].binding && keys[i].binding[0] ) {
			FS_Printf (f, "bind %s \"%s\"\n", Key_KeynumToString(i), keys[i].binding);

		}

	}
}


/*
============
Key_Bindlist_f

============
*/
void Key_Bindlist_f( void ) {
	int		i;

	for ( i = 0 ; i < MAX_KEYS ; i++ ) {
		if ( keys[i].binding && keys[i].binding[0] ) {
			Com_Printf( "%s \"%s\"\n", Key_KeynumToString(i), keys[i].binding );
		}
	}
}

/*
============
Key_KeynameCompletion
============
*/
void Key_KeynameCompletion( void(*callback)(const char *s) ) {
	int		i;

	for( i = 0; keynames[ i ].name != NULL; i++ )
		callback( keynames[ i ].name );
}

/*
====================
Key_CompleteUnbind
====================
*/
static void Key_CompleteUnbind( char *args, int argNum )
{
	if( argNum == 2 )
	{
		// Skip "unbind "
		char *p = Com_SkipTokens( args, 1, " " );

		if( p > args )
			Field_CompleteKeyname( );
	}
}

/*
====================
Key_CompleteBind
====================
*/
static void Key_CompleteBind( char *args, int argNum )
{
	char *p;

	if( argNum == 2 )
	{
		// Skip "bind "
		p = Com_SkipTokens( args, 1, " " );

		if( p > args )
			Field_CompleteKeyname( );
	}
	else if( argNum >= 3 )
	{
		// Skip "bind <key> "
		p = Com_SkipTokens( args, 2, " " );

		if( p > args )
			Field_CompleteCommand( p, qtrue, qtrue );
	}
}

#ifdef __SWITCH__
// Controller layout for keys that have no binding yet, so a q3config.cfg copied
// over from the PC version (which has no controller binds) still gets working
// controls. Keep in sync with misc/switch/baseq3/q3config.cfg.
static const struct { const char *key; const char *cmd; } switchPadBinds[] = {
	{ "PAD0_X",               "+button3" },		// Y: gesture
	{ "PAD0_A",               "centerview; gyrorecenter" },	// B
	{ "PAD0_Y",               "+button2" },			// X: use held item
	{ "PAD0_B",               "+padshift" },		// A
	{ "PAD0_SHIFT_Y",         "+voiprecord" },		// A and X: voice chat
	{ "PAD0_BACK",            "+scores" },
	{ "PAD0_START",           "togglemenu" },
	{ "PAD0_LEFTSHOULDER",    "+movedown" },
	{ "PAD0_RIGHTSHOULDER",   "togglegyro" },
	{ "PAD0_DPAD_UP",         "+weaponwheel" },
	{ "PAD0_DPAD_DOWN",       "+commandwheel" },
	{ "PAD0_LEFTSTICK_CLICK", "+zoom" },
	{ "PAD0_RIGHTSTICK_CLICK","turn180" },
	{ "PAD0_DPAD_LEFT",       "weapprev" },
	{ "PAD0_DPAD_RIGHT",      "weapnext" },
	{ "PAD0_LEFTSTICK_LEFT",  "+moveleft" },
	{ "PAD0_LEFTSTICK_RIGHT", "+moveright" },
	{ "PAD0_LEFTSTICK_UP",    "+forward" },
	{ "PAD0_LEFTSTICK_DOWN",  "+back" },
	{ "PAD0_RIGHTSTICK_LEFT", "+left" },
	{ "PAD0_RIGHTSTICK_RIGHT","+right" },
	{ "PAD0_RIGHTSTICK_UP",   "+lookup" },
	{ "PAD0_RIGHTSTICK_DOWN", "+lookdown" },
	{ "PAD0_LEFTTRIGGER",     "+moveup" },
	{ "PAD0_RIGHTTRIGGER",    "+attack" },
	{ "AUX14",                "weapprev" },		// left Joy-Con SR
	{ "AUX15",                "weapnext" },		// right Joy-Con SL
	{ "AUX16",                "toggleaimassist" },	// right Joy-Con SR
};

// defaults that changed: in a config from before "version" (nx_padbinds), a
// key still on the old one moves to the new one
static const struct { int version; const char *key; const char *was; const char *cmd; } switchPadMoves[] = {
	{ 3, "PAD0_LEFTSTICK_CLICK",  "turn180",      "+zoom" },
	{ 3, "PAD0_RIGHTSTICK_CLICK", "+zoom",        "turn180" },
	{ 4, "AUX13",                 "gyrorecenter", "" },	// left Joy-Con SL
	{ 5, "PAD0_A",                "centerview",   "centerview; gyrorecenter" },
	{ 9, "PAD0_DPAD_UP",          "+zoom",        "+weaponwheel" },
};

// and what is different in Urban Terror
static const struct { const char *key; const char *cmd; } urtPadBinds[] = {
	{ "PAD0_X",               "+button5" },			// Y: reload
	{ "PAD0_Y",               "+button7" },			// X: doors, and picking things up
	{ "PAD0_LEFTSTICK_CLICK", "+button8" },			// sprint
	{ "PAD0_SHIFT_LEFTTRIGGER", "ut_zoomin" },
	{ "PAD0_SHIFT_LEFTSHOULDER", "ut_zoomreset" },
	{ "PAD0_SHIFT_DPAD_UP",   "+button6" },			// bandage
	{ "PAD0_SHIFT_DPAD_RIGHT","+button3" },			// weapon mode
	{ "PAD0_SHIFT_DPAD_DOWN", "ui_selectgear" },
	{ "PAD0_SHIFT_DPAD_LEFT", "ut_itemuse laser" },
};

static qboolean Key_IsUrT( void ) {
	return !Q_stricmp( Cvar_VariableString( "fs_game" ), "q3ut4" );
}

static void Key_BindIfEmpty( const char *key, const char *cmd ) {
	char *current;
	int k = Key_StringToKeynum( (char *)key );

	if ( k < 0 ) {
		return;
	}
	current = Key_GetBinding( k );
	if ( current && current[0] ) {
		return;
	}
	Key_SetBinding( k, cmd );
}

// Takes every controller bind and stick setting back to the Switch ones
static void Key_ClearControllerConfig( void ) {
	static const char *sticks[][2] = {
		{ "in_joystickUseAnalog", "1" },
		{ "j_pitch", "0.005" },  { "j_yaw", "-0.0065" },
		{ "j_forward", "-0.25" }, { "j_side", "0.25" }, { "j_up", "0.25" },
		{ "j_pitch_axis", "3" }, { "j_yaw_axis", "2" },
		{ "j_forward_axis", "1" }, { "j_side_axis", "0" }, { "j_up_axis", "4" },
	};
	int i;

	for ( i = K_PAD0_A; i <= K_PAD0_RIGHTTRIGGER; i++ ) {
		Key_SetBinding( i, "" );
	}
	for ( i = K_AUX13; i <= K_AUX16; i++ ) {
		Key_SetBinding( i, "" );
	}
	for ( i = K_PAD0_SHIFT_A; i <= K_SHIFT_AUX16; i++ ) {
		Key_SetBinding( i, "" );
	}
	for ( i = 0; i < ARRAY_LEN( sticks ); i++ ) {
		Cvar_Set( sticks[i][0], sticks[i][1] );
	}
}

qboolean Key_IsPadKey( int key ) {
	return ( key >= K_PAD0_A && key <= K_PAD0_RIGHTTRIGGER )
		|| ( key >= K_AUX13 && key <= K_AUX16 )
		|| ( key >= K_LJC_FLICK_UP && key <= K_SHIFT_AUX16 );
}

// the default layout, on every button with nothing on it
static void Key_BindPadDefaults( void ) {
	int i;

	if ( Key_IsUrT() ) {
		for ( i = 0; i < ARRAY_LEN( urtPadBinds ); i++ ) {
			Key_BindIfEmpty( urtPadBinds[i].key, urtPadBinds[i].cmd );
		}
	}
	for ( i = 0; i < ARRAY_LEN( switchPadBinds ); i++ ) {
		Key_BindIfEmpty( switchPadBinds[i].key, switchPadBinds[i].cmd );
	}
}

// Urban Terror's layout over the one it shared with Quake 3, except where the
// player has bound something else
static void Key_SwitchToUrTBinds( void ) {
	int i, j;

	for ( i = 0; i < ARRAY_LEN( urtPadBinds ); i++ ) {
		const int	key = Key_StringToKeynum( (char *)urtPadBinds[i].key );
		const char	*now = Key_GetBinding( key );
		const char	*cmd = urtPadBinds[i].cmd;

		if ( !now || !now[0] ) {
			Key_SetBinding( key, cmd );
			continue;
		}
		for ( j = 0; j < ARRAY_LEN( switchPadBinds ); j++ ) {
			if ( Key_StringToKeynum( (char *)switchPadBinds[j].key ) == key && !Q_stricmp( now, switchPadBinds[j].cmd ) ) {
				Key_SetBinding( key, cmd );
				break;
			}
		}
	}
}

void Key_ResetPadBinds( void ) {
	int i;

	for ( i = 0; i < MAX_KEYS; i++ ) {
		if ( Key_IsPadKey( i ) ) {
			Key_SetBinding( i, "" );
		}
	}
	Key_BindPadDefaults();
}

// Read only bind lines. Running default.cfg here would also apply
// non-input settings and any other commands supplied by the mod.
static qboolean Key_ReadDefaults( char **defaults ) {
	void *file;
	char *line, *next;
	qboolean found = qfalse;

	if ( FS_ReadFile( "default.cfg", &file ) < 0 ) {
		return qfalse;
	}
	for ( line = file; line && *line; line = next ) {
		int key;

		next = strchr( line, '\n' );
		if ( next ) {
			*next++ = '\0';
		}
		Cmd_TokenizeString( line );
		if ( Cmd_Argc() < 3 || Q_stricmp( Cmd_Argv( 0 ), "bind" ) ) {
			continue;
		}
		key = Key_StringToKeynum( Cmd_Argv( 1 ) );
		if ( key < 0 || key >= MAX_KEYS || Key_IsPadKey( key ) ) {
			continue;
		}
		if ( defaults[key] ) {
			Z_Free( defaults[key] );
		}
		defaults[key] = CopyString( Cmd_ArgsFrom( 2 ) );
		found = qtrue;
	}
	FS_FreeFile( file );
	return found;
}

// The active game supplies keyboard and mouse defaults. Switch supplies
// the pad layout. A single action only reclaims its own default keys.
qboolean Key_RestoreBinds( const char *command ) {
	char *defaults[MAX_KEYS] = { NULL };
	int i;

	if ( !Key_ReadDefaults( defaults ) ) {
		Com_Printf( "No binds in default.cfg. Keeping current binds.\n" );
		return qfalse;
	}
	if ( Key_IsUrT() ) {
		for ( i = 0; i < ARRAY_LEN( urtPadBinds ); i++ ) {
			int key = Key_StringToKeynum( (char *)urtPadBinds[i].key );

			if ( key >= 0 ) {
				defaults[key] = CopyString( urtPadBinds[i].cmd );
			}
		}
	}
	Key_PadDefaults( defaults );
	for ( i = 0; i < MAX_KEYS; i++ ) {
		const char *old = Key_GetBinding( i );
		const char *tap = Key_ShiftTapCommand( old );

		// Resetting SHIFT on a button that already has it keeps its tap.
		if ( command && tap && defaults[i] && !Q_stricmp( command, "+padshift" )
			&& !Q_stricmp( defaults[i], command ) ) {
			Z_Free( defaults[i] );
			continue;
		}
		if ( !command || ( defaults[i] && !Q_stricmp( defaults[i], command ) ) ) {
			if ( defaults[i] || ( old && *old ) ) {
				Key_SetBinding( i, defaults[i] ? defaults[i] : "" );
			}
		} else if ( old && !Q_stricmp( old, command ) ) {
			Key_SetBinding( i, "" );
		} else if ( tap && !Q_stricmp( tap, command ) ) {
			Key_SetBinding( i, "+padshift" );
		} else if ( tap && !Q_stricmp( command, "+padshift" ) ) {
			char keep[MAX_STRING_CHARS];

			Q_strncpyz( keep, tap, sizeof( keep ) );
			Key_SetBinding( i, keep );
		}
		if ( defaults[i] ) {
			Z_Free( defaults[i] );
		}
	}
	return qtrue;
}

// the default controller binds, for a player other than the first
void Key_PadDefaults( char **binds ) {
	int		i;

	for ( i = 0; i < ARRAY_LEN( switchPadBinds ); i++ ) {
		const int key = Key_StringToKeynum( (char *)switchPadBinds[i].key );

		if ( key >= 0 && !binds[key] ) {
			binds[key] = CopyString( switchPadBinds[i].cmd );
		}
	}
}

// Another player's binds, or a profile's, from before the layout last changed: the
// buttons that had nothing on them, as Key_SwitchPadBinds_f does for player 1's
void Key_PadUpgrade( char **binds, int version ) {
	int			i;
	qboolean	shift = qfalse, wheel = qfalse;

	// SDL calls the Switch's X button Y. Move the old default only into a free slot.
	if ( version < 16 && !binds[K_PAD0_SHIFT_Y] ) {
		if ( binds[K_PAD0_SHIFT_X] && !Q_stricmp( binds[K_PAD0_SHIFT_X], "+voiprecord" ) ) {
			binds[K_PAD0_SHIFT_Y] = binds[K_PAD0_SHIFT_X];
			binds[K_PAD0_SHIFT_X] = NULL;
		} else if ( version < 15 ) {
			binds[K_PAD0_SHIFT_Y] = CopyString( "+voiprecord" );
		}
	}
	if ( version >= 11 ) {		// 12 to 14 only changed Urban Terror's
		return;
	}
	for ( i = 0; i < MAX_KEYS; i++ ) {
		if ( binds[i] && Key_IsPadKey( i ) ) {
			shift |= Key_IsShiftBind( binds[i] );
			wheel |= !Q_stricmp( binds[i], "+commandwheel" );
		}
	}
	if ( !wheel && !binds[K_PAD0_DPAD_DOWN] ) {
		binds[K_PAD0_DPAD_DOWN] = CopyString( "+commandwheel" );
	}
	if ( !shift && !binds[K_PAD0_B] ) {		// A
		binds[K_PAD0_B] = CopyString( "+padshift" );
	}
}

/*
===================
Key_SwitchPadBinds_f

Binds the controller layout to every controller key that has no binding.
Without arguments it only does this once per config (nx_padbinds is saved
with it), so keys the player unbinds later stay unbound. "force" skips that
check; it runs after default.cfg so Setup > Defaults restores the layout.
===================
*/
static void Key_SwitchPadBinds_f( void ) {
	cvar_t *done = Cvar_Get( "nx_padbinds", "0", CVAR_ARCHIVE | CVAR_NORESTART );
	qboolean force = ( Cmd_Argc() > 1 && !Q_stricmp( Cmd_Argv( 1 ), "force" ) );
	qboolean urt = qfalse;
	int i;

	// Copy before reading default.cfg, which reuses the command tokenizer.
	if ( Cmd_Argc() == 3 && !Q_stricmp( Cmd_Argv( 1 ), "default" ) && Cmd_Argv( 2 )[0] ) {
		char action[MAX_STRING_CHARS];

		Q_strncpyz( action, Cmd_Argv( 2 ), sizeof( action ) );
		CL_NxMenu_FinishBinds();
		Key_RestoreBinds( action );
		return;
	}
	if ( Cmd_Argc() == 2 && !Q_stricmp( Cmd_Argv( 1 ), "all" ) ) {
		CL_NxMenu_FinishBinds();
		Key_RestoreBinds( NULL );
		return;
	}
	// Explicit only. Unlike force, reset also replaces customised buttons.
	if ( Cmd_Argc() == 2 && !Q_stricmp( Cmd_Argv( 1 ), "reset" ) ) {
		CL_NxMenu_FinishBinds();
		Key_ResetPadBinds();
		return;
	}

	// Without a q3config.cfg of its own, Urban Terror starts on Quake 3's, which
	// has everything done but not Urban Terror's layout. So that is kept apart
	if ( !force && Key_IsUrT() ) {
		urt = !Cvar_Get( "nx_padbinds_urt", "0", CVAR_ARCHIVE | CVAR_NORESTART )->integer;
	}

	if ( done->integer >= PADBINDS_VERSION && !force && !urt ) {
		return;
	}

	// OpenArena, Team Arena and mods can come with a q3config.cfg made for a
	// keyboard or another port. One this build never saved is not kept
	if ( !force && !done->integer
		&& ( Q_stricmp( com_basegame->string, BASEGAME ) || Cvar_VariableString( "fs_game" )[0] ) ) {
		Key_ClearControllerConfig();
	}

	// Version 16: physical A + X. Keep a custom destination or an intentional unbind.
	if ( !force && done->integer < 16 ) {
		const char *old = Key_GetBinding( K_PAD0_SHIFT_X );
		const char *dest = Key_GetBinding( K_PAD0_SHIFT_Y );

		if ( old && !Q_stricmp( old, "+voiprecord" ) && ( !dest || !dest[0] ) ) {
			Key_SetBinding( K_PAD0_SHIFT_Y, "+voiprecord" );
			Key_SetBinding( K_PAD0_SHIFT_X, "" );
		}
	}

	if ( !done->integer || force ) {
		Key_BindPadDefaults();
	}
	if ( !force ) {
		for ( i = 0; i < ARRAY_LEN( switchPadMoves ); i++ ) {
			int k = Key_StringToKeynum( (char *)switchPadMoves[i].key );

			if ( done->integer < switchPadMoves[i].version && k >= 0
				&& !Q_stricmp( Key_GetBinding( k ), switchPadMoves[i].was ) ) {
				Key_SetBinding( k, switchPadMoves[i].cmd );
			}
		}
	}

	// version 8: centering is on B and use item on X, as before versions 6 and 7
	// moved them. Only configs from those versions (or with none) can need it,
	// and nothing the player bound is replaced
	if ( !force && done->integer < 8 && ( !done->integer || done->integer >= 6 ) ) {
		const char *a = Key_GetBinding( K_PAD0_B );		// SDL's names are swapped
		const char *b = Key_GetBinding( K_PAD0_A );
		const char *x = Key_GetBinding( K_PAD0_Y );

		if ( !b || !b[0] ) {
			Key_SetBinding( K_PAD0_A, "centerview; gyrorecenter" );
			b = Key_GetBinding( K_PAD0_A );
		}

		// X was left with centering or with nothing, and A with use item
		if ( !Q_stricmp( b, "centerview; gyrorecenter" )
			&& ( !x || !x[0] || !Q_stricmp( x, b ) )
			&& a && !Q_stricmp( a, "+button2" ) ) {
			Key_SetBinding( K_PAD0_Y, "+button2" );
			Key_SetBinding( K_PAD0_B, "" );
		}
	}

	// version 10: D-pad down has the command wheel. It had nothing before
	if ( !force && done->integer && done->integer < 10 ) {
		Key_BindIfEmpty( "PAD0_DPAD_DOWN", "+commandwheel" );
	}

	// version 11: A is SHIFT, unless something else already is, and Urban Terror
	// has a layout of its own
	if ( !force && done->integer && done->integer < 11 ) {
		qboolean	haveShift = qfalse;

		for ( i = 0; i < MAX_KEYS; i++ ) {
			haveShift |= Key_IsPadKey( i ) && Key_IsShiftBind( Key_GetBinding( i ) );
		}
		if ( !haveShift ) {
			Key_BindIfEmpty( "PAD0_B", "+padshift" );
		}
	}

	// version 14: in Urban Terror SHIFT with ZL and L zooms, and the left stick click
	// is sprint. In version 13 that zoomed
	if ( !force && !urt && Key_IsUrT() && done->integer && done->integer < 14 ) {
		if ( !Q_stricmp( Key_GetBinding( K_PAD0_LEFTSTICK_CLICK ), "ut_zoomin" ) ) {
			Key_SetBinding( K_PAD0_LEFTSTICK_CLICK, "+button8" );
		}
		if ( !Q_stricmp( Key_GetBinding( K_PAD0_SHIFT_LEFTSTICK_CLICK ), "ut_zoomreset" ) ) {
			Key_SetBinding( K_PAD0_SHIFT_LEFTSTICK_CLICK, "" );
		}
		Key_BindIfEmpty( "PAD0_SHIFT_LEFTTRIGGER", "ut_zoomin" );
		Key_BindIfEmpty( "PAD0_SHIFT_LEFTSHOULDER", "ut_zoomreset" );
	}

	// Older layouts predate the voice shortcut and shifted face buttons.
	if ( !force && done->integer && done->integer < 15 ) {
		Key_BindIfEmpty( "PAD0_SHIFT_Y", "+voiprecord" );
		Cvar_Set( "in_padshift_face", "1" );
	}

	// Urban Terror's layout. In version 12 weapon mode is off A, and X is for doors
	if ( urt && done->integer ) {
		if ( done->integer == 11 && !Q_stricmp( Key_GetBinding( K_PAD0_B ), "+padshift +button3" ) ) {
			Key_SetBinding( K_PAD0_B, "+padshift" );
		}
		if ( done->integer == 11 && !Q_stricmp( Key_GetBinding( K_PAD0_Y ), "ut_itemuse" ) ) {
			Key_SetBinding( K_PAD0_Y, "+button7" );
		}
		Key_SwitchToUrTBinds();
	}

	if ( !force && !done->integer ) {
		// The original game wrote in_joystick 0 into its configs, which would
		// keep the controller from ever being opened.
		Cvar_Set( "in_joystick", "1" );

		// mouse and gyro aiming start out not inverted, whatever the config said
		// (a negative m_pitch is the game's "invert mouse")
		{
			float pitch = fabsf( Cvar_VariableValue( "m_pitch" ) );

			Cvar_SetValue( "m_pitch", pitch > 0.0f ? pitch : 0.022f );
		}
	}

	if ( !force ) {
		Cvar_Set( "nx_padbinds", va( "%i", PADBINDS_VERSION ) );
	}
	if ( urt ) {
		Cvar_Set( "nx_padbinds_urt", "1" );
	}
}
#endif

#ifdef __SWITCH__
/*
=============================================================================

THE SHIFT LAYER

While a button bound to "+padshift" is held, the D-pad (in_padshift_dpad) and
A/B/X/Y (in_padshift_face) are the K_PAD0_SHIFT_* keys: other buttons, with binds
of their own, that do nothing if they have none. So are L, R, ZL and ZR
(in_padshift_shoulder), the Joy-Cons' side buttons (in_padshift_side) and the stick
clicks (in_padshift_stick), but without a second bind those stay as they are.
A button stays what it was when it was pressed until it is let go, whatever happens
to SHIFT meanwhile.

"+padshift <command>" also does something when the button is only tapped, with
nothing else pressed.

=============================================================================
*/

#define SHIFT_TAP_MS	300		// longer than this is holding it

static struct {
	int			time;	// when it was pressed, 0 if it isn't
	qboolean	used;	// and whether another button has been since
} shiftTap[LOCAL_PLAYERS + 1];

void Key_ShiftUsed( void ) {
	shiftTap[CL_Local_Current()].used = qtrue;
}

// "+padshift [command] <key> <time>". What is held is what counts for the layer,
// so this is only for taps
static void Key_PadShift_f( void ) {
	const int	player = CL_Local_Current();
	const int	argc = Cmd_Argc();
	const int	time = atoi( Cmd_Argv( argc - 1 ) );
	char		command[MAX_STRING_CHARS];
	const char	*key;
	int			i;

	if ( Cmd_Argv( 0 )[0] == '+' ) {
		shiftTap[player].time = time;
		return;
	}
	i = shiftTap[player].time;
	shiftTap[player].time = 0;
	if ( shiftTap[player].used ) {
		shiftTap[player].used = qfalse;
		return;
	}
	if ( argc < 4 || !i || time - i > SHIFT_TAP_MS || Key_GetCatcher() ) {
		return;
	}

	key = Cmd_Argv( argc - 2 );
	command[0] = '\0';
	for ( i = 1; i < argc - 2; i++ ) {
		Q_strcat( command, sizeof( command ), i > 1 ? " " : "" );
		Q_strcat( command, sizeof( command ), Cmd_Argv( i ) );
	}
	if ( command[0] == '+' ) {
		// a press this short still counts: the next move sent to the server has it
		CL_PlayerCommand( va( "%s %s %i; -%s %s %i", command, key, time, command + 1, key, time ) );
	} else {
		CL_PlayerCommand( command );
	}
}

// what a tap does, or NULL
const char *Key_ShiftTapCommand( const char *binding ) {
	static const char	shift[] = "+padshift ";

	if ( !binding || Q_stricmpn( binding, shift, sizeof( shift ) - 1 ) || !binding[sizeof( shift ) - 1] ) {
		return NULL;
	}
	return binding + sizeof( shift ) - 1;
}

/*
===================
Key_ToModMenu, Key_FromModMenu

K_JOY1 to 4 are left out, as menus have a use for them. The motions are on keys
of keyboards for other alphabets
===================
*/
static const struct { int first, last, menu; } modMenuKeys[] = {
	{ K_PAD0_A, K_PAD0_RIGHTTRIGGER, K_JOY5 },
	{ K_PAD0_SHIFT_A, K_PAD0_SHIFT_RIGHTSTICK_CLICK, K_JOY5 + K_PAD0_RIGHTTRIGGER - K_PAD0_A + 1 },
	{ K_LJC_FLICK_UP, K_RJC_TWIST_RIGHT, K_WORLD_0 },
	// (they would run into the side buttons)
	{ K_PAD0_SHIFT_LEFTSHOULDER, K_SHIFT_AUX16, K_WORLD_0 + K_RJC_TWIST_RIGHT - K_LJC_FLICK_UP + 1 },
};

int Key_ToModMenu( int key ) {
	int		i;

	if ( CL_NxMenu_ModMenus() ) {
		for ( i = 0; i < ARRAY_LEN( modMenuKeys ); i++ ) {
			if ( key >= modMenuKeys[i].first && key <= modMenuKeys[i].last ) {
				return key - modMenuKeys[i].first + modMenuKeys[i].menu;
			}
		}
	}
	return key;
}

int Key_FromModMenu( int key ) {
	int		i;

	if ( CL_NxMenu_ModMenus() ) {
		for ( i = 0; i < ARRAY_LEN( modMenuKeys ); i++ ) {
			const int	count = modMenuKeys[i].last - modMenuKeys[i].first + 1;

			if ( key >= modMenuKeys[i].menu && key < modMenuKeys[i].menu + count ) {
				return key - modMenuKeys[i].menu + modMenuKeys[i].first;
			}
		}
	}
	return key;
}

/*
===================
Key_ModMenuBinding

What a menu is told is on a key. It shows the first two keys it finds for each
action, so while no keyboard is in use the keyboard's don't take the place of
the controller's
===================
*/
void Key_ModMenuBinding( int key, char *buf, int size ) {
	const char	*binding, *tap;
	int			i;

	key = Key_FromModMenu( key );
	binding = Key_GetBinding( key );
	if ( !binding ) {
		binding = "";
	}
	if ( binding[0] && CL_NxMenu_ModMenus() ) {
		if ( Key_IsPadKey( key ) ) {
			tap = Key_ShiftTapCommand( binding );
			if ( tap ) {
				binding = tap;
			}
		} else if ( Cvar_VariableIntegerValue( "nx_osk" ) ) {	// 0 with a keyboard
			for ( i = 0; i < MAX_KEYS; i++ ) {
				if ( Key_IsPadKey( i ) && keys[i].binding ) {
					tap = Key_ShiftTapCommand( keys[i].binding );
					if ( !Q_stricmp( tap ? tap : keys[i].binding, binding ) ) {
						binding = "";
						break;
					}
				}
			}
		}
	}
	Q_strncpyz( buf, binding, size );
}

// a menu puts something on a key. They set again everything they show, which
// mustn't take SHIFT off a button that has both
void Key_ModMenuBind( int key, const char *binding ) {
	const char	*tap;

	// Updating a mod's cached rows can write its entire old layout back.
	if ( CL_NxMenu_SyncingBinds() ) {
		return;
	}
	key = Key_FromModMenu( key );
	tap = CL_NxMenu_ModMenus() ? Key_ShiftTapCommand( Key_GetBinding( key ) ) : NULL;
	if ( tap && !Q_stricmp( tap, binding ) ) {
		return;
	}
	Key_SetBinding( key, tap && !binding[0] ? "+padshift" : binding );
}

int Key_ShiftKey( int key ) {
	if ( key >= K_PAD0_A && key <= K_PAD0_Y ) {
		return K_PAD0_SHIFT_A + key - K_PAD0_A;
	}
	if ( key >= K_PAD0_DPAD_UP && key <= K_PAD0_DPAD_RIGHT ) {
		return K_PAD0_SHIFT_DPAD_UP + key - K_PAD0_DPAD_UP;
	}
	if ( key == K_PAD0_LEFTSTICK_CLICK || key == K_PAD0_RIGHTSTICK_CLICK ) {
		return K_PAD0_SHIFT_LEFTSTICK_CLICK + key - K_PAD0_LEFTSTICK_CLICK;
	}
	if ( key == K_PAD0_LEFTSHOULDER || key == K_PAD0_RIGHTSHOULDER ) {
		return K_PAD0_SHIFT_LEFTSHOULDER + key - K_PAD0_LEFTSHOULDER;
	}
	if ( key == K_PAD0_LEFTTRIGGER || key == K_PAD0_RIGHTTRIGGER ) {
		return K_PAD0_SHIFT_LEFTTRIGGER + key - K_PAD0_LEFTTRIGGER;
	}
	if ( key >= K_AUX13 && key <= K_AUX16 ) {
		return K_SHIFT_AUX13 + key - K_AUX13;
	}
	return 0;
}

static qboolean Key_IsFaceOrDpad( int key ) {
	return ( key >= K_PAD0_A && key <= K_PAD0_Y ) || ( key >= K_PAD0_DPAD_UP && key <= K_PAD0_DPAD_RIGHT );
}

// All but the D-pad and A/B/X/Y stay as they are until they have a second bind
qboolean Key_ShiftKeeps( int key, const char *second ) {
	return !Key_IsFaceOrDpad( key ) && ( !second || !second[0] );
}

// whether the setting for a button's group is on
qboolean Key_ShiftGroupOn( int key ) {
	const char	*setting;

	if ( !Key_ShiftKey( key ) ) {
		return qfalse;
	}
	if ( Key_IsFaceOrDpad( key ) ) {
		setting = key <= K_PAD0_Y ? "in_padshift_face" : "in_padshift_dpad";
	} else if ( key == K_PAD0_LEFTSTICK_CLICK || key == K_PAD0_RIGHTSTICK_CLICK ) {
		setting = "in_padshift_stick";
	} else {
		setting = key >= K_AUX13 && key <= K_AUX16 ? "in_padshift_side" : "in_padshift_shoulder";
	}
	return Cvar_VariableIntegerValue( setting ) != 0;
}

qboolean Key_IsShiftBind( const char *binding ) {
	return binding && binding[0] && Q_stristr( binding, "+padshift" ) != NULL;
}

static int	shiftSent[K_SHIFT_AUX16 - K_PAD0_SHIFT_A + 1];	// pressed as this instead
static int	menuShift;			// also counts a modifier held across opening a bind prompt
static qboolean shiftWaiting;	// a fresh press may bind on release
static qboolean menuChord;		// already used this press for a second key

static qboolean Key_ShiftHeld( void ) {
	int		i;

	for ( i = 0; i < MAX_KEYS; i++ ) {
		if ( keys[i].down && Key_IsShiftBind( keys[i].binding ) ) {
			return qtrue;
		}
	}
	return qfalse;
}

// whether a button pressed now is its second key
// (menus, the console and chat have their own uses for the buttons)
qboolean Key_ShiftsNow( int key ) {
	return !Key_GetCatcher() && Key_ShiftGroupOn( key ) && !Key_IsShiftBind( keys[key].binding )
		&& !Key_ShiftKeeps( key, keys[Key_ShiftKey( key )].binding ) && Key_ShiftHeld();
}

// the key a button is, as it is pressed or let go of in a match
static int Key_ShiftedKey( int key, qboolean down ) {
	const int	shifted = Key_ShiftKey( key );
	int			*sent;

	if ( !shifted ) {
		return key;
	}
	sent = &shiftSent[shifted - K_PAD0_SHIFT_A];
	if ( !down ) {
		const int	was = *sent;

		*sent = 0;
		return was ? was : key;
	}
	*sent = 0;

	if ( !Key_ShiftsNow( key ) ) {
		return key;
	}
	Key_ShiftUsed();
	*sent = shifted;
	return shifted;
}
#endif

/*
===================
CL_InitKeyCommands
===================
*/
void CL_InitKeyCommands( void ) {
	// register our functions
	Cmd_AddCommand ("bind",Key_Bind_f);
	Cmd_SetCommandCompletionFunc( "bind", Key_CompleteBind );
	Cmd_AddCommand ("unbind",Key_Unbind_f);
	Cmd_SetCommandCompletionFunc( "unbind", Key_CompleteUnbind );
	Cmd_AddCommand ("unbindall",Key_Unbindall_f);
	Cmd_AddCommand ("bindlist",Key_Bindlist_f);
#ifdef __SWITCH__
	Cmd_AddCommand ("nx_padbinds",Key_SwitchPadBinds_f);
	Cmd_AddCommand ("+padshift",Key_PadShift_f);
	Cmd_AddCommand ("-padshift",Key_PadShift_f);
	Cvar_Get( "in_padshift_dpad", "1", CVAR_ARCHIVE );
	Cvar_Get( "in_padshift_face", "1", CVAR_ARCHIVE );
	Cvar_Get( "in_padshift_shoulder", "1", CVAR_ARCHIVE );
	Cvar_Get( "in_padshift_side", "1", CVAR_ARCHIVE );
	Cvar_Get( "in_padshift_stick", "1", CVAR_ARCHIVE );
#endif
}

/*
===================
CL_BindUICommand

Returns qtrue if bind command should be executed while user interface is shown
===================
*/
static qboolean CL_BindUICommand( const char *cmd ) {
	if ( Key_GetCatcher( ) & KEYCATCH_CONSOLE )
		return qfalse;

	if ( !Q_stricmp( cmd, "toggleconsole" ) )
		return qtrue;
	if ( !Q_stricmp( cmd, "togglemenu" ) )
		return qtrue;

	return qfalse;
}

/*
===================
CL_ParseBinding

Execute the commands in the bind string
===================
*/
void CL_ParseBinding( int key, qboolean down, unsigned time )
{
	char buf[ MAX_STRING_CHARS ], *p = buf, *end;
	qboolean allCommands, allowUpCmds;

	if( clc.state == CA_DISCONNECTED && Key_GetCatcher( ) == 0 )
		return;
	if( !keys[key].binding || !keys[key].binding[0] )
		return;
	Q_strncpyz( buf, keys[key].binding, sizeof( buf ) );

	// run all bind commands if console, ui, etc aren't reading keys
	allCommands = ( Key_GetCatcher( ) == 0 );

	// allow button up commands if in game even if key catcher is set
	allowUpCmds = ( clc.state != CA_DISCONNECTED );

	while( 1 )
	{
		while( isspace( *p ) )
			p++;
		end = strchr( p, ';' );
		if( end )
			*end = '\0';
		if( *p == '+' )
		{
			// button commands add keynum and time as parameters
			// so that multiple sources can be discriminated and
			// subframe corrected
			if ( allCommands || ( allowUpCmds && !down ) ) {
				char cmd[1024];
				Com_sprintf( cmd, sizeof( cmd ), "%c%s %d %d\n",
					( down ) ? '+' : '-', p + 1, key, time );
				Cbuf_AddText( cmd );
			}
		}
		else if( down )
		{
			// normal commands only execute on key press
			if ( allCommands || CL_BindUICommand( p ) ) {
				Cbuf_AddText( p );
				Cbuf_AddText( "\n" );
			}
		}
		if( !end )
			break;
		p = end + 1;
	}
}

/*
===================
CL_KeyDownEvent

Called by CL_KeyEvent to handle a keypress
===================
*/
void CL_KeyDownEvent( int key, unsigned time )
{
	keys[key].down = qtrue;
	keys[key].repeats++;
	if( keys[key].repeats == 1 )
		anykeydown++;

	if( keys[K_ALT].down && key == K_ENTER )
	{
		// don't repeat fullscreen toggle when keys are held down
		if ( keys[K_ENTER].repeats > 1 ) {
			return;
		}

		Cvar_SetValue( "r_fullscreen",
			!Cvar_VariableIntegerValue( "r_fullscreen" ) );
		return;
	}

	// console key is hardcoded, so the user can never unbind it
	if( key == K_CONSOLE || ( keys[K_SHIFT].down && key == K_ESCAPE ) )
	{
		Con_ToggleConsole_f ();
		Key_ClearStates ();
		return;
	}


	// keys can still be used for bound actions
	if ( ( key < 128 || key == K_MOUSE1 ) &&
		( clc.demoplaying || clc.state == CA_CINEMATIC ) && Key_GetCatcher( ) == 0 ) {

		if (Cvar_VariableValue ("com_cameraMode") == 0) {
			Cvar_Set ("nextdemo","");
			key = K_ESCAPE;
		}
	}

	// escape is always handled special
	if ( key == K_ESCAPE ) {
		if ( Key_GetCatcher( ) & KEYCATCH_MESSAGE ) {
			// clear message mode
			Message_Key( key );
			return;
		}

		// escape always gets out of CGAME stuff
		if (Key_GetCatcher( ) & KEYCATCH_CGAME) {
			Key_SetCatcher( Key_GetCatcher( ) & ~KEYCATCH_CGAME );
			VM_Call (cgvm, CG_EVENT_HANDLING, CGAME_EVENT_NONE);
			return;
		}

		if ( !( Key_GetCatcher( ) & KEYCATCH_UI ) ) {
			if ( clc.state == CA_ACTIVE && !clc.demoplaying ) {
				VM_Call( uivm, UI_SET_ACTIVE_MENU, UIMENU_INGAME );
			}
			else if ( clc.state != CA_DISCONNECTED ) {
				CL_Disconnect_f();
				S_StopAllSounds();
				VM_Call( uivm, UI_SET_ACTIVE_MENU, UIMENU_MAIN );
			}
			return;
		}

#ifdef __SWITCH__	// mod menus
		CL_TextBox_KeyDown( key );
#endif
		VM_Call( uivm, UI_KEY_EVENT, key, qtrue );
		return;
	}

#ifdef __SWITCH__
	// While a menu is open the Joy-Con side buttons must not select things,
	// and + acts like Escape (so it also cancels "Waiting for new key").
	if ( ( Key_GetCatcher( ) & KEYCATCH_UI ) && !( Key_GetCatcher( ) & KEYCATCH_CONSOLE ) ) {
		if ( key >= K_AUX13 && key <= K_AUX16 && !CL_NxMenu_WaitingForKey() ) {
			return;
		}
		if ( key == K_PAD0_START ) {
			if ( uivm ) {
				VM_Call( uivm, UI_KEY_EVENT, K_ESCAPE, qtrue );
			}
			return;
		}
	}
#endif

	// send the bound action
	CL_ParseBinding( key, qtrue, time );

	// distribute the key down event to the appropriate handler
	if ( Key_GetCatcher( ) & KEYCATCH_CONSOLE ) {
		Console_Key( key );
	} else if ( Key_GetCatcher( ) & KEYCATCH_UI ) {
		if ( uivm ) {
#ifdef __SWITCH__	// split screen
			CL_Cursor_KeyEvent( key, qtrue );
			key = Key_ToModMenu( key );
#endif
#ifdef __SWITCH__	// mod menus
			if ( CL_TextBox_KeyDown( key ) ) {
				return;
			}
#endif
			VM_Call( uivm, UI_KEY_EVENT, key, qtrue );
		} 
	} else if ( Key_GetCatcher( ) & KEYCATCH_CGAME ) {
		if ( cgvm ) {
			VM_Call( cgvm, CG_KEY_EVENT, key, qtrue );
		} 
	} else if ( Key_GetCatcher( ) & KEYCATCH_MESSAGE ) {
		Message_Key( key );
	} else if ( clc.state == CA_DISCONNECTED ) {
		Console_Key( key );
	}
}

/*
===================
CL_KeyUpEvent

Called by CL_KeyEvent to handle a keyrelease
===================
*/
void CL_KeyUpEvent( int key, unsigned time )
{
	keys[key].repeats = 0;
	keys[key].down = qfalse;
	anykeydown--;

	if (anykeydown < 0) {
		anykeydown = 0;
	}

	// don't process key-up events for the console key
	if ( key == K_CONSOLE || ( key == K_ESCAPE && keys[K_SHIFT].down ) )
		return;

	//
	// key up events only perform actions if the game key binding is
	// a button command (leading + sign).  These will be processed even in
	// console mode and menu mode, to keep the character from continuing
	// an action started before a mode switch.
	//
	CL_ParseBinding( key, qfalse, time );

	if ( Key_GetCatcher( ) & KEYCATCH_UI && uivm ) {
#ifdef __SWITCH__	// split screen
		CL_Cursor_KeyEvent( key, qfalse );
		key = Key_ToModMenu( key );
#endif
		VM_Call( uivm, UI_KEY_EVENT, key, qfalse );
	} else if ( Key_GetCatcher( ) & KEYCATCH_CGAME && cgvm ) {
		VM_Call( cgvm, CG_KEY_EVENT, key, qfalse );
	}
}

// hands a key to whatever is using them
static void CL_KeyPress( int key, qboolean down, unsigned time ) {
#ifdef __SWITCH__	// mod menus
	if ( CL_NxMenu_KeyEvent( &key, down ) ) {
		return;
	}
	// the trigger picks on a wheel
	if ( ( !down || !Key_GetCatcher() ) && CL_WheelTrigger( key, Key_GetBinding( key ), down ) ) {
		return;
	}
#endif
	if( down )
		CL_KeyDownEvent( key, time );
	else
		CL_KeyUpEvent( key, time );
}

/*
===================
CL_KeyEvent

Called by the system for both key up and key down events
===================
*/
void CL_KeyEvent (int key, qboolean down, unsigned time) {
#ifdef __SWITCH__	// the SHIFT layer
	const qboolean	waiting = CL_NxMenu_WaitingForKey();

	if ( CL_Lobby_Key( key, down ) ) {
		return;
	}

	// A may select the row and stay down for the chord. Only a new press
	// *inside* the prompt may bind the modifier itself when released.
	if ( menuShift && key == menuShift ) {
		if ( !down ) {
			menuShift = 0;
			if ( shiftWaiting ) {
				shiftWaiting = qfalse;
				if ( waiting && !menuChord ) {
					CL_KeyPress( key, qtrue, time );
					CL_KeyPress( key, qfalse, time );
				}
				return;
			}
		} else if ( waiting || shiftWaiting || menuChord ) {
			return;
		}
	} else if ( down && key == K_ENTER && menuShift == K_PAD0_B && ( shiftWaiting || menuChord )
		&& ( Key_GetCatcher() & KEYCATCH_UI ) && Key_IsUrT() ) {
		// A repeated menu click from the same press must not reopen capture.
		return;
	} else if ( waiting && menuShift && down && Key_ShiftGroupOn( key ) ) {
		menuChord = qtrue;
		CL_KeyPress( Key_ShiftKey( key ), qtrue, time );
		CL_KeyPress( Key_ShiftKey( key ), qfalse, time );
		return;
	} else if ( down && ( Key_GetCatcher() & KEYCATCH_UI ) && Key_IsPadKey( key )
		&& Key_IsShiftBind( Key_GetBinding( key ) ) ) {
		menuShift = key;
		menuChord = qfalse;
		shiftWaiting = waiting;
		if ( waiting ) {
			return;
		}
	}
	key = Key_ShiftedKey( key, down );
#endif
	CL_KeyPress( key, down, time );
}

/*
===================
CL_CharEvent

Normal keyboard characters, already shifted / capslocked / etc
===================
*/
void CL_CharEvent( int key ) {
#ifdef __SWITCH__	// split screen
	if ( CL_Lobby_Open() && !( Key_GetCatcher() & KEYCATCH_CONSOLE ) ) {
		return;
	}
#endif
	// delete is not a printable character and is
	// otherwise handled by Field_KeyDownEvent
	if ( key == 127 ) {
		return;
	}

	// distribute the key down event to the appropriate handler
	if ( Key_GetCatcher( ) & KEYCATCH_CONSOLE )
	{
		Field_CharEvent( &g_consoleField, key );
	}
	else if ( Key_GetCatcher( ) & KEYCATCH_UI )
	{
#ifdef __SWITCH__	// mod menus
		CL_TextBox_Char();
#endif
		VM_Call( uivm, UI_KEY_EVENT, key | K_CHAR_FLAG, qtrue );
	}
	else if ( Key_GetCatcher( ) & KEYCATCH_MESSAGE ) 
	{
		Field_CharEvent( &chatField, key );
	}
	else if ( clc.state == CA_DISCONNECTED )
	{
		Field_CharEvent( &g_consoleField, key );
	}
}


/*
===================
Key_ClearStates
===================
*/
void Key_ClearStates (void)
{
	int		i;

	anykeydown = 0;

	for ( i=0 ; i < MAX_KEYS ; i++ ) {
		if ( keys[i].down ) {
			CL_KeyEvent( i, qfalse, 0 );

		}
		keys[i].down = 0;
		keys[i].repeats = 0;
	}
#ifdef __SWITCH__	// the SHIFT layer
	Com_Memset( shiftSent, 0, sizeof( shiftSent ) );
	menuShift = 0;
	menuChord = shiftWaiting = qfalse;
#endif
}

static int keyCatchers = 0;

/*
====================
Key_GetCatcher
====================
*/
int Key_GetCatcher( void ) {
	return keyCatchers;
}

/*
====================
Key_SetCatcher
====================
*/
void Key_SetCatcher( int catcher ) {
	// If the catcher state is changing, clear all key states
#ifdef __SWITCH__	// split screen
	// (which are player 1's)
	if( catcher != keyCatchers && CL_Local_Current( ) == 1 )
#else
	if( catcher != keyCatchers )
#endif
		Key_ClearStates( );

	keyCatchers = catcher;
}

#ifdef __SWITCH__	// split screen
// each local player has their own: one can be in a menu while another plays
int Key_SwapCatcher( int catcher ) {
	const int	was = keyCatchers;

	keyCatchers = catcher;
	return was;
}

// and binds of their own, for the menus
void Key_SwapBindings( char **bindings ) {
	int		i;

	for ( i = 0; i < MAX_KEYS; i++ ) {
		char	*was = keys[i].binding;

		keys[i].binding = bindings[i];
		bindings[i] = was;
	}
}
#endif

// This must not exceed MAX_CMD_LINE
#define			MAX_CONSOLE_SAVE_BUFFER	1024
#define			CONSOLE_HISTORY_FILE    "q3history"
static char	consoleSaveBuffer[ MAX_CONSOLE_SAVE_BUFFER ];
static int	consoleSaveBufferSize = 0;

/*
================
CL_LoadConsoleHistory

Load the console history from CONSOLE_HISTORY_FILE
================
*/
void CL_LoadConsoleHistory( void )
{
	char					*token, *text_p;
	int						i, numChars, numLines = 0;
	fileHandle_t	f;

	consoleSaveBufferSize = FS_FOpenFileRead( CONSOLE_HISTORY_FILE, &f, qfalse );
	if( !f )
	{
		Com_Printf( "Couldn't read %s.\n", CONSOLE_HISTORY_FILE );
		return;
	}

	if( consoleSaveBufferSize < MAX_CONSOLE_SAVE_BUFFER &&
			FS_Read( consoleSaveBuffer, consoleSaveBufferSize, f ) == consoleSaveBufferSize )
	{
		consoleSaveBuffer[consoleSaveBufferSize] = '\0';
		text_p = consoleSaveBuffer;

		for( i = COMMAND_HISTORY - 1; i >= 0; i-- )
		{
			if( !*( token = COM_Parse( &text_p ) ) )
				break;

			historyEditLines[ i ].cursor = atoi( token );

			if( !*( token = COM_Parse( &text_p ) ) )
				break;

			historyEditLines[ i ].scroll = atoi( token );

			if( !*( token = COM_Parse( &text_p ) ) )
				break;

			numChars = atoi( token );
			text_p++;
			if( numChars > ( strlen( consoleSaveBuffer ) -	( text_p - consoleSaveBuffer ) ) )
			{
				Com_DPrintf( S_COLOR_YELLOW "WARNING: probable corrupt history\n" );
				break;
			}
			Com_Memcpy( historyEditLines[ i ].buffer,
					text_p, numChars );
			historyEditLines[ i ].buffer[ numChars ] = '\0';
			text_p += numChars;

			numLines++;
		}

		memmove( &historyEditLines[ 0 ], &historyEditLines[ i + 1 ],
				numLines * sizeof( field_t ) );
		for( i = numLines; i < COMMAND_HISTORY; i++ )
			Field_Clear( &historyEditLines[ i ] );

		historyLine = nextHistoryLine = numLines;
	}
	else
		Com_Printf( "Couldn't read %s.\n", CONSOLE_HISTORY_FILE );

	FS_FCloseFile( f );
}

/*
================
CL_SaveConsoleHistory

Save the console history into CONSOLE_HISTORY_FILE
so that it persists across invocations of q3
================
*/
void CL_SaveConsoleHistory( void )
{
	int						i;
	int						lineLength, saveBufferLength, additionalLength;
	fileHandle_t	f;

	consoleSaveBuffer[ 0 ] = '\0';

	i = ( nextHistoryLine - 1 ) % COMMAND_HISTORY;
	do
	{
		if( historyEditLines[ i ].buffer[ 0 ] )
		{
			lineLength = strlen( historyEditLines[ i ].buffer );
			saveBufferLength = strlen( consoleSaveBuffer );

			//ICK
			additionalLength = lineLength + strlen( "999 999 999  " );

			if( saveBufferLength + additionalLength < MAX_CONSOLE_SAVE_BUFFER )
			{
				Q_strcat( consoleSaveBuffer, MAX_CONSOLE_SAVE_BUFFER,
						va( "%d %d %d %s ",
						historyEditLines[ i ].cursor,
						historyEditLines[ i ].scroll,
						lineLength,
						historyEditLines[ i ].buffer ) );
			}
			else
				break;
		}
		i = ( i - 1 + COMMAND_HISTORY ) % COMMAND_HISTORY;
	}
	while( i != ( nextHistoryLine - 1 ) % COMMAND_HISTORY );

	consoleSaveBufferSize = strlen( consoleSaveBuffer );

	f = FS_FOpenFileWrite( CONSOLE_HISTORY_FILE );
	if( !f )
	{
		Com_Printf( "Couldn't write %s.\n", CONSOLE_HISTORY_FILE );
		return;
	}

	if( FS_Write( consoleSaveBuffer, consoleSaveBufferSize, f ) < consoleSaveBufferSize )
		Com_Printf( "Couldn't write %s.\n", CONSOLE_HISTORY_FILE );

	FS_FCloseFile( f );
}
