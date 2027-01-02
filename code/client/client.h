/*
===========================================================================
Copyright (C) 1999-2005 Id Software, Inc.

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
// client.h -- primary header for client

#include "../qcommon/q_shared.h"
#include "../qcommon/qcommon.h"
#include "../renderercommon/tr_public.h"
#include "../ui/ui_public.h"
#include "keys.h"
#include "snd_public.h"
#include "../cgame/cg_public.h"
#include "../game/bg_public.h"

#ifdef USE_CURL
#include "cl_curl.h"
#endif /* USE_CURL */

#ifdef USE_VOIP
#include <opus.h>
#endif

// file full of random crap that gets used to create cl_guid
#define QKEY_FILE "qkey"
#define QKEY_SIZE 2048

#define	RETRANSMIT_TIMEOUT	3000	// time between connection packet retransmits

// snapshots are a view of the server at a given time
typedef struct {
	qboolean		valid;			// cleared if delta parsing was invalid
	int				snapFlags;		// rate delayed and dropped commands

	int				serverTime;		// server time the message is valid for (in msec)

	int				messageNum;		// copied from netchan->incoming_sequence
	int				deltaNum;		// messageNum the delta is from
	int				ping;			// time from when cmdNum-1 was sent to time packet was reeceived
	byte			areamask[MAX_MAP_AREA_BYTES];		// portalarea visibility bits

	int				cmdNum;			// the next cmdNum the server is expecting
	playerState_t	ps;						// complete information about the current player at this time

	int				numEntities;			// all of the entities that need to be presented
	int				parseEntitiesNum;		// at the time of this snapshot

	int				serverCommandNum;		// execute all commands up to this before
											// making the snapshot current
} clSnapshot_t;



/*
=============================================================================

the clientActive_t structure is wiped completely at every
new gamestate_t, potentially several times during an established connection

=============================================================================
*/

typedef struct {
	int		p_cmdNumber;		// cl.cmdNumber when packet was sent
	int		p_serverTime;		// usercmd->serverTime when packet was sent
	int		p_realtime;			// cls.realtime when packet was sent
} outPacket_t;

// the parseEntities array must be large enough to hold PACKET_BACKUP frames of
// entities, so that when a delta compressed message arives from the server
// it can be un-deltad from the original 
#define	MAX_PARSE_ENTITIES	( PACKET_BACKUP * MAX_SNAPSHOT_ENTITIES )

extern int g_console_field_width;

typedef struct {
	int			timeoutcount;		// it requres several frames in a timeout condition
									// to disconnect, preventing debugging breaks from
									// causing immediate disconnects on continue
	clSnapshot_t	snap;			// latest received from server

	int			serverTime;			// may be paused during play
	int			oldServerTime;		// to prevent time from flowing bakcwards
	int			oldFrameServerTime;	// to check tournament restarts
	int			serverTimeDelta;	// cl.serverTime = cls.realtime + cl.serverTimeDelta
									// this value changes as net lag varies
	qboolean	extrapolatedSnapshot;	// set if any cgame frame has been forced to extrapolate
									// cleared when CL_AdjustTimeDelta looks at it
	qboolean	newSnapshots;		// set on parse of any valid packet

	gameState_t	gameState;			// configstrings
	char		mapname[MAX_QPATH];	// extracted from CS_SERVERINFO

	int			parseEntitiesNum;	// index (not anded off) into cl_parse_entities[]

	int			mouseDx[2], mouseDy[2];	// added to by mouse events
	int			mouseIndex;
	int			joystickAxis[MAX_JOYSTICK_AXIS];	// set by joystick events

	// cgame communicates a few values to the client system
	int			cgameUserCmdValue;	// current weapon to add to usercmd_t
	float		cgameSensitivity;

	// cmds[cmdNumber] is the predicted command, [cmdNumber-1] is the last
	// properly generated command
	usercmd_t	cmds[CMD_BACKUP];	// each mesage will send several old cmds
	int			cmdNumber;			// incremented each frame, because multiple
									// frames may need to be packed into a single packet

	outPacket_t	outPackets[PACKET_BACKUP];	// information about each packet we have sent out

	// the client maintains its own idea of view angles, which are
	// sent to the server each frame.  It is cleared to 0 upon entering each level.
	// the server sends a delta each frame which is added to the locally
	// tracked view angles to account for standing on rotating objects,
	// and teleport direction changes
	vec3_t		viewangles;

	int			serverId;			// included in each client message so the server
												// can tell if it is for a prior map_restart
	// big stuff at end of structure so most offsets are 15 bits or less
	clSnapshot_t	snapshots[PACKET_BACKUP];

	entityState_t	entityBaselines[MAX_GENTITIES];	// for delta compression when not in previous frame

	entityState_t	parseEntities[MAX_PARSE_ENTITIES];
} clientActive_t;

#ifdef __SWITCH__	// split screen
// each local player has their own; "cl" is whoever's turn it is
extern	clientActive_t		*cl_p;
#define	cl					( *cl_p )
#else
extern	clientActive_t		cl;
#endif

/*
=============================================================================

the clientConnection_t structure is wiped when disconnecting from a server,
either to go to a full screen console, play a demo, or connect to a different server

A connection can be to either a server through the network layer or a
demo through a file.

=============================================================================
*/

#define MAX_TIMEDEMO_DURATIONS	4096

