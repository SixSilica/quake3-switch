/*
===========================================================================
What is on the command wheel (+commandwheel): team orders in team games, the
radio in Urban Terror, getting ready and voting in CPMA, or whatever the player has put in cl_commandWheel1 to 9.

Holding, picking and letting go are in cl_input.c, with the weapon wheel, and
cl_scrn.c draws it. Everything here is sent as an ordinary command, the same as
the games' own menus send, so it works on any server.

This program is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free Software
Foundation; either version 2 of the License, or (at your option) any later
version.
===========================================================================
*/

#include "client.h"

typedef struct {
	const char	*label;
	const char	*command;
} wheelItem_t;

typedef struct {
	const char			*title;
	const wheelItem_t	*items;		// up to WHEEL_SLOTS - 1, ending with a NULL label
	int					gametype;	// the only one it is for, or -1
} wheelPage_t;

// bots know these, they are what the games' own order menus say
#define SAY( label, text )		{ label, "say_team \"" text "\"" }
#define FOLLOW					SAY( "Follow Me", "everyone follow me" )
#define ROAM					SAY( "Roam", "everyone roam" )
#define CAMP					SAY( "Camp Here", "everyone camp here" )
#define REPORT					SAY( "Report", "everyone report" )
#define DEFEND					SAY( "Defend the Base", "everyone defend the base" )
#define LEADER					SAY( "I Am the Leader", "i am the leader" )
#define NOTLEADER				SAY( "I Relinquish Command", "i stop being the leader" )
#define BACKUP					SAY( "Need Backup", "I need backup!" )	// just for people
#define END						{ NULL, NULL }

static const wheelItem_t teamOrders[] = {
	FOLLOW, ROAM, CAMP, BACKUP, REPORT, LEADER, NOTLEADER, END
};

static const wheelItem_t ctfOrders[] = {
	DEFEND, SAY( "Get Enemy Flag", "everyone get enemy flag" ),
	FOLLOW, CAMP, BACKUP, REPORT, LEADER, NOTLEADER, END
};

// OpenArena words some of them its own way, and has more game types
static const wheelItem_t oaCtfOrders[] = {
	DEFEND, SAY( "Get Enemy Flag", "everyone get the enemy flag" ),
	FOLLOW, CAMP, BACKUP, REPORT, LEADER, NOTLEADER, END
};

static const wheelItem_t oaOneFlagOrders[] = {
	DEFEND, SAY( "Get the Flag", "everyone get the flag" ),
	FOLLOW, CAMP, BACKUP, REPORT, LEADER, NOTLEADER, END
};

static const wheelItem_t oaBaseOrders[] = {
	DEFEND, SAY( "Attack the Enemy Base", "everyone attack the base" ),
	FOLLOW, CAMP, BACKUP, REPORT, LEADER, NOTLEADER, END
};

static const wheelItem_t oaDominationOrders[] = {
	SAY( "Dominate Point A", "everyone dominate point A" ),
	SAY( "Dominate Point B", "everyone dominate point B" ),
	FOLLOW, ROAM, CAMP, BACKUP, REPORT, LEADER, NOTLEADER, END
};

// Team Arena's are spoken
#define VOICE( label, id )		{ label, "cmd vsay_team " id }
#define V_DEFEND				VOICE( "Defend", "defend" )
#define V_FOLLOW				VOICE( "Follow Me", "followme" )
#define V_ROAM					VOICE( "Roam", "patrol" )
#define V_CARRIER				VOICE( "Escort the Carrier", "followflagcarrier" )
#define V_ATTACKED				VOICE( "Base Under Attack", "baseattack" )
#define V_LEADER				VOICE( "I Am the Leader", "startleader" )
#define V_NOTLEADER				VOICE( "I Relinquish Command", "stopleader" )

static const wheelItem_t taTeamOrders[] = {
	V_FOLLOW, V_ROAM, BACKUP, V_LEADER, V_NOTLEADER, END
};

