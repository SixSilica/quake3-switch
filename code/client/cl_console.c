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
// console.c

#include "client.h"


int g_console_field_width = 78;


#define	NUM_CON_TIMES 4			// messages on screen
#define	NUM_CON_NOTIFY 64		// recent lines remembered, to find that many of each kind

// where messages at the bottom go, on the 480 high screen
#define	NOTIFY_BOTTOM			376		// above the status bar and the item picked up
#define	NOTIFY_BOTTOM_NO_HUD	472
#define	NOTIFY_BOTTOM_TOP		264		// clear of the crosshair, whatever the text size

#define		CON_TEXTSIZE	32768
typedef struct {
	qboolean	initialized;

	short	text[CON_TEXTSIZE];
	int		current;		// line where next message will be printed
	int		x;				// offset in current line for next print
	int		display;		// bottom of console displays this line

	int 	linewidth;		// characters across screen
	int		totallines;		// total lines in console scrollback

	float	xadjust;		// for wide aspect screens

	float	displayFrac;	// aproaches finalFrac at scr_conspeed
	float	finalFrac;		// 0.0 to 1.0 lines of console to display

	int		vislines;		// in scanlines

	int		times[NUM_CON_NOTIFY];	// cls.realtime time the line was generated
								// for transparent notify lines
	qboolean	chat[NUM_CON_NOTIFY];	// the line is something a player said
	vec4_t	color;
} console_t;

console_t	con;

cvar_t		*con_conspeed;
cvar_t		*con_autoclear;
cvar_t		*con_notifytime;
static cvar_t	*con_scale;
static cvar_t	*con_chatPosition;	// 0: at the top, 1: at the bottom, 2: hidden
static cvar_t	*con_killPosition;	// the same for kills, and everything else that is not chat
static qboolean	con_printingChat;
static cvar_t	*con_autoKeyboard;	// the on-screen keyboard comes up with the console
#define AUTO_KEYBOARD_MS	200		// after it has been open this long
static int		con_keyboardTime;	// when to bring it up, 0 if it isn't on its way
static float	con_textSize = 1.0f;	// con_scale as it applies, set every frame

#define	DEFAULT_CONSOLE_WIDTH	78


/*
================
Con_ToggleConsole_f
================
*/
void Con_ToggleConsole_f (void) {
	// Can't toggle the console when it's the only thing available
	if ( clc.state == CA_DISCONNECTED && Key_GetCatcher( ) == KEYCATCH_CONSOLE ) {
		return;
	}

	if ( con_autoclear->integer ) {
		Field_Clear( &g_consoleField );
	}

	g_consoleField.widthInChars = g_console_field_width;

	Con_ClearNotify ();
	Key_SetCatcher( Key_GetCatcher( ) ^ KEYCATCH_CONSOLE );

	// "nx_osk" is 0 while a real keyboard is being used
	con_keyboardTime = 0;
	if ( con_autoKeyboard->integer && ( Key_GetCatcher( ) & KEYCATCH_CONSOLE )
		&& Cvar_VariableIntegerValue( "nx_osk" ) ) {
		con_keyboardTime = cls.realtime + AUTO_KEYBOARD_MS;
	}
}

/*
===================
Con_ToggleMenu_f
===================
*/
void Con_ToggleMenu_f( void ) {
	CL_KeyEvent( K_ESCAPE, qtrue, Sys_Milliseconds() );
	CL_KeyEvent( K_ESCAPE, qfalse, Sys_Milliseconds() );
}

/*
================
Con_MessageMode_f
================
*/
void Con_MessageMode_f (void) {
	chat_playerNum = -1;
	chat_team = qfalse;
	Field_Clear( &chatField );
	chatField.widthInChars = 30;

	Key_SetCatcher( Key_GetCatcher( ) ^ KEYCATCH_MESSAGE );
}