typedef struct {

	connstate_t	state;				// connection status

	int			clientNum;
	int			lastPacketSentTime;			// for retransmits during connection
	int			lastPacketTime;				// for timeouts

	char		servername[MAX_OSPATH];		// name of server from original connect (used by reconnect)
	netadr_t	serverAddress;
	int			connectTime;				// for connection retransmits
	int			connectPacketCount;			// for display on connection dialog
	char		serverMessage[MAX_STRING_TOKENS];	// for display on connection dialog

	int			challenge;					// from the server to use for connecting
	int			checksumFeed;				// from the server for checksum calculations

	// these are our reliable messages that go to the server
	int			reliableSequence;
	int			reliableAcknowledge;		// the last one the server has executed
	char		reliableCommands[MAX_RELIABLE_COMMANDS][MAX_STRING_CHARS];

	// server message (unreliable) and command (reliable) sequence
	// numbers are NOT cleared at level changes, but continue to
	// increase as long as the connection is valid

	// message sequence is used by both the network layer and the
	// delta compression layer
	int			serverMessageSequence;

	// reliable messages received from server
	int			serverCommandSequence;
	int			lastExecutedServerCommand;		// last server command grabbed or executed with CL_GetServerCommand
	char		serverCommands[MAX_RELIABLE_COMMANDS][MAX_STRING_CHARS];
	qboolean	serverCommandsIgnore[MAX_RELIABLE_COMMANDS];	// about the map before this one

	// file transfer from server
	fileHandle_t download;
	char		downloadTempName[MAX_OSPATH];
	char		downloadName[MAX_OSPATH];
#ifdef USE_CURL
	qboolean	cURLEnabled;
	qboolean	cURLUsed;
	qboolean	cURLDisconnected;
	char		downloadURL[MAX_OSPATH];
	CURL		*downloadCURL;
	CURLM		*downloadCURLM;
#endif /* USE_CURL */
	int		sv_allowDownload;
	char		sv_dlURL[MAX_CVAR_VALUE_STRING];
	int			downloadNumber;
	int			downloadBlock;	// block we are waiting for
	int			downloadCount;	// how many bytes we got
	int			downloadSize;	// how many bytes we got
	char		downloadList[MAX_INFO_STRING]; // list of paks we need to download
	qboolean	downloadRestart;	// if true, we need to do another FS_Restart because we downloaded a pak

	// demo information
	char		demoName[MAX_QPATH];
	qboolean	spDemoRecording;
	qboolean	demorecording;
	qboolean	demoplaying;
	qboolean	demowaiting;	// don't record until a non-delta message is received
	qboolean	firstDemoFrameSkipped;
	fileHandle_t	demofile;

	int			timeDemoFrames;		// counter of rendered frames
	int			timeDemoStart;		// cls.realtime before first frame
	int			timeDemoBaseTime;	// each frame will be at this time + frameNum * 50
	int			timeDemoLastFrame;// time the last frame was rendered
	int			timeDemoMinDuration;	// minimum frame duration
	int			timeDemoMaxDuration;	// maximum frame duration
	unsigned char	timeDemoDurations[ MAX_TIMEDEMO_DURATIONS ];	// log of frame durations

	float		aviVideoFrameRemainder;
	float		aviSoundFrameRemainder;

#ifdef USE_VOIP
	qboolean voipEnabled;
	qboolean voipCodecInitialized;

	// incoming data...
	// !!! FIXME: convert from parallel arrays to array of a struct.
	OpusDecoder *opusDecoder[MAX_CLIENTS];
	byte voipIncomingGeneration[MAX_CLIENTS];
	int voipIncomingSequence[MAX_CLIENTS];
	float voipGain[MAX_CLIENTS];
	qboolean voipIgnore[MAX_CLIENTS];
	qboolean voipMuteAll;

	// outgoing data...
	// if voipTargets[i / 8] & (1 << (i % 8)),
	// then we are sending to clientnum i.
	uint8_t voipTargets[(MAX_CLIENTS + 7) / 8];
	uint8_t voipFlags;
	OpusEncoder *opusEncoder;
	int voipOutgoingDataSize;
	int voipOutgoingDataFrames;
	int voipOutgoingSequence;
	byte voipOutgoingGeneration;
	byte voipOutgoingData[1024];
	float voipPower;
#endif

#ifdef LEGACY_PROTOCOL
	qboolean compat;
#endif

	// big stuff at end of structure so most offsets are 15 bits or less
	netchan_t	netchan;
} clientConnection_t;

#ifdef __SWITCH__	// split screen
extern	clientConnection_t	*clc_p;
#define	clc					( *clc_p )
#else
extern	clientConnection_t clc;
#endif

/*
==================================================================

the clientStatic_t structure is never wiped, and is used even when
no client connection is active at all
(except when CL_Shutdown is called)

==================================================================
*/

typedef struct {
	netadr_t	adr;
	int			start;
	int			time;
	char		info[MAX_INFO_STRING];
} ping_t;

typedef struct {
	netadr_t	adr;
	char	  	hostName[MAX_HOSTNAME_LENGTH];
	char	  	mapName[MAX_NAME_LENGTH];
	char	  	game[MAX_NAME_LENGTH];
	int			netType;
	int			gameType;
	int		  	clients;
	int		  	maxClients;
	int			minPing;
	int			maxPing;
	int			ping;
	qboolean	visible;
	int			punkbuster;
	short		g_humanplayers;
	byte		voip;			// share the old short so saved favorites still fit
	byte		controllerOnly;
	int			g_needpass;
} serverInfo_t;

