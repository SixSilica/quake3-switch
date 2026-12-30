/*
===========================================================================
An icon next to names, for what someone is playing with.

The original game code passes a player's "color1" on to everyone as plain text
("c1"), and every game reads only the number in it. So a tag is added after the
number in what is sent: "4n" for a controller on a Switch, "4km" for a keyboard and
mouse, and "4gp" for other gamepads (sent by other ports). That works on ordinary
servers.

What the game code gets is a copy of the list of players, with a letter of our own
before the names of those with a tag. When it draws that letter, the icon is drawn
in its place. On a scoreboard with heads it goes to the left of the head instead,
what was there moves over, and the name moves back to where it was. The real names aren't touched, so votes, chat
commands, demos and the menus never see any of this. It needs nothing from the
game's own code, which servers with sv_pure 1 insist on.

On servers with voice chat, each name also ends with a letter for whose it is. That
is never seen, and a speaker is drawn in its place while they talk, or to the right
of their head on the scoreboard. So nobody's name has to change when they do.

This program is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free Software
Foundation; either version 2 of the License, or (at your option) any later
version.
===========================================================================
*/

#include "client.h"

// (the microphone is for servers with voice chat, in the menus)
enum { ICON_NONE, ICON_SWITCH, ICON_GAMEPAD, ICON_KEYBOARD, ICON_MICROPHONE, ICON_SPEAKER, NUM_ICONS };

// cl_controllerIcons
enum { SHOW_NONE, SHOW_ALL, SHOW_SCOREBOARD, SHOW_NAMES };

// The letters. Nobody can put one of these in a name, as the network code turns
// everything from 128 up into a "."
#define ICON_LETTERS		0x90
// Team Arena and Urban Terror can only draw the first 128. These are ones that no text uses
#define ICON_LETTERS_LOW	0x1c
// the speaker's own, which is only for the console
#define SPEAKER_LETTER		( ICON_LETTERS + ICON_SPEAKER - 1 )
#define SPEAKER_LETTER_LOW	0x1b

// The letters for whose name it is. The first few of each are for the players after
// the ones there are letters for: one of those, and then another letter
#define OWNER_GROUPS		2
#define OWNER_GROUPS_LOW	3
static const byte	ownerLetters[] = {
	0x80, 0x81, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89, 0x8a, 0x8b, 0x8c, 0x8d, 0x8e, 0x8f,
	0x95, 0x96, 0x97, 0x98, 0x99, 0x9a, 0x9b, 0x9c, 0x9d, 0x9e, 0x9f
};
static const byte	ownerLettersLow[] = {	// not tab, newline, or the one that chat starts with
	0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x0b, 0x0c, 0x0e, 0x0f,
	0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x1a
};

#define SCORES_FADE		300		// ms that a scoreboard takes to go away

#define TAG_SETTLE		3000	// ms that a mouse or controller has to stay in use
#define TAG_INTERVAL	10000	// ms between telling the server

// the original scoreboard, on its 640x480 screen
#define ROW_ICONS_X		80		// flags, bot skill, handicap, wins and losses, "READY"
#define ROW_HEAD_X		112
#define ROW_TEXT_X		160
#define ROW_NAME		15		// letters before a name, at least
#define BIG_HEAD		48		// with few players. With many it is 16
#define MAX_ROWS		32

#define URT_WORN		3		// how many things an Urban Terror player can wear

static const int	iconSizes[] = { 16, 32, 64 };

#define NUM_SIZES		( (int)ARRAY_LEN( iconSizes ) )

typedef struct {
	float	y;
	int		head;		// how big the player's head is
	float	textX;		// where its text starts
} row_t;

typedef struct {
	row_t	rows[MAX_ROWS], last[MAX_ROWS];	// with an icon, in this frame and the one before
	int		numRows, numLast;
	qboolean	held;		// the button for it is down
	int			heldTime;	// or was until then
} board_t;

static cvar_t		*cl_controllerTag;
static cvar_t		*cl_controllerIcons;

static qhandle_t	iconShaders[NUM_ICONS][NUM_SIZES];
static qhandle_t	charShader;			// the game's letters
static int			letters = ICON_LETTERS;