static const wheelItem_t taCtfOrders[] = {
	V_DEFEND, VOICE( "Get Enemy Flag", "getflag" ), VOICE( "Return Our Flag", "returnflag" ),
	V_CARRIER, V_FOLLOW, V_ROAM, V_ATTACKED, V_LEADER, V_NOTLEADER, END
};

static const wheelItem_t taOneFlagOrders[] = {
	V_DEFEND, VOICE( "Get the Flag", "getflag" ),
	V_CARRIER, V_FOLLOW, V_ROAM, V_ATTACKED, V_LEADER, V_NOTLEADER, END
};

static const wheelItem_t taBaseOrders[] = {
	V_DEFEND, VOICE( "Attack", "offense" ),
	V_FOLLOW, V_ROAM, V_ATTACKED, BACKUP, V_LEADER, V_NOTLEADER, END
};

// Urban Terror's radio, numbered as in its own radio menu. The words after the
// numbers are what goes in the chat
#define RADIO( numbers, label )			{ label, "ut_radio " numbers " " label }
#define RADIOTEXT( numbers, label, text )	{ label, "ut_radio " numbers " " text }

static const wheelItem_t utResponses[] = {
	RADIO( "1 1", "Affirmative" ),
	RADIO( "1 2", "Negative" ),
	RADIO( "1 3", "I'm on it!" ),
	RADIO( "1 4", "Area secured" ),
	RADIO( "1 5", "Base is secure" ),
	RADIOTEXT( "1 6", "Medic on the way", "Medic on the way, hang in there" ),
	RADIO( "1 7", "I've got your back" ),
	RADIO( "1 8", "Enemy terminated" ),
	END
};

static const wheelItem_t utOrders[] = {
	RADIO( "2 1", "Move in" ),
	RADIOTEXT( "2 2", "Fall back", "Fall back and regroup!" ),
	RADIO( "2 3", "Hold your position" ),
	RADIO( "2 4", "Stick with me" ),
	RADIO( "2 5", "Cover me" ),
	RADIO( "2 6", "Requesting backup" ),
	RADIO( "2 7", "Go for the objective" ),
	RADIO( "2 8", "Flank them!" ),
	RADIOTEXT( "2 9", "Double time", "Double time, let's move!" ),
	END
};

static const wheelItem_t utCondition[] = {
	RADIO( "3 1", "I'm moving in" ),
	RADIO( "3 2", "Awaiting orders" ),
	RADIO( "3 3", "I need a medic!" ),
	RADIO( "3 4", "Objective in sight" ),
	RADIO( "3 5", "Objective is clear" ),
	RADIO( "3 6", "I'm attacking" ),
	RADIO( "3 7", "I'm defending" ),
	RADIO( "3 8", "I'm flanking" ),
	RADIO( "3 9", "Holding here" ),
	END
};

static const wheelItem_t utQueries[] = {
	RADIO( "4 1", "Status?" ),
	RADIO( "4 2", "Objective status?" ),
	RADIO( "4 3", "Base status?" ),
	RADIO( "4 4", "Where's the enemy?" ),
	RADIO( "4 5", "Where are the medics?" ),
	RADIO( "4 6", "Anyone need support?" ),
	RADIO( "4 7", "Anyone need a medic?" ),
	RADIO( "4 8", "Who's ya daddy?" ),
	RADIO( "4 9", "How the hell are ya?" ),
	END
};

static const wheelItem_t utEnemy[] = {
	RADIO( "5 1", "Enemy spotted" ),
	RADIO( "5 2", "Enemy heard" ),
	RADIO( "5 3", "Enemy is flanking!" ),
	RADIOTEXT( "5 4", "Enemy your way!", "Enemy headed your way!" ),
	RADIO( "5 5", "Incoming!" ),
	RADIO( "5 9", "Objective in danger!" ),
	END
};

