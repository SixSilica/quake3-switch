/*
===========================================================================
Setup > Player > Railgun, for Quake 3 and OpenArena (oa/q3_ui/ui_railgun.c
includes this file).

The spiral is how you see every railgun (cg_oldRail). The two colors belong to
you, so everyone sees them on your shots (color1 and color2).

This program is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free Software
Foundation; either version 2 of the License, or (at your option) any later
version.
===========================================================================
*/

#include "ui_local.h"

#ifdef RAILGUN_OPENARENA
#define ART_DIR		"menu/art_blueish/"
#else
#define ART_DIR		"menu/art/"
#endif
#define ART_FRAMEL	ART_DIR "frame2_l"
#define ART_FRAMER	ART_DIR "frame1_r"
#define ART_BACK0	ART_DIR "back_0"
#define ART_BACK1	ART_DIR "back_1"

#define ID_SPIRAL	10
#define ID_BEAM		11
#define ID_RINGS	12
#define ID_BACK		13

#define NUM_COLORS	7

typedef struct {
	menuframework_s		menu;
	menutext_s			banner;
	menubitmap_s		framel;
	menubitmap_s		framer;
	menuradiobutton_s	spiral;
	menulist_s			beam;
	menulist_s			rings;
	menubitmap_s		back;

	qhandle_t			fxBasePic;
	qhandle_t			fxPic[NUM_COLORS];
} railgun_t;

static railgun_t	s_railgun;

// the color bar's order, and the game's numbers for those colors
static const int	railCodes[NUM_COLORS] = { 4, 6, 2, 3, 1, 5, 7 };

static int Railgun_ColorIndex( const char *cvar ) {
	int		code, i;

	code = trap_Cvar_VariableValue( cvar );
	for ( i = 0; i < NUM_COLORS; i++ ) {
		if ( railCodes[i] == code ) {
			return i;
		}
	}
	return NUM_COLORS - 1;	// white
}

static void Railgun_Color( int index, vec4_t color ) {
	const int	code = railCodes[index];

	color[0] = ( code & 4 ) ? 1 : 0;
	color[1] = ( code & 2 ) ? 1 : 0;
	color[2] = ( code & 1 ) ? 1 : 0;
	color[3] = 1;
}

static void Railgun_DrawColor( void *self ) {
	menulist_s	*item = (menulist_s *)self;
	const char	*label;
	float		*color;
	int			style, x, y;

	x = item->generic.x;
	y = item->generic.y;
	style = UI_RIGHT|UI_SMALLFONT;
	color = text_color_normal;
	if ( item->generic.flags & QMF_GRAYED ) {
		color = text_color_disabled;
	} else if ( item->generic.parent->cursor == item->generic.menuPosition ) {
		color = text_color_highlight;
		style |= UI_PULSE;
	}

	label = item->generic.id == ID_BEAM ? "Beam Color:" : "Spiral Color:";
	UI_DrawString( x - SMALLCHAR_WIDTH, y, label, style, color );
	UI_DrawHandlePic( x + SMALLCHAR_WIDTH, y + 4, 128, 8, s_railgun.fxBasePic );
	UI_DrawHandlePic( x + SMALLCHAR_WIDTH + item->curvalue * 16 + 8, y + 2, 16, 12,
		s_railgun.fxPic[item->curvalue] );
}

// a drawing of the shot as it will look
static void Railgun_DrawPreview( void ) {
	vec4_t	color;
	int		x;

	Railgun_Color( s_railgun.beam.curvalue, color );
	UI_FillRect( 176, 328, 288, 3, color );

	if ( !s_railgun.spiral.curvalue ) {
		return;
	}
	Railgun_Color( s_railgun.rings.curvalue, color );
	for ( x = 0; x < 288; x += 4 ) {
		UI_FillRect( 176 + x, 328 + 14 * sin( x * M_PI / 32 ), 3, 3, color );
	}
}

static void Railgun_Draw( void ) {
	if ( s_railgun.spiral.curvalue ) {
		s_railgun.rings.generic.flags &= ~QMF_GRAYED;
	} else {
		s_railgun.rings.generic.flags |= QMF_GRAYED;
	}

	Menu_Draw( &s_railgun.menu );
	Railgun_DrawPreview();

	UI_DrawString( 320, 368, "Spiral changes how you see every railgun", UI_CENTER|UI_SMALLFONT, color_white );
	UI_DrawString( 320, 386, "Others see your colors", UI_CENTER|UI_SMALLFONT, color_white );
}

static void Railgun_Event( void *ptr, int event ) {
	if ( event != QM_ACTIVATED ) {
		return;
	}

	// saved as they are picked
	switch ( ((menucommon_s*)ptr)->id ) {
	case ID_SPIRAL:
		trap_Cvar_SetValue( "cg_oldRail", !s_railgun.spiral.curvalue );
		break;

	case ID_BEAM:
		trap_Cvar_SetValue( "color1", railCodes[s_railgun.beam.curvalue] );
		break;

	case ID_RINGS:
		trap_Cvar_SetValue( "color2", railCodes[s_railgun.rings.curvalue] );
		break;

	case ID_BACK:
		UI_PopMenu();
		break;
	}
}

