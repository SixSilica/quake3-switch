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
// cl_scrn.c -- master for refresh, status bar, console, chat, notify, etc

#include "client.h"

qboolean	scr_initialized;		// ready to draw

cvar_t		*cl_timegraph;
cvar_t		*cl_debuggraph;
cvar_t		*cl_graphheight;
cvar_t		*cl_graphscale;
cvar_t		*cl_graphshift;
static cvar_t	*cl_showTimes;
static void SCR_ResetTimes( void );

/*
================
SCR_DrawNamedPic

Coordinates are 640*480 virtual values
=================
*/
void SCR_DrawNamedPic( float x, float y, float width, float height, const char *picname ) {
	qhandle_t	hShader;

	assert( width != 0 );

	hShader = re.RegisterShader( picname );
	SCR_AdjustFrom640( &x, &y, &width, &height );
	re.DrawStretchPic( x, y, width, height, 0, 0, 1, 1, hShader );
}


/*
================
SCR_AdjustFrom640

Adjusted for resolution and screen aspect ratio
================
*/
void SCR_AdjustFrom640( float *x, float *y, float *w, float *h ) {
	float	xscale;
	float	yscale;

#if 0
		// adjust for wide screens
		if ( cls.glconfig.vidWidth * 480 > cls.glconfig.vidHeight * 640 ) {
			*x += 0.5 * ( cls.glconfig.vidWidth - ( cls.glconfig.vidHeight * 640 / 480 ) );
		}
#endif

	// scale for screen sizes
	xscale = cls.glconfig.vidWidth / 640.0;
	yscale = cls.glconfig.vidHeight / 480.0;
	if ( x ) {
		*x *= xscale;
	}
	if ( y ) {
		*y *= yscale;
	}
	if ( w ) {
		*w *= xscale;
	}
	if ( h ) {
		*h *= yscale;
	}
}

/*
================
SCR_FillRect

Coordinates are 640*480 virtual values
=================
*/
void SCR_FillRect( float x, float y, float width, float height, const float *color ) {
	re.SetColor( color );

	SCR_AdjustFrom640( &x, &y, &width, &height );
	re.DrawStretchPic( x, y, width, height, 0, 0, 0, 0, cls.whiteShader );

	re.SetColor( NULL );
}


/*
================
SCR_DrawPic

Coordinates are 640*480 virtual values
=================
*/
void SCR_DrawPic( float x, float y, float width, float height, qhandle_t hShader ) {
	SCR_AdjustFrom640( &x, &y, &width, &height );
	re.DrawStretchPic( x, y, width, height, 0, 0, 1, 1, hShader );
}



float scr_charStretch = 1.0f;	// makes these taller, for the chat line

/*
** SCR_DrawChar
** chars are drawn at 640*480 virtual screen size
*/
static void SCR_DrawChar( int x, int y, float size, int ch ) {
	int row, col;
	float frow, fcol;
	float	ax, ay, aw, ah;

	ch &= 255;

	if ( ch == ' ' ) {
		return;
	}

	if ( y < -size ) {
		return;
	}

	ax = x;
	ay = y;
	aw = size;
	ah = size * scr_charStretch;
	SCR_AdjustFrom640( &ax, &ay, &aw, &ah );

	if ( CL_Icons_Letter( ax, ay, aw, ah, ch ) ) {
		return;
	}

	row = ch>>4;
	col = ch&15;

	frow = row*0.0625;
	fcol = col*0.0625;
	size = 0.0625;

	re.DrawStretchPic( ax, ay, aw, ah,
					   fcol, frow, 
					   fcol + size, frow + size, 
					   cls.charSetShader );
}

/*
** SCR_DrawSmallChar
** small chars are drawn at native screen resolution, times con_scale
*/
void SCR_DrawSmallChar( int x, int y, int ch ) {
	int row, col;
	float frow, fcol;
	float size;

	ch &= 255;

	if ( ch == ' ' ) {
		return;
	}

	if ( y < -Con_CharHeight() ) {
		return;
	}

	if ( CL_Icons_Letter( x, y, Con_CharWidth(), Con_CharHeight(), ch ) ) {
		return;
	}

	row = ch>>4;
	col = ch&15;

	frow = row*0.0625;
	fcol = col*0.0625;
	size = 0.0625;

	re.DrawStretchPic( x, y, Con_CharWidth(), Con_CharHeight(),
					   fcol, frow, 
					   fcol + size, frow + size, 
					   cls.charSetShader );
}


/*
==================
SCR_DrawBigString[Color]

Draws a multi-colored string with a drop shadow, optionally forcing
to a fixed color.

Coordinates are at 640 by 480 virtual resolution
==================
*/
void SCR_DrawStringExt( int x, int y, float size, const char *string, float *setColor, qboolean forceColor,
		qboolean noColorEscape ) {
	vec4_t		color;
	const char	*s;
	int			xx;

	// draw the drop shadow
	color[0] = color[1] = color[2] = 0;
	color[3] = setColor[3];
	re.SetColor( color );
	s = string;
	xx = x;
	while ( *s ) {
		if ( !noColorEscape && Q_IsColorString( s ) ) {
			s += 2;
			continue;
		}
		SCR_DrawChar( xx+2, y+2, size, *s );
		xx += size;
		s++;
	}


	// draw the colored text
	s = string;
	xx = x;
	re.SetColor( setColor );
	while ( *s ) {
		if ( Q_IsColorString( s ) ) {
			if ( !forceColor ) {
				Com_Memcpy( color, g_color_table[ColorIndex(*(s+1))], sizeof( color ) );
				color[3] = setColor[3];
				re.SetColor( color );
			}
			if ( !noColorEscape ) {
				s += 2;
				continue;
			}
		}
		SCR_DrawChar( xx, y, size, *s );
		xx += size;
		s++;
	}
	re.SetColor( NULL );
}


void SCR_DrawBigString( int x, int y, const char *s, float alpha, qboolean noColorEscape ) {
	float	color[4];

	color[0] = color[1] = color[2] = 1.0;
	color[3] = alpha;
	SCR_DrawStringExt( x, y, BIGCHAR_WIDTH, s, color, qfalse, noColorEscape );
}

void SCR_DrawBigStringColor( int x, int y, const char *s, vec4_t color, qboolean noColorEscape ) {
	SCR_DrawStringExt( x, y, BIGCHAR_WIDTH, s, color, qtrue, noColorEscape );
}


/*
==================
SCR_DrawSmallString[Color]

Draws a multi-colored string with a drop shadow, optionally forcing
to a fixed color.
==================
*/
void SCR_DrawSmallStringExt( int x, int y, const char *string, float *setColor, qboolean forceColor,
		qboolean noColorEscape ) {
	vec4_t		color;
	const char	*s;
	int			xx;

	// draw the colored text
	s = string;
	xx = x;
	re.SetColor( setColor );
	while ( *s ) {
		if ( Q_IsColorString( s ) ) {
			if ( !forceColor ) {
				Com_Memcpy( color, g_color_table[ColorIndex(*(s+1))], sizeof( color ) );
				color[3] = setColor[3];
				re.SetColor( color );
			}
			if ( !noColorEscape ) {
				s += 2;
				continue;
			}
		}
		SCR_DrawSmallChar( xx, y, *s );
		xx += Con_CharWidth();
		s++;
	}
	re.SetColor( NULL );
}