// ordered so the four directions are about where they are on a compass
static const wheelItem_t utDirections[] = {
	RADIO( "6 1", "North" ),
	RADIO( "6 6", "High" ),
	RADIO( "6 3", "East" ),
	RADIO( "6 9", "Here" ),
	RADIO( "6 2", "South" ),
	RADIO( "6 5", "Base" ),
	RADIO( "6 8", "Water" ),
	RADIO( "6 4", "West" ),
	RADIO( "6 7", "Low" ),
	END
};

static const wheelItem_t utFlag[] = {
	RADIO( "7 1", "I've got the flag" ),
	RADIO( "7 2", "Going for the flag" ),
	RADIO( "7 3", "They have our flag" ),
	RADIOTEXT( "7 4", "Base overrun!", "Base is being overrun!" ),
	RADIO( "7 5", "Recover the flag!" ),
	RADIO( "7 6", "Flag exiting left" ),
	RADIO( "7 7", "Flag exiting right" ),
	RADIO( "7 8", "Flag exiting front" ),
	RADIO( "7 9", "Flag exiting back" ),
	END
};

static const wheelItem_t utBomb[] = {
	RADIOTEXT( "8 1", "Heading to A", "Heading to Bombsite A" ),
	RADIOTEXT( "8 2", "Heading to B", "Heading to Bombsite B" ),
	RADIOTEXT( "8 3", "Enemy at A", "Enemy at Bombsite A" ),
	RADIOTEXT( "8 4", "Enemy at B", "Enemy at Bombsite B" ),
	RADIO( "8 5", "I have the bomb" ),
	RADIO( "8 6", "The bomb is loose!" ),
	END
};

static const wheelItem_t utMisc[] = {
	RADIO( "9 1", "Good job, team" ),
	RADIO( "9 2", "Nice one" ),
	RADIO( "9 3", "Check your fire!" ),
	RADIO( "9 4", "Sorry about that" ),
	RADIO( "9 5", "Whatever" ),
	RADIO( "9 6", "No problem" ),
	RADIO( "9 7", "Oh, you idiot!" ),
	RADIO( "9 8", "What the...?" ),
	RADIO( "9 9", "Thanks" ),
	END
};

#define UT_CTF		7	// its game types
#define UT_BOMB		8

// page 1 is the first of these. They are the slots of page 0
static const wheelPage_t utPages[] = {
	{ "Responses", utResponses, -1 },
	{ "Orders", utOrders, -1 },
	{ "Condition", utCondition, -1 },
	{ "Enemy Activity", utEnemy, -1 },
	{ "Directions", utDirections, -1 },
	{ "Queries", utQueries, -1 },
	{ "Capture the Flag", utFlag, UT_CTF },
	{ "Bomb", utBomb, UT_BOMB },
	{ "Other", utMisc, -1 },
};

// CPMA only has keys for these, and a match doesn't start until everyone is ready
#define CPMA_ORDERS		1	// the page after it

static const wheelItem_t cpmaMatch[] = {
	{ "Ready", "ready" },
	{ "Vote Yes", "vote yes" },
	{ "Time-Out", "timeout" },
	{ "Time-In", "timein" },
	{ "Vote No", "vote no" },
	{ "Not Ready", "unready" },
	END
};

#define NUM_CUSTOM		( WHEEL_SLOTS - 1 )
#define CUSTOM_SIZE		256

static cvar_t	*customCvars[NUM_CUSTOM];	// cl_commandWheel1 to 9
static char		customText[NUM_CUSTOM][CUSTOM_SIZE];

/*
=================
CL_CommandWheelInit

"label|command" each. The game's own are there for as long as all are empty
=================
*/
void CL_CommandWheelInit( void ) {
	int		i;

	for ( i = 0; i < NUM_CUSTOM; i++ ) {
		customCvars[i] = Cvar_Get( va( "cl_commandWheel%i", i + 1 ), "", CVAR_ARCHIVE );
	}
}

