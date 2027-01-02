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
//
/*
=======================================================================

CONTROLS MENU

=======================================================================
*/


#include "ui_local.h"

#define ART_BACK0			"menu/art_blueish/back_0"
#define ART_BACK1			"menu/art_blueish/back_1"
#define ART_FRAMEL			"menu/art_blueish/frame2_l"
#define ART_FRAMER			"menu/art_blueish/frame1_r"


typedef struct {
	char	*command;
	char	*label;
	int		id;
	int		anim;
	int		defaultbind1;
	int		defaultbind2;
	int		bind1;
	int		bind2;
} bind_t;

typedef struct
{
	char*	name;
	float	defaultvalue;
	float	value;	
} configcvar_t;

#define SAVE_NOOP		0
#define SAVE_YES		1
#define SAVE_NO			2
#define SAVE_CANCEL		3

// control sections
#define C_MOVEMENT		0
#define C_LOOKING		1
#define C_WEAPONS		2
#define C_MISC			3
#define C_JOYCON		4
#define C_GYRO			5
#define C_GYRO2			6
#define C_ASSIST		7
#define C_MAX			8

#define ID_MOVEMENT		100
#define ID_LOOKING		101
#define ID_WEAPONS		102
#define ID_MISC			103
#define ID_DEFAULTS		104
#define ID_RESETALL		1000
#define ID_BACK			105
#define ID_SAVEANDEXIT	106
#define ID_EXIT			107
#define ID_JOYCON		108
#define ID_GYROTAB		109
#define ID_GYRO2TAB		110

// top of the tab list, which is centred on the screen
#define TABS_Y			( 240 - 8 * PROP_HEIGHT / 2 )

// bindable actions
#define ID_SHOWSCORES	0
#define ID_USEITEM		1	
#define ID_SPEED		2	
#define ID_FORWARD		3	
#define ID_BACKPEDAL	4
#define ID_MOVELEFT		5
#define ID_MOVERIGHT	6
#define ID_MOVEUP		7	
#define ID_MOVEDOWN		8
#define ID_LEFT			9	
#define ID_RIGHT		10	
#define ID_STRAFE		11	
#define ID_LOOKUP		12	
#define ID_LOOKDOWN		13
#define ID_MOUSELOOK	14
#define ID_CENTERVIEW	15
#define ID_ZOOMVIEW		16
#define ID_WEAPON1		17	
#define ID_WEAPON2		18	
#define ID_WEAPON3		19	
#define ID_WEAPON4		20	
#define ID_WEAPON5		21	
#define ID_WEAPON6		22	
#define ID_WEAPON7		23	
#define ID_WEAPON8		24	
#define ID_WEAPON9		25
#define ID_WEAPON10		26
#define ID_WEAPON11		27 //Nailgun
#define ID_WEAPON12		28 //ProxMines
#define ID_WEAPON13		29 //Chaingun
#define ID_ATTACK		30
#define ID_WEAPPREV		31
#define ID_WEAPNEXT		32
#define ID_GESTURE		33
#define ID_CHAT			34
#define ID_CHAT2		35
#define ID_CHAT3		36
#define ID_CHAT4		37
#define ID_VOIP_TALK		38

#define ID_TOGGLEGYRO	39
#define ID_TOGGLEAIMASSIST	40
#define ID_TURN180		41
#define ID_GYRORECENTER	42
#define ID_CENTERBOTH	43
#define ID_WEAPONWHEEL	44
#define ID_LASTWEAPON	45
#define ID_HOLDGYRO		46
#define ID_PADSHIFT		47
#define ID_COMMANDWHEEL	48
#define ID_VOIP_TOGGLE	49
#define ID_VOIP_MUTE	50

// all others
#define ID_FREELOOK		131
#define ID_INVERTMOUSE	132
#define ID_ALWAYSRUN	133
#define ID_RUMBLEFIRE	134
#define ID_RUMBLEEXPLOSION	135
#define ID_RUMBLEHIT	136
#define ID_PRESET		137
#define ID_SAVEPRESET	138
#define ID_GYROWHEEL	139
#define ID_SHIFTDPAD	145
#define ID_SHIFTFACE	146
#define ID_SHIFTSHOULDER	149
#define ID_SHIFTSIDE	150
#define ID_SHIFTSTICK	151
#define ID_AUTOSWITCH	141
#define ID_MOUSESPEED	142
#define ID_JOYTHRESHOLD	143
#define ID_SMOOTHMOUSE	147
#define ID_GYROENABLE	148
#define ID_STICKYAW		152
#define ID_STICKPITCH	51
#define ID_ZOOMSCALE	52
#define ID_GYROYAW		53
#define ID_GYROPITCH	54
#define ID_GYRODEADZONE	55
#define ID_AIMMODE		56
#define ID_AIMSTRENGTH	57
#define ID_AIMRANGE		58
#define ID_AIMANGLE		59
#define ID_ASSISTTAB	120
#define ID_AIMSTYLE		121
#define ID_AIMSLOW		122
#define ID_AIMFOLLOW	123
#define ID_AIMBUBBLE	124
#define ID_AIMINFO		125
#define ID_RUMBLE		60
#define ID_POINTER		61
#define ID_WIIAIM		62
#define ID_TWISTLEFT	63
#define ID_TWISTRIGHT	64
#define ID_TURNSENSYAW	66
#define ID_TURNSENSPITCH	67
#define ID_TURNSPEEDYAW	68
#define ID_TURNSPEEDPITCH	69
#define ID_TWISTSENS	70
#define ID_TWISTSENSLEFT	75
#define ID_CROSSAIM		71
#define ID_INNERYAW		72
#define ID_INNERPITCH		73
#define ID_TURNZOOM		74
#define ID_TURNDOTS		129
#define ID_ZOOMPCT		130
#define ID_FOV			144
#define ID_SETTLE		126
#define ID_GAPFILL		127
#define ID_MOTIONINFO	128
#define ID_TWISTOFFSET	65
#define ID_TWISTOFFSETLEFT	76
#define ID_VOIP_TEAMONLY	140

#define ANIM_IDLE		0
#define ANIM_RUN		1
#define ANIM_WALK		2
#define ANIM_BACK		3
#define ANIM_JUMP		4
#define ANIM_CROUCH		5
#define ANIM_STEPLEFT	6
#define ANIM_STEPRIGHT	7
#define ANIM_TURNLEFT	8
#define ANIM_TURNRIGHT	9
#define ANIM_LOOKUP		10
#define ANIM_LOOKDOWN	11
#define ANIM_WEAPON1	12
#define ANIM_WEAPON2	13
#define ANIM_WEAPON3	14
#define ANIM_WEAPON4	15
#define ANIM_WEAPON5	16
#define ANIM_WEAPON6	17
#define ANIM_WEAPON7	18
#define ANIM_WEAPON8	19
#define ANIM_WEAPON9	20
#define ANIM_WEAPON10	21
#define ANIM_ATTACK		22
#define ANIM_GESTURE	23
#define ANIM_DIE		24
#define ANIM_CHAT		25

//New in Beta 23
#define ANIM_WEAPON11	26 //Nailgun
#define ANIM_WEAPON12	27 //ProxMines
#define ANIM_WEAPON13	28 //Chaingun

typedef struct
{
	menuframework_s		menu;

	menutext_s			banner;
	menubitmap_s		framel;
	menubitmap_s		framer;
	menubitmap_s		player;

	menutext_s			movement;
	menutext_s			joycon;
	menutext_s			gyrotab;
	menutext_s			gyro2tab;
	menutext_s			assisttab;
	menutext_s			looking;
	menutext_s			weapons;
	menutext_s			misc;

	menuaction_s		walkforward;
	menuaction_s		backpedal;
	menuaction_s		stepleft;
	menuaction_s		stepright;
	menuaction_s		moveup;
	menuaction_s		movedown;
	menuaction_s		turnleft;
	menuaction_s		turnright;
	menuaction_s		sidestep;
	menuaction_s		run;
	menuaction_s		machinegun;
	menuaction_s		chainsaw;
	menuaction_s		shotgun;
	menuaction_s		grenadelauncher;
	menuaction_s		rocketlauncher;
	menuaction_s		lightning;
	menuaction_s		railgun;
	menuaction_s		plasma;
	menuaction_s		bfg;
        menuaction_s		grapple;
        //New in Beta 23
        menuaction_s		nailgun;
        menuaction_s		proxmine;
        menuaction_s		chaingun;
        //New in 23 end
	menuaction_s		attack;
	menuaction_s		prevweapon;
	menuaction_s		nextweapon;
	menuaction_s		lookup;
	menuaction_s		lookdown;
	menuaction_s		mouselook;
	menuradiobutton_s	freelook;
	menuaction_s		centerview;
	menuaction_s		zoomview;
	menuaction_s		gesture;
	menuradiobutton_s	invertmouse;
	menuslider_s		sensitivity;
	menuradiobutton_s	smoothmouse;
	menuradiobutton_s	alwaysrun;
	menuaction_s		showscores;
	menulist_s              autoswitch;
	menuaction_s		useitem;
	playerInfo_t		playerinfo;
	qboolean			changesmade;
	menuaction_s		chat;
	menuaction_s		chat2;
	menuaction_s		chat3;
	menuaction_s		chat4;
	menuaction_s		voip_talk;
	menuradiobutton_s	voip_teamonly;
	menuslider_s		joythreshold;
	menuradiobutton_s	gyroenable;
	menuslider_s		stickyaw;
	menuslider_s		stickpitch;
	menuslider_s		zoomscale;
	menuslider_s		zoompct;
	menuslider_s		fov;
	menuslider_s		gyroyaw;
	menuslider_s		gyropitch;
	menuslider_s		gyrodeadzone;
	menulist_s			aimmode;
	menuslider_s		aimstrength;
	menuslider_s		aimrange;
	menuslider_s		aimangle;
	menulist_s			aimstyle;
	menuslider_s		aimslow;
	menuslider_s		aimfollow;
	menuslider_s		aimbubble;
	menuradiobutton_s	aiminfo;
	menuslider_s		rumble;
	menuradiobutton_s	pointer;
	menuradiobutton_s	wiiaim;
	menuradiobutton_s	crossaim;
	menuslider_s		turnsensyaw;
	menuslider_s		turnsenspitch;
	menuslider_s		turnspeedyaw;
	menuslider_s		turnspeedpitch;
	menuslider_s		inneryaw;
	menuslider_s		innerpitch;
	menuslider_s		turnzoom;
	menuradiobutton_s	turndots;
	menuradiobutton_s	settle;
	menuradiobutton_s	gapfill;
	menuradiobutton_s	motioninfo;
	menuradiobutton_s	twistleft;
	menuradiobutton_s	twistright;
	menuslider_s		twistsensleft;
	menuslider_s		twistoffsetleft;
	menuslider_s		twistsens;
	menuslider_s		twistoffset;
	menuaction_s		togglegyro;
	menuaction_s		toggleaimassist;
	menuaction_s		turn180;
	menuaction_s		gyrorecenter;
	menuaction_s		centerboth;
	menuaction_s		weaponwheel;
	menuaction_s		commandwheel;
	menuaction_s		voip_toggle;
	menuaction_s		voip_mute;
	menuaction_s		lastweapon;
	menuaction_s		holdgyro;
	menuslider_s		rumblefire;
	menuslider_s		rumbleexplosion;
	menuslider_s		rumblehit;
	menulist_s			preset;
	menuaction_s		savepreset;
	menuaction_s		resetall;
	menuaction_s		resetpad;
	menuradiobutton_s	gyrowheel;
	menuaction_s		padshift;
	menuradiobutton_s	shiftdpad;
	menuradiobutton_s	shiftface;
	menuradiobutton_s	shiftshoulder;
	menuradiobutton_s	shiftside;
	menuradiobutton_s	shiftstick;
	int					section;
	qboolean			waitingforkey;
	char				playerModel[64];
	vec3_t				playerViewangles;
	vec3_t				playerMoveangles;
	int					playerLegs;
	int					playerTorso;
	int					playerWeapon;
	qboolean			playerChat;

	menubitmap_s		back;
	menutext_s			name;
} controls_t; 	

static controls_t s_controls;

static const char *autoswitch_items[] = {
	"NEVER",
	"ALWAYS",
	"NEW",
	"BETTER",
        "NEW&BETTER",
	NULL
};

// OLD
//static vec4_t controls_binding_color  = {1.00f, 0.43f, 0.00f, 1.00f}; // bk: Win32 C4305

// New!
static vec4_t controls_binding_color  = {0.58f, 0.70f, 0.81f, 1.00f};

static bind_t g_bindings[] = 
{
	{"+scores",		"show scores",		ID_SHOWSCORES,	ANIM_IDLE,		K_TAB,			-1,		-1, -1},
	{"+button2",		"use item",		ID_USEITEM,		ANIM_IDLE,		K_ENTER,		-1,		-1, -1},
	{"+speed", 		"run / walk",		ID_SPEED,		ANIM_RUN,		K_SHIFT,		-1,		-1,	-1},
	{"+forward", 		"walk forward",		ID_FORWARD,		ANIM_WALK,		K_UPARROW,		-1,		-1, -1},
	{"+back", 		"backpedal",		ID_BACKPEDAL,	ANIM_BACK,		K_DOWNARROW,	-1,		-1, -1},
	{"+moveleft", 		"step left",		ID_MOVELEFT,	ANIM_STEPLEFT,	',',			-1,		-1, -1},
	{"+moveright", 		"step right",		ID_MOVERIGHT,	ANIM_STEPRIGHT,	'.',			-1,		-1, -1},
	{"+moveup",		"up / jump",		ID_MOVEUP,		ANIM_JUMP,		K_SPACE,		-1,		-1, -1},
	{"+movedown",		"down / crouch",	ID_MOVEDOWN,	ANIM_CROUCH,	'c',			-1,		-1, -1},
	{"+left", 		"turn left",		ID_LEFT,		ANIM_TURNLEFT,	K_LEFTARROW,	-1,		-1, -1},
	{"+right", 		"turn right",		ID_RIGHT,		ANIM_TURNRIGHT,	K_RIGHTARROW,	-1,		-1, -1},
	{"+strafe", 		"sidestep / turn",	ID_STRAFE,		ANIM_IDLE,		K_ALT,			-1,		-1, -1},
	{"+lookup", 		"look up",		ID_LOOKUP,		ANIM_LOOKUP,	K_PGDN,			-1,		-1, -1},
	{"+lookdown", 		"look down",		ID_LOOKDOWN,	ANIM_LOOKDOWN,	K_DEL,			-1,		-1, -1},
	{"+mlook", 		"mouse look",		ID_MOUSELOOK,	ANIM_IDLE,		'/',			-1,		-1, -1},
	{"centerview", 		"center view",		ID_CENTERVIEW,	ANIM_IDLE,		K_END,			-1,		-1, -1},
	{"+zoom", 		"zoom view",		ID_ZOOMVIEW,	ANIM_IDLE,	-1,	-1,	-1, -1},
	{"weapon 1",		"gauntlet",		ID_WEAPON1,	ANIM_WEAPON1,	'1',	-1,	-1, -1},
	{"weapon 2",		"machinegun",		ID_WEAPON2,	ANIM_WEAPON2,	'2',	-1,	-1, -1},
	{"weapon 3",		"shotgun",		ID_WEAPON3,	ANIM_WEAPON3,	'3',	-1,	-1, -1},
	{"weapon 4",		"grenade launcher",	ID_WEAPON4,	ANIM_WEAPON4,	'4',	-1,	-1, -1},
	{"weapon 5",		"rocket launcher",	ID_WEAPON5,	ANIM_WEAPON5,	'5',	-1,	-1, -1},
	{"weapon 6",		"lightning",		ID_WEAPON6,	ANIM_WEAPON6,	'6',	-1,	-1, -1},
	{"weapon 7",		"railgun",		ID_WEAPON7,	ANIM_WEAPON7,	'7',	-1,	-1, -1},
	{"weapon 8",		"plasma gun",		ID_WEAPON8,	ANIM_WEAPON8,	'8',	-1,	-1, -1},
	{"weapon 9",		"BFG",			ID_WEAPON9,	ANIM_WEAPON9,	'9',	-1,	-1, -1},
        {"weapon 10",		"Grapple",		ID_WEAPON10,	ANIM_WEAPON10,	-1,	-1,	-1, -1},
        {"weapon 11",		"nailgun",		ID_WEAPON11,	ANIM_WEAPON11,	-1,	-1,	-1, -1},
        {"weapon 12",		"mine Launcher",	ID_WEAPON12,	ANIM_WEAPON12,	-1,	-1,	-1, -1},
        {"weapon 13",		"chaingun",		ID_WEAPON13,	ANIM_WEAPON13,	-1,	-1,	-1, -1},
	{"+attack", 		"attack",		ID_ATTACK,	ANIM_ATTACK,	K_CTRL,			-1,		-1, -1},
	{"weapprev",		"prev weapon",		ID_WEAPPREV,	ANIM_IDLE,		'[',			-1,		-1, -1},
	{"weapnext", 		"next weapon",		ID_WEAPNEXT,	ANIM_IDLE,		']',			-1,		-1, -1},
	{"+button3", 		"gesture",			ID_GESTURE,		ANIM_GESTURE,	K_MOUSE3,		-1,		-1, -1},
	{"messagemode", 	"chat",				ID_CHAT,		ANIM_CHAT,		't',			-1,		-1, -1},
	{"messagemode2", 	"chat - team",		ID_CHAT2,		ANIM_CHAT,		-1,				-1,		-1, -1},
	{"messagemode3", 	"chat - target",	ID_CHAT3,		ANIM_CHAT,		-1,				-1,		-1, -1},
	{"messagemode4", 	"chat - attacker",	ID_CHAT4,		ANIM_CHAT,		-1,				-1,		-1, -1},
	{"+voiprecord",		"voice chat (hold)",	ID_VOIP_TALK,	ANIM_CHAT,		'q',				-1,		-1, -1},
	{"togglegyro",		"toggle gyro aim",	ID_TOGGLEGYRO,	ANIM_IDLE,		-1,				-1,		-1, -1},
	{"toggleaimassist",	"toggle aim assist",ID_TOGGLEAIMASSIST,	ANIM_IDLE,	-1,				-1,		-1, -1},
	{"turn180",			"turn 180",			ID_TURN180,		ANIM_IDLE,		-1,				-1,		-1, -1},
	{"gyrorecenter",	"center gyro",		ID_GYRORECENTER,ANIM_IDLE,		-1,				-1,		-1, -1},
	{"centerview; gyrorecenter",	"center both",	ID_CENTERBOTH,	ANIM_IDLE,	-1,			-1,		-1, -1},
	{"+weaponwheel",	"weapon wheel",		ID_WEAPONWHEEL,	ANIM_IDLE,		-1,				-1,		-1, -1},
	{"weaplast",		"last weapon",		ID_LASTWEAPON,	ANIM_IDLE,		-1,				-1,		-1, -1},
	{"+gyroaim",		"hold gyro aim",	ID_HOLDGYRO,	ANIM_IDLE,		-1,				-1,		-1, -1},
	{"+padshift",		"shift (hold)",		ID_PADSHIFT,	ANIM_IDLE,		-1,				-1,		-1, -1},
	{"+commandwheel",	"command wheel",	ID_COMMANDWHEEL,	ANIM_CHAT,	-1,				-1,		-1, -1},
	{"togglevoiprecord", "voice chat (toggle)", ID_VOIP_TOGGLE, ANIM_CHAT,	-1,				-1,		-1, -1},
	{"+voipmute", "push to mute", ID_VOIP_MUTE, ANIM_CHAT,	-1,				-1,		-1, -1},
	{(char*)NULL,		(char*)NULL,		0,				0,				-1,				-1,		-1,	-1},
};