/*
================
Con_MessageMode2_f
================
*/
void Con_MessageMode2_f (void) {
	chat_playerNum = -1;
	chat_team = qtrue;
	Field_Clear( &chatField );
	chatField.widthInChars = 25;
	Key_SetCatcher( Key_GetCatcher( ) ^ KEYCATCH_MESSAGE );
}

/*
================
Con_MessageMode3_f
================
*/
void Con_MessageMode3_f (void) {
	chat_playerNum = VM_Call( cgvm, CG_CROSSHAIR_PLAYER );
	if ( chat_playerNum < 0 || chat_playerNum >= MAX_CLIENTS ) {
		chat_playerNum = -1;
		return;
	}
	chat_team = qfalse;
	Field_Clear( &chatField );
	chatField.widthInChars = 30;
	Key_SetCatcher( Key_GetCatcher( ) ^ KEYCATCH_MESSAGE );
}

/*
================
Con_MessageMode4_f
================
*/
void Con_MessageMode4_f (void) {
	chat_playerNum = VM_Call( cgvm, CG_LAST_ATTACKER );
	if ( chat_playerNum < 0 || chat_playerNum >= MAX_CLIENTS ) {
		chat_playerNum = -1;
		return;
	}
	chat_team = qfalse;
	Field_Clear( &chatField );
	chatField.widthInChars = 30;
	Key_SetCatcher( Key_GetCatcher( ) ^ KEYCATCH_MESSAGE );
}

/*
================
Con_Clear_f
================
*/
void Con_Clear_f (void) {
	int		i;

	for ( i = 0 ; i < CON_TEXTSIZE ; i++ ) {
		con.text[i] = (ColorIndex(COLOR_WHITE)<<8) | ' ';
	}

	Con_Bottom();		// go to end
}

						
/*
================
Con_Dump_f

Save the console contents out to a file
================
*/
void Con_Dump_f (void)
{
	int		l, x, i;
	short	*line;
	fileHandle_t	f;
	int		bufferlen;
	char	*buffer;
	char	filename[MAX_QPATH];

	if (Cmd_Argc() != 2)
	{
		Com_Printf ("usage: condump <filename>\n");
		return;
	}

	Q_strncpyz( filename, Cmd_Argv( 1 ), sizeof( filename ) );
	COM_DefaultExtension( filename, sizeof( filename ), ".txt" );

	if (!COM_CompareExtension(filename, ".txt"))
	{
		Com_Printf("Con_Dump_f: Only the \".txt\" extension is supported by this command!\n");
		return;
	}

	f = FS_FOpenFileWrite( filename );
	if (!f)
	{
		Com_Printf ("ERROR: couldn't open %s.\n", filename);
		return;
	}

	Com_Printf ("Dumped console text to %s.\n", filename );

	// skip empty lines
	for (l = con.current - con.totallines + 1 ; l <= con.current ; l++)
	{
		line = con.text + (l%con.totallines)*con.linewidth;
		for (x=0 ; x<con.linewidth ; x++)
			if ((line[x] & 0xff) != ' ')
				break;
		if (x != con.linewidth)
			break;
	}

#ifdef _WIN32
	bufferlen = con.linewidth + 3 * sizeof ( char );
#else
	bufferlen = con.linewidth + 2 * sizeof ( char );
#endif

	buffer = Hunk_AllocateTempMemory( bufferlen );

	// write the remaining lines
	buffer[bufferlen-1] = 0;
	for ( ; l <= con.current ; l++)
	{
		line = con.text + (l%con.totallines)*con.linewidth;
		for(i=0; i<con.linewidth; i++)
			buffer[i] = line[i] & 0xff;
		for (x=con.linewidth-1 ; x>=0 ; x--)
		{
			if (buffer[x] == ' ')
				buffer[x] = 0;
			else
				break;
		}
#ifdef _WIN32
		Q_strcat(buffer, bufferlen, "\r\n");
#else
		Q_strcat(buffer, bufferlen, "\n");
#endif
		FS_Write(buffer, strlen(buffer), f);
	}

	Hunk_FreeTempMemory( buffer );
	FS_FCloseFile( f );
}

						
/*
================
Con_ClearNotify
================
*/
void Con_ClearNotify( void ) {
	int		i;
	
	for ( i = 0 ; i < NUM_CON_NOTIFY ; i++ ) {
		con.times[i] = 0;
		con.chat[i] = qfalse;
	}
}

