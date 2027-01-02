/*
===========================================================================
Voice chat: who is talking, and the microphone test.

The rest of it is ioquake3's own, in cl_main.c (talking) and cl_parse.c (hearing).
The microphone is in snd_capture_nx.c.

This program is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free Software
Foundation; either version 2 of the License, or (at your option) any later
version.
===========================================================================
*/

#include "client.h"

#ifdef USE_VOIP
#ifdef __SWITCH__	// voice chat

#ifdef USE_LOCAL_HEADERS
#	include "SDL.h"
#else
#	include <SDL.h>
#endif

/*
=============================================================================

WHO IS TALKING

=============================================================================
*/

#define TALK_LINES		4
#define TALK_LASTS		400		// ms after the last of it (it comes in every 60)
#define TALK_ICON		64		// size of the picture, only part of it is used
#define TALK_TEXT		16.0f	// height of the names, at 720p
#define TALK_BIG		1.4f	// and how much taller the speaker is

// cl_voipShowTalkers
enum { TALKERS_NONE, TALKERS_ALL, TALKERS_LIST, TALKERS_NAMES };

static cvar_t		*cl_voipShowTalkers;
static qboolean		manualTalk, muteHeld, capturing, vadBlocked;
static int			talkTime[MAX_CLIENTS];	// when they were last heard
static int			selfTalking = -1;		// player 1's number while they talk
static qboolean		enabled;				// player 1's server has voice chat
static qhandle_t	speakerShader;
static int			speakerSize;			// pixels across

void CL_Voip_MakePictures( void ) {
	byte	*pic, *out;
	int		x, y, i, count;

	speakerShader = 0;
	if ( !re.RegisterPicture ) {
		return;
	}
	speakerSize = Com_Clamp( 8, TALK_ICON, ceil( TALK_TEXT * TALK_BIG * cls.glconfig.vidHeight / 720.0f ) );
	pic = Z_Malloc( TALK_ICON * TALK_ICON * 4 );
	for ( y = 0; y < TALK_ICON; y++ ) {
		for ( x = 0; x < TALK_ICON; x++ ) {
			// 16 places in each pixel, for smooth edges
			for ( i = count = 0; i < 16; i++ ) {
				const float	px = ( x + ( ( i & 3 ) + 0.5f ) * 0.25f ) / speakerSize;
				const float	py = ( y + ( ( i >> 2 ) + 0.5f ) * 0.25f ) / speakerSize;

				count += px < 1.0f && py < 1.0f && CL_Icons_InSpeaker( px, py );
			}
			out = pic + ( y * TALK_ICON + x ) * 4;
			out[0] = out[1] = out[2] = 255;
			out[3] = count * 255 / 16;
		}
	}
	speakerShader = re.RegisterPicture( "*speaker", pic, TALK_ICON, TALK_ICON );
	Z_Free( pic );
}

/*
===============
CL_Voip_Heard

Something a player said is being played. One that only carries so far is not
heard further away, where the name would just be confusing.
===============
*/
void CL_Voip_Heard( int client, qboolean nearby ) {
	if ( client < 0 || client >= MAX_CLIENTS || ( nearby && !S_EntityInEarshot( client ) ) ) {
		return;
	}
	talkTime[client] = cls.realtime;
}

static qboolean CL_Voip_Recent( int client ) {
	return talkTime[client] && cls.realtime - talkTime[client] <= TALK_LASTS && talkTime[client] <= cls.realtime;
}

// Player 1 is the only one with voice chat, and shows it for everyone on this Switch
static void CL_Voip_Update( void ) {
	if ( CL_Local_Current() <= 1 ) {
		enabled = clc.state >= CA_CONNECTED && clc.voipEnabled && cl_voip->integer;
		selfTalking = clc.state == CA_ACTIVE && cl_voipSend->integer ? clc.clientNum : -1;
	}
}

qboolean CL_Voip_Enabled( void ) {
	CL_Voip_Update();
	return enabled;
}

qboolean CL_Voip_IsTalking( int client ) {
	if ( client < 0 || client >= MAX_CLIENTS || ( cl_voipShowTalkers->integer != TALKERS_ALL
		&& cl_voipShowTalkers->integer != TALKERS_NAMES ) ) {
		return qfalse;
	}
	return client == selfTalking || CL_Voip_Recent( client );
}

