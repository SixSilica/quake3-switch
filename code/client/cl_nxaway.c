/*
===========================================================================
While the player is in the Switch's HOME menu, or typing on its keyboard.

The system stops a program behind the HOME menu, and its keyboard is only done when it
is closed. A match with other people would stop with them: everyone gets "Connection
Interrupted". So with others in it, the game goes on. It can't be seen or heard then, and
nobody plays, but the server runs, and one it has joined still hears from it.

On its own it stops as before, which is a pause that nobody else minds. Sleep mode stops
everything, as the whole Switch stops.

This program is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free Software
Foundation; either version 2 of the License, or (at your option) any later
version.
===========================================================================
*/

#include "client.h"

#ifdef __SWITCH__	// background

#ifdef USE_LOCAL_HEADERS
#	include "SDL.h"
#	include "SDL_thread.h"
#else
#	include <SDL.h>
#	include <SDL_thread.h>
#endif

#define KEYBOARD_TEXT		2048
#define KEYBOARD_CATCHERS	( KEYCATCH_CONSOLE | KEYCATCH_MESSAGE | KEYCATCH_UI )

static cvar_t	*nx_keepRunning;
static away_t	away;

static struct {
	SDL_Thread	*thread;			// there while the keyboard is up
	SDL_sem		*done;
	qboolean	finished;			// what was typed waits for its player's turn
	int			finishedTime;

	int			player;
	int			catcher;			// where the text goes, and what was there
	qboolean	known, canEnter;
	char		before[1024];

	// the thread's
	char		text[KEYBOARD_TEXT];
	int			maxChars;
	qboolean	numbers;
	qboolean	ok;
} keyboard;

/*
===============
CL_KeepRunning

Whether other people would notice if the game stopped
===============
*/
qboolean CL_KeepRunning( void ) {
	if ( !nx_keepRunning || !nx_keepRunning->integer ) {
		return qfalse;
	}
	if ( com_sv_running->integer ) {
		return SV_HasRemotePlayers();
	}
	return clc.state >= CA_CONNECTING && clc.state <= CA_ACTIVE && !clc.demoplaying;
}

// for the whole frame
away_t CL_Away( void ) {
	return away;
}

/*
=============================================================================

THE KEYBOARD

=============================================================================
*/

// the game has one byte to a character
static void CL_ToUTF8( const char *from, char *to, int size ) {
	int		length = 0;

	for ( ; *from && length < size - 2; from++ ) {
		const byte	c = *from;

		if ( c < 0x80 ) {
			to[length++] = c;
		} else {
			to[length++] = 0xC0 | ( c >> 6 );
			to[length++] = 0x80 | ( c & 0x3F );
		}
	}
	to[length] = '\0';
}

static void CL_FromUTF8( const char *from, char *to, int size ) {
	int		length = 0;

	while ( *from && length < size - 1 ) {
		const byte	c = *from++;

		if ( c < 0x80 ) {
			to[length++] = c;
		} else if ( ( c == 0xC2 || c == 0xC3 ) && ( *from & 0xC0 ) == 0x80 ) {
			to[length++] = ( c << 6 ) | ( *from++ & 0x3F );
		} else {
			// there is no such character in the game
			while ( ( *from & 0xC0 ) == 0x80 ) {
				from++;
			}
		}
	}
	to[length] = '\0';
}

// whether the text still has the place to go that it was typed for
static qboolean CL_Keyboard_SamePlace( void ) {
	if ( ( Key_GetCatcher() & KEYBOARD_CATCHERS ) != keyboard.catcher ) {
		return qfalse;
	}
	if ( !keyboard.known || ( keyboard.catcher & ( KEYCATCH_CONSOLE | KEYCATCH_MESSAGE ) ) ) {
		return qtrue;
	}
	return Cvar_VariableIntegerValue( "nx_textfield" ) && !strcmp( Cvar_VariableString( "nx_field" ), keyboard.before );
}

static void CL_Keyboard_Use( void ) {
	char	text[1024], *enter;
	int		i;

	if ( !CL_Keyboard_SamePlace() ) {
		return;
	}
	if ( !keyboard.ok ) {
		if ( keyboard.known && !keyboard.canEnter && CL_NxMenu_ModMenus() ) {
			CL_TextBox_StopEditing();
		}
		return;
	}
	CL_FromUTF8( keyboard.text, text, sizeof( text ) );
	enter = strchr( text, '\n' );
	if ( enter ) {
		*enter = '\0';
	}
	if ( keyboard.known ) {
		Key_KeyboardDone( text );
	} else {
		for ( i = 0; text[i]; i++ ) {
			CL_CharEvent( (byte)text[i] );
		}
	}
	if ( enter && keyboard.canEnter ) {
		Com_QueueEvent( Sys_Milliseconds(), SE_KEY, K_ENTER, qtrue, 0, NULL );
		Com_QueueEvent( Sys_Milliseconds(), SE_KEY, K_ENTER, qfalse, 0, NULL );
	}
}

