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

#define ART_BACK0			"menu/art_blueish/back_0"
#define ART_BACK1			"menu/art_blueish/back_1"
#define ART_BACKGROUND		"menu/art_blueish/addbotframe"
#define ART_SELECT			"menu/art_blueish/maps_select"
#define ART_UNKNOWNMAP		"menu/art/unknownmap"
#define ART_ARROWS			"menu/art_blueish/gs_arrows_0"
#define ART_ARROWSL			"menu/art_blueish/gs_arrows_l"
#define ART_ARROWSR			"menu/art_blueish/gs_arrows_r"

#define ID_BACK				10
#define ID_PREV				11
#define ID_NEXT				12
#define ID_PIC				20		// and the three after it

#define MAP_PICS			4		// to a page
#define MAP_PIC_W			104
#define MAP_PIC_H			78
#define MAPS_PER_ASK		10		// the server sends the names this many at a time
#define MAX_VOTE_MAPS		500
#define ASK_AGAIN			1500	// ms. A server ignores commands sent too close together

typedef struct {
    menuframework_s	menu;
    menutext_s		banner;
    menubitmap_s	pics[MAP_PICS];
    menubitmap_s	buttons[MAP_PICS];
    menubitmap_s	arrows;
    menubitmap_s	prev;
    menubitmap_s	next;
    menubitmap_s	back;

    char			picNames[MAP_PICS][MAX_MAPNAME_LENGTH + 16];
    char			names[MAX_VOTE_MAPS][MAX_MAPNAME_LENGTH];
    int				count;
    int				page;		// of pictures
    int				asked;		// server pages that have arrived
    int				askedAt;
    int				tries;
    qboolean		waiting;
    qboolean		complete;	// there are no more names to ask for
    qboolean		wantFocus;	// move to the first picture once the names are in
} votemenu_map_t;

static votemenu_map_t	s_votemenu_map;

t_mappage mappage;

static void VoteMap_Ask( void ) {
    s_votemenu_map.waiting = qtrue;
    s_votemenu_map.askedAt = uis.realtime;
    s_votemenu_map.tries++;
    trap_Cmd_ExecuteText( EXEC_APPEND, va( "getmappage %d\n", s_votemenu_map.asked ) );
}

// asks for more names once the page showing needs them
static void VoteMap_WantMore( void ) {
    if( !s_votemenu_map.complete && !s_votemenu_map.waiting
        && s_votemenu_map.count <= ( s_votemenu_map.page + 1 ) * MAP_PICS
        && s_votemenu_map.count + MAPS_PER_ASK <= MAX_VOTE_MAPS ) {
        s_votemenu_map.tries = 0;
        VoteMap_Ask();
    }
}

// puts the maps of the page that is showing into the four places
static void VoteMap_Update( void ) {
    int i, n;

    for( i = 0; i < MAP_PICS; i++ ) {
        n = s_votemenu_map.page * MAP_PICS + i;
        if( n < s_votemenu_map.count ) {
            Com_sprintf( s_votemenu_map.picNames[i], sizeof( s_votemenu_map.picNames[i] ),
                "levelshots/%s", s_votemenu_map.names[n] );
            s_votemenu_map.pics[i].generic.name = s_votemenu_map.picNames[i];
            s_votemenu_map.pics[i].shader = 0;
            s_votemenu_map.pics[i].generic.flags &= ~QMF_HIDDEN;
            s_votemenu_map.buttons[i].generic.flags &= ~( QMF_HIDDEN|QMF_INACTIVE );
        } else {
            s_votemenu_map.pics[i].generic.flags |= QMF_HIDDEN;
            s_votemenu_map.buttons[i].generic.flags |= QMF_HIDDEN|QMF_INACTIVE;
        }
    }

    if( s_votemenu_map.count > MAP_PICS ) {
        s_votemenu_map.arrows.generic.flags &= ~QMF_HIDDEN;
        s_votemenu_map.prev.generic.flags &= ~( QMF_HIDDEN|QMF_INACTIVE );
        s_votemenu_map.next.generic.flags &= ~( QMF_HIDDEN|QMF_INACTIVE );
    } else {
        s_votemenu_map.arrows.generic.flags |= QMF_HIDDEN;
        s_votemenu_map.prev.generic.flags |= QMF_HIDDEN|QMF_INACTIVE;
        s_votemenu_map.next.generic.flags |= QMF_HIDDEN|QMF_INACTIVE;
    }
    VoteMap_WantMore();
}