/*
** SCR_Strlen -- skips color escape codes
*/
static int SCR_Strlen( const char *str ) {
	const char *s = str;
	int count = 0;

	while ( *s ) {
		if ( Q_IsColorString( s ) ) {
			s += 2;
		} else {
			count++;
			s++;
		}
	}

	return count;
}

/*
** SCR_GetBigStringWidth
*/ 
int	SCR_GetBigStringWidth( const char *str ) {
	return SCR_Strlen( str ) * BIGCHAR_WIDTH;
}


//===============================================================================

/*
=================
SCR_DrawDemoRecording
=================
*/
/*
=================
Toast

A short message in large text at the top middle of the screen, used to
confirm things like aim assist and gyro being switched on or off. The
characters are 20 pixels high at 720p and always square.
=================
*/
#define TOAST_MS		2000
#define TOAST_FADE_MS	500

typedef struct {
	char	text[2][64];
	vec4_t	color[2];
	int		endTime;
} toast_t;

// [0] is for the whole screen. In split screen the others are a player's own
static toast_t	scr_toast[LOCAL_PLAYERS + 1];

static void SCR_SetToast( int player, const char *text1, const vec4_t color1, const char *text2, const vec4_t color2 ) {
	toast_t	*toast = &scr_toast[player];

	Q_strncpyz( toast->text[0], text1, sizeof( toast->text[0] ) );
	Vector4Copy( color1, toast->color[0] );
	Q_strncpyz( toast->text[1], text2, sizeof( toast->text[1] ) );
	Vector4Copy( color2, toast->color[1] );
	toast->endTime = cls.realtime + TOAST_MS;
}

// whose turn it is, or the whole screen if nobody shares it
static int SCR_ToastPlayer( void ) {
#ifdef __SWITCH__	// split screen
	if ( CL_Local_Count() ) {
		return CL_Local_Current();
	}
#endif
	return 0;
}

void SCR_ShowToastState( const char *label, qboolean enabled ) {
	static const vec4_t white = { 1.0f, 1.0f, 1.0f, 1.0f };
	static const vec4_t green = { 0.2f, 1.0f, 0.2f, 1.0f };
	static const vec4_t orange = { 1.0f, 0.6f, 0.1f, 1.0f };

	SCR_SetToast( SCR_ToastPlayer(), va( "%s ", label ), white,
		enabled ? "Enabled" : "Disabled", enabled ? green : orange );
}

void SCR_ShowToastError( const char *text ) {
	static const vec4_t red = { 1.0f, 0.2f, 0.2f, 1.0f };

	SCR_SetToast( SCR_ToastPlayer(), text, red, "", red );
}

#ifdef __SWITCH__	// split screen
// for everyone
void SCR_ShowToastInfo( const char *text ) {
	static const vec4_t white = { 1.0f, 1.0f, 1.0f, 1.0f };

	SCR_SetToast( 0, text, white, "", white );
}
#endif

// square letters, in real screen pixels
float SCR_DrawToastString( const char *s, float x, float y, float w, float h, const vec4_t color ) {
	re.SetColor( color );
	for ( ; *s; s++ ) {
		const int ch = *s & 255;

		if ( ch != ' ' ) {
			const float frow = ( ch >> 4 ) * 0.0625f;
			const float fcol = ( ch & 15 ) * 0.0625f;

			re.DrawStretchPic( x, y, w, h, fcol, frow, fcol + 0.0625f, frow + 0.0625f, cls.charSetShader );
		}
		x += w;
	}
	re.SetColor( NULL );
	return x;
}

// at the top of a part of the screen, given in real pixels
void SCR_DrawToast( int player, float left, float top, float width, float height ) {
	const toast_t *toast = &scr_toast[player];
	const int remaining = toast->endTime - cls.realtime;
	const int len = (int)( strlen( toast->text[0] ) + strlen( toast->text[1] ) );
	float h, w, x, y, alpha;
	vec4_t shadow, color;
	int i;

	if ( remaining <= 0 || len == 0 ) {
		return;
	}

	h = cls.glconfig.vidHeight * 20.0f / 720.0f;
	// a little smaller in a player's part of the screen
	if ( player ) {
		h *= 0.8f;
	}
	w = h;
	// long messages get narrower letters so that they still fit on the screen
	if ( w * len > width * 0.94f ) {
		w = width * 0.94f / len;
	}
	x = left + ( width - w * len ) * 0.5f;
	y = top + height * 0.05f;
	alpha = remaining < TOAST_FADE_MS ? (float)remaining / TOAST_FADE_MS : 1.0f;

	// a dark copy underneath keeps it readable on any background
	shadow[0] = shadow[1] = shadow[2] = 0.0f;
	shadow[3] = 0.8f * alpha;
	SCR_DrawToastString( toast->text[1], SCR_DrawToastString( toast->text[0], x + h * 0.05f, y + h * 0.05f, w, h, shadow ), y + h * 0.05f, w, h, shadow );

	for ( i = 0; i < 2; i++ ) {
		Vector4Copy( toast->color[i], color );
		color[3] *= alpha;
		x = SCR_DrawToastString( toast->text[i], x, y, w, h, color );
	}
}

void SCR_DrawDemoRecording( void ) {
	char	string[1024];
	int		pos;

	if ( !clc.demorecording ) {
		return;
	}
	if ( clc.spDemoRecording ) {
		return;
	}

	pos = FS_FTell( clc.demofile );
	sprintf( string, "RECORDING %s: %ik", clc.demoName, pos / 1024 );

	SCR_DrawStringExt( 320 - strlen( string ) * 4, 20, 8, string, g_color_table[7], qtrue, qfalse );
}


/*
=================
SCR_DrawAimAssistInfo

A small line under the crosshair while testing aim assist (cl_aimAssistDebug)
=================
*/
static void SCR_DrawAimAssistInfo( void ) {
	const char	*s = CL_AimAssistInfo();
	float		h;
	vec4_t		shadow = { 0.0f, 0.0f, 0.0f, 0.8f };
	vec4_t		white = { 1.0f, 1.0f, 1.0f, 1.0f };
	float		x, y;

	if ( !s ) {
		return;
	}
	h = cls.glconfig.vidHeight * 14.0f / 720.0f;
	x = ( cls.glconfig.vidWidth - h * strlen( s ) ) * 0.5f;
	y = cls.glconfig.vidHeight * 0.62f;
	SCR_DrawToastString( s, x + h * 0.08f, y + h * 0.08f, h, h, shadow );
	SCR_DrawToastString( s, x, y, h, h, white );
}

