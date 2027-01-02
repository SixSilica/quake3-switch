/*
===========================================================================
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
// ui_nx.c -- the Switch additions to Team Arena's menus
//
// Team Arena's screens come from the .menu files in its pk3s, so the Joy-Con,
// gyro and aim assist settings are put together here instead. That way only
// ui.qvm has to be shipped. The settings are the same ones as in Quake III
// Arena's Controls menu (q3_ui/ui_controls2.c).
//
// Setup gets a "Switch" panel that looks like the Controls one, the Controls
// pop-up during a match gets a "Switch" tab, and the Switch settings that
// belong with Team Arena's own go on its Look and Shoot tabs.
//

#include "ui_local.h"
#include "ui_nx.h"

#define STICK_UNIT			0.0005f		// one step of stick speed (j_pitch, j_yaw)
#define GYRO_DEADZONE_UNIT	0.001f

// the zoom slider is a percentage of the game's normal zoom (cg_zoomfov 22.5)
#define ZOOM_FOV_DEFAULT	22.5f

#define PAGE_JOYCON		0
#define PAGE_GYRO		1
#define PAGE_GYRO2		2
#define PAGE_ASSIST		3
#define NUM_PAGES		4			// the Switch screen's tabs

// Our items say what they are with a negative "special" (lists use positive
// ones for their feeders): -1 to -(NUM_PAGES + 1) are the tab buttons, and
// from -NX_SPECIAL down the settings
#define NX_SPECIAL		100

#define PAGE_LOOK		4			// these go on Team Arena's own tabs
#define PAGE_SHOOT		5
#define PAGE_DISPLAY	6			// Setup > System > Other
#define PAGE_MISC		7

#define NX_TOGGLE		0
#define NX_CHOICE		1
#define NX_SLIDER		2
#define NX_BIND			3
#define NX_SAVEPRESET	4
#define NX_RESETPAD		5
#define NX_RESETALL		6

#define NXF_SPEED_NEG	1		// keeps the cvar's sign, negative if it has none
#define NXF_SPEED_POS	2
#define NXF_PRESET		4		// one of the GYRO 2 preset sliders
#define NXF_RUMBLE		8
#define NXF_COD			16		// only for the cod style of aim assist
#define NXF_CLASSIC		32
#define NXF_ZOOM		64
#define NXF_FOV			128

typedef struct {
	int			page;
	int			kind;
	const char	*label;
	const char	*cvar;			// for a bind, the command
	float		scale;			// a slider shows the cvar times this
	float		min, max, step;
	int			flags;
	const char	*help;			// for NXF_RUMBLE, the kind to preview
} nxSetting_t;

static const nxSetting_t nxSettings[] = {
	{ PAGE_JOYCON, NX_SLIDER, "Stick Deadzone %:",		"joy_threshold",		100,	5, 75, 1,	0, NULL },
	{ PAGE_JOYCON, NX_SLIDER, "Stick Yaw Speed:",		"j_yaw",				1.0f / STICK_UNIT,	1, 40, 1,	NXF_SPEED_NEG, NULL },
	{ PAGE_JOYCON, NX_SLIDER, "Stick Pitch Speed:",		"j_pitch",				1.0f / STICK_UNIT,	1, 40, 1,	NXF_SPEED_POS, NULL },
	{ PAGE_JOYCON, NX_SLIDER, "Zoom Look Scale %:",		"j_zoomScale",			100,	0, 100, 5,	0, NULL },
	{ PAGE_JOYCON, NX_SLIDER, "Damage Rumble %:",		"in_rumble",			100,	0, 100, 10,	NXF_RUMBLE, "damage" },
	{ PAGE_JOYCON, NX_SLIDER, "Fire Rumble %:",			"in_rumble_fire",		100,	0, 100, 10,	NXF_RUMBLE, "fire" },
	{ PAGE_JOYCON, NX_SLIDER, "Explosion Rumble %:",	"in_rumble_explosion",	100,	0, 100, 10,	NXF_RUMBLE, "explosion" },
	{ PAGE_JOYCON, NX_SLIDER, "Hit Rumble %:",			"in_rumble_hit",		100,	0, 100, 10,	NXF_RUMBLE, "hit" },
	{ PAGE_JOYCON, NX_TOGGLE, "Joy-Con Pointer:",		"in_pointer" },
	{ PAGE_JOYCON, NX_BIND,	"Shift (Hold):",			"+padshift" },
	{ PAGE_JOYCON, NX_TOGGLE, "Shift D-Pad:",			"in_padshift_dpad", 0, 0, 0, 0, 0, "While SHIFT is held, the D-pad has its own binds" },
	{ PAGE_JOYCON, NX_TOGGLE, "Shift A/B/X/Y:",			"in_padshift_face", 0, 0, 0, 0, 0, "While SHIFT is held, A/B/X/Y have their own binds" },
	{ PAGE_JOYCON, NX_TOGGLE, "Shift L/R/ZL/ZR:",		"in_padshift_shoulder", 0, 0, 0, 0, 0, "While SHIFT is held, L/R/ZL/ZR can have a second bind" },
	{ PAGE_JOYCON, NX_TOGGLE, "Shift Side Buttons:",	"in_padshift_side", 0, 0, 0, 0, 0, "While SHIFT is held, side SL/SR can have a second bind" },
	{ PAGE_JOYCON, NX_TOGGLE, "Shift Stick Clicks:",	"in_padshift_stick", 0, 0, 0, 0, 0, "While SHIFT is held, stick clicks can have a second bind" },

	{ PAGE_JOYCON, NX_RESETALL, "Reset all binds", NULL },
	{ PAGE_JOYCON, NX_RESETPAD, "Reset controller binds", NULL },
	{ PAGE_GYRO, NX_TOGGLE, "Gyro Aiming:",				"in_gyromouse" },
	{ PAGE_GYRO, NX_BIND,	"Toggle Gyro Aim:",			"togglegyro" },
	{ PAGE_GYRO, NX_BIND,	"Hold Gyro Aim:",			"+gyroaim" },
	{ PAGE_GYRO, NX_TOGGLE, "Gyro Weapon Wheel:",		"in_gyromouse_wheel" },
	{ PAGE_GYRO, NX_SLIDER, "Gyro Yaw Speed:",			"in_gyromouse_yaw",		1,		1, 60, 1,	NXF_SPEED_NEG, NULL },
	{ PAGE_GYRO, NX_SLIDER, "Gyro Pitch Speed:",		"in_gyromouse_pitch",	1,		1, 60, 1,	NXF_SPEED_NEG, NULL },
	{ PAGE_GYRO, NX_SLIDER, "Gyro Deadzone:",			"in_gyromouse_deadzone", 1.0f / GYRO_DEADZONE_UNIT, 0, 30, 1, 0, NULL },
	{ PAGE_GYRO, NX_TOGGLE, "Left Twist Turn:",			"in_twist_left" },
	{ PAGE_GYRO, NX_TOGGLE, "Right Twist Turn:",		"in_twist_right" },
	{ PAGE_GYRO, NX_SLIDER, "Left Twist Sens %:",		"in_twist_sens_left",	100,	70, 200, 10, 0, NULL },
	{ PAGE_GYRO, NX_SLIDER, "Left Twist Offset:",		"in_twist_offset_left",	1,		-45, 45, 1,	0, NULL },
	{ PAGE_GYRO, NX_SLIDER, "Right Twist Sens %:",		"in_twist_sens_right",	100,	70, 200, 10, 0, NULL },
	{ PAGE_GYRO, NX_SLIDER, "Right Twist Offset:",		"in_twist_offset_right", 1,		-45, 45, 1,	0, NULL },
	{ PAGE_GYRO, NX_TOGGLE, "Fill Motion Gaps:",		"in_gyromouse_gapfill", 0, 0, 0, 0, 0, "Puts back turning lost between samples" },
	{ PAGE_GYRO, NX_TOGGLE, "Show Motion Info:",		"in_gyromouse_info", 0, 0, 0, 0, 0, "Shows what the connection is losing during a match" },

	{ PAGE_GYRO2, NX_TOGGLE, "Wii-Style Turning:",		"in_gyromouse_mode" },
	{ PAGE_GYRO2, NX_TOGGLE, "Wii-Style Aiming:",		"in_gyromouse_freeaim" },
	{ PAGE_GYRO2, NX_TOGGLE, "Turn Indicator:",			"in_gyromouse_turndots", 0, 0, 0, 0, 0, "Wii-style turning: dots show how close you are to turning" },
	{ PAGE_GYRO2, NX_CHOICE, "Preset:",					"in_gyromouse_preset", 0, 0, 0, 0, 0, "Changing a turn slider makes it custom" },
	{ PAGE_GYRO2, NX_SAVEPRESET, "Save Preset",			NULL, 0, 0, 0, 0, 0, "Keeps these turn sliders as the saved preset" },
	{ PAGE_GYRO2, NX_SLIDER, "Turn Yaw Sens %:",		"in_gyromouse_turnsens_yaw",	100,	40, 300, 10, NXF_PRESET, NULL },
	{ PAGE_GYRO2, NX_SLIDER, "Turn Pitch Sens %:",		"in_gyromouse_turnsens_pitch",	100,	40, 300, 10, NXF_PRESET, NULL },
	{ PAGE_GYRO2, NX_SLIDER, "Turn Yaw Speed:",			"in_gyromouse_turnspeed_yaw",	1,		30, 600, 10, NXF_PRESET, NULL },
	{ PAGE_GYRO2, NX_SLIDER, "Turn Pitch Speed:",		"in_gyromouse_turnspeed_pitch",	1,		30, 600, 10, NXF_PRESET, NULL },
	{ PAGE_GYRO2, NX_SLIDER, "Yaw Dead Zone %:",		"in_gyromouse_inner_yaw",		1,		0, 90, 1,	NXF_PRESET, NULL },
	{ PAGE_GYRO2, NX_SLIDER, "Pitch Dead Zone %:",		"in_gyromouse_inner_pitch",		1,		0, 90, 1,	NXF_PRESET, NULL },
	{ PAGE_GYRO2, NX_SLIDER, "Zoom Turn Speed %:",		"in_gyromouse_zoomscale",		100,	0, 100, 1,	NXF_PRESET, NULL },
	{ PAGE_GYRO2, NX_TOGGLE, "Settle Center:",			"in_gyromouse_settle", 0, 0, 0, 0, 0, "Wii-style turning: centers on you while held still" },

	{ PAGE_ASSIST, NX_CHOICE, "Aim Assist:",			"cl_aimAssist", 0, 0, 0, 0, 0, "When aim assist is on" },
	{ PAGE_ASSIST, NX_BIND,	 "Toggle Aim Assist:",		"toggleaimassist" },
	{ PAGE_ASSIST, NX_CHOICE, "Assist Style:",			"cl_aimAssistType", 0, 0, 0, 0, 0, "Classic pulls your aim, CoD slows and follows" },
	{ PAGE_ASSIST, NX_SLIDER, "Assist Range:",			"cl_aimAssistRange",	1,		150, 4000, 50, 0, "How far away an enemy can be (server default max 1550)" },
	{ PAGE_ASSIST, NX_SLIDER, "Slowdown %:",			"cl_aimAssistSlowdown",	100,	0, 90, 5,	NXF_COD, "Slows the sticks on an enemy (server default max 50%)" },
	{ PAGE_ASSIST, NX_SLIDER, "Rotation Follow %:",		"cl_aimAssistFollow",	100,	0, 100, 5,	NXF_COD, "Follows enemies as you move a stick (server default max 60%)" },
	{ PAGE_ASSIST, NX_SLIDER, "Bubble Size %:",			"cl_aimAssistBubble",	100,	50, 200, 10, NXF_COD, "How near an enemy it starts (server default max 100%)" },
	{ PAGE_ASSIST, NX_SLIDER, "Pull Strength %:",		"cl_aimAssistStrength",	100,	0, 100, 5,	NXF_CLASSIC, "How hard your aim is pulled (server default max 50%)" },
	{ PAGE_ASSIST, NX_SLIDER, "Pull Cone (Deg):",		"cl_aimAssistAngle",	1,		1, 45, 1,	NXF_CLASSIC, "How far the pull reaches (server default max 15)" },
	{ PAGE_ASSIST, NX_TOGGLE, "Show Assist Info:",		"cl_aimAssistDebug", 0, 0, 0, 0, 0, "Shows what assist is doing during a match" },

	{ PAGE_LOOK, NX_BIND,	"Turn 180:",				"turn180" },
	{ PAGE_LOOK, NX_BIND,	"Center Gyro:",				"gyrorecenter" },
	{ PAGE_LOOK, NX_BIND,	"Center Both:",				"centerview; gyrorecenter" },
	{ PAGE_LOOK, NX_SLIDER, "Zoom %:",					"cg_zoomfov",			1,		20, 300, 5,	NXF_ZOOM, NULL },
	{ PAGE_LOOK, NX_SLIDER, "Field of View:",			"cg_fov",				1,		60, 130, 1,	NXF_FOV, NULL },

	{ PAGE_SHOOT, NX_BIND,	"Command Wheel:",			"+commandwheel" },
	{ PAGE_SHOOT, NX_BIND,	"Weapon Wheel:",			"+weaponwheel" },
	{ PAGE_SHOOT, NX_BIND,	"Last Weapon:",				"weaplast" },

	{ PAGE_MISC, NX_BIND,	"Voice Chat (Hold):",		"+voiprecord" },
	{ PAGE_MISC, NX_BIND,	"Voice Chat (Toggle):",		"togglevoiprecord" },
	{ PAGE_MISC, NX_BIND,	"Push to Mute:",			"+voipmute" },

	{ PAGE_DISPLAY, NX_SLIDER, "Chat Scale:",			"con_scale",			1,		1, 4, 0.25f,	0, NULL }
};

#define NUM_SETTINGS	( (int)ARRAY_LEN( nxSettings ) )

static const char *nxTabNames[NUM_PAGES] = { "Joy-Con", "Gyro", "Gyro 2", "Assist" };

/*
GYRO 2 presets, in slider order: turn sens yaw/pitch, turn speed yaw/pitch,
dead zone yaw/pitch, zoom turn speed
*/
#define PRESET_GYRO		0
#define PRESET_WII		1
#define PRESET_SAVED	2
#define PRESET_CUSTOM	3
#define PRESET_VALUES	7

static const int nxPresetGyroTurn[PRESET_VALUES] = { 80, 80, 260, 260, 26, 26, 78 };
static const int nxPresetWiiTurn[PRESET_VALUES]  = { 160, 160, 320, 300, 16, 16, 78 };

static int			nxPresetSaved[PRESET_VALUES];
static int			nxPresetCustom[PRESET_VALUES];
static int			nxPreset;

static float		nxShown[ARRAY_LEN( nxSettings )];	// what each slider was at last
static int			nxPage;					// the Switch screen's open tab
static menuDef_t	*nxStack[6];			// the menus to go back to
static int			nxDepth;
static itemDef_t	*nxHeld;				// the slider under a finger or ZR
static menuDef_t	*nxUnbind;				// asks before unbinding with X
static itemDef_t	*nxUnbindName, *nxBindBack;
static char			nxUnbindCommand[64];
static qboolean		nxWasTouching;
static itemDef_t	*nxKeyboardItem;		// the text box the keyboard would be for

#define SPLIT_PLAYERS	4
static int			nxSplitPlayer;			// whose page is picked on Split-Screen
static qboolean		nxSplitAway;			// their screens were opened from it
static qboolean		nxSplitAlone;			// it is all there is (UI_NX_PlayerPage)

#define MAX_PROFILES	16						// as many as the engine lists
#define PROFILE_NAME	21

static char			nxProfiles[MAX_PROFILES][PROFILE_NAME];
static int			nxProfileCount;
static char			nxProfile[PROFILE_NAME];		// the one that is picked
static char			nxProfileInUse[PROFILE_NAME];	// by the player whose page is up
static qboolean		nxProfileDeleting;				// or replacing, once that's confirmed
static itemDef_t	*nxSplitPicked[SPLIT_PLAYERS];	// what players 2 to 4 have highlighted
static itemDef_t	*nxSplitOver[SPLIT_PLAYERS];	// and are pointing at

// the setting a row is for, or -1
static int UI_NX_SettingOf( const itemDef_t *item )
{
	int		i;

	i = item ? (int)-item->special - NX_SPECIAL : -1;
	return i >= 0 && i < NUM_SETTINGS ? i : -1;
}

static const char *UI_NX_SliderCvar( int i )
{
	return va( "nxs_%i", i );
}

/*
=================
Values
=================
*/
static float UI_NX_Snap( const nxSetting_t *s, float value )
{
	value = s->min + floor( ( value - s->min ) / s->step + 0.5f ) * s->step;
	return Com_Clamp( s->min, s->max, value );
}

static float UI_NX_HalfTan( float fov )
{
	return sin( fov * M_PI / 360.0f ) / cos( fov * M_PI / 360.0f );
}