static configcvar_t g_configcvars[] =
{
	{"cl_run",			0,					0},
	{"m_pitch",			0,					0},
	{"cg_autoswitch",	0,					0},
	{"sensitivity",		0,					0},
	{"joy_threshold",	0,					0},
	{"m_filter",		0,					0},
	{"cl_freelook",		0,					0},
	{"in_gyromouse",		0,					0},
	{"in_gyromouse_pitch",		0,					0},
	{"in_gyromouse_yaw",		0,					0},
	{"in_gyromouse_deadzone",	0,					0},
	{"j_pitch",			0,					0},
	{"j_yaw",			0,					0},
	{"j_zoomScale",		0,					0},
	{"cl_aimAssist",		0,					0},
	{"cl_aimAssistStrength",	0,				0},
	{"cl_aimAssistRange",	0,					0},
	{"cl_aimAssistAngle",	0,					0},
	{"cl_aimAssistType",	0,					0},
	{"cl_aimAssistSlowdown",	0,				0},
	{"cl_aimAssistFollow",	0,					0},
	{"cl_aimAssistBubble",	0,					0},
	{"cl_aimAssistDebug",	0,					0},
	{"in_rumble",		0,					0},
	{"in_rumble_fire",	0,					0},
	{"in_rumble_explosion",	0,				0},
	{"in_rumble_hit",	0,					0},
	{"in_gyromouse_wheel",	0,				0},
	{"in_padshift_dpad",	0,				0},
	{"in_padshift_face",	0,				0},
	{"in_padshift_shoulder",	0,			0},
	{"in_padshift_side",	0,			0},
	{"in_padshift_stick",	0,			0},
	{"in_pointer",		0,					0},
	{"in_gyromouse_mode",	0,				0},
	{"in_gyromouse_freeaim",	0,			0},
	{"in_gyromouse_turnsens_yaw",	0,			0},
	{"in_gyromouse_turnsens_pitch",	0,			0},
	{"in_gyromouse_turnspeed_yaw",	0,			0},
	{"in_gyromouse_turnspeed_pitch",	0,		0},
	{"in_gyromouse_inner_yaw",	0,		0},
	{"in_gyromouse_inner_pitch",	0,		0},
	{"in_gyromouse_turndots",	0,		0},
	{"in_gyromouse_settle",	0,		0},
	{"in_gyromouse_gapfill",	0,		0},
	{"in_gyromouse_info",	0,		0},
	{"in_gyromouse_zoomscale",	0,		0},
	{"cg_zoomfov",				0,		0},
	{"cg_fov",					0,		0},
	{"in_twist_left",	0,					0},
	{"in_twist_right",	0,					0},
	{"in_twist_sens_left",	0,				0},
	{"in_twist_offset_left",	0,			0},
	{"in_twist_sens_right",	0,				0},
	{"in_twist_offset_right",	0,			0},
        {"cg_voipTeamOnly",	0,					0},
	{NULL,				0,					0}
};

static menucommon_s *g_movement_controls[] =
{
	(menucommon_s *)&s_controls.alwaysrun,     
	(menucommon_s *)&s_controls.run,            
	(menucommon_s *)&s_controls.walkforward,
	(menucommon_s *)&s_controls.backpedal,
	(menucommon_s *)&s_controls.stepleft,      
	(menucommon_s *)&s_controls.stepright,     
	(menucommon_s *)&s_controls.moveup,        
	(menucommon_s *)&s_controls.movedown,      
	(menucommon_s *)&s_controls.turnleft,      
	(menucommon_s *)&s_controls.turnright,     
	(menucommon_s *)&s_controls.sidestep,
	NULL
};

static menucommon_s *g_weapons_controls[] = {
	(menucommon_s *)&s_controls.attack,           
	(menucommon_s *)&s_controls.nextweapon,
	(menucommon_s *)&s_controls.prevweapon,
	(menucommon_s *)&s_controls.lastweapon,
	(menucommon_s *)&s_controls.weaponwheel,
	(menucommon_s *)&s_controls.autoswitch,    
	(menucommon_s *)&s_controls.chainsaw,         
	(menucommon_s *)&s_controls.machinegun,
	(menucommon_s *)&s_controls.shotgun,          
	(menucommon_s *)&s_controls.grenadelauncher,
	(menucommon_s *)&s_controls.rocketlauncher,   
	(menucommon_s *)&s_controls.lightning,   
	(menucommon_s *)&s_controls.railgun,          
	(menucommon_s *)&s_controls.plasma,           
	(menucommon_s *)&s_controls.bfg,
        (menucommon_s *)&s_controls.grapple,
        (menucommon_s *)&s_controls.nailgun,
        (menucommon_s *)&s_controls.proxmine,
        (menucommon_s *)&s_controls.chaingun,
	NULL,
};

static menucommon_s *g_looking_controls[] = {
	(menucommon_s *)&s_controls.sensitivity,
	(menucommon_s *)&s_controls.smoothmouse,
	(menucommon_s *)&s_controls.invertmouse,
	(menucommon_s *)&s_controls.lookup,
	(menucommon_s *)&s_controls.lookdown,
	(menucommon_s *)&s_controls.mouselook,
	(menucommon_s *)&s_controls.freelook,
	(menucommon_s *)&s_controls.centerview,
	(menucommon_s *)&s_controls.gyrorecenter,
	(menucommon_s *)&s_controls.centerboth,
	(menucommon_s *)&s_controls.zoomview,
	(menucommon_s *)&s_controls.zoompct,
	(menucommon_s *)&s_controls.fov,
	(menucommon_s *)&s_controls.turn180,
	NULL,
};

static menucommon_s *g_joycon_controls[] = {
	(menucommon_s *)&s_controls.joythreshold,
	(menucommon_s *)&s_controls.stickyaw,
	(menucommon_s *)&s_controls.stickpitch,
	(menucommon_s *)&s_controls.zoomscale,
	(menucommon_s *)&s_controls.rumble,
	(menucommon_s *)&s_controls.rumblefire,
	(menucommon_s *)&s_controls.rumbleexplosion,
	(menucommon_s *)&s_controls.rumblehit,
	(menucommon_s *)&s_controls.pointer,
	(menucommon_s *)&s_controls.padshift,
	(menucommon_s *)&s_controls.shiftdpad,
	(menucommon_s *)&s_controls.shiftface,
	(menucommon_s *)&s_controls.shiftshoulder,
	(menucommon_s *)&s_controls.shiftside,
	(menucommon_s *)&s_controls.shiftstick,
	NULL,
};

static menucommon_s *g_gyro_controls[] = {
	(menucommon_s *)&s_controls.gyroenable,
	(menucommon_s *)&s_controls.togglegyro,
	(menucommon_s *)&s_controls.holdgyro,
	(menucommon_s *)&s_controls.gyrowheel,
	(menucommon_s *)&s_controls.gyroyaw,
	(menucommon_s *)&s_controls.gyropitch,
	(menucommon_s *)&s_controls.gyrodeadzone,
	(menucommon_s *)&s_controls.twistleft,
	(menucommon_s *)&s_controls.twistright,
	(menucommon_s *)&s_controls.twistsensleft,
	(menucommon_s *)&s_controls.twistoffsetleft,
	(menucommon_s *)&s_controls.twistsens,
	(menucommon_s *)&s_controls.twistoffset,
	(menucommon_s *)&s_controls.gapfill,
	(menucommon_s *)&s_controls.motioninfo,
	NULL,
};

static menucommon_s *g_gyro2_controls[] = {
	(menucommon_s *)&s_controls.wiiaim,
	(menucommon_s *)&s_controls.crossaim,
	(menucommon_s *)&s_controls.turndots,
	(menucommon_s *)&s_controls.preset,
	(menucommon_s *)&s_controls.savepreset,
	(menucommon_s *)&s_controls.turnsensyaw,
	(menucommon_s *)&s_controls.turnsenspitch,
	(menucommon_s *)&s_controls.turnspeedyaw,
	(menucommon_s *)&s_controls.turnspeedpitch,
	(menucommon_s *)&s_controls.inneryaw,
	(menucommon_s *)&s_controls.innerpitch,
	(menucommon_s *)&s_controls.turnzoom,
	(menucommon_s *)&s_controls.settle,
	NULL,
};

static menucommon_s *g_assist_controls[] = {
	(menucommon_s *)&s_controls.aimmode,
	(menucommon_s *)&s_controls.toggleaimassist,
	(menucommon_s *)&s_controls.aimstyle,
	(menucommon_s *)&s_controls.aimrange,
	// cod style
	(menucommon_s *)&s_controls.aimslow,
	(menucommon_s *)&s_controls.aimfollow,
	(menucommon_s *)&s_controls.aimbubble,
	// classic style
	(menucommon_s *)&s_controls.aimstrength,
	(menucommon_s *)&s_controls.aimangle,
	(menucommon_s *)&s_controls.aiminfo,
	NULL,
};

static menucommon_s *g_misc_controls[] = {
	(menucommon_s *)&s_controls.showscores, 
	(menucommon_s *)&s_controls.useitem,
	(menucommon_s *)&s_controls.gesture,
	(menucommon_s *)&s_controls.chat,
	(menucommon_s *)&s_controls.chat2,
	(menucommon_s *)&s_controls.chat3,
	(menucommon_s *)&s_controls.chat4,
	(menucommon_s *)&s_controls.commandwheel,
	(menucommon_s *)&s_controls.voip_talk,
	(menucommon_s *)&s_controls.voip_toggle,
	(menucommon_s *)&s_controls.voip_mute,
        (menucommon_s *)&s_controls.voip_teamonly,
	(menucommon_s *)&s_controls.resetall,
	(menucommon_s *)&s_controls.resetpad,
	NULL,
};

static menucommon_s **g_controls[] = {
	g_movement_controls,
	g_looking_controls,
	g_weapons_controls,
	g_misc_controls,
	g_joycon_controls,
	g_gyro_controls,
	g_gyro2_controls,
	g_assist_controls,
};

/*
=================
Controls_InitCvars
=================
*/
static void Controls_InitCvars( void )
{
	int				i;
	configcvar_t*	cvarptr;

	cvarptr = g_configcvars;
	for (i=0; ;i++,cvarptr++)
	{
		if (!cvarptr->name)
			break;

		// get current value
		cvarptr->value = trap_Cvar_VariableValue( cvarptr->name );

		// get default value
		trap_Cvar_Reset( cvarptr->name );
		cvarptr->defaultvalue = trap_Cvar_VariableValue( cvarptr->name );

		// restore current value
		trap_Cvar_SetValue( cvarptr->name, cvarptr->value );
	}
}

/*
=================
Controls_GetCvarDefault
=================
*/
static float Controls_GetCvarDefault( char* name )
{
	configcvar_t*	cvarptr;
	int				i;

	cvarptr = g_configcvars;
	for (i=0; ;i++,cvarptr++)
	{
		if (!cvarptr->name)
			return (0);

		if (!strcmp(cvarptr->name,name))
			break;
	}

	return (cvarptr->defaultvalue);
}

/*
=================
Controls_GetCvarValue
=================
*/
static float Controls_GetCvarValue( char* name )
{
	configcvar_t*	cvarptr;
	int				i;

	cvarptr = g_configcvars;
	for (i=0; ;i++,cvarptr++)
	{
		if (!cvarptr->name)
			return (0);

		if (!strcmp(cvarptr->name,name))
			break;
	}

	return (cvarptr->value);
}


/*
=================
Controls_UpdateModel
=================
*/
static void Controls_UpdateModel( int anim ) {
	VectorClear( s_controls.playerViewangles );
	VectorClear( s_controls.playerMoveangles );
	s_controls.playerViewangles[YAW] = 180 - 30;
	s_controls.playerMoveangles[YAW] = s_controls.playerViewangles[YAW];
	s_controls.playerLegs		     = LEGS_IDLE;
	s_controls.playerTorso			 = TORSO_STAND;
	s_controls.playerWeapon			 = -1;
	s_controls.playerChat			 = qfalse;

	switch( anim ) {
	case ANIM_RUN:	
		s_controls.playerLegs = LEGS_RUN;
		break;

	case ANIM_WALK:	
		s_controls.playerLegs = LEGS_WALK;
		break;

	case ANIM_BACK:	
		s_controls.playerLegs = LEGS_BACK;
		break;

	case ANIM_JUMP:	
		s_controls.playerLegs = LEGS_JUMP;
		break;

	case ANIM_CROUCH:	
		s_controls.playerLegs = LEGS_IDLECR;
		break;

	case ANIM_TURNLEFT:
		s_controls.playerViewangles[YAW] += 90;
		break;

	case ANIM_TURNRIGHT:
		s_controls.playerViewangles[YAW] -= 90;
		break;

	case ANIM_STEPLEFT:
		s_controls.playerLegs = LEGS_WALK;
		s_controls.playerMoveangles[YAW] = s_controls.playerViewangles[YAW] + 90;
		break;

	case ANIM_STEPRIGHT:
		s_controls.playerLegs = LEGS_WALK;
		s_controls.playerMoveangles[YAW] = s_controls.playerViewangles[YAW] - 90;
		break;

	case ANIM_LOOKUP:
		s_controls.playerViewangles[PITCH] = -45;
		break;

	case ANIM_LOOKDOWN:
		s_controls.playerViewangles[PITCH] = 45;
		break;

	case ANIM_WEAPON1:
		s_controls.playerWeapon = WP_GAUNTLET;
		break;

	case ANIM_WEAPON2:
		s_controls.playerWeapon = WP_MACHINEGUN;
		break;

	case ANIM_WEAPON3:
		s_controls.playerWeapon = WP_SHOTGUN;
		break;

	case ANIM_WEAPON4:
		s_controls.playerWeapon = WP_GRENADE_LAUNCHER;
		break;

	case ANIM_WEAPON5:
		s_controls.playerWeapon = WP_ROCKET_LAUNCHER;
		break;

	case ANIM_WEAPON6:
		s_controls.playerWeapon = WP_LIGHTNING;
		break;

	case ANIM_WEAPON7:
		s_controls.playerWeapon = WP_RAILGUN;
		break;

	case ANIM_WEAPON8:
		s_controls.playerWeapon = WP_PLASMAGUN;
		break;

	case ANIM_WEAPON9:
		s_controls.playerWeapon = WP_BFG;
		break;

	case ANIM_WEAPON10:
		s_controls.playerWeapon = WP_GRAPPLING_HOOK;
		break;
                
        case ANIM_WEAPON11:
		s_controls.playerWeapon = WP_NAILGUN;
		break;
              
        case ANIM_WEAPON12:
		s_controls.playerWeapon = WP_PROX_LAUNCHER;
		break;
                
        case ANIM_WEAPON13:
		s_controls.playerWeapon = WP_CHAINGUN;
		break;

	case ANIM_ATTACK:
		s_controls.playerTorso = TORSO_ATTACK;
		break;

	case ANIM_GESTURE:
		s_controls.playerTorso = TORSO_GESTURE;
		break;

	case ANIM_DIE:
		s_controls.playerLegs = BOTH_DEATH1;
		s_controls.playerTorso = BOTH_DEATH1;
		s_controls.playerWeapon = WP_NONE;
		break;

	case ANIM_CHAT:
		s_controls.playerChat = qtrue;
		break;

	default:
		break;
	}

	UI_PlayerInfo_SetInfo( &s_controls.playerinfo, s_controls.playerLegs, s_controls.playerTorso, s_controls.playerViewangles, s_controls.playerMoveangles, s_controls.playerWeapon, s_controls.playerChat );
}