typedef struct {
	qboolean	cddialog;			// bring up the cd needed dialog next frame

	// when the server clears the hunk, all of these must be restarted
	qboolean	rendererStarted;
	qboolean	soundStarted;
	qboolean	soundRegistered;
	qboolean	uiStarted;
	qboolean	cgameStarted;

	int			framecount;
	int			frametime;			// msec since last frame

	int			realtime;			// ignores pause
	int			pacedTime;			// how long this frame waited for the screen (CL_PaceFrame)
	int			realFrametime;		// ignoring pause, so console always works

	int			numlocalservers;
	serverInfo_t	localServers[MAX_OTHER_SERVERS];

	int			numglobalservers;
	serverInfo_t  globalServers[MAX_GLOBAL_SERVERS];
	// additional global servers
	int			numGlobalServerAddresses;
	netadr_t		globalServerAddresses[MAX_GLOBAL_SERVERS];

	int			numfavoriteservers;
	serverInfo_t	favoriteServers[MAX_OTHER_SERVERS];

	int pingUpdateSource;		// source currently pinging or updating

	// update server info
	netadr_t	updateServer;
	char		updateChallenge[MAX_TOKEN_CHARS];
	char		updateInfoString[MAX_INFO_STRING];

	netadr_t	authorizeServer;

	netadr_t	rconAddress;

	// rendering info
	glconfig_t	glconfig;
	qhandle_t	charSetShader;
	qhandle_t	whiteShader;
	qhandle_t	consoleShader;
} clientStatic_t;

extern	clientStatic_t		cls;

extern	char		cl_oldGame[MAX_QPATH];
extern	qboolean	cl_oldGameSet;

//=============================================================================

extern	vm_t			*cgvm;	// interface to cgame dll or vm
extern	vm_t			*uivm;	// interface to ui dll or vm
extern	refexport_t		re;		// interface to refresh .dll


//
// cvars
//
extern	cvar_t	*cl_nodelta;
extern	cvar_t	*cl_debugMove;
extern	cvar_t	*cl_noprint;
extern	cvar_t	*cl_timegraph;
extern	cvar_t	*cl_maxpackets;
extern	cvar_t	*cl_packetdup;
extern	cvar_t	*cl_shownet;
extern	cvar_t	*cl_showSend;
extern	cvar_t	*cl_timeNudge;
extern	cvar_t	*cl_showTimeDelta;
extern	cvar_t	*cl_freezeDemo;

extern	cvar_t	*cl_yawspeed;
extern	cvar_t	*cl_pitchspeed;
extern	cvar_t	*cl_run;
extern	cvar_t	*cl_anglespeedkey;

extern	cvar_t	*cl_sensitivity;
extern	cvar_t	*cl_freelook;

extern	cvar_t	*cl_mouseAccel;
extern	cvar_t	*cl_mouseAccelOffset;
extern	cvar_t	*cl_mouseAccelStyle;
extern	cvar_t	*cl_showMouseRate;

extern	cvar_t	*m_pitch;
extern	cvar_t	*m_yaw;
extern	cvar_t	*m_forward;
extern	cvar_t	*m_side;
extern	cvar_t	*m_filter;

extern	cvar_t	*j_pitch;
extern	cvar_t	*j_yaw;
extern	cvar_t	*j_forward;
extern	cvar_t	*j_side;
extern	cvar_t	*j_up;
extern	cvar_t	*j_pitch_axis;
extern	cvar_t	*j_yaw_axis;
extern	cvar_t	*j_forward_axis;
extern	cvar_t	*j_side_axis;
extern	cvar_t	*j_up_axis;

extern	cvar_t	*cl_timedemo;
extern	cvar_t	*cl_aviFrameRate;
extern	cvar_t	*cl_aviMotionJpeg;

extern	cvar_t	*cl_activeAction;

extern	cvar_t	*cl_allowDownload;
extern	cvar_t	*cl_widescreenHud;
extern	cvar_t	*cl_widescreenFov;
extern  cvar_t  *cl_downloadMethod;
extern	cvar_t	*cl_conXOffset;
extern	cvar_t	*cl_inGameVideo;

extern	cvar_t	*cl_lanForcePackets;
extern	cvar_t	*cl_autoRecordDemo;

extern	cvar_t	*cl_consoleKeys;

#ifdef USE_MUMBLE
extern	cvar_t	*cl_useMumble;
extern	cvar_t	*cl_mumbleScale;
#endif

#ifdef USE_VOIP
// cl_voipSendTarget is a string: "all" to broadcast to everyone, "none" to
//  send to no one, or a comma-separated list of client numbers:
//  "0,7,2,23" ... an empty string is treated like "all".
extern	cvar_t	*cl_voipUseVAD;
extern	cvar_t	*cl_voipVADThreshold;
extern	cvar_t	*cl_voipSend;
extern	cvar_t	*cl_voipSendTarget;
extern	cvar_t	*cl_voipGainDuringCapture;
extern	cvar_t	*cl_voipCaptureMult;
extern	cvar_t	*cl_voipShowMeter;
extern	cvar_t	*cl_voip;
extern	cvar_t	*cl_voipVolume;

// 20ms at 48k
#define VOIP_MAX_FRAME_SAMPLES		( 20 * 48 )