/*
================
Con_SetChat

Whether what is printed next is something a player said
================
*/
void Con_SetChat( qboolean chat ) {
	con_printingChat = chat;
}

						

/*
================
Con_UpdateScale

How big the console's and the messages' text is: 1 to 4 times, in quarter steps.
Urban Terror has its own text size settings, and is left as it is
================
*/
static void Con_UpdateScale( void ) {
	float value = con_scale ? con_scale->value : 1.0f;

	if ( !Q_stricmp( Cvar_VariableString( "fs_game" ), "q3ut4" ) ) {
		value = 1.0f;
	}
	con_textSize = Com_Clamp( 1.0f, 4.0f, floor( value * 4.0f + 0.5f ) * 0.25f );
}

int Con_CharWidth( void ) {
	return (int)( SMALLCHAR_WIDTH * con_textSize );
}

int Con_CharHeight( void ) {
	return (int)( SMALLCHAR_HEIGHT * con_textSize );
}

/*
================
Con_CheckResize

If the line width has changed, reformat the buffer.
================
*/
void Con_CheckResize (void)
{
	int		i, j, width, oldwidth, oldtotallines, numlines;
	int		row, len, part;
	short	tbuf[CON_TEXTSIZE];

	Con_UpdateScale();
	width = (cls.glconfig.vidWidth / Con_CharWidth()) - 2;

	if (width == con.linewidth)
		return;

	if (width < 1)			// video hasn't been initialized yet
	{
		width = DEFAULT_CONSOLE_WIDTH;
		con.linewidth = width;
		con.totallines = CON_TEXTSIZE / con.linewidth;
		for(i=0; i<CON_TEXTSIZE; i++)

			con.text[i] = (ColorIndex(COLOR_WHITE)<<8) | ' ';
	}
	else
	{
		oldwidth = con.linewidth;
		con.linewidth = width;
		oldtotallines = con.totallines;
		con.totallines = CON_TEXTSIZE / con.linewidth;
		numlines = oldtotallines;

		Com_Memcpy (tbuf, con.text, CON_TEXTSIZE * sizeof(short));
		for(i=0; i<CON_TEXTSIZE; i++)

			con.text[i] = (ColorIndex(COLOR_WHITE)<<8) | ' ';


		// newest first, from the bottom up. A line too long for the new width
		// carries on below rather than being cut off
		row = con.totallines - 1;
		for (i=0 ; i<numlines && row >= 0 ; i++)
		{
			const short *line = tbuf + ((con.current - i + oldtotallines) %
										oldtotallines) * oldwidth;

			for (len = oldwidth; len > 0 && (line[len - 1] & 0xff) == ' '; len--)
				;
			part = len ? (len - 1) / con.linewidth : 0;
			for ( ; part >= 0 && row >= 0 ; part--, row--)
			{
				for (j=0 ; j<con.linewidth && part * con.linewidth + j < len ; j++)
					con.text[row * con.linewidth + j] = line[part * con.linewidth + j];
			}
		}
		con.x %= con.linewidth;

		Con_ClearNotify ();
	}

	con.current = con.totallines - 1;
	con.display = con.current;
}

/*
==================
Cmd_CompleteTxtName
==================
*/
void Cmd_CompleteTxtName( char *args, int argNum ) {
	if( argNum == 2 ) {
		Field_CompleteFilename( "", "txt", NULL, qfalse, qtrue );
	}
}