static void CL_Voip_DrawSpeaker( float x, float y, float size, const vec4_t color ) {
	re.SetColor( color );
	re.DrawStretchPic( x, y, size, size, 0, 0, (float)speakerSize / TALK_ICON, (float)speakerSize / TALK_ICON, speakerShader );
	re.SetColor( NULL );
}

/*
===============
CL_Voip_DrawTalkers

Down the left side of the screen, where the games leave room. Drawn here and not by
the game's own code, so it works in mods and on pure servers.
===============
*/
void CL_Voip_DrawTalkers( void ) {
	static const vec4_t	white = { 1.0f, 1.0f, 1.0f, 1.0f };
	static const vec4_t	shadow = { 0.0f, 0.0f, 0.0f, 0.8f };
	const float	h = cls.glconfig.vidHeight * TALK_TEXT / 720.0f;
	const float	size = speakerSize;
	const float	edge = h * 0.08f;
	const float	x = cls.glconfig.vidHeight * 16.0f / 720.0f;
	float		y = cls.glconfig.vidHeight * 0.32f;
	char		name[MAX_NAME_LENGTH * 2];
	int			i, lines = 0;

	if ( ( cl_voipShowTalkers->integer != TALKERS_ALL && cl_voipShowTalkers->integer != TALKERS_LIST ) || !speakerShader || clc.state != CA_ACTIVE ) {
		return;
	}
	for ( i = 0; i < MAX_CLIENTS && lines < TALK_LINES; i++ ) {
		if ( !CL_Voip_Recent( i ) ) {
			continue;
		}
		Q_strncpyz( name, Info_ValueForKey( cl.gameState.stringData
			+ cl.gameState.stringOffsets[CS_PLAYERS + i], "n" ), sizeof( name ) );
		Q_CleanStr( name );
		if ( !name[0] ) {
			Com_sprintf( name, sizeof( name ), "Player %i", i );
		}
		CL_Voip_DrawSpeaker( x + edge, y + edge, size, shadow );
		CL_Voip_DrawSpeaker( x, y, size, white );
		SCR_DrawToastString( name, x + size * 1.3f + edge, y + ( size - h ) * 0.5f + edge, h, h, shadow );
		SCR_DrawToastString( name, x + size * 1.3f, y + ( size - h ) * 0.5f, h, h, white );
		y += size * 1.25f;
		lines++;
	}
}

/*
=============================================================================

MICROPHONE TEST

=============================================================================
*/

#define TEST_RATE		48000
#define TEST_SECONDS	3
#define TEST_SAMPLES	( TEST_RATE * TEST_SECONDS )
#define TEST_WAIT		2500	// ms extra for a microphone that is slow or silent
#define TEST_AHEAD		250		// ms given to the speakers before they need it
#define TEST_CHUNK		1920

static struct {
	enum { TEST_OFF, TEST_RECORDING, TEST_PLAYING } state;
	int				startTime;
	short			*samples;
	int				recorded, played;
	OpusEncoder		*encoder;
	OpusDecoder		*decoder;
	int				packets, bytes;
	double			packTime, slowest;	// ms
	int				peak;
	double			power;
} test;

static void CL_MicTest_End( void ) {
	if ( test.state == TEST_RECORDING ) {
		NX_StopCapture();
	}
	if ( test.encoder ) {
		opus_encoder_destroy( test.encoder );
	}
	if ( test.decoder ) {
		opus_decoder_destroy( test.decoder );
	}
	free( test.samples );
	Com_Memset( &test, 0, sizeof( test ) );
}

// before the game ends, or the microphone is needed to talk
void CL_MicTest_Stop( void ) {
	if ( test.state != TEST_OFF ) {
		CL_MicTest_End();
		Com_Printf( "Microphone test stopped\n" );
	}
}

static void CL_MicTest_f( void ) {
	int		error, error2;

	if ( CL_Local_Current() > 1 || CL_Away() ) {
		return;
	}
	if ( test.state != TEST_OFF ) {
		CL_MicTest_Stop();
		return;
	}
	if ( manualTalk || muteHeld || cl_voipSend->integer ) {
		Com_Printf( "Stop talking and release mute first\n" );
		return;
	}

	test.samples = malloc( TEST_SAMPLES * sizeof( test.samples[0] ) );
	test.encoder = opus_encoder_create( TEST_RATE, 1, OPUS_APPLICATION_VOIP, &error );
	test.decoder = opus_decoder_create( TEST_RATE, 1, &error2 );
	if ( !test.samples || !test.encoder || !test.decoder ) {
		Com_Printf( "Not enough memory for the microphone test (%i, %i)\n", error, error2 );
		CL_MicTest_End();
		return;
	}

	Com_Printf( "\n" S_COLOR_YELLOW "Microphone test: talk now, for %i seconds\n", TEST_SECONDS );
	SCR_ShowToastInfo( "Microphone test: talk now" );
	test.state = TEST_RECORDING;
	NX_StartCapture();
	test.startTime = Sys_Milliseconds();
}