/*
=================
UI_VoteMapMenuInternal
 *Called when a page of names has arrived from the server, in mappage
=================
*/
void UI_VoteMapMenuInternal( void )
{
    int i, added = 0;
    qboolean first;

    // one that was asked for twice may turn up twice
    if( !s_votemenu_map.waiting || mappage.pagenumber != s_votemenu_map.asked ) {
        return;
    }

    first = ( s_votemenu_map.count == 0 );
    for( i = 0; i < MAPS_PER_ASK && s_votemenu_map.count < MAX_VOTE_MAPS; i++ ) {
        // the places with no map are sent as dashes
        if( !mappage.mapname[i][0] || mappage.mapname[i][0] == '-' ) {
            continue;
        }
        Q_strncpyz( s_votemenu_map.names[s_votemenu_map.count++], mappage.mapname[i], MAX_MAPNAME_LENGTH );
        added++;
    }
    s_votemenu_map.asked++;
    s_votemenu_map.waiting = qfalse;
    if( added < MAPS_PER_ASK ) {
        s_votemenu_map.complete = qtrue;
    }
    VoteMap_Update();

    if( first && s_votemenu_map.count ) {
        s_votemenu_map.wantFocus = qtrue;
    }
}

static void VoteMap_DrawPic( void *self ) {
    menubitmap_s	*b = (menubitmap_s *)self;
    int				slot = b->generic.id - ID_PIC;
    char			name[14];

    if( !b->shader ) {
        b->shader = trap_R_RegisterShaderNoMip( b->generic.name );
        if( !b->shader ) {
            b->shader = trap_R_RegisterShaderNoMip( ART_UNKNOWNMAP );
        }
    }
    UI_DrawHandlePic( b->generic.x, b->generic.y, b->width, b->height, b->shader );
    UI_FillRect( b->generic.x, b->generic.y + b->height, b->width, SMALLCHAR_HEIGHT + 2, colorBlack );

    Q_strncpyz( name, s_votemenu_map.names[s_votemenu_map.page * MAP_PICS + slot], sizeof( name ) );
    Q_strupr( name );
    UI_DrawString( b->generic.x + b->width / 2, b->generic.y + b->height + 1, name, UI_CENTER|UI_SMALLFONT,
        Menu_ItemAtCursor( b->generic.parent ) == &s_votemenu_map.buttons[slot] ? color_white : color_orange );
}

static void VoteMapMenu_Event( void* ptr, int event )
{
    int id = ((menucommon_s*)ptr)->id;

    if( event != QM_ACTIVATED ) {
        return;
    }

    switch( id ) {
    case ID_BACK:
        UI_PopMenu();
        break;
    case ID_PREV:
        if( s_votemenu_map.page > 0 ) {
            s_votemenu_map.page--;
            VoteMap_Update();
        }
        break;
    case ID_NEXT:
        if( ( s_votemenu_map.page + 1 ) * MAP_PICS < s_votemenu_map.count ) {
            s_votemenu_map.page++;
            VoteMap_Update();
        }
        break;
    default:
        id = s_votemenu_map.page * MAP_PICS + id - ID_PIC;
        UI_VoteAsk( va( "callvote map %s", s_votemenu_map.names[id] ),
            va( "CHANGE MAP: %s", s_votemenu_map.names[id] ), 2 );
        break;
    }
}