/*
================
Con_Init
================
*/
void Con_Init (void) {
	int		i;

	con_notifytime = Cvar_Get ("con_notifytime", "3", CVAR_ARCHIVE);
	// CPMA shows messages and chat itself, and goes by this for whether we do too
	if ( CL_IsCPMA() && con_notifytime->value == 3 ) {
		Cvar_Set( "con_notifytime", "-1" );
	}
	con_conspeed = Cvar_Get ("scr_conspeed", "3", CVAR_ARCHIVE);
	con_autoclear = Cvar_Get("con_autoclear", "1", CVAR_ARCHIVE);
	con_scale = Cvar_Get("con_scale", "1", CVAR_ARCHIVE);
	con_chatPosition = Cvar_Get("con_chatPosition", "0", CVAR_ARCHIVE);
	con_killPosition = Cvar_Get("con_killPosition", "0", CVAR_ARCHIVE);
	con_autoKeyboard = Cvar_Get("con_autoKeyboard", "0", CVAR_ARCHIVE);

	Field_Clear( &g_consoleField );
	g_consoleField.widthInChars = g_console_field_width;
	for ( i = 0 ; i < COMMAND_HISTORY ; i++ ) {
		Field_Clear( &historyEditLines[i] );
		historyEditLines[i].widthInChars = g_console_field_width;
	}
	CL_LoadConsoleHistory( );

	Cmd_AddCommand ("toggleconsole", Con_ToggleConsole_f);
	Cmd_AddCommand ("togglemenu", Con_ToggleMenu_f);
	Cmd_AddCommand ("messagemode", Con_MessageMode_f);
	Cmd_AddCommand ("messagemode2", Con_MessageMode2_f);
	Cmd_AddCommand ("messagemode3", Con_MessageMode3_f);
	Cmd_AddCommand ("messagemode4", Con_MessageMode4_f);
	Cmd_AddCommand ("clear", Con_Clear_f);
	Cmd_AddCommand ("condump", Con_Dump_f);
	Cmd_SetCommandCompletionFunc( "condump", Cmd_CompleteTxtName );
}

/*
================
Con_Shutdown
================
*/
void Con_Shutdown(void)
{
	Cmd_RemoveCommand("toggleconsole");
	Cmd_RemoveCommand("togglemenu");
	Cmd_RemoveCommand("messagemode");
	Cmd_RemoveCommand("messagemode2");
	Cmd_RemoveCommand("messagemode3");
	Cmd_RemoveCommand("messagemode4");
	Cmd_RemoveCommand("clear");
	Cmd_RemoveCommand("condump");
}

/*
===============
Con_Linefeed
===============
*/
void Con_Linefeed (qboolean skipnotify)
{
	int		i;

	// mark time for transparent overlay
	if (con.current >= 0)
	{
    if (skipnotify)
		  con.times[con.current % NUM_CON_NOTIFY] = 0;
    else
		  con.times[con.current % NUM_CON_NOTIFY] = cls.realtime;
	}

	con.x = 0;
	if (con.display == con.current)
		con.display++;
	con.current++;
	con.times[con.current % NUM_CON_NOTIFY] = 0;
	con.chat[con.current % NUM_CON_NOTIFY] = qfalse;
	for(i=0; i<con.linewidth; i++)
		con.text[(con.current%con.totallines)*con.linewidth+i] = (ColorIndex(COLOR_WHITE)<<8) | ' ';
}

