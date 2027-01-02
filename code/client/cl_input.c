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
// cl.input.c  -- builds an intended movement command to send to the server

#include "client.h"

unsigned	frame_msec;
int			old_com_frameTime;

/*
===============================================================================

KEY BUTTONS

Continuous button event tracking is complicated by the fact that two different
input sources (say, mouse button 1 and the control key) can both press the
same button, but the button should only be released when both of the
pressing key have been released.

When a key event issues a button command (+forward, +attack, etc), it appends
its key number as argv(1) so it can be matched up with the release.

argv(2) will be set to the time the event happened, which allows exact
control even at low framerates when the down and up events may both get qued
at the same time.

===============================================================================
*/


kbutton_t	in_left, in_right, in_forward, in_back;
kbutton_t	in_lookup, in_lookdown, in_moveleft, in_moveright;
kbutton_t	in_strafe, in_speed;
kbutton_t	in_up, in_down;

#ifdef USE_VOIP
kbutton_t	in_voiprecord;
#ifdef __SWITCH__	// voice chat
static kbutton_t in_voipmute;
#endif
#endif

kbutton_t	in_buttons[16];


qboolean	in_mlooking;


void IN_MLookDown( void ) {
	in_mlooking = qtrue;
}

void IN_MLookUp( void ) {
	in_mlooking = qfalse;
	if ( !cl_freelook->integer ) {
		IN_CenterView ();
	}
}

void IN_KeyDown( kbutton_t *b ) {
	int		k;
	char	*c;

	c = Cmd_Argv(1);
	if ( c[0] ) {
		k = atoi(c);
	} else {
		k = -1;		// typed manually at the console for continuous down
	}

	if ( k == b->down[0] || k == b->down[1] ) {
		return;		// repeating key
	}

	if ( !b->down[0] ) {
		b->down[0] = k;
	} else if ( !b->down[1] ) {
		b->down[1] = k;
	} else {
		Com_Printf ("Three keys down for a button!\n");
		return;
	}

	if ( b->active ) {
		return;		// still down
	}

	// save timestamp for partial frame summing
	c = Cmd_Argv(2);
	b->downtime = atoi(c);

	b->active = qtrue;
	b->wasPressed = qtrue;
}

void IN_KeyUp( kbutton_t *b ) {
	int		k;
	char	*c;
	unsigned	uptime;

	c = Cmd_Argv(1);
	if ( c[0] ) {
		k = atoi(c);
	} else {
		// typed manually at the console, assume for unsticking, so clear all
		b->down[0] = b->down[1] = 0;
		b->active = qfalse;
		return;
	}

	if ( b->down[0] == k ) {
		b->down[0] = 0;
	} else if ( b->down[1] == k ) {
		b->down[1] = 0;
	} else {
		return;		// key up without coresponding down (menu pass through)
	}
	if ( b->down[0] || b->down[1] ) {
		return;		// some other key is still holding it down
	}

	b->active = qfalse;

	// save timestamp for partial frame summing
	c = Cmd_Argv(2);
	uptime = atoi(c);
	if ( uptime ) {
		b->msec += uptime - b->downtime;
	} else {
		b->msec += frame_msec / 2;
	}

	b->active = qfalse;
}



/*
===============
CL_KeyState

Returns the fraction of the frame that the key was down
===============
*/
float CL_KeyState( kbutton_t *key ) {
	float		val;
	int			msec;

	msec = key->msec;
	key->msec = 0;

	if ( key->active ) {
		// still down
		if ( !key->downtime ) {
			msec = com_frameTime;
		} else {
			msec += com_frameTime - key->downtime;
		}
		key->downtime = com_frameTime;
	}

#if 0
	if (msec) {
		Com_Printf ("%i ", msec);
	}
#endif

	val = (float)msec / frame_msec;
	if ( val < 0 ) {
		val = 0;
	}
	if ( val > 1 ) {
		val = 1;
	}

	return val;
}



void IN_UpDown(void) {IN_KeyDown(&in_up);}
void IN_UpUp(void) {IN_KeyUp(&in_up);}
void IN_DownDown(void) {IN_KeyDown(&in_down);}
void IN_DownUp(void) {IN_KeyUp(&in_down);}
void IN_LeftDown(void) {IN_KeyDown(&in_left);}
void IN_LeftUp(void) {IN_KeyUp(&in_left);}
void IN_RightDown(void) {IN_KeyDown(&in_right);}
void IN_RightUp(void) {IN_KeyUp(&in_right);}
void IN_ForwardDown(void) {IN_KeyDown(&in_forward);}
void IN_ForwardUp(void) {IN_KeyUp(&in_forward);}
void IN_BackDown(void) {IN_KeyDown(&in_back);}
void IN_BackUp(void) {IN_KeyUp(&in_back);}
void IN_LookupDown(void) {IN_KeyDown(&in_lookup);}
void IN_LookupUp(void) {IN_KeyUp(&in_lookup);}
void IN_LookdownDown(void) {IN_KeyDown(&in_lookdown);}
void IN_LookdownUp(void) {IN_KeyUp(&in_lookdown);}
void IN_MoveleftDown(void) {IN_KeyDown(&in_moveleft);}
void IN_MoveleftUp(void) {IN_KeyUp(&in_moveleft);}
void IN_MoverightDown(void) {IN_KeyDown(&in_moveright);}
void IN_MoverightUp(void) {IN_KeyUp(&in_moveright);}

void IN_SpeedDown(void) {IN_KeyDown(&in_speed);}
void IN_SpeedUp(void) {IN_KeyUp(&in_speed);}
void IN_StrafeDown(void) {IN_KeyDown(&in_strafe);}
void IN_StrafeUp(void) {IN_KeyUp(&in_strafe);}

#ifdef __SWITCH__	// mod menus
/*
=================
CL_ReleaseStrafe

Strafe makes the left stick turn (very fast) and the right stick strafe. A
mod's menu can leave it held, with nothing on a pad to let go of it, so it is
let go when a menu closes and when input restarts
=================
*/
void CL_ReleaseStrafe( void ) {
	int		key;

	if ( !in_strafe.active ) {
		return;
	}
	key = in_strafe.down[0] ? in_strafe.down[0] : in_strafe.down[1];
	Com_Printf( "released strafe, left held by %s\n", key > 0 ? Key_KeynumToString( key ) : "a command" );
	Com_Memset( &in_strafe, 0, sizeof( in_strafe ) );
}
#endif

#ifdef USE_VOIP
#ifdef __SWITCH__	// voice chat
static void IN_VoipMuteDown( void ) {
	if ( CL_Local_Current() <= 1 ) {
		IN_KeyDown( &in_voipmute );
		CL_Voip_Mute( qtrue );
	}
}

static void IN_VoipMuteUp( void ) {
	if ( CL_Local_Current() <= 1 ) {
		IN_KeyUp( &in_voipmute );
		CL_Voip_Mute( in_voipmute.active );
	}
}
#endif

void IN_VoipRecordDown(void)
{
#ifdef __SWITCH__	// split screen
	if ( CL_Local_Current() > 1 ) {
		return;		// the microphone is player 1's
	}
#endif
#ifdef __SWITCH__	// voice chat
	// A repeated down from a held key must not rearm after device loss.
	if ( !in_voiprecord.active ) {
		CL_Voip_Talk( qtrue );
	}
	IN_KeyDown( &in_voiprecord );
#else
	IN_KeyDown(&in_voiprecord);
	Cvar_Set("cl_voipSend", "1");
#endif
}

void IN_VoipRecordUp(void)
{
#ifdef __SWITCH__	// split screen
	if ( CL_Local_Current() > 1 ) {
		return;
	}
#endif
	IN_KeyUp(&in_voiprecord);
#ifdef __SWITCH__	// voice chat
	if ( !in_voiprecord.active ) {
		CL_Voip_Talk( qfalse );
	}
#else
	Cvar_Set("cl_voipSend", "0");
#endif
}
#endif

void IN_Button0Down(void) {IN_KeyDown(&in_buttons[0]);}
void IN_Button0Up(void) {IN_KeyUp(&in_buttons[0]);}
void IN_Button1Down(void) {IN_KeyDown(&in_buttons[1]);}
void IN_Button1Up(void) {IN_KeyUp(&in_buttons[1]);}
void IN_Button2Down(void) {IN_KeyDown(&in_buttons[2]);}
void IN_Button2Up(void) {IN_KeyUp(&in_buttons[2]);}
void IN_Button3Down(void) {IN_KeyDown(&in_buttons[3]);}
void IN_Button3Up(void) {IN_KeyUp(&in_buttons[3]);}
void IN_Button4Down(void) {IN_KeyDown(&in_buttons[4]);}
void IN_Button4Up(void) {IN_KeyUp(&in_buttons[4]);}
void IN_Button5Down(void) {IN_KeyDown(&in_buttons[5]);}
void IN_Button5Up(void) {IN_KeyUp(&in_buttons[5]);}
void IN_Button6Down(void) {IN_KeyDown(&in_buttons[6]);}
void IN_Button6Up(void) {IN_KeyUp(&in_buttons[6]);}
void IN_Button7Down(void) {IN_KeyDown(&in_buttons[7]);}
void IN_Button7Up(void) {IN_KeyUp(&in_buttons[7]);}
void IN_Button8Down(void) {IN_KeyDown(&in_buttons[8]);}
void IN_Button8Up(void) {IN_KeyUp(&in_buttons[8]);}
void IN_Button9Down(void) {IN_KeyDown(&in_buttons[9]);}
void IN_Button9Up(void) {IN_KeyUp(&in_buttons[9]);}
void IN_Button10Down(void) {IN_KeyDown(&in_buttons[10]);}
void IN_Button10Up(void) {IN_KeyUp(&in_buttons[10]);}
void IN_Button11Down(void) {IN_KeyDown(&in_buttons[11]);}
void IN_Button11Up(void) {IN_KeyUp(&in_buttons[11]);}
void IN_Button12Down(void) {IN_KeyDown(&in_buttons[12]);}
void IN_Button12Up(void) {IN_KeyUp(&in_buttons[12]);}
void IN_Button13Down(void) {IN_KeyDown(&in_buttons[13]);}
void IN_Button13Up(void) {IN_KeyUp(&in_buttons[13]);}
void IN_Button14Down(void) {IN_KeyDown(&in_buttons[14]);}
void IN_Button14Up(void) {IN_KeyUp(&in_buttons[14]);}
void IN_Button15Down(void) {IN_KeyDown(&in_buttons[15]);}
void IN_Button15Up(void) {IN_KeyUp(&in_buttons[15]);}

void IN_CenterView (void) {
	cl.viewangles[PITCH] = -SHORT2ANGLE(cl.snap.ps.delta_angles[PITCH]);
}


//==========================================================================

cvar_t	*cl_yawspeed;
cvar_t	*cl_pitchspeed;

cvar_t	*cl_run;

cvar_t	*cl_anglespeedkey;


/*
================
aim tracking assist + quickturn
================
*/

#define ASSIST_RANGE	4096.0f
#define ASSIST_AIM_Z	8.0f		// aim a little above the origin (chest)
#define ASSIST_GAIN		8.0f		// strength 1.0 = 8 / second at cone centre
#define ASSIST_MAX_RATE	60.0f		// never turn faster than this (deg/sec)
#define ASSIST_STICK_CUT	0.7f		// full stick removes this much assist

// The most aim assist allowed in multiplayer when the server says nothing else.
// Players can use less, never more. These are also the server cvars' defaults
// (sv_init.c)
#define MAX_ANGLE			15.0f
#define MAX_STRENGTH		0.5f
#define MAX_RANGE			1550.0f
#define MAX_SLOWDOWN		0.5f
#define MAX_FOLLOW			0.6f
#define MAX_BUBBLE			1.0f

// On a remote server with sv_pure 1 turn180 can be no faster than this
#define LOCKED_TURN180_MS	200

static qboolean CL_AimLocked( void ) {
	return cl_connectedToPureServer && !com_sv_running->integer;
}

// A server limits aim assist with these, sent in its serverinfo, e.g.
// "set sv_aimAssistFollow 0.3" in server.cfg. They are maximums:
//   sv_aimAssist          0 = not allowed, 1 = allowed, 2 = only while zoomed
//   sv_aimAssistSlowdown  cod style: 0 to 0.9
//   sv_aimAssistFollow    cod style: 0 to 1
//   sv_aimAssistBubble    cod style: bubble size, 0.5 to 2
//   sv_aimAssistAngle     classic style: cone half-angle in degrees
//   sv_aimAssistStrength  classic style: 0 to 1
//   sv_aimAssistRange     maximum target distance
// A server that doesn't send them gets the MAX_ values above. With
//   sv_aimAssistAllowWeaker 0
// players can't go below them either: everyone gets the server's values
// It can also set sv_turn180time: 180 turn time in ms (0 = instant, -1 = off)
static qboolean CL_ServerValue( const char *key, float *out ) {
	const char *s;

	if ( clc.state != CA_ACTIVE ) {
		return qfalse;
	}
	s = Info_ValueForKey( cl.gameState.stringData + cl.gameState.stringOffsets[CS_SERVERINFO], key );
	if ( !s[0] ) {
		return qfalse;
	}
	*out = atof( s );
	return qtrue;
}