/*
=================
Controls_Update
=================
*/
static menutext_s *g_tabs[C_MAX];

static void Controls_Update( void ) {
	int		i;
	int		j;
	int		y;
	menucommon_s	**controls;
	menucommon_s	*control;

	// disable all controls in all groups
	for( i = 0; i < C_MAX; i++ ) {
		controls = g_controls[i];
		// bk001204 - parentheses
		for( j = 0;  (control = controls[j]) ; j++ ) {
			control->flags |= (QMF_HIDDEN|QMF_INACTIVE);
		}
	}

	controls = g_controls[s_controls.section];

	// enable controls in active group (and count number of items for vertical centering)
	// bk001204 - parentheses
	for( j = 0;  (control = controls[j]) ; j++ ) {
		control->flags &= ~(QMF_GRAYED|QMF_HIDDEN|QMF_INACTIVE);
	}

	// position controls
	if ( s_controls.section == C_MISC )
		j++;	// a blank line before the reset buttons
	y = ( SCREEN_HEIGHT - j * SMALLCHAR_HEIGHT ) / 2;
	// OpenArena has more weapons: keep a long page clear of the help text
	if ( y > 372 - j * SMALLCHAR_HEIGHT )
		y = 372 - j * SMALLCHAR_HEIGHT;
	// bk001204 - parentheses
	for( j = 0;	(control = controls[j]) ; j++, y += SMALLCHAR_HEIGHT ) {
		if ( control == &s_controls.resetall.generic )
			y += SMALLCHAR_HEIGHT;
		control->x      = 320;
		control->y      = y;
		control->left   = 320 - 19*SMALLCHAR_WIDTH;
		control->right  = 320 + 21*SMALLCHAR_WIDTH;
		control->top    = y;
		control->bottom = y + SMALLCHAR_HEIGHT;
	}

	if( s_controls.waitingforkey ) {
		// disable everybody
		for( i = 0; i < s_controls.menu.nitems; i++ ) {
			((menucommon_s*)(s_controls.menu.items[i]))->flags |= QMF_GRAYED;
		}

		// enable action item
		((menucommon_s*)(s_controls.menu.items[s_controls.menu.cursor]))->flags &= ~QMF_GRAYED;

		// don't gray out player's name
		s_controls.name.generic.flags &= ~QMF_GRAYED;

		return;
	}

	// enable everybody
	for( i = 0; i < s_controls.menu.nitems; i++ ) {
		((menucommon_s*)(s_controls.menu.items[i]))->flags &= ~QMF_GRAYED;
	}

	// gray out the other aim assist style's sliders
	if ( s_controls.aimstyle.curvalue ) {
		s_controls.aimstrength.generic.flags |= QMF_GRAYED;
		s_controls.aimangle.generic.flags |= QMF_GRAYED;
	}
	else {
		s_controls.aimslow.generic.flags |= QMF_GRAYED;
		s_controls.aimfollow.generic.flags |= QMF_GRAYED;
		s_controls.aimbubble.generic.flags |= QMF_GRAYED;
	}

	// makes sure flags are right on the group selection controls
	for ( i = 0; i < C_MAX; i++ ) {
		menutext_s *tab = g_tabs[i];

		tab->generic.flags &= ~(QMF_GRAYED|QMF_HIGHLIGHT|QMF_HIGHLIGHT_IF_FOCUS|QMF_PULSEIFFOCUS);
		if ( i == s_controls.section )
			tab->generic.flags |= (QMF_HIGHLIGHT|QMF_HIGHLIGHT_IF_FOCUS);
		else
			tab->generic.flags |= QMF_PULSEIFFOCUS;
	}
}


/*
=================
Controls_DrawKeyBinding
=================
*/
static void Controls_DrawKeyBinding( void *self )
{
	menuaction_s*	a;
	int				x;
	int				y;
	int				b1;
	int				b2;
	qboolean		c;
	char			name[80];	// room for two
	char			name2[32];

	a = (menuaction_s*) self;

	x =	a->generic.x;
	y = a->generic.y;

	c = (Menu_ItemAtCursor( a->generic.parent ) == a);

	b1 = g_bindings[a->generic.id].bind1;
	if (b1 == -1)
		strcpy(name,"???");
	else
	{
		trap_Key_KeynumToStringBuf( b1, name, 32 );
		Q_strupr(name);

		b2 = g_bindings[a->generic.id].bind2;
		if (b2 != -1)
		{
			trap_Key_KeynumToStringBuf( b2, name2, 32 );
			Q_strupr(name2);

			strcat( name, " or " );
			strcat( name, name2 );
		}
	}

	if (c)
	{
		UI_FillRect( a->generic.left, a->generic.top, a->generic.right-a->generic.left+1, a->generic.bottom-a->generic.top+1, listbar_color ); 

		UI_DrawString( x - SMALLCHAR_WIDTH, y, g_bindings[a->generic.id].label, UI_RIGHT|UI_SMALLFONT, text_color_highlight );
		UI_DrawString( x + SMALLCHAR_WIDTH, y, name, UI_LEFT|UI_SMALLFONT|UI_PULSE, text_color_highlight );

		if (s_controls.waitingforkey)
		{
			UI_DrawChar( x, y, '=', UI_CENTER|UI_BLINK|UI_SMALLFONT, text_color_highlight);
			UI_DrawString(SCREEN_WIDTH * 0.50, SCREEN_HEIGHT * 0.80, "Waiting for new key ... ESCAPE to cancel", UI_SMALLFONT|UI_CENTER|UI_PULSE, colorWhite );
			if (g_bindings[ID_PADSHIFT].bind1 != -1)
				UI_DrawString(SCREEN_WIDTH * 0.50, SCREEN_HEIGHT * 0.84, "Hold SHIFT and press a button for its second bind", UI_SMALLFONT|UI_CENTER, colorWhite );
		}
		else
		{
			UI_DrawChar( x, y, 13, UI_CENTER|UI_BLINK|UI_SMALLFONT, text_color_highlight);
			UI_DrawString(SCREEN_WIDTH * 0.50, SCREEN_HEIGHT * 0.78, "Press ENTER or CLICK to change", UI_SMALLFONT|UI_CENTER, colorWhite );
			UI_DrawString(SCREEN_WIDTH * 0.50, SCREEN_HEIGHT * 0.82, "Press X for bind options", UI_SMALLFONT|UI_CENTER, colorWhite );
		}
	}
	else
	{
		if (a->generic.flags & QMF_GRAYED)
		{
			UI_DrawString( x - SMALLCHAR_WIDTH, y, g_bindings[a->generic.id].label, UI_RIGHT|UI_SMALLFONT, text_color_disabled );
			UI_DrawString( x + SMALLCHAR_WIDTH, y, name, UI_LEFT|UI_SMALLFONT, text_color_disabled );
		}
		else
		{
			UI_DrawString( x - SMALLCHAR_WIDTH, y, g_bindings[a->generic.id].label, UI_RIGHT|UI_SMALLFONT, controls_binding_color );
			UI_DrawString( x + SMALLCHAR_WIDTH, y, name, UI_LEFT|UI_SMALLFONT, controls_binding_color );
		}
	}
}

/*
=================
Controls_StatusBar
=================
*/
static void Controls_StatusBar( void *self )
{
	UI_DrawString(SCREEN_WIDTH * 0.50, SCREEN_HEIGHT * 0.80, "Use Arrow Keys or CLICK to change", UI_SMALLFONT|UI_CENTER, colorWhite );
}


/*
=================
Controls_DrawPlayer
=================
*/
static void Controls_DrawPlayer( void *self ) {
	menubitmap_s	*b;
	char			buf[MAX_QPATH];

	trap_Cvar_VariableStringBuffer( "model", buf, sizeof( buf ) );
	if ( strcmp( buf, s_controls.playerModel ) != 0 ) {
		UI_PlayerInfo_SetModel( &s_controls.playerinfo, buf );
		UI_PlayerInfo_SetHead( &s_controls.playerinfo, UI_Cvar_VariableString( "headmodel" ) );
		strcpy( s_controls.playerModel, buf );
		Controls_UpdateModel( ANIM_IDLE );
	}

	b = (menubitmap_s*) self;
	UI_DrawPlayer( b->generic.x, b->generic.y, b->width, b->height, &s_controls.playerinfo, uis.realtime/2 );
}


// which keys are worth one of the two places shown: Joy-Con buttons before
// SL, SR and gestures, and those before the keyboard and mouse
static int Controls_KeyRank( int key )
{
	if ( key >= K_PAD0_A && key <= K_PAD0_RIGHTTRIGGER )
		return 2;
	if ( key >= K_LJC_FLICK_UP || ( key >= K_AUX1 && key <= K_AUX16 ) )
		return 1;
	return 0;
}

/*
=================
Controls_GetKeyAssignment
=================
*/
static void Controls_GetKeyAssignment (char *command, int *twokeys)
{
	int		count;
	int		j;
	int		i;
	char	b[256];

	twokeys[0] = twokeys[1] = -1;
	count = 0;

	for ( j = 0; j < MAX_KEYS; j++ )
	{
		trap_Key_GetBindingBuf( j, b, 256 );
		if ( *b == 0 ) {
			continue;
		}
		if ( !Q_stricmp( b, command ) ) {
			if ( count < 2 ) {
				twokeys[count++] = j;
				continue;
			}
			// both are taken: this one replaces the lesser of them
			i = Controls_KeyRank( twokeys[1] ) <= Controls_KeyRank( twokeys[0] );
			if ( Controls_KeyRank( j ) > Controls_KeyRank( twokeys[i] ) ) {
				if ( i == 0 )
					twokeys[0] = twokeys[1];
				twokeys[1] = j;
			}
		}
	}
}

/*
=================
Joy-Con screen

The sliders hold whole numbers (percent, degrees, units of speed) so they can
step cleanly and show their value; these convert them to and from the cvars.
=================
*/
#define STICK_UNIT		0.0005f		// one step of stick speed (j_pitch, j_yaw)
#define GYRO_DEADZONE_UNIT	0.001f

static float Controls_Round( float value, float min, float max )
{
	value = (int)( value < 0 ? value - 0.5f : value + 0.5f );
	if ( value < min )
		value = min;
	if ( value > max )
		value = max;
	return value;
}

static float Controls_Value( char *name, qboolean defaults )
{
	return defaults ? Controls_GetCvarDefault( name ) : Controls_GetCvarValue( name );
}

// the zoom slider is a percentage of the game's normal zoom (cg_zoomfov 22.5):
// 200 makes things twice as big on screen as that does
#define ZOOM_FOV_DEFAULT	22.5f
#define ZOOM_PCT_MIN		20
#define ZOOM_PCT_MAX		300

static int	s_zoomLoaded;		// what the slider showed when it was read
static int	s_fovLoaded;

static float Controls_HalfTan( float fov )
{
	return tan( fov * M_PI / 360.0f );
}

static int Controls_ZoomPercent( float fov )
{
	if ( fov < 1 || fov > 160 )
		fov = ZOOM_FOV_DEFAULT;
	return Controls_Round( 100 * Controls_HalfTan( ZOOM_FOV_DEFAULT ) / Controls_HalfTan( fov ), ZOOM_PCT_MIN, ZOOM_PCT_MAX );
}

static float Controls_ZoomFov( int percent )
{
	if ( percent == 100 )
		return ZOOM_FOV_DEFAULT;
	return atan2( Controls_HalfTan( ZOOM_FOV_DEFAULT ) * 100 / percent, 1 ) * 360.0f / M_PI;
}

/*
=================
GYRO 2 presets
=================
*/
#define PRESET_GYRO		0
#define PRESET_WII		1
#define PRESET_SAVED	2
#define PRESET_CUSTOM	3

#define PRESET_VALUES	7

// in slider order: turn sens yaw/pitch, turn speed yaw/pitch, dead zone
// yaw/pitch, zoom turn speed
static const int s_presetGyroTurn[PRESET_VALUES] = { 80, 80, 260, 260, 26, 26, 78 };
static const int s_presetWiiTurn[PRESET_VALUES]  = { 160, 160, 320, 300, 16, 16, 78 };

static int	s_presetSaved[PRESET_VALUES];
static int	s_presetCustom[PRESET_VALUES];

static menuslider_s *Controls_PresetSlider( int i )
{
	switch ( i )
	{
		case 0:		return &s_controls.turnsensyaw;
		case 1:		return &s_controls.turnsenspitch;
		case 2:		return &s_controls.turnspeedyaw;
		case 3:		return &s_controls.turnspeedpitch;
		case 4:		return &s_controls.inneryaw;
		case 5:		return &s_controls.innerpitch;
		default:	return &s_controls.turnzoom;
	}
}

static void Controls_PresetFromSliders( int *values )
{
	int		i;

	for ( i = 0; i < PRESET_VALUES; i++ )
		values[i] = (int)floor( Controls_PresetSlider( i )->curvalue + 0.5f );
}

static void Controls_PresetToSliders( const int *values )
{
	int				i;
	menuslider_s	*slider;

	for ( i = 0; i < PRESET_VALUES; i++ )
	{
		slider = Controls_PresetSlider( i );
		slider->curvalue = Com_Clamp( slider->minvalue, slider->maxvalue, values[i] );
	}
}

static qboolean Controls_PresetMatches( const int *values )
{
	int		current[PRESET_VALUES];
	int		i;

	Controls_PresetFromSliders( current );
	for ( i = 0; i < PRESET_VALUES; i++ )
	{
		if ( current[i] != values[i] )
			return qfalse;
	}
	return qtrue;
}

// qfalse, leaving values alone, unless the cvar holds a whole preset
static qboolean Controls_ReadPreset( const char *cvar, int *values )
{
	char	buffer[128];
	char	*text;
	char	*token;
	int		read[PRESET_VALUES];
	int		i;

	trap_Cvar_VariableStringBuffer( cvar, buffer, sizeof( buffer ) );
	text = buffer;
	for ( i = 0; i < PRESET_VALUES; i++ )
	{
		token = COM_Parse( &text );
		if ( !token[0] )
			return qfalse;
		read[i] = atoi( token );
	}
	for ( i = 0; i < PRESET_VALUES; i++ )
		values[i] = read[i];
	return qtrue;
}

static void Controls_WritePreset( const char *cvar, const int *values )
{
	trap_Cvar_Set( cvar, va( "%i %i %i %i %i %i %i", values[0], values[1], values[2],
		values[3], values[4], values[5], values[6] ) );
}

static const int *Controls_PresetNumber( int preset )
{
	switch ( preset )
	{
		case PRESET_GYRO:	return s_presetGyroTurn;
		case PRESET_WII:	return s_presetWiiTurn;
		case PRESET_SAVED:	return s_presetSaved;
		default:			return s_presetCustom;
	}
}

// called once the sliders have been filled in from the cvars
static void Controls_GetPreset( qboolean defaults )
{
	int		preset;
	int		i;

	if ( defaults )
	{
		// the defaults are the gyro turn preset. Saved and custom are kept
		s_controls.preset.curvalue = PRESET_GYRO;
		return;
	}

	for ( i = 0; i < PRESET_VALUES; i++ )
		s_presetSaved[i] = s_presetGyroTurn[i];
	Controls_ReadPreset( "in_gyromouse_saved", s_presetSaved );
	if ( !Controls_ReadPreset( "in_gyromouse_custom", s_presetCustom ) )
		Controls_PresetFromSliders( s_presetCustom );

	// if the values were changed some other way, they are now custom ones
	preset = Com_Clamp( PRESET_GYRO, PRESET_CUSTOM, trap_Cvar_VariableValue( "in_gyromouse_preset" ) );
	if ( preset == PRESET_CUSTOM || !Controls_PresetMatches( Controls_PresetNumber( preset ) ) )
	{
		preset = PRESET_CUSTOM;
		Controls_PresetFromSliders( s_presetCustom );
	}
	s_controls.preset.curvalue = preset;
}

static void Controls_DrawAction( void *self )
{
	menuaction_s	*a;
	float			*color;
	int				style;

	a = (menuaction_s *)self;
	color = controls_binding_color;
	style = UI_RIGHT|UI_SMALLFONT;

	if ( a->generic.flags & QMF_GRAYED )
	{
		color = text_color_disabled;
	}
	else if ( Menu_ItemAtCursor( a->generic.parent ) == a )
	{
		UI_FillRect( a->generic.left, a->generic.top, a->generic.right-a->generic.left+1, a->generic.bottom-a->generic.top+1, listbar_color );
		if ( a->generic.id == ID_SAVEPRESET )
			UI_DrawChar( a->generic.x, a->generic.y, 13, UI_CENTER|UI_BLINK|UI_SMALLFONT, text_color_highlight );
		color = text_color_highlight;
	}

	if ( a->generic.id == ID_DEFAULTS || a->generic.id == ID_RESETALL ) {
		UI_DrawString( a->generic.x, a->generic.y, a->generic.id == ID_RESETALL ? "Reset all binds" : "Reset controller binds", UI_CENTER|UI_SMALLFONT, color );
	} else {
		UI_DrawString( a->generic.x - SMALLCHAR_WIDTH, a->generic.y, "save preset", style, color );
	}
}

