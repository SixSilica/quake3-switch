/*
===========================================================================
Getting around in the menus of mods built on Quake 3's own, like CPMA and DeFRaG.
Our versions of those menus move the d-pad's highlight to whatever is that way on
screen, but a mod's can't be changed: there it goes through the items one by one,
and can't leave a list.

Their menu code is all the same underneath though, so what is on screen can be read
from the module's memory: which menu is open, its items and where they are, and
the cursor. To highlight something, the cursor is put on it, and the mod does the
rest itself.

This program is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free Software
Foundation; either version 2 of the License, or (at your option) any later
version.
===========================================================================
*/

#include "client.h"

#ifdef __SWITCH__	// mod menus

// from the menus' ui_local.h, which has them the same in every mod
#define TYPE_SLIDER			1
#define TYPE_ACTION			2
#define TYPE_SPINCONTROL	3
#define TYPE_FIELD			4
#define TYPE_RADIOBUTTON	5
#define TYPE_BITMAP			6
#define TYPE_SCROLLLIST		8
#define TYPE_PTEXT			9
#define TYPE_BTEXT			10

#define FLAG_NUMBERSONLY	0x0020
#define FLAG_MOUSEONLY		0x0800
#define FLAG_HIDDEN			0x1000
#define FLAG_GRAYED			0x2000
#define FLAG_INACTIVE		0x4000
#define FLAG_LOWERCASE		0x40000
#define FLAG_UPPERCASE		0x80000

#define MAX_DEPTH		8		// menus open on top of each other
#define MAX_ITEMS		256		// 64 in Quake 3
#define ITEM_WORDS		40		// how much of an item is compared to see if it changed

typedef struct {
	int		at;				// in the module's memory
	int		type;
	int		flags;
	float	x1, y1, x2, y2;
} q3Item_t;

typedef struct {
	int			at;
	int			cursor;		// the highlighted item
	int			count;
	int			parentWord;
	qboolean	mouseTexts;	// has a list of texts that only the mouse can pick from
	q3Item_t	items[MAX_ITEMS];
} q3Menu_t;

static struct {
	byte		*data;
	int			length;
	int			depthAt;	// where the number of open menus is, 0 if not found. Next is the
							// top one, then all of them. The cursor is just before it
	qboolean	fixedPoint;	// the cursor is in 1024ths
	int			lastSearch;
	qboolean	byPad;		// the d-pad put the cursor where it is
	qboolean	parked;		// it is out of the way, and was here
	float		x, y;
	qboolean	quiet;		// a sound the menu makes now is kept back
	int			sound, channel;
} q3m;

static q3Menu_t	menu;		// as last read

static struct {
	int			menuAt, itemAt;	// the text box that is highlighted, 0 if none is
	int			textAt;			// what is in it. Before that are its cursor, scroll and width
	int			maxChars;
	int			flags;
} box;

static int Q3Menu_Word( int at ) {
	int		value;

	Com_Memcpy( &value, q3m.data + at, sizeof( value ) );
	return value;
}

static void Q3Menu_SetWord( int at, int value ) {
	Com_Memcpy( q3m.data + at, &value, sizeof( value ) );
}

static float Q3Menu_Float( int word ) {
	floatint_t	f;

	f.i = word;
	return f.f;
}

static qboolean Q3Menu_Pointer( int at, int size ) {
	return at > 0 && !( at & 3 ) && at < q3m.length - size;
}