static int CL_CustomItems( wheelItem_t items[WHEEL_SLOTS] ) {
	int		i, count = 0;

	for ( i = 0; i < NUM_CUSTOM; i++ ) {
		char	*split;

		Q_strncpyz( customText[count], customCvars[i]->string, CUSTOM_SIZE );
		split = strchr( customText[count], '|' );
		if ( !split || split == customText[count] || !split[1] ) {
			continue;
		}
		*split = '\0';
		items[count].label = customText[count];
		items[count].command = split + 1;
		count++;
	}
	return count;
}

static const wheelItem_t *CL_TeamOrders( int gametype ) {
	const char	*game = FS_GetCurrentGameDir();
	const int	team = cl.snap.ps.persistant[PERS_TEAM];

	// (some mods have free-for-all modes numbered after the team ones)
	if ( gametype < GT_TEAM || ( team != TEAM_RED && team != TEAM_BLUE ) ) {
		return NULL;
	}

	if ( !Q_stricmp( game, "missionpack" ) ) {
		switch ( gametype ) {
			case 4:		return taCtfOrders;
			case 5:		return taOneFlagOrders;
			case 6:						// overload
			case 7:		return taBaseOrders;	// harvester
			default:	return taTeamOrders;
		}
	}
	if ( !Q_stricmp( game, "baseoa" ) ) {
		switch ( gametype ) {
			case 4:						// capture the flag
			case 9:		return oaCtfOrders;		// and its elimination
			case 5:		return oaOneFlagOrders;
			case 6:						// overload
			case 7:		return oaBaseOrders;	// harvester
			case 11:	return oaDominationOrders;	// double domination
			default:	return teamOrders;
		}
	}
	if ( CL_IsCPMA() ) {
		switch ( gametype ) {
			case 4:						// capture the flag
			case 7:						// capture strike
			case 8:		return ctfOrders;	// not team fortress
			default:	return teamOrders;
		}
	}
	// a mod's other game types can be anything
	return gametype == GT_CTF ? ctfOrders : teamOrders;
}

static qboolean CL_IsRadio( void ) {
	return !Q_stricmp( FS_GetCurrentGameDir(), "q3ut4" );
}

/*
=================
CL_CommandWheelItems

What is on a page now, without the cancel slot. "opens" is the page each item
leads to, 0 for one that is sent
=================
*/
static int CL_CommandWheelItems( int page, wheelItem_t items[WHEEL_SLOTS], int opens[WHEEL_SLOTS], const char **title ) {
	const char			*info = cl.gameState.stringData + cl.gameState.stringOffsets[CS_SERVERINFO];
	const int			gametype = atoi( CL_IsCPMA() ? CL_CPMAArena( "t" ) : Info_ValueForKey( info, "g_gametype" ) );
	const wheelItem_t	*from;
	int					i, count;

	Com_Memset( opens, 0, WHEEL_SLOTS * sizeof( *opens ) );
	*title = "";

	count = CL_CustomItems( items );
	if ( count ) {
		*title = "Commands";
		return page ? 0 : count;
	}

	if ( CL_IsRadio() ) {
		if ( !page ) {
			for ( i = 0; i < ARRAY_LEN( utPages ); i++ ) {
				if ( utPages[i].gametype < 0 || utPages[i].gametype == gametype ) {
					items[count].label = utPages[i].title;
					items[count].command = NULL;
					opens[count++] = i + 1;
				}
			}
			*title = "Radio";
			return count;
		}
		if ( page > ARRAY_LEN( utPages ) ) {
			return 0;
		}
		from = utPages[page - 1].items;
		*title = utPages[page - 1].title;
	} else if ( CL_IsCPMA() && !page ) {
		const qboolean	orders = CL_TeamOrders( gametype ) != NULL;

		for ( i = 0; cpmaMatch[i].label; i++ ) {
			if ( orders && i == 3 ) {
				items[count].label = "Team Orders";
				items[count].command = NULL;
				opens[count++] = CPMA_ORDERS;
			}
			items[count++] = cpmaMatch[i];
		}
		*title = "Match";
		return count;
	} else {
		from = page == ( CL_IsCPMA() ? CPMA_ORDERS : 0 ) ? CL_TeamOrders( gametype ) : NULL;
		*title = "Team Orders";
	}

	for ( ; from && from->label && count < WHEEL_SLOTS - 1; from++ ) {
		items[count++] = *from;
	}
	return count;
}