// left and right turn the page at the edges, as in the other lists of maps
static sfxHandle_t VoteMapMenu_Key( int key ) {
    sfxHandle_t sound;
    void *item = Menu_ItemAtCursor( &s_votemenu_map.menu );

    if( ( item == &s_votemenu_map.prev && ( key == K_LEFTARROW || key == K_KP_LEFTARROW ) )
        || ( item == &s_votemenu_map.next && ( key == K_RIGHTARROW || key == K_KP_RIGHTARROW ) ) ) {
        Menu_SetCursorToItem( &s_votemenu_map.menu, &s_votemenu_map.back );
        return menu_move_sound;
    }
    sound = Menu_PageKey( &s_votemenu_map.menu, key, s_votemenu_map.buttons, 2, MAP_PICS, s_votemenu_map.count,
        &s_votemenu_map.page, NULL, NULL, VoteMap_Update );
    if( sound ) {
        return sound;
    }
    return Menu_DefaultKey( &s_votemenu_map.menu, key );
}

static void UI_VoteMapMenu_Draw( void ) {
    int pages = ( s_votemenu_map.count + MAP_PICS - 1 ) / MAP_PICS;

    // a request can be lost, so ask again for a while
    if( s_votemenu_map.waiting && uis.realtime - s_votemenu_map.askedAt > ASK_AGAIN ) {
        if( s_votemenu_map.tries < 3 ) {
            VoteMap_Ask();
        } else {
            s_votemenu_map.waiting = qfalse;
            s_votemenu_map.complete = qtrue;
        }
    }

    // not before the first frame, which gives the focus to whatever is under the pointer
    if( s_votemenu_map.wantFocus && !uis.firstdraw ) {
        s_votemenu_map.wantFocus = qfalse;
        if( Menu_ItemAtCursor( &s_votemenu_map.menu ) == &s_votemenu_map.back ) {
            Menu_SetCursorToItem( &s_votemenu_map.menu, &s_votemenu_map.buttons[0] );
        }
    }

    UI_DrawBannerString( 320, 16, "CALL VOTE MAP", UI_CENTER, color_white );
    UI_DrawNamedPic( 320-233, 240-166, 466, 332, ART_BACKGROUND );

    // standard menu drawing
    Menu_Draw( &s_votemenu_map.menu );

    if( !s_votemenu_map.count ) {
        UI_DrawString( 320, 200, s_votemenu_map.complete ? "NOTHING TO VOTE FOR" : "LOADING...",
            UI_CENTER|UI_SMALLFONT, color_white );
    } else if( pages > 1 ) {
        // the total is only known once every name has arrived
        UI_DrawString( 320, 54, s_votemenu_map.complete
            ? va( "PAGE %i/%i", s_votemenu_map.page + 1, pages )
            : va( "PAGE %i", s_votemenu_map.page + 1 ), UI_CENTER|UI_SMALLFONT, color_white );
    }
}

static void VoteMap_Arrow( menubitmap_s *b, int id, int x, char *focuspic ) {
    b->generic.type		= MTYPE_BITMAP;
    b->generic.flags	= QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS;
    b->generic.id		= id;
    b->generic.callback	= VoteMapMenu_Event;
    b->generic.x		= x;
    b->generic.y		= 308;
    b->width			= 64;
    b->height			= 32;
    b->focuspic			= focuspic;
    Menu_AddItem( &s_votemenu_map.menu, b );
}