/*
================
CL_ConsolePrint

Handles cursor positioning, line wrapping, etc
All console printing must go through this in order to be logged to disk
If no console is visible, the text will appear at the top of the game window
================
*/
void CL_ConsolePrint( char *txt ) {
	int		y, l;
	unsigned char	c;
	unsigned short	color;
	qboolean skipnotify = qfalse;		// NERVE - SMF
	int prev;							// NERVE - SMF

	// TTimo - prefix for text that shows up in console but not in notify
	// backported from RTCW
	if ( !Q_strncmp( txt, "[skipnotify]", 12 ) ) {
		skipnotify = qtrue;
		txt += 12;
	}
	
	// for some demos we don't want to ever show anything on the console
	if ( cl_noprint && cl_noprint->integer ) {
		return;
	}
	
	if (!con.initialized) {
		con.color[0] = 
		con.color[1] = 
		con.color[2] =
		con.color[3] = 1.0f;
		con.linewidth = -1;
		Con_CheckResize ();
		con.initialized = qtrue;
	}

	color = ColorIndex(COLOR_WHITE);

	while ( (c = *((unsigned char *) txt)) != 0 ) {
		if ( Q_IsColorString( txt ) ) {
			color = ColorIndex( *(txt+1) );
			txt += 2;
			continue;
		}

		// count word length
		for (l=0 ; l< con.linewidth ; l++) {
			if ( txt[l] <= ' ') {
				break;
			}

		}

		// word wrap
		if (l != con.linewidth && (con.x + l >= con.linewidth) ) {
			Con_Linefeed(skipnotify);

		}

		txt++;

		switch (c)
		{
		case '\n':
			Con_Linefeed (skipnotify);
			break;
		case '\r':
			con.x = 0;
			break;
		default:	// display character and advance
			y = con.current % con.totallines;
			con.text[y*con.linewidth+con.x] = (color << 8) | c;
			con.chat[con.current % NUM_CON_NOTIFY] = con_printingChat;
			con.x++;
			if(con.x >= con.linewidth)
				Con_Linefeed(skipnotify);
			break;
		}
	}


	// mark time for transparent overlay
	if (con.current >= 0) {
		// NERVE - SMF
		if ( skipnotify ) {
			prev = con.current % NUM_CON_NOTIFY - 1;
			if ( prev < 0 )
				prev = NUM_CON_NOTIFY - 1;
			con.times[prev] = 0;
		}
		else
		// -NERVE - SMF
			con.times[con.current % NUM_CON_NOTIFY] = cls.realtime;
	}
}


/*
==============================================================================

DRAWING

==============================================================================
*/


/*
================
Con_DrawInput

Draw the editline after a ] prompt
================
*/
void Con_DrawInput (void) {
	int		y;

	if ( clc.state != CA_DISCONNECTED && !(Key_GetCatcher( ) & KEYCATCH_CONSOLE ) ) {
		return;
	}

	y = con.vislines - ( Con_CharHeight() * 2 );

	re.SetColor( con.color );

	SCR_DrawSmallChar( con.xadjust + 1 * Con_CharWidth(), y, ']' );

	g_consoleField.widthInChars = con.linewidth;	// as many as fit at this size
	Field_Draw( &g_consoleField, con.xadjust + 2 * Con_CharWidth(), y,
		SCREEN_WIDTH - 3 * Con_CharWidth(), qtrue, qtrue );
}


/*
================
Con_NotifyPosition

Urban Terror has its own chat and kill messages, and is left as it is
================
*/
enum { NOTIFY_AT_TOP, NOTIFY_AT_BOTTOM, NOTIFY_HIDDEN };

static int Con_NotifyPosition( const cvar_t *position ) {
	if ( !Q_stricmp( Cvar_VariableString( "fs_game" ), "q3ut4" ) ) {
		return NOTIFY_AT_TOP;
	}
	return Com_Clamp( NOTIFY_AT_TOP, NOTIFY_HIDDEN, position->integer );
}