static float		gameColor[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
static qboolean		ownColor;

static board_t		boards[5];			// each local player runs a copy of the game
static row_t		head;				// the last one drawn
static struct {
	float	x, y;			// the last letter of a line with one of ours in it
	float	by;				// how far the rest of it moves back, 0 for not at all
	float	reach;			// how many letters away the next one can be
} pullBack;

static qboolean		owners;				// names end with whose they are
static qboolean		modded;

static qboolean		onPad = qtrue;		// what player 1 was last using
static int			onPadSince;
static qboolean		taggedPad = qtrue;	// and what the server was told
static int			taggedTime;

/*
=============================================================================

SENDING

=============================================================================
*/

// whether player 1 is on a controller
static qboolean CL_Icons_OnPad( void ) {
#ifdef __SWITCH__	// split screen
	return CL_ControllerOnly() || ( CL_Split_PlayerPad( 1 ) >= 0 && !IN_MouseInUse() );
#else
	return qfalse;
#endif
}

static const char *CL_Icons_Tag( void ) {
	if ( !cl_controllerTag->integer ) {
		return "";
	}
#ifdef __SWITCH__	// split screen
	if ( CL_Local_Current() > 1 || CL_ControllerOnly() ) {
		return "n";
	}
#endif
	return taggedPad ? "n" : "km";
}

static qboolean CL_Icons_IsUrT( void ) {
	return !Q_stricmp( FS_GetCurrentGameDir(), "q3ut4" );
}

/*
===================
CL_Icons_AddUrTTag

Urban Terror doesn't pass on color1, but it does the names of the three things each
team's players can wear, separated by commas. It ignores one it doesn't know, so the
tag goes after what the player wears, if there is room
===================
*/
static void CL_Icons_AddUrTTag( char *info ) {
	static const char *const	keys[] = { "funred", "funblue", "funfree" };
	char		value[MAX_INFO_VALUE], out[MAX_INFO_VALUE];
	char		*item, *next;
	int			i, items;

	for ( i = 0; i < ARRAY_LEN( keys ); i++ ) {
		Q_strncpyz( value, Info_ValueForKey( info, keys[i] ), sizeof( value ) );
		out[0] = '\0';
		items = 0;
		for ( item = value; item; item = next ) {
			next = strchr( item, ',' );
			if ( next ) {
				*next++ = '\0';
			}
			// not a tag that someone put there
			if ( item[0] && !( item[0] >= '0' && item[0] <= '9' ) ) {
				Q_strcat( out, sizeof( out ), va( "%s%s", items ? "," : "", item ) );
				items++;
			}
		}
		if ( CL_Icons_Tag()[0] && items < URT_WORN ) {
			Q_strcat( out, sizeof( out ), va( "%s4%s", items ? "," : "", CL_Icons_Tag() ) );
		}
		if ( strcmp( out, Info_ValueForKey( info, keys[i] ) ) && strlen( info ) + 24 < MAX_INFO_STRING ) {
			Info_SetValueForKey( info, keys[i], out );
		}
	}
}

/*
===================
CL_Icons_AddTag

To a player's settings (MAX_INFO_STRING), as they are about to be sent
===================
*/
void CL_Icons_AddTag( char *info ) {
	const char	*key = "color1";
	char		value[MAX_INFO_VALUE];

	if ( CL_Icons_IsUrT() ) {
		CL_Icons_AddUrTTag( info );
		return;
	}
	if ( CL_IsCPMA() ) {
		// it passes on its own setting instead: five colors, then anything
		key = "color";
		Q_strncpyz( value, Info_ValueForKey( info, key ), sizeof( value ) );
		if ( strlen( value ) < 5 ) {
			return;
		}
		Com_sprintf( value + 5, sizeof( value ) - 5, "%s%s", CL_Icons_Tag()[0] ? "4" : "", CL_Icons_Tag() );
	} else {
		// only the number, whatever else someone may have put there
		Com_sprintf( value, sizeof( value ), "%i%s", atoi( Info_ValueForKey( info, key ) ),
			CL_Icons_Tag() );
	}

	// one that doesn't fit would be left out altogether
	if ( strcmp( value, Info_ValueForKey( info, key ) ) && strlen( info ) + 16 < MAX_INFO_STRING ) {
		Info_SetValueForKey( info, key, value );
	}
}

/*
===================
CL_Icons_Frame

Picking up a mouse or a controller changes the tag, but not for a single touch
===================
*/
void CL_Icons_Frame( void ) {
	const qboolean	pad = CL_Icons_OnPad();

	if ( pad != onPad ) {
		onPad = pad;
		onPadSince = cls.realtime;
	}
	if ( clc.state < CA_CONNECTED ) {
		taggedPad = onPad;		// sent on connecting
		taggedTime = cls.realtime;
	} else if ( onPad != taggedPad && cls.realtime - onPadSince > TAG_SETTLE
		&& cls.realtime - taggedTime > TAG_INTERVAL ) {
		taggedPad = onPad;
		taggedTime = cls.realtime;
		if ( cl_controllerTag->integer ) {
			cvar_modifiedFlags |= CVAR_USERINFO;
		}
	}
	if ( cl_controllerTag->modified ) {
		cl_controllerTag->modified = qfalse;
		cvar_modifiedFlags |= CVAR_USERINFO;
	}
}

/*
=============================================================================

THE GAME'S LIST OF PLAYERS

=============================================================================
*/

// the icon for a tag with its number
static int CL_Icons_ForTag( const char *s ) {
	if ( *s < '0' || *s > '9' ) {
		return ICON_NONE;
	}
	while ( *s >= '0' && *s <= '9' ) {
		s++;
	}
	return !strcmp( s, "n" ) ? ICON_SWITCH : !strcmp( s, "gp" ) ? ICON_GAMEPAD
		: !strcmp( s, "km" ) ? ICON_KEYBOARD : ICON_NONE;
}

// the icon for a player's configstring
static int CL_Icons_ForPlayer( const char *info ) {
	const char	*s;
	int			i, icon = ICON_NONE;

	if ( CL_Icons_IsUrT() ) {
		for ( i = 0; i < URT_WORN && !icon; i++ ) {
			icon = CL_Icons_ForTag( Info_ValueForKey( info, va( "f%i", i ) ) );
		}
		return icon;
	}

	s = Info_ValueForKey( info, "c1" );
	if ( CL_IsCPMA() ) {
		if ( strlen( s ) <= 5 ) {
			return ICON_NONE;
		}
		s += 5;
	}
	return CL_Icons_ForTag( s );
}

// the name in a player's configstring
static const char *CL_Icons_NameStart( const char *info ) {
	const char	*key, *value;

	while ( *info ) {
		key = *info == '\\' ? info + 1 : info;
		value = strchr( key, '\\' );
		if ( !value ) {
			break;
		}
		value++;
		if ( value - key == 2 && *key == 'n' ) {
			return *value && *value != '\\' ? value : NULL;
		}
		info = value + strcspn( value, "\\" );
	}
	return NULL;
}

/*
===================
CL_Icons_Owner

The player a letter at the end of a name stands for, OWNER_NONE if it isn't one of
those, or OWNER_MORE if the next letter tells
===================
*/
#define OWNER_NONE		-1
#define OWNER_MORE		-2

static const byte *CL_Icons_OwnerLetters( int *count, int *groups ) {
	if ( letters == ICON_LETTERS_LOW ) {
		*count = ARRAY_LEN( ownerLettersLow ) - OWNER_GROUPS_LOW;
		*groups = OWNER_GROUPS_LOW;
		return ownerLettersLow;
	}
	*count = ARRAY_LEN( ownerLetters ) - OWNER_GROUPS;
	*groups = OWNER_GROUPS;
	return ownerLetters;
}

static int	ownerGroup;		// from the letter before

static int CL_Icons_Owner( int ch ) {
	const byte	*list;
	int			i, count, groups;

	if ( !owners ) {
		return OWNER_NONE;
	}
	list = CL_Icons_OwnerLetters( &count, &groups );
	for ( i = 0; i < groups + count && list[i] != ( ch & 255 ); i++ )
		;
	if ( i < groups ) {
		ownerGroup = i + 1;		// (it can come twice, for its shadow)
		return OWNER_MORE;
	}
	if ( i == groups + count ) {
		ownerGroup = 0;
		return OWNER_NONE;
	}
	return ownerGroup * count + i - groups;
}

// and the other way around. Returns how many letters
static int CL_Icons_OwnerText( int client, char *out ) {
	int			count, groups, len = 0;
	const byte	*list = CL_Icons_OwnerLetters( &count, &groups );

	if ( client >= count ) {
		out[len++] = (char)list[client / count - 1];
	}
	out[len++] = (char)list[groups + client % count];
	return len;
}

static qboolean CL_Icons_Talking( int client ) {
#if defined( USE_VOIP ) && defined( __SWITCH__ )
	return client >= 0 && CL_Voip_IsTalking( client );
#else
	return qfalse;
#endif
}

/*
===================
CL_Icons_GameState

Adds the letters to the game's copy. It has room for 16,000 characters, and
names that don't fit go without
===================
*/
void CL_Icons_GameState( gameState_t *gs ) {
	const gameState_t	*from = &cl.gameState;
	int					room = MAX_GAMESTATE_CHARS - from->dataCount;
	int					i, icon, len, count = 1;

	letters = CL_Icons_IsUrT() || !Q_stricmp( FS_GetCurrentGameDir(), "missionpack" ) ? ICON_LETTERS_LOW : ICON_LETTERS;
	modded = Q_stricmp( FS_GetCurrentGameDir(), "baseq3" ) && Q_stricmp( FS_GetCurrentGameDir(), "baseoa" );
	owners = qfalse;

	if ( !iconShaders[ICON_SWITCH][0] ) {
		return;
	}
#if defined( USE_VOIP ) && defined( __SWITCH__ )
	owners = CL_Voip_Enabled();
#endif

	for ( i = 0; i < MAX_CONFIGSTRINGS; i++ ) {
		const char	*s = from->stringData + from->stringOffsets[i];
		const char	*name = NULL;
		const qboolean	player = i >= CS_PLAYERS && i < CS_PLAYERS + MAX_CLIENTS;

		if ( !from->stringOffsets[i] ) {
			continue;
		}
		len = strlen( s );
		icon = player ? CL_Icons_ForPlayer( s ) : ICON_NONE;
		if ( ( icon || ( owners && player ) ) && room >= 3 ) {
			name = CL_Icons_NameStart( s );
		}

		gs->stringOffsets[i] = count;
		if ( name ) {
			Com_Memcpy( gs->stringData + count, s, name - s );
			count += name - s;
			if ( icon ) {
				gs->stringData[count++] = (char)( letters + icon - 1 );
				room--;
			}
			if ( owners && player ) {
				const int	nameLen = strcspn( name, "\\" );
				int			added;

				Com_Memcpy( gs->stringData + count, name, nameLen );
				count += nameLen;
				if ( name[nameLen - 1] != '^' ) {	// that would make it a color
					added = CL_Icons_OwnerText( i - CS_PLAYERS, gs->stringData + count );
					count += added;
					room -= added;
				}
				name += nameLen;
			}
			Com_Memcpy( gs->stringData + count, name, len - ( name - s ) + 1 );
			count += len - ( name - s ) + 1;
		} else {
			Com_Memcpy( gs->stringData + count, s, len + 1 );
			count += len + 1;
		}
	}
	gs->dataCount = count;
}

// whether icons are wanted on scoreboards, or next to names anywhere else
static qboolean CL_Icons_Shown( qboolean scoreboard ) {
	return cl_controllerIcons->integer == SHOW_ALL
		|| cl_controllerIcons->integer == ( scoreboard ? SHOW_SCOREBOARD : SHOW_NAMES );
}

// which icon a letter stands for
static int CL_Icons_ForLetter( int ch ) {
	ch &= 255;
	if ( ch == ( letters == ICON_LETTERS_LOW ? SPEAKER_LETTER_LOW : SPEAKER_LETTER ) ) {
		return ICON_SPEAKER;
	}
	ch -= letters - 1;
	return ch > ICON_NONE && ch < ICON_SPEAKER ? ch : ICON_NONE;
}

// how much of the text where a name starts or ends is ours
int CL_Icons_Skip( const char *s ) {
	int		count = 0;

	while ( s[count] && ( CL_Icons_ForLetter( s[count] ) || CL_Icons_Owner( s[count] ) != OWNER_NONE ) ) {
		count++;
	}
	return count;
}

/*
===================
CL_Icons_Print

For the console, whose letters are half as wide as an icon: makes room for the
other half, or takes the letter out if they are not wanted there. Someone who is
talking as it is printed gets a speaker
===================
*/
const char *CL_Icons_Print( const char *text ) {
	static char	out[MAX_STRING_CHARS * 2];
	int			i, owner;

	for ( i = 0; *text && i < (int)sizeof( out ) - 2; text++ ) {
		owner = CL_Icons_Owner( *text );
		if ( owner != OWNER_NONE ) {
			if ( CL_Icons_Talking( owner ) ) {
				out[i++] = (char)( letters == ICON_LETTERS_LOW ? SPEAKER_LETTER_LOW : SPEAKER_LETTER );
				out[i++] = ' ';
			}
		} else if ( !CL_Icons_ForLetter( *text ) ) {
			out[i++] = *text;
		} else if ( CL_Icons_Shown( qfalse ) ) {
			out[i++] = *text;
			out[i++] = ' ';
		}
	}
	if ( *text ) {
		return NULL;	// too long to be a message with a name in it
	}
	out[i] = '\0';
	return out;
}

/*
=============================================================================

DRAWING

=============================================================================
*/

// in pixels. 0 if there isn't one
static qhandle_t CL_Icons_Shader( int icon, float size ) {
	int		i;

	for ( i = 0; i < NUM_SIZES - 1 && iconSizes[i] < size * 0.9f; i++ )
		;
	return iconShaders[icon][i];
}

/*
===================
CL_Icons_Letter

Draws a letter of the console's or the engine's own text, if it is one of ours
===================
*/
qboolean CL_Icons_Letter( float x, float y, float w, float h, int ch ) {
	const int	icon = CL_Icons_ForLetter( ch );
	float		size;

	if ( !icon || !iconShaders[icon][0] ) {
		return qfalse;
	}
	if ( icon == ICON_SPEAKER || CL_Icons_Shown( qfalse ) ) {
		size = MIN( h, w * 1.75f );		// (it has two letters' room)
		re.DrawStretchPic( x, y + ( h - size ) * 0.5f, size, size, 0, 0, 1, 1, CL_Icons_Shader( icon, size ) );
	}
	return qtrue;
}

static void CL_Icons_DrawOne( int icon, float x, float y, float size ) {
	if ( iconShaders[icon][0] ) {
		re.SetColor( NULL );
#ifdef __SWITCH__	// split screen
		CL_Local_ScreenPic( x, y, size, size, CL_Icons_Shader( icon, size ) );
#else
		re.DrawStretchPic( x, y, size, size, 0, 0, 1, 1, CL_Icons_Shader( icon, size ) );
#endif
	}
}

// for a name on the scoreboard the engine draws itself, in real pixels
void CL_Icons_DrawFor( int client, float x, float y, float size ) {
	const int	icon = client >= 0 && client < MAX_CLIENTS ? CL_Icons_ForPlayer( cl.gameState.stringData
		+ cl.gameState.stringOffsets[CS_PLAYERS + client] ) : ICON_NONE;

	if ( icon && CL_Icons_Shown( qtrue ) ) {
		CL_Icons_DrawOne( icon, x, y, size );
	}
}

// and at the end of it, while they talk
void CL_Icons_DrawSpeaker( int client, float x, float y, float size ) {
	if ( CL_Icons_Talking( client ) ) {
		CL_Icons_DrawOne( ICON_SPEAKER, x, y, size );
	}
}

void CL_Icons_NoteShader( const char *name, qhandle_t shader ) {
	if ( !Q_stricmp( name, "gfx/2d/bigchars" ) ) {
		charShader = shader;
	}
}

static board_t *CL_Icons_Board( void ) {
#ifdef __SWITCH__	// split screen
	return &boards[(int)Com_Clamp( 0, ARRAY_LEN( boards ) - 1, CL_Local_Current() )];
#else
	return &boards[0];
#endif
}

// the game is getting a console command
void CL_Icons_Command( const char *command ) {
	board_t	*b = CL_Icons_Board();

	if ( !Q_stricmp( command, "+scores" ) ) {
		b->held = qtrue;
	} else if ( !Q_stricmp( command, "-scores" ) ) {
		b->held = qfalse;
		b->heldTime = cls.realtime;
	}
}

// for the scoreboards of Team Arena, Urban Terror and CPMA, which have no heads to tell them by
static qboolean CL_Icons_ScoresUp( void ) {
	const board_t	*b = CL_Icons_Board();

	if ( letters != ICON_LETTERS_LOW && !CL_IsCPMA() ) {
		return qfalse;
	}
	return b->held || ( b->heldTime && cls.realtime - b->heldTime < SCORES_FADE )
		|| ( cl.snap.ps.pm_type == PM_DEAD && !CL_Icons_IsUrT() ) || cl.snap.ps.pm_type == PM_INTERMISSION;
}

// the game whose turn it is starts drawing
void CL_Icons_BeginFrame( void ) {
	board_t	*b = CL_Icons_Board();

	Com_Memcpy( b->last, b->rows, sizeof( b->last ) );
	b->numLast = b->numRows;
	b->numRows = 0;
	head.head = 0;
	pullBack.by = 0;
}

static qboolean CL_Icons_Near( float a, float b ) {
	return fabs( a - b ) < 0.6f;
}

// Everything here is on the game's 640x480 screen. A head on the scoreboard?
static void CL_Icons_NoteHead( float x, float y, float w, float h ) {
	if ( !CL_Icons_Near( x, ROW_HEAD_X ) || !CL_Icons_Near( w, h ) ) {
		return;
	}
	if ( CL_Icons_Near( w, BIG_HEAD ) ) {
		head.y = y + 16;
		head.head = BIG_HEAD;
		head.textX = 640;
	} else if ( CL_Icons_Near( w, 16 ) ) {
		head.y = y;
		head.head = 16;
		head.textX = 640;
	}
}

// How far to move something that is where the icon goes. The game draws it before
// the name, so this goes by which rows had an icon in the frame before
static float CL_Icons_MoveOver( float x, float y, float w, float h, qboolean letter ) {
	const board_t	*b = CL_Icons_Board();
	int				i;

	if ( x < ROW_ICONS_X - 0.6f || x >= ROW_TEXT_X ) {
		return 0;
	}
	for ( i = 0; i < b->numLast; i++ ) {
		const qboolean	big = b->last[i].head == BIG_HEAD;
		const float		dy = y - b->last[i].y;

		if ( letter && CL_Icons_Near( w, 16 ) && dy > -0.6f && dy < 2.6f ) {
			return -80;		// "READY" was over the head
		}
		if ( letter && CL_Icons_Near( w, 8 ) && fabs( dy ) < 8.6f ) {
			return big ? -40 : -24;		// room for "10/10"
		}
		// small ones leave enough room as it is
		if ( !letter && big && CL_Icons_Near( x, ROW_ICONS_X ) && CL_Icons_Near( w, 32 )
			&& CL_Icons_Near( dy, -8 ) ) {
			return -32;
		}
	}
	return 0;
}

// what the game is drawing in
void CL_Icons_NoteColor( const float *color ) {
	if ( color ) {
		Vector4Copy( color, gameColor );
	} else {
		Vector4Copy( colorWhite, gameColor );
	}
}

// an icon keeps its own colors in a name that has one, but its shadow stays black
static void CL_Icons_OwnColor( void ) {
	const float	white[4] = { 1.0f, 1.0f, 1.0f, gameColor[3] };

	if ( gameColor[0] + gameColor[1] + gameColor[2] > 0.1f ) {
		re.SetColor( white );
		ownColor = qtrue;
	}
}

// the picture has been drawn
void CL_Icons_PicDone( void ) {
	if ( ownColor ) {
		re.SetColor( gameColor );
		ownColor = qfalse;
	}
}

/*
===================
CL_Icons_FontPic

Team Arena's and Urban Terror's text: every letter is a picture of its own. Without the icon, the rest
of the name moves back. A speaker takes no room in the game's text, so what comes after
it moves over. "square" is how wide something as tall as 1 is, on the game's screen.
qfalse if this is not to be drawn
===================
*/
static qboolean CL_Icons_FontPic( float *x, float y, float *w, float h, float square, float *s1, float *s2, qhandle_t shader ) {
	static float	lastX, lastY, by;
	static float	size, reach;	// of the icon, and how many of those away the next letter can be
	const float		was = *x;
	int				i;

	if ( letters != ICON_LETTERS_LOW ) {
		return qtrue;
	}
	// (shadows are drawn letter by letter as well, a little to the right)
	if ( by && ( fabs( y - lastY ) > size * 1.5f || was < lastX - size * 0.5f || was > lastX + size * reach ) ) {
		by = 0;
	}
	if ( shader && shader == iconShaders[ICON_SPEAKER][1] ) {
		// which letter it is, is in where it would be on the picture
		if ( !CL_Icons_Talking( CL_Icons_Owner( (int)( *s1 * 32.0f + 0.5f ) ) ) ) {
			return qfalse;
		}
		lastX = was;
		lastY = y;
		*w = h * square;
		*x += *w * 0.1f - by;
		*s1 = 0.0f;
		*s2 = 1.0f;
		size = *w;
		reach = 0.7f;
		by -= *w * 1.1f;
		CL_Icons_OwnColor();
		return qtrue;
	}
	ownerGroup = 0;
	for ( i = ICON_NONE + 1; i < ICON_SPEAKER; i++ ) {
		if ( shader != iconShaders[i][1] ) {
			continue;
		}
		if ( CL_Icons_Shown( CL_Icons_ScoresUp() ) ) {
			CL_Icons_OwnColor();
		} else {
			lastX = was;
			lastY = y;
			by = size = *w;
			reach = 3.0f;
			return qfalse;
		}
	}
	if ( by ) {
		lastX = was;
		reach = 3.0f;
		*x -= by;
	}
	return qtrue;
}

/*
===================
CL_Icons_Pic

The game is drawing a picture or a letter, in pixels of the screen it knows about.
Changes it into an icon, or moves it. qfalse if it is not to be drawn
===================
*/
qboolean CL_Icons_Pic( float gameWidth, float *x, float *y, float *w, float *h,
		float *s1, float *t1, float *s2, float *t2, qhandle_t *shader ) {
	const float	sx = gameWidth / 640.0f, sy = cls.glconfig.vidHeight / 480.0f;
	const float	vx = *x / sx, vy = *y / sy, vw = *w / sx, vh = *h / sy;
	board_t		*b;
	float		size, dy;
	qboolean	onRow;
	int			icon, letter, owner;

	if ( !charShader || *shader != charShader ) {
		CL_Icons_NoteHead( vx, vy, vw, vh );
		*x += CL_Icons_MoveOver( vx, vy, vw, vh, qfalse ) * sx;
		return CL_Icons_FontPic( x, *y, w, *h, sx / sy, s1, s2, *shader );
	}

	// still on the same line? (spaces aren't drawn)
	if ( pullBack.by && ( !CL_Icons_Near( vy, pullBack.y ) || vx <= pullBack.x || vx > pullBack.x + vw * pullBack.reach ) ) {
		pullBack.by = 0;
	}
	pullBack.reach = 4.5f;
	pullBack.x = vx;
	pullBack.y = vy;

	letter = (int)( *t1 * 16.0f + 0.5f ) * 16 + (int)( *s1 * 16.0f + 0.5f );
	owner = CL_Icons_Owner( letter );
	icon = CL_Icons_ForLetter( letter );
	dy = vy - head.y;
	if ( head.head && fabs( dy ) < 2.6f && vx >= ROW_TEXT_X - 0.6f && vx < head.textX ) {
		head.textX = vx;
	}
	if ( owner == OWNER_NONE && ( !icon || !iconShaders[icon][0] ) ) {
		*x += ( CL_Icons_MoveOver( vx, vy, vw, vh, qtrue ) - pullBack.by ) * sx;
		return qtrue;
	}

	// a name on the scoreboard, just after its head (its shadow is 2 further down)
	onRow = head.head && dy > -0.6f && dy < 2.6f && CL_Icons_Near( vw, 16 )
		&& vx >= ROW_TEXT_X + ROW_NAME * 16 - 0.6f;

	if ( owner != OWNER_NONE ) {
		// the end of a name. What comes after it moves up, unless that is another column
		pullBack.reach = 2.5f;
		if ( !CL_Icons_Talking( owner ) ) {
			pullBack.by += vw;
			return qfalse;
		}
		*s1 = *t1 = 0.0f;
		*s2 = *t2 = 1.0f;
		size = head.head == BIG_HEAD ? 24 : 16;
		if ( onRow && !modded && head.textX >= ROW_HEAD_X + head.head + 2 + size - 2 ) {
			// to the right of the head, unless a very high score or "SPECT" is there
			*x = ( ROW_HEAD_X + head.head + 2 + dy ) * sx;
			*y = ( vy + 8 - size * 0.5f ) * sy;
			*w = size * sx;
			*h = size * sy;
			pullBack.by += vw;
		} else {
			size = MIN( vh, vw * 2.0f );
			*x -= pullBack.by * sx;
			*y += ( vh - size ) * 0.5f * sy;
			*w = size * sx;
			*h = size * sy;
			pullBack.by -= size - vw;	// narrow letters: it needs the room of two
		}
		*shader = CL_Icons_Shader( ICON_SPEAKER, *h );
		CL_Icons_OwnColor();
		return qtrue;
	}

	if ( !CL_Icons_Shown( onRow || CL_Icons_ScoresUp() ) ) {
		pullBack.by += vw;
		return qfalse;
	}

	*s1 = *t1 = 0.0f;
	*s2 = *t2 = 1.0f;

	if ( onRow ) {
		pullBack.by = vw;
		if ( dy < 0.6f ) {
			b = CL_Icons_Board();
			if ( b->numRows < MAX_ROWS ) {
				b->rows[b->numRows++] = head;
			}
		}
		size = head.head == BIG_HEAD ? 28 : 16;
		*x = ( ROW_HEAD_X - size - ( size > 16 ? 2 : 0 ) + dy ) * sx;
		*y = ( vy + 8 - size * 0.5f ) * sy;
		*w = size * sx;
		*h = size * sy;
	} else {
		// before a name anywhere else. Narrow letters: over the space in front
		size = MIN( *h, *w * 2.0f );
		*x += *w - size;
		*y += ( *h - size ) * 0.5f;
		*w = *h = size;
	}
	*shader = CL_Icons_Shader( icon, *h );
	CL_Icons_OwnColor();
	return qtrue;
}

// the same for the little scenes: heads and flags are 3D models
void CL_Icons_Scene( float gameWidth, refdef_t *fd ) {
	const float	sx = gameWidth / 640.0f, sy = cls.glconfig.vidHeight / 480.0f;
	float		x, y, w, h;

	if ( !( fd->rdflags & RDF_NOWORLDMODEL ) ) {
		return;
	}
	// the game has cut them down to whole pixels
	x = floor( fd->x / sx + 0.9f );
	y = floor( fd->y / sy + 0.9f );
	w = floor( fd->width / sx + 0.9f );
	h = floor( fd->height / sy + 0.9f );
	CL_Icons_NoteHead( x, y, w, h );
	fd->x += CL_Icons_MoveOver( x, y, w, h, qfalse ) * sx;
}

/*
===================
CL_Icons_Font

Team Arena and Urban Terror draw their text from a table of 256 letters, each with a picture
===================
*/
static void CL_Icons_AddToFont( fontInfo_t *font, int first, int last ) {
	const glyphInfo_t	*tall = &font->glyphs['A'];
	const int			size = tall->imageHeight * 1.6f + 0.5f;
	const int			gap = size / 4;
	int					i;

	if ( !iconShaders[ICON_SWITCH][0] || tall->imageHeight <= 0 ) {
		return;
	}
	for ( i = first; i <= last; i++ ) {
		glyphInfo_t	*glyph = &font->glyphs[ICON_LETTERS_LOW + i - 1];

		Com_Memset( glyph, 0, sizeof( *glyph ) );
		glyph->height = glyph->imageHeight = size;
		glyph->imageWidth = size + gap;
		glyph->top = tall->top + ( size - tall->imageHeight ) / 2;
		glyph->xSkip = size + gap;
		glyph->s2 = 1.0f + (float)gap / size;	// a gap before the name: the edges are see-through
		glyph->t2 = 1.0f;
		glyph->glyph = CL_Icons_Shader( i, 32 );
	}
}

void CL_Icons_Font( fontInfo_t *font ) {
	const glyphInfo_t	*tall = &font->glyphs['A'];
	const int			size = tall->imageHeight * 1.4f + 0.5f;
	int					i;

	CL_Icons_AddToFont( font, ICON_SWITCH, ICON_KEYBOARD );

	// the letters for whose name it is take no room (see CL_Icons_FontPic)
	for ( i = 0; i < ARRAY_LEN( ownerLettersLow ) && iconShaders[ICON_SPEAKER][1] && size > 0; i++ ) {
		glyphInfo_t	*glyph = &font->glyphs[ownerLettersLow[i]];

		Com_Memset( glyph, 0, sizeof( *glyph ) );
		glyph->height = glyph->imageHeight = size;
		glyph->imageWidth = 1;
		glyph->top = tall->top + ( size - tall->imageHeight ) / 2;
		glyph->s = glyph->s2 = ownerLettersLow[i] / 32.0f;
		glyph->t2 = 1.0f;
		glyph->glyph = iconShaders[ICON_SPEAKER][1];
	}
}

/*
===================
CL_Icons_MenuFont, CL_Icons_ServerName

Their menus get a microphone as the first letter of the name of a server with voice
chat. Quake 3's and OpenArena's menus draw it themselves (ui_servers2.c)
===================
*/
static qboolean CL_Icons_FontMenus( void ) {
	return CL_Icons_IsUrT() || !Q_stricmp( FS_GetCurrentGameDir(), "missionpack" );
}

void CL_Icons_MenuFont( fontInfo_t *font ) {
	if ( CL_Icons_FontMenus() ) {
		CL_Icons_AddToFont( font, ICON_GAMEPAD, ICON_GAMEPAD );
		CL_Icons_AddToFont( font, ICON_MICROPHONE, ICON_MICROPHONE );
	}
}

const char *CL_Icons_ServerName( const char *name, qboolean voip, qboolean controllerOnly ) {
	char icons[3];
	int count = 0;

	if ( !CL_Icons_FontMenus() ) {
		return name;
	}
	if ( controllerOnly && iconShaders[ICON_GAMEPAD][0] ) {
		icons[count++] = ICON_LETTERS_LOW + ICON_GAMEPAD - 1;
	}
	if ( voip && iconShaders[ICON_MICROPHONE][0] ) {
		icons[count++] = ICON_LETTERS_LOW + ICON_MICROPHONE - 1;
	}
	icons[count] = '\0';
	return count ? va( "%s%s", icons, name ) : name;
}

/*
=============================================================================

THE ICONS

Worked out from simple shapes, on a square from -1 to 1, so that they are sharp
at each size and need no files

=============================================================================
*/

static qboolean CL_Icons_Circle( float x, float y, float cx, float cy, float r ) {
	return ( x - cx ) * ( x - cx ) + ( y - cy ) * ( y - cy ) < r * r;
}

// a box with round corners
static qboolean CL_Icons_Box( float x, float y, float w, float h, float r ) {
	const float	dx = MAX( fabs( x ) - ( w - r ), 0.0f );
	const float	dy = MAX( fabs( y ) - ( h - r ), 0.0f );

	return fabs( x ) < w && fabs( y ) < h && dx * dx + dy * dy < r * r;
}

// two Joy-Cons held apart, leaning outward
static qboolean CL_Icons_InJoyCons( float x, float y ) {
	const qboolean	right = x > 0.0f;
	const float		lean = 0.24f;
	float			px, py;

	x = ( right ? x : -x ) - 0.5f;
	px = x * cos( lean ) + y * sin( lean );
	py = y * cos( lean ) - x * sin( lean );
	if ( !CL_Icons_Box( px, py, 0.32f, 0.9f, 0.28f ) ) {
		return qfalse;
	}
	// the stick, and a cross of buttons
	if ( right ) {
		py = -py;
	}
	return !CL_Icons_Circle( px, py, 0.0f, -0.38f, 0.17f )
		&& !( CL_Icons_Box( px, py - 0.32f, 0.18f, 0.065f, 0.02f ) || CL_Icons_Box( px, py - 0.32f, 0.065f, 0.18f, 0.02f ) );
}

static qboolean CL_Icons_InGamepad( float x, float y ) {
	const float	side = fabs( x );
	const float	gx = side - 0.66f, gy = y - 0.2f;
	const float	px = gx * cos( 0.3f ) - gy * sin( 0.3f ), py = gy * cos( 0.3f ) + gx * sin( 0.3f );

	// a body and two grips
	if ( !CL_Icons_Box( x, y + 0.16f, 0.8f, 0.42f, 0.3f ) && !CL_Icons_Box( px, py, 0.25f, 0.56f, 0.24f ) ) {
		return qfalse;
	}
	// a D-pad and two buttons
	if ( x < 0.0f ) {
		x += 0.44f;
		y += 0.16f;
		return !( CL_Icons_Box( x, y, 0.22f, 0.075f, 0.02f ) || CL_Icons_Box( x, y, 0.075f, 0.22f, 0.02f ) );
	}
	return !CL_Icons_Circle( x, y, 0.33f, -0.06f, 0.12f ) && !CL_Icons_Circle( x, y, 0.58f, -0.28f, 0.12f );
}

// a keyboard with a mouse beside it
static qboolean CL_Icons_InKeyboard( float x, float y ) {
	int		i;

	if ( x > 0.4f ) {
		// a wheel, and the line between the buttons
		x -= 0.7f;
		return CL_Icons_Box( x, y, 0.27f, 0.5f, 0.26f )
			&& !CL_Icons_Box( x, y + 0.24f, 0.07f, 0.17f, 0.06f );
	}
	x += 0.3f;
	if ( !CL_Icons_Box( x, y, 0.65f, 0.5f, 0.12f ) ) {
		return qfalse;
	}
	for ( i = -1; i <= 1; i++ ) {
		if ( CL_Icons_Box( x - i * 0.38f, y + 0.22f, 0.12f, 0.12f, 0.02f ) ) {
			return qfalse;
		}
	}
	return !CL_Icons_Box( x, y - 0.2f, 0.42f, 0.1f, 0.02f );
}

static qboolean CL_Icons_InMicrophone( float x, float y ) {
	// the part you talk into
	if ( CL_Icons_Box( x, y + 0.36f, 0.3f, 0.58f, 0.3f ) ) {
		return qtrue;
	}
	// a holder around it, a stem and a foot
	if ( y > -0.1f && CL_Icons_Box( x, y + 0.26f, 0.58f, 0.84f, 0.58f )
		&& !CL_Icons_Box( x, y + 0.26f, 0.42f, 0.68f, 0.42f ) ) {
		return qtrue;
	}
	return CL_Icons_Box( x, y - 0.7f, 0.09f, 0.2f, 0.02f ) || CL_Icons_Box( x, y - 0.86f, 0.4f, 0.09f, 0.08f );
}

// a loudspeaker with two waves. This one is on a square from 0 to 1
qboolean CL_Icons_InSpeaker( float x, float y ) {
	const float	up = fabs( y - 0.5f );
	const float	d = sqrt( Square( x - 0.44f ) + Square( y - 0.5f ) );

	if ( x < 0.5f ) {
		return x >= 0.06f && up <= ( x < 0.24f ? 0.14f : 0.14f + ( x - 0.24f ) * 0.8f );
	}
	return up <= x - 0.44f && ( fabs( d - 0.27f ) <= 0.045f || fabs( d - 0.45f ) <= 0.045f );
}

/*
===================
CL_Icons_Reset

The renderer was started, or restarted and took its shaders with it
===================
*/
void CL_Icons_Reset( void ) {
	static const byte	leftColor[3] = { 10, 185, 230 };		// neon blue
	static const byte	rightColor[3] = { 255, 60, 40 };		// neon red
	static const byte	gamepadColor[3] = { 222, 164, 52 };		// bronze
	static const byte	keyboardColor[3] = { 215, 220, 230 };	// silver
	static const byte	white[3] = { 255, 255, 255 };			// microphone, speaker
	static byte	pic[64 * 64 * 4];
	const int	fine = 8;
	int			icon, i, x, y, sub, in;

	charShader = 0;
	Com_Memset( iconShaders, 0, sizeof( iconShaders ) );
	Com_Memset( boards, 0, sizeof( boards ) );
	if ( !re.RegisterPicture ) {
		return;
	}

	for ( icon = ICON_NONE + 1; icon < NUM_ICONS; icon++ ) {
		for ( i = 0; i < NUM_SIZES; i++ ) {
			const int	size = iconSizes[i];

			for ( y = 0; y < size; y++ ) {
				for ( x = 0; x < size; x++ ) {
					byte		*p = pic + ( y * size + x ) * 4;
					const byte	*color = icon == ICON_GAMEPAD ? gamepadColor
						: icon == ICON_KEYBOARD ? keyboardColor
						: icon >= ICON_MICROPHONE ? white : x < size / 2 ? leftColor : rightColor;

					for ( sub = in = 0; sub < fine * fine; sub++ ) {
						// a little smaller, as the outermost pixels have to be see-through
						const float	fx = ( ( x + ( sub % fine + 0.5f ) / fine ) * 2.0f / size - 1.0f ) * 1.06f;
						const float	fy = ( ( y + ( sub / fine + 0.5f ) / fine ) * 2.0f / size - 1.0f ) * 1.06f;

						if ( !x || !y || x == size - 1 || y == size - 1 ) {
							break;
						}

						in += icon == ICON_SWITCH ? CL_Icons_InJoyCons( fx, fy )
							: icon == ICON_GAMEPAD ? CL_Icons_InGamepad( fx, fy )
							: icon == ICON_MICROPHONE ? CL_Icons_InMicrophone( fx, fy )
							: icon == ICON_SPEAKER ? CL_Icons_InSpeaker( fx * 0.5f + 0.5f, fy * 0.5f + 0.5f ) : CL_Icons_InKeyboard( fx, fy );
					}
					VectorCopy( color, p );
					p[3] = in * 255 / ( fine * fine );
				}
			}
			iconShaders[icon][i] = re.RegisterPicture( va( "*nxicon%i_%i", icon, size ), pic, size, size );
		}
	}
}

void CL_Icons_Init( void ) {
	cl_controllerTag = Cvar_Get( "cl_controllerTag", "1", CVAR_ARCHIVE );
	Cvar_Get( "ui_browserControllerOnly", "0", CVAR_ARCHIVE );
	cl_controllerIcons = Cvar_Get( "cl_controllerIcons", "1", CVAR_ARCHIVE );
	Cvar_CheckRange( cl_controllerIcons, SHOW_NONE, SHOW_NAMES, qtrue );
	cl_controllerTag->modified = qfalse;
}