static qboolean	aimAssistCapped;	// a server maximum lowered something this frame

// Limits apply whenever someone else could be on the receiving end: on another
// player's server, or hosting with another person in the game. Alone with bots,
// the player's own settings count in full
static qboolean CL_AimAssistLimited( void ) {
	const char	*info;
	int			i;

	if ( !com_sv_running->integer ) {
		return qtrue;
	}
	for ( i = 0; i < MAX_CLIENTS; i++ ) {
		if ( i == clc.clientNum ) {
			continue;
		}
		// bots have a skill level, people don't
		info = cl.gameState.stringData + cl.gameState.stringOffsets[CS_PLAYERS + i];
		if ( info[0] && !Info_ValueForKey( info, "skill" )[0] ) {
			return qtrue;
		}
	}
	return qfalse;
}

static qboolean CL_AimAssistAllowWeaker( void ) {
	float	v = 1.0f;

	CL_ServerValue( "sv_aimAssistAllowWeaker", &v );
	return v != 0.0f;
}

// the player's setting, brought down to the server's maximum if it is over it,
// or swapped for it if the server doesn't allow weaker settings
static float CL_AimAssistCap( float mine, const char *key, float fallback, qboolean limited ) {
	float	max = fallback;

	if ( !limited ) {
		return mine;
	}
	CL_ServerValue( key, &max );
	if ( mine > max || ( mine < max && !CL_AimAssistAllowWeaker() ) ) {
		aimAssistCapped = qtrue;
		return max;
	}
	return mine;
}

static cvar_t	*cl_turn180time;
static float	turn180Remaining;
static cvar_t	*cl_aimAssist;
static cvar_t	*cl_aimAssistAngle;
static cvar_t	*cl_aimAssistStrength;
static cvar_t	*cl_aimAssistRange;
static cvar_t	*cl_aimAssistType;		// 0 = classic pull, 1 = "cod"
static cvar_t	*cl_aimAssistSlowdown;
static cvar_t	*cl_aimAssistFollow;
static cvar_t	*cl_aimAssistBubble;
static cvar_t	*cl_aimAssistDebug;

// how much of the stick's look speed is left, set by the cod style
static float	aimAssistSlow = 1.0f;
// the enemy it was on last frame and which way they were
static int		aimAssistTarget = -1;
static float	aimAssistYaw, aimAssistPitch;
static char		aimAssistInfo[80];

static int CL_Turn180Time( void ) {
	int ms = cl_turn180time->integer;
	float v;

	if ( CL_AimLocked() && ms < LOCKED_TURN180_MS ) {
		ms = LOCKED_TURN180_MS;
	}
	if ( CL_ServerValue( "sv_turn180time", &v ) ) {
		ms = (int)v;
	}
	return ms;
}

/*
===================
"+zoomhold" and "togglezoom"

Urban Terror only has a command to zoom in another step and one to zoom all the way
out, and other games only have one to hold
===================
*/
#define ZOOM_SETTLE		300		// ms until the view shows whether it worked

static struct {
	qboolean	on;
	int			time;
} zoomed[5];					// for each local player

static int IN_ZoomPlayer( void ) {
#ifdef __SWITCH__	// split screen
	return (int)Com_Clamp( 0, ARRAY_LEN( zoomed ) - 1, CL_Local_Current() );
#else
	return 0;
#endif
}

static void IN_Zoom( qboolean on ) {
	const qboolean	urt = !Q_stricmp( FS_GetCurrentGameDir(), "q3ut4" );
	const int		player = IN_ZoomPlayer();

	zoomed[player].on = on;
	zoomed[player].time = cls.realtime;
	Cmd_ExecuteString( on ? ( urt ? "ut_zoomin" : "+zoom" ) : ( urt ? "ut_zoomreset" : "-zoom" ) );
}

// what was asked for last isn't enough, as reloading or changing weapons zooms out
static qboolean IN_IsZoomed( void ) {
	const int	player = IN_ZoomPlayer();
	const int	since = cls.realtime - zoomed[player].time;

	return zoomed[player].time && since >= 0 && since < ZOOM_SETTLE ? zoomed[player].on : CL_GameZoomed();
}

static void IN_ZoomHoldDown( void ) {
	if ( !IN_IsZoomed() ) {
		IN_Zoom( qtrue );
	}
}

static void IN_ZoomHoldUp( void ) {
	IN_Zoom( qfalse );
}

static void IN_ToggleZoom_f( void ) {
	IN_Zoom( !IN_IsZoomed() );
}

static void IN_Turn180_f( void ) {
	if ( CL_Turn180Time() < 0 ) {
		Com_Printf( "turn180 is disabled by this server.\n" );
		return;
	}
	if ( turn180Remaining > 0 ) {
		return;
	}
	if ( CL_Turn180Time() <= 0 ) {
		cl.viewangles[YAW] += 180;
		return;
	}
	turn180Remaining = 180;
}

static void CL_Turn180Step( void ) {
	float step;

	if ( turn180Remaining <= 0 ) {
		return;
	}
	if ( CL_Turn180Time() <= 0 ) {
		step = turn180Remaining;
	} else {
		step = 180.0f * cls.frametime / CL_Turn180Time();
	}
	if ( step > turn180Remaining ) {
		step = turn180Remaining;
	}
	cl.viewangles[YAW] += step;
	turn180Remaining -= step;
}

static void CL_AimAssistOrigin( const entityState_t *es, vec3_t out ) {
	int dt;

	VectorCopy( es->pos.trBase, out );
	if ( es->pos.trType == TR_LINEAR || es->pos.trType == TR_LINEAR_STOP ) {
		dt = cl.serverTime - es->pos.trTime;
		if ( dt < 0 ) {
			dt = 0;
		}
		if ( dt > 250 ) {
			dt = 250;
		}
		if ( es->pos.trType == TR_LINEAR_STOP && dt > es->pos.trDuration ) {
			dt = es->pos.trDuration;
		}
		VectorMA( out, dt * 0.001f, es->pos.trDelta, out );
	}
}

/*
===============
CL_ToggleAimAssist_f

Turns the player's own aim assist on or off and says which.
===============
*/
static void CL_ToggleAimAssist_f( void ) {
	float sv;

	Cvar_Set( "cl_aimAssist", cl_aimAssist->integer ? "0" : "1" );

	if ( CL_ServerValue( "sv_aimAssist", &sv ) && sv == 0.0f && CL_AimAssistLimited() ) {
		SCR_ShowToastError( "Aim Assist disabled on this server" );
	} else {
		SCR_ShowToastState( "Aim Assist", cl_aimAssist->integer != 0 );
	}
}

static qboolean CL_IsUrT( void ) {
	return !Q_stricmp( Cvar_VariableString( "fs_game" ), "q3ut4" );
}

// whether this is someone else being watched. Urban Terror uses the flag Quake 3
// has for it for something that flips on every jump
qboolean CL_Following( const playerState_t *ps ) {
	if ( CL_IsUrT() ) {
		return ps->clientNum != clc.clientNum;
	}
	return ( ps->pm_flags & PMF_FOLLOW ) != 0;
}

extern qboolean in_kbmActive;

static qboolean CL_AimAssistEnemy( const entityState_t *es, const playerState_t *ps, qboolean teamplay ) {
	const char	*info;

	if ( es->eType != ET_PLAYER || es->number >= MAX_CLIENTS ||
		es->number == ps->clientNum || ( es->eFlags & EF_DEAD ) ) {
		return qfalse;
	}
	if ( teamplay ) {
		info = cl.gameState.stringData + cl.gameState.stringOffsets[CS_PLAYERS + es->number];
		if ( atoi( Info_ValueForKey( info, "t" ) ) == ps->persistant[PERS_TEAM] ) {
			return qfalse;
		}
	}
	return qtrue;
}

/*
================
"cod" style aim assist

Works like the console shooters: it never aims by itself. While the crosshair
is in a bubble around an enemy the look sticks slow down, and while the player
is moving either stick the view follows part of the enemy's movement across
the screen (from either of them moving).
================
*/
#define COD_RADIUS		48.0f	// half the width of the bubble, in units
#define COD_TALL		1.5f	// players are taller than wide
#define COD_MAX_RATE	150.0f	// never follow faster than this (deg/sec)
#define COD_JUMP		30.0f	// further than this in a frame is a teleport
#define COD_STICK		3000	// a stick past this is being moved

static const entityState_t *CL_AimAssistFind( const clSnapshot_t *snap, int number ) {
	const entityState_t	*es;
	int					i;

	// too old, its entities have been written over
	if ( cl.parseEntitiesNum - snap->parseEntitiesNum >= MAX_PARSE_ENTITIES ) {
		return NULL;
	}
	for ( i = 0; i < snap->numEntities; i++ ) {
		es = &cl.parseEntities[ ( snap->parseEntitiesNum + i ) & ( MAX_PARSE_ENTITIES - 1 ) ];
		if ( es->number == number ) {
			return es;
		}
	}
	return NULL;
}

// Where the game is drawing a player: between the snapshots either side of the
// current time, so the target moves every frame and not only 20 times a second
static void CL_AimAssistDrawnOrigin( const entityState_t *es, vec3_t out ) {
	const clSnapshot_t	*snap, *older = NULL, *newer = NULL;
	const entityState_t	*a, *b;
	float				f;
	int					i;

	if ( es->pos.trType != TR_INTERPOLATE ) {
		CL_AimAssistOrigin( es, out );
		return;
	}
	for ( i = 0; i < PACKET_BACKUP; i++ ) {
		snap = &cl.snapshots[ ( cl.snap.messageNum - i ) & PACKET_MASK ];
		if ( !snap->valid || snap->messageNum != cl.snap.messageNum - i ) {
			continue;
		}
		if ( snap->serverTime <= cl.serverTime ) {
			older = snap;
			break;
		}
		newer = snap;
	}
	a = older ? CL_AimAssistFind( older, es->number ) : NULL;
	b = newer ? CL_AimAssistFind( newer, es->number ) : NULL;
	if ( a && b && newer->serverTime > older->serverTime
		&& !( ( a->eFlags ^ b->eFlags ) & EF_TELEPORT_BIT ) ) {
		f = (float)( cl.serverTime - older->serverTime ) / ( newer->serverTime - older->serverTime );
		for ( i = 0; i < 3; i++ ) {
			out[i] = a->pos.trBase[i] + f * ( b->pos.trBase[i] - a->pos.trBase[i] );
		}
		return;
	}
	VectorCopy( es->pos.trBase, out );
}

static qboolean CL_AimAssistSticks( void ) {
	if ( abs( cl.joystickAxis[j_yaw_axis->integer] ) > COD_STICK
		|| abs( cl.joystickAxis[j_pitch_axis->integer] ) > COD_STICK
		|| abs( cl.joystickAxis[j_side_axis->integer] ) > COD_STICK
		|| abs( cl.joystickAxis[j_forward_axis->integer] ) > COD_STICK ) {
		return qtrue;
	}
	// sticks that are bound as keys
	return in_left.active || in_right.active || in_lookup.active || in_lookdown.active
		|| in_moveleft.active || in_moveright.active || in_forward.active || in_back.active;
}