/*
================
Con_FindNotify

Finds the lines still to be shown, oldest first, and returns how many. When chat
and kills are apart, only the last few of one kind: the other can't push them out
================
*/
static int Con_FindNotify( int lines[NUM_CON_TIMES], int max, qboolean apart, qboolean chat, qboolean bottom ) {
	const int	range = apart ? NUM_CON_NOTIFY : NUM_CON_TIMES;
	int			found[NUM_CON_TIMES];
	int			i, line, time, seen, count;

	seen = count = 0;
	line = con.current;
	if ( bottom && con.x == 0 ) {
		line--;		// nothing on it yet, and it would leave a gap underneath
	}
	for ( i = 0; i < range && line >= 0 && seen < max; i++, line-- ) {
		if ( apart && con.chat[line % NUM_CON_NOTIFY] != chat ) {
			continue;
		}
		seen++;
		time = con.times[line % NUM_CON_NOTIFY];
		if ( time == 0 || cls.realtime - time > con_notifytime->value * 1000 ) {
			continue;
		}
		found[count++] = line;
	}
	for ( i = 0; i < count; i++ ) {
		lines[i] = found[count - 1 - i];
	}
	return count;
}

/*
================
Con_DrawNotifyLines

Returns where the next line would go
================
*/
static int Con_DrawNotifyLines( const int *lines, int count, int y ) {
	int		i, x;
	int		currentColor;
	short	*text;

	if ( cl.snap.ps.pm_type != PM_INTERMISSION && Key_GetCatcher( ) & (KEYCATCH_UI | KEYCATCH_CGAME) ) {
		return y;
	}

	currentColor = 7;
	re.SetColor( g_color_table[currentColor] );

	for ( i = 0; i < count; i++, y += Con_CharHeight() ) {
		text = con.text + (lines[i] % con.totallines)*con.linewidth;

		for (x = 0 ; x < con.linewidth ; x++) {
			if ( ( text[x] & 0xff ) == ' ' ) {
				continue;
			}
			if ( ColorIndexForNumber( text[x]>>8 ) != currentColor ) {
				currentColor = ColorIndexForNumber( text[x]>>8 );
				re.SetColor( g_color_table[currentColor] );
			}
			SCR_DrawSmallChar( cl_conXOffset->integer + con.xadjust + (x+1)*Con_CharWidth(), y, text[x] & 0xff );
		}
	}

	re.SetColor( NULL );
	return y;
}

/*
================
Con_DrawNotifyAt

Draws one kind of message, or both when they are together, down from the top or
up from the bottom. Returns where the chat line goes, which is below them
================
*/
static int Con_DrawNotifyAt( int position, qboolean apart, qboolean chat, float chatLine ) {
	int		lines[NUM_CON_TIMES] = { 0 };
	int		v, max;
	float	bottom;

	if ( position == NOTIFY_HIDDEN ) {
		return 0;
	}
	if ( position == NOTIFY_AT_TOP ) {
		max = Con_FindNotify( lines, NUM_CON_TIMES, apart, chat, qfalse );
		v = Con_DrawNotifyLines( lines, max, 0 );
		// the messages are placed in screen pixels
		return MAX( (int)( v / con_textSize ), v * SCREEN_HEIGHT / cls.glconfig.vidHeight );
	}

	bottom = cl.snap.ps.pm_type == PM_INTERMISSION ? NOTIFY_BOTTOM_NO_HUD : NOTIFY_BOTTOM;
	bottom -= chatLine;
	max = ( bottom - NOTIFY_BOTTOM_TOP ) * cls.glconfig.vidHeight / SCREEN_HEIGHT / Con_CharHeight();
	max = Com_Clamp( 1, NUM_CON_TIMES, max );
	max = Con_FindNotify( lines, max, apart, chat, qtrue );
	Con_DrawNotifyLines( lines, max,
		bottom * cls.glconfig.vidHeight / SCREEN_HEIGHT - max * Con_CharHeight() );
	return bottom;
}