// what the slider for a setting should show
static float UI_NX_Read( const nxSetting_t *s )
{
	float	value;

	value = trap_Cvar_VariableValue( s->cvar );

	if ( s->flags & NXF_ZOOM ) {
		if ( value < 1 || value > 160 )
			value = ZOOM_FOV_DEFAULT;
		return Com_Clamp( s->min, s->max, floor( 100 * UI_NX_HalfTan( ZOOM_FOV_DEFAULT ) / UI_NX_HalfTan( value ) + 0.5f ) );
	}
	if ( ( s->flags & NXF_FOV ) && value < 1 )
		value = 90;
	if ( s->flags & ( NXF_SPEED_NEG | NXF_SPEED_POS ) )
		value = fabs( value );

	return UI_NX_Snap( s, value * s->scale );
}

static void UI_NX_Write( const nxSetting_t *s, float shown )
{
	float	value, current;

	if ( s->flags & NXF_ZOOM ) {
		if ( shown == 100 )
			value = ZOOM_FOV_DEFAULT;
		else
			value = atan2( UI_NX_HalfTan( ZOOM_FOV_DEFAULT ) * 100 / shown, 1 ) * 360.0f / M_PI;
	} else {
		value = shown / s->scale;
	}

	// keeps the direction a speed already has (a negative one turns the other way)
	if ( s->flags & ( NXF_SPEED_NEG | NXF_SPEED_POS ) ) {
		current = trap_Cvar_VariableValue( s->cvar );
		if ( current < 0 || ( current == 0 && ( s->flags & NXF_SPEED_NEG ) ) )
			value = -value;
	}

	trap_Cvar_SetValue( s->cvar, value );
}

static void UI_NX_LoadSlider( int i )
{
	nxShown[i] = UI_NX_Read( &nxSettings[i] );
	trap_Cvar_SetValue( UI_NX_SliderCvar( i ), nxShown[i] );
}

/*
=================
Presets
=================
*/
static void UI_NX_CurrentPreset( int *values )
{
	int		i, n;

	for ( i = 0, n = 0; i < NUM_SETTINGS && n < PRESET_VALUES; i++ ) {
		if ( nxSettings[i].flags & NXF_PRESET )
			values[n++] = (int)( UI_NX_Read( &nxSettings[i] ) + 0.5f );
	}
}

static void UI_NX_ApplyPreset( const int *values )
{
	int		i, n;

	for ( i = 0, n = 0; i < NUM_SETTINGS && n < PRESET_VALUES; i++ ) {
		if ( nxSettings[i].flags & NXF_PRESET ) {
			UI_NX_Write( &nxSettings[i], values[n++] );
			UI_NX_LoadSlider( i );
		}
	}
}

// leaves values alone unless the cvar holds a whole preset
static void UI_NX_ReadPreset( const char *cvar, int *values )
{
	char	buffer[128];
	char	*text;
	char	*token;
	int		read[PRESET_VALUES];
	int		i;

	trap_Cvar_VariableStringBuffer( cvar, buffer, sizeof( buffer ) );
	text = buffer;
	for ( i = 0; i < PRESET_VALUES; i++ ) {
		token = COM_Parse( &text );
		if ( !token[0] )
			return;
		read[i] = atoi( token );
	}
	for ( i = 0; i < PRESET_VALUES; i++ )
		values[i] = read[i];
}

static void UI_NX_WritePreset( const char *cvar, const int *values )
{
	trap_Cvar_Set( cvar, va( "%i %i %i %i %i %i %i", values[0], values[1], values[2],
		values[3], values[4], values[5], values[6] ) );
}

static void UI_NX_SetPresetNumber( int preset )
{
	nxPreset = preset;
	trap_Cvar_SetValue( "in_gyromouse_preset", preset );
}

static const int *UI_NX_PresetValues( int preset )
{
	switch ( preset ) {
		case PRESET_GYRO:	return nxPresetGyroTurn;
		case PRESET_WII:	return nxPresetWiiTurn;
		case PRESET_SAVED:	return nxPresetSaved;
		default:			return nxPresetCustom;
	}
}

static void UI_NX_LoadPresets( void )
{
	int		current[PRESET_VALUES];
	int		preset, i;

	UI_NX_CurrentPreset( current );
	for ( i = 0; i < PRESET_VALUES; i++ ) {
		nxPresetSaved[i] = nxPresetGyroTurn[i];
		nxPresetCustom[i] = current[i];
	}
	UI_NX_ReadPreset( "in_gyromouse_saved", nxPresetSaved );
	UI_NX_ReadPreset( "in_gyromouse_custom", nxPresetCustom );

	// if the values were changed some other way, they are now custom ones
	preset = Com_Clamp( PRESET_GYRO, PRESET_CUSTOM, trap_Cvar_VariableValue( "in_gyromouse_preset" ) );
	for ( i = 0; i < PRESET_VALUES; i++ ) {
		if ( preset != PRESET_CUSTOM && current[i] != UI_NX_PresetValues( preset )[i] )
			preset = PRESET_CUSTOM;
	}
	if ( preset == PRESET_CUSTOM ) {
		for ( i = 0; i < PRESET_VALUES; i++ )
			nxPresetCustom[i] = current[i];
		UI_NX_WritePreset( "in_gyromouse_custom", nxPresetCustom );
	}
	UI_NX_SetPresetNumber( preset );
}

/*
=================
Building the screens
=================
*/
void UI_NX_Color( vec4_t color, float r, float g, float b, float a )
{
	color[0] = r;
	color[1] = g;
	color[2] = b;
	color[3] = a;
}

itemDef_t *UI_NX_Item( menuDef_t *menu, int type, float x, float y, float w, float h, const char *text )
{
	itemDef_t	*item;

	if ( menu->itemCount >= MAX_MENUITEMS )
		return NULL;
	item = UI_Alloc( sizeof( itemDef_t ) );
	if ( !item )
		return NULL;
	Item_Init( item );
	item->parent = menu;
	item->type = type;
	item->textscale = 0.25f;
	item->textaligny = h * 0.75f;
	item->window.rectClient.x = x;
	item->window.rectClient.y = y;
	item->window.rectClient.w = w;
	item->window.rectClient.h = h;
	item->window.flags = WINDOW_VISIBLE;
	if ( text )
		item->text = String_Alloc( text );
	Item_ValidateTypeData( item );
	menu->items[menu->itemCount++] = item;
	return item;
}

itemDef_t *UI_NX_Label( menuDef_t *menu, float x, float y, float w, float h, const char *text )
{
	itemDef_t	*item;

	item = UI_NX_Item( menu, ITEM_TYPE_TEXT, x, y, w, h, text );
	if ( item ) {
		item->window.flags |= WINDOW_DECORATION;
		item->textalignment = ITEM_ALIGN_CENTER;
		item->textalignx = w / 2;
	}
	return item;
}

itemDef_t *UI_NX_Button( menuDef_t *menu, float x, float y, float w, float h, const char *text, const char *command )
{
	itemDef_t	*item;

	item = UI_NX_Item( menu, ITEM_TYPE_BUTTON, x, y, w, h, text );
	if ( item ) {
		item->textalignment = ITEM_ALIGN_CENTER;
		item->textalignx = w / 2;
		item->window.style = WINDOW_STYLE_FILLED;
		UI_NX_Color( item->window.backColor, 0.37f, 0.1f, 0.1f, 1 );
		item->action = String_Alloc( va( "play \"sound/misc/menu1.wav\" ; uiScript %s ; ", command ) );
	}
	return item;
}

// an empty pop-up with the look of these screens
menuDef_t *UI_NX_Popup( const char *name, float x, float y, float w, float h )
{
	menuDef_t	*menu;

	menu = Menu_NewEmpty();
	if ( !menu )
		return NULL;

	menu->window.name = String_Alloc( name );
	menu->window.rect.x = x;
	menu->window.rect.y = y;
	menu->window.rect.w = w;
	menu->window.rect.h = h;
	menu->window.style = WINDOW_STYLE_FILLED;
	menu->window.border = WINDOW_BORDER_FULL;
	menu->window.borderSize = 1;
	menu->window.flags |= WINDOW_POPUP;
	UI_NX_Color( menu->window.backColor, 0.03f, 0.03f, 0.05f, 1 );
	UI_NX_Color( menu->window.borderColor, 0.5f, 0.5f, 0.5f, 0.8f );
	UI_NX_Color( menu->focusColor, 1, 0.75f, 0, 1 );
	UI_NX_Color( menu->disableColor, 0.4f, 0.4f, 0.4f, 1 );
	return menu;
}

// text that comes from a cvar is not centered by the menu code, so do it here
void UI_NX_Center( itemDef_t *item, float center )
{
	displayContextDef_t	*dc;
	char				text[256];

	if ( !item || !item->cvar )
		return;
	dc = Display_GetContext();
	dc->getCVarString( item->cvar, text, sizeof( text ) );
	item->textalignment = ITEM_ALIGN_LEFT;
	item->textalignx = center - dc->textWidth( text, item->textscale, 0 ) / 2;
	item->textRect.w = 0;		// read the new position
}

/*
=================
Adding to Team Arena's menus

The settings are told apart by their "special" (above). The rows of the Switch
screen are named after their tab, nxp0 to nxp3, so one tab can be shown.
=================
*/

// an empty item that says a menu has had our items added
static void UI_NX_Marker( menuDef_t *menu )
{
	itemDef_t	*item;

	item = UI_NX_Item( menu, ITEM_TYPE_TEXT, 0, 0, 0, 0, NULL );
	if ( item ) {
		item->window.name = String_Alloc( "nx_added" );
		item->window.flags = WINDOW_DECORATION;
	}
}

// Team Arena's Controls menus have no color for grayed out settings, which
// would make them invisible
static void UI_NX_DisabledColor( menuDef_t *menu )
{
	if ( !menu->disableColor[3] )
		UI_NX_Color( menu->disableColor, 0.4f, 0.4f, 0.4f, 1 );
}

// a copy of one of Team Arena's own items, so that it looks the same
static itemDef_t *UI_NX_Clone( menuDef_t *menu, const itemDef_t *source, const char *name )
{
	itemDef_t	*item;

	if ( !source || menu->itemCount >= MAX_MENUITEMS )
		return NULL;
	item = UI_Alloc( sizeof( itemDef_t ) );
	if ( !item )
		return NULL;
	memcpy( item, source, sizeof( itemDef_t ) );
	item->parent = menu;
	if ( name )
		item->window.name = String_Alloc( name );
	item->window.flags &= ~WINDOW_HASFOCUS;
	menu->items[menu->itemCount++] = item;
	return item;
}

static void UI_NX_Place( itemDef_t *item, float x, float y, float w, float h )
{
	item->window.rectClient.x = x;
	item->window.rectClient.y = y;
	item->window.rectClient.w = w;
	item->window.rectClient.h = h;
}

// the menu's item of that name which can be pressed
static itemDef_t *UI_NX_FindButton( menuDef_t *menu, const char *name )
{
	itemDef_t	*item;
	int			i;

	for ( i = 0; i < menu->itemCount; i++ ) {
		item = menu->items[i];
		if ( item->window.name && !( item->window.flags & WINDOW_DECORATION )
			&& !Q_stricmp( item->window.name, name ) )
			return item;
	}
	return NULL;
}

// one setting, laid out like the rows of the Controls screen
static itemDef_t *UI_NX_Setting( menuDef_t *menu, int i, float x, float y, float w, float h,
	float column, float scale, const char *name )
{
	static const char	*aimModes[] = { "Off", "Always", "Zoomed Only" };
	static const char	*aimStyles[] = { "Classic", "CoD" };
	static const char	*presets[] = { "Gyro Turn", "Wii Turn", "Saved", "Custom" };
	const nxSetting_t	*s;
	const char			**names;
	const char			*message;
	itemDef_t			*item;
	editFieldDef_t		*edit;
	multiDef_t			*multi;
	int					type, count, n;

	s = &nxSettings[i];

	if ( s->kind == NX_SAVEPRESET || s->kind == NX_RESETPAD || s->kind == NX_RESETALL ) {
		if ( s->kind != NX_SAVEPRESET )
			item = UI_NX_Button( menu, x + ( w - 180 ) / 2, y, 180, h - 1, s->label,
				s->kind == NX_RESETALL ? "nxAskResetAll" : "nxAskResetPad" );
		else
			item = UI_NX_Button( menu, x + column + 8, y, 100, h - 1, s->label, "nxSavePreset" );
		if ( item ) {
			item->textscale = scale * 0.85f;
			item->window.name = String_Alloc( name );
			item->special = -( NX_SPECIAL + i );
		}
		return item;
	}

	switch ( s->kind ) {
		case NX_TOGGLE:	type = ITEM_TYPE_YESNO;		message = "yesno_message";	break;
		case NX_CHOICE:	type = ITEM_TYPE_MULTI;		message = "yesno_message";	break;
		case NX_BIND:	type = ITEM_TYPE_BIND;		message = "keyBindStatus";	break;
		default:		type = ITEM_TYPE_SLIDER;	message = "slider_message";	break;
	}

	item = UI_NX_Item( menu, type, x, y, w, h, s->label );
	if ( !item )
		return NULL;

	item->window.name = String_Alloc( name );
	item->special = -( NX_SPECIAL + i );
	item->textscale = scale;
	item->textaligny = h - 3;
	item->textalignment = ITEM_ALIGN_RIGHT;
	item->textalignx = column;
	item->mouseEnter = String_Alloc( va( "show %s ; ", message ) );
	item->mouseExit = String_Alloc( va( "hide %s ; ", message ) );

	if ( s->kind == NX_SLIDER ) {
		item->cvar = String_Alloc( UI_NX_SliderCvar( i ) );
		edit = item->typeData;
		edit->minVal = s->min;
		edit->maxVal = s->max;
		edit->step = s->step;
	} else {
		item->cvar = String_Alloc( s->cvar );
	}

	if ( s->kind == NX_CHOICE ) {
		if ( !strcmp( s->cvar, "cl_aimAssist" ) ) {
			names = aimModes;
			count = ARRAY_LEN( aimModes );
		} else if ( !strcmp( s->cvar, "cl_aimAssistType" ) ) {
			names = aimStyles;
			count = ARRAY_LEN( aimStyles );
		} else {
			names = presets;
			count = ARRAY_LEN( presets );
		}
		multi = item->typeData;
		memset( multi, 0, sizeof( *multi ) );
		for ( n = 0; n < count; n++ ) {
			multi->cvarList[n] = String_Alloc( names[n] );
			multi->cvarValue[n] = n;
		}
		multi->count = count;
	}

	// grayed out unless it belongs to the picked style
	if ( s->flags & ( NXF_COD | NXF_CLASSIC ) ) {
		item->cvarTest = String_Alloc( "cl_aimAssistType" );
		item->enableCvar = String_Alloc( ( s->flags & NXF_COD ) ? "\"1\" " : "\"0\" " );
		item->cvarFlags = CVAR_ENABLE;
	}
	return item;
}

// the settings that belong on Team Arena's own Look and Shoot tabs, which its
// buttons show and hide by those names
static void UI_NX_AddToTab( menuDef_t *menu, int page, const char *tab, float x, float y,
	float w, float h, float pitch, float column, float scale )
{
	itemDef_t	*item;
	int			i;

	for ( i = 0; i < NUM_SETTINGS; i++ ) {
		if ( nxSettings[i].page != page )
			continue;
		item = UI_NX_Setting( menu, i, x, y, w, h, column, scale, tab );
		if ( item ) {
			item->window.group = String_Alloc( "grpControls" );
			item->window.flags &= ~WINDOW_VISIBLE;
		}
		y += pitch;
	}
}

// Make room for extra binds on Team Arena's Shoot and Misc tabs.
static void UI_NX_AddBinds( menuDef_t *menu, int page, float top, float bottom, float x, float w,
	float column, float scale )
{
	itemDef_t	*rows[32], *item;
	float		pitch;
	int			i, j, count, after, ours;
	const char	*tab = page == PAGE_SHOOT ? "shoot" : "miscellaneous";

	if ( page == PAGE_MISC && !Menu_FindItemByName( menu, tab ) )
		tab = "misc";

	count = 0;
	for ( i = 0; i < menu->itemCount && count < ARRAY_LEN( rows ); i++ ) {
		item = menu->items[i];
		if ( item->window.name && !Q_stricmp( item->window.name, tab )
			&& !( item->window.flags & WINDOW_DECORATION ) ) {
			// kept in the order they are on screen
			for ( j = count; j > 0 && rows[j - 1]->window.rectClient.y > item->window.rectClient.y; j-- )
				rows[j] = rows[j - 1];
			rows[j] = item;
			count++;
		}
	}
	for ( i = 0, ours = 0; i < NUM_SETTINGS; i++ ) {
		if ( nxSettings[i].page == page )
			ours++;
	}
	if ( !count )
		return;

	after = page == PAGE_MISC || count < 3 ? count : 3;		// Attack, Previous and Next Weapon
	pitch = ( bottom - top ) / ( count + ours );
	for ( i = 0; i < count; i++ ) {
		rows[i]->window.rectClient.y = top + pitch * ( i < after ? i : i + ours );
		rows[i]->window.rectClient.h = pitch;
		rows[i]->textaligny = pitch - 3;
	}
	UI_NX_AddToTab( menu, page, tab, x, top + pitch * after, w, pitch, pitch, column, scale );
}