static void CL_AimAssistCod( const playerState_t *ps, const vec3_t viewAngles, float range,
		qboolean teamplay, int prevTarget, float dt ) {
	const entityState_t	*es;
	trace_t		tr;
	vec3_t		eye, aim, dir, angles, bestAngles;
	float		slowdown, follow, bubble, t, dist, bestDist, halfW, halfH, yawErr, pitchErr;
	float		r, bestR, score, bestScore, weight, falloff, stepYaw, stepPitch, total, maxStep;
	int			i, best;
	qboolean	limited, moving;

	limited = CL_AimAssistLimited();
	slowdown = CL_AimAssistCap( cl_aimAssistSlowdown->value, "sv_aimAssistSlowdown", MAX_SLOWDOWN, limited );
	follow = CL_AimAssistCap( cl_aimAssistFollow->value, "sv_aimAssistFollow", MAX_FOLLOW, limited );
	bubble = CL_AimAssistCap( cl_aimAssistBubble->value, "sv_aimAssistBubble", MAX_BUBBLE, limited );
	slowdown = Com_Clamp( 0.0f, 0.9f, slowdown );
	follow = Com_Clamp( 0.0f, 1.0f, follow );
	bubble = Com_Clamp( 0.5f, 2.0f, bubble );

	// where the player is now, rather than in the last snapshot
	t = Com_Clamp( 0.0f, 0.25f, ( cl.serverTime - ps->commandTime ) * 0.001f );
	VectorMA( ps->origin, t, ps->velocity, eye );
	eye[2] += ps->viewheight;

	best = -1;
	bestR = bestScore = 1.0f;
	bestDist = 0.0f;
	for ( i = 0; i < cl.snap.numEntities; i++ ) {
		es = &cl.parseEntities[ ( cl.snap.parseEntitiesNum + i ) & ( MAX_PARSE_ENTITIES - 1 ) ];
		if ( !CL_AimAssistEnemy( es, ps, teamplay ) || ( es->powerups & ( 1 << PW_INVIS ) ) ) {
			continue;
		}

		CL_AimAssistDrawnOrigin( es, aim );
		aim[2] += ASSIST_AIM_Z;
		VectorSubtract( aim, eye, dir );
		dist = VectorLength( dir );
		if ( dist < 32.0f || dist > range ) {
			continue;
		}
		vectoangles( dir, angles );
		yawErr = AngleSubtract( angles[YAW], viewAngles[YAW] );
		pitchErr = AngleSubtract( angles[PITCH], viewAngles[PITCH] );

		// the bubble looks smaller the further away the enemy is
		halfW = Com_Clamp( 2.0f * bubble, 25.0f, atan( COD_RADIUS * bubble / dist ) * ( 180.0f / M_PI ) );
		halfH = Com_Clamp( 3.0f * bubble, 35.0f, atan( COD_RADIUS * COD_TALL * bubble / dist ) * ( 180.0f / M_PI ) );
		r = sqrt( Square( yawErr / halfW ) + Square( pitchErr / halfH ) );
		// stay with the same enemy when two are close together
		score = ( es->number == prevTarget ) ? r * 0.8f : r;
		if ( r >= 1.0f || score >= bestScore ) {
			continue;
		}

		CM_BoxTrace( &tr, eye, aim, vec3_origin, vec3_origin, 0, CONTENTS_SOLID, qfalse );
		if ( tr.fraction < 1.0f ) {
			continue;
		}

		best = es->number;
		bestR = r;
		bestScore = score;
		bestDist = dist;
		VectorCopy( angles, bestAngles );
	}

	if ( best < 0 ) {
		Q_strncpyz( aimAssistInfo, "assist: no target", sizeof( aimAssistInfo ) );
		return;
	}

	// full effect in the inner half of the bubble, fading to nothing at its edge,
	// and the same fade with distance as the classic style
	weight = Com_Clamp( 0.0f, 1.0f, ( 1.0f - bestR ) * 2.0f );
	falloff = Com_Clamp( 0.0f, 1.0f, 1.0f - ( bestDist - range * 0.5f ) / ( range * 0.5f ) );
	weight *= falloff;

	aimAssistSlow = 1.0f - slowdown * weight;

	moving = CL_AimAssistSticks();
	stepYaw = stepPitch = 0.0f;
	if ( moving && best == prevTarget ) {
		stepYaw = AngleSubtract( bestAngles[YAW], aimAssistYaw );
		stepPitch = AngleSubtract( bestAngles[PITCH], aimAssistPitch );
		if ( fabs( stepYaw ) > COD_JUMP || fabs( stepPitch ) > COD_JUMP ) {
			stepYaw = stepPitch = 0.0f;
		}
		stepYaw *= follow * weight;
		stepPitch *= follow * weight;

		maxStep = COD_MAX_RATE * dt;
		total = sqrt( stepYaw * stepYaw + stepPitch * stepPitch );
		if ( total > maxStep ) {
			stepYaw *= maxStep / total;
			stepPitch *= maxStep / total;
		}
		cl.viewangles[YAW] += stepYaw;
		cl.viewangles[PITCH] += stepPitch;
	}

	aimAssistTarget = best;
	aimAssistYaw = bestAngles[YAW];
	aimAssistPitch = bestAngles[PITCH];

	Com_sprintf( aimAssistInfo, sizeof( aimAssistInfo ), "assist: slowdown %d%%, %s%s",
		(int)( slowdown * weight * 100.0f + 0.5f ), moving ? "following" : "move a stick to follow",
		aimAssistCapped ? " (server max)" : "" );
}

/*
===============
CL_AimAssistInfo

The line about what aim assist is doing, or NULL when it shouldn't show
===============
*/
const char *CL_AimAssistInfo( void ) {
	if ( !cl_aimAssistDebug || !cl_aimAssistDebug->integer || !aimAssistInfo[0]
		|| clc.state != CA_ACTIVE || ( Key_GetCatcher() & ( KEYCATCH_UI | KEYCATCH_CONSOLE ) ) ) {
		return NULL;
	}
	return aimAssistInfo;
}

static void CL_AimAssistUpdate( void ) {
	const playerState_t	*ps;
	const entityState_t	*es;
	trace_t		tr;
	vec3_t		eye, aim, dir, bestDir, fwd, viewAngles, tgtAngles;
	float		cone, minDot, bestDot, dot, dist, ang, weight, dt, t;
	float		range, bestDist, falloff, sv;
	float		stick, stickY, yawErr, pitchErr, stepYaw, stepPitch, total, maxStep, strength;
	int			i, mode, prevTarget;
	qboolean	teamplay, found, limited, cod;
	const char	*info;

	// nothing carries over unless this frame gets as far as setting it again
	prevTarget = aimAssistTarget;
	aimAssistTarget = -1;
	aimAssistSlow = 1.0f;
	aimAssistCapped = qfalse;
	Q_strncpyz( aimAssistInfo, "assist: off", sizeof( aimAssistInfo ) );

	// a server can only hold players back: turn it off, or allow it just while
	// zoomed. It never turns it on or widens the player's own choice
	mode = cl_aimAssist->integer;
	if ( mode <= 0 ) {
		return;
	}
	limited = CL_AimAssistLimited();
	if ( limited && CL_ServerValue( "sv_aimAssist", &sv ) ) {
		if ( sv <= 0.0f ) {
			Q_strncpyz( aimAssistInfo, "assist: not allowed on this server", sizeof( aimAssistInfo ) );
			return;
		}
		// "only while zoomed" is a weaker setting too
		if ( sv >= 2.0f ) {
			mode = 2;
		} else if ( !CL_AimAssistAllowWeaker() ) {
			mode = 1;
		}
	}
	// no aim assist while gyro aiming is on
	if ( CL_GyroOn() ) {
		Q_strncpyz( aimAssistInfo, "assist: off while gyro aiming is on", sizeof( aimAssistInfo ) );
		return;
	}
	if ( in_kbmActive || cl.mouseDx[0] || cl.mouseDx[1] || cl.mouseDy[0] || cl.mouseDy[1] ) {
		return;
	}
	if ( clc.state != CA_ACTIVE || !cl.snap.valid || clc.demoplaying || CL_IsPaused() ) {
		return;
	}
	ps = &cl.snap.ps;
	if ( ps->pm_type != PM_NORMAL || ps->stats[STAT_HEALTH] <= 0 || CL_Following( ps ) ) {
		return;
	}
	if ( mode == 2 && cl.cgameSensitivity >= 0.999f ) {
		Q_strncpyz( aimAssistInfo, "assist: waiting for zoom", sizeof( aimAssistInfo ) );
		return;
	}
	// servers set up before the cod style turned aim assist off with a strength
	// of 0 and nothing else, so keep that meaning off
	if ( limited && CL_ServerValue( "sv_aimAssistStrength", &sv ) && sv <= 0.0f
		&& !CL_ServerValue( "sv_aimAssistSlowdown", &sv ) ) {
		return;
	}

	cod = ( cl_aimAssistType->integer != 0 );
	strength = cl_aimAssistStrength->value;
	cone = cl_aimAssistAngle->value;
	if ( !cod ) {
		strength = CL_AimAssistCap( strength, "sv_aimAssistStrength", MAX_STRENGTH, limited );
		cone = CL_AimAssistCap( cone, "sv_aimAssistAngle", MAX_ANGLE, limited );
	}
	// the classic style's own settings don't switch the cod style off
	if ( !cod && ( strength <= 0.0f || cone <= 0.0f ) ) {
		return;
	}
	if ( strength > 1.0f ) {
		strength = 1.0f;
	}
	if ( cone > 45.0f ) {
		cone = 45.0f;
	}
	minDot = cos( DEG2RAD( cone ) );

	range = CL_AimAssistCap( cl_aimAssistRange->value, "sv_aimAssistRange", MAX_RANGE, limited );
	if ( range < 128.0f ) {
		range = 128.0f;
	}
	if ( range > ASSIST_RANGE ) {
		range = ASSIST_RANGE;
	}
	bestDist = 0.0f;

	dt = cls.frametime * 0.001f;
	if ( dt <= 0.0f ) {
		return;
	}
	if ( dt > 0.05f ) {
		dt = 0.05f;
	}

	t = ( cl.serverTime - cl.snap.serverTime ) * 0.001f;
	if ( t < 0.0f ) {
		t = 0.0f;
	}
	if ( t > 0.25f ) {
		t = 0.25f;
	}
	VectorMA( ps->origin, t, ps->velocity, eye );
	eye[2] += ps->viewheight;

	for ( i = 0; i < 3; i++ ) {
		viewAngles[i] = cl.viewangles[i] + SHORT2ANGLE( ps->delta_angles[i] );
	}
	AngleVectors( viewAngles, fwd, NULL, NULL );

	info = cl.gameState.stringData + cl.gameState.stringOffsets[CS_SERVERINFO];
	// (some mods have free-for-all modes numbered after the team ones)
	teamplay = ( atoi( Info_ValueForKey( info, "g_gametype" ) ) >= GT_TEAM
		&& ps->persistant[PERS_TEAM] != TEAM_FREE );

	if ( cod ) {
		CL_AimAssistCod( ps, viewAngles, range, teamplay, prevTarget, dt );
		return;
	}

	Q_strncpyz( aimAssistInfo, "assist (classic): no target", sizeof( aimAssistInfo ) );
	found = qfalse;
	bestDot = minDot;
	for ( i = 0; i < cl.snap.numEntities; i++ ) {
		es = &cl.parseEntities[ ( cl.snap.parseEntitiesNum + i ) & ( MAX_PARSE_ENTITIES - 1 ) ];

		if ( !CL_AimAssistEnemy( es, ps, teamplay ) ) {
			continue;
		}

		CL_AimAssistOrigin( es, aim );
		aim[2] += ASSIST_AIM_Z;

		VectorSubtract( aim, eye, dir );
		dist = VectorNormalize( dir );
		if ( dist < 32.0f || dist > range ) {
			continue;
		}
		dot = DotProduct( dir, fwd );
		if ( dot < bestDot ) {
			continue;
		}

		CM_BoxTrace( &tr, eye, aim, vec3_origin, vec3_origin, 0, CONTENTS_SOLID, qfalse );
		if ( tr.fraction < 1.0f ) {
			continue;
		}

		bestDot = dot;
		bestDist = dist;
		VectorCopy( dir, bestDir );
		found = qtrue;
	}
	if ( !found ) {
		return;
	}

	if ( bestDot > 1.0f ) {
		bestDot = 1.0f;
	}
	ang = acos( bestDot ) * ( 180.0f / M_PI );
	float normalizedAng = ang / cone;
	weight = 1.0f - (normalizedAng * normalizedAng);
	if ( weight <= 0.0f ) {
		return;
	}

	stick = fabs( (float)cl.joystickAxis[j_yaw_axis->integer] );
	stickY = fabs( (float)cl.joystickAxis[j_pitch_axis->integer] );
	if ( stickY > stick ) {
		stick = stickY;
	}
	stick /= 32767.0f;
	if ( stick > 1.0f ) {
		stick = 1.0f;
	}
	weight *= 1.0f - ASSIST_STICK_CUT * stick;

	// full assist out to half of cl_aimAssistRange, fading to nothing at the range limit
	falloff = 1.0f - ( bestDist - range * 0.5f ) / ( range * 0.5f );
	if ( falloff > 1.0f ) {
		falloff = 1.0f;
	}
	if ( falloff <= 0.0f ) {
		return;
	}
	weight *= falloff;

	t = strength * ASSIST_GAIN * weight * dt;
	if ( t > 1.0f ) {
		t = 1.0f;
	}

	vectoangles( bestDir, tgtAngles );
	yawErr = AngleSubtract( tgtAngles[YAW], viewAngles[YAW] );
	pitchErr = AngleSubtract( tgtAngles[PITCH], viewAngles[PITCH] );

	stepYaw = yawErr * t;
	stepPitch = pitchErr * t;

	maxStep = ASSIST_MAX_RATE * dt;
	total = sqrt( stepYaw * stepYaw + stepPitch * stepPitch );
	if ( total > maxStep ) {
		stepYaw *= maxStep / total;
		stepPitch *= maxStep / total;
	}

	cl.viewangles[YAW] += stepYaw;
	cl.viewangles[PITCH] += stepPitch;
	Com_sprintf( aimAssistInfo, sizeof( aimAssistInfo ), "assist (classic): pulling%s",
		aimAssistCapped ? " (server max)" : "" );
}