static int CL_Keyboard_Thread( void *data ) {
	keyboard.ok = IN_SwitchKeyboard( keyboard.text, sizeof( keyboard.text ), keyboard.maxChars,
		keyboard.numbers, keyboard.canEnter );
	SDL_SemPost( keyboard.done );
	return 0;
}

/*
===============
CL_Keyboard_f

"showosk": the console's keyboard, with the text that is there now
===============
*/
static void CL_Keyboard_f( void ) {
	if ( keyboard.thread || keyboard.finished ) {
		return;
	}

	keyboard.known = Key_KeyboardText( keyboard.before, sizeof( keyboard.before ), &keyboard.maxChars, &keyboard.numbers );
	keyboard.catcher = Key_GetCatcher() & KEYBOARD_CATCHERS;
	// a box in a menu is one line. Elsewhere, enter on the keyboard also counts
	keyboard.canEnter = !keyboard.known || ( keyboard.catcher & ( KEYCATCH_CONSOLE | KEYCATCH_MESSAGE ) );
	keyboard.player = CL_Local_Current();
	keyboard.ok = qfalse;
	CL_ToUTF8( keyboard.before, keyboard.text, sizeof( keyboard.text ) );
#ifdef USE_VOIP
	CL_Voip_Reset();
#endif
	IN_KeyboardOpening();

	if ( CL_KeepRunning() ) {
		if ( !keyboard.done ) {
			keyboard.done = SDL_CreateSemaphore( 0 );
		}
		if ( keyboard.done ) {
			keyboard.thread = SDL_CreateThread( CL_Keyboard_Thread, "keyboard", NULL );
		}
		if ( keyboard.thread ) {
			away = MAX( away, AWAY_KEYBOARD );
			return;
		}
		Com_DPrintf( "No thread for the keyboard: %s\n", SDL_GetError() );
	}

	// everything waits for it
	keyboard.ok = IN_SwitchKeyboard( keyboard.text, sizeof( keyboard.text ), keyboard.maxChars,
		keyboard.numbers, keyboard.canEnter );
	CL_Keyboard_Use();
	IN_KeyboardClosed();
}

/*
===============
CL_Keyboard_Collect

On a player's turn: what they typed, if they are done. qtrue if they were
===============
*/
qboolean CL_Keyboard_Collect( void ) {
	if ( !keyboard.finished || keyboard.player != CL_Local_Current() ) {
		return qfalse;
	}
	keyboard.finished = qfalse;
	CL_Keyboard_Use();
	return qtrue;
}

/*
===============
CL_AwayFrame

At the start of a frame's input. Whether, and why, there is none
===============
*/
away_t CL_AwayFrame( void ) {
	if ( keyboard.thread && SDL_SemTryWait( keyboard.done ) == 0 ) {
		SDL_WaitThread( keyboard.thread, NULL );
		keyboard.thread = NULL;
		keyboard.finished = qtrue;
		keyboard.finishedTime = cls.realtime;
	}
	CL_Keyboard_Collect();
	// the menu of one of the other players may be gone by now
	if ( keyboard.finished && cls.realtime - keyboard.finishedTime > 500 ) {
		keyboard.finished = qfalse;
	}

	away = Sys_InBackground();
	if ( keyboard.thread ) {
		away = MAX( away, AWAY_KEYBOARD );
	}
#ifdef USE_VOIP
	if ( away ) {
		CL_Voip_Reset();
	}
#endif
	return away;
}

void CL_Away_Init( void ) {
	nx_keepRunning = Cvar_Get( "nx_keepRunning", "1", CVAR_ARCHIVE );
	Cmd_AddCommand( "showosk", CL_Keyboard_f );
}

void CL_Away_Shutdown( qboolean quit ) {
	Cmd_RemoveCommand( "showosk" );
	if ( quit && keyboard.thread ) {
		IN_CloseKeyboard();
		if ( SDL_SemWaitTimeout( keyboard.done, 5000 ) == 0 ) {
			SDL_WaitThread( keyboard.thread, NULL );
			keyboard.thread = NULL;
		}
	}
}

#endif