// 3 frame is 60ms of audio, the max opus will encode at once
#define VOIP_MAX_PACKET_FRAMES		3
#define VOIP_MAX_PACKET_SAMPLES		( VOIP_MAX_FRAME_SAMPLES * VOIP_MAX_PACKET_FRAMES )
#endif

//=================================================

//
// cl_main
//

void CL_Init (void);
void CL_AddReliableCommand(const char *cmd, qboolean isDisconnectCmd);

void CL_StartHunkUsers( qboolean rendererOnly );

void CL_Disconnect_f (void);
void CL_GetChallengePacket (void);
void CL_Vid_Restart_f( void );
void CL_Snd_Restart_f (void);
void CL_StartDemoLoop( void );
void CL_NextDemo( void );
void CL_ReadDemoMessage( void );
void CL_StopRecord_f(void);

void CL_InitDownloads(void);
void CL_NextDownload(void);

void CL_GetPing( int n, char *buf, int buflen, int *pingtime );
void CL_GetPingInfo( int n, char *buf, int buflen );
void CL_ClearPing( int n );
int CL_GetPingQueueCount( void );

void CL_ShutdownRef( void );
void CL_InitRef( void );
qboolean CL_CDKeyValidate( const char *key, const char *checksum );
int CL_ServerStatus( char *serverAddress, char *serverStatusString, int maxLen );

qboolean CL_CheckPaused(void);

//
// cl_input
//
#define		LOCAL_PLAYERS	4		// who can play on one screen

// cl_nxsplit.c
#ifdef __SWITCH__	// split screen
// Player numbers 1..4 are stable. Pads are zero based (-1 = keyboard).
typedef struct {
	int pad;
	qboolean connected, editing, automatic, joined, ready;
	char profile[MAX_QPATH];
	unsigned departures;
} clLobbySeat_t;

qboolean	CL_Lobby_Seat( int player, clLobbySeat_t *out );
qboolean	CL_Lobby_Open( void );
qboolean	CL_Lobby_Key( int key, qboolean down );
qboolean	CL_Lobby_KeyboardHost( void );
qboolean	CL_Lobby_Allows( int player );
void		CL_Lobby_Departed( int player );
qboolean	CL_Local_PadUsable( int pad );
qboolean	CL_Local_ViewRect( int player, float rect[4] );

void		CL_Split_Init( void );
void		CL_Split_Frame( void );
qboolean	CL_ControllerOnly( void );
void		CL_SetControllerOnly( qboolean enabled );
void		CL_BlockedKeyboard( void );
qboolean	CL_ShowKeyboardNotice( void );
void		CL_Split_End( void );
void		CL_Split_Draw( void );
int			CL_Split_Pad( void );
int			CL_Split_PlayerPad( int player );
int			CL_Split_PadPlayer( int pad );
qboolean	CL_Split_Pointer( int player );
void		CL_Split_TogglePointer( int player );
const char	*IN_SplitPadName( int pad );	// sdl_input_nx.c: "" if not connected
void		IN_SplitDisconnect( int pad );	// sdl_input_nx.c
qboolean	IN_MouseInUse( void );			// sdl_input_nx.c

//
// cl_nxcursor.c
//
typedef struct {
	unsigned time, frame;
	int remainder[2];	// thousandths of a menu unit
	qboolean active;
} cursorStep_t;

void		CL_Cursor_ScaleStick( cursorStep_t *step, int *dx, int *dy );
void		CL_Cursor_Frame( void );
void		CL_Cursor_Draw( void );
void		CL_Cursor_Reset( void );
void		CL_Cursor_UIShutdown( void );
qboolean	CL_Cursor_Handles( void );
qboolean	CL_Cursor_CanAct( int player );
void		CL_Cursor_Move( int player, int dx, int dy );
void		CL_Cursor_Stick( int player, int dx, int dy );
void		CL_Cursor_Centre( int player );
void		CL_Cursor_Press( int player, qboolean click );
void		CL_Cursor_Navigated( int player );
qboolean	CL_Cursor_OwnHighlight( int player );
void		CL_Cursor_PlayerKey( int player, int key );
void		CL_Cursor_Show( int player, qboolean show );
void		CL_Cursor_KeyEvent( int key, qboolean down );
void		CL_Cursor_MouseEvent( void );
qhandle_t	CL_Cursor_AimShader( int player );

//
// cl_nxlocal.c: players 2 to 4 in a match
//
typedef struct { void *data; int size; } clState_t;	// one variable of a player's

