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

static struct {
	char	text[2][64];
	vec4_t	color[2];
	int		endTime;
} scr_toast;

static void SCR_SetToast( const char *text1, const vec4_t color1, const char *text2, const vec4_t color2 ) {
	Q_strncpyz( scr_toast.text[0], text1, sizeof( scr_toast.text[0] ) );
	Vector4Copy( color1, scr_toast.color[0] );
	Q_strncpyz( scr_toast.text[1], text2, sizeof( scr_toast.text[1] ) );
	Vector4Copy( color2, scr_toast.color[1] );
	scr_toast.endTime = cls.realtime + TOAST_MS;
}

void SCR_ShowToastState( const char *label, qboolean enabled ) {
	static const vec4_t white = { 1.0f, 1.0f, 1.0f, 1.0f };
	static const vec4_t green = { 0.2f, 1.0f, 0.2f, 1.0f };
	static const vec4_t orange = { 1.0f, 0.6f, 0.1f, 1.0f };

#ifdef __SWITCH__	// split screen
	// say whose it was
	if ( CL_Local_Current() > 1 ) {
		label = va( "P%i %s", CL_Local_Current(), label );
	}
#endif
	SCR_SetToast( va( "%s ", label ), white, enabled ? "Enabled" : "Disabled", enabled ? green : orange );
}

void SCR_ShowToastError( const char *text ) {
	static const vec4_t red = { 1.0f, 0.2f, 0.2f, 1.0f };

#ifdef __SWITCH__	// split screen
	if ( CL_Local_Current() > 1 ) {
		text = va( "P%i %s", CL_Local_Current(), text );
	}
#endif
	SCR_SetToast( text, red, "", red );
}