// through the same steps as in a match, so it sounds like what others will hear
static void CL_MicTest_Pack( void ) {
	short			in[VOIP_MAX_PACKET_SAMPLES];
	byte			packet[1024];
	const double	frequency = SDL_GetPerformanceFrequency() / 1000.0;
	Uint64			started;
	double			took;
	int				i, bytes, count;

	NX_Capture( VOIP_MAX_PACKET_SAMPLES, (byte *)in );
	for ( i = 0; i < VOIP_MAX_PACKET_SAMPLES; i++ ) {
		test.power += (double)in[i] * in[i];
		if ( abs( in[i] ) > test.peak ) {
			test.peak = abs( in[i] );
		}
	}
	CL_VoipScale( in, VOIP_MAX_PACKET_SAMPLES, cl_voipCaptureMult->value );

	started = SDL_GetPerformanceCounter();
	bytes = opus_encode( test.encoder, in, VOIP_MAX_PACKET_SAMPLES, packet, sizeof( packet ) );
	took = ( SDL_GetPerformanceCounter() - started ) / frequency;
	test.packTime += took;
	if ( took > test.slowest ) {
		test.slowest = took;
	}
	test.packets++;
	test.bytes += MAX( 0, bytes );

	count = bytes > 0 ? opus_decode( test.decoder, packet, bytes, test.samples + test.recorded, VOIP_MAX_PACKET_SAMPLES, 0 ) : 0;
	if ( count < VOIP_MAX_PACKET_SAMPLES ) {
		count = MAX( 0, count );
		Com_Memset( test.samples + test.recorded + count, 0, ( VOIP_MAX_PACKET_SAMPLES - count ) * sizeof( short ) );
	}
	test.recorded += VOIP_MAX_PACKET_SAMPLES;
}

static void CL_MicTest_Report( void ) {
	const nxCaptureInfo_t	*info = NX_CaptureInfo();

	Com_Printf( S_COLOR_YELLOW "Microphone test\n" );
	Com_Printf( " device: %s, %i Hz, channels %i, opened in %.1f ms\n",
		info->devices[0] ? info->devices : "none", info->rate, info->channels, info->openTime );
	if ( info->failed ) {
		// (the way the Switch shows them: 2000 and the module, then the number)
		Com_Printf( S_COLOR_RED " failed: %s, 0x%x (%04i-%04i)\n", info->failed, info->error,
			2000 + ( info->error & 0x1ff ), ( info->error >> 9 ) & 0x1fff );
	}
	Com_Printf( " recorded: %.1f of %i seconds, opened again %i times\n",
		(float)test.recorded / TEST_RATE, TEST_SECONDS, info->restarts );
	if ( !test.recorded ) {
		if ( !info->failed ) {
			Com_Printf( S_COLOR_RED " failed: no sound came in\n" );
		}
		return;
	}
	Com_Printf( " level: loudest %.1f%% (left %.1f%%, right %.1f%%), average %.2f%%\n", test.peak / 327.68f,
		info->peak[0] / 327.68f, info->peak[1] / 327.68f, sqrt( test.power / test.recorded ) / 327.68f );
	Com_Printf( " voice data: %.0f kbit/s, packing 60 ms takes %.2f ms (slowest %.2f)\n",
		test.bytes * 8.0f * TEST_RATE / test.recorded / 1000.0f, test.packTime / test.packets, test.slowest );
	if ( test.peak < 200 ) {
		Com_Printf( S_COLOR_YELLOW " Nothing was heard. Is a headset with a microphone plugged in?\n" );
	}
}