void		CL_Local_Init( void );
void		CL_Local_Frame( void );
void		CL_Local_SendCmds( void );
void		CL_Local_CheckForResend( void );
void		CL_Local_SetCGameTime( void );
qboolean	CL_Local_PacketEvent( netadr_t from, msg_t *msg );
void		CL_Local_Select( int player );
int			CL_Local_Current( void );
int			CL_Local_Count( void );
qboolean	CL_Local_Active( int player );
void		CL_Local_Disconnect( void );
void		CL_Local_Dropped( const char *reason );
void		CL_Local_ShutdownCGames( void );
void		CL_Local_MapLoading( void );
void		CL_Local_Gamestate( void );
void		CL_Local_ReloadSettings( int player );
void		CL_Local_KeepCvar( int player, const char *name, const char *value );
qboolean	CL_Local_DrawViews( stereoFrame_t stereo );
void		CL_Local_Refdef( refdef_t *fd );
float		CL_Local_ViewScale( void );
// with player 1 in the menu the game still goes on for the others
#define		CL_IsPaused()	( cl_paused->integer && CL_Local_Current() == 1 )
void		CL_Local_ScreenPic( float x, float y, float w, float h, qhandle_t shader );
void		CL_Local_Unmap( float *x, float *y );
void		CL_Local_Listener( int entityNum, const vec3_t origin, vec3_t axis[3] );
void		CL_Local_ConsoleCommand( const char *text );
void		CL_Local_ConfigChanged( void );
qboolean	CL_Local_Heard( const vec_t *origin, int entityNum, int sfx );
qboolean	CL_Local_Shared( void );
void		CL_Local_KeepSettings( int player );
void		CL_Local_Touched( int player );
void		CL_Local_SwapBinds( int player );
qboolean	CL_Local_Allowed( const char *command );
void		CL_Local_BeginMenu( void );
void		CL_Local_EndMenu( void );
const char	*CL_Local_Userinfo( void );
int			Key_SwapCatcher( int catcher );
void		Key_SwapBindings( char **bindings );
intptr_t	CL_UISystemCalls( intptr_t *args );
void		CL_Local_Scores( void );
void		CL_Local_CPMAScores( void );

// for the other players' turns
void		CL_CheckForResend( void );
void		CL_SendPureChecksums( void );
qboolean	CL_ReadyToSendPacket( void );
intptr_t	CL_CgameSystemCalls( intptr_t *args );
extern	cvar_t	*cl_timeout;
void		SCR_DrawPlayerOverlays( void );
void		SCR_ShowToastInfo( const char *text );
float		SCR_DrawToastString( const char *s, float x, float y, float w, float h, const vec4_t color );

// cl_nxsplit.c: the settings that are a player's own
int			CL_Split_NumCvars( void );
qboolean	CL_Split_IsCvar( const char *name );
cvar_t		*CL_Split_Cvar( int i );
void		CL_Split_Load( int player, char **values, char **binds );
void		CL_Split_Save( int player, char **values, char **binds );
int			CL_Split_Editing( void );
void		CL_Split_ListPlayers( void );

// the parts of the client that are a player's own
const clState_t	*CL_Input_State( int *count );
const clState_t	*IN_Gyro_State( int *count );	// sdl_input_nx.c
void		CL_Input_ExtraCommand( void );
int			CL_Input_FrameMsec( void );

// sdl_input_nx.c: a controller, for a player other than the first
#define		LOCAL_PAD_KEYS	32
typedef struct {
	int		numKeys;
	int		keys[LOCAL_PAD_KEYS];	// K_PAD0_* and K_AUX* held down
	int		move[2], look[2];		// the sticks past their dead zones, -32767 to 32767
	int		triggers[2];
} inPad_t;

qboolean	IN_LocalPad( int pad, inPad_t *out );

//
// cl_nxpause.c: a pause menu for each of players 2 to 4
//
qboolean	CL_Pause_IsOpen( int player );
void		CL_Pause_Open( int player, const inPad_t *in );
void		CL_Pause_Close( int player );
void		CL_Pause_Reset( int player );
void		CL_Pause_Input( int player, const inPad_t *in );
void		CL_Pause_AfterTurn( int player );
void		CL_Pause_Move( int player, int dx, int dy );
void		CL_Pause_Draw( int player, float x, float y, float w, float h );

//
// cl_nxpage.c: their Split-Screen page, from there
//
qboolean	CL_Page_Open( int player );
qboolean	CL_Page_IsOpen( int player );
qboolean	CL_Page_AnyOpen( void );
qboolean	CL_Page_Running( void );
void		CL_Page_Forget( int player );
void		CL_Page_Shutdown( void );
void		CL_Page_Leave( void );
qboolean	CL_Page_Input( int player, const inPad_t *in, qboolean *togglePointer );
void		CL_Page_Move( int player, int dx, int dy );
void		CL_Page_Draw( int player );

// cl_nxmenu.c
int			CL_NxMenu_NumPages( void );
const char	*CL_NxMenu_PageName( int page );
int			CL_NxMenu_NumRows( int page );
qboolean	CL_NxMenu_IsSlider( int page, int n );
void		CL_NxMenu_Change( int page, int n, int dir );
void		CL_NxMenu_Activate( int page, int n );
void		CL_NxMenu_Reset( int page, int n );
void		CL_NxMenu_SetFraction( int page, int n, float f );
void		CL_NxMenu_RowInfo( int page, int n, const char **label, const char **value, float *fraction );
void		IN_LocalGyro( int pad );
qboolean	IN_BindAxis( const char *bind, int *axis, int *sign );
#endif
#ifndef CL_IsPaused
#define		CL_IsPaused()	( cl_paused->integer )
#endif

#ifdef __SWITCH__	// mod menus
//
// cl_nxmenu.c
//
void		CL_NxMenu_InitUI( void );
void		CL_NxMenu_Font( const fontInfo_t *font );
void		CL_NxMenu_BeginFrame( void );
void		CL_NxMenu_Color( const float *color );
void		CL_NxMenu_Quad( float x, float y, float w, float h, float s, float t, qhandle_t shader );
void		CL_NxMenu_Bound( void );
void		CL_NxMenu_FinishBinds( void );
qboolean	CL_NxMenu_KeyEvent( int *key, qboolean down );
qboolean	CL_NxMenu_MouseEvent( int dx, int dy );
void		CL_NxMenu_Draw( void );
void		CL_NxMenu_Stick( int y );
qboolean	CL_NxMenu_IsOpen( void );
qboolean	CL_NxMenu_ModMenus( void );			// a mod's own menus are in use
qboolean	CL_NxMenu_WaitingForKey( void );	// this one or the game's own
qboolean	CL_NxMenu_Stretched( void );
void		CL_NxMenu_f( void );
qboolean	CL_NxMenu_PlaceCursor( float x, float y );