/*
================
CL_AdjustAngles

Moves the local angle positions
================
*/
void CL_AdjustAngles( void ) {
	float	speed;

	if ( in_speed.active ) {
		speed = 0.001 * cls.frametime * cl_anglespeedkey->value;
	} else {
		speed = 0.001 * cls.frametime;
	}
	speed *= aimAssistSlow;

	if ( !in_strafe.active ) {
		cl.viewangles[YAW] -= speed*cl_yawspeed->value*CL_KeyState (&in_right);
		cl.viewangles[YAW] += speed*cl_yawspeed->value*CL_KeyState (&in_left);
	}

	cl.viewangles[PITCH] -= speed*cl_pitchspeed->value * CL_KeyState (&in_lookup);
	cl.viewangles[PITCH] += speed*cl_pitchspeed->value * CL_KeyState (&in_lookdown);
}

/*
================
CL_KeyMove

Sets the usercmd_t based on key states
================
*/
void CL_KeyMove( usercmd_t *cmd ) {
	int		movespeed;
	int		forward, side, up;

	//
	// adjust for speed key / running
	// the walking flag is to keep animations consistent
	// even during acceleration and develeration
	//
	if ( in_speed.active ^ cl_run->integer ) {
		movespeed = 127;
		cmd->buttons &= ~BUTTON_WALKING;
	} else {
		cmd->buttons |= BUTTON_WALKING;
		movespeed = 64;
	}

	forward = 0;
	side = 0;
	up = 0;
	if ( in_strafe.active ) {
		side += movespeed * CL_KeyState (&in_right);
		side -= movespeed * CL_KeyState (&in_left);
	}

	side += movespeed * CL_KeyState (&in_moveright);
	side -= movespeed * CL_KeyState (&in_moveleft);


	up += movespeed * CL_KeyState (&in_up);
	up -= movespeed * CL_KeyState (&in_down);

	forward += movespeed * CL_KeyState (&in_forward);
	forward -= movespeed * CL_KeyState (&in_back);

	cmd->forwardmove = ClampChar( forward );
	cmd->rightmove = ClampChar( side );
	cmd->upmove = ClampChar( up );
}

/*
=================
CL_MouseEvent
=================
*/
void CL_MouseEvent( int dx, int dy, int time ) {
#ifdef __SWITCH__	// mod menus
	if ( CL_Lobby_Open() || CL_NxMenu_MouseEvent( dx, dy ) ) {
		return;
	}
#endif
	if ( Key_GetCatcher( ) & KEYCATCH_UI ) {
#ifdef __SWITCH__	// split screen
		CL_Cursor_MouseEvent();
#endif
		VM_Call( uivm, UI_MOUSE_EVENT, dx, dy );
	} else if (Key_GetCatcher( ) & KEYCATCH_CGAME) {
		VM_Call (cgvm, CG_MOUSE_EVENT, dx, dy);
	} else {
		cl.mouseDx[cl.mouseIndex] += dx;
		cl.mouseDy[cl.mouseIndex] += dy;
	}
}

/*
=================
CL_JoystickEvent

Joystick values stay set until changed
=================
*/
void CL_JoystickEvent( int axis, int value, int time ) {
	if ( axis < 0 || axis >= MAX_JOYSTICK_AXIS ) {
		Com_Error( ERR_DROP, "CL_JoystickEvent: bad axis %i", axis );
	}
	cl.joystickAxis[axis] = value;
}

/*
=================
CL_JoystickMove
=================
*/
// how much the joystick look speed is multiplied by while zoomed in
static cvar_t	*j_zoomScale;

void CL_JoystickMove( usercmd_t *cmd ) {
	float	anglespeed;
	float	lookScale;

	float yaw     = j_yaw->value     * cl.joystickAxis[j_yaw_axis->integer];
	float right   = j_side->value    * cl.joystickAxis[j_side_axis->integer];
	float forward = j_forward->value * cl.joystickAxis[j_forward_axis->integer];
	float pitch   = j_pitch->value   * cl.joystickAxis[j_pitch_axis->integer];
	float up      = j_up->value      * cl.joystickAxis[j_up_axis->integer];

	if ( !(in_speed.active ^ cl_run->integer) ) {
		cmd->buttons |= BUTTON_WALKING;
	}

	if ( in_speed.active ) {
		anglespeed = 0.001 * cls.frametime * cl_anglespeedkey->value;
	} else {
		anglespeed = 0.001 * cls.frametime;
	}

	// the game lowers cgameSensitivity below 1 while zoomed in
	lookScale = ( cl.cgameSensitivity < 0.999f ) ? Com_Clamp( 0.0f, 1.0f, j_zoomScale->value ) : 1.0f;
	lookScale *= aimAssistSlow;

	if ( !in_strafe.active ) {
		cl.viewangles[YAW] += anglespeed * yaw * lookScale;
		cmd->rightmove = ClampChar( cmd->rightmove + (int)right );
	} else {
		cl.viewangles[YAW] += anglespeed * right * lookScale;
		cmd->rightmove = ClampChar( cmd->rightmove + (int)yaw );
	}

	if ( in_mlooking ) {
		cl.viewangles[PITCH] += anglespeed * forward * lookScale;
		cmd->forwardmove = ClampChar( cmd->forwardmove + (int)pitch );
	} else {
		cl.viewangles[PITCH] += anglespeed * pitch * lookScale;
		cmd->forwardmove = ClampChar( cmd->forwardmove + (int)forward );
	}

	cmd->upmove = ClampChar( cmd->upmove + (int)up );
}

/*
=================
CL_MouseMove
=================
*/

// gyro aiming, in fractional mouse counts, filled in by the input code and
// added to the next mouse move so slow movements aren't rounded away
float cl_gyroX = 0.0f, cl_gyroY = 0.0f;

// pointer-style gyro aiming turns the view by this many degrees (left and down are positive)
float cl_gyroTurnYaw = 0.0f, cl_gyroTurnPitch = 0.0f;

void CL_MouseMove(usercmd_t *cmd)
{
	float mx, my;

	// allow mouse smoothing
	if (m_filter->integer)
	{
		mx = (cl.mouseDx[0] + cl.mouseDx[1]) * 0.5f;
		my = (cl.mouseDy[0] + cl.mouseDy[1]) * 0.5f;
	}
	else
	{
		mx = cl.mouseDx[cl.mouseIndex];
		my = cl.mouseDy[cl.mouseIndex];
	}

	cl.mouseIndex ^= 1;
	cl.mouseDx[cl.mouseIndex] = 0;
	cl.mouseDy[cl.mouseIndex] = 0;

	mx += cl_gyroX;
	my += cl_gyroY;
	cl_gyroX = cl_gyroY = 0.0f;

	if (cl_gyroTurnYaw != 0.0f || cl_gyroTurnPitch != 0.0f)
	{
		cl.viewangles[YAW] += cl_gyroTurnYaw * cl.cgameSensitivity;
		if (in_mlooking || cl_freelook->integer)
			cl.viewangles[PITCH] += cl_gyroTurnPitch * cl.cgameSensitivity;
		cl_gyroTurnYaw = cl_gyroTurnPitch = 0.0f;
	}

	if (mx == 0.0f && my == 0.0f)
		return;

	if (cl_mouseAccel->value != 0.0f)
	{
		if(cl_mouseAccelStyle->integer == 0)
		{
			float accelSensitivity;
			float rate;

			rate = sqrt(mx * mx + my * my) / (float) frame_msec;

			accelSensitivity = cl_sensitivity->value + rate * cl_mouseAccel->value;
			mx *= accelSensitivity;
			my *= accelSensitivity;

			if(cl_showMouseRate->integer)
				Com_Printf("rate: %f, accelSensitivity: %f\n", rate, accelSensitivity);
		}
		else
		{
			float rate[2];
			float power[2];

			// sensitivity remains pretty much unchanged at low speeds
			// cl_mouseAccel is a power value to how the acceleration is shaped
			// cl_mouseAccelOffset is the rate for which the acceleration will have doubled the non accelerated amplification
			// NOTE: decouple the config cvars for independent acceleration setup along X and Y?

			rate[0] = fabs(mx) / (float) frame_msec;
			rate[1] = fabs(my) / (float) frame_msec;
			power[0] = powf(rate[0] / cl_mouseAccelOffset->value, cl_mouseAccel->value);
			power[1] = powf(rate[1] / cl_mouseAccelOffset->value, cl_mouseAccel->value);

			mx = cl_sensitivity->value * (mx + ((mx < 0) ? -power[0] : power[0]) * cl_mouseAccelOffset->value);
			my = cl_sensitivity->value * (my + ((my < 0) ? -power[1] : power[1]) * cl_mouseAccelOffset->value);

			if(cl_showMouseRate->integer)
				Com_Printf("ratex: %f, ratey: %f, powx: %f, powy: %f\n", rate[0], rate[1], power[0], power[1]);
		}
	}
	else
	{
		mx *= cl_sensitivity->value;
		my *= cl_sensitivity->value;
	}

	// ingame FOV
	mx *= cl.cgameSensitivity;
	my *= cl.cgameSensitivity;

	// add mouse X/Y movement to cmd
	if(in_strafe.active)
		cmd->rightmove = ClampChar(cmd->rightmove + m_side->value * mx);
	else
		cl.viewangles[YAW] -= m_yaw->value * mx;

	if ((in_mlooking || cl_freelook->integer) && !in_strafe.active)
		cl.viewangles[PITCH] += m_pitch->value * my;
	else
		cmd->forwardmove = ClampChar(cmd->forwardmove - m_forward->value * my);
}


/*
==============
CL_CmdButtons
==============
*/
void CL_CmdButtons( usercmd_t *cmd ) {
	int		i;

	//
	// figure button bits
	// send a button bit even if the key was pressed and released in
	// less than a frame
	//
	for (i = 0 ; i < 15 ; i++) {
		if ( in_buttons[i].active || in_buttons[i].wasPressed ) {
			cmd->buttons |= 1 << i;
		}
		in_buttons[i].wasPressed = qfalse;
	}

#ifdef __SWITCH__	// split screen
	// the keyboard and the menus are player 1's
	if ( CL_Local_Current() > 1 ) {
		if ( cmd->buttons ) {
			cmd->buttons |= BUTTON_ANY;
		}
		return;
	}
#endif

	if ( Key_GetCatcher( ) ) {
		cmd->buttons |= BUTTON_TALK;
	}

	// allow the game to know if any key at all is
	// currently pressed, even if it isn't bound to anything
	if ( anykeydown && Key_GetCatcher( ) == 0 ) {
		cmd->buttons |= BUTTON_ANY;
	}
}


/*
==============
CL_FinishMove
==============
*/
float cl_pointerX = 0.0f, cl_pointerY = 0.0f;
char cl_motionInfo[2][80];
float cl_pointerFovX = 90.0f, cl_pointerFovY = 60.0f;
float cl_pointerCrossX = 0.0f, cl_pointerCrossY = 0.0f;
vec3_t cl_pointerAim;
qboolean cl_pointerActive;

static cvar_t *cl_pointerFreeAim;

#define	POINTER_SCREEN	0.9f	// the crosshair stops this far out, so it stays visible
#define	POINTER_PITCH	87.0f	// as far up or down as a player can look

static qboolean CL_PointerAiming( void ) {
	const playerState_t	*ps = &cl.snap.ps;

	if ( !cl_pointerFreeAim->integer || !CL_GyroOn() ) {
		return qfalse;
	}
#ifdef __SWITCH__	// split screen
	// player 1 on the keyboard has no crosshair to point
	if ( CL_Local_Count() && CL_Split_PlayerPad( CL_Local_Current() ) < 0 ) {
		return qfalse;
	}
#endif
	if ( clc.state != CA_ACTIVE || !cl.snap.valid || clc.demoplaying
		|| Cvar_VariableIntegerValue( "cg_thirdPerson" ) ) {
		return qfalse;
	}
	// not when dead, spectating, following or at the intermission
	return ps->pm_type == PM_NORMAL && !CL_Following( ps );
}

