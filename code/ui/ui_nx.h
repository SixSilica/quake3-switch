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
// ui_nx.h -- shared by the Switch menu files, ui_nx.c and ui_nx_server.c
//

// building screens in code (ui_nx.c)
void		UI_NX_Color( vec4_t color, float r, float g, float b, float a );
menuDef_t	*UI_NX_Popup( const char *name, float x, float y, float w, float h );
itemDef_t	*UI_NX_Item( menuDef_t *menu, int type, float x, float y, float w, float h, const char *text );
itemDef_t	*UI_NX_Label( menuDef_t *menu, float x, float y, float w, float h, const char *text );
itemDef_t	*UI_NX_Button( menuDef_t *menu, float x, float y, float w, float h, const char *text, const char *command );
void		UI_NX_Center( itemDef_t *item, float center );
void		UI_NX_Highlight( menuDef_t *menu, itemDef_t *item );
void		UI_NX_Focus( menuDef_t *menu );

// opening and going back
qboolean	UI_NX_IsOurs( menuDef_t *menu );
void		UI_NX_Show( menuDef_t *menu );
void		UI_NX_Back( menuDef_t *menu );

void		UI_NX_SplitDraw( void );		// ui_nx.c

// servers, hosting and missing maps (ui_nx_server.c)
void		UI_NX_AddServerMenus( void );
qboolean	UI_NX_ServerScript( const char *name, char **args );
qboolean	UI_NX_ServerListPicked( itemDef_t *item );
void		UI_NX_OpenServer( void );
void		UI_NX_ServerFrame( menuDef_t *menu );
int			UI_SourceForLAN( void );		// ui_main.c
void		UI_NX_RefreshPlayer( void );	// ui_main.c