static void Controls_GetJoycon( qboolean defaults )
{
	s_controls.joythreshold.curvalue = Controls_Round( Controls_Value( "joy_threshold", defaults ) * 100, 5, 75 );
	s_controls.stickyaw.curvalue     = Controls_Round( fabs( Controls_Value( "j_yaw", defaults ) ) / STICK_UNIT, 1, 40 );
	s_controls.stickpitch.curvalue   = Controls_Round( fabs( Controls_Value( "j_pitch", defaults ) ) / STICK_UNIT, 1, 40 );
	s_controls.zoomscale.curvalue    = Controls_Round( Controls_Value( "j_zoomScale", defaults ) * 100, 0, 100 );
	s_controls.zoompct.curvalue      = Controls_ZoomPercent( Controls_Value( "cg_zoomfov", defaults ) );
	if ( !defaults )
		s_zoomLoaded = s_controls.zoompct.curvalue;
	s_controls.fov.curvalue          = Controls_Round( Controls_Value( "cg_fov", defaults ), 60, 130 );
	if ( !defaults )
		s_fovLoaded = s_controls.fov.curvalue;

	s_controls.gyroenable.curvalue   = UI_ClampCvar( 0, 1, Controls_Value( "in_gyromouse", defaults ) );
	s_controls.gyroyaw.curvalue      = Controls_Round( fabs( Controls_Value( "in_gyromouse_yaw", defaults ) ), 1, 60 );
	s_controls.gyropitch.curvalue    = Controls_Round( fabs( Controls_Value( "in_gyromouse_pitch", defaults ) ), 1, 60 );
	s_controls.gyrodeadzone.curvalue = Controls_Round( Controls_Value( "in_gyromouse_deadzone", defaults ) / GYRO_DEADZONE_UNIT, 0, 30 );

	s_controls.aimmode.curvalue      = UI_ClampCvar( 0, 2, Controls_Value( "cl_aimAssist", defaults ) );
	s_controls.aimstrength.curvalue  = Controls_Round( Controls_Value( "cl_aimAssistStrength", defaults ) * 100, 0, 100 );
	s_controls.aimrange.curvalue     = Controls_Round( Controls_Value( "cl_aimAssistRange", defaults ) / 50, 3, 80 ) * 50;
	s_controls.aimangle.curvalue     = Controls_Round( Controls_Value( "cl_aimAssistAngle", defaults ), 1, 45 );
	s_controls.aimstyle.curvalue     = Controls_Value( "cl_aimAssistType", defaults ) != 0;
	s_controls.aimslow.curvalue      = Controls_Round( Controls_Value( "cl_aimAssistSlowdown", defaults ) * 100, 0, 90 );
	s_controls.aimfollow.curvalue    = Controls_Round( Controls_Value( "cl_aimAssistFollow", defaults ) * 100, 0, 100 );
	s_controls.aimbubble.curvalue    = Controls_Round( Controls_Value( "cl_aimAssistBubble", defaults ) * 10, 5, 20 ) * 10;
	s_controls.aiminfo.curvalue      = UI_ClampCvar( 0, 1, Controls_Value( "cl_aimAssistDebug", defaults ) );

	s_controls.rumble.curvalue       = Controls_Round( Controls_Value( "in_rumble", defaults ) * 100, 0, 100 );
	s_controls.rumblefire.curvalue      = Controls_Round( Controls_Value( "in_rumble_fire", defaults ) * 100, 0, 100 );
	s_controls.rumbleexplosion.curvalue = Controls_Round( Controls_Value( "in_rumble_explosion", defaults ) * 100, 0, 100 );
	s_controls.rumblehit.curvalue       = Controls_Round( Controls_Value( "in_rumble_hit", defaults ) * 100, 0, 100 );
	s_controls.pointer.curvalue      = UI_ClampCvar( 0, 1, Controls_Value( "in_pointer", defaults ) );
	s_controls.wiiaim.curvalue       = UI_ClampCvar( 0, 1, Controls_Value( "in_gyromouse_mode", defaults ) );
	s_controls.crossaim.curvalue     = UI_ClampCvar( 0, 1, Controls_Value( "in_gyromouse_freeaim", defaults ) );
	s_controls.twistleft.curvalue    = UI_ClampCvar( 0, 1, Controls_Value( "in_twist_left", defaults ) );
	s_controls.twistright.curvalue   = UI_ClampCvar( 0, 1, Controls_Value( "in_twist_right", defaults ) );
	s_controls.twistsensleft.curvalue   = Controls_Round( Controls_Value( "in_twist_sens_left", defaults ) * 10, 7, 20 ) * 10;
	s_controls.twistoffsetleft.curvalue = Controls_Round( Controls_Value( "in_twist_offset_left", defaults ), -45, 45 );
	s_controls.twistsens.curvalue       = Controls_Round( Controls_Value( "in_twist_sens_right", defaults ) * 10, 7, 20 ) * 10;
	s_controls.twistoffset.curvalue     = Controls_Round( Controls_Value( "in_twist_offset_right", defaults ), -45, 45 );
	// sensitivity is shown in percent
	s_controls.turnsensyaw.curvalue    = Controls_Round( Controls_Value( "in_gyromouse_turnsens_yaw", defaults ) * 10, 4, 30 ) * 10;
	s_controls.turnsenspitch.curvalue  = Controls_Round( Controls_Value( "in_gyromouse_turnsens_pitch", defaults ) * 10, 4, 30 ) * 10;
	s_controls.turnspeedyaw.curvalue   = Controls_Round( Controls_Value( "in_gyromouse_turnspeed_yaw", defaults ) / 10, 3, 60 ) * 10;
	s_controls.turnspeedpitch.curvalue = Controls_Round( Controls_Value( "in_gyromouse_turnspeed_pitch", defaults ) / 10, 3, 60 ) * 10;
	s_controls.inneryaw.curvalue = Controls_Round( Controls_Value( "in_gyromouse_inner_yaw", defaults ), 0, 90 );
	s_controls.innerpitch.curvalue = Controls_Round( Controls_Value( "in_gyromouse_inner_pitch", defaults ), 0, 90 );
	s_controls.turnzoom.curvalue = Controls_Round( Controls_Value( "in_gyromouse_zoomscale", defaults ) * 100, 0, 100 );
	s_controls.turndots.curvalue     = UI_ClampCvar( 0, 1, Controls_Value( "in_gyromouse_turndots", defaults ) );
	s_controls.settle.curvalue     = UI_ClampCvar( 0, 1, Controls_Value( "in_gyromouse_settle", defaults ) );
	s_controls.gapfill.curvalue    = UI_ClampCvar( 0, 1, Controls_Value( "in_gyromouse_gapfill", defaults ) );
	s_controls.motioninfo.curvalue = UI_ClampCvar( 0, 1, Controls_Value( "in_gyromouse_info", defaults ) );
	s_controls.gyrowheel.curvalue  = UI_ClampCvar( 0, 1, Controls_Value( "in_gyromouse_wheel", defaults ) );
	s_controls.shiftdpad.curvalue  = UI_ClampCvar( 0, 1, Controls_Value( "in_padshift_dpad", defaults ) );
	s_controls.shiftface.curvalue  = UI_ClampCvar( 0, 1, Controls_Value( "in_padshift_face", defaults ) );
	s_controls.shiftshoulder.curvalue  = UI_ClampCvar( 0, 1, Controls_Value( "in_padshift_shoulder", defaults ) );
	s_controls.shiftside.curvalue  = UI_ClampCvar( 0, 1, Controls_Value( "in_padshift_side", defaults ) );
	s_controls.shiftstick.curvalue  = UI_ClampCvar( 0, 1, Controls_Value( "in_padshift_stick", defaults ) );
	Controls_GetPreset( defaults );
}

// keeps the sign a cvar already has (a negative speed turns the other way)
static float Controls_Signed( char *name, float value, float defaultSign )
{
	float	current;

	current = trap_Cvar_VariableValue( name );
	if ( current < 0 )
		return -value;
	if ( current > 0 )
		return value;
	return defaultSign * value;
}

static void Controls_SetJoycon( void )
{
	trap_Cvar_SetValue( "joy_threshold", s_controls.joythreshold.curvalue / 100 );
	trap_Cvar_SetValue( "j_yaw", Controls_Signed( "j_yaw", s_controls.stickyaw.curvalue * STICK_UNIT, -1 ) );
	trap_Cvar_SetValue( "j_pitch", Controls_Signed( "j_pitch", s_controls.stickpitch.curvalue * STICK_UNIT, 1 ) );
	trap_Cvar_SetValue( "j_zoomScale", s_controls.zoomscale.curvalue / 100 );
	// only when moved, so a cg_zoomfov typed into the console is left alone
	if ( (int)s_controls.zoompct.curvalue != s_zoomLoaded ) {
		s_zoomLoaded = s_controls.zoompct.curvalue;
		trap_Cvar_SetValue( "cg_zoomfov", Controls_ZoomFov( s_zoomLoaded ) );
	}
	if ( (int)s_controls.fov.curvalue != s_fovLoaded ) {
		s_fovLoaded = s_controls.fov.curvalue;
		trap_Cvar_SetValue( "cg_fov", s_fovLoaded );
	}

	trap_Cvar_SetValue( "in_gyromouse", s_controls.gyroenable.curvalue );
	trap_Cvar_SetValue( "in_gyromouse_yaw", Controls_Signed( "in_gyromouse_yaw", s_controls.gyroyaw.curvalue, -1 ) );
	trap_Cvar_SetValue( "in_gyromouse_pitch", Controls_Signed( "in_gyromouse_pitch", s_controls.gyropitch.curvalue, -1 ) );
	trap_Cvar_SetValue( "in_gyromouse_deadzone", s_controls.gyrodeadzone.curvalue * GYRO_DEADZONE_UNIT );

	trap_Cvar_SetValue( "cl_aimAssist", s_controls.aimmode.curvalue );
	trap_Cvar_SetValue( "cl_aimAssistStrength", s_controls.aimstrength.curvalue / 100 );
	trap_Cvar_SetValue( "cl_aimAssistRange", s_controls.aimrange.curvalue );
	trap_Cvar_SetValue( "cl_aimAssistAngle", s_controls.aimangle.curvalue );
	trap_Cvar_SetValue( "cl_aimAssistType", s_controls.aimstyle.curvalue );
	trap_Cvar_SetValue( "cl_aimAssistSlowdown", s_controls.aimslow.curvalue / 100 );
	trap_Cvar_SetValue( "cl_aimAssistFollow", s_controls.aimfollow.curvalue / 100 );
	trap_Cvar_SetValue( "cl_aimAssistBubble", s_controls.aimbubble.curvalue / 100 );
	trap_Cvar_SetValue( "cl_aimAssistDebug", s_controls.aiminfo.curvalue );

	trap_Cvar_SetValue( "in_rumble", s_controls.rumble.curvalue / 100 );
	trap_Cvar_SetValue( "in_rumble_fire", s_controls.rumblefire.curvalue / 100 );
	trap_Cvar_SetValue( "in_rumble_explosion", s_controls.rumbleexplosion.curvalue / 100 );
	trap_Cvar_SetValue( "in_rumble_hit", s_controls.rumblehit.curvalue / 100 );
	trap_Cvar_SetValue( "in_gyromouse_preset", s_controls.preset.curvalue );
	Controls_WritePreset( "in_gyromouse_custom", s_presetCustom );
	trap_Cvar_SetValue( "in_pointer", s_controls.pointer.curvalue );
	trap_Cvar_SetValue( "in_gyromouse_mode", s_controls.wiiaim.curvalue );
	trap_Cvar_SetValue( "in_gyromouse_freeaim", s_controls.crossaim.curvalue );
	trap_Cvar_SetValue( "in_gyromouse_turnsens_yaw", s_controls.turnsensyaw.curvalue / 100 );
	trap_Cvar_SetValue( "in_gyromouse_turnsens_pitch", s_controls.turnsenspitch.curvalue / 100 );
	trap_Cvar_SetValue( "in_gyromouse_turnspeed_yaw", s_controls.turnspeedyaw.curvalue );
	trap_Cvar_SetValue( "in_gyromouse_turnspeed_pitch", s_controls.turnspeedpitch.curvalue );
	trap_Cvar_SetValue( "in_gyromouse_inner_yaw", s_controls.inneryaw.curvalue );
	trap_Cvar_SetValue( "in_gyromouse_inner_pitch", s_controls.innerpitch.curvalue );
	trap_Cvar_SetValue( "in_gyromouse_zoomscale", s_controls.turnzoom.curvalue / 100 );
	trap_Cvar_SetValue( "in_gyromouse_turndots", s_controls.turndots.curvalue );
	trap_Cvar_SetValue( "in_gyromouse_settle", s_controls.settle.curvalue );
	trap_Cvar_SetValue( "in_gyromouse_gapfill", s_controls.gapfill.curvalue );
	trap_Cvar_SetValue( "in_gyromouse_info", s_controls.motioninfo.curvalue );
	trap_Cvar_SetValue( "in_gyromouse_wheel", s_controls.gyrowheel.curvalue );
	trap_Cvar_SetValue( "in_padshift_dpad", s_controls.shiftdpad.curvalue );
	trap_Cvar_SetValue( "in_padshift_face", s_controls.shiftface.curvalue );
	trap_Cvar_SetValue( "in_padshift_shoulder", s_controls.shiftshoulder.curvalue );
	trap_Cvar_SetValue( "in_padshift_side", s_controls.shiftside.curvalue );
	trap_Cvar_SetValue( "in_padshift_stick", s_controls.shiftstick.curvalue );
	trap_Cvar_SetValue( "in_twist_left", s_controls.twistleft.curvalue );
	trap_Cvar_SetValue( "in_twist_right", s_controls.twistright.curvalue );
	trap_Cvar_SetValue( "in_twist_sens_left", s_controls.twistsensleft.curvalue / 100 );
	trap_Cvar_SetValue( "in_twist_offset_left", s_controls.twistoffsetleft.curvalue );
	trap_Cvar_SetValue( "in_twist_sens_right", s_controls.twistsens.curvalue / 100 );
	trap_Cvar_SetValue( "in_twist_offset_right", s_controls.twistoffset.curvalue );
}

/*
=================
Controls_GetConfig
=================
*/
static void Controls_GetBindings( void )
{
	int		i;
	int		twokeys[2];
	bind_t*	bindptr;

	// put the bindings into a local store
	bindptr = g_bindings;

	// iterate each command, get its numeric binding
	for (i=0; ;i++,bindptr++)
	{
		if (!bindptr->label)
			break;

		Controls_GetKeyAssignment(bindptr->command, twokeys);

		bindptr->bind1 = twokeys[0];
		bindptr->bind2 = twokeys[1];
	}

}

static void Controls_GetConfig( void )
{
	Controls_GetBindings();
	s_controls.invertmouse.curvalue  = Controls_GetCvarValue( "m_pitch" ) < 0;
	s_controls.smoothmouse.curvalue  = UI_ClampCvar( 0, 1, Controls_GetCvarValue( "m_filter" ) );
	s_controls.alwaysrun.curvalue    = UI_ClampCvar( 0, 1, Controls_GetCvarValue( "cl_run" ) );
	s_controls.autoswitch.curvalue   = UI_ClampCvar( 0, 4, Controls_GetCvarValue( "cg_autoswitch" ) );
	s_controls.sensitivity.curvalue  = UI_ClampCvar( 2, 30, Controls_GetCvarValue( "sensitivity" ) );
	s_controls.freelook.curvalue     = UI_ClampCvar( 0, 1, Controls_GetCvarValue( "cl_freelook" ) );
	Controls_GetJoycon( qfalse );
        s_controls.voip_teamonly.curvalue= UI_ClampCvar( 0, 1, Controls_GetCvarValue( "cg_voipTeamOnly" ) );
}

/*
=================
Controls_SetConfig
=================
*/
static void Controls_SetBindings( void )
{
	int		i;
	bind_t*	bindptr;

	// set the bindings from the local store
	bindptr = g_bindings;

	// iterate each command, get its numeric binding
	for (i=0; ;i++,bindptr++)
	{
		if (!bindptr->label)
			break;

		if (bindptr->bind1 != -1)
		{	
			trap_Key_SetBinding( bindptr->bind1, bindptr->command );

			if (bindptr->bind2 != -1)
				trap_Key_SetBinding( bindptr->bind2, bindptr->command );
		}
	}

}