/*
=================
Q3Menu_Parent

Which word of its items says what menu they are in, 0 if this isn't a menu. The
one after it is the item's place in the list. CPMA's items have no name, which
moves everything up by one
=================
*/
static int Q3Menu_Parent( int at ) {
	int		count, first, word, i;

	if ( !Q3Menu_Pointer( at, 16 ) ) {
		return 0;
	}
	count = Q3Menu_Word( at + 8 );
	first = Q3Menu_Word( at + 12 );
	if ( count < 1 || count > MAX_ITEMS || !Q3Menu_Pointer( at, 12 + count * 4 )
		|| !Q3Menu_Pointer( first, ITEM_WORDS * 4 ) ) {
		return 0;
	}
	for ( word = 7; word <= 12; word++ ) {
		if ( Q3Menu_Word( first + word * 4 ) == at ) {
			break;
		}
	}
	if ( word > 12 ) {
		return 0;
	}
	for ( i = 0; i < count; i++ ) {
		const int	item = Q3Menu_Word( at + 12 + i * 4 );

		if ( !Q3Menu_Pointer( item, ITEM_WORDS * 4 ) || Q3Menu_Word( item + word * 4 ) != at
			|| Q3Menu_Word( item + word * 4 + 4 ) != i ) {
			return 0;
		}
	}
	return word;
}

// whether the list of open menus is here
static qboolean Q3Menu_IsStack( int at ) {
	const int	depth = Q3Menu_Word( at );
	int			i;

	if ( depth < 1 || depth > MAX_DEPTH || Q3Menu_Word( at + 4 ) != Q3Menu_Word( at + 4 + depth * 4 ) ) {
		return qfalse;
	}
	for ( i = 0; i < depth; i++ ) {
		if ( !Q3Menu_Parent( Q3Menu_Word( at + 8 + i * 4 ) ) ) {
			return qfalse;
		}
	}
	return qtrue;
}

static qboolean Q3Menu_Find( void ) {
	int		at;

	q3m.data = (byte *)VM_Data( uivm, &q3m.length );
	if ( !q3m.data || !CL_NxMenu_ModMenus() ) {
		return qfalse;
	}
	if ( q3m.depthAt ) {
		if ( Q3Menu_Word( q3m.depthAt ) == 0 ) {
			return qfalse;		// no menu is open
		}
		if ( Q3Menu_IsStack( q3m.depthAt ) ) {
			return qtrue;
		}
	}
	// going through all of it takes a moment
	if ( q3m.lastSearch && cls.realtime - q3m.lastSearch < 1000 ) {
		return qfalse;
	}
	q3m.lastSearch = cls.realtime ? cls.realtime : 1;
	q3m.depthAt = 0;
	q3m.fixedPoint = qfalse;
	for ( at = 16; at < q3m.length - 64; at += 4 ) {
		if ( Q3Menu_IsStack( at ) ) {
			q3m.depthAt = at;
			return qtrue;
		}
	}
	return qfalse;
}

// for a new ui module
void CL_Q3Menu_Init( void ) {
	Com_Memset( &q3m, 0, sizeof( q3m ) );
	Com_Memset( &box, 0, sizeof( box ) );
}

static qboolean Q3Menu_Read( void ) {
	int			word, i, j;
	qboolean	floats = qfalse, sizes = qfalse;

	if ( !Q3Menu_Find() ) {
		return qfalse;
	}
	menu.at = Q3Menu_Word( q3m.depthAt + 4 );
	word = Q3Menu_Parent( menu.at );
	menu.cursor = Q3Menu_Word( menu.at );
	menu.count = Q3Menu_Word( menu.at + 8 );
	menu.parentWord = word;
	menu.mouseTexts = qfalse;

	// The four before it are the item's left, top, right and bottom, as whole numbers.
	// CPMA has fractions, and a width and height
	for ( i = 0; i < menu.count; i++ ) {
		const int	item = Q3Menu_Word( menu.at + 12 + i * 4 );

		for ( j = word - 4; j < word; j++ ) {
			floats |= abs( Q3Menu_Word( item + j * 4 ) ) > 0x10000;
		}
	}
	for ( i = 0; i < menu.count; i++ ) {
		q3Item_t	*item = &menu.items[i];
		float		side[4];

		item->at = Q3Menu_Word( menu.at + 12 + i * 4 );
		item->type = Q3Menu_Word( item->at );
		item->flags = Q3Menu_Word( item->at + word * 4 + 8 );
		for ( j = 0; j < 4; j++ ) {
			const int	value = Q3Menu_Word( item->at + ( word - 4 + j ) * 4 );

			side[j] = floats ? Q3Menu_Float( value ) : value;
		}
		item->x1 = side[0];
		item->y1 = side[1];
		item->x2 = side[2];
		item->y2 = side[3];
		sizes |= floats && ( item->x2 < item->x1 || item->y2 < item->y1 );
		menu.mouseTexts |= item->type == TYPE_PTEXT && ( item->flags & FLAG_MOUSEONLY )
			&& !( item->flags & ( FLAG_GRAYED | FLAG_INACTIVE ) );
	}
	for ( i = 0; sizes && i < menu.count; i++ ) {
		menu.items[i].x2 += menu.items[i].x1;
		menu.items[i].y2 += menu.items[i].y1;
	}
	return qtrue;
}