//
// cl_nxicons.c
//
void		CL_Icons_AddTag( char *info );		// to what is sent to the server
void		CL_Icons_Init( void );
void		CL_Icons_Reset( void );
void		CL_Icons_Frame( void );
void		CL_Icons_BeginFrame( void );
void		CL_Icons_Command( const char *command );
void		CL_Icons_GameState( gameState_t *gs );
int			CL_Icons_Skip( const char *s );
const char	*CL_Icons_Print( const char *text );
qboolean	CL_Icons_Letter( float x, float y, float w, float h, int ch );
void		CL_Icons_DrawFor( int client, float x, float y, float size );
void		CL_Icons_DrawSpeaker( int client, float x, float y, float size );
qboolean	CL_Icons_InSpeaker( float x, float y );
void		CL_Icons_NoteColor( const float *color );
void		CL_Icons_PicDone( void );
void		CL_Icons_NoteShader( const char *name, qhandle_t shader );
qboolean	CL_Icons_Pic( float gameWidth, float *x, float *y, float *w, float *h,
				float *s1, float *t1, float *s2, float *t2, qhandle_t *shader );
void		CL_Icons_Scene( float gameWidth, refdef_t *fd );
void		CL_Icons_Font( fontInfo_t *font );
void		CL_Icons_MenuFont( fontInfo_t *font );
const char	*CL_Icons_ServerName( const char *name, qboolean voip, qboolean controllerOnly );

//
// cl_nxmasters.c
//
void		CL_Masters_Init( void );
void		CL_Masters_Shutdown( qboolean quit );
void		CL_Masters_Frame( void );
void		CL_Masters_Request( int master, const char *protocol, const char *keywords );
void		CL_Masters_Answer( const netadr_t *from, int servers );
int			CL_Masters_MenuTime( void );
void		CL_InitServerInfo( serverInfo_t *server, netadr_t *address );

//
// cl_nxq3menu.c
//
void		CL_Q3Menu_Init( void );
const char	*CL_Q3Menu_BindAction( const char **label );
qboolean	CL_NxMenu_BindOptionsAvailable( void );
qboolean	CL_NxMenu_SyncingBinds( void );
qboolean	CL_Q3Menu_Cursor( float *x, float *y );
qboolean	CL_Q3Menu_SetCursor( float x, float y );
void		CL_Q3Menu_Moved( void );
qboolean	CL_Q3Menu_Misses( void );
qboolean	CL_Q3Menu_Sound( int sound, int channel );
qboolean	CL_Q3Menu_Arrow( int dir, int key );
qboolean	CL_Q3Menu_Enter( void );
void		CL_Q3Menu_TextFrame( qboolean usable );
qboolean	CL_Q3Menu_OpenBox( qboolean click );

//
// cl_nxtextbox.c
//
void		CL_NxMenu_CursorAt( float *x, float *y );
void		CL_TextBox_Reset( void );
void		CL_TextBox_Token( const pc_token_t *token );
void		CL_TextBox_CvarRead( const char *cvar );
void		CL_TextBox_Color( const float *color );
qboolean	CL_TextBox_Overstrike( qboolean on );
void		CL_TextBox_Frame( qboolean usable );
qboolean	CL_TextBox_Arrow( int key );
qboolean	CL_TextBox_KeyDown( int key );
void		CL_TextBox_Char( void );
void		CL_TextBox_StopEditing( void );
qboolean	CL_TextBox_IsLit( void );
#endif

//
typedef struct {
	int			down[2];		// key nums holding it down
	unsigned	downtime;		// msec timestamp
	unsigned	msec;			// msec down this frame if both a down and up happened
	qboolean	active;			// current state
	qboolean	wasPressed;		// set when down, not cleared when up
} kbutton_t;

void CL_InitInput(void);
qboolean CL_Following( const playerState_t *ps );
#ifdef __SWITCH__	// mod menus
void CL_ReleaseStrafe( void );
#endif
void CL_ShutdownInput(void);
void CL_SendCmd (void);
void CL_ClearState (void);
void CL_ReadPackets (void);

void CL_WritePacket( void );
void IN_CenterView (void);

// gyro aiming is on: toggled, or held with +gyroaim
qboolean CL_GyroOn( void );

// the weapons of the game module that is running
typedef struct {
	int			number;				// as in "weapon N"
	char		icon[MAX_QPATH];
	char		name[32];
	char		classname[32];
	qboolean	onMap;				// the map has one to pick up
} clWeapon_t;

int CL_GameWeapons( const clWeapon_t **list );
qboolean CL_WeaponIconAt( float x, float y, int *weapon );
float		CL_HudX( float x );
qboolean	CL_GameZoomed( void );
qboolean	CL_IsCPMA( void );
const char	*CL_CPMAArena( const char *key );