/*
=================
SCR_MakeCircles

The turn dots and the weapon wheel are drawn from pictures of circles, made for
the size of the screen. Drawn a row of pixels at a time, as they used to be,
they came to thousands of pieces a frame for each player
=================
*/
#define TURN_DOT_SMALL	2.0f	// radius, at 720p
#define TURN_DOT_BIG	14.5f
#define TURN_DOT_RING	2.5f	// a dot smaller than this stays solid
#define TURN_DOT_EDGE	1.75f	// how wide the black edge is
#define TURN_DOT_DARK	1.8f	// and how much more opaque than the white
#define TURN_DOT_SIZES	16		// pictures, 4 by 4

typedef enum {
	CIRCLE_WHEEL,	// the band the weapons are on
	CIRCLE_DISC,	// (and the middle of the command wheel)
	CIRCLE_RING		// around the weapon in hand
} circle_t;

static const struct {
	int		x, size;			// where it is in the picture
	float	radius, inner;
} scr_circles[] = {
	{ 0, 256, 126.0f, 126.0f * 145.0f / 285.0f },
	{ 256, 128, 62.0f, 0.0f },
	{ 384, 128, 62.0f, 62.0f * 48.0f / 54.0f }
};
#define CIRCLES_W	512
#define CIRCLES_H	256

static qhandle_t	circleShader, dotShader;
static int			dotCell, dotPicture;	// pixels across

// how much of a pixel this far from the middle is inside a circle
static float SCR_Inside( float distance, float radius ) {
	return radius <= 0.0f ? 0.0f : Com_Clamp( 0.0f, 1.0f, radius - distance + 0.5f );
}

static float SCR_DotRadius( int size ) {
	return ( TURN_DOT_SMALL + ( TURN_DOT_BIG - TURN_DOT_SMALL ) * size / ( TURN_DOT_SIZES - 1 ) )
		* cls.glconfig.vidHeight / 720.0f;
}

void SCR_MakeCircles( void ) {
	const float	unit = cls.glconfig.vidHeight / 720.0f;
	const float	edge = TURN_DOT_EDGE * unit;
	byte		*pic, *out;
	int			i, x, y;

	circleShader = dotShader = 0;
	if ( !re.RegisterPicture ) {
		return;
	}

	// plain ones, for the wheel
	pic = Z_Malloc( CIRCLES_W * CIRCLES_H * 4 );
	Com_Memset( pic, 255, CIRCLES_W * CIRCLES_H * 4 );
	for ( out = pic; out < pic + CIRCLES_W * CIRCLES_H * 4; out += 4 ) {
		out[3] = 0;
	}
	for ( i = 0; i < ARRAY_LEN( scr_circles ); i++ ) {
		const float	middle = scr_circles[i].size * 0.5f;

		for ( y = 0; y < scr_circles[i].size; y++ ) {
			out = pic + ( y * CIRCLES_W + scr_circles[i].x ) * 4;
			for ( x = 0; x < scr_circles[i].size; x++, out += 4 ) {
				const float	d = sqrt( Square( x + 0.5f - middle ) + Square( y + 0.5f - middle ) );

				out[3] = 255 * ( SCR_Inside( d, scr_circles[i].radius ) - SCR_Inside( d, scr_circles[i].inner ) ) + 0.5f;
			}
		}
	}
	circleShader = re.RegisterPicture( "*circles", pic, CIRCLES_W, CIRCLES_H );
	Z_Free( pic );

	// the turn dots, white with the black beside the white rather than under it, to
	// leave it as white as it was: outside, and inside a bubble too
	dotCell = ceil( 2.0f * ( TURN_DOT_BIG * unit + edge ) ) + 2;
	for ( dotPicture = 64; dotPicture < dotCell * 4; dotPicture *= 2 )
		;
	pic = Z_Malloc( dotPicture * dotPicture * 4 );
	Com_Memset( pic, 0, dotPicture * dotPicture * 4 );
	for ( i = 0; i < TURN_DOT_SIZES; i++ ) {
		const float	radius = SCR_DotRadius( i );
		const float	hole = Com_Clamp( 0.0f, radius, radius - TURN_DOT_RING * unit );

		for ( y = 0; y < dotCell; y++ ) {
			out = pic + ( ( ( i >> 2 ) * dotCell + y ) * dotPicture + ( i & 3 ) * dotCell ) * 4;
			for ( x = 0; x < dotCell; x++, out += 4 ) {
				const float	d = sqrt( Square( x + 0.5f - dotCell * 0.5f ) + Square( y + 0.5f - dotCell * 0.5f ) );
				const float	white = ( SCR_Inside( d, radius ) - SCR_Inside( d, hole ) ) / TURN_DOT_DARK;
				const float	black = SCR_Inside( d, radius + edge ) - SCR_Inside( d, radius )
					+ SCR_Inside( d, hole ) - SCR_Inside( d, hole - edge );

				if ( white + black > 0.0f ) {
					out[0] = out[1] = out[2] = 255 * white / ( white + black );
					out[3] = 255 * Com_Clamp( 0.0f, 1.0f, white + black ) + 0.5f;
				}
			}
		}
	}
	dotShader = re.RegisterPicture( "*turndots", pic, dotPicture, dotPicture );
	Z_Free( pic );
}

static void SCR_DrawCircle( circle_t circle, float cx, float cy, float radius, const vec4_t color ) {
	const float	half = radius * scr_circles[circle].size * 0.5f / scr_circles[circle].radius;

	re.SetColor( color );
	re.DrawStretchPic( cx - half, cy - half, half * 2, half * 2, (float)scr_circles[circle].x / CIRCLES_W, 0,
		(float)( scr_circles[circle].x + scr_circles[circle].size ) / CIRCLES_W,
		(float)scr_circles[circle].size / CIRCLES_H, circleShader );
}

// alpha is the white's
static void SCR_DrawTurnDot( float cx, float cy, float radius, float alpha ) {
	vec4_t	color = { 1.0f, 1.0f, 1.0f, 1.0f };
	float	half, s, t;
	int		size;

	// the next bigger picture, made a little smaller
	for ( size = 0; size < TURN_DOT_SIZES - 1 && SCR_DotRadius( size ) < radius; size++ )
		;
	half = dotCell * 0.5f * radius / SCR_DotRadius( size );
	s = (float)( ( size & 3 ) * dotCell ) / dotPicture;
	t = (float)( ( size >> 2 ) * dotCell ) / dotPicture;

	color[3] = Com_Clamp( 0.0f, 1.0f, alpha * TURN_DOT_DARK );
	re.SetColor( color );
	re.DrawStretchPic( cx - half, cy - half, half * 2, half * 2, s, t,
		s + (float)dotCell / dotPicture, t + (float)dotCell / dotPicture, dotShader );
}