/*
=================
CL_Q3Menu_Cursor, CL_Q3Menu_SetCursor

Where the mod's cursor really is, on its 640x480 screen. Some let it go past the
sides of that on a wide screen and some don't, so it can't be worked out from how far
it has been moved. qfalse if these aren't Quake 3's menus
=================
*/
qboolean CL_Q3Menu_Cursor( float *x, float *y ) {
	int		wordX, wordY;

	if ( !Q3Menu_Find() ) {
		return qfalse;
	}
	wordX = Q3Menu_Word( q3m.depthAt - 8 );
	wordY = Q3Menu_Word( q3m.depthAt - 4 );
	if ( abs( wordX ) > 2000 || abs( wordY ) > 2000 ) {
		q3m.fixedPoint = qtrue;
	}
	*x = q3m.fixedPoint ? wordX / 1024.0f : wordX;
	*y = q3m.fixedPoint ? wordY / 1024.0f : wordY;
	return qtrue;
}

static void Q3Menu_WriteCursor( float x, float y ) {
	const int	scale = q3m.fixedPoint ? 1024 : 1;

	Q3Menu_SetWord( q3m.depthAt - 8, (int)floor( x * scale + 0.5f ) );
	Q3Menu_SetWord( q3m.depthAt - 4, (int)floor( y * scale + 0.5f ) );
	if ( q3m.fixedPoint ) {
		// and rounded
		Q3Menu_SetWord( q3m.depthAt - 16, (int)floor( x + 0.5f ) );
		Q3Menu_SetWord( q3m.depthAt - 12, (int)floor( y + 0.5f ) );
	}
}

qboolean CL_Q3Menu_SetCursor( float x, float y ) {
	float	wasX, wasY;

	if ( !CL_Q3Menu_Cursor( &wasX, &wasY ) ) {
		return qfalse;
	}
	q3m.byPad = q3m.parked = qfalse;
	Q3Menu_WriteCursor( x, y );
	VM_Call( uivm, UI_MOUSE_EVENT, 0, 0 );	// what is it on now
	return qtrue;
}

/*
A screen that opens highlights whatever the cursor is on. If the d-pad left it
somewhere, that is in the way of what the screen would start on, so it goes to the
corner, and is back where it was when it is moved
*/
static void Q3Menu_Park( void ) {
	if ( q3m.byPad && !q3m.parked && CL_Q3Menu_Cursor( &q3m.x, &q3m.y ) ) {
		q3m.parked = qtrue;
		Q3Menu_WriteCursor( 639, 0 );
	}
}

// the cursor is about to be moved by hand
void CL_Q3Menu_Moved( void ) {
	if ( q3m.parked && Q3Menu_Find() ) {
		Q3Menu_WriteCursor( q3m.x, q3m.y );
	}
	q3m.byPad = q3m.parked = qfalse;
}

/*
=================
Highlighting
=================
*/
/*
What is only for the mouse is usually the arrows next to a list that takes the up and
down keys itself. DeFRaG's maps are too, and the arrows to turn their pages
*/
static qboolean Q3Menu_ByMouse( const q3Item_t *item ) {
	return ( item->flags & FLAG_MOUSEONLY ) && menu.mouseTexts
		&& ( item->type == TYPE_PTEXT || item->type == TYPE_BITMAP );
}