// the weapon wheel and last weapon
void CL_ResetWeapons( void );
int CL_WheelWeapons( const clWeapon_t *list[MAX_WEAPONS] );
void CL_TrackWeapon( const playerState_t *ps );
qboolean CL_WeaponWheelOpen( void );
qboolean CL_CommandWheelOpen( int *page, int *choice );
qboolean CL_WheelOpen( void );
qboolean CL_WheelTrigger( int key, const char *binding, qboolean down );
void CL_PlayerCommand( const char *command );	// for whoever's turn it is
qboolean CL_WheelUsesGyro(void);
void CL_WeaponWheelGyro(float x, float y);
qboolean CL_WeaponWheelCursor(float *x, float *y);
void CL_WeaponWheelStick( float x, float y );
float CL_WheelStickLook( float x, float y );	// how much of it looks around, 0 to 1
int CL_WeaponWheelChoice( void );
int CL_OwnedWeapons( void );

// cl_commandwheel.c: what the command wheel has on it
#define WHEEL_SLOTS		10	// with the one that cancels

void CL_CommandWheelInit( void );
qboolean CL_CommandWheelReady( void );
int CL_CommandWheelSlots( int page, const char *labels[WHEEL_SLOTS], const char **title );
int CL_CommandWheelOpens( int page, int slot );
const char *CL_CommandWheelCommand( int page, int slot );
void CL_WeaponBarTap( float x, float y );
void CL_WeaponBarFrame( void );

#ifdef __SWITCH__
typedef enum {
	RUMBLE_DAMAGE,
	RUMBLE_FIRE,
	RUMBLE_EXPLOSION,
	RUMBLE_HIT,
	RUMBLE_KINDS
} rumbleKind_t;

void IN_DamageRumble( int damage );
void IN_FallRumble( float hardness );	// a landing that doesn't hurt, 0 to 1
void IN_GameRumble( rumbleKind_t kind, float strength, int ms );
#endif

void CL_VerifyCode( void );

float CL_KeyState (kbutton_t *key);
int Key_StringToKeynum( char *str );
char *Key_KeynumToString (int keynum);

//
// cl_parse.c
//
extern int cl_connectedToPureServer;
extern int cl_connectedToCheatServer;

#ifdef USE_VOIP
void CL_Voip_f( void );
void CL_VoipScale( short *samples, int count, float volume );
#ifdef __SWITCH__	// voice chat
// snd_main.c
qboolean S_EntityInEarshot( int client );	// whether a voice from where they are can be heard

// snd_capture_nx.c: the microphone. The last one opened, for the microphone test:
typedef struct {
	char		devices[256];	// all there are
	int			rate, channels;
	float		openTime;		// ms
	int			peak[2];		// the loudest on each channel, 0 to 32768
	int			restarts;
	const char	*failed;		// the step that didn't work, or NULL
	unsigned	error;			// and what the system said
} nxCaptureInfo_t;

void NX_StartCapture( void );
int NX_AvailableCaptureSamples( void );
void NX_Capture( int samples, byte *data );
void NX_StopCapture( void );
const nxCaptureInfo_t *NX_CaptureInfo( void );

const char *NX_CheckHeadset( void );	// NULL when ready, otherwise the reason
void NX_UnwatchHeadset( void );

// cl_nxvoip.c
void CL_Voip_Reset( void );
void CL_Voip_Mute( qboolean held );
void CL_Voip_Talk( qboolean held );
qboolean CL_Voip_Ready( void );
qboolean CL_Voip_Capture( qboolean *initialFrame );
void CL_Voip_Init( void );
void CL_Voip_Shutdown( void );
void CL_Voip_Frame( void );
void CL_Voip_MakePictures( void );
void CL_Voip_Heard( int client, qboolean nearby );
qboolean CL_Voip_Enabled( void );		// on this server
qboolean CL_Voip_IsTalking( int client );	// for the icon next to their name
void CL_Voip_DrawTalkers( void );
#endif
#endif

#ifdef __SWITCH__	// background
// cl_nxaway.c
void CL_Away_Init( void );
void CL_Away_Shutdown( qboolean quit );
away_t CL_AwayFrame( void );
qboolean CL_Keyboard_Collect( void );

// sdl_input_nx.c
qboolean IN_SwitchKeyboard( char *text, int size, int maxChars, qboolean numbers, qboolean enter );
void IN_KeyboardOpening( void );
void IN_KeyboardClosed( void );
void IN_CloseKeyboard( void );
#endif

// wii-style aiming: the crosshair follows the pointer and shots go there,
// while the view stays put (cl_input.c)
extern char		cl_motionInfo[2][80];				// gyro connection readout, empty when off
extern float	cl_pointerX, cl_pointerY;			// pointer, 1 = where turning is fastest
extern float	cl_pointerFovX, cl_pointerFovY;		// of the last view drawn
extern float	cl_pointerCrossX, cl_pointerCrossY;	// crosshair, -1 to 1 from the middle of the screen
extern vec3_t	cl_pointerAim;						// degrees the aim is turned from the view
void		CL_PointerOffset( float pitch, float x, float y, float fovX, float fovY, vec3_t out );
extern qboolean	cl_pointerActive;			// wii-style aiming is on right now

void CL_SystemInfoChanged( void );
void CL_ParseServerMessage( msg_t *msg );

//====================================================================