static void Railgun_Cache( void ) {
	static const char	*names[NUM_COLORS] = { "red", "yel", "grn", "teal", "blue", "cyan", "white" };
	int					i;

	trap_R_RegisterShaderNoMip( ART_FRAMEL );
	trap_R_RegisterShaderNoMip( ART_FRAMER );
	trap_R_RegisterShaderNoMip( ART_BACK0 );
	trap_R_RegisterShaderNoMip( ART_BACK1 );

	s_railgun.fxBasePic = trap_R_RegisterShaderNoMip( "menu/art/fx_base" );
	for ( i = 0; i < NUM_COLORS; i++ ) {
		s_railgun.fxPic[i] = trap_R_RegisterShaderNoMip( va( "menu/art/fx_%s", names[i] ) );
	}
}

static void Railgun_InitColor( menulist_s *item, int id, int y, const char *cvar ) {
	item->generic.type		= MTYPE_SPINCONTROL;
	item->generic.flags		= QMF_NODEFAULTINIT;
	item->generic.id		= id;
	item->generic.callback	= Railgun_Event;
	item->generic.ownerdraw	= Railgun_DrawColor;
	item->generic.x			= 320;
	item->generic.y			= y;
	item->generic.left		= 320 - 14 * SMALLCHAR_WIDTH;
	item->generic.top		= y;
	item->generic.right		= 320 + SMALLCHAR_WIDTH + 128;
	item->generic.bottom	= y + SMALLCHAR_HEIGHT;
	item->numitems			= NUM_COLORS;
	item->curvalue			= Railgun_ColorIndex( cvar );
}

void UI_RailgunMenu( void ) {
	memset( &s_railgun, 0, sizeof( s_railgun ) );
	Railgun_Cache();

	// the game only makes this once a match starts
	trap_Cvar_Create( "cg_oldRail", "1", CVAR_ARCHIVE );

	s_railgun.menu.wrapAround = qtrue;
	s_railgun.menu.fullscreen = qtrue;
	s_railgun.menu.draw = Railgun_Draw;

	s_railgun.banner.generic.type	= MTYPE_BTEXT;
	s_railgun.banner.generic.x		= 320;
	s_railgun.banner.generic.y		= 16;
	s_railgun.banner.string			= "RAILGUN";
	s_railgun.banner.color			= color_white;
	s_railgun.banner.style			= UI_CENTER;

	s_railgun.framel.generic.type	= MTYPE_BITMAP;
	s_railgun.framel.generic.name	= ART_FRAMEL;
	s_railgun.framel.generic.flags	= QMF_LEFT_JUSTIFY|QMF_INACTIVE;
	s_railgun.framel.generic.x		= 0;
	s_railgun.framel.generic.y		= 78;
	s_railgun.framel.width			= 256;
	s_railgun.framel.height			= 329;

	s_railgun.framer.generic.type	= MTYPE_BITMAP;
	s_railgun.framer.generic.name	= ART_FRAMER;
	s_railgun.framer.generic.flags	= QMF_LEFT_JUSTIFY|QMF_INACTIVE;
	s_railgun.framer.generic.x		= 376;
	s_railgun.framer.generic.y		= 76;
	s_railgun.framer.width			= 256;
	s_railgun.framer.height			= 334;

	s_railgun.spiral.generic.type		= MTYPE_RADIOBUTTON;
	s_railgun.spiral.generic.flags		= QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_railgun.spiral.generic.name		= "Spiral:";
	s_railgun.spiral.generic.id			= ID_SPIRAL;
	s_railgun.spiral.generic.callback	= Railgun_Event;
	s_railgun.spiral.generic.x			= 320;
	s_railgun.spiral.generic.y			= 192;
	s_railgun.spiral.curvalue			= !trap_Cvar_VariableValue( "cg_oldRail" );

	Railgun_InitColor( &s_railgun.beam, ID_BEAM, 222, "color1" );
	Railgun_InitColor( &s_railgun.rings, ID_RINGS, 252, "color2" );

	s_railgun.back.generic.type		= MTYPE_BITMAP;
	s_railgun.back.generic.name		= ART_BACK0;
	s_railgun.back.generic.flags	= QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS;
	s_railgun.back.generic.id		= ID_BACK;
	s_railgun.back.generic.callback	= Railgun_Event;
	s_railgun.back.generic.x		= 0;
	s_railgun.back.generic.y		= 480-64;
	s_railgun.back.width			= 128;
	s_railgun.back.height			= 64;
	s_railgun.back.focuspic			= ART_BACK1;

	Menu_AddItem( &s_railgun.menu, &s_railgun.banner );
	Menu_AddItem( &s_railgun.menu, &s_railgun.framel );
	Menu_AddItem( &s_railgun.menu, &s_railgun.framer );
	Menu_AddItem( &s_railgun.menu, &s_railgun.spiral );
	Menu_AddItem( &s_railgun.menu, &s_railgun.beam );
	Menu_AddItem( &s_railgun.menu, &s_railgun.rings );
	Menu_AddItem( &s_railgun.menu, &s_railgun.back );

	UI_PushMenu( &s_railgun.menu );
}
