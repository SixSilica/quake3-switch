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
#define ART_SELECT			"menu/art_blueish/maps_select"
#define ART_UNKNOWNMAP		"menu/art/unknownmap"
#define ART_ARROWS			"menu/art_blueish/gs_arrows_0"
#define ART_ARROWSL			"menu/art_blueish/gs_arrows_l"
#define ART_ARROWSR			"menu/art_blueish/gs_arrows_r"

#define ID_BACK				10
#define ID_PREV				11
#define ID_NEXT				12
#define ID_PIC				20		// and the others after it

#define MAX_PICS			20		// to a page
#define MAP_PIC_LOADS		2		// in one frame, so that it doesn't stop for all of them
#define MAPS_PER_ASK		10		// the server sends the names this many at a time
#define MAX_VOTE_MAPS		500
#define ASK_AGAIN			1500	// ms. A server ignores commands sent too close together

typedef struct {
    menuframework_s	menu;
    menubitmap_s	pics[MAX_PICS];
    menubitmap_s	buttons[MAX_PICS];
    menubitmap_s	arrows;
    menubitmap_s	prev;
    menubitmap_s	next;
    menubitmap_s	back;

    char			picNames[MAX_PICS][MAX_MAPNAME_LENGTH + 16];
    char			names[MAX_VOTE_MAPS][MAX_MAPNAME_LENGTH];
    int				count;
    int				page;		// of pictures
    int				cols;
    int				perPage;
    void			(*picked)( int map );	// what to do with one, or NULL to call a vote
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
        && s_votemenu_map.count <= ( s_votemenu_map.page + 1 ) * s_votemenu_map.perPage
        && s_votemenu_map.count + MAPS_PER_ASK <= MAX_VOTE_MAPS ) {
        s_votemenu_map.tries = 0;
        VoteMap_Ask();
    }
}