static qboolean Q3Menu_CanSelect( const q3Item_t *item ) {
	return !( item->flags & ( FLAG_GRAYED | FLAG_INACTIVE | FLAG_HIDDEN ) )
		&& ( !( item->flags & FLAG_MOUSEONLY ) || Q3Menu_ByMouse( item ) )
		&& item->x2 > item->x1 && item->y2 > item->y1
		&& item->x2 > 0 && item->x1 < 640 && item->y2 > 0 && item->y1 < 480;
}

// Bind IDs in the original CPMA 1.53 and DeFRaG 1.91 Controls menus.
// CPMA omits Center View. DeFRaG adds the hook after the chat keys.
const char *CL_Q3Menu_BindAction( const char **label ) {
	static const struct { const char *command, *label; } actions[] = {
		{ "+scores", "show scores" }, { "+button2", "use item" },
		{ "+speed", "run / walk" }, { "+forward", "walk forward" },
		{ "+back", "backpedal" }, { "+moveleft", "step left" },
		{ "+moveright", "step right" }, { "+moveup", "up / jump" },
		{ "+movedown", "down / crouch" }, { "+left", "turn left" },
		{ "+right", "turn right" }, { "+strafe", "sidestep / turn" },
		{ "+lookup", "look up" }, { "+lookdown", "look down" },
		{ "+mlook", "mouse look" }, { "centerview", "center view" }, { "+zoom", "zoom view" },
		{ "weapon 1", "gauntlet" }, { "weapon 2", "machinegun" }, { "weapon 3", "shotgun" },
		{ "weapon 4", "grenade launcher" }, { "weapon 5", "rocket launcher" },
		{ "weapon 6", "lightning" }, { "weapon 7", "railgun" },
		{ "weapon 8", "plasma gun" }, { "weapon 9", "BFG" },
		{ "+attack", "attack" }, { "weapprev", "prev weapon" }, { "weapnext", "next weapon" },
		{ "+button3", "gesture" }, { "messagemode", "chat" }, { "messagemode2", "chat - team" },
		{ "messagemode3", "chat - target" }, { "messagemode4", "chat - attacker" },
		{ "+button5", "grappling hook" }
	};
	const qboolean cpma = CL_IsCPMA();
	const q3Item_t *item;
	int id, offset, i, tabs = 0;

	if ( ( !cpma && Q_stricmp( FS_GetCurrentGameDir(), "defrag" ) ) || !Q3Menu_Read()
		|| menu.cursor < 0 || menu.cursor >= menu.count
		|| menu.parentWord != ( cpma ? 8 : 9 ) || menu.count != ( cpma ? 49 : 53 ) ) {
		return NULL;
	}
	item = &menu.items[menu.cursor];
	if ( item->type != TYPE_ACTION || !Q3Menu_CanSelect( item ) ) {
		return NULL;
	}
	// Reject other screens and the greyed-out tabs during key capture.
	// The ID is immediately before position and bounds in both layouts.
	offset = ( menu.parentWord - 7 ) * 4;
	for ( i = 0; i < menu.count; i++ ) {
		const q3Item_t *tab = &menu.items[i];

		if ( tab->type == TYPE_PTEXT && Q3Menu_CanSelect( tab ) ) {
			int n = Q3Menu_Word( tab->at + offset );

			if ( n >= 100 && n <= 103 ) {
				tabs |= 1 << ( n - 100 );
			}
		}
	}
	id = Q3Menu_Word( item->at + offset );
	if ( tabs != 15 || id < 0 || id >= ( cpma ? 33 : ARRAY_LEN( actions ) ) ) {
		return NULL;
	}
	if ( cpma && id >= 15 ) {
		id++;
	}
	*label = actions[id].label;
	return actions[id].command;
}

// the item the mod will say is under the cursor: the first one that is
static int Q3Menu_ItemAt( float x, float y ) {
	int		i;

	for ( i = 0; i < menu.count; i++ ) {
		const q3Item_t	*item = &menu.items[i];

		if ( !( item->flags & ( FLAG_GRAYED | FLAG_INACTIVE ) ) && x >= item->x1 && x <= item->x2
			&& y >= item->y1 && y <= item->y2 ) {
			return i;
		}
	}
	return -1;
}