/*
=================
SCR_DrawTurnDots

For wii-style turning without wii-style aiming (in_gyromouse_turndots): a line
of dots from the crosshair to where the wii-style aiming crosshair would be.
Hidden until that is close to leaving the dead zone, then fading in; past the
dead zone the dots open into bubbles that grow towards the edge of the screen.
The dots nearer the crosshair are fainter, so as not to be mistaken for it.
Each is white edged with black, so one of the two shows on any background
=================
*/
#define TURN_DOTS		6
#define TURN_DOT_REACH	0.9f	// as far out as the wii-style aiming crosshair goes
#define TURN_DOT_ALPHA	0.425f	// the most opaque they get
#define TURN_DOT_START	0.6f	// first seen this far through the dead zone
#define TURN_DOT_CURVE	2.0f	// how steeply they fade in, higher is later

static void SCR_DrawTurnDots( void ) {
	const playerState_t	*ps = &cl.snap.ps;
	float	x, y, r, a, b, inner, innerYaw, innerPitch, alpha, unit, halfW, halfH;
	float	f, d, t;
	int		i;

	if ( !Cvar_VariableIntegerValue( "in_gyromouse_turndots" )
		|| !CL_GyroOn()
		|| !Cvar_VariableIntegerValue( "in_gyromouse_mode" )
		|| Cvar_VariableIntegerValue( "in_gyromouse_freeaim" ) ) {
		return;
	}
	if ( clc.state != CA_ACTIVE || !cl.snap.valid || clc.demoplaying || CL_IsPaused()
		|| ( Key_GetCatcher() & ( KEYCATCH_UI | KEYCATCH_CONSOLE ) ) ) {
		return;
	}
	// not when dead, spectating, following or at the intermission
	if ( ps->pm_type != PM_NORMAL || CL_Following( ps ) ) {
		return;
	}

	x = Com_Clamp( -1.0f, 1.0f, cl_pointerX );
	y = Com_Clamp( -1.0f, 1.0f, cl_pointerY );
	r = sqrt( x * x + y * y );
	if ( r < 0.02f || CL_WheelOpen() ) {
		return;
	}

	// how far the dead zone reaches in this direction, as the turning works it out
	innerYaw = Com_Clamp( 0.1f, 90.0f, Cvar_VariableValue( "in_gyromouse_inner_yaw" ) ) / 100.0f;
	innerPitch = Com_Clamp( 0.1f, 90.0f, Cvar_VariableValue( "in_gyromouse_inner_pitch" ) ) / 100.0f;
	a = x / ( r * innerYaw );
	b = y / ( r * innerPitch );
	inner = 1.0f / sqrt( a * a + b * b );

	// nothing until the pointer is nearly out of the dead zone, then they fade in
	// exponentially, reaching full a quarter of the way from there to the edge
	if ( r <= inner * TURN_DOT_START ) {
		return;
	}
	f = Com_Clamp( 0.0f, 1.0f, ( r - inner * TURN_DOT_START )
		/ ( inner + ( 1.0f - inner ) * 0.25f - inner * TURN_DOT_START ) );
	alpha = TURN_DOT_ALPHA * ( exp( TURN_DOT_CURVE * f ) - 1.0f ) / ( exp( TURN_DOT_CURVE ) - 1.0f );

	unit = cls.glconfig.vidHeight / 720.0f;
	halfW = cls.glconfig.vidWidth * 0.5f;
	halfH = cls.glconfig.vidHeight * 0.5f;

	for ( i = 1; i <= TURN_DOTS; i++ ) {
		f = (float)i / TURN_DOTS;
		d = Com_Clamp( 0.0f, 1.0f, r * f );
		t = Com_Clamp( 0.0f, 1.0f, ( d - inner ) / ( 1.0f - inner ) );
		// each dot fades on its own: the one by the crosshair is all but unseen
		if ( alpha * f * f < 0.01f ) {
			continue;
		}
		SCR_DrawTurnDot( halfW + x * f * TURN_DOT_REACH * halfW, halfH + y * f * TURN_DOT_REACH * halfH,
			( TURN_DOT_SMALL + 1.5f * d + 11.0f * t ) * unit, alpha * f * f );
	}
	re.SetColor( NULL );
}

/*
=================
SCR_DrawWeaponWheel

Shown while +weaponwheel is held: the game's weapons around the middle of the
screen, each with its ammo. Ones you don't have are faint
=================
*/
static void SCR_DrawWheelText( const char *s, float cx, float y, float h, const vec4_t color ) {
	vec4_t	shadow = { 0.0f, 0.0f, 0.0f, 0.8f };
	float	x = cx - h * strlen( s ) * 0.5f;

	SCR_DrawToastString( s, x + h * 0.08f, y + h * 0.08f, h, h, shadow );
	SCR_DrawToastString( s, x, y, h, h, color );
}