/*
=================
CL_PointerOffset

How far the aim is turned from a view at this pitch for a shot to go through
the point x, y of the screen (-1 to 1 from the middle, right and down positive).
=================
*/
void CL_PointerOffset( float pitch, float x, float y, float fovX, float fovY, vec3_t out ) {
	vec3_t	view, aim, axis[3], dir;
	int		i;

	VectorSet( view, pitch, 0.0f, 0.0f );
	AnglesToAxis( view, axis );
	for ( i = 0; i < 3; i++ ) {	// axis[1] is left
		dir[i] = axis[0][i]
			- x * tan( DEG2RAD( fovX * 0.5f ) ) * axis[1][i]
			- y * tan( DEG2RAD( fovY * 0.5f ) ) * axis[2][i];
	}
	vectoangles( dir, aim );

	if ( dir[0] <= 0.0f ) {
		// past straight up or down
		aim[PITCH] = dir[2] > 0.0f ? -POINTER_PITCH : POINTER_PITCH;
		aim[YAW] = 0.0f;
	}

	out[PITCH] = Com_Clamp( -POINTER_PITCH, POINTER_PITCH, AngleNormalize180( aim[PITCH] ) ) - pitch;
	out[YAW] = AngleNormalize180( aim[YAW] );
	out[ROLL] = 0.0f;
}

/*
=================
CL_PointerAim

cl.viewangles is where the player is looking. With a pointer aim the command
sent to the game holds where the crosshair is instead, so shots go there on
any server. The view is turned back when it is drawn (cl_cgame.c).
=================
*/
static void CL_PointerAim( usercmd_t *cmd ) {
	float	x, y, delta, pitch, f, r, nf, nr, s, c, max;

	cl_pointerActive = CL_PointerAiming();
	if ( !cl_pointerActive ) {
		VectorClear( cl_pointerAim );
		cl_pointerCrossX = cl_pointerCrossY = 0.0f;
		return;
	}

	// a paused view isn't moving, so leave the aim where it was
	if ( !CL_IsPaused() ) {
		x = Com_Clamp( -1.0f, 1.0f, cl_pointerX ) * POINTER_SCREEN;
		y = Com_Clamp( -1.0f, 1.0f, cl_pointerY ) * POINTER_SCREEN;

		delta = SHORT2ANGLE( cl.snap.ps.delta_angles[PITCH] );
		pitch = AngleNormalize180( cl.viewangles[PITCH] + delta );
		if ( fabs( pitch ) > POINTER_PITCH ) {
			cl.viewangles[PITCH] += Com_Clamp( -POINTER_PITCH, POINTER_PITCH, pitch ) - pitch;
			pitch = Com_Clamp( -POINTER_PITCH, POINTER_PITCH, pitch );
		}

		CL_PointerOffset( pitch, x, y, cl_pointerFovX, cl_pointerFovY, cl_pointerAim );
		cl_pointerCrossX = x;
		cl_pointerCrossY = y;
	}

	cmd->angles[PITCH] = ANGLE2SHORT( cl.viewangles[PITCH] + cl_pointerAim[PITCH] );
	cmd->angles[YAW] = ANGLE2SHORT( cl.viewangles[YAW] + cl_pointerAim[YAW] );

	// walking stays relative to the view, not to the crosshair
	f = cmd->forwardmove;
	r = cmd->rightmove;
	if ( f != 0.0f || r != 0.0f ) {
		s = sin( DEG2RAD( cl_pointerAim[YAW] ) );
		c = cos( DEG2RAD( cl_pointerAim[YAW] ) );
		nf = f * c - r * s;
		nr = f * s + r * c;
		// the biggest of the two sets the speed, so keep it the same size
		max = MAX( fabs( f ), fabs( r ) ) / MAX( fabs( nf ), fabs( nr ) );
		cmd->forwardmove = ClampChar( (int)floor( nf * max + 0.5f ) );
		cmd->rightmove = ClampChar( (int)floor( nr * max + 0.5f ) );
	}
}

void CL_FinishMove( usercmd_t *cmd ) {
	int		i;

	// copy the state that the cgame is currently sending
	cmd->weapon = cl.cgameUserCmdValue;

	// send the current server time so the amount of movement
	// can be determined without allowing cheating
	cmd->serverTime = cl.serverTime;

	for (i=0 ; i<3 ; i++) {
		cmd->angles[i] = ANGLE2SHORT(cl.viewangles[i]);
	}

	CL_PointerAim( cmd );
}


/*
=================
CL_CreateCmd
=================
*/
usercmd_t CL_CreateCmd( void ) {
	usercmd_t	cmd;
	vec3_t		oldAngles;

	VectorCopy( cl.viewangles, oldAngles );

	// keyboard angle adjustment
	CL_AdjustAngles ();

	Com_Memset( &cmd, 0, sizeof( cmd ) );

	CL_CmdButtons( &cmd );

	// get basic movement from keyboard
	CL_KeyMove( &cmd );

	// get basic movement from mouse
	CL_Turn180Step();
	CL_AimAssistUpdate();

	CL_MouseMove( &cmd );

	// get basic movement from joystick
	CL_JoystickMove( &cmd );

	// check to make sure the angles haven't wrapped
	if ( cl.viewangles[PITCH] - oldAngles[PITCH] > 90 ) {
		cl.viewangles[PITCH] = oldAngles[PITCH] + 90;
	} else if ( oldAngles[PITCH] - cl.viewangles[PITCH] > 90 ) {
		cl.viewangles[PITCH] = oldAngles[PITCH] - 90;
	}

	// store out the final values
	CL_FinishMove( &cmd );

	// draw debug graphs of turning for mouse testing
	if ( cl_debugMove->integer ) {
		if ( cl_debugMove->integer == 1 ) {
			SCR_DebugGraph( fabs(cl.viewangles[YAW] - oldAngles[YAW]) );
		}
		if ( cl_debugMove->integer == 2 ) {
			SCR_DebugGraph( fabs(cl.viewangles[PITCH] - oldAngles[PITCH]) );
		}
	}

	return cmd;
}


/*
=================
CL_CreateNewCommands

Create a new usercmd_t structure for this frame
=================
*/
void CL_CreateNewCommands( void ) {
	int			cmdNum;

	// no need to create usercmds until we have a gamestate
	if ( clc.state < CA_PRIMED ) {
		return;
	}

	frame_msec = com_frameTime - old_com_frameTime;

	// if running over 1000fps, act as if each frame is 1ms
	// prevents divisions by zero
	if ( frame_msec < 1 ) {
		frame_msec = 1;
	}

	// if running less than 5fps, truncate the extra time to prevent
	// unexpected moves after a hitch
	if ( frame_msec > 200 ) {
		frame_msec = 200;
	}
	old_com_frameTime = com_frameTime;

	// generate a command for this frame
	cl.cmdNumber++;
	cmdNum = cl.cmdNumber & CMD_MASK;
	cl.cmds[cmdNum] = CL_CreateCmd ();
}

/*
=================
CL_ReadyToSendPacket

Returns qfalse if we are over the maxpackets limit
and should choke back the bandwidth a bit by not sending
a packet this frame.  All the commands will still get
delivered in the next packet, but saving a header and
getting more delta compression will reduce total bandwidth.
=================
*/
qboolean CL_ReadyToSendPacket( void ) {
	int		oldPacketNum;
	int		delta;

	// don't send anything if playing back a demo
	if ( clc.demoplaying || clc.state == CA_CINEMATIC ) {
		return qfalse;
	}

	// If we are downloading, we send no less than 50ms between packets
	if ( *clc.downloadTempName &&
		cls.realtime - clc.lastPacketSentTime < 50 ) {
		return qfalse;
	}

	// if we don't have a valid gamestate yet, only send
	// one packet a second
	if ( clc.state != CA_ACTIVE &&
		clc.state != CA_PRIMED &&
		!*clc.downloadTempName &&
		cls.realtime - clc.lastPacketSentTime < 1000 ) {
		return qfalse;
	}

	// send every frame for loopbacks
	if ( clc.netchan.remoteAddress.type == NA_LOOPBACK ) {
		return qtrue;
	}

	// send every frame for LAN
	if ( cl_lanForcePackets->integer && Sys_IsLANAddress( clc.netchan.remoteAddress ) ) {
		return qtrue;
	}

	// check for exceeding cl_maxpackets
	if ( cl_maxpackets->integer < 15 ) {
		Cvar_Set( "cl_maxpackets", "15" );
	} else if ( cl_maxpackets->integer > 125 ) {
		Cvar_Set( "cl_maxpackets", "125" );
	}
	oldPacketNum = (clc.netchan.outgoingSequence - 1) & PACKET_MASK;
	delta = cls.realtime -  cl.outPackets[ oldPacketNum ].p_realtime;
	if ( delta < 1000 / cl_maxpackets->integer ) {
		// the accumulated commands will go out in the next packet
		return qfalse;
	}

	return qtrue;
}

/*
===================
CL_WritePacket

Create and send the command packet to the server
Including both the reliable commands and the usercmds

During normal gameplay, a client packet will contain something like:

4	sequence number
2	qport
4	serverid
4	acknowledged sequence number
4	clc.serverCommandSequence
<optional reliable commands>
1	clc_move or clc_moveNoDelta
1	command count
<count * usercmds>

===================
*/
void CL_WritePacket( void ) {
	msg_t		buf;
	byte		data[MAX_MSGLEN];
	int			i, j;
	usercmd_t	*cmd, *oldcmd;
	usercmd_t	nullcmd;
	int			packetNum;
	int			oldPacketNum;
	int			count, key;

	// don't send anything if playing back a demo
	if ( clc.demoplaying || clc.state == CA_CINEMATIC ) {
		return;
	}

	Com_Memset( &nullcmd, 0, sizeof(nullcmd) );
	oldcmd = &nullcmd;

	MSG_Init( &buf, data, sizeof(data) );

	MSG_Bitstream( &buf );
	// write the current serverId so the server
	// can tell if this is from the current gameState
	MSG_WriteLong( &buf, cl.serverId );

	// write the last message we received, which can
	// be used for delta compression, and is also used
	// to tell if we dropped a gamestate
	MSG_WriteLong( &buf, clc.serverMessageSequence );

	// write the last reliable message we received
	MSG_WriteLong( &buf, clc.serverCommandSequence );

	// write any unacknowledged clientCommands
	for ( i = clc.reliableAcknowledge + 1 ; i <= clc.reliableSequence ; i++ ) {
		MSG_WriteByte( &buf, clc_clientCommand );
		MSG_WriteLong( &buf, i );
		MSG_WriteString( &buf, clc.reliableCommands[ i & (MAX_RELIABLE_COMMANDS-1) ] );
	}

	// we want to send all the usercmds that were generated in the last
	// few packet, so even if a couple packets are dropped in a row,
	// all the cmds will make it to the server
	if ( cl_packetdup->integer < 0 ) {
		Cvar_Set( "cl_packetdup", "0" );
	} else if ( cl_packetdup->integer > 5 ) {
		Cvar_Set( "cl_packetdup", "5" );
	}
	oldPacketNum = (clc.netchan.outgoingSequence - 1 - cl_packetdup->integer) & PACKET_MASK;
	count = cl.cmdNumber - cl.outPackets[ oldPacketNum ].p_cmdNumber;
	if ( count > MAX_PACKET_USERCMDS ) {
		count = MAX_PACKET_USERCMDS;
		Com_Printf("MAX_PACKET_USERCMDS\n");
	}

#ifdef USE_VOIP
#ifdef __SWITCH__	// voice chat
	// The packet can predate mute, a focus change or loss of the jack.
	if ( clc.voipOutgoingDataSize && ( CL_Local_Current() > 1 || !CL_Voip_Ready() ) ) {
		clc.voipOutgoingDataSize = clc.voipOutgoingDataFrames = 0;
	}
#endif
	if (clc.voipOutgoingDataSize > 0)
	{
		if((clc.voipFlags & VOIP_SPATIAL) || Com_IsVoipTarget(clc.voipTargets, sizeof(clc.voipTargets), -1))
		{
			MSG_WriteByte (&buf, clc_voipOpus);
			MSG_WriteByte (&buf, clc.voipOutgoingGeneration);
			MSG_WriteLong (&buf, clc.voipOutgoingSequence);
			MSG_WriteByte (&buf, clc.voipOutgoingDataFrames);
			MSG_WriteData (&buf, clc.voipTargets, sizeof(clc.voipTargets));
			MSG_WriteByte(&buf, clc.voipFlags);
			MSG_WriteShort (&buf, clc.voipOutgoingDataSize);
			MSG_WriteData (&buf, clc.voipOutgoingData, clc.voipOutgoingDataSize);

			// If we're recording a demo, we have to fake a server packet with
			//  this VoIP data so it gets to disk; the server doesn't send it
			//  back to us, and we might as well eliminate concerns about dropped
			//  and misordered packets here.
			if(clc.demorecording && !clc.demowaiting)
			{
				const int voipSize = clc.voipOutgoingDataSize;
				msg_t fakemsg;
				byte fakedata[MAX_MSGLEN];
				MSG_Init (&fakemsg, fakedata, sizeof (fakedata));
				MSG_Bitstream (&fakemsg);
				MSG_WriteLong (&fakemsg, clc.reliableAcknowledge);
				MSG_WriteByte (&fakemsg, svc_voipOpus);
				MSG_WriteShort (&fakemsg, clc.clientNum);
				MSG_WriteByte (&fakemsg, clc.voipOutgoingGeneration);
				MSG_WriteLong (&fakemsg, clc.voipOutgoingSequence);
				MSG_WriteByte (&fakemsg, clc.voipOutgoingDataFrames);
				MSG_WriteShort (&fakemsg, clc.voipOutgoingDataSize );
				MSG_WriteBits (&fakemsg, clc.voipFlags, VOIP_FLAGCNT);
				MSG_WriteData (&fakemsg, clc.voipOutgoingData, voipSize);
				MSG_WriteByte (&fakemsg, svc_EOF);
				CL_WriteDemoMessage (&fakemsg, 0);
			}

			clc.voipOutgoingSequence += clc.voipOutgoingDataFrames;
			clc.voipOutgoingDataSize = 0;
			clc.voipOutgoingDataFrames = 0;
		}
		else
		{
			// We have data, but no targets. Silently discard all data
			clc.voipOutgoingDataSize = 0;
			clc.voipOutgoingDataFrames = 0;
		}
	}
#endif

	if ( count >= 1 ) {
		if ( cl_showSend->integer ) {
			Com_Printf( "(%i)", count );
		}

		// begin a client move command
		if ( cl_nodelta->integer || !cl.snap.valid || clc.demowaiting
			|| clc.serverMessageSequence != cl.snap.messageNum ) {
			MSG_WriteByte (&buf, clc_moveNoDelta);
		} else {
			MSG_WriteByte (&buf, clc_move);
		}

		// write the command count
		MSG_WriteByte( &buf, count );

		// use the checksum feed in the key
		key = clc.checksumFeed;
		// also use the message acknowledge
		key ^= clc.serverMessageSequence;
		// also use the last acknowledged server command in the key
		key ^= MSG_HashKey(clc.serverCommands[ clc.serverCommandSequence & (MAX_RELIABLE_COMMANDS-1) ], 32);

		// write all the commands, including the predicted command
		for ( i = 0 ; i < count ; i++ ) {
			j = (cl.cmdNumber - count + i + 1) & CMD_MASK;
			cmd = &cl.cmds[j];
			MSG_WriteDeltaUsercmdKey (&buf, key, oldcmd, cmd);
			oldcmd = cmd;
		}
	}

	//
	// deliver the message
	//
	packetNum = clc.netchan.outgoingSequence & PACKET_MASK;
	cl.outPackets[ packetNum ].p_realtime = cls.realtime;
	cl.outPackets[ packetNum ].p_serverTime = oldcmd->serverTime;
	cl.outPackets[ packetNum ].p_cmdNumber = cl.cmdNumber;
	clc.lastPacketSentTime = cls.realtime;

	if ( cl_showSend->integer ) {
		Com_Printf( "%i ", buf.cursize );
	}

	CL_Netchan_Transmit (&clc.netchan, &buf);
}