void	CL_ServerInfoPacket( netadr_t from, msg_t *msg );
void	CL_LocalServers_f( void );
void	CL_GlobalServers_f( void );
void	CL_FavoriteServers_f( void );
void	CL_Ping_f( void );
qboolean CL_UpdateVisiblePings_f( int source );


//
// console
//
void Con_DrawCharacter (int cx, int line, int num);

void Con_CheckResize (void);
void Con_Init(void);
void Con_Shutdown(void);
void Con_Clear_f (void);
void Con_ToggleConsole_f (void);
void Con_DrawNotify (void);
void Con_ClearNotify (void);
void Con_SetChat( qboolean chat );	// what is printed next was said by a player
void Con_RunConsole (void);
void Con_DrawConsole (void);
void Con_PageUp( void );
void Con_PageDown( void );
void Con_Top( void );
void Con_Bottom( void );
void Con_Close( void );

void CL_LoadConsoleHistory( void );
void CL_SaveConsoleHistory( void );

//
// cl_scrn.c
//
void	SCR_Init (void);
void	SCR_MakeCircles( void );
void	SCR_UpdateScreen (void);

void	SCR_DebugGraph (float value);

int		SCR_GetBigStringWidth( const char *str );	// returns in virtual 640x480 coordinates

void	SCR_AdjustFrom640( float *x, float *y, float *w, float *h );
const char	*CL_AimAssistInfo( void );				// what aim assist is doing, for its test readout
void	SCR_ShowToastState( const char *label, qboolean enabled );	// big text at the top of the screen: "<label> Enabled" or "<label> Disabled"
void	SCR_DrawToast( int player, float left, float top, float width, float height );
void	SCR_ShowToastError( const char *text );					// the same, all in red
void	SCR_FillRect( float x, float y, float width, float height, 
					 const float *color );
void	SCR_DrawPic( float x, float y, float width, float height, qhandle_t hShader );
void	SCR_DrawNamedPic( float x, float y, float width, float height, const char *picname );

void	SCR_DrawBigString( int x, int y, const char *s, float alpha, qboolean noColorEscape );			// draws a string with embedded color control characters with fade
void	SCR_DrawBigStringColor( int x, int y, const char *s, vec4_t color, qboolean noColorEscape );	// ignores embedded color control characters
void	SCR_DrawSmallStringExt( int x, int y, const char *string, float *setColor, qboolean forceColor, qboolean noColorEscape );
void	SCR_DrawSmallChar( int x, int y, int ch );
void	SCR_DrawStringExt( int x, int y, float size, const char *string, float *setColor, qboolean forceColor, qboolean noColorEscape );
extern float	scr_charStretch;	// height of big chars, 1 is normal
int		Con_CharWidth( void );		// a small char's size in pixels, with con_scale
int		Con_CharHeight( void );


//
// cl_maps.c
//
void CL_Maps_Init( void );
void CL_Maps_Shutdown( void );
void CL_Maps_Frame( void );
void CL_Maps_Abort( void );
// a map sent from a phone, while cl_mapsend.c is receiving it
fileHandle_t CL_Maps_OpenUpload( void );
void CL_Maps_RemoveUpload( void );
void CL_Maps_Received( const char *name, char *result, int size );
void CL_Maps_SendStatus( const char *status );

//
// cl_mapsend.c
//
qboolean CL_MapSend_Start( int mapId, const char *title, const char *file, char *url, int size );
void CL_MapSend_Stop( void );
void CL_MapSend_Frame( void );

//
// cl_cin.c
//

void CL_PlayCinematic_f( void );
extern qboolean cl_startupVideo;
void SCR_DrawCinematic (void);
void SCR_RunCinematic (void);
void SCR_StopCinematic (void);
int CIN_PlayCinematic( const char *arg0, int xpos, int ypos, int width, int height, int bits);
e_status CIN_StopCinematic(int handle);
e_status CIN_RunCinematic (int handle);
void CIN_DrawCinematic (int handle);
void CIN_SetExtents (int handle, int x, int y, int w, int h);
void CIN_SetLooping (int handle, qboolean loop);
void CIN_UploadCinematic(int handle);
void CIN_CloseAllVideos(void);

//
// cl_cgame.c
//
void CL_InitCGame( void );
void CL_ShutdownCGame( void );
qboolean CL_GameCommand( void );
void CL_CGameRendering( stereoFrame_t stereo );
void CL_SetCGameTime( void );
void CL_FirstSnapshot( void );
void CL_ShaderStateChanged(void);

//
// cl_ui.c
//
void CL_InitUI( void );
void CL_ShutdownUI( void );
int Key_GetCatcher( void );
void Key_SetCatcher( int catcher );
void LAN_LoadCachedServers( void );
void LAN_SaveServersToCache( void );


//
// cl_net_chan.c
//
void CL_Netchan_Transmit( netchan_t *chan, msg_t* msg);	//int length, const byte *data );
qboolean CL_Netchan_Process( netchan_t *chan, msg_t *msg );

//
// cl_avi.c
//
qboolean CL_OpenAVIForWriting( const char *filename );
void CL_TakeVideoFrame( void );
void CL_WriteAVIVideoFrame( const byte *imageBuffer, int size );
void CL_WriteAVIAudioFrame( const byte *pcmBuffer, int size );
qboolean CL_CloseAVI( void );
qboolean CL_VideoRecording( void );

//
// cl_main.c
//
void CL_WriteDemoMessage ( msg_t *msg, int headerBytes );