static void SCR_DrawWeaponWheel( void ) {
	const vec4_t	back = { 0.0f, 0.0f, 0.0f, 0.45f };
	const vec4_t	slot = { 0.15f, 0.15f, 0.15f, 0.8f };
	const vec4_t	picked = { 1.0f, 0.75f, 0.1f, 0.9f };
	const vec4_t	inHand = { 1.0f, 1.0f, 1.0f, 0.9f };
	const vec4_t	white = { 1.0f, 1.0f, 1.0f, 1.0f };
	const vec4_t	grey = { 0.6f, 0.6f, 0.6f, 1.0f };
	const playerState_t	*ps = &cl.snap.ps;
	const clWeapon_t	*weapons[MAX_WEAPONS];
	const char	*name = NULL;
	vec4_t	tint;
	float	unit, midX, midY, x, y, angle, size, ring, fit;
	int		i, j, count, weapon, owned, choice, shown, held;
	const qboolean	urt = !Q_stricmp( Cvar_VariableString( "fs_game" ), "q3ut4" );

	if ( !CL_WeaponWheelOpen() ) {
		return;
	}
	unit = cls.glconfig.vidHeight / 720.0f;
	midX = cls.glconfig.vidWidth * 0.5f;
	midY = cls.glconfig.vidHeight * 0.5f;
	ring = 215.0f * unit;
	owned = CL_OwnedWeapons();
	held = ps->weapon;
	// Urban Terror's ps.weapon is which of the carried weapons is in hand
	if ( urt ) {
		held = ( ps->weapon >= 0 && ps->weapon < MAX_POWERUPS ) ? ps->powerups[ps->weapon] & 0xff : WP_NONE;
	}
	choice = CL_WeaponWheelChoice();
	count = CL_WheelWeapons( weapons );
	// slots shrink when a mod has more weapons than fit full size
	fit = count > 12 ? 12.0f / count : 1.0f;
	shown = choice ? choice : held;

	SCR_DrawCircle( CIRCLE_WHEEL, midX, midY, ring + 70.0f * unit, back );

	for ( i = 0; i < count; i++ ) {
		weapon = weapons[i]->number;
		angle = i * 2.0f * M_PI / count;
		x = midX + sin( angle ) * ring;
		y = midY - cos( angle ) * ring;

		if ( shown == weapon ) {
			name = weapons[i]->name;
		}
		if ( choice == weapon ) {
			SCR_DrawCircle( CIRCLE_DISC, x, y, 54.0f * unit * fit, picked );
		} else if ( held == weapon ) {
			SCR_DrawCircle( CIRCLE_RING, x, y, 54.0f * unit * fit, inHand );
		}
		SCR_DrawCircle( CIRCLE_DISC, x, y, 48.0f * unit * fit, slot );

		tint[0] = tint[1] = tint[2] = tint[3] = 1.0f;
		if ( urt ) {
			// each carried weapon has its number, rounds, fire mode and spare
			// magazines in one of ps.powerups, a byte to each
			const char	*kind = weapons[i]->classname;
			int			rounds = 0, mags = 0;

			for ( j = 0; j < MAX_POWERUPS; j++ ) {
				if ( ( ps->powerups[j] & 0xff ) == weapon ) {
					rounds = ( ps->powerups[j] >> 8 ) & 0xff;
					mags = ( ps->powerups[j] >> 24 ) & 0xff;
					break;
				}
			}
			if ( !rounds && !mags ) {
				tint[3] = 0.45f;
			}
			// its pictures are twice as wide as they are tall
			size = ( choice == weapon ? 100.0f : 84.0f ) * unit * fit;
			re.SetColor( tint );
			re.DrawStretchPic( x - size * 0.5f, y - size * 0.35f, size, size * 0.5f, 0, 0, 1, 1,
				re.RegisterShaderNoMip( weapons[i]->icon ) );
			if ( Q_stristr( kind, "knife" ) || Q_stristr( kind, "grenade" ) ) {
				SCR_DrawWheelText( va( "%i", rounds ), x, y + 22.0f * unit * fit, 14.0f * unit * fit, white );
			} else if ( !Q_stristr( kind, "bomb" ) ) {
				SCR_DrawWheelText( va( "%i|%i", rounds, mags ), x, y + 22.0f * unit * fit, 14.0f * unit * fit, white );
			}
			continue;
		}

		// faint if you don't have it, half if it is out of ammo
		if ( !( owned & ( 1 << weapon ) ) ) {
			tint[3] = 0.15f;
		} else if ( !ps->ammo[weapon] ) {
			tint[3] = 0.45f;
		}
		size = ( choice == weapon ? 64.0f : 54.0f ) * unit * fit;
		re.SetColor( tint );
		re.DrawStretchPic( x - size * 0.5f, y - size * 0.55f, size, size, 0, 0, 1, 1,
			re.RegisterShaderNoMip( weapons[i]->icon ) );

		// (the gauntlet has no ammo to count)
		if ( ( owned & ( 1 << weapon ) ) && weapon != WP_GAUNTLET && ps->ammo[weapon] >= 0 ) {
			SCR_DrawWheelText( va( "%i", ps->ammo[weapon] ), x, y + 25.0f * unit * fit, 14.0f * unit * fit, white );
		}
	}

	// where the gyro has moved to
	if ( CL_WeaponWheelCursor( &x, &y ) ) {
		SCR_DrawCircle( CIRCLE_DISC, midX + x * ( ring - 70.0f * unit ), midY + y * ( ring - 70.0f * unit ),
			7.0f * unit, white );
	}

	// the name of what letting go will give you, in the middle
	if ( name ) {
		SCR_DrawWheelText( name, midX, midY + 30.0f * unit, 18.0f * unit,
			( owned & ( 1 << shown ) ) ? white : grey );
	}
	re.SetColor( NULL );
}

/*
=================
SCR_DrawCommandWheel

Shown while +commandwheel is held: what there is to say, in words around the
middle of the screen, each growing outwards from where the stick picks it
=================
*/
static void SCR_DrawCommandWheel( void ) {
	const vec4_t	back = { 0.0f, 0.0f, 0.0f, 0.55f };
	const vec4_t	box = { 0.1f, 0.1f, 0.1f, 0.75f };
	const vec4_t	picked = { 1.0f, 0.75f, 0.1f, 0.9f };
	const vec4_t	white = { 1.0f, 1.0f, 1.0f, 1.0f };
	const vec4_t	grey = { 0.7f, 0.7f, 0.7f, 1.0f };
	const vec4_t	black = { 0.0f, 0.0f, 0.0f, 1.0f };
	const char		*labels[WHEEL_SLOTS], *title;
	const float		unit = cls.glconfig.vidHeight / 720.0f;
	const float		midX = cls.glconfig.vidWidth * 0.5f;
	const float		midY = cls.glconfig.vidHeight * 0.5f;
	const float		letter = 15.0f * unit, boxH = 34.0f * unit, pad = 10.0f * unit;
	float			x, y, w;
	int				i, count, page, choice;
	qboolean		opens;

	if ( !CL_CommandWheelOpen( &page, &choice ) ) {
		return;
	}
	count = CL_CommandWheelSlots( page, labels, &title );

	SCR_DrawCircle( CIRCLE_DISC, midX, midY, 130.0f * unit, back );

	for ( i = 0; i < count; i++ ) {
		const float	angle = i * 2.0f * M_PI / count;
		const float	side = sin( angle );
		char		text[32];

		Q_strncpyz( text, labels[i], sizeof( text ) );
		w = strlen( text ) * letter + pad * 2.0f;
		y = midY - cos( angle ) * 200.0f * unit;
		if ( side > 0.1f ) {
			x = midX + side * 190.0f * unit;
		} else if ( side < -0.1f ) {
			x = midX + side * 190.0f * unit - w;
		} else {
			x = midX - w * 0.5f;
		}

		re.SetColor( i == choice ? picked : box );
		re.DrawStretchPic( x, y - boxH * 0.5f, w, boxH, 0, 0, 0, 0, cls.whiteShader );
		if ( i == choice ) {
			SCR_DrawToastString( text, x + pad, y - letter * 0.5f, letter, letter, black );
		} else {
			SCR_DrawWheelText( text, x + w * 0.5f, y - letter * 0.5f, letter, white );
		}
	}

	// where the gyro has moved to
	if ( CL_WeaponWheelCursor( &x, &y ) ) {
		SCR_DrawCircle( CIRCLE_DISC, midX + x * 120.0f * unit, midY + y * 120.0f * unit, 7.0f * unit, white );
	}

	// what the trigger does. A page has to be opened first, and a command is also
	// sent by letting go of the button
	opens = choice >= 0 && CL_CommandWheelOpens( page, choice ) >= 0;
	SCR_DrawWheelText( title, midX, midY - 20.0f * unit, 14.0f * unit, white );
	if ( opens ) {
		SCR_DrawWheelText( page && !CL_CommandWheelOpens( page, choice ) ? "fire to go back" : "fire to open", midX, midY + 8.0f * unit, 12.0f * unit, grey );
	} else if ( choice >= 0 ) {
		SCR_DrawWheelText( CL_CommandWheelCommand( page, choice ) ? "fire to send" : "fire to close",
			midX, midY + 8.0f * unit, 12.0f * unit, grey );
	}
	re.SetColor( NULL );
}