// What a face picked on a Player screen changes: the head can be another model's
static void UI_NX_AddPick( menuDef_t *menu, float x, float y, float w, float h, float scale )
{
	static const char	*names[] = { "Model and Head", "Head", "Model" };
	itemDef_t			*item;
	multiDef_t			*multi;

	if ( !menu || Menu_FindItemByName( menu, "nx_pick" ) )
		return;
	item = UI_NX_Item( menu, ITEM_TYPE_MULTI, x, y, w, h, "Pick:" );
	if ( !item )
		return;
	item->window.name = String_Alloc( "nx_pick" );
	item->window.flags |= WINDOW_VISIBLE;
	item->cvar = String_Alloc( "ui_nxPick" );
	item->textscale = scale;
	item->textalignment = ITEM_ALIGN_LEFT;
	item->textalignx = x > 0 ? 10 : 20;
	item->textaligny = h > 20 ? 21 : 16;
	multi = item->typeData;
	memset( multi, 0, sizeof( *multi ) );
	for ( multi->count = 0; multi->count < ARRAY_LEN( names ); multi->count++ ) {
		multi->cvarList[multi->count] = String_Alloc( names[multi->count] );
		multi->cvarValue[multi->count] = multi->count;
	}
	trap_Cvar_Set( "ui_nxPick", "0" );
	Menu_UpdatePosition( menu );
}

// Spiral and the two colors, in a pop-up of our own
static void UI_NX_AddRailMenu( void )
{
	static const char	*labels[] = { "Spiral:", "Beam Color:", "Spiral Color:" };
	static const char	*cvars[] = { "cg_oldRail", "color1", "color2" };
	static const char	*spiral[] = { "On", "Off" };
	static const char	*colors[] = { "Red", "Yellow", "Green", "Cyan", "Blue", "Magenta", "White" };
	static const int	codes[] = { 4, 6, 2, 3, 1, 5, 7 };
	menuDef_t			*menu;
	itemDef_t			*item;
	multiDef_t			*multi;
	int					i, n;

	if ( Menus_FindByName( "nx_rail" ) )
		return;
	menu = UI_NX_Popup( "nx_rail", 170, 130, 300, 220 );
	if ( !menu )
		return;
	// the game only makes this once a match starts
	trap_Cvar_Create( "cg_oldRail", "1", CVAR_ARCHIVE );

	UI_NX_Label( menu, 0, 14, 300, 22, "Railgun" );
	for ( i = 0; i < ARRAY_LEN( cvars ); i++ ) {
		item = UI_NX_Item( menu, ITEM_TYPE_MULTI, 20, 50 + i * 26, 260, 20, labels[i] );
		if ( !item )
			return;
		item->cvar = String_Alloc( cvars[i] );
		item->textalignment = ITEM_ALIGN_RIGHT;
		item->textalignx = 135;
		multi = item->typeData;
		memset( multi, 0, sizeof( *multi ) );
		multi->count = i ? ARRAY_LEN( colors ) : ARRAY_LEN( spiral );
		for ( n = 0; n < multi->count; n++ ) {
			multi->cvarList[n] = String_Alloc( i ? colors[n] : spiral[n] );
			multi->cvarValue[n] = i ? codes[n] : n;
		}
	}
	item = UI_NX_Label( menu, 0, 140, 300, 16, "Others see your colors" );
	if ( item )
		item->textscale = 0.2f;
	UI_NX_Button( menu, 100, 175, 100, 24, "Back", "nxBack" );
	Menu_PostParse( menu );
}

// is there nothing on the menu where a new row would go?
static qboolean UI_NX_RowIsFree( menuDef_t *menu, float x, float y, float w, float h )
{
	const rectDef_t	*r;
	itemDef_t		*item;
	int				i;

	for ( i = 0; i < menu->itemCount; i++ ) {
		item = menu->items[i];
		// frames and backgrounds are behind everything
		if ( ( item->window.flags & WINDOW_DECORATION ) && !item->text && !item->window.ownerDraw )
			continue;
		r = &item->window.rectClient;
		if ( x < r->x + r->w && r->x < x + w && y < r->y + r->h && r->y < y + h )
			return qfalse;
	}
	return qtrue;
}

// a "Railgun" button on a Player screen, in the first space under "Pick"
static void UI_NX_AddRailButton( menuDef_t *menu )
{
	itemDef_t	*pick, *item;
	float		x, y, w, h;

	if ( !menu || Menu_FindItemByName( menu, "nx_railgun" ) )
		return;
	pick = Menu_FindItemByName( menu, "nx_pick" );
	if ( !pick )
		return;
	w = 100;
	h = pick->window.rectClient.h;
	x = pick->window.rectClient.x + 10;
	for ( y = pick->window.rectClient.y + h; y + h <= menu->window.rect.h; y += 2 ) {
		if ( UI_NX_RowIsFree( menu, x, y, w, h ) )
			break;
	}
	// nowhere below it, so look above
	if ( y + h > menu->window.rect.h ) {
		for ( y = pick->window.rectClient.y - h; y > 0; y -= 2 ) {
			if ( UI_NX_RowIsFree( menu, x, y, w, h ) )
				break;
		}
	}
	item = UI_NX_Button( menu, x, y, w, h - 2, "Railgun", "nxRail" );
	if ( item ) {
		item->window.name = String_Alloc( "nx_railgun" );
		item->textscale = pick->textscale;
		item->textaligny = pick->textaligny - 1;
		Menu_UpdatePosition( menu );
	}
}

// Keyboard with Console goes under Auto Download on the Game Options, which close
// up to make room for it
static void UI_NX_AddAutoKeyboard( menuDef_t *menu )
{
	itemDef_t	*rows[32], *item, *download = NULL;
	float		top, pitch;
	int			i, j, count = 0, after;

	if ( !menu )
		return;
	for ( i = 0; i < menu->itemCount && count < ARRAY_LEN( rows ) - 1; i++ ) {
		item = menu->items[i];
		if ( !item->cvar || !item->text )
			continue;
		if ( !Q_stricmp( item->cvar, "con_autoKeyboard" ) )
			return;		// already there
		if ( !Q_stricmp( item->cvar, "cl_allowDownload" ) )
			download = item;
		for ( j = count; j > 0 && rows[j - 1]->window.rectClient.y > item->window.rectClient.y; j-- )
			rows[j] = rows[j - 1];
		rows[j] = item;
		count++;
	}
	if ( !download || count < 3 )
		return;
	item = UI_NX_Clone( menu, download, NULL );
	if ( !item )
		return;
	item->cvar = String_Alloc( "con_autoKeyboard" );
	item->text = String_Alloc( "Keyboard with Console:" );

	top = rows[0]->window.rectClient.y;
	pitch = ( rows[count - 1]->window.rectClient.y - top ) / count;
	for ( after = 0; rows[after] != download; after++ )
		;
	for ( i = count; i > after + 1; i-- )
		rows[i] = rows[i - 1];
	rows[after + 1] = item;
	count++;
	for ( i = 0; i < count; i++ ) {
		rows[i]->window.rectClient.y = top + pitch * i;
		rows[i]->textRect.w = rows[i]->textRect.h = 0;		// measured again
	}
	Menu_UpdatePosition( menu );
}

// Chat Scale goes under Screen Size on System's "Other" tab, as a copy of it
static void UI_NX_AddChatScale( menuDef_t *menu )
{
	itemDef_t		*item, *size, *brightness;
	editFieldDef_t	*edit;
	int				i, n;

	if ( !menu )
		return;
	for ( n = 0; n < NUM_SETTINGS && nxSettings[n].page != PAGE_DISPLAY; n++ )
		;

	size = brightness = NULL;
	for ( i = 0; i < menu->itemCount; i++ ) {
		item = menu->items[i];
		if ( UI_NX_SettingOf( item ) == n )
			return;		// already there
		if ( item->type != ITEM_TYPE_SLIDER || !item->cvar )
			continue;
		if ( !Q_stricmp( item->cvar, "cg_viewsize" ) )
			size = item;
		else if ( !Q_stricmp( item->cvar, "r_gamma" ) )
			brightness = item;
	}
	edit = UI_Alloc( sizeof( editFieldDef_t ) );
	item = size && edit ? UI_NX_Clone( menu, size, NULL ) : NULL;
	if ( !item )
		return;

	memset( edit, 0, sizeof( *edit ) );
	edit->minVal = nxSettings[n].min;
	edit->maxVal = nxSettings[n].max;
	edit->step = nxSettings[n].step;
	item->typeData = edit;
	item->special = -( NX_SPECIAL + n );
	item->cvar = String_Alloc( UI_NX_SliderCvar( n ) );
	item->text = String_Alloc( nxSettings[n].label );
	item->textRect.w = item->textRect.h = 0;		// measured again
	item->window.rectClient.y += brightness ? size->window.rectClient.y - brightness->window.rectClient.y
		: size->window.rectClient.h;
	UI_NX_LoadSlider( n );
	Menu_UpdatePosition( menu );
}

// "Voice Only" goes in a free place among the server list's filters, or under them
static void UI_NX_AddServerFilter( menuDef_t *menu, const char *name, const char *cvar, const char *label, float w )
{
	itemDef_t	*item, *empty = NULL;
	float		x, y, h;
	int			i;

	if ( !menu )
		return;
	for ( i = 0; i < menu->itemCount; i++ ) {
		item = menu->items[i];
		if ( !item->cvar )
			continue;
		if ( !Q_stricmp( item->cvar, cvar ) )
			return;		// already there
		if ( !Q_stricmp( item->cvar, "ui_browserShowEmpty" ) )
			empty = item;
	}
	if ( !empty )
		return;
	h = empty->window.rectClient.h;
	x = y = 0;
	for ( i = 0; i < menu->itemCount; i++ ) {
		item = menu->items[i];
		if ( !item->cvar || Q_stricmpn( item->cvar, "ui_browser", 10 ) )
			continue;
		x = item->window.rectClient.x;
		y = empty->window.rectClient.y;
		if ( UI_NX_RowIsFree( menu, x, y, w, h - 1 ) )
			break;
	}
	if ( i == menu->itemCount ) {
		x = empty->window.rectClient.x;
		for ( y = empty->window.rectClient.y + h; y + h <= menu->window.rect.h; y += 2 ) {
			if ( UI_NX_RowIsFree( menu, x, y, w, h - 1 ) )
				break;
		}
		if ( y + h > menu->window.rect.h )
			return;
	}
	item = UI_NX_Clone( menu, empty, name );
	if ( !item )
		return;
	item->cvar = String_Alloc( cvar );
	item->text = String_Alloc( label );
	item->textRect.w = item->textRect.h = 0;		// measured again
	item->window.rectClient.x = x;
	item->window.rectClient.y = y;
	item->window.rectClient.w = w;
	Menu_UpdatePosition( menu );
}

// Custom User Tracks and Sounds go under the Sound settings, which close up to
// make room for them
static void UI_NX_AddUserAudio( menuDef_t *menu )
{
	static const char	*cvars[] = { "s_volume", "s_musicvolume", "s_khz", "s_doppler",
		"s_userMusic", "s_userSounds" };
	static const char	*labels[] = { "Custom User Tracks:", "Custom User Sounds:" };
	itemDef_t			*rows[ARRAY_LEN( cvars )] = { NULL };
	itemDef_t			*item;
	float				y, pitch;
	int					i, n;

	if ( !menu )
		return;
	for ( i = 0; i < menu->itemCount; i++ ) {
		item = menu->items[i];
		for ( n = 0; item->cvar && n < ARRAY_LEN( cvars ); n++ ) {
			if ( !Q_stricmp( item->cvar, cvars[n] ) )
				rows[n] = item;
		}
	}
	// these are not the menus we know, or they have the rows already
	if ( !rows[0] || !rows[1] || !rows[2] || !rows[3] || rows[4] )
		return;

	// the main menu's rows are further apart than the in-match menu's
	pitch = rows[1]->window.rectClient.y - rows[0]->window.rectClient.y > 20 ? 20 : 16;
	y = rows[0]->window.rectClient.y - ( pitch > 16 ? 3 : 2 );

	for ( n = 4; n < ARRAY_LEN( cvars ); n++ ) {
		rows[n] = UI_NX_Clone( menu, rows[3], NULL );	// a Yes/No like Doppler
		if ( !rows[n] )
			return;
		rows[n]->cvar = String_Alloc( cvars[n] );
		rows[n]->text = String_Alloc( labels[n - 4] );
	}
	for ( n = 0; n < ARRAY_LEN( cvars ); n++, y += pitch ) {
		rows[n]->window.rectClient.y = y;
		rows[n]->window.rectClient.h = pitch;
		if ( rows[n]->textaligny > pitch - 2 )
			rows[n]->textaligny = pitch - 2;
		rows[n]->textRect.w = rows[n]->textRect.h = 0;		// measured again
	}
	Menu_UpdatePosition( menu );
}

// Chat, Kill Feed, the controller icons, Widescreen HUD and Wider View go under Chat
// Scale, like Doppler. All of that tab closes up to make room for them
static void UI_NX_AddWidescreen( menuDef_t *menu )
{
	static const char	*cvars[] = { "con_chatPosition", "con_killPosition", "cl_controllerIcons", "cl_controllerTag",
		"cl_widescreenHud", "cl_widescreenFov" };
	static const char	*positions[] = { "Top", "Bottom", "Hidden" };
	static const char	*icons[] = { "All", "Scoreboard Only", "Nametag Only", "Off" };		// 1, 2, 3 and 0
	static const char	*labels[] = { "Chat:", "Kill Feed:", "Controller Icons:", "Send My Icon:", "Widescreen HUD:", "Wider View:" };
	itemDef_t			*rows[26], *frames[4], *added[ARRAY_LEN( cvars )];
	itemDef_t			*item, *size = NULL, *doppler = NULL;
	multiDef_t			*multi;
	float				top, bottom, pitch;
	int					i, j, count, after, numFrames;

	if ( !menu )
		return;
	for ( i = 0; i < menu->itemCount; i++ ) {
		item = menu->items[i];
		if ( !item->cvar )
			continue;
		if ( !Q_stricmp( item->cvar, cvars[0] ) )
			return;		// already there
		if ( !Q_stricmp( item->cvar, "cg_viewsize" ) )
			size = item;
		else if ( !Q_stricmp( item->cvar, "s_doppler" ) )
			doppler = item;
	}
	if ( !size || !doppler || !size->window.name )
		return;

	// everything on the tab, kept in the order it is on screen
	count = numFrames = 0;
	for ( i = 0; i < menu->itemCount; i++ ) {
		item = menu->items[i];
		if ( !item->window.name || Q_stricmp( item->window.name, size->window.name )
			|| item->type == ITEM_TYPE_BUTTON )
			continue;
		if ( !item->text || !item->text[0] ) {
			// the main menu has a frame around each part, listed from the top
			if ( item->window.border && numFrames < ARRAY_LEN( frames ) )
				frames[numFrames++] = item;
			continue;
		}
		if ( count + ARRAY_LEN( cvars ) >= ARRAY_LEN( rows ) )
			return;
		for ( j = count; j > 0 && rows[j - 1]->window.rectClient.y > item->window.rectClient.y; j-- )
			rows[j] = rows[j - 1];
		rows[j] = item;
		count++;
	}
	for ( after = 0; after < count && rows[after] != size; after++ )
		;
	after++;
	if ( after < count && UI_NX_SettingOf( rows[after] ) >= 0 )
		after++;		// Chat Scale

	for ( i = 0; i < ARRAY_LEN( cvars ); i++ ) {
		added[i] = UI_NX_Clone( menu, doppler, NULL );
		if ( !added[i] )
			return;
		added[i]->cvar = String_Alloc( cvars[i] );
		added[i]->text = String_Alloc( labels[i] );
		added[i]->textRect.w = added[i]->textRect.h = 0;		// measured again
		if ( i > 2 )
			continue;		// Yes or No
		multi = UI_Alloc( sizeof( multiDef_t ) );
		if ( !multi )
			return;
		memset( multi, 0, sizeof( *multi ) );
		multi->count = i == 2 ? ARRAY_LEN( icons ) : ARRAY_LEN( positions );
		for ( j = 0; j < multi->count; j++ ) {
			multi->cvarList[j] = String_Alloc( i == 2 ? icons[j] : positions[j] );
			multi->cvarValue[j] = i == 2 ? ( j + 1 ) % 4 : j;
		}
		added[i]->type = ITEM_TYPE_MULTI;
		added[i]->typeData = multi;
	}
	top = rows[0]->window.rectClient.y;
	bottom = rows[count - 1]->window.rectClient.y;
	for ( i = count - 1; i >= after; i-- )
		rows[i + ARRAY_LEN( cvars )] = rows[i];
	for ( i = 0; i < ARRAY_LEN( cvars ); i++ )
		rows[after + i] = added[i];
	count += ARRAY_LEN( cvars );

	// the in-match menu is smaller, but has some room left at the bottom
	if ( bottom - top < 250 )
		bottom += 15;
	pitch = ( bottom - top ) / ( count - 1 );
	for ( i = 0; i < count; i++ ) {
		rows[i]->window.rectClient.y = top + pitch * i;
		if ( rows[i]->window.rectClient.h > pitch )
			rows[i]->window.rectClient.h = pitch;
		if ( rows[i]->textaligny > pitch - 2 )
			rows[i]->textaligny = pitch - 2;
		rows[i]->textRect.w = rows[i]->textRect.h = 0;		// measured again
	}
	// each frame starts at its part's title
	for ( i = 0, j = 0; i < count && j < numFrames; i++ ) {
		if ( rows[i]->cvar || !( rows[i]->window.flags & WINDOW_DECORATION ) )
			continue;
		if ( j ) {
			top = rows[i]->window.rectClient.y + 1;
			frames[j]->window.rectClient.h += frames[j]->window.rectClient.y - top;
			frames[j]->window.rectClient.y = top;
			frames[j - 1]->window.rectClient.h = top - 2 - frames[j - 1]->window.rectClient.y;
		}
		j++;
	}
	Menu_UpdatePosition( menu );
}