static void Q3Menu_Select( int n ) {
	static const float	places[] = { 1.0f, 0.5f, 0.0f, 0.75f, 0.25f };
	const q3Item_t		*item = &menu.items[n];
	const float			edge = MIN( 4.0f, ( item->x2 - item->x1 ) * 0.25f );
	const float			left = MAX( item->x1 + edge, 2.0f ), right = MIN( item->x2 - edge, 638.0f );
	const float			y = ( item->y1 + item->y2 ) * 0.5f;
	int					i;

	// at the end of the words if it can be, so it doesn't cover them
	for ( i = 0; i < ARRAY_LEN( places ); i++ ) {
		const float	x = floor( left + ( right - left ) * places[i] );

		if ( Q3Menu_ItemAt( x, floor( y ) ) == n ) {
			CL_Q3Menu_SetCursor( x, floor( y ) );
			q3m.byPad = qtrue;
			break;
		}
	}
	// something else is in front of it
	if ( Q3Menu_Word( menu.at ) != n ) {
		Q3Menu_SetWord( menu.at + 4, Q3Menu_Word( menu.at ) );
		Q3Menu_SetWord( menu.at, n );
	}
}

/*
=================
Q3Menu_InDirection

The item to go to from the highlighted one, or -1. This is how our own menus do it
(Menu_FindInDirection in q3_ui/ui_qmenu.c), but left and right stay in the same row
if there is something in it
=================
*/
static int Q3Menu_InDirection( int dx, int dy ) {
	const q3Item_t	*from = &menu.items[menu.cursor];
	int				i, best = -1, wrap = -1;
	qboolean		bestInRow = qfalse;
	float			bestScore = 1e9f, wrapScore = 1e9f;

	for ( i = 0; i < menu.count; i++ ) {
		const q3Item_t	*item = &menu.items[i];
		float			ahead, aside, gap, size, score;
		qboolean		inRow;

		if ( i == menu.cursor || !Q3Menu_CanSelect( item ) ) {
			continue;
		}
		// distances are between centers, doubled
		ahead = ( item->x1 + item->x2 - from->x1 - from->x2 ) * dx + ( item->y1 + item->y2 - from->y1 - from->y2 ) * dy;
		if ( dx ) {
			aside = fabs( item->y1 + item->y2 - from->y1 - from->y2 );
			gap = MAX( item->y1 - from->y2, from->y1 - item->y2 );
			size = ( item->x2 - item->x1 + from->x2 - from->x1 ) * 0.5f;
		} else {
			aside = fabs( item->x1 + item->x2 - from->x1 - from->x2 );
			gap = MAX( item->x1 - from->x2, from->x1 - item->x2 );
			size = ( item->y2 - item->y1 + from->y2 - from->y1 ) * 0.5f;
		}
		inRow = dx && gap < 0;
		gap = MAX( gap, 0 );

		if ( ahead > size ) {
			score = ahead + gap * 6 + aside * 0.5f;
			if ( inRow == bestInRow ? score < bestScore : inRow ) {
				bestScore = score;
				bestInRow = inRow;
				best = i;
			}
		} else if ( -ahead > size && !gap ) {
			// behind, in line: the furthest one is where it wraps to
			score = ahead + aside * 0.5f;
			if ( score < wrapScore ) {
				wrapScore = score;
				wrap = i;
			}
		}
	}
	return best < 0 && dy ? wrap : best;
}