#ifdef __SWITCH__	// split screen
void SCR_ShowToastInfo( const char *text ) {
	static const vec4_t white = { 1.0f, 1.0f, 1.0f, 1.0f };

	SCR_SetToast( text, white, "", white );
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

static void SCR_DrawToast( void ) {
	const int remaining = scr_toast.endTime - cls.realtime;
	const int len = (int)( strlen( scr_toast.text[0] ) + strlen( scr_toast.text[1] ) );
	float h, w, x, y, alpha;
	vec4_t shadow, color;
	int i;

	if ( remaining <= 0 || len == 0 ) {
		return;
	}

	h = cls.glconfig.vidHeight * 20.0f / 720.0f;
	w = h;
	// long messages get narrower letters so that they still fit on the screen
	if ( w * len > cls.glconfig.vidWidth * 0.94f ) {
		w = cls.glconfig.vidWidth * 0.94f / len;
	}
	x = ( cls.glconfig.vidWidth - w * len ) * 0.5f;
	y = cls.glconfig.vidHeight * 0.05f;
	alpha = remaining < TOAST_FADE_MS ? (float)remaining / TOAST_FADE_MS : 1.0f;

	// a dark copy underneath keeps it readable on any background
	shadow[0] = shadow[1] = shadow[2] = 0.0f;
	shadow[3] = 0.8f * alpha;
	SCR_DrawToastString( scr_toast.text[1], SCR_DrawToastString( scr_toast.text[0], x + h * 0.05f, y + h * 0.05f, w, h, shadow ), y + h * 0.05f, w, h, shadow );

	for ( i = 0; i < 2; i++ ) {
		Vector4Copy( scr_toast.color[i], color );
		color[3] *= alpha;
		x = SCR_DrawToastString( scr_toast.text[i], x, y, w, h, color );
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
SCR_DrawDot

A filled circle, or a ring when inner is above 0, in screen pixels. Drawn a row
at a time, with part-covered pixels at the ends of a row faded to smooth it
=================
*/
static void SCR_DrawSpan( float x1, float x2, float y, const vec4_t color ) {
	vec4_t	edge;
	float	left = ceil( x1 ), right = floor( x2 );

	Vector4Copy( color, edge );
	if ( right < left ) {	// inside a single pixel
		edge[3] = color[3] * ( x2 - x1 );
		re.SetColor( edge );
		re.DrawStretchPic( floor( x1 ), y, 1, 1, 0, 0, 1, 1, cls.whiteShader );
		return;
	}
	if ( left - x1 > 0.0f ) {
		edge[3] = color[3] * ( left - x1 );
		re.SetColor( edge );
		re.DrawStretchPic( left - 1, y, 1, 1, 0, 0, 1, 1, cls.whiteShader );
	}
	if ( x2 - right > 0.0f ) {
		edge[3] = color[3] * ( x2 - right );
		re.SetColor( edge );
		re.DrawStretchPic( right, y, 1, 1, 0, 0, 1, 1, cls.whiteShader );
	}
	if ( right > left ) {
		re.SetColor( color );
		re.DrawStretchPic( left, y, right - left, 1, 0, 0, 1, 1, cls.whiteShader );
	}
}

static void SCR_DrawDot( float cx, float cy, float outer, float inner, const vec4_t color ) {
	float	y, dy, xo, xi;

	for ( y = floor( cy - outer ); y < cy + outer; y += 1.0f ) {
		dy = y + 0.5f - cy;
		if ( fabs( dy ) >= outer ) {
			continue;
		}
		xo = sqrt( outer * outer - dy * dy );
		if ( fabs( dy ) < inner ) {
			xi = sqrt( inner * inner - dy * dy );
			SCR_DrawSpan( cx - xo, cx - xi, y, color );
			SCR_DrawSpan( cx + xi, cx + xo, y, color );
		} else {
			SCR_DrawSpan( cx - xo, cx + xo, y, color );
		}
	}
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
#define TURN_DOT_EDGE	1.75f	// how wide the black edge is, at 720p
#define TURN_DOT_DARK	1.8f	// and how much more opaque than the white

static void SCR_DrawTurnDots( void ) {
	const playerState_t	*ps = &cl.snap.ps;
	float	x, y, r, a, b, inner, innerYaw, innerPitch, alpha, unit, halfW, halfH;
	float	f, d, t, radius, ring, cx, cy;
	vec4_t	color = { 1.0f, 1.0f, 1.0f, 1.0f };
	vec4_t	dark = { 0.0f, 0.0f, 0.0f, 1.0f };
	float	edge, hole;
	int		i;

	if ( !Cvar_VariableIntegerValue( "in_gyromouse_turndots" )
		|| !CL_GyroOn()
		|| !Cvar_VariableIntegerValue( "in_gyromouse_mode" )
		|| Cvar_VariableIntegerValue( "in_gyromouse_freeaim" ) ) {
		return;
	}
	if ( clc.state != CA_ACTIVE || !cl.snap.valid || clc.demoplaying || cl_paused->integer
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
	if ( r < 0.02f || CL_WeaponWheelOpen() ) {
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
	ring = 2.5f * unit;		// a dot smaller than this stays solid
	edge = TURN_DOT_EDGE * unit;

	for ( i = 1; i <= TURN_DOTS; i++ ) {
		f = (float)i / TURN_DOTS;
		d = Com_Clamp( 0.0f, 1.0f, r * f );
		t = Com_Clamp( 0.0f, 1.0f, ( d - inner ) / ( 1.0f - inner ) );
		radius = ( 2.0f + 1.5f * d + 11.0f * t ) * unit;
		cx = halfW + x * f * TURN_DOT_REACH * halfW;
		cy = halfH + y * f * TURN_DOT_REACH * halfH;

		// each dot fades on its own: the one by the crosshair is all but unseen
		color[3] = alpha * f * f;
		if ( color[3] < 0.01f ) {
			continue;
		}
		// The black goes beside the white, not under it, to leave it as white
		// as it was: outside, and inside a bubble too
		dark[3] = Com_Clamp( 0.0f, 1.0f, color[3] * TURN_DOT_DARK );
		hole = Com_Clamp( 0.0f, radius, radius - ring );
		SCR_DrawDot( cx, cy, radius + edge, radius, dark );
		SCR_DrawDot( cx, cy, radius, hole, color );
		if ( hole > 0.0f ) {
			SCR_DrawDot( cx, cy, hole, Com_Clamp( 0.0f, hole, hole - edge ), dark );
		}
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

// a disc, or a ring, drawn in rows 2 pixels deep: there are too many of these
// on the wheel to smooth their edges the way SCR_DrawDot does
static void SCR_DrawWheelDisc( float cx, float cy, float outer, float inner, const vec4_t color ) {
	float	y, dy, xo, xi;

	re.SetColor( color );
	for ( y = floor( cy - outer ); y < cy + outer; y += 2.0f ) {
		dy = y + 1.0f - cy;
		if ( fabs( dy ) >= outer ) {
			continue;
		}
		xo = sqrt( outer * outer - dy * dy );
		if ( fabs( dy ) < inner ) {
			xi = sqrt( inner * inner - dy * dy );
			re.DrawStretchPic( cx - xo, y, xo - xi, 2, 0, 0, 1, 1, cls.whiteShader );
			re.DrawStretchPic( cx + xi, y, xo - xi, 2, 0, 0, 1, 1, cls.whiteShader );
		} else {
			re.DrawStretchPic( cx - xo, y, xo * 2, 2, 0, 0, 1, 1, cls.whiteShader );
		}
	}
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

	SCR_DrawWheelDisc( midX, midY, ring + 70.0f * unit, ring - 70.0f * unit, back );

	for ( i = 0; i < count; i++ ) {
		weapon = weapons[i]->number;
		angle = i * 2.0f * M_PI / count;
		x = midX + sin( angle ) * ring;
		y = midY - cos( angle ) * ring;

		if ( shown == weapon ) {
			name = weapons[i]->name;
		}
		if ( choice == weapon ) {
			SCR_DrawWheelDisc( x, y, 54.0f * unit * fit, 0, picked );
		} else if ( held == weapon ) {
			SCR_DrawWheelDisc( x, y, 54.0f * unit * fit, 48.0f * unit * fit, inHand );
		}
		SCR_DrawWheelDisc( x, y, 48.0f * unit * fit, 0, slot );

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
		SCR_DrawWheelDisc( midX + x * ( ring - 70.0f * unit ), midY + y * ( ring - 70.0f * unit ),
			7.0f * unit, 0, white );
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

	scr_initialized = qtrue;
}


//=======================================================

// what is drawn over a player's own view
void SCR_DrawPlayerOverlays( void ) {
	SCR_DrawTurnDots();
	SCR_DrawAimAssistInfo();
	SCR_DrawMotionInfo();
	SCR_DrawWeaponWheel();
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
			VM_Call( uivm, UI_REFRESH, cls.realtime );
			VM_Call( uivm, UI_DRAW_CONNECT_SCREEN, qfalse );
			break;
		case CA_LOADING:
		case CA_PRIMED:
			// draw the game information screen and loading progress
			CL_CGameRendering(stereoFrame);

			// also draw the connection information, so it doesn't
			// flash away too briefly on local or lan games
			// refresh to update the time
			VM_Call( uivm, UI_REFRESH, cls.realtime );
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
			SCR_DrawVoipMeter();
#endif
			SCR_DrawToast();
			break;
		}
	}

	// the menu draws next
	if ( Key_GetCatcher( ) & KEYCATCH_UI && uivm ) {
		VM_Call( uivm, UI_REFRESH, cls.realtime );
	}

#ifdef __SWITCH__	// mod menus
	CL_NxMenu_Draw();
#endif
#ifdef __SWITCH__	// split screen
	CL_Split_Draw();
	CL_Cursor_Draw();
#endif

	// console draws next
	Con_DrawConsole ();

	// debug graph can be drawn on top of anything
	if ( cl_debuggraph->integer || cl_timegraph->integer || cl_debugMove->integer ) {
		SCR_DrawDebugGraph ();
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
		// if running in stereo, we need to draw the frame twice
		if ( cls.glconfig.stereoEnabled || in_anaglyphMode) {
			SCR_DrawScreenField( STEREO_LEFT );
			SCR_DrawScreenField( STEREO_RIGHT );
		} else {
			SCR_DrawScreenField( STEREO_CENTER );
		}

		if ( com_speeds->integer ) {
			re.EndFrame( &time_frontend, &time_backend );
		} else {
			re.EndFrame( NULL, NULL );
		}
	}
	
	recursive = 0;
}

