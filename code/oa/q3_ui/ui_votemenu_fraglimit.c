
/*
===========================================================================
Copyright (C) 2009 Poul Sander

This file is part of the Open Arena source code.

Open Arena source code is free software; you can redistribute it
and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.

Open Arena source code is distributed in the hope that it will be
useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Open Arena source code; if not, write to the Free Software
Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
===========================================================================
*/

#include "ui_local.h"

#define VOTEMENU_BACK0          "menu/art_blueish/back_0"
#define VOTEMENU_BACK1          "menu/art_blueish/back_1"
#define ART_FIGHT0		"menu/art_blueish/accept_0"
#define ART_FIGHT1		"menu/art_blueish/accept_1"
#define ART_BACKGROUND          "menu/art_blueish/addbotframe"

static char* votemenu_fraglmit_artlist[] =
{
	VOTEMENU_BACK0,
	VOTEMENU_BACK1,
        ART_FIGHT0,
        ART_FIGHT1,
	NULL
};

#define ID_BACK     100
#define ID_GO       101
#define ID_FIELD    102
#define ID_STEP     103		// and the other steps after it

#define FRAGLIMIT_STEPS		6
#define FRAGLIMIT_MAX		999

typedef struct
{
    menuframework_s	menu;
    menutext_s		banner;
    menubitmap_s	back;
    menubitmap_s	go;

    menutext_s		steps[FRAGLIMIT_STEPS];
    menufield_s		limit;

    int min, max;		//Values restricted by server
    qboolean		fresh;	// the next digit typed replaces the number

    char		*title;
    char		*command;	// what the number is for, as callvote knows it
    char		*unit;
} votemenu_t;

static votemenu_t	s_votemenu_fraglmit;

static const int	fraglimitSteps[FRAGLIMIT_STEPS] = { 10, 5, 1, -1, -5, -10 };

static void VoteMenu_Fraglimit_Set( int value ) {
    mfield_t *field = &s_votemenu_fraglmit.limit.field;

    value = Com_Clamp( 0, FRAGLIMIT_MAX, value );
    Com_sprintf( field->buffer, sizeof( field->buffer ), "%i", value );
    field->cursor = strlen( field->buffer );
    s_votemenu_fraglmit.fresh = qtrue;
}

// whether the server lets this limit be voted for
static qboolean VoteMenu_Fraglimit_Allowed( int value ) {
    if( value != 0 && s_votemenu_fraglmit.min > value ) {
        return qfalse;
    }
    if( s_votemenu_fraglmit.max != 0 && ( value == 0 || s_votemenu_fraglmit.max < value ) ) {
        return qfalse;
    }
    return qtrue;
}

// brings up the on-screen keyboard
static void VoteMenu_Fraglimit_Type( void ) {
    s_votemenu_fraglmit.fresh = qtrue;
    MenuField_OpenKeyboard( &s_votemenu_fraglmit.limit );
}

/*
=================
VoteMenu_Fraglimit_Event
=================
*/
static void VoteMenu_Fraglimit_Event( void* ptr, int event )
{
    int id = ((menucommon_s*)ptr)->id;
    int value;

    if( id == ID_FIELD && event == QM_GOTFOCUS ) {
        s_votemenu_fraglmit.fresh = qtrue;
    }
    if( event != QM_ACTIVATED ) {
        return;
    }

    switch( id ) {
    case ID_BACK:
        UI_PopMenu();
        break;
    case ID_GO:
        value = atoi( s_votemenu_fraglmit.limit.field.buffer );
        if( !VoteMenu_Fraglimit_Allowed( value ) ) {
            return;
        }
        UI_VoteAsk( va( "callvote %s %i", s_votemenu_fraglmit.command, value ),
            value ? va( "%s: %i %s", s_votemenu_fraglmit.unit[0] ? "TIME LIMIT" : "FRAG LIMIT",
                    value, s_votemenu_fraglmit.unit )
                : va( "%s: NONE", s_votemenu_fraglmit.unit[0] ? "TIME LIMIT" : "FRAG LIMIT" ), 2 );
        break;
    case ID_FIELD:
        VoteMenu_Fraglimit_Type();	// a tap on the box
        break;
    default:
        VoteMenu_Fraglimit_Set( atoi( s_votemenu_fraglmit.limit.field.buffer ) + fraglimitSteps[id - ID_STEP] );
        break;
    }
}

static sfxHandle_t VoteMenu_Fraglimit_Key( int key ) {
    int ch;

    if( Menu_ItemAtCursor( &s_votemenu_fraglmit.menu ) == &s_votemenu_fraglmit.limit ) {
        // A types, rather than moving on as it does in other text boxes
        if( key == K_ENTER || key == K_KP_ENTER ) {
            VoteMenu_Fraglimit_Type();
            return menu_in_sound;
        }
        if( key & K_CHAR_FLAG ) {
            ch = key & ~K_CHAR_FLAG;
            if( ch >= ' ' ) {
                if( ch < '0' || ch > '9' ) {
                    return menu_buzz_sound;
                }
                if( s_votemenu_fraglmit.fresh ) {
                    MField_Clear( &s_votemenu_fraglmit.limit.field );
                }
            }
            s_votemenu_fraglmit.fresh = qfalse;
        }
    }
    return Menu_DefaultKey( &s_votemenu_fraglmit.menu, key );
}