static void Controls_SetConfig( void )
{
	Controls_SetBindings();
	if ( s_controls.invertmouse.curvalue )
		trap_Cvar_SetValue( "m_pitch", -fabs( trap_Cvar_VariableValue( "m_pitch" ) ) );
	else
		trap_Cvar_SetValue( "m_pitch", fabs( trap_Cvar_VariableValue( "m_pitch" ) ) );

	trap_Cvar_SetValue( "m_filter", s_controls.smoothmouse.curvalue );
	trap_Cvar_SetValue( "cl_run", s_controls.alwaysrun.curvalue );
	trap_Cvar_SetValue( "cg_autoswitch", s_controls.autoswitch.curvalue );
	trap_Cvar_SetValue( "sensitivity", s_controls.sensitivity.curvalue );
	trap_Cvar_SetValue( "cl_freelook", s_controls.freelook.curvalue );

	Controls_SetJoycon();

        trap_Cvar_SetValue( "cg_voipTeamOnly", s_controls.voip_teamonly.curvalue);
	trap_Cmd_ExecuteText( EXEC_APPEND, "in_restart\n" );
}

/*
=================
X on a key bind (Switch)

Show bind options, including restoring an unbound action.
=================
*/
static int		unbindId;
static char		unbindName[32];

// the highlighted bind action, or -1
static int Controls_UnbindTarget( void )
{
	menucommon_s	*item;

	if ( uis.activemenu != &s_controls.menu || s_controls.waitingforkey )
		return -1;
	item = Menu_ItemAtCursor( &s_controls.menu );
	if ( !item || item->ownerdraw != Controls_DrawKeyBinding
		|| ( item->flags & ( QMF_HIDDEN | QMF_INACTIVE | QMF_GRAYED ) ) )
		return -1;
	return item->id;
}

// the engine leaves X to the menu when this says so
qboolean Controls_WantsX( void )
{
	return Controls_UnbindTarget() >= 0;
}

static void Controls_Unbind_Action( qboolean result )
{
	char	b[256];
	int		j;

	if ( !result )
		return;

	// every key it has, including any there was no room to show
	for ( j = 0; j < MAX_KEYS; j++ ) {
		trap_Key_GetBindingBuf( j, b, sizeof( b ) );
		if ( !Q_stricmp( b, g_bindings[unbindId].command ) )
			trap_Key_SetBinding( j, "" );
	}
	g_bindings[unbindId].bind1 = -1;
	g_bindings[unbindId].bind2 = -1;
	s_controls.changesmade = qtrue;
}

#include "../../q3_ui/ui_bindoptions.h"

/*
=================
Controls_MenuKey
=================
*/
static sfxHandle_t Controls_MenuKey( int key )
{
	int			id;
	int			i;
	qboolean	found;
	bind_t*		bindptr;
	found = qfalse;

	if (!s_controls.waitingforkey)
	{
		// Enter the current tab at the top. A bind's Left returns to that
		// tab, even when a different tab is closer to the row on screen.
		menucommon_s *item = Menu_ItemAtCursor( &s_controls.menu );

		if ( key == K_RIGHTARROW && item == &g_tabs[s_controls.section]->generic ) {
			Menu_SetCursorToItem( &s_controls.menu, g_controls[s_controls.section][0] );
			return menu_move_sound;
		}
		if ( key == K_LEFTARROW && item && ( item->ownerdraw == Controls_DrawKeyBinding || item == &s_controls.resetall.generic || item == &s_controls.resetpad.generic ) ) {
			Menu_SetCursorToItem( &s_controls.menu, g_tabs[s_controls.section] );
			return menu_move_sound;
		}
		switch (key)
		{
			case K_BACKSPACE:
			case K_DEL:
			case K_KP_DEL:
				key = -1;
				break;

			case K_PAD0_Y:	// the Switch's X button
				id = Controls_UnbindTarget();
				if (id < 0)
					goto ignorekey;
				unbindId = id;
				Q_strncpyz( unbindName, g_bindings[id].label, sizeof( unbindName ) );
				Q_strupr( unbindName );
				Controls_BindOptions();
				return menu_in_sound;
		
			case K_MOUSE2:
			case K_ESCAPE:
				if (s_controls.changesmade)
					Controls_SetConfig();
				goto ignorekey;	

			default:
				goto ignorekey;
		}
	}
	else
	{
		if (key & K_CHAR_FLAG)
			goto ignorekey;

		switch (key)
		{
			case K_ESCAPE:
				s_controls.waitingforkey = qfalse;
				trap_Cvar_Set( "ui_waitingforkey", "0" );
				Controls_Update();
				return (menu_out_sound);
	
			case '`':
				goto ignorekey;
		}
	}

	s_controls.changesmade = qtrue;
	
	if (key != -1)
	{
		// remove from any other bind
		bindptr = g_bindings;
		for (i=0; ;i++,bindptr++)
		{
			if (!bindptr->label)	
				break;

			if (bindptr->bind2 == key)
				bindptr->bind2 = -1;

			if (bindptr->bind1 == key)
			{
				bindptr->bind1 = bindptr->bind2;	
				bindptr->bind2 = -1;
			}
		}
	}

	// assign key to local store
	id      = ((menucommon_s*)(s_controls.menu.items[s_controls.menu.cursor]))->id;
	bindptr = g_bindings;
	for (i=0; ;i++,bindptr++)
	{
		if (!bindptr->label)	
			break;
		
		if (bindptr->id == id)
		{
			found = qtrue;
			if (key == -1)
			{
				if( bindptr->bind1 != -1 ) {
					trap_Key_SetBinding( bindptr->bind1, "" );
					bindptr->bind1 = -1;
				}
				if( bindptr->bind2 != -1 ) {
					trap_Key_SetBinding( bindptr->bind2, "" );
					bindptr->bind2 = -1;
				}
			}
			else if (bindptr->bind1 == -1) {
				bindptr->bind1 = key;
			}
			else if (bindptr->bind1 != key && bindptr->bind2 == -1) {
				bindptr->bind2 = key;
			}
			else
			{
				trap_Key_SetBinding( bindptr->bind1, "" );
				trap_Key_SetBinding( bindptr->bind2, "" );
				bindptr->bind1 = key;
				bindptr->bind2 = -1;
			}						
			break;
		}
	}				
		
	s_controls.waitingforkey = qfalse;
	trap_Cvar_Set( "ui_waitingforkey", "0" );

	if (found)
	{	
		Controls_Update();
		return (menu_out_sound);
	}

ignorekey:
	return Menu_DefaultKey( &s_controls.menu, key );
}

/*
=================
Controls_ResetDefaults_Action
=================
*/
static void Controls_ResetDefaults_Action( qboolean result ) {
	if( !result ) {
		return;
	}

	// Keep pending keyboard edits and leave the settings sliders alone.
	if ( s_controls.changesmade ) {
		Controls_SetBindings();
	}
	trap_Cmd_ExecuteText( EXEC_NOW, resetAll ? "nx_padbinds all\n" : "nx_padbinds reset\n" );
	Controls_GetBindings();
	Controls_Update();
}

/*
=================
Controls_ResetDefaults_Draw
=================
*/
static void Controls_ResetDefaults_Draw( void ) {
	UI_DrawProportionalString( SCREEN_WIDTH/2, 386 + PROP_HEIGHT * 0, resetAll ? "Keyboard, mouse and controller" : "Controller only", UI_CENTER|UI_SMALLFONT, color_yellow );
	UI_DrawProportionalString( SCREEN_WIDTH/2, 386 + PROP_HEIGHT * 1, "Other settings will be kept.", UI_CENTER|UI_SMALLFONT, color_yellow );
}

/*
=================
Controls_MenuEvent
=================
*/
static void Controls_MenuEvent( void* ptr, int event )
{
	switch (((menucommon_s*)ptr)->id)
	{
		case ID_MOVEMENT:
			if (event == QM_ACTIVATED)
			{
				s_controls.section = C_MOVEMENT; 
				Controls_Update();
			}
			break;

		case ID_GYROTAB:
			if (event == QM_ACTIVATED)
			{
				s_controls.section = C_GYRO;
				Controls_Update();
			}
			break;

		case ID_GYRO2TAB:
			if (event == QM_ACTIVATED)
			{
				s_controls.section = C_GYRO2;
				Controls_Update();
			}
			break;

		case ID_ASSISTTAB:
			if (event == QM_ACTIVATED)
			{
				s_controls.section = C_ASSIST;
				Controls_Update();
			}
			break;

		case ID_PRESET:
			if (event == QM_ACTIVATED)
			{
				s_controls.changesmade = qtrue;
				Controls_PresetToSliders( Controls_PresetNumber( s_controls.preset.curvalue ) );
			}
			break;

		case ID_SAVEPRESET:
			if (event == QM_ACTIVATED)
			{
				s_controls.changesmade = qtrue;
				Controls_PresetFromSliders( s_presetSaved );
				Controls_WritePreset( "in_gyromouse_saved", s_presetSaved );
				s_controls.preset.curvalue = PRESET_SAVED;
			}
			break;

		// changing any of the preset's sliders makes it a custom one
		case ID_TURNSENSYAW:
		case ID_TURNSENSPITCH:
		case ID_TURNSPEEDYAW:
		case ID_TURNSPEEDPITCH:
		case ID_INNERYAW:
		case ID_INNERPITCH:
		case ID_TURNZOOM:
			if (event == QM_ACTIVATED)
			{
				s_controls.changesmade = qtrue;
				s_controls.preset.curvalue = PRESET_CUSTOM;
				Controls_PresetFromSliders( s_presetCustom );
			}
			break;

		// let the level be felt as it is picked
		case ID_RUMBLE:
		case ID_RUMBLEFIRE:
		case ID_RUMBLEEXPLOSION:
		case ID_RUMBLEHIT:
			if (event == QM_ACTIVATED)
			{
				const char	*kind;
				int			id;

				id = ((menucommon_s*)ptr)->id;
				kind = id == ID_RUMBLEFIRE ? "fire" : id == ID_RUMBLEEXPLOSION ? "explosion"
					: id == ID_RUMBLEHIT ? "hit" : "damage";

				s_controls.changesmade = qtrue;
				trap_Cmd_ExecuteText( EXEC_APPEND, va( "rumblepreview %s %i\n", kind,
					(int)((menuslider_s*)ptr)->curvalue ) );
			}
			break;

		case ID_AIMSTYLE:
			if (event == QM_ACTIVATED)
			{
				s_controls.changesmade = qtrue;
				Controls_Update();
			}
			break;

		case ID_JOYCON:
			if (event == QM_ACTIVATED)
			{
				s_controls.section = C_JOYCON; 
				Controls_Update();
			}
			break;

		case ID_LOOKING:
			if (event == QM_ACTIVATED)
			{
				s_controls.section = C_LOOKING; 
				Controls_Update();
			}
			break;

		case ID_WEAPONS:
			if (event == QM_ACTIVATED)
			{
				s_controls.section = C_WEAPONS; 
				Controls_Update();
			}
			break;

		case ID_MISC:
			if (event == QM_ACTIVATED)
			{
				s_controls.section = C_MISC; 
				Controls_Update();
			}
			break;

		case ID_RESETALL:
		case ID_DEFAULTS:
			if (event == QM_ACTIVATED)
			{
				resetAll = ((menucommon_s *)ptr)->id == ID_RESETALL;
				UI_ConfirmMenu( resetAll ? "RESET ALL BINDS?" : "RESET CONTROLLER BINDS?", Controls_ResetDefaults_Draw, Controls_ResetDefaults_Action );
			}
			break;

		case ID_BACK:
			if (event == QM_ACTIVATED)
			{
				if (s_controls.changesmade)
					Controls_SetConfig();
				UI_PopMenu();
			}
			break;

		case ID_SAVEANDEXIT:
			if (event == QM_ACTIVATED)
			{
				Controls_SetConfig();
				UI_PopMenu();
			}
			break;

		case ID_EXIT:
			if (event == QM_ACTIVATED)
			{
				UI_PopMenu();
			}
			break;

		case ID_FREELOOK:
		case ID_MOUSESPEED:
		case ID_INVERTMOUSE:
		case ID_SMOOTHMOUSE:
		case ID_ALWAYSRUN:
		case ID_AUTOSWITCH:
		case ID_VOIP_TEAMONLY:
		case ID_JOYTHRESHOLD:
		case ID_GYROENABLE:
		case ID_STICKYAW:
		case ID_STICKPITCH:
		case ID_ZOOMSCALE:
		case ID_ZOOMPCT:
		case ID_FOV:
		case ID_GYROYAW:
		case ID_GYROPITCH:
		case ID_GYRODEADZONE:
		case ID_AIMMODE:
		case ID_AIMSTRENGTH:
		case ID_AIMRANGE:
		case ID_AIMANGLE:
		case ID_AIMSLOW:
		case ID_AIMFOLLOW:
		case ID_AIMBUBBLE:
		case ID_AIMINFO:
		case ID_POINTER:
		case ID_WIIAIM:
		case ID_CROSSAIM:
		case ID_TURNDOTS:
		case ID_SETTLE:
		case ID_GAPFILL:
		case ID_MOTIONINFO:
		case ID_GYROWHEEL:
		case ID_SHIFTDPAD:
		case ID_SHIFTFACE:
		case ID_SHIFTSHOULDER:
		case ID_SHIFTSIDE:
		case ID_SHIFTSTICK:
		case ID_TWISTLEFT:
		case ID_TWISTRIGHT:
		case ID_TWISTSENSLEFT:
		case ID_TWISTOFFSETLEFT:
		case ID_TWISTSENS:
		case ID_TWISTOFFSET:
			if (event == QM_ACTIVATED)
			{
				s_controls.changesmade = qtrue;
			}
			break;		
	}
}

/*
=================
Controls_ActionEvent
=================
*/
static void Controls_ActionEvent( void* ptr, int event )
{
	if (event == QM_LOSTFOCUS)
	{
		Controls_UpdateModel( ANIM_IDLE );
	}
	else if (event == QM_GOTFOCUS)
	{
		Controls_UpdateModel( g_bindings[((menucommon_s*)ptr)->id].anim );
	}
	else if ((event == QM_ACTIVATED) && !s_controls.waitingforkey)
	{
		s_controls.waitingforkey = 1;
		// the controller buttons stop doubling as enter, back and so on
		trap_Cvar_Set( "ui_waitingforkey", "1" );
		Controls_Update();
	}
}

/*
=================
Controls_InitModel
=================
*/
static void Controls_InitModel( void )
{
	memset( &s_controls.playerinfo, 0, sizeof(playerInfo_t) );

	UI_PlayerInfo_SetModel( &s_controls.playerinfo, UI_Cvar_VariableString( "model" ) );
	UI_PlayerInfo_SetHead( &s_controls.playerinfo, UI_Cvar_VariableString( "headmodel" ) );

	Controls_UpdateModel( ANIM_IDLE );
}

/*
=================
Controls_InitWeapons
=================
*/
static void Controls_InitWeapons( void ) {
	gitem_t *	item;

	for ( item = bg_itemlist + 1 ; item->classname ; item++ ) {
		if ( item->giType != IT_WEAPON ) {
			continue;
		}
		trap_R_RegisterModel( item->world_model[0] );
	}
}

static const char *controls_preset_names[] = {
	"gyro turn",
	"wii turn",
	"saved",
	"custom",
	0
};

static const char *controls_aimmode_names[] = {
	"off",
	"always",
	"zoomed only",
	0
};

static const char *controls_aimstyle_names[] = {
	"classic",
	"cod",
	0
};

static void Controls_AssistStatusBar( void *self )
{
	const char	*text;

	switch ( ((menucommon_s*)self)->id )
	{
		case ID_AIMSTYLE:		text = "Classic pulls your aim, CoD slows and follows"; break;
		case ID_AIMRANGE:		text = "How far away an enemy can be (server default max 1550)"; break;
		case ID_AIMSLOW:		text = "Slows the sticks on an enemy (server default max 50%)"; break;
		case ID_AIMFOLLOW:		text = "Follows enemies as you move a stick (server default max 60%)"; break;
		case ID_AIMBUBBLE:		text = "How near an enemy it starts (server default max 100%)"; break;
		case ID_AIMSTRENGTH:	text = "How hard your aim is pulled (server default max 50%)"; break;
		case ID_AIMANGLE:		text = "How far the pull reaches (server default max 15)"; break;
		case ID_AIMINFO:		text = "Shows what assist is doing during a match"; break;
		default:				text = "When aim assist is on"; break;
	}
	if ( s_controls.gyroenable.curvalue ) {
		text = "Aim assist is off while gyro aiming is on";
	}
	UI_DrawString(SCREEN_WIDTH * 0.50, SCREEN_HEIGHT * 0.76, text, UI_SMALLFONT|UI_CENTER, colorWhite );
	Controls_StatusBar( self );
}

static void Controls_MotionStatusBar( void *self )
{
	const char	*text;

	switch ( ((menucommon_s*)self)->id )
	{
		case ID_TURNDOTS:		text = "Wii-style turning: dots show how close you are to turning"; break;
		case ID_SETTLE:		text = "Wii-style turning: centers on you while held still"; break;
		case ID_GAPFILL:	text = "Puts back turning lost between samples"; break;
		case ID_ZOOMPCT:	text = "100% is the normal zoom, higher zooms in further"; break;
		case ID_PRESET:		text = "Changing a turn slider makes it custom"; break;
		case ID_SHIFTDPAD:	text = "While SHIFT is held, the D-pad has its own binds"; break;
		case ID_SHIFTFACE:	text = "While SHIFT is held, A/B/X/Y have their own binds"; break;
		case ID_SHIFTSHOULDER:	text = "While SHIFT is held, L/R/ZL/ZR can have a second bind"; break;
		case ID_SHIFTSIDE:	text = "While SHIFT is held, side SL/SR can have a second bind"; break;
		case ID_SHIFTSTICK:	text = "While SHIFT is held, stick clicks can have a second bind"; break;
		case ID_SAVEPRESET:	text = "Keeps these turn sliders as the saved preset"; break;
		default:			text = "Shows what the connection is losing during a match"; break;
	}
	UI_DrawString(SCREEN_WIDTH * 0.50, SCREEN_HEIGHT * 0.76, text, UI_SMALLFONT|UI_CENTER, colorWhite );
	Controls_StatusBar( self );
}