static void CL_MicTest_Record( void ) {
	while ( test.recorded + VOIP_MAX_PACKET_SAMPLES <= TEST_SAMPLES
		&& NX_AvailableCaptureSamples() >= VOIP_MAX_PACKET_SAMPLES ) {
		CL_MicTest_Pack();
	}
	if ( test.recorded + VOIP_MAX_PACKET_SAMPLES <= TEST_SAMPLES && !NX_CaptureInfo()->failed
		&& Sys_Milliseconds() - test.startTime < TEST_SECONDS * 1000 + TEST_WAIT ) {
		return;
	}

	NX_StopCapture();
	CL_MicTest_Report();
	if ( !test.recorded ) {
		SCR_ShowToastError( "Microphone test failed" );
		test.state = TEST_PLAYING;	// (it is stopped already)
		CL_MicTest_End();
		return;
	}
	Com_Printf( S_COLOR_YELLOW "Playing it back\n" );
	SCR_ShowToastInfo( "Playing it back" );
	CL_VoipScale( test.samples, test.recorded, cl_voipVolume->value );
	test.state = TEST_PLAYING;
	test.startTime = Sys_Milliseconds();
}

static void CL_MicTest_Play( void ) {
	const int	elapsed = Sys_Milliseconds() - test.startTime;
	const int	due = ( elapsed + TEST_AHEAD ) * ( TEST_RATE / 1000 );

	while ( test.played < test.recorded && test.played < due ) {
		const int	count = MIN( TEST_CHUNK, test.recorded - test.played );

		S_RawSamples( MAX_CLIENTS * 2 + 1, count, TEST_RATE, 2, 1, (byte *)( test.samples + test.played ), 1.0f, -1 );
		test.played += count;
	}
	if ( test.played >= test.recorded && elapsed > test.recorded / ( TEST_RATE / 1000 ) ) {
		Com_Printf( S_COLOR_YELLOW "Microphone test finished\n" );
		CL_MicTest_End();
	}
}

// cl_voipSend reports effective capture. A mute only suspends an existing
// request. A reset (including device loss) forgets it, even across a replug.
static void CL_Voip_Stop( void ) {
	clc.voipOutgoingDataSize = clc.voipOutgoingDataFrames = 0;
	clc.voipPower = 0;
	selfTalking = -1;
	if ( capturing ) {
		S_StopCapture();
		S_MasterGain( 1.0f );
		capturing = qfalse;
	}
	if ( cl_voipSend ) {
		if ( cl_voipSend->integer ) {
			Cvar_Set( "cl_voipSend", "0" );
		}
		cl_voipSend->modified = qfalse;
	}
}

void CL_Voip_Reset( void ) {
	if ( capturing || manualTalk || ( muteHeld && cl_voipUseVAD && cl_voipUseVAD->integer ) ) {
		vadBlocked = qtrue;
	}
	manualTalk = qfalse;
	CL_Voip_Stop();
	NX_UnwatchHeadset();
	CL_MicTest_Stop();
}

static qboolean CL_Voip_CanTalk( void ) {
	// A listen server changes its ID before our own restart command arrives.
	return clc.state == CA_ACTIVE && !clc.demoplaying && !CL_Away()
		&& ( !com_sv_running->integer || cl.serverId == Cvar_VariableIntegerValue( "sv_serverid" ) )
		&& clc.voipEnabled && clc.voipCodecInitialized && cl_voip->integer
		&& cl_voipCaptureMult->value && Cvar_VariableIntegerValue( "rate" ) >= 25000
		&& Cvar_VariableString( "cl_voipProtocol" )[0];
}

void CL_Voip_Mute( qboolean held ) {
	if ( held && !muteHeld ) {
		if ( !capturing ) {
			manualTalk = qfalse;
			if ( cl_voipUseVAD->integer ) {
				vadBlocked = qtrue;
			}
		}
		CL_Voip_Stop();
	}
	muteHeld = held;
}

void CL_Voip_Talk( qboolean held ) {
	if ( cl_voipUseVAD->integer ) {
		return;
	}
	if ( held ) {
		if ( !muteHeld && CL_Voip_CanTalk() ) {
			manualTalk = qtrue;
			CL_MicTest_Stop();
		}
	} else if ( manualTalk ) {
		manualTalk = qfalse;
		CL_Voip_Stop();
		NX_UnwatchHeadset();
	}
}

static void CL_ToggleVoipRecord_f( void ) {
	if ( CL_Local_Current() > 1 ) {
		return;
	}
	if ( cl_voipUseVAD->integer ) {
		SCR_ShowToastInfo( vadBlocked ? "Turn voice activation off and on to resume" : "Voice activation is on" );
		return;
	}
	if ( !manualTalk && ( muteHeld || !CL_Voip_CanTalk() ) ) {
		SCR_ShowToastInfo( muteHeld ? "Microphone muted" : "Voice chat unavailable" );
		return;
	}
	CL_Voip_Talk( !manualTalk );
	SCR_ShowToastInfo( manualTalk ? "Microphone on" : "Microphone off" );
}

