/*
===========================================================================
Text boxes in Urban Terror's menus

Its menus are Team Arena's, with code of their own. A click on a text box starts
editing at the first letter and types over what is there. Here the Switch's keyboard
opens instead, with the text in it, and X, left and right work while a box is only
highlighted. As in our own menus (see Key_KeyboardText).

Nothing is known about the inside of the mod's code. This goes by what it asks of the
engine:
- the menu files, which it reads through the engine, say which boxes there are
- a highlighted box's text is drawn in a color that pulses, right after its cvar is read
- typing over ("overstrike") is turned on when editing starts, and nowhere else

This program is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free Software
Foundation; either version 2 of the License, or (at your option) any later
version.
===========================================================================
*/

#include "client.h"

#ifdef __SWITCH__	// mod menus

#define MAX_BOXES		128
#define BOX_TEXT		255		// the most that the menus take
#define LIT_LASTS		200		// ms, as the color is an ordinary one for a moment in every pulse

#define TYPE_EDIT		4		// ITEM_TYPE_EDITFIELD
#define TYPE_NUMBER		9		// ITEM_TYPE_NUMERICFIELD

typedef struct {
	char		cvar[MAX_CVAR_VALUE_STRING];
	int			type;
	int			maxChars;		// 0 if the file doesn't say
	float		rect[4];		// on the 640x480 screen
	vec4_t		focusColor;		// of its menu
} textBox_t;

static textBox_t	boxes[MAX_BOXES];
static int			numBoxes;

static struct {
	enum { READ_NOTHING, READ_RECT, READ_FOCUS, READ_CVAR, READ_TYPE, READ_MAX }	next;
	int			numbersLeft;
	float		sign;
	qboolean	inItem;
	qboolean	kept;			// the item is in the list
	float		menuRect[4];
	vec4_t		focusColor;
	textBox_t	item;
} file;

static struct {
	const char	*cvar;			// the box whose text was just asked for, or NULL
	vec4_t		color;			// the last one used
} draw;

static const textBox_t	*lit;			// the highlighted box
static int				litTime;
static const textBox_t	*edited;		// the one being edited
static qboolean			editedLit;		// and it was seen to be highlighted
static qboolean			editing;
static qboolean			started;		// editing started
static qboolean			clicking;
static qboolean			asking;			// for which cvar it is
static char				asked[MAX_CVAR_VALUE_STRING];

static qboolean TextBox_Active( void ) {
	return uivm && CL_NxMenu_ModMenus() && CL_Local_Current() <= 1
		&& !Q_stricmp( Cvar_VariableString( "fs_game" ), "q3ut4" );
}

// the menus are loaded again
void CL_TextBox_Reset( void ) {
	numBoxes = 0;
	lit = edited = NULL;
	editing = started = clicking = asking = qfalse;
	Com_Memset( &file, 0, sizeof( file ) );
	Com_Memset( &draw, 0, sizeof( draw ) );
}

/*
=================
CL_TextBox_Token

Every word of a menu file, as the mod reads it
=================
*/
static void TextBox_KeepItem( void ) {
	const textBox_t	*item = &file.item;

	if ( !file.inItem || !item->cvar[0] || ( item->type != TYPE_EDIT && item->type != TYPE_NUMBER ) ) {
		return;
	}
	if ( !file.kept ) {
		if ( numBoxes == MAX_BOXES ) {
			return;
		}
		numBoxes++;
		file.kept = qtrue;
	}
	boxes[numBoxes - 1] = *item;
	boxes[numBoxes - 1].rect[0] += file.menuRect[0];
	boxes[numBoxes - 1].rect[1] += file.menuRect[1];
	Vector4Copy( file.focusColor, boxes[numBoxes - 1].focusColor );
}

void CL_TextBox_Token( const pc_token_t *token ) {
	float	*numbers;

	if ( file.next == READ_CVAR ) {
		Q_strncpyz( file.item.cvar, token->string, sizeof( file.item.cvar ) );
		file.next = READ_NOTHING;
		TextBox_KeepItem();
		return;
	}
	if ( file.next != READ_NOTHING ) {
		if ( token->string[0] == '-' && !token->string[1] ) {
			file.sign = -1;
			return;
		}
		if ( token->type == TT_NUMBER ) {
			const float	value = atof( token->string ) * file.sign;

			file.sign = 1;
			if ( file.next == READ_TYPE ) {
				file.item.type = value;
			} else if ( file.next == READ_MAX ) {
				file.item.maxChars = value;
			} else {
				numbers = file.next == READ_FOCUS ? file.focusColor : file.inItem ? file.item.rect : file.menuRect;
				numbers[4 - file.numbersLeft] = value;
			}
			if ( --file.numbersLeft <= 0 ) {
				file.next = READ_NOTHING;
				TextBox_KeepItem();
			}
			return;
		}
		file.next = READ_NOTHING;
	}
	if ( token->type == TT_STRING ) {
		return;
	}

	file.sign = 1;
	file.numbersLeft = 1;
	if ( !Q_stricmp( token->string, "menuDef" ) ) {
		Com_Memset( &file, 0, sizeof( file ) );
	} else if ( !Q_stricmp( token->string, "itemDef" ) ) {
		file.inItem = qtrue;
		file.kept = qfalse;
		Com_Memset( &file.item, 0, sizeof( file.item ) );
	} else if ( !Q_stricmp( token->string, "rect" ) ) {
		file.next = READ_RECT;
		file.numbersLeft = 4;
	} else if ( !Q_stricmp( token->string, "focusColor" ) && !file.inItem ) {
		file.next = READ_FOCUS;
		file.numbersLeft = 4;
	} else if ( file.inItem && !Q_stricmp( token->string, "cvar" ) ) {
		file.next = READ_CVAR;
	} else if ( file.inItem && !Q_stricmp( token->string, "type" ) ) {
		file.next = READ_TYPE;
	} else if ( file.inItem && !Q_stricmp( token->string, "maxChars" ) ) {
		file.next = READ_MAX;
	}
}