// a key for the highlighted item. qfalse if it did nothing with it
static qboolean Q3Menu_Key( int key ) {
	int			before[ITEM_WORDS], i;
	const int	item = menu.items[menu.cursor].at;
	qboolean	changed;

	Com_Memcpy( before, q3m.data + item, sizeof( before ) );
	q3m.quiet = qtrue;		// a list that can't go on buzzes
	q3m.sound = 0;
	VM_Call( uivm, UI_KEY_EVENT, key, qtrue );
	q3m.quiet = qfalse;

	changed = !uivm || Q3Menu_Word( q3m.depthAt ) == 0 || Q3Menu_Word( q3m.depthAt + 4 ) != menu.at
		|| Q3Menu_Word( menu.at ) != menu.cursor;
	for ( i = 0; i < ITEM_WORDS && !changed; i++ ) {
		changed = Q3Menu_Word( item + i * 4 ) != before[i];
	}
	if ( changed && q3m.sound ) {
		S_StartLocalSound( q3m.sound, q3m.channel );
	}
	return changed;
}

/*
CPMA has lists of a single line where Quake 3 has something to choose with left and
right. Up and down change those, which should leave them instead
*/
static qboolean Q3Menu_IsChoice( const q3Item_t *item ) {
	return item->type == TYPE_SCROLLLIST && item->y2 - item->y1 < 24;
}

// the next choice, or the one before, and around from the last to the first
static void Q3Menu_Choose( int dir ) {
	int		i;

	if ( Q3Menu_Key( dir > 0 ? K_DOWNARROW : K_UPARROW ) ) {
		return;
	}
	for ( i = 0; i < 100 && Q3Menu_Key( dir > 0 ? K_UPARROW : K_DOWNARROW ); i++ ) {
	}
}

// a list with a single value has nothing to change
static qboolean Q3Menu_HasValues( const q3Item_t *item ) {
	return item->type != TYPE_SPINCONTROL || Q3Menu_Word( item->at + ( menu.parentWord + 8 ) * 4 ) != 1;
}

/*
=================
CL_Q3Menu_Misses

Whether a click where the cursor is would change the highlighted option from somewhere
else on the screen. Quake 3's menus don't check, which is a problem when tapping
=================
*/
qboolean CL_Q3Menu_Misses( void ) {
	const q3Item_t	*item;
	float			x, y;

	if ( !Q3Menu_Read() || menu.cursor < 0 || menu.cursor >= menu.count || !CL_Q3Menu_Cursor( &x, &y ) ) {
		return qfalse;
	}
	item = &menu.items[menu.cursor];
	return ( item->type == TYPE_SLIDER || item->type == TYPE_SPINCONTROL || item->type == TYPE_RADIOBUTTON
		|| Q3Menu_IsChoice( item ) ) && Q3Menu_ItemAt( x, y ) != menu.cursor;
}

// the menu is about to make a sound. qtrue if it is to wait
qboolean CL_Q3Menu_Sound( int sound, int channel ) {
	if ( q3m.quiet ) {
		q3m.sound = sound;
		q3m.channel = channel;
	}
	return q3m.quiet;
}

/*
=================
CL_Q3Menu_Arrow

The d-pad (0 up, 1 down, 2 left, 3 right). qfalse if it is for the mod to deal with
=================
*/
qboolean CL_Q3Menu_Arrow( int dir, int key ) {
	const q3Item_t	*item;
	int				type, next;

	if ( !Q3Menu_Read() || menu.cursor < 0 || menu.cursor >= menu.count
		|| !Q3Menu_CanSelect( &menu.items[menu.cursor] ) ) {
		return qfalse;
	}

	item = &menu.items[menu.cursor];
	type = item->type;
	if ( Q3Menu_IsChoice( item ) ) {
		if ( dir >= 2 ) {
			Q3Menu_Choose( dir == 2 ? -1 : 1 );
			return qtrue;
		}
	} else if ( type == TYPE_SCROLLLIST ) {
		// it only lets go at its ends
		if ( Q3Menu_Key( key ) ) {
			return qtrue;
		}
	} else if ( dir >= 2 && ( type == TYPE_SLIDER || type == TYPE_SPINCONTROL
		|| type == TYPE_FIELD || type == TYPE_RADIOBUTTON ) && Q3Menu_HasValues( item ) ) {
		return qfalse;		// changes it
	}

	next = Q3Menu_InDirection( dir == 2 ? -1 : dir == 3, dir == 0 ? -1 : dir == 1 );
	if ( next >= 0 ) {
		Q3Menu_Select( next );
	}
	return qtrue;
}