// puts the maps of the page that is showing into their places
static void VoteMap_Update( void ) {
    int i, n;

    for( i = 0; i < s_votemenu_map.perPage; i++ ) {
        n = s_votemenu_map.page * s_votemenu_map.perPage + i;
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

    if( s_votemenu_map.count > s_votemenu_map.perPage ) {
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
    static int		loadTime, loads;
    menubitmap_s	*b = (menubitmap_s *)self;
    int				slot = b->generic.id - ID_PIC;
    char			name[13];

    if( loadTime != uis.realtime ) {
        loadTime = uis.realtime;
        loads = 0;
    }
    if( !b->shader && loads < MAP_PIC_LOADS ) {
        loads++;
        b->shader = trap_R_RegisterShaderNoMip( b->generic.name );
        if( !b->shader ) {
            b->shader = trap_R_RegisterShaderNoMip( ART_UNKNOWNMAP );
        }
    }
    if( b->shader ) {
        UI_DrawHandlePic( b->generic.x, b->generic.y, b->width, b->height, b->shader );
    }
    UI_FillRect( b->generic.x, b->generic.y + b->height, b->width, SMALLCHAR_HEIGHT + 2, colorBlack );

    Q_strncpyz( name, s_votemenu_map.names[s_votemenu_map.page * s_votemenu_map.perPage + slot], sizeof( name ) );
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
        if( ( s_votemenu_map.page + 1 ) * s_votemenu_map.perPage < s_votemenu_map.count ) {
            s_votemenu_map.page++;
            VoteMap_Update();
        }
        break;
    default:
        id = s_votemenu_map.page * s_votemenu_map.perPage + id - ID_PIC;
        if( s_votemenu_map.picked ) {
            UI_PopMenu();
            s_votemenu_map.picked( id );
            break;
        }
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
    sound = Menu_PageKey( &s_votemenu_map.menu, key, s_votemenu_map.buttons, s_votemenu_map.cols, s_votemenu_map.perPage, s_votemenu_map.count,
        &s_votemenu_map.page, NULL, NULL, VoteMap_Update );
    if( sound ) {
        return sound;
    }
    return Menu_DefaultKey( &s_votemenu_map.menu, key );
}

static void UI_VoteMapMenu_Draw( void ) {
    static vec4_t dark = { 0, 0, 0, 0.8f };
    const char *name = s_votemenu_map.picked ? "SELECT MAP" : "CALL VOTE MAP";
    const char *title = name;
    int pages = ( s_votemenu_map.count + s_votemenu_map.perPage - 1 ) / s_votemenu_map.perPage;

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

    // the total is only known once every name has arrived
    if( pages > 1 ) {
        title = s_votemenu_map.complete ? va( "%s  %i/%i", name, s_votemenu_map.page + 1, pages )
            : va( "%s  %i", name, s_votemenu_map.page + 1 );
    }
    UI_FillRect( 40, 4, 560, 472, dark );
    UI_DrawProportionalString( 320, 10, title, UI_CENTER|UI_SMALLFONT, color_white );

    // standard menu drawing
    Menu_Draw( &s_votemenu_map.menu );

    if( !s_votemenu_map.count ) {
        UI_DrawString( 320, 200, s_votemenu_map.complete ? "NOTHING TO VOTE FOR" : "LOADING...",
            UI_CENTER|UI_SMALLFONT, color_white );
    }
}

static void VoteMap_Arrow( menubitmap_s *b, int id, int x, char *focuspic ) {
    b->generic.type		= MTYPE_BITMAP;
    b->generic.flags	= QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS;
    b->generic.id		= id;
    b->generic.callback	= VoteMapMenu_Event;
    b->generic.x		= x;
    b->generic.y		= 424;
    b->width			= 64;
    b->height			= 32;
    b->focuspic			= focuspic;
    Menu_AddItem( &s_votemenu_map.menu, b );
}

static void VoteMap_Init( void ) {
    const int		players = trap_Cvar_VariableValue( "nx_local_players" );
    int				i, x, y;
    int				rows, width, height;
    menubitmap_s	*b;

    memset( &s_votemenu_map, 0 ,sizeof(votemenu_map_t) );

    // bigger pictures, the smaller player 1's part of the screen is
    if( players > 2 ) {
        s_votemenu_map.cols = 3;
        rows = 2;
        width = 176;
    } else if( players == 2 ) {
        s_votemenu_map.cols = 4;
        rows = 3;
        width = 132;
    } else {
        s_votemenu_map.cols = 5;
        rows = 4;
        width = 100;
    }
    s_votemenu_map.perPage = s_votemenu_map.cols * rows;
    height = width * 3 / 4;

    trap_R_RegisterShaderNoMip( ART_BACK0 );
    trap_R_RegisterShaderNoMip( ART_BACK1 );
    trap_R_RegisterShaderNoMip( ART_SELECT );
    trap_R_RegisterShaderNoMip( ART_ARROWS );
    trap_R_RegisterShaderNoMip( ART_ARROWSL );
    trap_R_RegisterShaderNoMip( ART_ARROWSR );

    s_votemenu_map.menu.wrapAround = qtrue;
    s_votemenu_map.menu.fullscreen = qfalse;
    s_votemenu_map.menu.draw = UI_VoteMapMenu_Draw;
    s_votemenu_map.menu.key = VoteMapMenu_Key;

    for( i = 0; i < s_votemenu_map.perPage; i++ ) {
        x = 324 - s_votemenu_map.cols * ( width + 8 ) / 2 + ( i % s_votemenu_map.cols ) * ( width + 8 );
        y = 226 - rows * ( height + 20 ) / 2 + ( i / s_votemenu_map.cols ) * ( height + 20 );

        b = &s_votemenu_map.pics[i];
        b->generic.type			= MTYPE_BITMAP;
        b->generic.flags		= QMF_LEFT_JUSTIFY|QMF_INACTIVE;
        b->generic.id			= ID_PIC + i;
        b->generic.x			= x;
        b->generic.y			= y;
        b->generic.ownerdraw	= VoteMap_DrawPic;
        b->width				= width;
        b->height				= height;
        Menu_AddItem( &s_votemenu_map.menu, b );

        // the frame that lights up around the picture, sized to fit it
        b = &s_votemenu_map.buttons[i];
        b->generic.type			= MTYPE_BITMAP;
        b->generic.flags		= QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_NODEFAULTINIT;
        b->generic.id			= ID_PIC + i;
        b->generic.callback		= VoteMapMenu_Event;
        b->generic.x			= x - width * 23 / 100;
        b->generic.y			= y - width / 4;
        b->width				= width * 2;
        b->height				= width * 192 / 100;
        b->focuspic				= ART_SELECT;
        b->generic.left			= x;
        b->generic.top			= y;
        b->generic.right		= x + width;
        b->generic.bottom		= y + height + SMALLCHAR_HEIGHT;
        Menu_AddItem( &s_votemenu_map.menu, b );
    }

    s_votemenu_map.arrows.generic.type	= MTYPE_BITMAP;
    s_votemenu_map.arrows.generic.flags	= QMF_LEFT_JUSTIFY|QMF_INACTIVE;
    s_votemenu_map.arrows.generic.name	= ART_ARROWS;
    s_votemenu_map.arrows.generic.x		= 320 - 64;
    s_votemenu_map.arrows.generic.y		= 424;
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
    s_votemenu_map.back.generic.x			= 0;
    s_votemenu_map.back.generic.y			= 480-64;
    s_votemenu_map.back.width				= 128;
    s_votemenu_map.back.height				= 64;
    s_votemenu_map.back.focuspic			= ART_BACK1;
    Menu_AddItem( &s_votemenu_map.menu, &s_votemenu_map.back );

}

/*
=================
UI_VoteMapMenu
 *Called from outside
=================
*/
void UI_VoteMapMenu( void ) {
    VoteMap_Init();
    trap_Cvar_Set( "cl_paused", "0" ); //We cannot send server commands while paused!
    VoteMap_Update();		// which also asks for the first names

    UI_PushMenu( &s_votemenu_map.menu );
}

/*
=================
UI_PickMap

The same screen, to pick one of these for something else
=================
*/
void UI_PickMap( int count, const char **names, int current, void (*picked)( int map ) ) {
    int i;

    VoteMap_Init();
    s_votemenu_map.picked = picked;
    s_votemenu_map.complete = qtrue;
    for( i = 0; i < count && i < MAX_VOTE_MAPS; i++ ) {
        Q_strncpyz( s_votemenu_map.names[i], names[i], MAX_MAPNAME_LENGTH );
    }
    s_votemenu_map.count = i;
    s_votemenu_map.page = current / s_votemenu_map.perPage;
    VoteMap_Update();

    UI_PushMenu( &s_votemenu_map.menu );
    Menu_SetCursorToItem( &s_votemenu_map.menu, &s_votemenu_map.buttons[current % s_votemenu_map.perPage] );
    uis.firstdraw = qfalse;		// not what happens to be under the pointer
}