/*
=================
SCR_DrawMotionInfo

What the gyro connection is losing, while testing it (in_gyromouse_info)
=================
*/
static void SCR_DrawMotionInfo( void ) {
	vec4_t	shadow = { 0.0f, 0.0f, 0.0f, 0.8f };
	vec4_t	white = { 1.0f, 1.0f, 1.0f, 1.0f };
	float	h, x, y;
	int		i;

	if ( clc.state != CA_ACTIVE || ( Key_GetCatcher() & ( KEYCATCH_UI | KEYCATCH_CONSOLE ) ) ) {
		return;
	}
	h = cls.glconfig.vidHeight * 14.0f / 720.0f;
	for ( i = 0; i < 2; i++ ) {
		if ( !cl_motionInfo[i][0] ) {
			continue;
		}
		x = ( cls.glconfig.vidWidth - h * strlen( cl_motionInfo[i] ) ) * 0.5f;
		y = cls.glconfig.vidHeight * 0.66f + i * h * 1.3f;
		SCR_DrawToastString( cl_motionInfo[i], x + h * 0.08f, y + h * 0.08f, h, h, shadow );
		SCR_DrawToastString( cl_motionInfo[i], x, y, h, h, white );
	}
}

#ifdef USE_VOIP
/*
=================
SCR_DrawVoipMeter
=================
*/
void SCR_DrawVoipMeter( void ) {
	char	buffer[16];
	char	string[256];
	int limit, i;

	if (!cl_voipShowMeter->integer)
		return;  // player doesn't want to show meter at all.
	else if (!cl_voipSend->integer)
		return;  // not recording at the moment.
	else if (clc.state != CA_ACTIVE)
		return;  // not connected to a server.
	else if (!clc.voipEnabled)
		return;  // server doesn't support VoIP.
	else if (clc.demoplaying)
		return;  // playing back a demo.
	else if (!cl_voip->integer)
		return;  // client has VoIP support disabled.

	limit = (int) (clc.voipPower * 10.0f);
	if (limit > 10)
		limit = 10;

	for (i = 0; i < limit; i++)
		buffer[i] = '*';
	while (i < 10)
		buffer[i++] = ' ';
	buffer[i] = '\0';

	sprintf( string, "VoIP: [%s]", buffer );
	SCR_DrawStringExt( 320 - strlen( string ) * 4, 10, 8, string, g_color_table[7], qtrue, qfalse );
}
#endif




/*
===============================================================================

DEBUG GRAPH

===============================================================================
*/

static	int			current;
static	float		values[1024];

/*
==============
SCR_DebugGraph
==============
*/
void SCR_DebugGraph (float value)
{
	values[current] = value;
	current = (current + 1) % ARRAY_LEN(values);
}

/*
==============
SCR_DrawDebugGraph
==============
*/
void SCR_DrawDebugGraph (void)
{
	int		a, x, y, w, i, h;
	float	v;

	//
	// draw the graph
	//
	w = cls.glconfig.vidWidth;
	x = 0;
	y = cls.glconfig.vidHeight;
	re.SetColor( g_color_table[0] );
	re.DrawStretchPic(x, y - cl_graphheight->integer, 
		w, cl_graphheight->integer, 0, 0, 0, 0, cls.whiteShader );
	re.SetColor( NULL );

	for (a=0 ; a<w ; a++)
	{
		i = (ARRAY_LEN(values)+current-1-(a % ARRAY_LEN(values))) % ARRAY_LEN(values);
		v = values[i];
		v = v * cl_graphscale->integer + cl_graphshift->integer;
		
		if (v < 0)
			v += cl_graphheight->integer * (1+(int)(-v / cl_graphheight->integer));
		h = (int)v % cl_graphheight->integer;
		re.DrawStretchPic( x+w-1-a, y - h, 1, h, 0, 0, 0, 0, cls.whiteShader );
	}
}

//=============================================================================

/*
==================
SCR_Init
==================
*/
void SCR_Init( void ) {
	cl_timegraph = Cvar_Get ("timegraph", "0", CVAR_CHEAT);
	cl_debuggraph = Cvar_Get ("debuggraph", "0", CVAR_CHEAT);
	cl_graphheight = Cvar_Get ("graphheight", "32", CVAR_CHEAT);
	cl_graphscale = Cvar_Get ("graphscale", "1", CVAR_CHEAT);
	cl_graphshift = Cvar_Get ("graphshift", "0", CVAR_CHEAT);
	cl_showTimes = Cvar_Get ("cl_showTimes", "0", CVAR_ARCHIVE);

	SCR_ResetTimes();
	scr_initialized = qtrue;
}


//=======================================================

// what is drawn over a player's own view
void SCR_DrawPlayerOverlays( void ) {
	SCR_DrawTurnDots();
	SCR_DrawAimAssistInfo();
	SCR_DrawMotionInfo();
	SCR_DrawWeaponWheel();
	SCR_DrawCommandWheel();
}

static int SCR_MenuTime( void ) {
#ifdef __SWITCH__	// background lookups
	return CL_Masters_MenuTime();
#else
	return cls.realtime;
#endif
}