// the number in a box in the middle
static void VoteMenu_Fraglimit_DrawLimit( void *self ) {
    static vec4_t	box = { 1, 1, 1, 0.12f };
    menufield_s		*f = (menufield_s *)self;
    qboolean		focus = ( Menu_ItemAtCursor( f->generic.parent ) == f );
    int			x = 320 - (int)strlen( f->field.buffer ) * BIGCHAR_WIDTH / 2;

    UI_FillRect( f->generic.left, f->generic.top - 2, f->generic.right - f->generic.left,
        f->generic.bottom - f->generic.top + 4, focus ? listbar_color : box );
    UI_DrawRect( f->generic.left, f->generic.top - 2, f->generic.right - f->generic.left,
        f->generic.bottom - f->generic.top + 4, focus ? text_color_highlight : color_white );
    UI_DrawString( x, f->generic.y, f->field.buffer, UI_BIGFONT,
        focus ? text_color_highlight : color_white );
    if( focus ) {
        UI_DrawChar( x + f->field.cursor * BIGCHAR_WIDTH, f->generic.y, 10,
            UI_BIGFONT | UI_BLINK, color_white );
    }
    UI_DrawString( f->generic.right + 8, f->generic.y,
        atoi( f->field.buffer ) ? s_votemenu_fraglmit.unit : "NO LIMIT", UI_SMALLFONT, color_white );
}

/*
=================
VoteMenu_Fraglimit_Cache
=================
*/
static void VoteMenu_Fraglimit_Cache( void )
{
	int	i;

	// touch all our pics
	for (i=0; ;i++)
	{
		if (!votemenu_fraglmit_artlist[i])
			break;
		trap_R_RegisterShaderNoMip(votemenu_fraglmit_artlist[i]);
	}
}

/*
=================
UI_VoteMenu_Fraglimit_Draw
=================
*/
static void UI_VoteMenu_Fraglimit_Draw( void ) {
    int min = s_votemenu_fraglmit.min;
    int max = s_votemenu_fraglmit.max;

    if( VoteMenu_Fraglimit_Allowed( atoi( s_votemenu_fraglmit.limit.field.buffer ) ) ) {
        s_votemenu_fraglmit.go.generic.flags &= ~QMF_GRAYED;
    } else {
        s_votemenu_fraglmit.go.generic.flags |= QMF_GRAYED;
    }

	UI_DrawBannerString( 320, 16, s_votemenu_fraglmit.title, UI_CENTER, color_white );
	UI_DrawNamedPic( 320-233, 240-166, 466, 332, ART_BACKGROUND );

	// standard menu drawing
	Menu_Draw( &s_votemenu_fraglmit.menu );

    if( max ) {
        UI_DrawString( 320, 292, va( "SERVER ALLOWS %i TO %i", min, max ), UI_CENTER|UI_SMALLFONT, color_white );
    } else if( min ) {
        UI_DrawString( 320, 292, va( "SERVER ALLOWS %i OR MORE", min ), UI_CENTER|UI_SMALLFONT, color_white );
    }
}

static void setMenutext(menutext_s *menu,int y,int id,char *text) {
    menu->generic.type        = MTYPE_PTEXT;
    menu->color               = color_red;
    menu->generic.flags       = QMF_CENTER_JUSTIFY|QMF_PULSEIFFOCUS;
    menu->generic.x           = 320;
    menu->generic.y           = y;
    menu->generic.id          = id;
    menu->generic.callback    = VoteMenu_Fraglimit_Event;
    menu->string              = text;
    menu->style               = UI_CENTER|UI_SMALLFONT;
}