/*
=================
What is highlighted
=================
*/
static const textBox_t *TextBox_ForCvar( const char *cvar ) {
	int		i;

	for ( i = 0; i < numBoxes; i++ ) {
		if ( !Q_stricmp( boxes[i].cvar, cvar ) ) {
			return &boxes[i];
		}
	}
	return NULL;
}

// it goes between the menu's color for this and 0.8 times that
static qboolean TextBox_Pulses( const vec4_t color, const vec4_t focus ) {
	float	most = 0, scale;
	int		i, at = 0;

	for ( i = 0; i < 4; i++ ) {
		if ( focus[i] > most ) {
			most = focus[i];
			at = i;
		}
	}
	if ( most <= 0 ) {
		return qfalse;
	}
	scale = color[at] / most;
	if ( scale < 0.79f || scale > 0.9999f ) {
		return qfalse;
	}
	for ( i = 0; i < 4; i++ ) {
		if ( fabs( color[i] - focus[i] * scale ) > 0.002f ) {
			return qfalse;
		}
	}
	return qtrue;
}

static void TextBox_Check( const char *cvar ) {
	float	x, y;
	int		i;

	CL_NxMenu_CursorAt( &x, &y );
	for ( i = 0; i < numBoxes; i++ ) {
		const textBox_t	*box = &boxes[i];

		if ( !Q_stricmp( box->cvar, cvar ) && x >= box->rect[0] - 2 && x <= box->rect[0] + box->rect[2] + 2
			&& y >= box->rect[1] - 2 && y <= box->rect[1] + box->rect[3] + 2
			&& TextBox_Pulses( draw.color, box->focusColor ) ) {
			lit = box;
			litTime = cls.realtime;
			return;
		}
	}
}

// the mod asks for a cvar's text
void CL_TextBox_CvarRead( const char *cvar ) {
	const textBox_t	*box;

	if ( asking ) {
		Q_strncpyz( asked, cvar, sizeof( asked ) );
		asking = qfalse;
	}
	draw.cvar = NULL;
	if ( numBoxes && TextBox_Active() ) {
		box = TextBox_ForCvar( cvar );
		if ( box ) {
			TextBox_Check( cvar );		// its label is drawn before, in the same color
			draw.cvar = box->cvar;
		}
	}
}

void CL_TextBox_Color( const float *color ) {
	if ( !color ) {
		return;
	}
	Vector4Copy( color, draw.color );
	if ( draw.cvar ) {
		TextBox_Check( draw.cvar );
		draw.cvar = NULL;
	}
}

// the mod turns typing over on or off. qtrue: it stays off
qboolean CL_TextBox_Overstrike( qboolean on ) {
	if ( !on || !clicking ) {
		return qfalse;
	}
	started = qtrue;
	Key_SetOverstrikeMode( qfalse );
	return qtrue;
}

/*
=================
Editing
=================
*/
static void TextBox_Send( int key ) {
	VM_Call( uivm, UI_KEY_EVENT, key, qtrue );
	VM_Call( uivm, UI_KEY_EVENT, key, qfalse );
}

// To the end of the text. Not with K_END, as that scrolls a box whose menu file doesn't
// say how many letters fit until nothing is left to see
static void TextBox_ToEnd( void ) {
	int		i, length;

	// it looks at the text first, which tells which cvar it is
	asked[0] = '\0';
	asking = qtrue;
	TextBox_Send( K_HOME );
	asking = qfalse;

	length = asked[0] ? strlen( Cvar_VariableString( asked ) ) : 0;
	for ( i = 0; i < length; i++ ) {
		VM_Call( uivm, UI_KEY_EVENT, K_RIGHTARROW, qtrue );
	}
	if ( length ) {
		VM_Call( uivm, UI_KEY_EVENT, K_RIGHTARROW, qfalse );
	}
}

// a key that may start it
static void TextBox_Click( int key ) {
	started = qfalse;
	clicking = qtrue;
	VM_Call( uivm, UI_KEY_EVENT, key, qtrue );
	clicking = qfalse;
	if ( !started || !uivm ) {
		return;
	}
	TextBox_ToEnd();
	editing = qtrue;
	edited = lit && !Q_stricmp( lit->cvar, asked ) ? lit : TextBox_ForCvar( asked );
	editedLit = qfalse;
}

