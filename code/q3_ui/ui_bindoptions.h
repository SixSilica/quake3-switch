// Shared by the Quake III and OpenArena Controls menus.
static menuframework_s bindMenu;
static menutext_s bindChoices[3];
static int bindCursorX, bindCursorY;
static qboolean resetAll;

static void Controls_BindChoice( void *ptr, int event ) {
	int choice = ((menucommon_s *)ptr)->id;

	if ( event != QM_ACTIVATED )
		return;

	uis.cursorx = bindCursorX;
	uis.cursory = bindCursorY;
	UI_PopMenu();
	if ( choice == 1 ) {
		if ( s_controls.changesmade )
			Controls_SetBindings();
		trap_Cmd_ExecuteText( EXEC_NOW, va( "nx_padbinds default \"%s\"\n", g_bindings[unbindId].command ) );
		Controls_GetBindings();
		Controls_Update();
	} else if ( choice == 2 ) {
		Controls_Unbind_Action( qtrue );
	}
}

static sfxHandle_t Controls_BindChoiceKey( int key ) {
	if ( key == K_ESCAPE || key == K_MOUSE2 ) {
		Controls_BindChoice( &bindChoices[0], QM_ACTIVATED );
		return menu_null_sound;
	}
	if ( key == K_LEFTARROW )
		key = K_UPARROW;
	if ( key == K_RIGHTARROW )
		key = K_DOWNARROW;
	return Menu_DefaultKey( &bindMenu, key );
}

static void Controls_BindChoiceDraw( void ) {
	static vec4_t panel = { 0.04f, 0.04f, 0.08f, 0.95f };

	UI_FillRect( 150, 148, 340, 184, panel );
	UI_DrawProportionalString( 320, 168, unbindName, UI_CENTER|UI_SMALLFONT, color_yellow );
	UI_FillRect( 180, 203 + bindMenu.cursor * 34, 280, 30, listbar_color );
	Menu_Draw( &bindMenu );
}

static void Controls_BindOptions( void ) {
	static char *labels[] = { "Back", "Default", "Unbind" };
	int i;

	memset( &bindMenu, 0, sizeof( bindMenu ) );
	memset( bindChoices, 0, sizeof( bindChoices ) );
	bindMenu.draw = Controls_BindChoiceDraw;
	bindMenu.key = Controls_BindChoiceKey;
	bindMenu.wrapAround = qtrue;
	bindMenu.fullscreen = s_controls.menu.fullscreen;
	for ( i = 0; i < 3; i++ ) {
		menutext_s *item = &bindChoices[i];

		item->generic.type = MTYPE_PTEXT;
		item->generic.flags = QMF_CENTER_JUSTIFY|QMF_PULSEIFFOCUS;
		item->generic.callback = Controls_BindChoice;
		item->generic.id = i;
		item->generic.x = 320;
		item->generic.y = 207 + i * 34;
		item->string = labels[i];
		item->color = colorWhite;
		item->style = UI_CENTER|UI_SMALLFONT;
		Menu_AddItem( &bindMenu, item );
	}
	// The first mouse update must not select an option under the old cursor.
	{
		menucommon_s *row = Menu_ItemAtCursor( &s_controls.menu );

		bindCursorX = ( row->left + row->right ) / 2;
		bindCursorY = ( row->top + row->bottom ) / 2;
	}
	uis.cursorx = 224;	// keep the pointer clear of the highlighted label
	uis.cursory = 217;
	UI_PushMenu( &bindMenu );
}