/*
=================
CL_CommandWheelSlots

How many slots a page has, 0 if there is nothing to pick now. The first is at
the top and they run clockwise, with one to cancel at the bottom
=================
*/
int CL_CommandWheelSlots( int page, const char *labels[WHEEL_SLOTS], const char **title ) {
	wheelItem_t	items[WHEEL_SLOTS];
	int			opens[WHEEL_SLOTS];
	int			i, slot;
	const int	count = CL_CommandWheelItems( page, items, opens, title );

	if ( !count ) {
		return 0;
	}
	for ( i = slot = 0; i < count; i++, slot++ ) {
		if ( slot == ( count + 1 ) / 2 ) {
			labels[slot++] = page ? "Back" : "Cancel";
		}
		labels[slot] = items[i].label;
	}
	// (a lone item has the other half to itself)
	if ( count == 1 ) {
		labels[1] = "Cancel";
	}
	return count + 1;
}

// the item in a slot, or -1 for the one that cancels
static int CL_CommandWheelItem( int count, int slot ) {
	const int	cancel = ( count + 1 ) / 2;

	if ( slot < 0 || slot > count || slot == cancel ) {
		return -1;
	}
	return slot < cancel ? slot : slot - 1;
}

/*
=================
CL_CommandWheelOpens

The page the trigger changes to with a slot picked, or -1 if it is something to
send or cancel
=================
*/
int CL_CommandWheelOpens( int page, int slot ) {
	wheelItem_t	items[WHEEL_SLOTS];
	int			opens[WHEEL_SLOTS];
	const char	*title;
	const int	count = CL_CommandWheelItems( page, items, opens, &title );
	const int	item = CL_CommandWheelItem( count, slot );

	if ( item < 0 ) {
		return page ? 0 : -1;
	}
	return opens[item] ? opens[item] : -1;
}

// the command in a slot, or NULL if letting go of the button there does nothing
const char *CL_CommandWheelCommand( int page, int slot ) {
	wheelItem_t	items[WHEEL_SLOTS];
	int			opens[WHEEL_SLOTS];
	const char	*title;
	const int	count = CL_CommandWheelItems( page, items, opens, &title );
	const int	item = CL_CommandWheelItem( count, slot );

	return item < 0 ? NULL : items[item].command;
}

/*
=================
CL_CommandWheelReady

Whether there is anything to say, and someone to say it. Being dead is fine
=================
*/
qboolean CL_CommandWheelReady( void ) {
	const char	*labels[WHEEL_SLOTS];
	const char	*title;

	// those out of a round can still vote
	if ( CL_IsCPMA() ) {
		return clc.state == CA_ACTIVE && cl.snap.valid && !clc.demoplaying
			&& cl.snap.ps.pm_type != PM_INTERMISSION && cl.snap.ps.pm_type != PM_SPINTERMISSION
			&& CL_CommandWheelSlots( 0, labels, &title ) > 0;
	}
	return clc.state == CA_ACTIVE && cl.snap.valid && !clc.demoplaying
		&& ( cl.snap.ps.pm_type == PM_NORMAL || cl.snap.ps.pm_type == PM_DEAD )
		&& !CL_Following( &cl.snap.ps )
		&& CL_CommandWheelSlots( 0, labels, &title ) > 0;
}