/*
================
Con_DrawNotify

Draws the last few lines of output transparently over the game, at the top or
bottom as con_chatPosition and con_killPosition say
================
*/
void Con_DrawNotify (void)
{
	const int		chatPosition = Con_NotifyPosition( con_chatPosition );
	const int		killPosition = Con_NotifyPosition( con_killPosition );
	const qboolean	apart = chatPosition != killPosition;
	const qboolean	typing = ( Key_GetCatcher( ) & KEYCATCH_MESSAGE )
		&& !( Key_GetCatcher( ) & ( KEYCATCH_UI | KEYCATCH_CGAME ) );
	int		v = 0, skip;
	float	stretch;

	// The chat line is big already. It only gets taller once the console's
	// text is, and stays as wide, so as much still fits
	stretch = MAX( 1.0f, Con_CharHeight() * (float)SCREEN_HEIGHT
		/ ( cls.glconfig.vidHeight * BIGCHAR_HEIGHT ) );

	if ( apart ) {
		v = Con_DrawNotifyAt( killPosition, qtrue, qfalse, 0 );
	}
	// with chat hidden the line is still at the top, below any kills there
	if ( chatPosition != NOTIFY_HIDDEN ) {
		v = Con_DrawNotifyAt( chatPosition, apart, qtrue, typing ? BIGCHAR_HEIGHT * stretch : 0 );
	} else if ( killPosition != NOTIFY_AT_TOP ) {
		v = 0;
	}

	// draw the chat line
	if ( typing )
	{
		scr_charStretch = stretch;

		if (chat_team)
		{
			SCR_DrawBigString (8, v, "say_team:", 1.0f, qfalse );
			skip = 10;
		}
		else
		{
			SCR_DrawBigString (8, v, "say:", 1.0f, qfalse );
			skip = 5;
		}

		Field_BigDraw( &chatField, skip * BIGCHAR_WIDTH, v,
			SCREEN_WIDTH - ( skip + 1 ) * BIGCHAR_WIDTH, qtrue, qtrue );
		scr_charStretch = 1.0f;
	}

}

/*
================
Con_DrawSolidConsole

Draws the console with the solid background
================
*/
void Con_DrawSolidConsole( float frac ) {
	int				i, x, y;
	int				rows;
	short			*text;
	int				row;
	int				lines;
//	qhandle_t		conShader;
	int				currentColor;
	vec4_t			color;

	lines = cls.glconfig.vidHeight * frac;
	if (lines <= 0)
		return;

	if (lines > cls.glconfig.vidHeight )
		lines = cls.glconfig.vidHeight;

	// on wide screens, we will center the text
	con.xadjust = 0;
	SCR_AdjustFrom640( &con.xadjust, NULL, NULL, NULL );

	// draw the background
	y = frac * SCREEN_HEIGHT;
	if ( y < 1 ) {
		y = 0;
	}
	else {
		SCR_DrawPic( 0, 0, SCREEN_WIDTH, y, cls.consoleShader );
	}

	color[0] = 1;
	color[1] = 0;
	color[2] = 0;
	color[3] = 1;
	SCR_FillRect( 0, y, SCREEN_WIDTH, 2, color );


	// draw the version number

	re.SetColor( g_color_table[ColorIndex(COLOR_RED)] );

	i = strlen( Q3_VERSION );

	for (x=0 ; x<i ; x++) {
		SCR_DrawSmallChar( cls.glconfig.vidWidth - ( i - x + 1 ) * Con_CharWidth(),
			lines - Con_CharHeight(), Q3_VERSION[x] );
	}


	// draw the text
	con.vislines = lines;
	rows = (lines-Con_CharHeight())/Con_CharHeight();		// rows of text to draw

	y = lines - (Con_CharHeight()*3);

	// draw from the bottom up
	if (con.display != con.current)
	{
	// draw arrows to show the buffer is backscrolled
		re.SetColor( g_color_table[ColorIndex(COLOR_RED)] );
		for (x=0 ; x<con.linewidth ; x+=4)
			SCR_DrawSmallChar( con.xadjust + (x+1)*Con_CharWidth(), y, '^' );
		y -= Con_CharHeight();
		rows--;
	}
	
	row = con.display;

	if ( con.x == 0 ) {
		row--;
	}

	currentColor = 7;
	re.SetColor( g_color_table[currentColor] );

	for (i=0 ; i<rows ; i++, y -= Con_CharHeight(), row--)
	{
		if (row < 0)
			break;
		if (con.current - row >= con.totallines) {
			// past scrollback wrap point
			continue;	
		}

		text = con.text + (row % con.totallines)*con.linewidth;

		for (x=0 ; x<con.linewidth ; x++) {
			if ( ( text[x] & 0xff ) == ' ' ) {
				continue;
			}

			if ( ColorIndexForNumber( text[x]>>8 ) != currentColor ) {
				currentColor = ColorIndexForNumber( text[x]>>8 );
				re.SetColor( g_color_table[currentColor] );
			}
			SCR_DrawSmallChar(  con.xadjust + (x+1)*Con_CharWidth(), y, text[x] & 0xff );
		}
	}

	// draw the input prompt, user text, and cursor if desired
	Con_DrawInput ();

	re.SetColor( NULL );
}