static void Controls_InitRadio( menuradiobutton_s *r, char *name, int id )
{
	r->generic.type      = MTYPE_RADIOBUTTON;
	r->generic.flags     = QMF_SMALLFONT;
	r->generic.x         = SCREEN_WIDTH/2;
	r->generic.name      = name;
	r->generic.id        = id;
	r->generic.callback  = Controls_MenuEvent;
	r->generic.statusbar = Controls_StatusBar;
}

static void Controls_InitSlider( menuslider_s *sl, char *name, int id, float min, float max, float step )
{
	sl->generic.type      = MTYPE_SLIDER;
	sl->generic.x         = SCREEN_WIDTH/2;
	sl->generic.flags     = QMF_SMALLFONT;
	sl->generic.name      = name;
	sl->generic.id        = id;
	sl->generic.callback  = Controls_MenuEvent;
	sl->generic.statusbar = Controls_StatusBar;
	sl->minvalue         = min;
	sl->maxvalue         = max;
	sl->step             = step;
}

static void Controls_InitAction( menuaction_s *a, int id )
{
	a->generic.type      = MTYPE_ACTION;
	a->generic.flags     = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_GRAYED|QMF_HIDDEN;
	a->generic.callback  = Controls_ActionEvent;
	a->generic.ownerdraw = Controls_DrawKeyBinding;
	a->generic.id        = id;
}