static void TextBox_Start( void ) {
	if ( lit && !editing ) {
		TextBox_Click( K_ENTER );
		if ( uivm ) {
			VM_Call( uivm, UI_KEY_EVENT, K_ENTER, qfalse );
		}
	}
}

static void TextBox_Stop( void ) {
	if ( editing ) {
		editing = qfalse;
		edited = NULL;
		TextBox_Send( K_ENTER );	// does nothing else while editing
	}
}

void CL_TextBox_StopEditing( void ) {
	TextBox_Stop();
	// A cursor jump ends the old field's highlight immediately. Otherwise
	// Left/Right can send Enter to the new button during LIT_LASTS.
	lit = NULL;
}

static void TextBox_SetText( const textBox_t *box, const char *text ) {
	const int	max = box->maxChars > 0 ? MIN( box->maxChars, BOX_TEXT ) : BOX_TEXT;
	char		out[BOX_TEXT + 1];
	int			length = 0;

	for ( ; *text && length < max; text++ ) {
		if ( (byte)*text >= ' ' && ( box->type != TYPE_NUMBER || ( *text >= '0' && *text <= '9' ) ) ) {
			out[length++] = *text;
		}
	}
	out[length] = '\0';
	Cvar_SetSafe( box->cvar, out );
	if ( editing ) {
		TextBox_ToEnd();
	}
}

// every frame, after the menus have drawn. "usable" if keys go to them
void CL_TextBox_Frame( qboolean usable ) {
	static qboolean	shown;
	const textBox_t	*box;
	char			text[BOX_TEXT + 1];

	draw.cvar = NULL;

	// first, as nothing was drawn while the keyboard was open
	if ( Cvar_VariableIntegerValue( "nx_field_done" ) ) {
		Cvar_Set( "nx_field_done", "0" );
		if ( editing && edited ) {
			lit = edited;
			litTime = cls.realtime;
		}
		if ( lit ) {
			TextBox_SetText( lit, Cvar_VariableString( "nx_field" ) );
		}
		// UrT ignores cursor motion while editing. End the edit now so
		// the next tap goes to its target, even on the first-run name box.
		TextBox_Stop();
		lit = NULL;
	}

	if ( lit && ( !usable || cls.realtime - litTime > LIT_LASTS || cls.realtime < litTime ) ) {
		lit = NULL;
	}
	if ( editing && usable ) {
		if ( lit && lit == edited ) {
			editedLit = qtrue;
		} else if ( lit || editedLit ) {
			TextBox_Stop();			// the cursor has moved on
		}
	}
	box = !usable ? NULL : editing && edited ? edited : lit;

	if ( !box ) {
		if ( shown ) {
			shown = qfalse;
			Cvar_Set( "nx_textfield", "0" );
			Cvar_Set( "nx_field", "" );
		}
		return;
	}
	shown = qtrue;
	Cvar_Set( "nx_textfield", "1" );
	Cvar_SetValue( "nx_field_max", box->maxChars > 0 ? MIN( box->maxChars, BOX_TEXT ) : BOX_TEXT );
	Cvar_SetValue( "nx_field_numbers", box->type == TYPE_NUMBER );
	Cvar_VariableStringBuffer( box->cvar, text, sizeof( text ) );
	if ( strcmp( Cvar_VariableString( "nx_field" ), text ) ) {
		Cvar_Set( "nx_field", text );
	}
}

// Left and right on the D-pad move through the text. qfalse if no box is highlighted
qboolean CL_TextBox_Arrow( int key ) {
	if ( !lit || !TextBox_Active() ) {
		return qfalse;
	}
	TextBox_Start();
	if ( !editing ) {
		return qfalse;
	}
	TextBox_Send( key );
	return qtrue;
}

// a key on its way to the menus. qtrue if they have had it
qboolean CL_TextBox_KeyDown( int key ) {
	if ( !TextBox_Active() ) {
		return qfalse;
	}
	switch ( key ) {
		case K_MOUSE1:
		case K_ENTER:
		case K_KP_ENTER:
			if ( !editing || !lit || lit != edited || !Cvar_VariableIntegerValue( "nx_osk" ) ) {
				if ( editing && key != K_MOUSE1 ) {
					TextBox_Stop();
					return qtrue;
				}
				TextBox_Stop();
				TextBox_Click( key );
			}
			if ( editing && edited && Cvar_VariableIntegerValue( "nx_osk" ) ) {	// 0 with a real keyboard
				CL_TextBox_Frame( qtrue );
				Cbuf_AddText( "showosk\n" );
			}
			return qtrue;

		case K_MOUSE2:
		case K_ESCAPE:
		case K_UPARROW:
		case K_DOWNARROW:
		case K_TAB:
			// (it would go on typing in this one)
			TextBox_Stop();
			return qfalse;

		default:
			return qfalse;
	}
}

qboolean CL_TextBox_IsLit( void ) {
	return lit != NULL;
}

// a letter, or X for deleting one, is about to go to the menus
void CL_TextBox_Char( void ) {
	if ( lit && TextBox_Active() ) {
		TextBox_Start();
	}
}

#endif