/*
=================
CL_SendCmd

Called every frame to builds and sends a command packet to the server.
=================
*/
void CL_SendCmd( void ) {
	// don't send any message if not connected
	if ( clc.state < CA_CONNECTED ) {
		return;
	}

#ifdef __SWITCH__	// mod menus
	{
		// a solo game is paused while its menu is up: watch for it before that
		static qboolean	wasInMenu;
		const qboolean	inMenu = ( Key_GetCatcher( ) & KEYCATCH_UI ) != 0;

		if ( wasInMenu && !inMenu ) {
			CL_ReleaseStrafe( );
		}
		wasInMenu = inMenu;
	}
#endif

	// don't send commands if paused
	if ( com_sv_running->integer && sv_paused->integer && cl_paused->integer ) {
		return;
	}

	// we create commands even if a demo is playing,
	CL_CreateNewCommands();

	// don't send a packet if the last packet was sent too recently
	if ( !CL_ReadyToSendPacket() ) {
		if ( cl_showSend->integer ) {
			Com_Printf( ". " );
		}
		return;
	}

	CL_WritePacket();
}

/*
===============================================================================

WEAPON WHEEL, COMMAND WHEEL, LAST WEAPON AND HELD GYRO AIM

These only send the game's own commands, like "weapon N", so they work with any
game module, including the ones on pure servers. The wheels are drawn by
cl_scrn.c, and cl_commandwheel.c has what is on the command wheel.

===============================================================================
*/

#define WHEEL_PUSH		0.5f	// how far the stick has to go to pick
#define WHEEL_GYRO_PICK		4.0f	// degrees of wrist movement to pick with the gyro
#define WHEEL_GYRO_REACH	10.0f	// and the furthest the gyro cursor goes
#define WHEEL_STICK_PAUSE_MS	200	// a stick still pushed when it closes doesn't look for this long
#define WHEEL_STICK_RAMP_MS		200	// then this long to get back up to speed

typedef enum {
	WHEEL_NONE,
	WHEEL_WEAPONS,
	WHEEL_COMMANDS
} wheel_t;

static wheel_t	wheelOpen;
static int		wheelChoice;	// the weapon, or the command's slot + 1. 0 while nothing has been picked
static int		wheelPage;		// of the command wheel
static int		wheelTrigger;	// the key that picked, until it is let go
static int		wheelStickTime;	// when a wheel last had the stick, 0 once it doesn't matter
static float	wheelGyroX, wheelGyroY;	// degrees moved since the wheel opened
static int		lastWeapon, heldWeapon;
static int		weaponStat = STAT_WEAPONS;	// which stat has the owned weapons
static int		weaponsSeen;				// every one held on this map

/*
=================
CL_GyroOn
=================
*/
qboolean CL_GyroOn( void ) {
	return Cvar_VariableIntegerValue( "in_gyromouse" ) || Cvar_VariableIntegerValue( "in_gyromouse_held" );
}

// alive and playing, not watching someone else
static qboolean CL_CanUseWeapons( void ) {
	return clc.state == CA_ACTIVE && cl.snap.valid && !clc.demoplaying
		&& cl.snap.ps.pm_type == PM_NORMAL && !CL_Following( &cl.snap.ps )
		// (that stat is stamina in Urban Terror)
		&& ( CL_IsUrT() || cl.snap.ps.stats[STAT_HEALTH] > 0 );
}

/*
=================
CL_UrTWeapons

Urban Terror keeps what the player carries in ps.powerups, a weapon to a slot
with its number in the low byte. "weapon N" takes that number, ps.weapon is the
slot in hand, and its weapon bar shows the filled slots in order
=================
*/
static int CL_UrTWeapons( const playerState_t *ps, int numbers[MAX_POWERUPS] ) {
	int		i, count = 0;

	for ( i = 0; i < MAX_POWERUPS; i++ ) {
		if ( ps->powerups[i] & 0xff ) {
			numbers[count++] = ps->powerups[i] & 0xff;
		}
	}
	return count;
}

/*
=================
CL_OwnedWeapons

One bit for each weapon the player has. Team Arena, and mods built on it, keep
it one stat later than Quake 3, so CL_TrackWeapon watches for which it is
=================
*/
int CL_OwnedWeapons( void ) {
	return cl.snap.ps.stats[weaponStat];
}

// for a new game module
void CL_ResetWeapons( void ) {
	weaponStat = STAT_WEAPONS;
	if ( !Q_stricmp( Cvar_VariableString( "fs_game" ), "missionpack" ) ) {
		weaponStat++;
	}
	weaponsSeen = 0;
	lastWeapon = heldWeapon = WP_NONE;
}

/*
=================
CL_WheelWeapons

The weapons the wheel has slots for: the usual nine, and any others that are on
this map or have been held on it, so slots stay where they are. Urban Terror has
far too many for that, so its wheel is what you are carrying
=================
*/
int CL_WheelWeapons( const clWeapon_t *list[MAX_WEAPONS] ) {
	const clWeapon_t	*all;
	const int			num = CL_GameWeapons( &all );
	int					i, count = 0;

	if ( CL_IsUrT() ) {
		int			numbers[MAX_POWERUPS];
		const int	held = CL_UrTWeapons( &cl.snap.ps, numbers );
		int			slot;

		for ( slot = 0; slot < held && count < MAX_WEAPONS; slot++ ) {
			for ( i = 0; i < num; i++ ) {
				if ( all[i].number == numbers[slot] ) {
					list[count++] = &all[i];
					break;
				}
			}
		}
		return count;
	}

	for ( i = 0; i < num && count < MAX_WEAPONS; i++ ) {
		if ( all[i].number <= WP_BFG || all[i].onMap || ( weaponsSeen & ( 1 << all[i].number ) ) ) {
			list[count++] = &all[i];
		}
	}
	return count;
}

// runs a command for whoever's turn it is
void CL_PlayerCommand( const char *command ) {
#ifdef __SWITCH__	// split screen
	if ( CL_Local_Current() > 1 ) {
		CL_Local_ConsoleCommand( command );
		return;
	}
#endif
	Cbuf_AddText( va( "%s\n", command ) );
}

static void CL_SelectWeapon( int weapon ) {
	int			numbers[MAX_POWERUPS];
	int			i;
	qboolean	owned = qfalse;

	if ( weapon <= WP_NONE ) {
		return;
	}
	if ( CL_IsUrT() ) {
		for ( i = CL_UrTWeapons( &cl.snap.ps, numbers ) - 1; i >= 0; i-- ) {
			owned |= ( numbers[i] == weapon );
		}
	} else {
		owned = ( CL_OwnedWeapons() & ( 1 << weapon ) ) != 0;
	}
	if ( owned ) {
		CL_PlayerCommand( va( "weapon %i", weapon ) );
	}
}

/*
=================
CL_TrackWeapon

Remembers the weapon held before this one. It goes by the weapon in hand, so
ones only scrolled past don't count
=================
*/
void CL_TrackWeapon( const playerState_t *ps ) {
	if ( CL_IsUrT() ) {
		int		held = WP_NONE;

		if ( ps->clientNum != clc.clientNum ) {
			return;
		}
		if ( ps->pm_type != PM_NORMAL ) {
			lastWeapon = heldWeapon = WP_NONE;
			return;
		}
		if ( ps->weapon >= 0 && ps->weapon < MAX_POWERUPS ) {
			held = ps->powerups[ps->weapon] & 0xff;
		}
		if ( held != WP_NONE && held != heldWeapon ) {
			lastWeapon = heldWeapon;
			heldWeapon = held;
		}
		return;
	}

	// the stat with the weapons in it always has the one in hand
	if ( ps->weapon > WP_NONE && ps->weapon < MAX_WEAPONS && ps->stats[STAT_HEALTH] > 0 ) {
		const qboolean	here = ( ps->stats[STAT_WEAPONS] & ( 1 << ps->weapon ) ) != 0;
		const qboolean	later = ( ps->stats[STAT_WEAPONS + 1] & ( 1 << ps->weapon ) ) != 0;

		if ( here != later ) {
			weaponStat = STAT_WEAPONS + ( later ? 1 : 0 );
		}
		weaponsSeen |= ps->stats[weaponStat];
	}

	if ( ps->clientNum != clc.clientNum ) {
		return;
	}
	if ( ps->stats[STAT_HEALTH] <= 0 ) {
		lastWeapon = heldWeapon = WP_NONE;
		return;
	}
	if ( ps->weapon != WP_NONE && ps->weapon != heldWeapon ) {
		lastWeapon = heldWeapon;
		heldWeapon = ps->weapon;
	}
}

static void IN_LastWeapon_f( void ) {
	if ( !CL_CanUseWeapons() ) {
		return;
	}
	// pressed again before the last change finished: go back to what is in hand
	if ( heldWeapon != WP_NONE && cl.cgameUserCmdValue != heldWeapon ) {
		CL_SelectWeapon( heldWeapon );
	} else {
		CL_SelectWeapon( lastWeapon );
	}
}