/*
=================
Controls_MenuInit
=================
*/
static void Controls_MenuInit( void )
{
	static char playername[32];

	// zero set all our globals
	memset( &s_controls, 0 ,sizeof(controls_t) );

	Controls_Cache();

	s_controls.menu.key        = Controls_MenuKey;
	s_controls.menu.wrapAround = qtrue;
	s_controls.menu.fullscreen = qtrue;

	s_controls.banner.generic.type	= MTYPE_BTEXT;
	s_controls.banner.generic.flags	= QMF_CENTER_JUSTIFY;
	s_controls.banner.generic.x		= 320;
	s_controls.banner.generic.y		= 16;
	s_controls.banner.string		= "CONTROLS";
	s_controls.banner.color			= color_white;
	s_controls.banner.style			= UI_CENTER;

	s_controls.framel.generic.type  = MTYPE_BITMAP;
	s_controls.framel.generic.name  = ART_FRAMEL;
	s_controls.framel.generic.flags = QMF_LEFT_JUSTIFY|QMF_INACTIVE;
	s_controls.framel.generic.x     = 0;
	s_controls.framel.generic.y     = 78;
	s_controls.framel.width  	    = 256;
	s_controls.framel.height  	    = 329;

	s_controls.framer.generic.type  = MTYPE_BITMAP;
	s_controls.framer.generic.name  = ART_FRAMER;
	s_controls.framer.generic.flags = QMF_LEFT_JUSTIFY|QMF_INACTIVE;
	s_controls.framer.generic.x     = 376;
	s_controls.framer.generic.y     = 76;
	s_controls.framer.width  	    = 256;
	s_controls.framer.height  	    = 334;

	s_controls.joycon.generic.type      = MTYPE_PTEXT;
	s_controls.joycon.generic.flags     = QMF_RIGHT_JUSTIFY|QMF_PULSEIFFOCUS;
	s_controls.joycon.generic.id	    = ID_JOYCON;
	s_controls.joycon.generic.callback	= Controls_MenuEvent;
	s_controls.joycon.generic.x	    = 152;
	s_controls.joycon.generic.y	    = TABS_Y + 0 * PROP_HEIGHT;
	s_controls.joycon.string			= "JOY-CON";
	s_controls.joycon.style			= UI_RIGHT;
	s_controls.joycon.color			= color_red;

	s_controls.gyrotab.generic.type     = MTYPE_PTEXT;
	s_controls.gyrotab.generic.flags    = QMF_RIGHT_JUSTIFY|QMF_PULSEIFFOCUS;
	s_controls.gyrotab.generic.id	    = ID_GYROTAB;
	s_controls.gyrotab.generic.callback	= Controls_MenuEvent;
	s_controls.gyrotab.generic.x	    = 152;
	s_controls.gyrotab.generic.y	    = TABS_Y + 1 * PROP_HEIGHT;
	s_controls.gyrotab.string			= "GYRO";
	s_controls.gyrotab.style			= UI_RIGHT;
	s_controls.gyrotab.color			= color_red;

	s_controls.gyro2tab.generic.type     = MTYPE_PTEXT;
	s_controls.gyro2tab.generic.flags    = QMF_RIGHT_JUSTIFY|QMF_PULSEIFFOCUS;
	s_controls.gyro2tab.generic.id	    = ID_GYRO2TAB;
	s_controls.gyro2tab.generic.callback	= Controls_MenuEvent;
	s_controls.gyro2tab.generic.x	    = 152;
	s_controls.gyro2tab.generic.y	    = TABS_Y + 2 * PROP_HEIGHT;
	s_controls.gyro2tab.string			= "GYRO 2";
	s_controls.gyro2tab.style			= UI_RIGHT;
	s_controls.gyro2tab.color			= color_red;

	s_controls.assisttab.generic.type     = MTYPE_PTEXT;
	s_controls.assisttab.generic.flags    = QMF_RIGHT_JUSTIFY|QMF_PULSEIFFOCUS;
	s_controls.assisttab.generic.id	    = ID_ASSISTTAB;
	s_controls.assisttab.generic.callback	= Controls_MenuEvent;
	s_controls.assisttab.generic.x	    = 152;
	s_controls.assisttab.generic.y	    = TABS_Y + 3 * PROP_HEIGHT;
	s_controls.assisttab.string			= "ASSIST";
	s_controls.assisttab.style			= UI_RIGHT;
	s_controls.assisttab.color			= color_red;

	g_tabs[C_MOVEMENT] = &s_controls.movement;
	g_tabs[C_LOOKING]  = &s_controls.looking;
	g_tabs[C_WEAPONS]  = &s_controls.weapons;
	g_tabs[C_MISC]     = &s_controls.misc;
	g_tabs[C_JOYCON]   = &s_controls.joycon;
	g_tabs[C_GYRO]     = &s_controls.gyrotab;
	g_tabs[C_GYRO2]    = &s_controls.gyro2tab;
	g_tabs[C_ASSIST]   = &s_controls.assisttab;

	s_controls.looking.generic.type     = MTYPE_PTEXT;
	s_controls.looking.generic.flags    = QMF_RIGHT_JUSTIFY|QMF_PULSEIFFOCUS;
	s_controls.looking.generic.id	    = ID_LOOKING;
	s_controls.looking.generic.callback	= Controls_MenuEvent;
	s_controls.looking.generic.x	    = 152;
	s_controls.looking.generic.y	    = TABS_Y + 4 * PROP_HEIGHT;
	s_controls.looking.string			= "LOOK";
	s_controls.looking.style			= UI_RIGHT;
	s_controls.looking.color			= color_red;

	s_controls.movement.generic.type     = MTYPE_PTEXT;
	s_controls.movement.generic.flags    = QMF_RIGHT_JUSTIFY|QMF_PULSEIFFOCUS;
	s_controls.movement.generic.id	     = ID_MOVEMENT;
	s_controls.movement.generic.callback = Controls_MenuEvent;
	s_controls.movement.generic.x	     = 152;
	s_controls.movement.generic.y	     = TABS_Y + 5 * PROP_HEIGHT;
	s_controls.movement.string			= "MOVE";
	s_controls.movement.style			= UI_RIGHT;
	s_controls.movement.color			= color_red;

	s_controls.weapons.generic.type	    = MTYPE_PTEXT;
	s_controls.weapons.generic.flags    = QMF_RIGHT_JUSTIFY|QMF_PULSEIFFOCUS;
	s_controls.weapons.generic.id	    = ID_WEAPONS;
	s_controls.weapons.generic.callback	= Controls_MenuEvent;
	s_controls.weapons.generic.x	    = 152;
	s_controls.weapons.generic.y	    = TABS_Y + 6 * PROP_HEIGHT;
	s_controls.weapons.string			= "SHOOT";
	s_controls.weapons.style			= UI_RIGHT;
	s_controls.weapons.color			= color_red;

	s_controls.misc.generic.type	 = MTYPE_PTEXT;
	s_controls.misc.generic.flags    = QMF_RIGHT_JUSTIFY|QMF_PULSEIFFOCUS;
	s_controls.misc.generic.id	     = ID_MISC;
	s_controls.misc.generic.callback = Controls_MenuEvent;
	s_controls.misc.generic.x		 = 152;
	s_controls.misc.generic.y		 = TABS_Y + 7 * PROP_HEIGHT;
	s_controls.misc.string			= "MISC";
	s_controls.misc.style			= UI_RIGHT;
	s_controls.misc.color			= color_red;

	s_controls.back.generic.type	 = MTYPE_BITMAP;
	s_controls.back.generic.name     = ART_BACK0;
	s_controls.back.generic.flags    = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS;
	s_controls.back.generic.x		 = 0;
	s_controls.back.generic.y		 = 480-64;
	s_controls.back.generic.id	     = ID_BACK;
	s_controls.back.generic.callback = Controls_MenuEvent;
	s_controls.back.width  		     = 128;
	s_controls.back.height  		 = 64;
	s_controls.back.focuspic         = ART_BACK1;

	s_controls.player.generic.type      = MTYPE_BITMAP;
	s_controls.player.generic.flags     = QMF_INACTIVE;
	s_controls.player.generic.ownerdraw = Controls_DrawPlayer;
	s_controls.player.generic.x	        = 400;
	s_controls.player.generic.y	        = -40;
	s_controls.player.width	            = 32*10;
	s_controls.player.height            = 56*10;

	s_controls.walkforward.generic.type	     = MTYPE_ACTION;
	s_controls.walkforward.generic.flags     = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_GRAYED|QMF_HIDDEN;
	s_controls.walkforward.generic.callback  = Controls_ActionEvent;
	s_controls.walkforward.generic.ownerdraw = Controls_DrawKeyBinding;
	s_controls.walkforward.generic.id 	     = ID_FORWARD;

	s_controls.backpedal.generic.type	   = MTYPE_ACTION;
	s_controls.backpedal.generic.flags     = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_GRAYED|QMF_HIDDEN;
	s_controls.backpedal.generic.callback  = Controls_ActionEvent;
	s_controls.backpedal.generic.ownerdraw = Controls_DrawKeyBinding;
	s_controls.backpedal.generic.id 	   = ID_BACKPEDAL;

	s_controls.stepleft.generic.type	  = MTYPE_ACTION;
	s_controls.stepleft.generic.flags     = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_GRAYED|QMF_HIDDEN;
	s_controls.stepleft.generic.callback  = Controls_ActionEvent;
	s_controls.stepleft.generic.ownerdraw = Controls_DrawKeyBinding;
	s_controls.stepleft.generic.id 		  = ID_MOVELEFT;

	s_controls.stepright.generic.type	   = MTYPE_ACTION;
	s_controls.stepright.generic.flags     = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_GRAYED|QMF_HIDDEN;
	s_controls.stepright.generic.callback  = Controls_ActionEvent;
	s_controls.stepright.generic.ownerdraw = Controls_DrawKeyBinding;
	s_controls.stepright.generic.id        = ID_MOVERIGHT;

	s_controls.moveup.generic.type	    = MTYPE_ACTION;
	s_controls.moveup.generic.flags     = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_GRAYED|QMF_HIDDEN;
	s_controls.moveup.generic.callback  = Controls_ActionEvent;
	s_controls.moveup.generic.ownerdraw = Controls_DrawKeyBinding;
	s_controls.moveup.generic.id        = ID_MOVEUP;

	s_controls.movedown.generic.type	  = MTYPE_ACTION;
	s_controls.movedown.generic.flags     = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_GRAYED|QMF_HIDDEN;
	s_controls.movedown.generic.callback  = Controls_ActionEvent;
	s_controls.movedown.generic.ownerdraw = Controls_DrawKeyBinding;
	s_controls.movedown.generic.id        = ID_MOVEDOWN;

	s_controls.turnleft.generic.type	  = MTYPE_ACTION;
	s_controls.turnleft.generic.flags     = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_GRAYED|QMF_HIDDEN;
	s_controls.turnleft.generic.callback  = Controls_ActionEvent;
	s_controls.turnleft.generic.ownerdraw = Controls_DrawKeyBinding;
	s_controls.turnleft.generic.id        = ID_LEFT;

	s_controls.turnright.generic.type	   = MTYPE_ACTION;
	s_controls.turnright.generic.flags     = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_GRAYED|QMF_HIDDEN;
	s_controls.turnright.generic.callback  = Controls_ActionEvent;
	s_controls.turnright.generic.ownerdraw = Controls_DrawKeyBinding;
	s_controls.turnright.generic.id        = ID_RIGHT;

	s_controls.sidestep.generic.type	  = MTYPE_ACTION;
	s_controls.sidestep.generic.flags     = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_GRAYED|QMF_HIDDEN;
	s_controls.sidestep.generic.callback  = Controls_ActionEvent;
	s_controls.sidestep.generic.ownerdraw = Controls_DrawKeyBinding;
	s_controls.sidestep.generic.id        = ID_STRAFE;

	s_controls.run.generic.type	     = MTYPE_ACTION;
	s_controls.run.generic.flags     = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_GRAYED|QMF_HIDDEN;
	s_controls.run.generic.callback  = Controls_ActionEvent;
	s_controls.run.generic.ownerdraw = Controls_DrawKeyBinding;
	s_controls.run.generic.id        = ID_SPEED;

	s_controls.chainsaw.generic.type	  = MTYPE_ACTION;
	s_controls.chainsaw.generic.flags     = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_GRAYED|QMF_HIDDEN;
	s_controls.chainsaw.generic.callback  = Controls_ActionEvent;
	s_controls.chainsaw.generic.ownerdraw = Controls_DrawKeyBinding;
	s_controls.chainsaw.generic.id        = ID_WEAPON1;

	s_controls.machinegun.generic.type	    = MTYPE_ACTION;
	s_controls.machinegun.generic.flags     = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_GRAYED|QMF_HIDDEN;
	s_controls.machinegun.generic.callback  = Controls_ActionEvent;
	s_controls.machinegun.generic.ownerdraw = Controls_DrawKeyBinding;
	s_controls.machinegun.generic.id        = ID_WEAPON2;

	s_controls.shotgun.generic.type	     = MTYPE_ACTION;
	s_controls.shotgun.generic.flags     = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_GRAYED|QMF_HIDDEN;
	s_controls.shotgun.generic.callback  = Controls_ActionEvent;
	s_controls.shotgun.generic.ownerdraw = Controls_DrawKeyBinding;
	s_controls.shotgun.generic.id        = ID_WEAPON3;

	s_controls.grenadelauncher.generic.type	     = MTYPE_ACTION;
	s_controls.grenadelauncher.generic.flags     = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_GRAYED|QMF_HIDDEN;
	s_controls.grenadelauncher.generic.callback  = Controls_ActionEvent;
	s_controls.grenadelauncher.generic.ownerdraw = Controls_DrawKeyBinding;
	s_controls.grenadelauncher.generic.id        = ID_WEAPON4;

	s_controls.rocketlauncher.generic.type	    = MTYPE_ACTION;
	s_controls.rocketlauncher.generic.flags     = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_GRAYED|QMF_HIDDEN;
	s_controls.rocketlauncher.generic.callback  = Controls_ActionEvent;
	s_controls.rocketlauncher.generic.ownerdraw = Controls_DrawKeyBinding;
	s_controls.rocketlauncher.generic.id        = ID_WEAPON5;

	s_controls.lightning.generic.type	   = MTYPE_ACTION;
	s_controls.lightning.generic.flags     = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_GRAYED|QMF_HIDDEN;
	s_controls.lightning.generic.callback  = Controls_ActionEvent;
	s_controls.lightning.generic.ownerdraw = Controls_DrawKeyBinding;
	s_controls.lightning.generic.id        = ID_WEAPON6;

	s_controls.railgun.generic.type	     = MTYPE_ACTION;
	s_controls.railgun.generic.flags     = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_GRAYED|QMF_HIDDEN;
	s_controls.railgun.generic.callback  = Controls_ActionEvent;
	s_controls.railgun.generic.ownerdraw = Controls_DrawKeyBinding;
	s_controls.railgun.generic.id        = ID_WEAPON7;

	s_controls.plasma.generic.type	    = MTYPE_ACTION;
	s_controls.plasma.generic.flags     = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_GRAYED|QMF_HIDDEN;
	s_controls.plasma.generic.callback  = Controls_ActionEvent;
	s_controls.plasma.generic.ownerdraw = Controls_DrawKeyBinding;
	s_controls.plasma.generic.id        = ID_WEAPON8;

	s_controls.bfg.generic.type	     = MTYPE_ACTION;
	s_controls.bfg.generic.flags     = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_GRAYED|QMF_HIDDEN;
	s_controls.bfg.generic.callback  = Controls_ActionEvent;
	s_controls.bfg.generic.ownerdraw = Controls_DrawKeyBinding;
	s_controls.bfg.generic.id        = ID_WEAPON9;

        s_controls.grapple.generic.type	     = MTYPE_ACTION;
	s_controls.grapple.generic.flags     = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_GRAYED|QMF_HIDDEN;
	s_controls.grapple.generic.callback  = Controls_ActionEvent;
	s_controls.grapple.generic.ownerdraw = Controls_DrawKeyBinding;
	s_controls.grapple.generic.id        = ID_WEAPON10;
        
        s_controls.nailgun.generic.type	     = MTYPE_ACTION;
	s_controls.nailgun.generic.flags     = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_GRAYED|QMF_HIDDEN;
	s_controls.nailgun.generic.callback  = Controls_ActionEvent;
	s_controls.nailgun.generic.ownerdraw = Controls_DrawKeyBinding;
	s_controls.nailgun.generic.id        = ID_WEAPON11;
        
        s_controls.proxmine.generic.type	     = MTYPE_ACTION;
	s_controls.proxmine.generic.flags     = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_GRAYED|QMF_HIDDEN;
	s_controls.proxmine.generic.callback  = Controls_ActionEvent;
	s_controls.proxmine.generic.ownerdraw = Controls_DrawKeyBinding;
	s_controls.proxmine.generic.id        = ID_WEAPON12;
        
        s_controls.chaingun.generic.type	     = MTYPE_ACTION;
	s_controls.chaingun.generic.flags     = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_GRAYED|QMF_HIDDEN;
	s_controls.chaingun.generic.callback  = Controls_ActionEvent;
	s_controls.chaingun.generic.ownerdraw = Controls_DrawKeyBinding;
	s_controls.chaingun.generic.id        = ID_WEAPON13;

	s_controls.attack.generic.type	    = MTYPE_ACTION;
	s_controls.attack.generic.flags     = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_GRAYED|QMF_HIDDEN;
	s_controls.attack.generic.callback  = Controls_ActionEvent;
	s_controls.attack.generic.ownerdraw = Controls_DrawKeyBinding;
	s_controls.attack.generic.id        = ID_ATTACK;

	s_controls.prevweapon.generic.type	    = MTYPE_ACTION;
	s_controls.prevweapon.generic.flags     = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_GRAYED|QMF_HIDDEN;
	s_controls.prevweapon.generic.callback  = Controls_ActionEvent;
	s_controls.prevweapon.generic.ownerdraw = Controls_DrawKeyBinding;
	s_controls.prevweapon.generic.id        = ID_WEAPPREV;

	s_controls.nextweapon.generic.type	    = MTYPE_ACTION;
	s_controls.nextweapon.generic.flags     = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_GRAYED|QMF_HIDDEN;
	s_controls.nextweapon.generic.callback  = Controls_ActionEvent;
	s_controls.nextweapon.generic.ownerdraw = Controls_DrawKeyBinding;
	s_controls.nextweapon.generic.id        = ID_WEAPNEXT;

	s_controls.lookup.generic.type	    = MTYPE_ACTION;
	s_controls.lookup.generic.flags     = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_GRAYED|QMF_HIDDEN;
	s_controls.lookup.generic.callback  = Controls_ActionEvent;
	s_controls.lookup.generic.ownerdraw = Controls_DrawKeyBinding;
	s_controls.lookup.generic.id        = ID_LOOKUP;

	s_controls.lookdown.generic.type	  = MTYPE_ACTION;
	s_controls.lookdown.generic.flags     = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_GRAYED|QMF_HIDDEN;
	s_controls.lookdown.generic.callback  = Controls_ActionEvent;
	s_controls.lookdown.generic.ownerdraw = Controls_DrawKeyBinding;
	s_controls.lookdown.generic.id        = ID_LOOKDOWN;

	s_controls.mouselook.generic.type	   = MTYPE_ACTION;
	s_controls.mouselook.generic.flags     = QMF_LEFT_JUSTIFY|QMF_HIGHLIGHT_IF_FOCUS|QMF_GRAYED|QMF_HIDDEN;
	s_controls.mouselook.generic.callback  = Controls_ActionEvent;
	s_controls.mouselook.generic.ownerdraw = Controls_DrawKeyBinding;
	s_controls.mouselook.generic.id        = ID_MOUSELOOK;

	s_controls.freelook.generic.type		= MTYPE_RADIOBUTTON;
	s_controls.freelook.generic.flags		= QMF_SMALLFONT;
	s_controls.freelook.generic.x			= SCREEN_WIDTH/2;
	s_controls.freelook.generic.name		= "free look";
	s_controls.freelook.generic.id			= ID_FREELOOK;
	s_controls.freelook.generic.callback	= Controls_MenuEvent;
	s_controls.freelook.generic.statusbar	= Controls_StatusBar;

	s_controls.centerview.generic.type	    = MTYPE_ACTION;
	s_controls.centerview.generic.flags     = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_GRAYED|QMF_HIDDEN;
	s_controls.centerview.generic.callback  = Controls_ActionEvent;
	s_controls.centerview.generic.ownerdraw = Controls_DrawKeyBinding;
	s_controls.centerview.generic.id        = ID_CENTERVIEW;

	s_controls.zoomview.generic.type	  = MTYPE_ACTION;
	s_controls.zoomview.generic.flags     = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_GRAYED|QMF_HIDDEN;
	s_controls.zoomview.generic.callback  = Controls_ActionEvent;
	s_controls.zoomview.generic.ownerdraw = Controls_DrawKeyBinding;
	s_controls.zoomview.generic.id        = ID_ZOOMVIEW;

	s_controls.useitem.generic.type	     = MTYPE_ACTION;
	s_controls.useitem.generic.flags     = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_GRAYED|QMF_HIDDEN;
	s_controls.useitem.generic.callback  = Controls_ActionEvent;
	s_controls.useitem.generic.ownerdraw = Controls_DrawKeyBinding;
	s_controls.useitem.generic.id        = ID_USEITEM;

	s_controls.showscores.generic.type	    = MTYPE_ACTION;
	s_controls.showscores.generic.flags     = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_GRAYED|QMF_HIDDEN;
	s_controls.showscores.generic.callback  = Controls_ActionEvent;
	s_controls.showscores.generic.ownerdraw = Controls_DrawKeyBinding;
	s_controls.showscores.generic.id        = ID_SHOWSCORES;

	s_controls.invertmouse.generic.type      = MTYPE_RADIOBUTTON;
	s_controls.invertmouse.generic.flags	 = QMF_SMALLFONT;
	s_controls.invertmouse.generic.x	     = SCREEN_WIDTH/2;
	s_controls.invertmouse.generic.name	     = "invert mouse";
	s_controls.invertmouse.generic.id        = ID_INVERTMOUSE;
	s_controls.invertmouse.generic.callback  = Controls_MenuEvent;
	s_controls.invertmouse.generic.statusbar = Controls_StatusBar;

	s_controls.smoothmouse.generic.type      = MTYPE_RADIOBUTTON;
	s_controls.smoothmouse.generic.flags	 = QMF_SMALLFONT;
	s_controls.smoothmouse.generic.x	     = SCREEN_WIDTH/2;
	s_controls.smoothmouse.generic.name	     = "smooth mouse";
	s_controls.smoothmouse.generic.id        = ID_SMOOTHMOUSE;
	s_controls.smoothmouse.generic.callback  = Controls_MenuEvent;
	s_controls.smoothmouse.generic.statusbar = Controls_StatusBar;

	s_controls.alwaysrun.generic.type      = MTYPE_RADIOBUTTON;
	s_controls.alwaysrun.generic.flags	   = QMF_SMALLFONT;
	s_controls.alwaysrun.generic.x	       = SCREEN_WIDTH/2;
	s_controls.alwaysrun.generic.name	   = "always run";
	s_controls.alwaysrun.generic.id        = ID_ALWAYSRUN;
	s_controls.alwaysrun.generic.callback  = Controls_MenuEvent;
	s_controls.alwaysrun.generic.statusbar = Controls_StatusBar;

	s_controls.autoswitch.generic.type      = MTYPE_SPINCONTROL;
	s_controls.autoswitch.generic.flags	    = QMF_SMALLFONT;
	s_controls.autoswitch.generic.x	        = SCREEN_WIDTH/2;
	s_controls.autoswitch.generic.name	    = "autoswitch weapons";
	s_controls.autoswitch.generic.id        = ID_AUTOSWITCH;
	s_controls.autoswitch.generic.callback  = Controls_MenuEvent;
	s_controls.autoswitch.generic.statusbar = Controls_StatusBar;
        s_controls.autoswitch.itemnames = autoswitch_items;

	s_controls.sensitivity.generic.type	     = MTYPE_SLIDER;
	s_controls.sensitivity.generic.x		 = SCREEN_WIDTH/2;
	s_controls.sensitivity.generic.flags	 = QMF_SMALLFONT;
	s_controls.sensitivity.generic.name	     = "mouse speed";
	s_controls.sensitivity.generic.id 	     = ID_MOUSESPEED;
	s_controls.sensitivity.generic.callback  = Controls_MenuEvent;
	s_controls.sensitivity.minvalue		     = 2;
	s_controls.sensitivity.maxvalue		     = 30;
	s_controls.sensitivity.generic.statusbar = Controls_StatusBar;

	s_controls.gesture.generic.type	     = MTYPE_ACTION;
	s_controls.gesture.generic.flags     = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_GRAYED|QMF_HIDDEN;
	s_controls.gesture.generic.callback  = Controls_ActionEvent;
	s_controls.gesture.generic.ownerdraw = Controls_DrawKeyBinding;
	s_controls.gesture.generic.id        = ID_GESTURE;

	s_controls.chat.generic.type	  = MTYPE_ACTION;
	s_controls.chat.generic.flags     = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_GRAYED|QMF_HIDDEN;
	s_controls.chat.generic.callback  = Controls_ActionEvent;
	s_controls.chat.generic.ownerdraw = Controls_DrawKeyBinding;
	s_controls.chat.generic.id        = ID_CHAT;

	s_controls.chat2.generic.type	   = MTYPE_ACTION;
	s_controls.chat2.generic.flags     = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_GRAYED|QMF_HIDDEN;
	s_controls.chat2.generic.callback  = Controls_ActionEvent;
	s_controls.chat2.generic.ownerdraw = Controls_DrawKeyBinding;
	s_controls.chat2.generic.id        = ID_CHAT2;

	s_controls.chat3.generic.type	   = MTYPE_ACTION;
	s_controls.chat3.generic.flags     = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_GRAYED|QMF_HIDDEN;
	s_controls.chat3.generic.callback  = Controls_ActionEvent;
	s_controls.chat3.generic.ownerdraw = Controls_DrawKeyBinding;
	s_controls.chat3.generic.id        = ID_CHAT3;

	s_controls.chat4.generic.type	   = MTYPE_ACTION;
	s_controls.chat4.generic.flags     = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_GRAYED|QMF_HIDDEN;
	s_controls.chat4.generic.callback  = Controls_ActionEvent;
	s_controls.chat4.generic.ownerdraw = Controls_DrawKeyBinding;
	s_controls.chat4.generic.id        = ID_CHAT4;
        
        s_controls.voip_talk.generic.type	   = MTYPE_ACTION;
	s_controls.voip_talk.generic.flags     = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_GRAYED|QMF_HIDDEN;
	s_controls.voip_talk.generic.callback  = Controls_ActionEvent;
	s_controls.voip_talk.generic.ownerdraw = Controls_DrawKeyBinding;
	s_controls.voip_talk.generic.id        = ID_VOIP_TALK;

        s_controls.voip_teamonly.generic.type      = MTYPE_RADIOBUTTON;
	s_controls.voip_teamonly.generic.flags	    = QMF_SMALLFONT;
	s_controls.voip_teamonly.generic.x	        = SCREEN_WIDTH/2;
	s_controls.voip_teamonly.generic.name	    = "teamonly voicechat";
	s_controls.voip_teamonly.generic.id        = ID_VOIP_TEAMONLY;
	s_controls.voip_teamonly.generic.callback  = Controls_MenuEvent;
	s_controls.voip_teamonly.generic.statusbar = Controls_StatusBar;

	Controls_InitSlider( &s_controls.joythreshold, "stick deadzone %", ID_JOYTHRESHOLD, 5, 75, 1 );
	Controls_InitSlider( &s_controls.stickyaw, "stick yaw speed", ID_STICKYAW, 1, 40, 1 );
	Controls_InitSlider( &s_controls.stickpitch, "stick pitch speed", ID_STICKPITCH, 1, 40, 1 );
	Controls_InitSlider( &s_controls.zoomscale, "zoom look scale %", ID_ZOOMSCALE, 0, 100, 5 );
	Controls_InitSlider( &s_controls.zoompct, "zoom %", ID_ZOOMPCT, ZOOM_PCT_MIN, ZOOM_PCT_MAX, 5 );
	s_controls.zoompct.generic.statusbar = Controls_MotionStatusBar;
	Controls_InitSlider( &s_controls.fov, "field of view", ID_FOV, 60, 130, 1 );

	Controls_InitRadio( &s_controls.gyroenable, "gyro aiming", ID_GYROENABLE );
	Controls_InitSlider( &s_controls.gyroyaw, "gyro yaw speed", ID_GYROYAW, 1, 60, 1 );
	Controls_InitSlider( &s_controls.gyropitch, "gyro pitch speed", ID_GYROPITCH, 1, 60, 1 );
	Controls_InitSlider( &s_controls.gyrodeadzone, "gyro deadzone", ID_GYRODEADZONE, 0, 30, 1 );

	s_controls.aimmode.generic.type      = MTYPE_SPINCONTROL;
	s_controls.aimmode.generic.flags     = QMF_SMALLFONT;
	s_controls.aimmode.generic.x         = SCREEN_WIDTH/2;
	s_controls.aimmode.generic.name      = "aim assist";
	s_controls.aimmode.generic.id        = ID_AIMMODE;
	s_controls.aimmode.generic.callback  = Controls_MenuEvent;
	s_controls.aimmode.itemnames         = controls_aimmode_names;
	Controls_InitSlider( &s_controls.aimstrength, "pull strength %", ID_AIMSTRENGTH, 0, 100, 5 );
	Controls_InitSlider( &s_controls.aimrange, "assist range", ID_AIMRANGE, 150, 4000, 50 );
	Controls_InitSlider( &s_controls.aimangle, "pull cone (deg)", ID_AIMANGLE, 1, 45, 1 );

	s_controls.aimstyle.generic.type      = MTYPE_SPINCONTROL;
	s_controls.aimstyle.generic.flags     = QMF_SMALLFONT;
	s_controls.aimstyle.generic.x         = SCREEN_WIDTH/2;
	s_controls.aimstyle.generic.name      = "assist style";
	s_controls.aimstyle.generic.id        = ID_AIMSTYLE;
	s_controls.aimstyle.generic.callback  = Controls_MenuEvent;
	s_controls.aimstyle.itemnames         = controls_aimstyle_names;
	Controls_InitSlider( &s_controls.aimslow, "slowdown %", ID_AIMSLOW, 0, 90, 5 );
	Controls_InitSlider( &s_controls.aimfollow, "rotation follow %", ID_AIMFOLLOW, 0, 100, 5 );
	Controls_InitSlider( &s_controls.aimbubble, "bubble size %", ID_AIMBUBBLE, 50, 200, 10 );
	Controls_InitRadio( &s_controls.aiminfo, "show assist info", ID_AIMINFO );

	// these say what each one does, and why it may not be doing it
	s_controls.aimmode.generic.statusbar     = Controls_AssistStatusBar;
	s_controls.aimstyle.generic.statusbar    = Controls_AssistStatusBar;
	s_controls.aimrange.generic.statusbar    = Controls_AssistStatusBar;
	s_controls.aimslow.generic.statusbar     = Controls_AssistStatusBar;
	s_controls.aimfollow.generic.statusbar   = Controls_AssistStatusBar;
	s_controls.aimbubble.generic.statusbar   = Controls_AssistStatusBar;
	s_controls.aimstrength.generic.statusbar = Controls_AssistStatusBar;
	s_controls.aimangle.generic.statusbar    = Controls_AssistStatusBar;
	s_controls.aiminfo.generic.statusbar     = Controls_AssistStatusBar;

	Controls_InitSlider( &s_controls.rumble, "damage rumble %", ID_RUMBLE, 0, 100, 10 );
	Controls_InitSlider( &s_controls.rumblefire, "fire rumble %", ID_RUMBLEFIRE, 0, 100, 10 );
	Controls_InitSlider( &s_controls.rumbleexplosion, "explosion rumble %", ID_RUMBLEEXPLOSION, 0, 100, 10 );
	Controls_InitSlider( &s_controls.rumblehit, "hit rumble %", ID_RUMBLEHIT, 0, 100, 10 );
	s_controls.preset.generic.type      = MTYPE_SPINCONTROL;
	s_controls.preset.generic.flags     = QMF_SMALLFONT;
	s_controls.preset.generic.x         = SCREEN_WIDTH/2;
	s_controls.preset.generic.name      = "preset";
	s_controls.preset.generic.id        = ID_PRESET;
	s_controls.preset.generic.callback  = Controls_MenuEvent;
	s_controls.preset.itemnames         = controls_preset_names;
	s_controls.preset.generic.statusbar = Controls_MotionStatusBar;
	s_controls.resetpad.generic.type = MTYPE_ACTION;
	s_controls.resetpad.generic.flags = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_GRAYED|QMF_HIDDEN;
	s_controls.resetpad.generic.callback = Controls_MenuEvent;
	s_controls.resetpad.generic.ownerdraw = Controls_DrawAction;
	s_controls.resetpad.generic.id = ID_DEFAULTS;
	s_controls.resetall = s_controls.resetpad;
	s_controls.resetall.generic.id = ID_RESETALL;

	s_controls.savepreset.generic.type      = MTYPE_ACTION;
	s_controls.savepreset.generic.flags     = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_GRAYED|QMF_HIDDEN;
	s_controls.savepreset.generic.callback  = Controls_MenuEvent;
	s_controls.savepreset.generic.ownerdraw = Controls_DrawAction;
	s_controls.savepreset.generic.statusbar = Controls_MotionStatusBar;
	s_controls.savepreset.generic.id        = ID_SAVEPRESET;
	Controls_InitRadio( &s_controls.pointer, "joy-con pointer", ID_POINTER );
	Controls_InitRadio( &s_controls.gyrowheel, "gyro weapon wheel", ID_GYROWHEEL );
	Controls_InitRadio( &s_controls.shiftdpad, "shift d-pad", ID_SHIFTDPAD );
	Controls_InitRadio( &s_controls.shiftface, "shift a/b/x/y", ID_SHIFTFACE );
	Controls_InitRadio( &s_controls.shiftshoulder, "shift l/r/zl/zr", ID_SHIFTSHOULDER );
	Controls_InitRadio( &s_controls.shiftside, "shift side buttons", ID_SHIFTSIDE );
	Controls_InitRadio( &s_controls.shiftstick, "shift stick clicks", ID_SHIFTSTICK );
	s_controls.shiftdpad.generic.statusbar  = Controls_MotionStatusBar;
	s_controls.shiftface.generic.statusbar  = Controls_MotionStatusBar;
	s_controls.shiftshoulder.generic.statusbar  = Controls_MotionStatusBar;
	s_controls.shiftside.generic.statusbar  = Controls_MotionStatusBar;
	s_controls.shiftstick.generic.statusbar  = Controls_MotionStatusBar;
	Controls_InitRadio( &s_controls.twistleft, "left twist turn", ID_TWISTLEFT );
	Controls_InitRadio( &s_controls.twistright, "right twist turn", ID_TWISTRIGHT );
	Controls_InitRadio( &s_controls.wiiaim, "wii-style turning", ID_WIIAIM );
	Controls_InitRadio( &s_controls.crossaim, "wii-style aiming", ID_CROSSAIM );
	Controls_InitSlider( &s_controls.turnsensyaw, "turn yaw sens %", ID_TURNSENSYAW, 40, 300, 10 );
	Controls_InitSlider( &s_controls.turnsenspitch, "turn pitch sens %", ID_TURNSENSPITCH, 40, 300, 10 );
	Controls_InitSlider( &s_controls.turnspeedyaw, "turn yaw speed", ID_TURNSPEEDYAW, 30, 600, 10 );
	Controls_InitSlider( &s_controls.turnspeedpitch, "turn pitch speed", ID_TURNSPEEDPITCH, 30, 600, 10 );
	Controls_InitSlider( &s_controls.inneryaw, "yaw dead zone %", ID_INNERYAW, 0, 90, 1 );
	Controls_InitSlider( &s_controls.innerpitch, "pitch dead zone %", ID_INNERPITCH, 0, 90, 1 );
	Controls_InitSlider( &s_controls.turnzoom, "zoom turn speed %", ID_TURNZOOM, 0, 100, 1 );
	Controls_InitRadio( &s_controls.turndots, "turn indicator", ID_TURNDOTS );
	s_controls.turndots.generic.statusbar     = Controls_MotionStatusBar;
	Controls_InitRadio( &s_controls.settle, "settle center", ID_SETTLE );
	Controls_InitRadio( &s_controls.gapfill, "fill motion gaps", ID_GAPFILL );
	Controls_InitRadio( &s_controls.motioninfo, "show motion info", ID_MOTIONINFO );
	s_controls.settle.generic.statusbar     = Controls_MotionStatusBar;
	s_controls.gapfill.generic.statusbar    = Controls_MotionStatusBar;
	s_controls.motioninfo.generic.statusbar = Controls_MotionStatusBar;
	Controls_InitSlider( &s_controls.twistsensleft, "left twist sens %", ID_TWISTSENSLEFT, 70, 200, 10 );
	Controls_InitSlider( &s_controls.twistoffsetleft, "left twist offset", ID_TWISTOFFSETLEFT, -45, 45, 1 );
	Controls_InitSlider( &s_controls.twistsens, "right twist sens %", ID_TWISTSENS, 70, 200, 10 );
	Controls_InitSlider( &s_controls.twistoffset, "right twist offset", ID_TWISTOFFSET, -45, 45, 1 );

	Controls_InitAction( &s_controls.togglegyro, ID_TOGGLEGYRO );
	Controls_InitAction( &s_controls.toggleaimassist, ID_TOGGLEAIMASSIST );
	Controls_InitAction( &s_controls.turn180, ID_TURN180 );
	Controls_InitAction( &s_controls.gyrorecenter, ID_GYRORECENTER );
	Controls_InitAction( &s_controls.centerboth, ID_CENTERBOTH );
	Controls_InitAction( &s_controls.weaponwheel, ID_WEAPONWHEEL );
	Controls_InitAction( &s_controls.commandwheel, ID_COMMANDWHEEL );
	Controls_InitAction( &s_controls.voip_toggle, ID_VOIP_TOGGLE );
	Controls_InitAction( &s_controls.voip_mute, ID_VOIP_MUTE );
	Controls_InitAction( &s_controls.lastweapon, ID_LASTWEAPON );
	Controls_InitAction( &s_controls.holdgyro, ID_HOLDGYRO );
	Controls_InitAction( &s_controls.padshift, ID_PADSHIFT );

	s_controls.name.generic.type	= MTYPE_PTEXT;
	s_controls.name.generic.flags	= QMF_CENTER_JUSTIFY|QMF_INACTIVE;
	s_controls.name.generic.x		= 320;
	s_controls.name.generic.y		= 440;
	s_controls.name.string			= playername;
	s_controls.name.style			= UI_CENTER;
	s_controls.name.color			= text_color_normal;

	Menu_AddItem( &s_controls.menu, &s_controls.banner );
	Menu_AddItem( &s_controls.menu, &s_controls.framel );
	Menu_AddItem( &s_controls.menu, &s_controls.framer );
	Menu_AddItem( &s_controls.menu, &s_controls.player );
	Menu_AddItem( &s_controls.menu, &s_controls.name );

	Menu_AddItem( &s_controls.menu, &s_controls.joycon );
	Menu_AddItem( &s_controls.menu, &s_controls.gyrotab );
	Menu_AddItem( &s_controls.menu, &s_controls.gyro2tab );
	Menu_AddItem( &s_controls.menu, &s_controls.assisttab );
	Menu_AddItem( &s_controls.menu, &s_controls.looking );
	Menu_AddItem( &s_controls.menu, &s_controls.movement );
	Menu_AddItem( &s_controls.menu, &s_controls.weapons );
	Menu_AddItem( &s_controls.menu, &s_controls.misc );

	Menu_AddItem( &s_controls.menu, &s_controls.sensitivity );
	Menu_AddItem( &s_controls.menu, &s_controls.smoothmouse );
	Menu_AddItem( &s_controls.menu, &s_controls.invertmouse );
	Menu_AddItem( &s_controls.menu, &s_controls.lookup );
	Menu_AddItem( &s_controls.menu, &s_controls.lookdown );
	Menu_AddItem( &s_controls.menu, &s_controls.mouselook );
	Menu_AddItem( &s_controls.menu, &s_controls.freelook );
	Menu_AddItem( &s_controls.menu, &s_controls.centerview );
	Menu_AddItem( &s_controls.menu, &s_controls.zoomview );
	Menu_AddItem( &s_controls.menu, &s_controls.zoompct );
	Menu_AddItem( &s_controls.menu, &s_controls.fov );
	Menu_AddItem( &s_controls.menu, &s_controls.joythreshold );
	Menu_AddItem( &s_controls.menu, &s_controls.stickyaw );
	Menu_AddItem( &s_controls.menu, &s_controls.stickpitch );
	Menu_AddItem( &s_controls.menu, &s_controls.zoomscale );
	Menu_AddItem( &s_controls.menu, &s_controls.aimmode );
	Menu_AddItem( &s_controls.menu, &s_controls.aimstrength );
	Menu_AddItem( &s_controls.menu, &s_controls.aimrange );
	Menu_AddItem( &s_controls.menu, &s_controls.aimangle );
	Menu_AddItem( &s_controls.menu, &s_controls.aimstyle );
	Menu_AddItem( &s_controls.menu, &s_controls.aimslow );
	Menu_AddItem( &s_controls.menu, &s_controls.aimfollow );
	Menu_AddItem( &s_controls.menu, &s_controls.aimbubble );
	Menu_AddItem( &s_controls.menu, &s_controls.aiminfo );
	Menu_AddItem( &s_controls.menu, &s_controls.rumble );
	Menu_AddItem( &s_controls.menu, &s_controls.rumblefire );
	Menu_AddItem( &s_controls.menu, &s_controls.rumbleexplosion );
	Menu_AddItem( &s_controls.menu, &s_controls.rumblehit );
	Menu_AddItem( &s_controls.menu, &s_controls.pointer );
	Menu_AddItem( &s_controls.menu, &s_controls.gyroenable );
	Menu_AddItem( &s_controls.menu, &s_controls.wiiaim );
	Menu_AddItem( &s_controls.menu, &s_controls.crossaim );
	Menu_AddItem( &s_controls.menu, &s_controls.turndots );
	Menu_AddItem( &s_controls.menu, &s_controls.preset );
	Menu_AddItem( &s_controls.menu, &s_controls.savepreset );
	Menu_AddItem( &s_controls.menu, &s_controls.resetall );
	Menu_AddItem( &s_controls.menu, &s_controls.resetpad );
	Menu_AddItem( &s_controls.menu, &s_controls.turnsensyaw );
	Menu_AddItem( &s_controls.menu, &s_controls.turnsenspitch );
	Menu_AddItem( &s_controls.menu, &s_controls.turnspeedyaw );
	Menu_AddItem( &s_controls.menu, &s_controls.turnspeedpitch );
	Menu_AddItem( &s_controls.menu, &s_controls.inneryaw );
	Menu_AddItem( &s_controls.menu, &s_controls.innerpitch );
	Menu_AddItem( &s_controls.menu, &s_controls.turnzoom );
	Menu_AddItem( &s_controls.menu, &s_controls.settle );
	Menu_AddItem( &s_controls.menu, &s_controls.gapfill );
	Menu_AddItem( &s_controls.menu, &s_controls.motioninfo );
	Menu_AddItem( &s_controls.menu, &s_controls.gyroyaw );
	Menu_AddItem( &s_controls.menu, &s_controls.gyropitch );
	Menu_AddItem( &s_controls.menu, &s_controls.gyrodeadzone );
	Menu_AddItem( &s_controls.menu, &s_controls.twistleft );
	Menu_AddItem( &s_controls.menu, &s_controls.twistright );
	Menu_AddItem( &s_controls.menu, &s_controls.twistsensleft );
	Menu_AddItem( &s_controls.menu, &s_controls.twistoffsetleft );
	Menu_AddItem( &s_controls.menu, &s_controls.twistsens );
	Menu_AddItem( &s_controls.menu, &s_controls.twistoffset );
	Menu_AddItem( &s_controls.menu, &s_controls.togglegyro );
	Menu_AddItem( &s_controls.menu, &s_controls.toggleaimassist );
	Menu_AddItem( &s_controls.menu, &s_controls.turn180 );
	Menu_AddItem( &s_controls.menu, &s_controls.gyrorecenter );
	Menu_AddItem( &s_controls.menu, &s_controls.centerboth );
	Menu_AddItem( &s_controls.menu, &s_controls.weaponwheel );
	Menu_AddItem( &s_controls.menu, &s_controls.lastweapon );
	Menu_AddItem( &s_controls.menu, &s_controls.holdgyro );
	Menu_AddItem( &s_controls.menu, &s_controls.gyrowheel );
	Menu_AddItem( &s_controls.menu, &s_controls.padshift );
	Menu_AddItem( &s_controls.menu, &s_controls.shiftdpad );
	Menu_AddItem( &s_controls.menu, &s_controls.shiftface );
	Menu_AddItem( &s_controls.menu, &s_controls.shiftshoulder );
	Menu_AddItem( &s_controls.menu, &s_controls.shiftside );
	Menu_AddItem( &s_controls.menu, &s_controls.shiftstick );

	Menu_AddItem( &s_controls.menu, &s_controls.alwaysrun );
	Menu_AddItem( &s_controls.menu, &s_controls.run );
	Menu_AddItem( &s_controls.menu, &s_controls.walkforward );
	Menu_AddItem( &s_controls.menu, &s_controls.backpedal );
	Menu_AddItem( &s_controls.menu, &s_controls.stepleft );
	Menu_AddItem( &s_controls.menu, &s_controls.stepright );
	Menu_AddItem( &s_controls.menu, &s_controls.moveup );
	Menu_AddItem( &s_controls.menu, &s_controls.movedown );
	Menu_AddItem( &s_controls.menu, &s_controls.turnleft );
	Menu_AddItem( &s_controls.menu, &s_controls.turnright );
	Menu_AddItem( &s_controls.menu, &s_controls.sidestep );

	Menu_AddItem( &s_controls.menu, &s_controls.attack );
	Menu_AddItem( &s_controls.menu, &s_controls.nextweapon );
	Menu_AddItem( &s_controls.menu, &s_controls.prevweapon );
	Menu_AddItem( &s_controls.menu, &s_controls.autoswitch );
	Menu_AddItem( &s_controls.menu, &s_controls.chainsaw );
	Menu_AddItem( &s_controls.menu, &s_controls.machinegun );
	Menu_AddItem( &s_controls.menu, &s_controls.shotgun );
	Menu_AddItem( &s_controls.menu, &s_controls.grenadelauncher );
	Menu_AddItem( &s_controls.menu, &s_controls.rocketlauncher );
	Menu_AddItem( &s_controls.menu, &s_controls.lightning );
	Menu_AddItem( &s_controls.menu, &s_controls.railgun );
	Menu_AddItem( &s_controls.menu, &s_controls.plasma );
	Menu_AddItem( &s_controls.menu, &s_controls.bfg );
        Menu_AddItem( &s_controls.menu, &s_controls.grapple );
        Menu_AddItem( &s_controls.menu, &s_controls.nailgun );
        Menu_AddItem( &s_controls.menu, &s_controls.proxmine );
        Menu_AddItem( &s_controls.menu, &s_controls.chaingun );

	Menu_AddItem( &s_controls.menu, &s_controls.showscores );
	Menu_AddItem( &s_controls.menu, &s_controls.useitem );
	Menu_AddItem( &s_controls.menu, &s_controls.gesture );
	Menu_AddItem( &s_controls.menu, &s_controls.chat );
	Menu_AddItem( &s_controls.menu, &s_controls.chat2 );
	Menu_AddItem( &s_controls.menu, &s_controls.chat3 );
	Menu_AddItem( &s_controls.menu, &s_controls.chat4 );
	Menu_AddItem( &s_controls.menu, &s_controls.commandwheel );
	Menu_AddItem( &s_controls.menu, &s_controls.voip_toggle );
	Menu_AddItem( &s_controls.menu, &s_controls.voip_mute );
        Menu_AddItem( &s_controls.menu, &s_controls.voip_talk );
        Menu_AddItem( &s_controls.menu, &s_controls.voip_teamonly );

	Menu_AddItem( &s_controls.menu, &s_controls.back );

	trap_Cvar_VariableStringBuffer( "name", s_controls.name.string, 16 );
	Q_CleanStr( s_controls.name.string );

	// the game code registers this one, which may not have run yet
	trap_Cvar_Register( NULL, "cg_zoomfov", "22.5", CVAR_ARCHIVE );
	trap_Cvar_Register( NULL, "cg_fov", "90", CVAR_ARCHIVE );

	// initialize the configurable cvars
	Controls_InitCvars();

	// initialize the current config
	Controls_GetConfig();

	// intialize the model
	Controls_InitModel();

	// intialize the weapons
	Controls_InitWeapons ();

	// initial default section
	s_controls.section = C_LOOKING;

	// update the ui
	Controls_Update();
}


/*
=================
Controls_Cache
=================
*/
void Controls_Cache( void ) {
	trap_R_RegisterShaderNoMip( ART_BACK0 );
	trap_R_RegisterShaderNoMip( ART_BACK1 );
	trap_R_RegisterShaderNoMip( ART_FRAMEL );
	trap_R_RegisterShaderNoMip( ART_FRAMER );
}


/*
=================
UI_ControlsMenu
=================
*/
void UI_ControlsMenu( void ) {
	Controls_MenuInit();
	UI_PushMenu( &s_controls.menu );
}