// Frame Pacing, Merge Lightmaps and CPU Warmup go under the Graphics settings, which close
// up to make room for them. "Apply" there restarts the video, so it says that
static void UI_NX_AddGraphics( menuDef_t *menu )
{
	static const char	*cvars[] = { "ui_glCustom", "r_gldriver", "r_allowExtensions", "ui_videomode",
		"r_colorbits", "r_fullscreen", "r_vertexlight", "r_lodbias", "r_picmip", "r_texturebits",
		"r_texturemode", "r_ext_compressed_textures", "cl_framePacing", "r_mergeLightmaps", "r_smpWarmup" };
	static const char	*pacing[] = { "Off", "Split-Screen", "Always" };
	itemDef_t			*rows[ARRAY_LEN( cvars )] = { NULL };
	itemDef_t			*item, *apply = NULL;
	multiDef_t			*choices, *warmup;
	float				y, pitch;
	int					i, n;

	if ( !menu )
		return;
	for ( i = 0; i < menu->itemCount; i++ ) {
		item = menu->items[i];
		if ( item->action && item->text && !Q_stricmp( item->text, "Apply" ) )
			apply = item;
		// (one of these has a space after it in Team Arena's files)
		for ( n = 0; item->cvar && n < ARRAY_LEN( cvars ); n++ ) {
			if ( !Q_stricmpn( item->cvar, cvars[n], strlen( cvars[n] ) ) )
				rows[n] = item;
		}
	}
	// these are not the menus we know, or they have the rows already
	for ( n = 0; n < ARRAY_LEN( cvars ); n++ ) {
		if ( ( rows[n] != NULL ) != ( n < 12 ) )
			return;
	}
	choices = UI_Alloc( sizeof( multiDef_t ) );
	warmup = UI_Alloc( sizeof( multiDef_t ) );
	if ( !choices || !warmup )
		return;

	// the first has choices like Lighting, the second is a Yes/No like Fullscreen
	rows[12] = UI_NX_Clone( menu, rows[6], NULL );
	rows[13] = UI_NX_Clone( menu, rows[5], NULL );
	rows[14] = UI_NX_Clone( menu, rows[6], NULL );
	if ( !rows[12] || !rows[13] || !rows[14] )
		return;
	memset( choices, 0, sizeof( *choices ) );
	for ( choices->count = 0; choices->count < ARRAY_LEN( pacing ); choices->count++ ) {
		choices->cvarList[choices->count] = String_Alloc( pacing[choices->count] );
		choices->cvarValue[choices->count] = choices->count;
	}
	rows[12]->typeData = choices;
	rows[12]->text = String_Alloc( "Frame Pacing:" );
	rows[13]->text = String_Alloc( "Merge Lightmaps:" );
	memset( warmup, 0, sizeof( *warmup ) );
	warmup->count = 2;
	warmup->cvarList[0] = String_Alloc( "Off" );
	warmup->cvarList[1] = String_Alloc( "On" );
	warmup->cvarValue[1] = 2;
	rows[14]->typeData = warmup;
	rows[14]->text = String_Alloc( "CPU Warmup:" );
	for ( n = 12; n < ARRAY_LEN( cvars ); n++ ) {
		rows[n]->cvar = String_Alloc( cvars[n] );
		rows[n]->action = NULL;		// they aren't part of "Quality"
	}

	// the main menu's rows are further apart than the in-match menu's
	pitch = rows[1]->window.rectClient.y - rows[0]->window.rectClient.y > 20 ? 20 : 16;
	y = rows[0]->window.rectClient.y - ( pitch > 17 ? 10 : 3 );
	for ( n = 0; n < ARRAY_LEN( cvars ); n++, y += pitch ) {
		rows[n]->window.rectClient.y = y;
		if ( rows[n]->window.rectClient.h > pitch )
			rows[n]->window.rectClient.h = pitch;
		if ( rows[n]->textaligny > pitch - 2 )
			rows[n]->textaligny = pitch - 2;
		rows[n]->textRect.w = rows[n]->textRect.h = 0;		// measured again
	}
	if ( apply ) {
		apply->text = String_Alloc( "Restart Video" );
		apply->textRect.w = apply->textRect.h = 0;
		if ( pitch == 16 ) {	// the in-match menu's button is too small for that
			apply->window.rectClient.x -= 10;
			apply->window.rectClient.w += 20;
			apply->textalignx += 10;
		}
		// last in the list too, so that Down from it goes back to the top
		for ( i = 0; i < menu->itemCount && menu->items[i] != apply; i++ )
			;
		for ( ; i < menu->itemCount - 1; i++ )
			menu->items[i] = menu->items[i + 1];
		menu->items[i] = apply;
	}
	Menu_UpdatePosition( menu );
}

// the rows of the Switch screen's four tabs, and the line that explains one
static void UI_NX_AddPages( menuDef_t *menu, const char *group, float x, float y, float w,
	float h, float column, float scale, float helpY )
{
	itemDef_t	*item;
	float		row;
	int			page, i;

	for ( page = 0; page < NUM_PAGES; page++ ) {
		float pitch = h;

		if ( page == PAGE_JOYCON ) {
			int lines = 1;	// the gap above the reset buttons

			for ( i = 0; i < NUM_SETTINGS; i++ )
				if ( nxSettings[i].page == page )
					lines++;
			if ( y + lines * h > helpY )
				pitch = ( helpY - y ) / lines;
		}
		row = y;
		for ( i = 0; i < NUM_SETTINGS; i++ ) {
			if ( nxSettings[i].page != page )
				continue;
			if ( nxSettings[i].kind == NX_RESETALL )
				row += pitch;
			item = UI_NX_Setting( menu, i, x, row, w, pitch, column, scale, va( "nxp%i", page ) );
			if ( item ) {
				item->window.group = String_Alloc( group );
				item->window.flags &= ~WINDOW_VISIBLE;
			}
			row += pitch;
		}
	}

	item = UI_NX_Label( menu, 0, helpY, x + w, 14, NULL );
	if ( item ) {
		item->window.name = String_Alloc( "nxhelp" );
		item->window.group = String_Alloc( group );
		item->cvar = String_Alloc( "nx_help" );
		item->textscale = 0.2f;
		item->textaligny = 11;
		item->window.flags &= ~WINDOW_VISIBLE;
		UI_NX_Color( item->window.foreColor, 0.8f, 0.8f, 0.8f, 1 );
	}
}

// Setup > Switch
static void UI_NX_BuildPanel( void )
{
	static const char	*parts[] = { "window", "keyBindStatus", "yesno_message", "slider_message" };
	menuDef_t			*controls, *menu;
	itemDef_t			*item;
	const char			*label;
	char				command[32];
	float				x;
	int					i, j;

	controls = Menus_FindByName( "control_menu" );
	if ( !controls || Menus_FindByName( "switch_menu" ) )
		return;
	menu = Menu_NewEmpty();
	if ( !menu )
		return;

	menu->window = controls->window;
	menu->window.name = String_Alloc( "switch_menu" );
	menu->window.flags &= ~( WINDOW_VISIBLE | WINDOW_HASFOCUS );
	menu->fadeClamp = controls->fadeClamp;
	menu->fadeCycle = controls->fadeCycle;
	menu->fadeAmount = controls->fadeAmount;
	Vector4Copy( controls->focusColor, menu->focusColor );
	Vector4Copy( controls->disableColor, menu->disableColor );
	UI_NX_DisabledColor( menu );
	menu->onOpen = String_Alloc( "setitemcolor fadebox backcolor 0 0 0 1 ; fadeout fadebox ; uiScript loadControls ; uiScript nxPage 0 ; " );
	menu->onClose = String_Alloc( "uiScript saveControls ; " );
	menu->onESC = String_Alloc( "close switch_menu ; close setup_menu ; open main ; " );

	// the panel and the hints along its top
	for ( i = 0; i < ARRAY_LEN( parts ); i++ )
		UI_NX_Clone( menu, Menu_FindItemByName( controls, parts[i] ), NULL );

	UI_NX_AddPages( menu, "nxrows", 99, 40, 256, 20, 128, 0.3f, 372 );

	// tabs along the bottom, made of the same pieces as "Look" and the rest
	for ( i = 0; i <= NUM_PAGES; i++ ) {
		label = i < NUM_PAGES ? nxTabNames[i] : "Defaults";
		// (not va, which would be overwritten before this is used)
		if ( i < NUM_PAGES )
			Com_sprintf( command, sizeof( command ), "nxPage %i", i );
		else
			Q_strncpyz( command, "nxDefaults", sizeof( command ) );
		x = 16 + i * 88;

		for ( j = 0; j < controls->itemCount; j++ ) {
			item = controls->items[j];
			if ( !item->window.name || Q_stricmp( item->window.name, "ctr_look" ) )
				continue;
			item = UI_NX_Clone( menu, item, va( "nxtab%i", i ) );
			if ( !item )
				continue;
			// the two end pieces keep their places at the sides of the middle
			if ( item->window.rectClient.w < 20 ) {
				UI_NX_Place( item, item->window.rectClient.x < 17 ? x - 12 : x + 59,
					item->window.rectClient.y, item->window.rectClient.w, item->window.rectClient.h );
				continue;
			}
			UI_NX_Place( item, x, item->window.rectClient.y, 60, item->window.rectClient.h );
			if ( item->window.flags & WINDOW_DECORATION )
				continue;
			item->text = String_Alloc( label );
			item->textscale = 0.26f;
			item->textalignx = 30;
			item->special = -( i + 1 );
			item->action = String_Alloc( va( "play \"sound/misc/kcaction.wav\" ; uiScript %s ; ", command ) );
			item->mouseEnter = String_Alloc( va( "setitemcolor nxtab%i backcolor .1 .37 .1 1 ; ", i ) );
			item->mouseExit = String_Alloc( va( "setitemcolor nxtab%i backcolor .37 .1 .1 1 ; ", i ) );
		}

		// menus without those pieces get plain buttons
		if ( !Menu_FindItemByName( menu, va( "nxtab%i", i ) ) ) {
			item = UI_NX_Button( menu, x, 395, 60, 26, label, command );
			if ( item ) {
				item->window.name = String_Alloc( va( "nxtab%i", i ) );
				item->special = -( i + 1 );
			}
		}
	}

	// last, as it fades in over everything
	UI_NX_Clone( menu, Menu_FindItemByName( controls, "fadebox" ), NULL );
	Menu_UpdatePosition( menu );
}

/*
=================
Split-Screen

A panel listing the players, and a pop-up for the one picked: the ordinary
Player, Controls and Switch screens, with that player's settings loaded by the
engine ("splitprofile") while they are open.
=================
*/

// each player's color, as their cursor has it (cl_nxcursor.c)
static const vec4_t	nxSplitColors[SPLIT_PLAYERS] = {
	{ 1.00f, 0.00f, 0.00f, 1.00f },		// red
	{ 1.00f, 0.88f, 0.00f, 1.00f },		// yellow
	{ 0.00f, 0.86f, 0.00f, 1.00f },		// green
	{ 0.16f, 0.51f, 1.00f, 1.00f }		// blue
};

// scripts of Team Arena's own menus, with something of ours before or after
static char *UI_NX_Around( const char *before, const char *script, const char *after )
{
	char	buffer[1024];

	Com_sprintf( buffer, sizeof( buffer ), "%s%s ; %s", before, script ? script : "", after );
	return (char *)String_Alloc( buffer );
}

// their screens go back to Split-Screen instead of where they usually go
static void UI_NX_SplitHookScreens( void )
{
	static const char	*screens[] = { "control_menu", "switch_menu", "player_menu" };
	menuDef_t			*menu;
	itemDef_t			*item;
	int					i, j;

	for ( i = 0; i < ARRAY_LEN( screens ); i++ ) {
		menu = Menus_FindByName( screens[i] );
		if ( !menu || Menu_FindItemByName( menu, "nx_split_hooked" ) )
			continue;
		if ( menu->onESC )
			menu->onESC = UI_NX_Around( "", menu->onESC, "uiScript nxSplitReturn ; " );
		for ( j = 0; j < menu->itemCount; j++ ) {
			item = menu->items[j];
			if ( item->window.name && item->action && !Q_stricmpn( item->window.name, "back", 4 ) )
				item->action = UI_NX_Around( "", item->action, "uiScript nxSplitReturn ; " );
		}
		item = UI_NX_Item( menu, ITEM_TYPE_TEXT, 0, 0, 0, 0, NULL );
		if ( item ) {
			item->window.name = String_Alloc( "nx_split_hooked" );
			item->window.flags = WINDOW_DECORATION;
		}
	}
}

// sets of settings with a name, which a player can use on any controller
static void UI_NX_AddProfiles( void )
{
	menuDef_t	*popup;
	itemDef_t	*item;
	int			i;

	popup = UI_NX_Popup( "nx_profiles", 207, 60, 400, 350 );
	if ( popup ) {
		item = UI_NX_Label( popup, 0, 12, 400, 24, "Profiles" );
		if ( item )
			item->textscale = 0.35f;
		// one column, or two when there are too many for that
		for ( i = 0; i < MAX_PROFILES; i++ ) {
			item = UI_NX_Button( popup, 20, 44 + ( i % 8 ) * 27, 170, 23, "", "nxNone" );
			if ( item ) {
				item->window.name = String_Alloc( va( "nxprofile%i", i ) );
				item->action = String_Alloc( va( "play \"sound/misc/menu1.wav\" ; uiScript nxProfilePick %i ; ", i ) );
			}
		}
		item = UI_NX_Label( popup, 0, 120, 400, 20, "A profile is all of a player's settings." );
		if ( item )
			item->window.name = String_Alloc( "nxnone1" );
		item = UI_NX_Label( popup, 0, 144, 400, 20, "Use it on any controller later." );
		if ( item )
			item->window.name = String_Alloc( "nxnone2" );
		item = UI_NX_Button( popup, 120, 266, 160, 26, "Save As New", "nxProfileNew" );
		if ( item )
			item->window.name = String_Alloc( "nxadd" );
		item = UI_NX_Label( popup, 0, 294, 400, 18, "" );
		if ( item ) {
			item->window.name = String_Alloc( "nxinuse" );
			item->textscale = 0.2f;
		}
		UI_NX_Button( popup, 150, 316, 100, 24, "Back", "nxBack" );
		Menu_PostParse( popup );
	}

	popup = UI_NX_Popup( "nx_profile", 277, 110, 260, 230 );
	if ( popup ) {
		item = UI_NX_Label( popup, 0, 12, 260, 24, "" );
		if ( item ) {
			item->window.name = String_Alloc( "nxname" );
			item->textscale = 0.35f;
		}
		item = UI_NX_Label( popup, 0, 38, 260, 18, "" );
		if ( item ) {
			item->window.name = String_Alloc( "nxfor" );
			item->textscale = 0.2f;
		}
		item = UI_NX_Button( popup, 50, 64, 160, 28, "Use", "nxProfileUse" );
		if ( item )
			item->window.name = String_Alloc( "nxfirst" );
		UI_NX_Button( popup, 50, 98, 160, 28, "Save", "nxProfileSave" );
		UI_NX_Button( popup, 50, 132, 160, 28, "Delete", "nxProfileDelete" );
		UI_NX_Button( popup, 80, 188, 100, 26, "Back", "nxBack" );
		Menu_PostParse( popup );
	}

	popup = UI_NX_Popup( "nx_profilenew", 257, 140, 300, 150 );
	if ( popup ) {
		UI_NX_Label( popup, 0, 14, 300, 22, "New Profile" );
		item = UI_NX_Item( popup, ITEM_TYPE_EDITFIELD, 20, 52, 260, 24, "Name:" );
		if ( item ) {
			item->cvar = String_Alloc( "nx_profile_name" );
			item->textalignment = ITEM_ALIGN_RIGHT;
			item->textalignx = 70;
			if ( item->typeData )
				((editFieldDef_t *)item->typeData)->maxChars = PROFILE_NAME - 1;
		}
		item = UI_NX_Button( popup, 160, 100, 100, 24, "Save", "nxProfileAdd" );
		if ( item )
			item->window.name = String_Alloc( "nxfirst" );
		UI_NX_Button( popup, 40, 100, 100, 24, "Back", "nxBack" );
		Menu_PostParse( popup );
	}

	popup = UI_NX_Popup( "nx_profileask", 257, 140, 300, 150 );
	if ( popup ) {
		item = UI_NX_Label( popup, 0, 14, 300, 22, "" );
		if ( item )
			item->window.name = String_Alloc( "nxask" );
		item = UI_NX_Label( popup, 0, 50, 300, 20, "" );
		if ( item ) {
			item->window.name = String_Alloc( "nxonly" );
			item->textscale = 0.22f;
		}
		UI_NX_Button( popup, 40, 100, 100, 24, "Yes", "nxProfileYes" );
		item = UI_NX_Button( popup, 160, 100, 100, 24, "No", "nxBack" );
		if ( item )
			item->window.name = String_Alloc( "nxno" );
		Menu_PostParse( popup );
	}
}