/*
==================
Con_DrawConsole
==================
*/
void Con_DrawConsole( void ) {
	// check for console width changes from a vid mode change
	Con_CheckResize ();

	// if disconnected, render console full screen
	if ( clc.state == CA_DISCONNECTED ) {
		if ( !( Key_GetCatcher( ) & (KEYCATCH_UI | KEYCATCH_CGAME)) ) {
			Con_DrawSolidConsole( 1.0 );
			return;
		}
	}

	if ( con.displayFrac ) {
		Con_DrawSolidConsole( con.displayFrac );
	} else {
		// draw notify lines
		if ( clc.state == CA_ACTIVE ) {
			Con_DrawNotify ();
		}
	}
}

//================================================================

/*
==================
Con_RunConsole

Scroll it up or down
==================
*/
void Con_RunConsole (void) {
	if ( con_keyboardTime && cls.realtime >= con_keyboardTime ) {
		con_keyboardTime = 0;
		if ( ( Key_GetCatcher( ) & KEYCATCH_CONSOLE ) && Cvar_VariableIntegerValue( "nx_osk" ) ) {
			Cbuf_AddText( "showosk\n" );
		}
	}

	// decide on the destination height of the console
	if ( Key_GetCatcher( ) & KEYCATCH_CONSOLE )
		con.finalFrac = 0.5;		// half screen
	else
		con.finalFrac = 0;				// none visible
	
	// scroll towards the destination height
	if (con.finalFrac < con.displayFrac)
	{
		con.displayFrac -= con_conspeed->value*cls.realFrametime*0.001;
		if (con.finalFrac > con.displayFrac)
			con.displayFrac = con.finalFrac;

	}
	else if (con.finalFrac > con.displayFrac)
	{
		con.displayFrac += con_conspeed->value*cls.realFrametime*0.001;
		if (con.finalFrac < con.displayFrac)
			con.displayFrac = con.finalFrac;
	}

}


void Con_PageUp( void ) {
	con.display -= 2;
	if ( con.current - con.display >= con.totallines ) {
		con.display = con.current - con.totallines + 1;
	}
}

void Con_PageDown( void ) {
	con.display += 2;
	if (con.display > con.current) {
		con.display = con.current;
	}
}

void Con_Top( void ) {
	con.display = con.totallines;
	if ( con.current - con.display >= con.totallines ) {
		con.display = con.current - con.totallines + 1;
	}
}

void Con_Bottom( void ) {
	con.display = con.current;
}


void Con_Close( void ) {
	if ( !com_cl_running->integer ) {
		return;
	}
	Field_Clear( &g_consoleField );
	Con_ClearNotify ();
	Key_SetCatcher( Key_GetCatcher( ) & ~KEYCATCH_CONSOLE );
	con.finalFrac = 0;				// none visible
	con.displayFrac = 0;
}