/*
==================
SCR_DrawScreenField

This will be called twice if rendering in stereo mode
==================
*/
void SCR_DrawScreenField( stereoFrame_t stereoFrame ) {
	qboolean uiFullscreen;

	re.BeginFrame( stereoFrame );
#ifdef __SWITCH__	// mod menus
	CL_NxMenu_BeginFrame();
#endif

	uiFullscreen = (uivm && VM_Call( uivm, UI_IS_FULLSCREEN ));
#ifdef __SWITCH__	// split screen
	// the others are still playing
	if ( CL_Local_Shared() ) {
		uiFullscreen = qfalse;
	}
#endif

	// wide aspect ratio screens need to have the sides cleared
	// unless they are displaying game renderings
	if ( uiFullscreen || clc.state < CA_LOADING ) {
		if ( cls.glconfig.vidWidth * 480 > cls.glconfig.vidHeight * 640 ) {
			re.SetColor( g_color_table[0] );
			re.DrawStretchPic( 0, 0, cls.glconfig.vidWidth, cls.glconfig.vidHeight, 0, 0, 0, 0, cls.whiteShader );
			re.SetColor( NULL );
		}
	}

	// if the menu is going to cover the entire screen, we
	// don't need to render anything under it
	if ( uivm && !uiFullscreen ) {
		switch( clc.state ) {
		default:
			Com_Error( ERR_FATAL, "SCR_DrawScreenField: bad clc.state" );
			break;
		case CA_CINEMATIC:
			SCR_DrawCinematic();
			break;
		case CA_DISCONNECTED:
			// force menu up
			S_StopAllSounds();
			VM_Call( uivm, UI_SET_ACTIVE_MENU, UIMENU_MAIN );
			break;
		case CA_CONNECTING:
		case CA_CHALLENGING:
		case CA_CONNECTED:
			// connecting clients will only show the connection dialog
			// refresh to update the time
			VM_Call( uivm, UI_REFRESH, SCR_MenuTime() );
			VM_Call( uivm, UI_DRAW_CONNECT_SCREEN, qfalse );
			break;
		case CA_LOADING:
		case CA_PRIMED:
			// draw the game information screen and loading progress
			CL_CGameRendering(stereoFrame);

			// also draw the connection information, so it doesn't
			// flash away too briefly on local or lan games
			// refresh to update the time
			VM_Call( uivm, UI_REFRESH, SCR_MenuTime() );
			VM_Call( uivm, UI_DRAW_CONNECT_SCREEN, qtrue );
			break;
		case CA_ACTIVE:
			// always supply STEREO_CENTER as vieworg offset is now done by the engine.
#ifdef __SWITCH__	// split screen
			// everyone in their own part of the screen
			if ( !CL_Local_DrawViews( stereoFrame ) )
#endif
			{
				CL_CGameRendering(stereoFrame);
				SCR_DrawPlayerOverlays();
			}
			SCR_DrawDemoRecording();
#ifdef USE_VOIP
#ifdef __SWITCH__	// voice chat
			CL_Voip_DrawTalkers();
#endif
			SCR_DrawVoipMeter();
#endif
			SCR_DrawToast( 0, 0, 0, cls.glconfig.vidWidth, cls.glconfig.vidHeight );
			break;
		}
	}

	// the menu draws next
#ifdef __SWITCH__	// split screen
	CL_Local_BeginMenu();
#endif
	if ( Key_GetCatcher( ) & KEYCATCH_UI && uivm ) {
		VM_Call( uivm, UI_REFRESH, SCR_MenuTime() );
	}

#ifdef __SWITCH__	// mod menus
	CL_NxMenu_Draw();
#endif
#ifdef __SWITCH__	// split screen
	CL_Split_Draw();
	CL_Cursor_Draw();
	CL_Local_EndMenu();
#endif

	// console draws next
	Con_DrawConsole ();

	// debug graph can be drawn on top of anything
	if ( cl_debuggraph->integer || cl_timegraph->integer || cl_debugMove->integer ) {
		SCR_DrawDebugGraph ();
	}
}

// Durations are wall milliseconds on the CPU, including driver calls.
// A worker overlaps the main thread. Never add it to the frame duration.
typedef struct {
	int total, front, render, sync, pace;
	qboolean threaded;
} screenSample_t;

#define TIME_SAMPLES 120

static struct {
	int history[TIME_SAMPLES];
	int next, count, missed, p95, p99;
	unsigned lastEnd;
	int serverId, width, height, mode;
	connstate_t state;
	qboolean armed, pending;
	screenSample_t previous;
	screenSample_t sum;
	int frames, longest;
	char text[144];
} scr_times;

static void SCR_ResetTimes( void ) {
	Com_Memset( &scr_times, 0, sizeof( scr_times ) );
}

// Nearest number of 60 Hz refresh intervals. Submission timestamps do
// not tell us which frames reached the display.
static int SCR_Missed( float ms ) {
	return MAX( 0, (int)( ms * 0.06f + 0.5f ) - 1 );
}

static int SCR_CompareTimes( const void *a, const void *b ) {
	return *(const int *)a - *(const int *)b;
}

static void SCR_PushTime( int ms ) {
	int sorted[TIME_SAMPLES];
	const int i = scr_times.next;

	scr_times.missed -= SCR_Missed( scr_times.history[i] );
	scr_times.missed += SCR_Missed( ms );
	scr_times.history[i] = ms;
	scr_times.next = ( i + 1 ) % TIME_SAMPLES;
	if ( scr_times.count < TIME_SAMPLES ) {
		scr_times.count++;
	}
	// Sort a snapshot only at the text refresh, preserving display order.
	if ( scr_times.sum.total + ms >= 500 ) {
		int n = scr_times.count;

		Com_Memcpy( sorted, scr_times.history, n * sizeof( int ) );
		qsort( sorted, n, sizeof( int ), SCR_CompareTimes );
		scr_times.p95 = sorted[( n * 95 - 1 ) / 100];
		scr_times.p99 = sorted[( n * 99 - 1 ) / 100];
	}
}

static void SCR_TimeRect( float x, float y, float w, float h, const vec4_t color ) {
	re.SetColor( color );
	re.DrawStretchPic( x, y, w, h, 0, 0, 0, 0, cls.whiteShader );
}

static void SCR_DrawFrameGraph( float x, float y, float h ) {
	static const vec4_t bg = { 0.02f, 0.03f, 0.05f, 0.85f };
	static const vec4_t normal = { 0.2f, 0.82f, 1, 1 };
	static const vec4_t late = { 1, 0.32f, 0.16f, 1 };
	static const vec4_t line = { 1, 0.9f, 0.35f, 1 };
	static const vec4_t white = { 1, 1, 1, 1 };
	const float width = h * 68, step = width / TIME_SAMPLES;
	const float bottom = y + h * 5;
	char label[96];
	int i;

	SCR_TimeRect( x - h * 0.5f, y - h * 1.4f, width + h, h * 8, bg );
	for ( i = 0; i < scr_times.count; i++ ) {
		int index = ( scr_times.next + TIME_SAMPLES - 1 - i ) % TIME_SAMPLES;
		int ms = scr_times.history[index];
		float bar = MAX( 1, MIN( 4 * h, ms * 0.06f * h ) );

		SCR_TimeRect( x + width - ( i + 1 ) * step, bottom - bar,
			step, bar, SCR_Missed( ms ) ? late : normal );
	}
	SCR_TimeRect( x, bottom - h, width, MAX( 1, h / 10 ), line );
	re.SetColor( NULL );
	if ( scr_times.text[0] ) {
		Com_sprintf( label, sizeof( label ), "16.7 ms budget  |  p95 %i  p99 %i ms  |  est. missed %i in %i frames",
			scr_times.p95, scr_times.p99, scr_times.missed, scr_times.count );
	} else {
		Q_strncpyz( label, "16.7 ms budget  |  Sampling...", sizeof( label ) );
	}
	SCR_DrawToastString( label, x, bottom + h * 0.25f, h * 0.75f, h, white );
}