static void UI_NX_AddSplitPanel( void )
{
	menuDef_t	*controls, *menu, *popup;
	itemDef_t	*item;
	int			i;

	controls = Menus_FindByName( "control_menu" );
	if ( !controls || Menus_FindByName( "split_menu" ) )
		return;
	menu = Menu_NewEmpty();
	if ( !menu )
		return;

	menu->window = controls->window;
	menu->window.name = String_Alloc( "split_menu" );
	menu->window.flags &= ~( WINDOW_VISIBLE | WINDOW_HASFOCUS );
	menu->fadeClamp = controls->fadeClamp;
	menu->fadeCycle = controls->fadeCycle;
	menu->fadeAmount = controls->fadeAmount;
	Vector4Copy( controls->focusColor, menu->focusColor );
	menu->onOpen = String_Alloc( "setitemcolor fadebox backcolor 0 0 0 1 ; fadeout fadebox ; " );
	menu->onESC = String_Alloc( "close split_menu ; close setup_menu ; open main ; " );

	UI_NX_Clone( menu, Menu_FindItemByName( controls, "window" ), NULL );

	item = UI_NX_Label( menu, 0, 14, 443, 26, "Split-Screen" );
	if ( item )
		item->textscale = 0.4f;
	UI_NX_Button( menu, 111, 46, 220, 26, "Connect Controllers", "nxControllers" );
	UI_NX_Button( menu, 111, 76, 220, 26, "Lobby", "nxLobby" );
	UI_NX_Button( menu, 111, 106, 220, 26, "Options", "nxSplitOptions" );

	for ( i = 0; i < SPLIT_PLAYERS; i++ ) {
		item = UI_NX_Button( menu, 111, 140 + i * 62, 220, 28, va( "Player %i", i + 1 ), "nxNone" );
		if ( item ) {
			item->window.name = String_Alloc( va( "nxplayer%i", i ) );
			// (not va inside the argument, which would be overwritten)
			item->action = String_Alloc( va( "play \"sound/misc/menu1.wav\" ; uiScript nxSplitPick %i ; ", i + 1 ) );
			// a shadow keeps their color readable on the button
			item->textStyle = ITEM_TEXTSTYLE_SHADOWED;
			item->window.borderSize = 2;
		}
		item = UI_NX_Label( menu, 0, 169 + i * 62, 443, 18, "Not Connected" );
		if ( item ) {
			item->window.name = String_Alloc( va( "nxdevice%i", i ) );
			item->textscale = 0.2f;
		}
	}
	UI_NX_Clone( menu, Menu_FindItemByName( controls, "fadebox" ), NULL );
	Menu_UpdatePosition( menu );

	popup = UI_NX_Popup( "nx_splitoptions", 217, 120, 380, 192 );
	if ( popup ) {
		UI_NX_Label( popup, 0, 12, 380, 24, "Split-Screen Options" );
		item = UI_NX_Button( popup, 12, 54, 356, 28, "Player 1 Uses: Controller", "nxKeyboard" );
		if ( item )
			item->window.name = String_Alloc( "nxkeyboard" );
		item = UI_NX_Button( popup, 12, 92, 356, 28, "3-player panel: Scoreboard", "nxSplitPanel" );
		if ( item )
			item->window.name = String_Alloc( "nxsplitpanel" );
		item = UI_NX_Button( popup, 140, 146, 100, 26, "Back", "nxBack" );
		if ( item )
			item->window.name = String_Alloc( "nxoptionsback" );
		Menu_PostParse( popup );
	}

	// the picked player's page
	popup = UI_NX_Popup( "nx_splitpop", 277, 60, 260, 340 );
	if ( popup ) {
		item = UI_NX_Label( popup, 0, 12, 260, 24, "Player" );
		if ( item ) {
			item->window.name = String_Alloc( "nxwho" );
			item->textscale = 0.35f;
		}
		item = UI_NX_Label( popup, 0, 38, 260, 18, "" );
		if ( item ) {
			item->window.name = String_Alloc( "nxwhodevice" );
			item->textscale = 0.2f;
		}
		item = UI_NX_Button( popup, 50, 64, 160, 28, "Player", "nxSplitOpen player_menu" );
		if ( item )
			item->window.name = String_Alloc( "nxfirst" );
		UI_NX_Button( popup, 50, 98, 160, 28, "Controls", "nxSplitOpen control_menu" );
		UI_NX_Button( popup, 50, 132, 160, 28, "Switch", "nxSplitOpen switch_menu" );
		UI_NX_Button( popup, 50, 166, 160, 28, "Profile", "nxProfiles" );
		item = UI_NX_Button( popup, 50, 200, 160, 28, "Disconnect", "nxSplitAskOff" );
		if ( item )
			item->window.name = String_Alloc( "nxsplitoff" );
		item = UI_NX_Button( popup, 50, 234, 160, 28, "Defaults", "nxSplitAsk" );
		if ( item )
			item->window.name = String_Alloc( "nxsplitdefaults" );
		item = UI_NX_Label( popup, 0, 270, 260, 18, "" );
		if ( item ) {
			item->window.name = String_Alloc( "nxinuse" );
			item->textscale = 0.2f;
		}
		UI_NX_Button( popup, 80, 298, 100, 26, "Back", "nxBack" );
		Menu_PostParse( popup );
	}

	UI_NX_AddProfiles();

	popup = UI_NX_Popup( "nx_splitreset", 257, 140, 300, 150 );
	if ( popup ) {
		UI_NX_Label( popup, 0, 14, 300, 22, "Set To Defaults?" );
		item = UI_NX_Label( popup, 0, 50, 300, 20, "" );
		if ( item ) {
			item->window.name = String_Alloc( "nxonly" );
			item->textscale = 0.22f;
		}
		UI_NX_Button( popup, 40, 100, 100, 24, "Yes", "nxSplitReset" );
		item = UI_NX_Button( popup, 160, 100, 100, 24, "No", "nxBack" );
		if ( item )
			item->window.name = String_Alloc( "nxno" );
		Menu_PostParse( popup );
	}

	popup = UI_NX_Popup( "nx_splitdisconnect", 257, 140, 300, 150 );
	if ( popup ) {
		UI_NX_Label( popup, 0, 14, 300, 22, "Disconnect Controller?" );
		item = UI_NX_Label( popup, 0, 50, 300, 20, "Press a button on it to reconnect." );
		if ( item )
			item->textscale = 0.22f;
		UI_NX_Button( popup, 40, 100, 100, 24, "Yes", "nxSplitOff" );
		item = UI_NX_Button( popup, 160, 100, 100, 24, "No", "nxBack" );
		if ( item )
			item->window.name = String_Alloc( "nxno" );
		Menu_PostParse( popup );
	}
}

static void UI_NX_SplitText( menuDef_t *menu, const char *name, const char *text )
{
	itemDef_t	*item;

	item = menu ? Menu_FindItemByName( menu, name ) : NULL;
	if ( item && ( !item->text || strcmp( item->text, text ) ) ) {
		item->text = String_Alloc( text );
		item->textRect.w = 0;		// so that it is centered again
	}
}

// the controller of a player, "" if they have none
static const char *UI_NX_SplitDevice( int player )
{
	static char	device[32];

	trap_Cvar_VariableStringBuffer( va( "nx_split_player%i", player ), device, sizeof( device ) );
	return device;
}

// puts player 1's settings back, after whatever is open has saved the other's
static void UI_NX_SplitEnd( void )
{
	nxSplitAway = qfalse;
	if ( !trap_Cvar_VariableValue( "nx_split_editing" ) )
		return;
	Menus_CloseByName( "control_menu" );
	Menus_CloseByName( "switch_menu" );
	Menus_CloseByName( "player_menu" );
	trap_Cmd_ExecuteText( EXEC_NOW, "splitprofile 0\n" );
	UI_NX_RefreshPlayer();
}

// only a controller that is there and isn't part of the console can be turned off
static void UI_NX_SplitShowOff( menuDef_t *popup )
{
	const char	*device = UI_NX_SplitDevice( nxSplitPlayer );
	itemDef_t	*item = Menu_FindItemByName( popup, "nxsplitoff" );

	UI_NX_SplitText( popup, "nxwhodevice", device[0] ? device : "Not Connected" );
	if ( !item )
		return;
	if ( device[0] && Q_stricmp( device, "Handheld" ) && Q_stricmp( device, "Keyboard and Mouse" ) )
		item->window.flags |= WINDOW_VISIBLE;
	else
		item->window.flags &= ~( WINDOW_VISIBLE | WINDOW_HASFOCUS );
}

// has the engine look up the profiles, and which one the player uses
static void UI_NX_ProfileLookUp( void )
{
	const char	*text;
	char		list[MAX_PROFILES * PROFILE_NAME + 1];
	char		*name, *next;

	trap_Cmd_ExecuteText( EXEC_NOW, va( "nx_profiles %i\n", nxSplitPlayer ) );

	nxProfileCount = 0;
	trap_Cvar_VariableStringBuffer( "nx_profile_list", list, sizeof( list ) );
	for ( name = list; name && *name && nxProfileCount < MAX_PROFILES; name = next ) {
		next = strchr( name, '/' );
		if ( next )
			*next++ = '\0';
		Q_strncpyz( nxProfiles[nxProfileCount++], name, PROFILE_NAME );
	}

	trap_Cvar_VariableStringBuffer( "nx_profile_current", nxProfileInUse, sizeof( nxProfileInUse ) );
	text = "No profile in use";
	if ( nxProfileInUse[0] )
		text = va( trap_Cvar_VariableValue( "nx_profile_changed" ) ? "Profile: %s (changed since)" : "Profile: %s",
			nxProfileInUse );
	UI_NX_SplitText( Menus_FindByName( "nx_splitpop" ), "nxinuse", text );
	UI_NX_SplitText( Menus_FindByName( "nx_profiles" ), "nxinuse", text );
}

static void UI_NX_ShowItem( itemDef_t *item, qboolean show )
{
	if ( !item )
		return;
	if ( show )
		item->window.flags |= WINDOW_VISIBLE;
	else
		item->window.flags &= ~( WINDOW_VISIBLE | WINDOW_HASFOCUS );
}

// puts them in their pop-up, starting on the one in use
static void UI_NX_ProfileList( void )
{
	menuDef_t	*popup;
	itemDef_t	*item, *start;
	const char	*name;
	int			i;

	UI_NX_ProfileLookUp();
	popup = Menus_FindByName( "nx_profiles" );
	if ( !popup )
		return;
	start = Menu_FindItemByName( popup, nxProfileCount ? "nxprofile0" : "nxadd" );
	for ( i = 0; i < MAX_PROFILES; i++ ) {
		name = va( "nxprofile%i", i );
		item = Menu_FindItemByName( popup, name );
		if ( !item )
			continue;
		UI_NX_ShowItem( item, i < nxProfileCount );
		if ( i >= nxProfileCount )
			continue;
		item->window.rectClient.x = nxProfileCount > 8 ? ( i < 8 ? 20 : 210 ) : 115;
		item->text = String_Alloc( nxProfiles[i] );
		item->textRect.w = 0;		// so that it is centered again
		if ( !Q_stricmp( nxProfiles[i], nxProfileInUse ) )
			start = item;
	}
	UI_NX_ShowItem( Menu_FindItemByName( popup, "nxnone1" ), !nxProfileCount );
	UI_NX_ShowItem( Menu_FindItemByName( popup, "nxnone2" ), !nxProfileCount );
	UI_NX_ShowItem( Menu_FindItemByName( popup, "nxadd" ), nxProfileCount < MAX_PROFILES );
	Menu_UpdatePosition( popup );
	UI_NX_Highlight( popup, start );
}

// closes what is open on top of the list or the player's page
static void UI_NX_ProfileClose( const char *name )
{
	menuDef_t	*popup;

	popup = Menus_FindByName( name );
	if ( popup && ( popup->window.flags & WINDOW_VISIBLE ) )
		UI_NX_Back( popup );
}

static void UI_NX_ProfileAsk( qboolean deleting )
{
	menuDef_t	*popup;

	popup = Menus_FindByName( "nx_profileask" );
	if ( !popup )
		return;
	nxProfileDeleting = deleting;
	UI_NX_SplitText( popup, "nxask", deleting ? "Delete Profile?" : "Replace Profile?" );
	UI_NX_SplitText( popup, "nxonly", deleting ? nxProfile
		: va( "%s gets Player %i's settings.", nxProfile, nxSplitPlayer ) );
	UI_NX_Show( popup );
	UI_NX_Highlight( popup, Menu_FindItemByName( popup, "nxno" ) );
}

static void UI_NX_ProfileSave( void )
{
	trap_Cmd_ExecuteText( EXEC_NOW, va( "nx_profile save %i \"%s\"\n", nxSplitPlayer, nxProfile ) );
	UI_NX_ProfileClose( "nx_profileask" );
	UI_NX_ProfileClose( "nx_profile" );
	UI_NX_ProfileClose( "nx_profilenew" );
	UI_NX_ProfileList();
}

// the name that was typed for a new one, as a file can be called
static void UI_NX_ProfileTyped( void )
{
	char	from[MAX_CVAR_VALUE_STRING];
	int		i, length;

	trap_Cvar_VariableStringBuffer( "nx_profile_name", from, sizeof( from ) );
	length = 0;
	for ( i = 0; from[i] && length < PROFILE_NAME - 1; i++ ) {
		if ( ( from[i] >= 'a' && from[i] <= 'z' ) || ( from[i] >= 'A' && from[i] <= 'Z' )
			|| ( from[i] >= '0' && from[i] <= '9' ) || from[i] == '-' || from[i] == '_'
			|| ( from[i] == ' ' && length && nxProfile[length - 1] != ' ' ) )
			nxProfile[length++] = from[i];
	}
	while ( length && nxProfile[length - 1] == ' ' )
		length--;
	nxProfile[length] = '\0';
}

static qboolean UI_NX_ProfileScript( const char *name, char **args )
{
	menuDef_t	*popup;
	int			i;

	if ( !Q_stricmp( name, "nxProfiles" ) ) {
		popup = Menus_FindByName( "nx_profiles" );
		if ( popup ) {
			UI_NX_Show( popup );
			UI_NX_ProfileList();
		}
	} else if ( !Q_stricmp( name, "nxProfilePick" ) ) {
		popup = Menus_FindByName( "nx_profile" );
		if ( popup && Int_Parse( args, &i ) && i >= 0 && i < nxProfileCount ) {
			Q_strncpyz( nxProfile, nxProfiles[i], sizeof( nxProfile ) );
			UI_NX_SplitText( popup, "nxname", nxProfile );
			UI_NX_SplitText( popup, "nxfor", va( "For Player %i", nxSplitPlayer ) );
			UI_NX_Show( popup );
			UI_NX_Highlight( popup, Menu_FindItemByName( popup, "nxfirst" ) );
		}
	} else if ( !Q_stricmp( name, "nxProfileNew" ) ) {
		popup = Menus_FindByName( "nx_profilenew" );
		if ( popup ) {
			UI_NX_Show( popup );
			UI_NX_Highlight( popup, Menu_FindItemByName( popup, "nxfirst" ) );
		}
	} else if ( !Q_stricmp( name, "nxProfileAdd" ) ) {
		UI_NX_ProfileTyped();
		if ( !nxProfile[0] )
			return qtrue;
		for ( i = 0; i < nxProfileCount; i++ ) {
			if ( !Q_stricmp( nxProfiles[i], nxProfile ) ) {
				UI_NX_ProfileAsk( qfalse );
				return qtrue;
			}
		}
		UI_NX_ProfileSave();
	} else if ( !Q_stricmp( name, "nxProfileUse" ) ) {
		trap_Cmd_ExecuteText( EXEC_NOW, va( "nx_profile use %i \"%s\"\n", nxSplitPlayer, nxProfile ) );
		UI_NX_RefreshPlayer();
		UI_NX_ProfileClose( "nx_profile" );
		UI_NX_ProfileClose( "nx_profiles" );
		UI_NX_ProfileLookUp();
	} else if ( !Q_stricmp( name, "nxProfileSave" ) ) {
		// their own is what they mean to change
		if ( Q_stricmp( nxProfile, nxProfileInUse ) )
			UI_NX_ProfileAsk( qfalse );
		else
			UI_NX_ProfileSave();
	} else if ( !Q_stricmp( name, "nxProfileDelete" ) ) {
		UI_NX_ProfileAsk( qtrue );
	} else if ( !Q_stricmp( name, "nxProfileYes" ) ) {
		if ( !nxProfileDeleting ) {
			UI_NX_ProfileSave();
			return qtrue;
		}
		trap_Cmd_ExecuteText( EXEC_NOW, va( "nx_profile delete \"%s\"\n", nxProfile ) );
		UI_NX_ProfileClose( "nx_profileask" );
		UI_NX_ProfileClose( "nx_profile" );
		UI_NX_ProfileList();
	} else {
		return qfalse;
	}
	return qtrue;
}