/*
=================
Text boxes

The highlighted one is put in the same cvars as our own menus use (see
Key_KeyboardText), for the Switch's keyboard to start with its text and for X to delete
=================
*/
#define EDIT_LINE	256			// MAX_EDIT_LINE, which the most it takes comes after

// where a box's text is. CPMA has a few more things before it than Quake 3. The last place
// that fits, as the cursor can look like the width of a box that starts before it
static int Q3Menu_BoxText( const q3Item_t *item ) {
	int		i, j;

	for ( i = menu.parentWord + 15; i >= menu.parentWord + 9; i-- ) {
		const int	at = item->at + i * 4;
		const int	cursor = Q3Menu_Word( at - 12 ), scroll = Q3Menu_Word( at - 8 ), width = Q3Menu_Word( at - 4 );
		const int	max = Q3Menu_Word( at + EDIT_LINE );

		if ( at + EDIT_LINE + 4 > q3m.length || width < 1 || width > EDIT_LINE || cursor < 0
			|| cursor >= EDIT_LINE || scroll < 0 || scroll > cursor || max < 0 || max > EDIT_LINE ) {
			continue;
		}
		for ( j = 0; j < EDIT_LINE && q3m.data[at + j] >= ' '; j++ ) {
		}
		if ( j < EDIT_LINE && !q3m.data[at + j] && cursor <= j ) {
			return at;
		}
	}
	return 0;
}

static void Q3Menu_BoxCursor( int cursor ) {
	const int	width = Q3Menu_Word( box.textAt - 4 );

	Q3Menu_SetWord( box.textAt - 12, cursor );
	Q3Menu_SetWord( box.textAt - 8, MAX( cursor - width + 1, 0 ) );
}

static void Q3Menu_SetBoxText( const char *text ) {
	const int	max = box.maxChars > 0 ? MIN( box.maxChars, EDIT_LINE - 1 ) : EDIT_LINE - 1;
	int			length = 0;

	for ( ; *text && length < max; text++ ) {
		int		c = (byte)*text;

		if ( c < ' ' || ( ( box.flags & FLAG_NUMBERSONLY ) && isalpha( c ) ) ) {
			continue;
		}
		if ( box.flags & FLAG_LOWERCASE ) {
			c = tolower( c );
		} else if ( box.flags & FLAG_UPPERCASE ) {
			c = toupper( c );
		}
		q3m.data[box.textAt + length++] = c;
	}
	Com_Memset( q3m.data + box.textAt + length, 0, EDIT_LINE - length );
	Q3Menu_BoxCursor( length );
}

// every frame. "usable" if keys go to the menu
void CL_Q3Menu_TextFrame( qboolean usable ) {
	const int		was = box.itemAt, wasIn = box.menuAt;
	const q3Item_t	*item = NULL;
	int				text = 0;

	if ( usable && Q3Menu_Read() && menu.cursor >= 0 && menu.cursor < menu.count ) {
		item = &menu.items[menu.cursor];
		if ( item->type == TYPE_FIELD && Q3Menu_CanSelect( item ) ) {
			text = Q3Menu_BoxText( item );
		}
	}

	if ( Cvar_VariableIntegerValue( "nx_field_done" ) ) {
		Cvar_Set( "nx_field_done", "0" );
		// it is for the one that was highlighted then
		if ( text && item->at == was && menu.at == wasIn ) {
			Q3Menu_SetBoxText( Cvar_VariableString( "nx_field" ) );
		}
	}

	if ( !text ) {
		if ( was ) {
			box.itemAt = 0;
			Cvar_Set( "nx_textfield", "0" );
			Cvar_Set( "nx_field", "" );
		}
		return;
	}

	box.menuAt = menu.at;
	box.itemAt = item->at;
	box.textAt = text;
	box.maxChars = Q3Menu_Word( text + EDIT_LINE );
	box.flags = item->flags;
	if ( item->at != was || menu.at != wasIn ) {
		// after the text, as there is nothing to delete before it
		if ( !Q3Menu_Word( text - 12 ) ) {
			Q3Menu_BoxCursor( strlen( (const char *)q3m.data + text ) );
		}
		Cvar_Set( "nx_textfield", "1" );
		Cvar_SetValue( "nx_field_max", box.maxChars );
		Cvar_SetValue( "nx_field_numbers", ( box.flags & FLAG_NUMBERSONLY ) != 0 );
	}
	if ( strcmp( Cvar_VariableString( "nx_field" ), (const char *)q3m.data + text ) ) {
		Cvar_Set( "nx_field", (const char *)q3m.data + text );
	}
}