static void SCR_DrawTimes( void ) {
	static const vec4_t shadow = { 0, 0, 0, 0.8f };
	static const vec4_t white = { 1, 1, 1, 1 };
	const float h = MIN( cls.glconfig.vidHeight * 14.0f / 720, cls.glconfig.vidWidth / 88.0f );
	const qboolean graph = cl_showTimes->integer >= 2;
	const float x = h, y = graph ? h * 3 : cls.glconfig.vidHeight * 0.5f - h * 2;

	const float w = graph ? MIN( h * 0.8f, h * 68 / MAX( 1, strlen( scr_times.text ) ) ) : h * 0.8f;

	if ( graph ) {
		SCR_DrawFrameGraph( x, y + h * 1.2f, h );
	}

	SCR_DrawToastString( scr_times.text, x + h * 0.08f, y + h * 0.08f, w, h, shadow );
	SCR_DrawToastString( scr_times.text, x, y, w, h, white );
}

static void SCR_RecordTime( screenSample_t s ) {
	screenSample_t *sum = &scr_times.sum;

	if ( cl_showTimes->integer >= 2 ) {
		SCR_PushTime( s.total );
	}
	scr_times.longest = MAX( scr_times.longest, s.total );
	sum->total += s.total;
	sum->front += s.front;
	sum->render += s.render;
	sum->sync += s.sync;
	sum->pace += s.pace;
	scr_times.frames++;
	if ( sum->total >= 500 ) {
		const float f = 1.0f / scr_times.frames;

		Com_sprintf( scr_times.text, sizeof( scr_times.text ),
			"%i fps (low %i)  ms %.1f  front %.1f  render %.1f  sync %.1f  pace %.1f  %s",
			(int)( 1000.0f * scr_times.frames / sum->total + 0.5f ),
			1000 / MAX( scr_times.longest, 1 ), sum->total * f, sum->front * f,
			sum->render * f, sum->sync * f, sum->pace * f, s.threaded ? "SMP" : "single" );
		Com_Memset( sum, 0, sizeof( *sum ) );
		scr_times.frames = scr_times.longest = 0;
	}
}

static qboolean SCR_TimingEnabled( void ) {
	if ( !cl_showTimes->integer || !re.FrameTiming || CL_IsPaused() ) {
		return qfalse;
	}
#ifdef __SWITCH__	// background
	if ( CL_Away() ) {
		return qfalse;
	}
#endif
	return clc.state < CA_LOADING || clc.state == CA_ACTIVE;
}

static void SCR_AddTimes( qboolean enabled ) {
	frameTiming_t t;
	screenSample_t s;
	unsigned now, elapsed;
	const int paced = cls.pacedTime;

	cls.pacedTime = 0;
	if ( !enabled && !scr_times.armed ) {
		return;
	}
	if ( re.FrameTiming ) {
		re.FrameTiming( &t, enabled ? Sys_Milliseconds : NULL );
	}
	if ( !enabled ) {
		SCR_ResetTimes();
		return;
	}

	now = Sys_Milliseconds();
	elapsed = now - scr_times.lastEnd;
	// Seed only after submission. Discard partial intervals across loads,
	// display changes, suspended clocks or a missing swap command.
	if ( !scr_times.armed || scr_times.mode != cl_showTimes->integer || elapsed >= 1000 || !t.submitted ||
		scr_times.state != clc.state || scr_times.serverId != cl.serverId ||
		scr_times.width != cls.glconfig.vidWidth || scr_times.height != cls.glconfig.vidHeight ) {
		SCR_ResetTimes();
		scr_times.armed = qtrue;
		scr_times.mode = cl_showTimes->integer;
		scr_times.state = clc.state;
		scr_times.serverId = cl.serverId;
		scr_times.width = cls.glconfig.vidWidth;
		scr_times.height = cls.glconfig.vidHeight;
		scr_times.lastEnd = now;
		return;
	}
	scr_times.lastEnd = now;

	// At most one job is outstanding. Drain it before recording the
	// current interval, even when the renderer just went single-threaded.
	if ( scr_times.pending && t.completed ) {
		scr_times.previous.render += t.workerMsec;
		SCR_RecordTime( scr_times.previous );
	}
	s.total = elapsed;
	s.sync = t.waitMsec;
	s.pace = MAX( 0, paced );
	s.render = t.inlineMsec;
	s.front = MAX( 0, s.total - s.sync - s.pace - s.render );
	s.threaded = t.threaded;
	scr_times.pending = s.threaded;
	if ( s.threaded ) {
		scr_times.previous = s;
	} else {
		SCR_RecordTime( s );
	}
}

/*
==================
SCR_UpdateScreen

This is called every frame, and can also be called explicitly to flush
text to the screen.
==================
*/
void SCR_UpdateScreen( void ) {
	static int	recursive;

	if ( !scr_initialized ) {
		return;				// not initialized yet
	}

	if ( ++recursive > 2 ) {
		Com_Error( ERR_FATAL, "SCR_UpdateScreen: recursively called" );
	}
	recursive = 1;

	// If there is no VM, there are also no rendering commands issued. Stop the renderer in
	// that case.
	if( uivm || com_dedicated->integer )
	{
		// XXX
		int in_anaglyphMode = Cvar_VariableIntegerValue("r_anaglyphMode");
		const qboolean timing = SCR_TimingEnabled();
		// if running in stereo, we need to draw the frame twice
		if ( cls.glconfig.stereoEnabled || in_anaglyphMode) {
			SCR_DrawScreenField( STEREO_LEFT );
			SCR_DrawScreenField( STEREO_RIGHT );
		} else {
			SCR_DrawScreenField( STEREO_CENTER );
		}

		// Global overlays go here, once after all local and stereo views.
		if ( timing && scr_times.mode == cl_showTimes->integer ) {
			SCR_DrawTimes();
		}
#ifdef __SWITCH__	// split screen
		// Above gameplay and menus, once for all views. Leave room for the timing graph.
		if ( CL_ShowKeyboardNotice() ) {
			static const char message[] = "Keyboard and mouse are disabled on this server.";
			static const vec4_t white = { 1, 1, 1, 1 };
			static const vec4_t shade = { 0, 0, 0, 0.8f };
			const float h = cls.glconfig.vidHeight / 32.0f;
			const float w = MIN( h * 0.8f, cls.glconfig.vidWidth * 0.92f / ( sizeof( message ) - 1 ) );
			const float width = w * ( sizeof( message ) - 1 );
			const float x = ( cls.glconfig.vidWidth - width ) * 0.5f;
			const float y = timing && cl_showTimes->integer >= 2 ? h * 6 : h * 1.6f;

			re.SetColor( shade );
			re.DrawStretchPic( x - w, y - h * 0.25f, width + 2 * w, h * 1.5f, 0, 0, 1, 1, cls.whiteShader );
			re.SetColor( NULL );
			SCR_DrawToastString( message, x, y, w, h, white );
		}
#endif
		if ( com_speeds->integer ) {
			re.EndFrame( &time_frontend, &time_backend );
		} else {
			re.EndFrame( NULL, NULL );
		}
		SCR_AddTimes( timing );
	}
	
	recursive = 0;
}