static void UI_NX_SplitPopup( void )
{
	menuDef_t	*popup;
	itemDef_t	*item;

	popup = Menus_FindByName( "nx_splitpop" );
	if ( !popup )
		return;
	UI_NX_ProfileLookUp();
	UI_NX_SplitText( popup, "nxwho", va( "Player %i", nxSplitPlayer ) );
	item = Menu_FindItemByName( popup, "nxwho" );
	if ( item && nxSplitPlayer >= 1 && nxSplitPlayer <= SPLIT_PLAYERS )
		Vector4Copy( nxSplitColors[nxSplitPlayer - 1], item->window.foreColor );
	UI_NX_SplitShowOff( popup );
	// Setup > Defaults is player 1's
	item = Menu_FindItemByName( popup, "nxsplitdefaults" );
	if ( item ) {
		if ( nxSplitPlayer > 1 )
			item->window.flags |= WINDOW_VISIBLE;
		else
			item->window.flags &= ~WINDOW_VISIBLE;
	}
	UI_NX_Show( popup );
	UI_NX_Highlight( popup, Menu_FindItemByName( popup, "nxfirst" ) );
}

static void UI_NX_SplitOpen( const char *screen )
{
	menuDef_t	*popup;

	popup = Menus_FindByName( "nx_splitpop" );
	if ( popup && ( popup->window.flags & WINDOW_VISIBLE ) )
		UI_NX_Back( popup );
	if ( nxSplitPlayer > 1 ) {
		trap_Cmd_ExecuteText( EXEC_NOW, va( "splitprofile %i\n", nxSplitPlayer ) );
		UI_NX_RefreshPlayer();
	}
	nxSplitAway = qtrue;
	Menus_CloseByName( "split_menu" );
	if ( !Q_stricmp( screen, "player_menu" ) )
		Menus_CloseByName( "setup_menu" );
	Menus_ActivateByName( screen );
}

// back from a player's screen
static void UI_NX_SplitReturn( void )
{
	if ( !nxSplitAway )
		return;
	UI_NX_SplitEnd();
	Menus_CloseByName( "main" );
	Menus_ActivateByName( "setup_menu" );
	Menus_ActivateByName( "split_menu" );
	UI_NX_SplitPopup();
}

static qboolean UI_NX_SplitShowing( const char *name )
{
	menuDef_t	*menu;

	menu = Menus_FindByName( name );
	return menu && ( menu->window.flags & WINDOW_VISIBLE );
}

// a player's page, or what it leads to
static qboolean UI_NX_SplitPage( void )
{
	static const char	*pages[] = { "nx_splitpop", "nx_splitreset", "nx_splitdisconnect",
		"nx_profiles", "nx_profile", "nx_profilenew", "nx_profileask" };
	int					i;

	for ( i = 0; i < ARRAY_LEN( pages ); i++ ) {
		if ( UI_NX_SplitShowing( pages[i] ) )
			return qtrue;
	}
	return qfalse;
}

// the list of players, which everyone uses at once
static menuDef_t *UI_NX_SplitList( void )
{
	if ( nxSplitAway || !UI_NX_SplitShowing( "split_menu" ) || !UI_NX_SplitShowing( "setup_menu" )
		|| UI_NX_SplitShowing( "nx_splitoptions" ) || UI_NX_SplitPage() )
		return NULL;
	return Menus_FindByName( "split_menu" );
}

// whose input this is, if it's from a player with a highlight of their own
static int UI_NX_SplitWhose( void )
{
	int		player;

	player = trap_Cvar_VariableValue( "nx_split_player" );
	return player > 1 && player <= SPLIT_PLAYERS ? player : 0;
}

// something they can highlight on the list: not a player without a controller
static qboolean UI_NX_SplitCanPick( itemDef_t *item )
{
	if ( !item->action || !( item->window.flags & WINDOW_VISIBLE ) || ( item->window.flags & WINDOW_DECORATION ) )
		return qfalse;
	if ( item->window.name && !Q_stricmpn( item->window.name, "nxplayer", 8 ) )
		return UI_NX_SplitDevice( atoi( item->window.name + 8 ) + 1 )[0] != 0;
	return qtrue;
}

static itemDef_t *UI_NX_SplitHighlight( menuDef_t *menu, int player )
{
	itemDef_t	*item = nxSplitPicked[player - 1];

	// each starts on their own name
	if ( !item || item->parent != menu || !UI_NX_SplitCanPick( item ) )
		item = Menu_FindItemByName( menu, va( "nxplayer%i", player - 1 ) );
	nxSplitPicked[player - 1] = item;
	return item;
}

qboolean UI_NX_SplitKeyEvent( int key, qboolean down )
{
	menuDef_t	*menu;
	itemDef_t	*item, closing;
	int			player, i, at, step;

	player = UI_NX_SplitWhose();
	if ( !player )
		return qfalse;
	// (the list may have closed since)
	menu = UI_NX_SplitList();
	if ( !menu || !down )
		return qtrue;
	item = UI_NX_SplitHighlight( menu, player );

	switch ( key ) {
	case K_UPARROW:
	case K_DOWNARROW:
		step = key == K_UPARROW ? -1 : 1;
		at = -1;
		for ( i = 0; i < menu->itemCount; i++ ) {
			if ( menu->items[i] == item )
				at = i;
		}
		for ( i = 0; i < menu->itemCount && at >= 0; i++ ) {
			at = ( at + step + menu->itemCount ) % menu->itemCount;
			if ( UI_NX_SplitCanPick( menu->items[at] ) ) {
				nxSplitPicked[player - 1] = menu->items[at];
				trap_S_StartLocalSound( Display_GetContext()->Assets.itemFocusSound, CHAN_LOCAL_SOUND );
				break;
			}
		}
		break;

	case K_MOUSE1:
		item = nxSplitOver[player - 1];
		// fall through
	case K_ENTER:
		if ( item && item->parent == menu && UI_NX_SplitCanPick( item ) ) {
			nxSplitPicked[player - 1] = item;
			Item_RunScript( item, item->action );
		}
		break;

	case K_MOUSE2:
		memset( &closing, 0, sizeof( closing ) );
		closing.parent = menu;
		Item_RunScript( &closing, menu->onESC );
		break;
	}
	return qtrue;
}

// a player moved their own cursor to x, y
qboolean UI_NX_SplitMouseEvent( int x, int y )
{
	menuDef_t	*menu;
	itemDef_t	*item;
	int			player, i;

	player = UI_NX_SplitWhose();
	if ( !player )
		return qfalse;

	nxSplitOver[player - 1] = NULL;
	menu = UI_NX_SplitList();
	for ( i = 0; menu && i < menu->itemCount; i++ ) {
		item = menu->items[i];
		if ( !UI_NX_SplitCanPick( item ) || !Rect_ContainsPoint( &item->window.rect, x, y ) )
			continue;
		if ( UI_NX_SplitHighlight( menu, player ) != item )
			trap_S_StartLocalSound( Display_GetContext()->Assets.itemFocusSound, CHAN_LOCAL_SOUND );
		nxSplitOver[player - 1] = nxSplitPicked[player - 1] = item;
	}
	return qtrue;
}

// a box in each player's color around what they have highlighted, one inside
// the other where that's the same thing. Player 1's is the menu's highlight
void UI_NX_SplitDraw( void )
{
	menuDef_t	*menu;
	itemDef_t	*on[SPLIT_PLAYERS];
	float		gap;
	int			i, j, players = 0;

	menu = UI_NX_SplitList();
	if ( !menu )
		return;

	for ( i = 0; i < SPLIT_PLAYERS; i++ ) {
		on[i] = NULL;
		if ( !UI_NX_SplitDevice( i + 1 )[0] )
			continue;
		players++;
		if ( i ) {
			on[i] = UI_NX_SplitHighlight( menu, i + 1 );
			continue;
		}
		for ( j = 0; j < menu->itemCount; j++ ) {
			if ( ( menu->items[j]->window.flags & WINDOW_HASFOCUS ) && UI_NX_SplitCanPick( menu->items[j] ) )
				on[i] = menu->items[j];
		}
	}
	// alone, player 1's is already easy to tell
	if ( players < 2 )
		return;

	for ( i = 0; i < SPLIT_PLAYERS; i++ ) {
		if ( !on[i] )
			continue;
		gap = 4;
		for ( j = 0; j < i; j++ ) {
			if ( on[j] == on[i] )
				gap -= 3;
		}
		Display_GetContext()->drawRect( on[i]->window.rect.x - gap, on[i]->window.rect.y - gap,
			on[i]->window.rect.w + 2 * gap, on[i]->window.rect.h + 2 * gap, 2, nxSplitColors[i] );
	}
}

/*
=================
UI_NX_PlayerPage

Only a player's own page, for their pause menu in a match. The engine has given
them a copy of these menus for it (cl_nxpage.c). 0 saves and closes it
=================
*/
static void UI_NX_PlayerPageDone( void )
{
	nxSplitAlone = qfalse;
	nxSplitAway = qfalse;
	nxDepth = 0;
	Menus_CloseAll();
	trap_Key_SetCatcher( trap_Key_GetCatcher() & ~KEYCATCH_UI );
}

void UI_NX_PlayerPage( int player )
{
	menuDef_t	*setup;
	itemDef_t	*item;
	int			i;

	if ( player < 1 || player > SPLIT_PLAYERS ) {
		// back out the way they came in, which is when the screens save
		for ( i = 0; i < 10 && ( nxSplitAway || UI_NX_SplitPage() ); i++ )
			_UI_KeyEvent( K_ESCAPE, qtrue );
		UI_NX_PlayerPageDone();
		return;
	}

	// the rest of Setup isn't theirs to change
	setup = Menus_FindByName( "setup_menu" );
	for ( i = 0; setup && i < setup->itemCount; i++ ) {
		item = setup->items[i];
		if ( item->action && !( item->window.name && !Q_stricmpn( item->window.name, "back", 4 ) ) ) {
			item->action = NULL;
			item->window.flags = ( item->window.flags & ~( WINDOW_VISIBLE | WINDOW_HASFOCUS ) ) | WINDOW_DECORATION;
		}
	}

	Menus_CloseAll();
	nxDepth = 0;
	nxSplitPlayer = player;
	nxSplitAway = qfalse;
	nxSplitAlone = qtrue;
	trap_Key_SetCatcher( KEYCATCH_UI );
	UI_NX_RefreshPlayer();
	Menus_ActivateByName( "setup_menu" );
	Menus_ActivateByName( "split_menu" );
	UI_NX_SplitPopup();
}

static void UI_NX_SplitFrame( void )
{
	menuDef_t	*menu, *controls;
	itemDef_t	*item;
	const char	*device;
	int			i;

	// the screens were left some other way than back to Split-Screen
	if ( nxSplitAway && !UI_NX_SplitShowing( "control_menu" ) && !UI_NX_SplitShowing( "switch_menu" )
		&& !UI_NX_SplitShowing( "player_menu" ) )
		UI_NX_SplitEnd();

	// out of a page that was opened by itself
	if ( nxSplitAlone && !nxSplitAway && !UI_NX_SplitPage() ) {
		UI_NX_PlayerPageDone();
		return;
	}

	// whose screen is up, for the controllers' cursors: 0 not one of these,
	// 1 to 4 that player's, 5 the list of players, which is everyone's
	if ( UI_NX_SplitShowing( "nx_splitoptions" ) )
		i = 1;
	else if ( nxSplitAway || UI_NX_SplitPage() )
		i = nxSplitPlayer;
	else
		i = UI_NX_SplitShowing( "split_menu" ) && UI_NX_SplitShowing( "setup_menu" ) ? 5 : 0;
	trap_Cvar_SetValue( "nx_split_menu", i );
	// controllers come and go
	if ( UI_NX_SplitShowing( "nx_splitpop" ) )
		UI_NX_SplitShowOff( Menus_FindByName( "nx_splitpop" ) );

	// the panel can be left open over the main menu, like the Switch screen
	menu = Menus_FindByName( "split_menu" );
	if ( !menu || !( menu->window.flags & WINDOW_VISIBLE ) )
		return;
	if ( !UI_NX_SplitShowing( "setup_menu" ) ) {
		menu->window.flags &= ~( WINDOW_VISIBLE | WINDOW_HASFOCUS );
		return;
	}

	UI_NX_SplitText( Menus_FindByName( "nx_splitoptions" ), "nxkeyboard", trap_Cvar_VariableValue( "cl_controllerOnly" )
		? "Player 1 Uses: Controller (locked)" : trap_Cvar_VariableValue( "in_splitKeyboard" )
		? "Player 1 Uses: Keyboard and Mouse" : "Player 1 Uses: Controller" );
	UI_NX_SplitText( Menus_FindByName( "nx_splitoptions" ), "nxsplitpanel",
		trap_Cvar_VariableValue( "in_splitPanel" ) == 2 ? "3-player panel: Rotating camera" :
		trap_Cvar_VariableValue( "in_splitPanel" ) == 1 ? "3-player panel: Match statistics" : "3-player panel: Scoreboard" );
	// highlighted things are Team Arena's color, except the players, who keep theirs
	controls = Menus_FindByName( "control_menu" );
	if ( controls )
		Vector4Copy( controls->focusColor, menu->focusColor );
	for ( i = 0; i < SPLIT_PLAYERS; i++ ) {
		device = UI_NX_SplitDevice( i + 1 );
		UI_NX_SplitText( menu, va( "nxdevice%i", i ), device[0] ? device : "Not Connected" );
		item = Menu_FindItemByName( menu, va( "nxplayer%i", i ) );
		if ( !item )
			continue;
		Vector4Copy( nxSplitColors[i], item->window.foreColor );
		if ( !device[0] )
			item->window.foreColor[3] = 0.35f;
		// with a border around the highlighted one, as the text hardly changes
		if ( item->window.flags & WINDOW_HASFOCUS ) {
			Vector4Copy( item->window.foreColor, menu->focusColor );
			Vector4Copy( item->window.foreColor, item->window.borderColor );
			item->window.border = WINDOW_BORDER_FULL;
		} else {
			item->window.border = 0;
		}
	}
}