/*
=================
UI_VoteLimitMenu
 *The frag limit and the time limit are both asked for here
=================
*/
void UI_VoteLimitMenu( char *title, char *command, char *minKey, char *maxKey, char *unit ) {
    static char	*labels[FRAGLIMIT_STEPS] = { "+10", "+5", "+1", "-1", "-5", "-10" };
    char	serverinfo[MAX_INFO_STRING];
    menufield_s	*limit = &s_votemenu_fraglmit.limit;
    int		i, y;

    // zero set all our globals
    memset( &s_votemenu_fraglmit, 0 ,sizeof(votemenu_t) );
    trap_GetConfigString( CS_SERVERINFO, serverinfo, MAX_INFO_STRING );
    s_votemenu_fraglmit.min = atoi(Info_ValueForKey(serverinfo,minKey));
    s_votemenu_fraglmit.max = atoi(Info_ValueForKey(serverinfo,maxKey));
    s_votemenu_fraglmit.title = title;
    s_votemenu_fraglmit.command = command;
    s_votemenu_fraglmit.unit = unit;

    VoteMenu_Fraglimit_Cache();

    s_votemenu_fraglmit.menu.wrapAround = qtrue;
    s_votemenu_fraglmit.menu.fullscreen = qfalse;
    s_votemenu_fraglmit.menu.draw = UI_VoteMenu_Fraglimit_Draw;
    s_votemenu_fraglmit.menu.key = VoteMenu_Fraglimit_Key;

    s_votemenu_fraglmit.banner.generic.type  = MTYPE_BTEXT;
    s_votemenu_fraglmit.banner.generic.x	  = 320;
    s_votemenu_fraglmit.banner.generic.y	  = 16;
    s_votemenu_fraglmit.banner.string		  = title;
    s_votemenu_fraglmit.banner.color	      = color_white;
    s_votemenu_fraglmit.banner.style	      = UI_CENTER;

    s_votemenu_fraglmit.back.generic.type	   = MTYPE_BITMAP;
    s_votemenu_fraglmit.back.generic.name     = VOTEMENU_BACK0;
    s_votemenu_fraglmit.back.generic.flags    = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS;
    s_votemenu_fraglmit.back.generic.callback = VoteMenu_Fraglimit_Event;
    s_votemenu_fraglmit.back.generic.id	   = ID_BACK;
    s_votemenu_fraglmit.back.generic.x		   = 320-128;
    s_votemenu_fraglmit.back.generic.y		   = 256+128-64;
    s_votemenu_fraglmit.back.width  		   = 128;
    s_votemenu_fraglmit.back.height  		   = 64;
    s_votemenu_fraglmit.back.focuspic         = VOTEMENU_BACK1;

    s_votemenu_fraglmit.go.generic.type	   = MTYPE_BITMAP;
    s_votemenu_fraglmit.go.generic.name     = ART_FIGHT0;
    s_votemenu_fraglmit.go.generic.flags    = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS;
    s_votemenu_fraglmit.go.generic.callback = VoteMenu_Fraglimit_Event;
    s_votemenu_fraglmit.go.generic.id	   = ID_GO;
    s_votemenu_fraglmit.go.generic.x		   = 320;
    s_votemenu_fraglmit.go.generic.y		   = 256+128-64;
    s_votemenu_fraglmit.go.width  		   = 128;
    s_votemenu_fraglmit.go.height  		   = 64;
    s_votemenu_fraglmit.go.focuspic         = ART_FIGHT1;

    Menu_AddItem( &s_votemenu_fraglmit.menu, (void*) &s_votemenu_fraglmit.banner );
    Menu_AddItem( &s_votemenu_fraglmit.menu, (void*) &s_votemenu_fraglmit.back );
    Menu_AddItem( &s_votemenu_fraglmit.menu, (void*) &s_votemenu_fraglmit.go );

    y = 92;
    for( i = 0; i < FRAGLIMIT_STEPS; i++, y += 26 ) {
        if( i == FRAGLIMIT_STEPS / 2 ) {
            // the box goes between the steps up and the steps down
            limit->generic.type		= MTYPE_FIELD;
            limit->generic.flags		= QMF_NUMBERSONLY;
            limit->generic.x			= 320;
            limit->generic.y			= y + 4;
            limit->generic.id			= ID_FIELD;
            limit->generic.callback	= VoteMenu_Fraglimit_Event;
            limit->generic.ownerdraw	= VoteMenu_Fraglimit_DrawLimit;
            limit->field.widthInChars	= 4;
            limit->field.maxchars		= 3;
            Menu_AddItem( &s_votemenu_fraglmit.menu, limit );
            limit->generic.left		= 320 - 3 * BIGCHAR_WIDTH;
            limit->generic.right		= 320 + 3 * BIGCHAR_WIDTH;
            y += 34;
        }
        setMenutext( &s_votemenu_fraglmit.steps[i], y, ID_STEP + i, labels[i] );
        Menu_AddItem( &s_votemenu_fraglmit.menu, (void*) &s_votemenu_fraglmit.steps[i] );
    }

    // starting from the limit the game has now
    VoteMenu_Fraglimit_Set( atoi( Info_ValueForKey( serverinfo, command ) ) );

    UI_PushMenu( &s_votemenu_fraglmit.menu );
    Menu_SetCursorToItem( &s_votemenu_fraglmit.menu, limit );
}

/*
=================
UI_VoteFraglimitMenu
 *Called from outside
=================
*/
void UI_VoteFraglimitMenu( void ) {
    UI_VoteLimitMenu( "CALL VOTE - FRAGLIMIT", "fraglimit", "g_voteMinFraglimit", "g_voteMaxFraglimit", "" );
}