/*
=================
CL_WheelOpen

Whether either wheel is up. They share the stick and gyro, so only one can be
=================
*/
qboolean CL_WheelOpen( void ) {
	// a menu or the console closes it without doing anything, and so does dying
	// with the weapon wheel
	if ( wheelOpen && ( !( wheelOpen == WHEEL_WEAPONS ? CL_CanUseWeapons() : CL_CommandWheelReady() )
		|| Key_GetCatcher() & ( KEYCATCH_UI | KEYCATCH_CONSOLE | KEYCATCH_MESSAGE ) ) ) {
		wheelOpen = WHEEL_NONE;
	}
	return wheelOpen != WHEEL_NONE;
}

qboolean CL_WeaponWheelOpen( void ) {
	return CL_WheelOpen() && wheelOpen == WHEEL_WEAPONS;
}

// choice is the slot picked, or -1
qboolean CL_CommandWheelOpen( int *page, int *choice ) {
	*page = wheelPage;
	*choice = wheelChoice - 1;
	return CL_WheelOpen() && wheelOpen == WHEEL_COMMANDS;
}

int CL_WeaponWheelChoice( void ) {
	return wheelChoice;
}

// what is in a direction, y down. The first slot is at the top and they run clockwise
static int CL_WheelSlot( float x, float y ) {
	const float			turns = atan2( x, -y ) / ( 2.0f * M_PI );
	const clWeapon_t	*list[MAX_WEAPONS];
	const char			*labels[WHEEL_SLOTS], *title;
	const int			count = wheelOpen == WHEEL_COMMANDS
		? CL_CommandWheelSlots( wheelPage, labels, &title ) : CL_WheelWeapons( list );
	int					slot;

	if ( !count ) {
		return 0;
	}
	slot = ( (int)floor( turns * count + 0.5f ) + count ) % count;
	return wheelOpen == WHEEL_COMMANDS ? slot + 1 : list[slot]->number;
}

// with gyro aiming on, the gyro picks on the wheels, and doesn't turn you while one is up
qboolean CL_WheelUsesGyro( void ) {
	return CL_WheelOpen() && CL_GyroOn() && Cvar_VariableIntegerValue( "in_gyromouse_wheel" );
}

/*
=================
CL_WeaponWheelGyro

For either wheel, like the two after it. How far the controller has turned since
the last call, in degrees, right and down being positive
=================
*/
void CL_WeaponWheelGyro( float x, float y ) {
	float	length;

	wheelGyroX += x;
	wheelGyroY += y;

	// held at the rim, so turning back the other way picks again straight away
	length = sqrt( wheelGyroX * wheelGyroX + wheelGyroY * wheelGyroY );
	if ( length > WHEEL_GYRO_REACH ) {
		wheelGyroX *= WHEEL_GYRO_REACH / length;
		wheelGyroY *= WHEEL_GYRO_REACH / length;
		length = WHEEL_GYRO_REACH;
	}
	// only movement picks, so holding still leaves a stick pick alone
	if ( length >= WHEEL_GYRO_PICK && ( x != 0.0f || y != 0.0f ) ) {
		wheelChoice = CL_WheelSlot( wheelGyroX, wheelGyroY );
	}
}

// where the gyro cursor is, -1 to 1 each way. qfalse if it isn't in use
qboolean CL_WeaponWheelCursor( float *x, float *y ) {
	*x = wheelGyroX / WHEEL_GYRO_REACH;
	*y = wheelGyroY / WHEEL_GYRO_REACH;
	return CL_WheelUsesGyro();
}

/*
=================
CL_WeaponWheelStick

The stick, -1 to 1 each way, y down. The pick stays when the stick is let go
=================
*/
void CL_WeaponWheelStick( float x, float y ) {
	if ( x * x + y * y < WHEEL_PUSH * WHEEL_PUSH ) {
		return;
	}
	wheelChoice = CL_WheelSlot( x, y );
	wheelGyroX = wheelGyroY = 0.0f;
}

/*
=================
CL_WheelStickLook

How much of the stick is for looking around, 0 to 1. None while a wheel is up. If
it is still pushed when the wheel closes, it waits a moment and then speeds up,
which leaves time to let go
=================
*/
float CL_WheelStickLook( float x, float y ) {
	int		since;

	if ( CL_WheelOpen() ) {
		wheelStickTime = cls.realtime ? cls.realtime : 1;
		return 0.0f;
	}
	if ( !wheelStickTime ) {
		return 1.0f;
	}
	since = cls.realtime - wheelStickTime;
	if ( x * x + y * y < 0.09f || since < 0 || since >= WHEEL_STICK_PAUSE_MS + WHEEL_STICK_RAMP_MS ) {
		wheelStickTime = 0;
		return 1.0f;
	}
	return MAX( 0.0f, (float)( since - WHEEL_STICK_PAUSE_MS ) / WHEEL_STICK_RAMP_MS );
}

/*
=================
CL_WeaponBarTap, CL_WeaponBarFrame

A tap on the screen brings up the game's own weapon bar, and a tap on one of
its icons changes to that weapon. The game module draws the bar for a moment
after any "weapon N" command, so this works with pure servers too
=================
*/
#define BAR_FADE_MS		1400	// how long the game leaves the bar up
#define BAR_REFRESH_MS	800		// after a tap it is asked for again this often
#define BAR_REFRESH_FOR	2000	// for this long, about 3 seconds in all

static int	barTapTime;		// when the last tap was, 0 once it stops mattering
static int	barShownTime;	// when the game last started showing the bar
static int	barWeapon;		// and the weapon selected then

// Urban Terror only shows its bar when the weapon changes, so change and change
// straight back: both happen before anything is sent to the server
static void CL_UrTShowBar( void ) {
	Cbuf_AddText( va( "weapnext\nweapprev\nweapon %i\n", cl.cgameUserCmdValue ) );
}

static void CL_UrTBarTap( float x, float y ) {
	int		numbers[MAX_POWERUPS];
	int		count, weapon;

	weapon = cl.cgameUserCmdValue;
	if ( barShownTime && cls.realtime - barShownTime < BAR_FADE_MS ) {
		// its boxes are 80 wide across the middle of its 640x480, with
		// the weapon's name above them
		count = CL_UrTWeapons( &cl.snap.ps, numbers );
		x = CL_HudX( x ) - ( 320 - count * 40 );
		y *= 480.0f / cls.glconfig.vidHeight;
		if ( y >= 385 && y <= 440 && x >= 0 && x < count * 80 ) {
			weapon = numbers[(int)x / 80];
		}
	}

	if ( weapon != cl.cgameUserCmdValue ) {
		CL_SelectWeapon( weapon );
	} else {
		CL_UrTShowBar();
	}
	barWeapon = weapon;
	barShownTime = barTapTime = cls.realtime;
}

// x and y are in screen pixels
void CL_WeaponBarTap( float x, float y ) {
	int		i, weapon, icon, owned, count, left;

	if ( !CL_CanUseWeapons() || CL_WheelOpen() ) {
		return;
	}
	CL_WeaponBarFrame();
	if ( CL_IsUrT() ) {
		CL_UrTBarTap( x, y );
		return;
	}
	weapon = cl.cgameUserCmdValue;

	// the icon under the finger, wherever the game has drawn it
	if ( CL_WeaponIconAt( x, y, &icon ) ) {
		if ( icon != WP_NONE ) {
			weapon = icon;
		}
	} else if ( barShownTime && cls.realtime - barShownTime < BAR_FADE_MS ) {
		// no icons it knows are on screen: go by where Quake 3 lays them out
		x = CL_HudX( x );
		y *= 480.0f / cls.glconfig.vidHeight;
		if ( y >= 366 && y <= 428 ) {
			owned = CL_OwnedWeapons();
			count = 0;
			for ( i = 1; i < MAX_WEAPONS; i++ ) {
				if ( owned & ( 1 << i ) ) {
					count++;
				}
			}
			left = 320 - count * 20 - 4;
			for ( i = 1; i < MAX_WEAPONS; i++ ) {
				if ( !( owned & ( 1 << i ) ) ) {
					continue;
				}
				if ( x >= left && x < left + 40 ) {
					weapon = i;
					break;
				}
				left += 40;
			}
		}
	}

	CL_SelectWeapon( weapon );
	barWeapon = weapon;
	barShownTime = barTapTime = cls.realtime;
}

void CL_WeaponBarFrame( void ) {
	if ( !CL_CanUseWeapons() ) {
		barTapTime = barShownTime = 0;
		return;
	}
	// the wheel makes its own choice, which mustn't be undone
	if ( CL_WeaponWheelOpen() ) {
		barTapTime = 0;
	}
	if ( cl.cgameUserCmdValue != barWeapon ) {
		// the game shows the bar by itself when the weapon is changed
		barWeapon = cl.cgameUserCmdValue;
		barShownTime = cls.realtime;
	} else if ( barTapTime && cls.realtime - barShownTime >= BAR_REFRESH_MS ) {
		if ( cls.realtime - barTapTime < BAR_REFRESH_FOR ) {
			if ( CL_IsUrT() ) {
				CL_UrTShowBar();
			} else {
				CL_SelectWeapon( barWeapon );
			}
			barShownTime = cls.realtime;
		} else {
			barTapTime = 0;
		}
	}
}

static void CL_OpenWheel( wheel_t wheel ) {
	// the one that is up already keeps the stick
	if ( CL_WheelOpen() ) {
		return;
	}
	wheelOpen = wheel;
	wheelChoice = wheelPage = 0;
	wheelGyroX = wheelGyroY = 0.0f;
}

static void IN_WheelDown( void ) {
	if ( CL_CanUseWeapons() ) {
		CL_OpenWheel( WHEEL_WEAPONS );
	}
}

// closes the weapon wheel and changes to what was picked
static void CL_PickWeapon( void ) {
	wheelOpen = WHEEL_NONE;
	// asking Urban Terror for the weapon already chosen does more than nothing
	if ( !CL_IsUrT() || wheelChoice != cl.cgameUserCmdValue ) {
		CL_SelectWeapon( wheelChoice );
	}
}

static void IN_WheelUp( void ) {
	if ( CL_WeaponWheelOpen() ) {
		CL_PickWeapon();
	}
}

static void IN_CommandWheelDown( void ) {
	if ( CL_CommandWheelReady() ) {
		CL_OpenWheel( WHEEL_COMMANDS );
	}
}

// closes the command wheel and sends what was picked, if it is something to send
static void CL_PickCommand( void ) {
	const char	*command = CL_CommandWheelCommand( wheelPage, wheelChoice - 1 );

	wheelOpen = WHEEL_NONE;
	if ( command ) {
		CL_PlayerCommand( command );
	}
}

static void IN_CommandWheelUp( void ) {
	int		page, choice;

	if ( CL_CommandWheelOpen( &page, &choice ) ) {
		CL_PickCommand();
	}
}

/*
=================
CL_WheelTrigger

While a wheel is up the trigger (ZR, or whatever fires) picks what is pointed at
instead of firing. qtrue if the key was for that, and it stays so until it is let
go, as the wheel may close on it
=================
*/
qboolean CL_WheelTrigger( int key, const char *binding, qboolean down ) {
	int		page;

	if ( !down ) {
		if ( !wheelTrigger || key != wheelTrigger ) {
			return qfalse;
		}
		wheelTrigger = 0;
		return qtrue;
	}
	if ( !CL_WheelOpen() || ( key != K_PAD0_RIGHTTRIGGER && key != K_PAD0_SHIFT_RIGHTTRIGGER && ( !binding || !strstr( binding, "+attack" ) ) ) ) {
		if ( key == wheelTrigger ) {
			wheelTrigger = 0;
		}
		return qfalse;
	}
	wheelTrigger = key;

	if ( !wheelChoice ) {
		return qtrue;
	}
	if ( wheelOpen == WHEEL_WEAPONS ) {
		CL_PickWeapon();
		return qtrue;
	}
	page = CL_CommandWheelOpens( wheelPage, wheelChoice - 1 );
	if ( page >= 0 ) {
		wheelPage = page;
		wheelChoice = 0;
	} else {
		CL_PickCommand();
	}
	return qtrue;
}

// gyro aiming for as long as the button is held, without touching the setting
static void IN_GyroAimDown( void ) {
	Cvar_Set( "in_gyromouse_held", "1" );
}

static void IN_GyroAimUp( void ) {
	Cvar_Set( "in_gyromouse_held", "0" );
}