/*
=================
UI_VoteMapMenu
 *Called from outside
=================
*/
void UI_VoteMapMenu( void ) {
    int				i, x, y;
    menubitmap_s	*b;

    memset( &s_votemenu_map, 0 ,sizeof(votemenu_map_t) );

    trap_R_RegisterShaderNoMip( ART_BACK0 );
    trap_R_RegisterShaderNoMip( ART_BACK1 );
    trap_R_RegisterShaderNoMip( ART_BACKGROUND );
    trap_R_RegisterShaderNoMip( ART_SELECT );
    trap_R_RegisterShaderNoMip( ART_ARROWS );
    trap_R_RegisterShaderNoMip( ART_ARROWSL );
    trap_R_RegisterShaderNoMip( ART_ARROWSR );

    s_votemenu_map.menu.wrapAround = qtrue;
    s_votemenu_map.menu.fullscreen = qfalse;
    s_votemenu_map.menu.draw = UI_VoteMapMenu_Draw;
    s_votemenu_map.menu.key = VoteMapMenu_Key;

    s_votemenu_map.banner.generic.type	= MTYPE_BTEXT;
    s_votemenu_map.banner.generic.x		= 320;
    s_votemenu_map.banner.generic.y		= 16;
    s_votemenu_map.banner.string		= "CALL VOTE MAP";
    s_votemenu_map.banner.color			= color_white;
    s_votemenu_map.banner.style			= UI_CENTER;
    Menu_AddItem( &s_votemenu_map.menu, &s_votemenu_map.banner );

    for( i = 0; i < MAP_PICS; i++ ) {
        x = 320 - MAP_PIC_W - 5 + ( i % 2 ) * ( MAP_PIC_W + 10 );
        y = 114 + ( i / 2 ) * 98;

        b = &s_votemenu_map.pics[i];
        b->generic.type			= MTYPE_BITMAP;
        b->generic.flags		= QMF_LEFT_JUSTIFY|QMF_INACTIVE;
        b->generic.id			= ID_PIC + i;
        b->generic.x			= x;
        b->generic.y			= y;
        b->generic.ownerdraw	= VoteMap_DrawPic;
        b->width				= MAP_PIC_W;
        b->height				= MAP_PIC_H;
        Menu_AddItem( &s_votemenu_map.menu, b );

        // the frame that lights up around the picture, sized to fit it
        b = &s_votemenu_map.buttons[i];
        b->generic.type			= MTYPE_BITMAP;
        b->generic.flags		= QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_NODEFAULTINIT;
        b->generic.id			= ID_PIC + i;
        b->generic.callback		= VoteMapMenu_Event;
        b->generic.x			= x - 24;
        b->generic.y			= y - 26;
        b->width				= 208;
        b->height				= 201;
        b->focuspic				= ART_SELECT;
        b->generic.left			= x;
        b->generic.top			= y;
        b->generic.right		= x + MAP_PIC_W;
        b->generic.bottom		= y + MAP_PIC_H + SMALLCHAR_HEIGHT;
        Menu_AddItem( &s_votemenu_map.menu, b );
    }

    s_votemenu_map.arrows.generic.type	= MTYPE_BITMAP;
    s_votemenu_map.arrows.generic.flags	= QMF_LEFT_JUSTIFY|QMF_INACTIVE;
    s_votemenu_map.arrows.generic.name	= ART_ARROWS;
    s_votemenu_map.arrows.generic.x		= 320 - 64;
    s_votemenu_map.arrows.generic.y		= 308;
    s_votemenu_map.arrows.width			= 128;
    s_votemenu_map.arrows.height		= 32;
    Menu_AddItem( &s_votemenu_map.menu, &s_votemenu_map.arrows );

    VoteMap_Arrow( &s_votemenu_map.prev, ID_PREV, 320 - 64, ART_ARROWSL );
    VoteMap_Arrow( &s_votemenu_map.next, ID_NEXT, 321, ART_ARROWSR );

    s_votemenu_map.back.generic.type		= MTYPE_BITMAP;
    s_votemenu_map.back.generic.name		= ART_BACK0;
    s_votemenu_map.back.generic.flags		= QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS;
    s_votemenu_map.back.generic.id			= ID_BACK;
    s_votemenu_map.back.generic.callback	= VoteMapMenu_Event;
    s_votemenu_map.back.generic.x			= 320-64;
    s_votemenu_map.back.generic.y			= 328;
    s_votemenu_map.back.width				= 128;
    s_votemenu_map.back.height				= 64;
    s_votemenu_map.back.focuspic			= ART_BACK1;
    Menu_AddItem( &s_votemenu_map.menu, &s_votemenu_map.back );

    trap_Cvar_Set( "cl_paused", "0" ); //We cannot send server commands while paused!
    VoteMap_Update();		// which also asks for the first names

    UI_PushMenu( &s_votemenu_map.menu );
}