static qboolean CL_Voip_Lost( const char *reason ) {
	CL_Voip_Reset();
	vadBlocked = qtrue;
	Com_Printf( S_COLOR_YELLOW "Voice chat stopped: %s\n", reason );
	SCR_ShowToastError( va( "%s. %s", reason, cl_voipUseVAD->integer
		? "Cycle voice activation" : "Press talk to retry" ) );
	return qfalse;
}

static qboolean CL_Voip_HeadsetReady( void ) {
	const char *error = NX_CheckHeadset();
	return error ? CL_Voip_Lost( error ) : qtrue;
}

// Called after reading the device and just before serializing queued speech.
qboolean CL_Voip_Ready( void ) {
	if ( !capturing || muteHeld ) {
		return qfalse;
	}
	if ( !CL_Voip_CanTalk() || !cl_voipSend->integer || cl_voipUseVAD->modified ) {
		CL_Voip_Reset();
		return qfalse;
	}
	if ( NX_CaptureInfo()->failed ) {
		return CL_Voip_Lost( "Mic capture failed" );
	}
	if ( NX_CaptureInfo()->restarts ) {
		return CL_Voip_Lost( "Mic stream restarted" );
	}
	return CL_Voip_HeadsetReady();
}

qboolean CL_Voip_Capture( qboolean *initialFrame ) {
	if ( CL_Local_Current() > 1 ) {
		return qfalse;
	}
	if ( cl_voipUseVAD->modified ) {
		cl_voipUseVAD->modified = qfalse;
		CL_Voip_Stop();
		NX_UnwatchHeadset();
		manualTalk = qfalse;
		vadBlocked = muteHeld || CL_Away();
	}
	if ( cl_voipSend->modified ) {
		cl_voipSend->modified = qfalse;
		CL_Voip_Talk( cl_voipSend->integer != 0 );
	}
	if ( !manualTalk && ( !cl_voipUseVAD->integer || vadBlocked ) ) {
		if ( cl_voipSend->integer ) {
			CL_Voip_Stop();
		}
		return qfalse;
	}
	if ( !CL_Voip_CanTalk() || test.state != TEST_OFF ) {
		if ( capturing || manualTalk || muteHeld || cl_voipSend->integer ) {
			CL_Voip_Reset();
		}
		return qfalse;
	}
	// Keep watching the jack while muted, without recording any audio.
	if ( ( !capturing || clc.voipOutgoingDataSize ) && !CL_Voip_HeadsetReady() ) {
		return qfalse;
	}
	if ( muteHeld || clc.voipOutgoingDataSize ) {
		return qfalse;
	}
	*initialFrame = !capturing;
	capturing = qtrue;
	if ( !cl_voipSend->integer ) {
		Cvar_Set( "cl_voipSend", "1" );
		cl_voipSend->modified = qfalse;
	}
	return qtrue;
}

void CL_Voip_Frame( void ) {
	CL_Voip_Update();
	if ( test.state != TEST_OFF && cl_voipSend->integer ) {
		CL_MicTest_Stop();
	}
	if ( test.state == TEST_RECORDING ) {
		CL_MicTest_Record();
	} else if ( test.state == TEST_PLAYING ) {
		CL_MicTest_Play();
	}
}

void CL_Voip_Init( void ) {
	cl_voipShowTalkers = Cvar_Get( "cl_voipShowTalkers", "1", CVAR_ARCHIVE );
	Cvar_CheckRange( cl_voipShowTalkers, TALKERS_NONE, TALKERS_NAMES, qtrue );
	Cvar_Get( "ui_browserVoiceOnly", "0", CVAR_ARCHIVE );	// for the server lists (cl_ui.c)
	Cmd_AddCommand( "nx_mictest", CL_MicTest_f );
	Cmd_AddCommand( "togglevoiprecord", CL_ToggleVoipRecord_f );
}

void CL_Voip_Shutdown( void ) {
	CL_Voip_Reset();
	Cmd_RemoveCommand( "nx_mictest" );
	Cmd_RemoveCommand( "togglevoiprecord" );
}

#endif
#endif