/*
============
CL_InitInput
============
*/
void CL_InitInput( void ) {
	Cmd_AddCommand ("centerview",IN_CenterView);
	Cmd_AddCommand ("+weaponwheel", IN_WheelDown);
	Cmd_AddCommand ("-weaponwheel", IN_WheelUp);
	Cmd_AddCommand ("+commandwheel", IN_CommandWheelDown);
	Cmd_AddCommand ("-commandwheel", IN_CommandWheelUp);
	CL_CommandWheelInit();
	Cmd_AddCommand ("weaplast", IN_LastWeapon_f);
	Cmd_AddCommand ("+gyroaim", IN_GyroAimDown);
	Cmd_AddCommand ("-gyroaim", IN_GyroAimUp);
	Cvar_Get( "in_gyromouse_held", "0", CVAR_TEMP );
	Cvar_Set( "in_gyromouse_held", "0" );

	Cmd_AddCommand ("+moveup",IN_UpDown);
	Cmd_AddCommand ("-moveup",IN_UpUp);
	Cmd_AddCommand ("+movedown",IN_DownDown);
	Cmd_AddCommand ("-movedown",IN_DownUp);
	Cmd_AddCommand ("+left",IN_LeftDown);
	Cmd_AddCommand ("-left",IN_LeftUp);
	Cmd_AddCommand ("+right",IN_RightDown);
	Cmd_AddCommand ("-right",IN_RightUp);
	Cmd_AddCommand ("+forward",IN_ForwardDown);
	Cmd_AddCommand ("-forward",IN_ForwardUp);
	Cmd_AddCommand ("+back",IN_BackDown);
	Cmd_AddCommand ("-back",IN_BackUp);
	Cmd_AddCommand ("+lookup", IN_LookupDown);
	Cmd_AddCommand ("-lookup", IN_LookupUp);
	Cmd_AddCommand ("+lookdown", IN_LookdownDown);
	Cmd_AddCommand ("-lookdown", IN_LookdownUp);
	Cmd_AddCommand ("+strafe", IN_StrafeDown);
	Cmd_AddCommand ("-strafe", IN_StrafeUp);
	Cmd_AddCommand ("+moveleft", IN_MoveleftDown);
	Cmd_AddCommand ("-moveleft", IN_MoveleftUp);
	Cmd_AddCommand ("+moveright", IN_MoverightDown);
	Cmd_AddCommand ("-moveright", IN_MoverightUp);
	Cmd_AddCommand ("+speed", IN_SpeedDown);
	Cmd_AddCommand ("-speed", IN_SpeedUp);
	Cmd_AddCommand ("+attack", IN_Button0Down);
	Cmd_AddCommand ("-attack", IN_Button0Up);
	Cmd_AddCommand ("+button0", IN_Button0Down);
	Cmd_AddCommand ("-button0", IN_Button0Up);
	Cmd_AddCommand ("+button1", IN_Button1Down);
	Cmd_AddCommand ("-button1", IN_Button1Up);
	Cmd_AddCommand ("+button2", IN_Button2Down);
	Cmd_AddCommand ("-button2", IN_Button2Up);
	Cmd_AddCommand ("+button3", IN_Button3Down);
	Cmd_AddCommand ("-button3", IN_Button3Up);
	Cmd_AddCommand ("+button4", IN_Button4Down);
	Cmd_AddCommand ("-button4", IN_Button4Up);
	Cmd_AddCommand ("+button5", IN_Button5Down);
	Cmd_AddCommand ("-button5", IN_Button5Up);
	Cmd_AddCommand ("+button6", IN_Button6Down);
	Cmd_AddCommand ("-button6", IN_Button6Up);
	Cmd_AddCommand ("+button7", IN_Button7Down);
	Cmd_AddCommand ("-button7", IN_Button7Up);
	Cmd_AddCommand ("+button8", IN_Button8Down);
	Cmd_AddCommand ("-button8", IN_Button8Up);
	Cmd_AddCommand ("+button9", IN_Button9Down);
	Cmd_AddCommand ("-button9", IN_Button9Up);
	Cmd_AddCommand ("+button10", IN_Button10Down);
	Cmd_AddCommand ("-button10", IN_Button10Up);
	Cmd_AddCommand ("+button11", IN_Button11Down);
	Cmd_AddCommand ("-button11", IN_Button11Up);
	Cmd_AddCommand ("+button12", IN_Button12Down);
	Cmd_AddCommand ("-button12", IN_Button12Up);
	Cmd_AddCommand ("+button13", IN_Button13Down);
	Cmd_AddCommand ("-button13", IN_Button13Up);
	Cmd_AddCommand ("+button14", IN_Button14Down);
	Cmd_AddCommand ("-button14", IN_Button14Up);
	Cmd_AddCommand ("+mlook", IN_MLookDown);
	Cmd_AddCommand ("-mlook", IN_MLookUp);

#ifdef USE_VOIP
	Cmd_AddCommand ("+voiprecord", IN_VoipRecordDown);
	Cmd_AddCommand ("-voiprecord", IN_VoipRecordUp);
#ifdef __SWITCH__	// voice chat
	Cmd_AddCommand ("+voipmute", IN_VoipMuteDown);
	Cmd_AddCommand ("-voipmute", IN_VoipMuteUp);
#endif
#endif

	Cmd_AddCommand ("turn180", IN_Turn180_f);
	Cmd_AddCommand ("+zoomhold", IN_ZoomHoldDown);
	Cmd_AddCommand ("-zoomhold", IN_ZoomHoldUp);
	Cmd_AddCommand ("togglezoom", IN_ToggleZoom_f);
	Cmd_AddCommand ("toggleaimassist", CL_ToggleAimAssist_f);
	cl_pointerFreeAim = Cvar_Get( "in_gyromouse_freeaim", "0", CVAR_ARCHIVE );
	Cvar_Get( "in_gyromouse_turndots", "1", CVAR_ARCHIVE );	// drawn in cl_scrn.c
	cl_turn180time = Cvar_Get ("cl_turn180time", "150", CVAR_ARCHIVE);
	cl_aimAssist = Cvar_Get ("cl_aimAssist", "0", CVAR_ARCHIVE);
	cl_aimAssistAngle = Cvar_Get ("cl_aimAssistAngle", "15", CVAR_ARCHIVE);
	cl_aimAssistStrength = Cvar_Get ("cl_aimAssistStrength", "0.5", CVAR_ARCHIVE);
	cl_aimAssistRange = Cvar_Get ("cl_aimAssistRange", "1550", CVAR_ARCHIVE);
	cl_aimAssistType = Cvar_Get ("cl_aimAssistType", "1", CVAR_ARCHIVE);
	cl_aimAssistSlowdown = Cvar_Get ("cl_aimAssistSlowdown", "0.5", CVAR_ARCHIVE);
	cl_aimAssistFollow = Cvar_Get ("cl_aimAssistFollow", "0.6", CVAR_ARCHIVE);
	cl_aimAssistBubble = Cvar_Get ("cl_aimAssistBubble", "1", CVAR_ARCHIVE);
	cl_aimAssistDebug = Cvar_Get ("cl_aimAssistDebug", "0", CVAR_ARCHIVE);
	j_zoomScale = Cvar_Get ("j_zoomScale", "0.5", CVAR_ARCHIVE);

	cl_nodelta = Cvar_Get ("cl_nodelta", "0", 0);
	cl_debugMove = Cvar_Get ("cl_debugMove", "0", 0);
}

/*
============
CL_ShutdownInput
============
*/
void CL_ShutdownInput(void)
{
	Cmd_RemoveCommand("centerview");
	Cmd_RemoveCommand("+weaponwheel");
	Cmd_RemoveCommand("-weaponwheel");
	Cmd_RemoveCommand("+commandwheel");
	Cmd_RemoveCommand("-commandwheel");
	Cmd_RemoveCommand("weaplast");
	Cmd_RemoveCommand("+gyroaim");
	Cmd_RemoveCommand("-gyroaim");

	Cmd_RemoveCommand("+moveup");
	Cmd_RemoveCommand("-moveup");
	Cmd_RemoveCommand("+movedown");
	Cmd_RemoveCommand("-movedown");
	Cmd_RemoveCommand("+left");
	Cmd_RemoveCommand("-left");
	Cmd_RemoveCommand("+right");
	Cmd_RemoveCommand("-right");
	Cmd_RemoveCommand("+forward");
	Cmd_RemoveCommand("-forward");
	Cmd_RemoveCommand("+back");
	Cmd_RemoveCommand("-back");
	Cmd_RemoveCommand("+lookup");
	Cmd_RemoveCommand("-lookup");
	Cmd_RemoveCommand("+lookdown");
	Cmd_RemoveCommand("-lookdown");
	Cmd_RemoveCommand("+strafe");
	Cmd_RemoveCommand("-strafe");
	Cmd_RemoveCommand("+moveleft");
	Cmd_RemoveCommand("-moveleft");
	Cmd_RemoveCommand("+moveright");
	Cmd_RemoveCommand("-moveright");
	Cmd_RemoveCommand("+speed");
	Cmd_RemoveCommand("-speed");
	Cmd_RemoveCommand("+attack");
	Cmd_RemoveCommand("-attack");
	Cmd_RemoveCommand("+button0");
	Cmd_RemoveCommand("-button0");
	Cmd_RemoveCommand("+button1");
	Cmd_RemoveCommand("-button1");
	Cmd_RemoveCommand("+button2");
	Cmd_RemoveCommand("-button2");
	Cmd_RemoveCommand("+button3");
	Cmd_RemoveCommand("-button3");
	Cmd_RemoveCommand("+button4");
	Cmd_RemoveCommand("-button4");
	Cmd_RemoveCommand("+button5");
	Cmd_RemoveCommand("-button5");
	Cmd_RemoveCommand("+button6");
	Cmd_RemoveCommand("-button6");
	Cmd_RemoveCommand("+button7");
	Cmd_RemoveCommand("-button7");
	Cmd_RemoveCommand("+button8");
	Cmd_RemoveCommand("-button8");
	Cmd_RemoveCommand("+button9");
	Cmd_RemoveCommand("-button9");
	Cmd_RemoveCommand("+button10");
	Cmd_RemoveCommand("-button10");
	Cmd_RemoveCommand("+button11");
	Cmd_RemoveCommand("-button11");
	Cmd_RemoveCommand("+button12");
	Cmd_RemoveCommand("-button12");
	Cmd_RemoveCommand("+button13");
	Cmd_RemoveCommand("-button13");
	Cmd_RemoveCommand("+button14");
	Cmd_RemoveCommand("-button14");
	Cmd_RemoveCommand("+mlook");
	Cmd_RemoveCommand("-mlook");

#ifdef USE_VOIP
	Cmd_RemoveCommand("+voiprecord");
	Cmd_RemoveCommand("-voiprecord");
#ifdef __SWITCH__	// voice chat
	Cmd_RemoveCommand("+voipmute");
	Cmd_RemoveCommand("-voipmute");
#endif
#endif
}

#ifdef __SWITCH__	// split screen
// a command for one of the other players, for the same stretch of time
void CL_Input_ExtraCommand( void ) {
	cl.cmdNumber++;
	cl.cmds[cl.cmdNumber & CMD_MASK] = CL_CreateCmd();
}

// what here is each local player's own, to swap for theirs
const clState_t *CL_Input_State( int *count ) {
#define STATE( x ) { (void *)&x, sizeof( x ) }
	static const clState_t state[] = {
		STATE( in_left ), STATE( in_right ), STATE( in_forward ), STATE( in_back ),
		STATE( in_lookup ), STATE( in_lookdown ), STATE( in_moveleft ), STATE( in_moveright ),
		STATE( in_strafe ), STATE( in_speed ), STATE( in_up ), STATE( in_down ),
		STATE( in_buttons ), STATE( in_mlooking ),
		STATE( aimAssistCapped ), STATE( turn180Remaining ), STATE( aimAssistSlow ),
		STATE( aimAssistTarget ), STATE( aimAssistYaw ), STATE( aimAssistPitch ), STATE( aimAssistInfo ),
		STATE( cl_gyroX ), STATE( cl_gyroY ), STATE( cl_gyroTurnYaw ), STATE( cl_gyroTurnPitch ),
		STATE( cl_pointerX ), STATE( cl_pointerY ), STATE( cl_motionInfo ),
		STATE( cl_pointerFovX ), STATE( cl_pointerFovY ),
		STATE( cl_pointerCrossX ), STATE( cl_pointerCrossY ),
		STATE( cl_pointerAim ), STATE( cl_pointerActive ),
		STATE( wheelOpen ), STATE( wheelChoice ), STATE( wheelGyroX ), STATE( wheelGyroY ),
		STATE( wheelPage ), STATE( wheelTrigger ), STATE( wheelStickTime ),
		STATE( lastWeapon ), STATE( heldWeapon ), STATE( weaponStat ), STATE( weaponsSeen ),
		STATE( barTapTime ), STATE( barShownTime ), STATE( barWeapon ),
	};
#undef STATE
	*count = ARRAY_LEN( state );
	return state;
}
#endif