static qboolean UI_NX_SplitScript( const char *name, char **args )
{
	const char	*screen;
	int			number;

	if ( !Q_stricmp( name, "nxControllers" ) ) {
		trap_Cmd_ExecuteText( EXEC_APPEND, "nx_controllers\n" );
	} else if ( !Q_stricmp( name, "nxLobby" ) ) {
		trap_Cmd_ExecuteText( EXEC_APPEND, "nx_lobby\n" );
	} else if ( !Q_stricmp( name, "nxSplitOptions" ) ) {
		menuDef_t *popup = Menus_FindByName( "nx_splitoptions" );

		if ( popup ) {
			UI_NX_Show( popup );
			UI_NX_Highlight( popup, Menu_FindItemByName( popup,
				trap_Cvar_VariableValue( "cl_controllerOnly" ) ? "nxsplitpanel" : "nxkeyboard" ) );
		}
	} else if ( !Q_stricmp( name, "nxSplitPanel" ) ) {
		trap_Cvar_SetValue( "in_splitPanel", ( (int)trap_Cvar_VariableValue( "in_splitPanel" ) + 1 ) % 3 );
	} else if ( !Q_stricmp( name, "nxKeyboard" ) ) {
		if ( !trap_Cvar_VariableValue( "cl_controllerOnly" ) ) {
			trap_Cvar_SetValue( "in_splitKeyboard", !trap_Cvar_VariableValue( "in_splitKeyboard" ) );
		}
	} else if ( !Q_stricmp( name, "nxSplitPick" ) ) {
		if ( Int_Parse( args, &number ) && number >= 1 && number <= SPLIT_PLAYERS
			&& UI_NX_SplitDevice( number )[0] ) {
			nxSplitPlayer = number;
			UI_NX_SplitPopup();
		}
	} else if ( !Q_stricmp( name, "nxSplitOpen" ) ) {
		if ( String_Parse( args, &screen ) )
			UI_NX_SplitOpen( screen );
	} else if ( !Q_stricmp( name, "nxSplitAsk" ) ) {
		menuDef_t	*popup = Menus_FindByName( "nx_splitreset" );

		if ( popup ) {
			UI_NX_SplitText( popup, "nxonly", va( "This only resets Player %i.", nxSplitPlayer ) );
			UI_NX_Show( popup );
			UI_NX_Highlight( popup, Menu_FindItemByName( popup, "nxno" ) );
		}
	} else if ( !Q_stricmp( name, "nxSplitReset" ) ) {
		menuDef_t	*popup = Menus_FindByName( "nx_splitreset" );

		if ( nxSplitPlayer > 1 ) {
			trap_Cmd_ExecuteText( EXEC_NOW, va( "splitprofile %i defaults\n", nxSplitPlayer ) );
			UI_NX_RefreshPlayer();
			UI_NX_ProfileLookUp();
		}
		if ( popup )
			UI_NX_Back( popup );
	} else if ( !Q_stricmp( name, "nxSplitAskOff" ) ) {
		menuDef_t	*popup = Menus_FindByName( "nx_splitdisconnect" );

		if ( popup ) {
			UI_NX_Show( popup );
			UI_NX_Highlight( popup, Menu_FindItemByName( popup, "nxno" ) );
		}
	} else if ( !Q_stricmp( name, "nxSplitOff" ) ) {
		menuDef_t	*popup = Menus_FindByName( "nx_splitdisconnect" );

		trap_Cmd_ExecuteText( EXEC_APPEND, va( "nx_disconnect %i\n", nxSplitPlayer ) );
		// nobody can use their page now, so back to the list of players
		if ( popup )
			UI_NX_Back( popup );
		popup = Menus_FindByName( "nx_splitpop" );
		if ( popup )
			UI_NX_Back( popup );
	} else if ( !Q_stricmp( name, "nxSplitReturn" ) ) {
		UI_NX_SplitReturn();
	} else if ( !Q_stricmp( name, "nxSplitEnd" ) ) {
		UI_NX_SplitEnd();
	} else {
		return UI_NX_ProfileScript( name, args );
	}
	return qtrue;
}

// "Switch" above "Controls" in Setup's column, and "Split-Screen" below it
static void UI_NX_AddColumnEntry( void )
{
	menuDef_t	*setup;
	itemDef_t	*controls, *item;
	int			i;

	setup = Menus_FindByName( "setup_menu" );
	if ( !setup || Menu_FindItemByName( setup, "nx_switch" ) )
		return;
	controls = UI_NX_FindButton( setup, "controls" );
	if ( !controls )
		return;

	// leaving for anything else in this column puts our panels away, and gives
	// player 1 their settings back
	for ( i = 0; i < setup->itemCount; i++ ) {
		item = setup->items[i];
		if ( item->action )
			item->action = UI_NX_Around( "uiScript nxSplitEnd ; close switch_menu ; close split_menu ; ",
				item->action, "" );
	}

	// what is under "Controls" moves down to make room for "Split-Screen"
	for ( i = 0; i < setup->itemCount; i++ ) {
		item = setup->items[i];
		if ( item->action && item->window.rectClient.x == controls->window.rectClient.x
			&& item->window.rectClient.w == controls->window.rectClient.w
			&& item->window.rectClient.y > controls->window.rectClient.y )
			item->window.rectClient.y += 50;
	}

	item = UI_NX_Clone( setup, controls, "nx_switch" );
	if ( !item )
		return;
	UI_NX_Place( item, controls->window.rectClient.x, controls->window.rectClient.y - 50,
		controls->window.rectClient.w, controls->window.rectClient.h );
	item->text = String_Alloc( "Switch" );
	item->action = String_Alloc( "uiScript nxSplitEnd ; play \"sound/misc/kcaction.wav\" ; close control_menu ; "
		"close system_menu ; close options_menu ; close cdkey_menu ; close default_menu ; "
		"close resetscore_menu ; close split_menu ; close switch_menu ; open switch_menu ; " );
	item->mouseEnter = String_Alloc( "show message_switch ; " );
	item->mouseExit = String_Alloc( "hide message_switch ; " );

	// the hint along the bottom of the screen
	item = UI_NX_Clone( setup, Menu_FindItemByName( setup, "message_controls" ), "message_switch" );
	if ( item )
		item->text = String_Alloc( "Select to Edit Switch Settings" );

	item = UI_NX_Clone( setup, controls, "nx_splitscreen" );
	if ( item ) {
		UI_NX_Place( item, controls->window.rectClient.x, controls->window.rectClient.y + 50,
			controls->window.rectClient.w, controls->window.rectClient.h );
		item->text = String_Alloc( "Split-Screen" );
		item->action = String_Alloc( "uiScript nxSplitEnd ; play \"sound/misc/kcaction.wav\" ; close control_menu ; "
			"close system_menu ; close options_menu ; close cdkey_menu ; close default_menu ; "
			"close resetscore_menu ; close switch_menu ; close split_menu ; open split_menu ; " );
		item->mouseEnter = String_Alloc( "show message_split ; " );
		item->mouseExit = String_Alloc( "hide message_split ; " );
	}
	item = UI_NX_Clone( setup, Menu_FindItemByName( setup, "message_controls" ), "message_split" );
	if ( item )
		item->text = String_Alloc( "Select to Set Up Split-Screen" );

	Menu_UpdatePosition( setup );
}

// during a match: a "Switch" tab in the Controls pop-up, ahead of "Look"
static void UI_NX_AddMatchTab( menuDef_t *menu )
{
	static const char	*tabs[] = { "ctr_look", "ctr_move", "ctr_shoot", "ctr_miscellaneous",
		"ctr_orders", "ctr_chat" };
	static const char	*hints[] = { "keyBindStatus", "yesno_message", "slider_message" };
	itemDef_t			*look, *item;
	int					i;

	look = UI_NX_FindButton( menu, "ctr_look" );
	if ( !look )
		return;

	for ( i = 0; i < ARRAY_LEN( tabs ); i++ ) {
		item = UI_NX_FindButton( menu, tabs[i] );
		if ( item ) {
			item->window.rectClient.x = 66 + i * 49;
			item->window.rectClient.w = 47;
			item->textalignx = 23;
		}
	}

	item = UI_NX_Clone( menu, look, "ctr_switch" );
	if ( !item )
		return;
	item->window.rectClient.x = 17;
	item->text = String_Alloc( "Switch" );
	item->action = String_Alloc( "play \"sound/misc/menu1.wav\" ; hide grpControls ; show nxsub ; uiScript nxPage 0 ; " );
	item->mouseEnter = String_Alloc( "setitemcolor ctr_switch backcolor .1 .37 .1 1 ; " );
	item->mouseExit = String_Alloc( "setitemcolor ctr_switch backcolor .37 .1 .1 1 ; " );

	// a second row of tabs under the first, only while "Switch" is open
	for ( i = 0; i <= NUM_PAGES; i++ ) {
		item = UI_NX_Clone( menu, look, "nxsub" );
		if ( !item )
			break;
		UI_NX_Place( item, 17 + i * 69, 45, 65, 15 );
		item->window.group = String_Alloc( "grpControls" );
		item->window.flags &= ~WINDOW_VISIBLE;
		item->text = String_Alloc( i < NUM_PAGES ? nxTabNames[i] : "Defaults" );
		item->textscale = 0.2f;
		item->textalignx = 32;
		item->textaligny = 12;
		item->special = -( i + 1 );
		item->action = String_Alloc( va( "play \"sound/misc/menu1.wav\" ; uiScript %s ; ",
			i < NUM_PAGES ? va( "nxPage %i", i ) : "nxDefaults" ) );
		item->mouseEnter = NULL;
		item->mouseExit = NULL;
	}

	// the hints along the top move down out of the second row's way
	for ( i = 0; i < ARRAY_LEN( hints ); i++ ) {
		item = Menu_FindItemByName( menu, hints[i] );
		if ( item )
			item->window.rectClient.y = 60;
	}

	UI_NX_DisabledColor( menu );
	UI_NX_AddPages( menu, "grpControls", 0, 73, 320, 15, 187, 0.22f, 314 );
}

static void UI_NX_AddUnbindMenu( void );

static qboolean UI_NX_OpenKeyboard( itemDef_t *item );

/*
=================
UI_NX_AddMenus

Called whenever menu files have been loaded
=================
*/
void UI_NX_AddMenus( void )
{
	menuDef_t	*menu;

	if ( !Menus_FindByName( "switch_menu" ) ) {
		nxDepth = 0;
		nxPage = 0;
		nxHeld = NULL;
		nxKeyboardItem = NULL;
	}
	menuOpenKeyboard = UI_NX_OpenKeyboard;

	if ( !Menus_FindByName( "split_menu" ) )
		nxSplitAway = qfalse;

	UI_NX_BuildPanel();
	UI_NX_AddSplitPanel();
	UI_NX_SplitHookScreens();
	UI_NX_AddColumnEntry();

	// Setup > Controls
	menu = Menus_FindByName( "control_menu" );
	if ( menu && !Menu_FindItemByName( menu, "nx_added" ) ) {
		UI_NX_AddToTab( menu, PAGE_LOOK, "look", 99, 230, 256, 20, 28, 128, 0.333f );
		UI_NX_AddBinds( menu, PAGE_SHOOT, 44, 388, 99, 256, 128, 0.3f );
		UI_NX_AddBinds( menu, PAGE_MISC, 44, 388, 99, 256, 128, 0.3f );
		UI_NX_Marker( menu );
		Menu_UpdatePosition( menu );
	}

	// during a match
	menu = Menus_FindByName( "ingame_controls" );
	if ( menu && !Menu_FindItemByName( menu, "nx_added" ) ) {
		UI_NX_AddToTab( menu, PAGE_LOOK, "look", 0, 175, 320, 15, 15, 187, 0.25f );
		UI_NX_AddBinds( menu, PAGE_SHOOT, 70, 326, 0, 320, 187, 0.25f );
		UI_NX_AddBinds( menu, PAGE_MISC, 70, 326, 0, 320, 187, 0.25f );
		UI_NX_AddMatchTab( menu );
		UI_NX_Marker( menu );
		Menu_UpdatePosition( menu );
	}

	UI_NX_AddPick( Menus_FindByName( "player_menu" ), 0, 265, 215, 31, 0.333f );
	UI_NX_AddPick( Menus_FindByName( "ingame_player" ), 20, 82, 256, 18, 0.25f );
	UI_NX_AddRailMenu();
	UI_NX_AddRailButton( Menus_FindByName( "player_menu" ) );
	UI_NX_AddRailButton( Menus_FindByName( "ingame_player" ) );
	UI_NX_AddAutoKeyboard( Menus_FindByName( "options_menu" ) );
	UI_NX_AddAutoKeyboard( Menus_FindByName( "ingame_options" ) );
	UI_NX_AddChatScale( Menus_FindByName( "system_menu" ) );
	UI_NX_AddChatScale( Menus_FindByName( "ingame_system" ) );
	UI_NX_AddUserAudio( Menus_FindByName( "system_menu" ) );
	UI_NX_AddUserAudio( Menus_FindByName( "ingame_system" ) );
	UI_NX_AddServerFilter( Menus_FindByName( "joinserver" ), "nx_voiceonly", "ui_browserVoiceOnly", "Voice Only:", 90 );
	UI_NX_AddServerFilter( Menus_FindByName( "joinserver" ), "nx_controlleronly", "ui_browserControllerOnly", "Controller Only:", 130 );
	UI_NX_AddWidescreen( Menus_FindByName( "system_menu" ) );
	UI_NX_AddWidescreen( Menus_FindByName( "ingame_system" ) );
	UI_NX_AddGraphics( Menus_FindByName( "system_menu" ) );
	UI_NX_AddGraphics( Menus_FindByName( "ingame_system" ) );

	UI_NX_AddServerMenus();
	UI_NX_AddUnbindMenu();
}

/*
=================
Opening, closing and resetting
=================
*/
void UI_NX_Focus( menuDef_t *menu )
{
	menuDef_t	*old;

	while ( ( old = Menu_GetFocused() ) != NULL )
		old->window.flags &= ~WINDOW_HASFOCUS;
	menu->window.flags |= WINDOW_HASFOCUS | WINDOW_VISIBLE;
}

qboolean UI_NX_IsOurs( menuDef_t *menu )
{
	return menu && menu->window.name && !Q_stricmpn( menu->window.name, "nx_", 3 );
}

void UI_NX_Highlight( menuDef_t *menu, itemDef_t *item )
{
	int		i;

	for ( i = 0; i < menu->itemCount; i++ )
		menu->items[i]->window.flags &= ~WINDOW_HASFOCUS;
	if ( item )
		item->window.flags |= WINDOW_HASFOCUS;
}

// opens one of these screens on top of whatever is showing
void UI_NX_Show( menuDef_t *menu )
{
	menuDef_t	*old;

	old = Menu_GetFocused();
	if ( !UI_NX_IsOurs( old ) )
		nxDepth = 0;
	if ( old && old != menu ) {
		if ( UI_NX_IsOurs( old ) )
			old->window.flags &= ~WINDOW_VISIBLE;
		if ( nxDepth < ARRAY_LEN( nxStack ) )
			nxStack[nxDepth++] = old;
	}
	UI_NX_Focus( menu );
}

void UI_NX_Back( menuDef_t *menu )
{
	menuDef_t	*old;

	menu->window.flags &= ~( WINDOW_VISIBLE | WINDOW_HASFOCUS );
	if ( !nxDepth )
		return;
	old = nxStack[--nxDepth];
	if ( UI_NX_IsOurs( old ) || ( old->window.flags & WINDOW_VISIBLE ) )
		UI_NX_Focus( old );
}

// the tab of the Switch screen whose rows are showing in a menu, or -1
static int UI_NX_PageShowing( menuDef_t *menu )
{
	itemDef_t	*item;
	int			i;

	if ( !menu )
		return -1;
	for ( i = 0; i < menu->itemCount; i++ ) {
		item = menu->items[i];
		if ( ( item->window.flags & WINDOW_VISIBLE ) && item->window.name
			&& !Q_stricmpn( item->window.name, "nxp", 3 ) )
			return item->window.name[3] - '0';
	}
	return -1;
}

// puts the cvars into the sliders, which each have a cvar of their own
void UI_NX_LoadSliders( void )
{
	int		i;

	for ( i = 0; i < NUM_SETTINGS; i++ ) {
		if ( nxSettings[i].kind == NX_SLIDER )
			UI_NX_LoadSlider( i );
	}
	UI_NX_LoadPresets();
}

static void UI_NX_ShowPage( menuDef_t *menu, int page )
{
	itemDef_t	*item;
	qboolean	show;
	int			i;

	if ( !menu || page < 0 || page >= NUM_PAGES )
		return;
	nxPage = page;
	UI_NX_LoadSliders();

	for ( i = 0; i < menu->itemCount; i++ ) {
		item = menu->items[i];
		if ( item->window.name && !Q_stricmpn( item->window.name, "nxp", 3 ) )
			show = item->window.name[3] - '0' == page;
		else if ( item->window.name && !Q_stricmp( item->window.name, "nxhelp" ) )
			show = qtrue;
		else {
			// the open tab's name is written in yellow
			if ( item->type == ITEM_TYPE_BUTTON && item->special < 0 && item->special > -NX_SPECIAL )
				UI_NX_Color( item->window.foreColor, 1, item->special == -( page + 1 ) ? 0.75f : 1,
					item->special == -( page + 1 ) ? 0 : 1, 1 );
			continue;
		}
		if ( show )
			item->window.flags |= WINDOW_VISIBLE;
		else
			item->window.flags &= ~( WINDOW_VISIBLE | WINDOW_HASFOCUS );
	}
}

static void UI_NX_Defaults( int page )
{
	int		i;

	for ( i = 0; i < NUM_SETTINGS; i++ ) {
		if ( nxSettings[i].page != page )
			continue;
		if ( nxSettings[i].kind == NX_TOGGLE || nxSettings[i].kind == NX_CHOICE
			|| nxSettings[i].kind == NX_SLIDER )
			trap_Cvar_Reset( nxSettings[i].cvar );
	}
	UI_NX_LoadSliders();
}