// A on the box, or a click or tap on it, shows the keyboard. qfalse if it is something
// else, or a real keyboard is used
qboolean CL_Q3Menu_OpenBox( qboolean click ) {
	float	x, y;

	if ( !Cvar_VariableIntegerValue( "nx_osk" ) || !Q3Menu_Read() || menu.cursor < 0 || menu.cursor >= menu.count
		|| menu.items[menu.cursor].type != TYPE_FIELD ) {
		return qfalse;
	}
	if ( click && ( !CL_Q3Menu_Cursor( &x, &y ) || Q3Menu_ItemAt( x, y ) != menu.cursor ) ) {
		return qfalse;
	}
	CL_Q3Menu_TextFrame( qtrue );		// it may only just have been highlighted
	if ( !box.itemAt ) {
		return qfalse;
	}
	Cbuf_AddText( "showosk\n" );
	return qtrue;
}

/*
=================
CL_Q3Menu_Enter

The A button. After picking something from a list, or a picture such as a map's, it goes
on to the button that uses it, at the bottom right. qfalse if it is for the mod
=================
*/
#define PICTURE_SIZE	60		// buttons aren't this tall

qboolean CL_Q3Menu_Enter( void ) {
	int				i, best = -1;
	const q3Item_t	*from;

	if ( !Q3Menu_Read() || menu.cursor < 0 || menu.cursor >= menu.count ) {
		return qfalse;
	}
	Q3Menu_Park();
	from = &menu.items[menu.cursor];
	if ( from->type == TYPE_SCROLLLIST ) {
		if ( Q3Menu_Key( K_ENTER ) ) {
			return qtrue;
		}
		if ( Q3Menu_IsChoice( from ) ) {
			Q3Menu_Choose( 1 );
			return qtrue;
		}
	} else if ( Q3Menu_ByMouse( from ) ) {
		const int	type = from->type;

		Q3Menu_Key( K_MOUSE1 );
		if ( type != TYPE_PTEXT || !uivm || Q3Menu_Word( q3m.depthAt ) == 0
			|| Q3Menu_Word( q3m.depthAt + 4 ) != menu.at || Q3Menu_Word( menu.at ) != menu.cursor ) {
			return qtrue;
		}
	} else if ( from->type == TYPE_BITMAP && from->y2 - from->y1 >= PICTURE_SIZE && from->y1 < 380 ) {
		Q3Menu_Key( K_ENTER );
		if ( !uivm || Q3Menu_Word( q3m.depthAt ) == 0 || Q3Menu_Word( q3m.depthAt + 4 ) != menu.at
			|| Q3Menu_Word( menu.at ) != menu.cursor ) {
			return qtrue;		// it went somewhere itself
		}
	} else {
		return qfalse;
	}
	for ( i = 0; i < menu.count; i++ ) {
		const q3Item_t	*item = &menu.items[i];

		if ( Q3Menu_CanSelect( item ) && ( item->type == TYPE_BITMAP || item->type == TYPE_PTEXT
			|| item->type == TYPE_BTEXT ) && item->y1 > 380 && item->x1 > 320
			&& ( best < 0 || item->x2 > menu.items[best].x2 ) ) {
			best = i;
		}
	}
	if ( best >= 0 ) {
		Q3Menu_Select( best );
	}
	return qtrue;
}

#endif