/*
=================
Bind options with X
=================
*/
static void UI_NX_AddUnbindMenu( void )
{
	menuDef_t	*menu;

	if ( Menus_FindByName( "nx_unbind" ) )
		return;
	menu = UI_NX_Popup( "nx_unbind", 170, 165, 300, 150 );
	if ( !menu )
		return;
	nxUnbind = menu;
	UI_NX_Label( menu, 0, 14, 300, 22, "Bind options" );
	nxUnbindName = UI_NX_Label( menu, 0, 50, 300, 20, "" );
	nxBindBack = UI_NX_Button( menu, 12, 100, 88, 24, "Back", "nxBack" );
	UI_NX_Button( menu, 106, 100, 88, 24, "Default", "nxBindDefault" );
	UI_NX_Button( menu, 200, 100, 88, 24, "Unbind", "nxUnbind" );
	Menu_PostParse( menu );

	menu = UI_NX_Popup( "nx_resetall", 155, 165, 330, 150 );
	if ( !menu )
		return;
	UI_NX_Label( menu, 0, 18, 330, 22, "Reset all binds?" );
	UI_NX_Label( menu, 0, 54, 330, 20, "Keyboard, mouse and controller" );
	UI_NX_Button( menu, 55, 100, 100, 24, "Yes", "nxResetAll" );
	UI_NX_Button( menu, 175, 100, 100, 24, "No", "nxBack" );
	Menu_PostParse( menu );

	menu = UI_NX_Popup( "nx_resetpad", 155, 165, 330, 150 );
	if ( !menu )
		return;
	UI_NX_Label( menu, 0, 18, 330, 22, "Reset controller binds?" );
	UI_NX_Label( menu, 0, 54, 330, 20, "Other settings will be kept." );
	UI_NX_Button( menu, 55, 100, 100, 24, "Yes", "nxResetPad" );
	UI_NX_Button( menu, 175, 100, 100, 24, "No", "nxBack" );
	Menu_PostParse( menu );
}

static void UI_NX_AskUnbind( const itemDef_t *item )
{
	char	name[64];
	int		length;

	if ( !nxUnbind || !nxUnbindName )
		return;
	Q_strncpyz( nxUnbindCommand, item->cvar, sizeof( nxUnbindCommand ) );

	// the row's label, without its colon
	Q_strncpyz( name, item->text ? item->text : item->cvar, sizeof( name ) );
	length = strlen( name );
	if ( length && name[length - 1] == ':' )
		name[length - 1] = 0;
	nxUnbindName->text = String_Alloc( name );
	nxUnbindName->textRect.w = 0;		// so that it is centered again

	UI_NX_Show( nxUnbind );
	UI_NX_Highlight( nxUnbind, nxBindBack );
}

/*
=================
UI_NX_MenuScript

"uiScript nx..." from the buttons above
=================
*/
qboolean UI_NX_MenuScript( const char *name, char **args )
{
	menuDef_t	*menu;
	int			number;

	menu = Menu_GetFocused();

	if ( !Q_stricmp( name, "nxPage" ) ) {
		// the pop-up during a match, or else the panel in Setup
		if ( !menu || Q_stricmp( menu->window.name, "ingame_controls" ) )
			menu = Menus_FindByName( "switch_menu" );
		if ( Int_Parse( args, &number ) )
			UI_NX_ShowPage( menu, number );
	} else if ( !Q_stricmp( name, "nxBack" ) ) {
		if ( UI_NX_IsOurs( menu ) )
			UI_NX_Back( menu );
	} else if ( !Q_stricmp( name, "nxRail" ) ) {
		menuDef_t	*popup = Menus_FindByName( "nx_rail" );

		if ( popup )
			UI_NX_Show( popup );
	} else if ( !Q_stricmp( name, "nxAskResetPad" ) || !Q_stricmp( name, "nxAskResetAll" ) ) {
		menuDef_t *popup = Menus_FindByName( !Q_stricmp( name, "nxAskResetAll" ) ? "nx_resetall" : "nx_resetpad" );

		if ( popup && popup->itemCount == 4 ) {
			UI_NX_Show( popup );
			UI_NX_Highlight( popup, popup->items[3] );
		}
	} else if ( !Q_stricmp( name, "nxResetPad" ) || !Q_stricmp( name, "nxResetAll" ) ) {
		trap_Cmd_ExecuteText( EXEC_NOW, !Q_stricmp( name, "nxResetAll" ) ? "nx_padbinds all\n" : "nx_padbinds reset\n" );
		Controls_GetConfig();
		UI_NX_Back( menu );
	} else if ( !Q_stricmp( name, "nxBindDefault" ) ) {
		trap_Cmd_ExecuteText( EXEC_NOW, va( "nx_padbinds default \"%s\"\n", nxUnbindCommand ) );
		Controls_GetConfig();
		UI_NX_Back( menu );
	} else if ( !Q_stricmp( name, "nxUnbind" ) ) {
		Controls_Unbind( nxUnbindCommand );
		if ( UI_NX_IsOurs( menu ) )
			UI_NX_Back( menu );
	} else if ( !Q_stricmp( name, "nxDefaults" ) ) {
		UI_NX_Defaults( nxPage );
	} else if ( !Q_stricmp( name, "nxSavePreset" ) ) {
		UI_NX_CurrentPreset( nxPresetSaved );
		UI_NX_WritePreset( "in_gyromouse_saved", nxPresetSaved );
		UI_NX_SetPresetNumber( PRESET_SAVED );
	} else if ( !UI_NX_SplitScript( name, args ) ) {
		return UI_NX_ServerScript( name, args );
	}
	return qtrue;
}

/*
=================
Keys
=================
*/
static itemDef_t *UI_NX_Highlighted( menuDef_t *menu )
{
	itemDef_t	*item;
	int			i;

	item = NULL;
	if ( menu ) {
		for ( i = 0; i < menu->itemCount; i++ ) {
			if ( menu->items[i]->window.flags & WINDOW_HASFOCUS )
				item = menu->items[i];
		}
	}
	return item;
}

static qboolean UI_NX_InGameBarShowing( menuDef_t **bar )
{
	*bar = Menus_FindByName( "ingame" );
	return *bar && ( (*bar)->window.flags & WINDOW_VISIBLE );
}

/*
=================
UI_NX_KeyEvent

Sees each key press before the menus do. Returns qtrue if that is the end of
it; otherwise *key may have been changed into what the menus should get.
=================
*/
qboolean UI_NX_KeyEvent( menuDef_t *menu, int *key )
{
	displayContextDef_t	*dc;
	menuDef_t			*bar;
	qboolean			tap, ours;

	dc = Display_GetContext();
	tap = *key == K_MOUSE1 && trap_Cvar_VariableValue( "nx_tap" );
	if ( tap )
		trap_Cvar_Set( "nx_tap", "0" );

	// waiting for a button to bind: B is a button like any other, and a tap on
	// the screen gives up
	if ( Display_KeyBindPending() ) {
		Menu_HandleKey( menu, tap ? K_ESCAPE : *key, qtrue );
		if ( !Display_KeyBindPending() )
			trap_Cvar_Set( "ui_waitingforkey", "0" );
		return qtrue;
	}

	// X on a server in the browser
	if ( *key == K_PAD0_Y && UI_NX_ServerListPicked( UI_NX_Highlighted( menu ) ) ) {
		UI_NX_OpenServer();
		return qtrue;
	}

	// X on a key bind
	if ( *key == K_PAD0_Y && Item_Bind_CanEdit( UI_NX_Highlighted( menu ) ) ) {
		UI_NX_AskUnbind( UI_NX_Highlighted( menu ) );
		return qtrue;
	}

	ours = UI_NX_IsOurs( menu );

	if ( tap ) {
		// lifting a finger off a dragged slider is not another click
		if ( nxHeld )
			return qtrue;
		// (a question about a missing map waits for an answer)
		if ( ours && !Rect_ContainsPoint( &menu->window.rect, dc->cursorx, dc->cursory ) ) {
			if ( Q_stricmp( menu->window.name, "nx_missing" ) )
				UI_NX_Back( menu );
			return qtrue;
		}
		return qfalse;
	}

	// B goes back, and doesn't click whatever the cursor is over
	if ( *key == K_MOUSE2 ) {
		*key = K_ESCAPE;
		if ( Display_EditingField() ) {
			Menu_HandleKey( menu, K_ESCAPE, qtrue );
			return qtrue;
		}
		// from a pop-up during a match, to the bar above it rather than the game
		if ( !menu->onESC && ( menu->window.flags & WINDOW_OOB_CLICK )
			&& UI_NX_InGameBarShowing( &bar ) && menu != bar ) {
			Menu_Hide( menu );
			UI_NX_Focus( bar );
			return qtrue;
		}
	}

	if ( *key == K_ESCAPE && ours ) {
		UI_NX_Back( menu );
		return qtrue;
	}

	return qfalse;
}

// closing a pop-up during a match by tapping outside it leaves the bar in
// charge, not nothing (which would resume the game at the next press)
void UI_NX_KeyDone( void )
{
	menuDef_t	*bar;

	if ( !Menu_GetFocused() && UI_NX_InGameBarShowing( &bar ) )
		UI_NX_Focus( bar );
}

// writes a slider's cvar once the slider has been moved
static void UI_NX_SyncSlider( int i )
{
	const nxSetting_t	*s;
	float				value, snapped;

	s = &nxSettings[i];
	value = trap_Cvar_VariableValue( UI_NX_SliderCvar( i ) );
	snapped = s->flags & NXF_ZOOM ? Com_Clamp( s->min, s->max, value ) : UI_NX_Snap( s, value );
	if ( snapped != value )
		trap_Cvar_SetValue( UI_NX_SliderCvar( i ), snapped );
	if ( fabs( snapped - nxShown[i] ) < 0.01f )
		return;

	nxShown[i] = snapped;
	UI_NX_Write( s, snapped );

	// let a rumble level be felt as it is picked
	if ( s->flags & NXF_RUMBLE )
		trap_Cmd_ExecuteText( EXEC_APPEND, va( "rumblepreview %s %i\n", s->help, (int)snapped ) );

	// changing any of the preset's sliders makes it a custom one
	if ( s->flags & NXF_PRESET ) {
		UI_NX_CurrentPreset( nxPresetCustom );
		UI_NX_WritePreset( "in_gyromouse_custom", nxPresetCustom );
		UI_NX_SetPresetNumber( PRESET_CUSTOM );
	}
}

// Setup's column can be left with the panel still open, over the main menu
static void UI_NX_PanelFrame( void )
{
	menuDef_t	*panel, *setup;

	panel = Menus_FindByName( "switch_menu" );
	setup = Menus_FindByName( "setup_menu" );
	if ( panel && setup && !( setup->window.flags & WINDOW_VISIBLE ) )
		panel->window.flags &= ~( WINDOW_VISIBLE | WINDOW_HASFOCUS );
}

// the console was put in its dock, or taken out
static void UI_NX_ShowVideoMode( void )
{
	static int	shown;
	int			width;

	width = trap_Cvar_VariableValue( "r_customwidth" );
	if ( width != shown && trap_Cvar_VariableValue( "r_mode" ) == -1 ) {
		shown = width;
		trap_Cvar_Set( "ui_videomode", va( "%ix%i", width, (int)trap_Cvar_VariableValue( "r_customheight" ) ) );
	}
}

/*
=================
The Switch's on-screen keyboard

The engine takes the highlighted box's text from cvars to start with, and
leaves what was typed there (see cl_keys.c)
=================
*/
static qboolean UI_NX_IsTextBox( itemDef_t *item )
{
	return item && item->cvar
		&& ( item->type == ITEM_TYPE_EDITFIELD || item->type == ITEM_TYPE_NUMERICFIELD );
}

// how much a text box takes
static int UI_NX_TextMax( const itemDef_t *item )
{
	const editFieldDef_t	*edit = (const editFieldDef_t *)item->typeData;

	if ( edit && edit->maxChars > 0 && edit->maxChars < MAX_EDITFIELD )
		return edit->maxChars;
	return MAX_EDITFIELD - 1;
}

static void UI_NX_SetTextBox( itemDef_t *item, const char *from )
{
	editFieldDef_t	*edit = (editFieldDef_t *)item->typeData;
	char			text[MAX_EDITFIELD];
	int				max, length;

	max = UI_NX_TextMax( item );
	for ( length = 0; *from && length < max; from++ ) {
		if ( ( *from & 255 ) < ' ' )
			continue;
		if ( item->type == ITEM_TYPE_NUMERICFIELD && ( *from < '0' || *from > '9' ) )
			continue;
		text[length++] = *from;
	}
	text[length] = '\0';
	trap_Cvar_Set( item->cvar, text );

	item->cursorPos = length;
	if ( edit )
		edit->paintOffset = edit->maxPaintChars && length > edit->maxPaintChars ? length - edit->maxPaintChars : 0;
}

// every frame, with the box that is highlighted if one is
static void UI_NX_KeyboardFrame( itemDef_t *item )
{
	char	text[MAX_EDITFIELD];

	if ( trap_Cvar_VariableValue( "nx_field_done" ) ) {
		trap_Cvar_Set( "nx_field_done", "0" );
		// it is for the one that was highlighted then
		if ( nxKeyboardItem ) {
			trap_Cvar_VariableStringBuffer( "nx_field", text, sizeof( text ) );
			UI_NX_SetTextBox( nxKeyboardItem, text );
		}
	}

	nxKeyboardItem = item;
	trap_Cvar_SetValue( "nx_textfield", item != NULL );
	text[0] = '\0';
	if ( item ) {
		trap_Cvar_VariableStringBuffer( item->cvar, text, sizeof( text ) );
		trap_Cvar_SetValue( "nx_field_max", UI_NX_TextMax( item ) );
		trap_Cvar_SetValue( "nx_field_numbers", item->type == ITEM_TYPE_NUMERICFIELD );
	}
	trap_Cvar_Set( "nx_field", text );
}

// qfalse: it isn't for that, or a real keyboard is being used
static qboolean UI_NX_OpenKeyboard( itemDef_t *item )
{
	if ( !UI_NX_IsTextBox( item ) || !trap_Cvar_VariableValue( "nx_osk" ) )
		return qfalse;
	UI_NX_KeyboardFrame( item );
	trap_Cmd_ExecuteText( EXEC_APPEND, "showosk\n" );
	return qtrue;
}

/*
=================
UI_NX_Frame

Called every frame before the menus are drawn
=================
*/
void UI_NX_Frame( void )
{
	menuDef_t			*menu;
	itemDef_t			*item, *other;
	const nxSetting_t	*s;
	const char			*help;
	qboolean			touching;
	int					page, i, preset;

	UI_NX_PanelFrame();
	UI_NX_SplitFrame();
	// Effects on the Player screen follows a color picked in the pop-up
	if ( UI_NX_SplitShowing( "nx_rail" ) )
		UI_NX_RefreshPlayer();
	UI_NX_ShowVideoMode();

	menu = Menu_GetFocused();
	item = UI_NX_Highlighted( menu );

	// a slider follows a finger or ZR held on it
	touching = trap_Cvar_VariableValue( "nx_touch" ) != 0 || trap_Key_IsDown( K_MOUSE1 );
	if ( touching && !nxWasTouching && menu && !Display_KeyBindPending() )
		nxHeld = Menu_SliderAtCursor( menu );
	nxWasTouching = touching;
	if ( nxHeld && ( !touching || nxHeld->parent != menu ) )
		nxHeld = NULL;
	if ( nxHeld )
		Item_Slider_SetFromCursor( nxHeld );

	// tells the engine what the buttons should do
	UI_NX_KeyboardFrame( UI_NX_IsTextBox( item ) ? item : NULL );
	trap_Cvar_SetValue( "ui_waitingforkey", Display_KeyBindPending() );
	trap_Cvar_SetValue( "nx_xmenu", UI_NX_ServerListPicked( item ) || Item_Bind_CanEdit( item ) );

	UI_NX_ServerFrame( menu );

	if ( !menu )
		return;

	// our sliders, wherever they are showing
	for ( i = 0; i < menu->itemCount; i++ ) {
		other = menu->items[i];
		if ( other->type != ITEM_TYPE_SLIDER || UI_NX_SettingOf( other ) < 0 )
			continue;
		if ( other->window.flags & WINDOW_VISIBLE )
			UI_NX_SyncSlider( UI_NX_SettingOf( other ) );
		// Setup > System isn't opened through us, so keep up while it's hidden
		else if ( nxSettings[UI_NX_SettingOf( other )].page == PAGE_DISPLAY )
			UI_NX_LoadSlider( UI_NX_SettingOf( other ) );
	}

	page = UI_NX_PageShowing( menu );
	if ( page < 0 )
		return;

	if ( page == PAGE_GYRO2 ) {
		preset = Com_Clamp( PRESET_GYRO, PRESET_CUSTOM, trap_Cvar_VariableValue( "in_gyromouse_preset" ) );
		if ( preset != nxPreset ) {
			nxPreset = preset;
			UI_NX_ApplyPreset( UI_NX_PresetValues( preset ) );
		}
	}

	// what the highlighted setting does
	help = "";
	if ( UI_NX_SettingOf( item ) >= 0 ) {
		s = &nxSettings[UI_NX_SettingOf( item )];
		if ( !( s->flags & NXF_RUMBLE ) && s->help )
			help = s->help;
	}
	if ( page == PAGE_ASSIST && trap_Cvar_VariableValue( "in_gyromouse" ) )
		help = "Aim assist is off while gyro aiming is on";
	if ( Display_KeyBindPending() )
		help = "Press a button, or tap the screen to cancel";
	trap_Cvar_Set( "nx_help", help );
	UI_NX_Center( Menu_FindItemByName( menu, "nxhelp" ),
		Q_stricmp( menu->window.name, "ingame_controls" ) ? 221 : 187 );
}
