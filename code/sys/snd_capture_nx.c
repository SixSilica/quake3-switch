/*
===========================================================================
The Switch's microphone, for voice chat.

Neither SDL nor OpenAL can record on the Switch, so this asks the system itself
(libnx's audin). That is the headset in the headphone jack: 48000 Hz, 16 bits,
two channels, which are mixed into the one that voice chat uses.

The system fills small buffers one after another. They are collected and handed
back whenever the game asks what there is, so this needs no thread of its own.
The input can deliver silence even with no plug. Check the jack separately for chat.

This program is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free Software
Foundation; either version 2 of the License, or (at your option) any later
version.
===========================================================================
*/

#include "../client/client.h"

#if defined( __SWITCH__ ) && defined( USE_VOIP )

#include <switch.h>
#include <malloc.h>

#define CAPTURE_RATE		48000
#define CAPTURE_BUFFERS		16
#define CAPTURE_SIZE		0x1000	// bytes, 21 ms. The system wants multiples of this
#define CAPTURE_RING		32768	// samples, 0.7 seconds
#define CAPTURE_STALLED		1000	// ms without anything: it is opened again
#define CAPTURE_RETRIES		3		// this many times in a row
#define DEVICE_NAME			0x100
#define DEVICE_NAMES		4

static struct {
	qboolean		wanted;		// between NX_StartCapture and NX_StopCapture
	qboolean		open;
	byte			*memory;	// kept, once there
	AudioInBuffer	buffers[CAPTURE_BUFFERS];

	short			ring[CAPTURE_RING];
	unsigned		head, tail;	// written and read so far

	int				dataTime;	// when something last came in
	int				retries;
	nxCaptureInfo_t	info;
} capture;

// audin may keep supplying zeroes without a plug. Watch the wired output
// independently of sample levels. It cannot identify a mic contact.
static AppletHookCookie voiceHook;
static qboolean watching, interrupted;

static void NX_VoiceFocus( AppletHookType type, void *param ) {
	if( type == AppletHookType_OnFocusState || type == AppletHookType_OnResume )
		interrupted = qtrue;
}

// NULL means the headset check passed. Don't infer a disconnect from an
// IPC error, and don't transmit when the route cannot be verified.
const char *NX_CheckHeadset( void ) {
	Result rc;
	bool connected = false;

	if( !watching ) {
		rc = audctlInitialize();
		if( R_FAILED( rc ) ) {
			Com_Printf( S_COLOR_YELLOW "audctlInitialize failed: 0x%x\n", rc );
			return "Audio control unavailable";
		}
		interrupted = qfalse;
		appletHook( &voiceHook, NX_VoiceFocus, NULL );
		watching = qtrue;
	}
	if( interrupted || appletGetFocusState() != AppletFocusState_InFocus )
		return "Mic interrupted";

	// IsTargetConnected was removed in 18.0.0. Require the wired jack
	// to be the active output there, including while push-to-mute is held.
	if( hosversionAtLeast( 18, 0, 0 ) ) {
		AudioTarget target = AudioTarget_Invalid;

		rc = audctlGetActiveOutputTarget( &target );
		connected = target == AudioTarget_Headphone;
	} else {
		rc = audctlIsTargetConnected( &connected, AudioTarget_Headphone );
	}
	if( R_FAILED( rc ) ) {
		Com_Printf( S_COLOR_YELLOW "Headset check failed: 0x%x\n", rc );
		return "Headset check failed";
	}
	return connected ? NULL : "Wired headset inactive";
}

void NX_UnwatchHeadset( void ) {
	if( watching ) {
		appletUnhook( &voiceHook );
		audctlExit();
		watching = qfalse;
	}
}

static void NX_CloseCapture( void )
{
	if( !capture.open )
		return;
	// (the system lets go of the buffers here)
	audinStopAudioIn();
	audinExit();
	capture.open = qfalse;
}

static qboolean NX_CaptureFailed( const char *what, Result rc )
{
	capture.info.failed = what;
	capture.info.error = rc;
	Com_Printf( S_COLOR_YELLOW "Couldn't use the microphone (%s: 0x%x)\n", what, rc );
	return qfalse;
}

static void NX_FindDevices( void )
{
	static char	names[DEVICE_NAMES][DEVICE_NAME];
	u32			i, count = 0;

	Com_Memset( names, 0, sizeof( names ) );
	capture.info.devices[0] = '\0';
	if( R_FAILED( audinListAudioIns( names[0], DEVICE_NAMES, &count ) ) )
		return;
	for( i = 0; i < count && i < DEVICE_NAMES; i++ ) {
		names[i][DEVICE_NAME - 1] = '\0';
		if( i )
			Q_strcat( capture.info.devices, sizeof( capture.info.devices ), ", " );
		Q_strcat( capture.info.devices, sizeof( capture.info.devices ), names[i] );
	}
}

static qboolean NX_OpenCapture( void )
{
	const u64	started = armGetSystemTick();
	Result		rc;
	int			i;

	if( capture.open )
		return qtrue;

	if( !capture.memory ) {
		capture.memory = memalign( CAPTURE_SIZE, CAPTURE_BUFFERS * CAPTURE_SIZE );
		if( !capture.memory )
			return NX_CaptureFailed( "out of memory", 0 );
	}
	Com_Memset( capture.memory, 0, CAPTURE_BUFFERS * CAPTURE_SIZE );

	rc = audinInitialize();
	if( R_FAILED( rc ) )
		return NX_CaptureFailed( "audinInitialize", rc );
	capture.open = qtrue;

	NX_FindDevices();
	capture.info.rate = audinGetSampleRate();
	capture.info.channels = audinGetChannelCount();
	if( audinGetPcmFormat() != PcmFormat_Int16 || capture.info.rate != CAPTURE_RATE ) {
		NX_CloseCapture();
		return NX_CaptureFailed( "unknown sound format", audinGetPcmFormat() );
	}

	rc = audinStartAudioIn();
	if( R_FAILED( rc ) ) {
		NX_CloseCapture();
		return NX_CaptureFailed( "audinStartAudioIn", rc );
	}
	for( i = 0; i < CAPTURE_BUFFERS; i++ ) {
		AudioInBuffer	*buffer = &capture.buffers[i];

		buffer->next = NULL;
		buffer->buffer = capture.memory + i * CAPTURE_SIZE;
		buffer->buffer_size = CAPTURE_SIZE;
		buffer->data_size = CAPTURE_SIZE;
		buffer->data_offset = 0;
		rc = audinAppendAudioInBuffer( buffer );
		if( R_FAILED( rc ) ) {
			NX_CloseCapture();
			return NX_CaptureFailed( "audinAppendAudioInBuffer", rc );
		}
	}

	capture.dataTime = Sys_Milliseconds();
	capture.info.openTime = armTicksToNs( armGetSystemTick() - started ) / 1000000.0f;
	return qtrue;
}

// mixes what is in a buffer into one channel
static void NX_ReadBuffer( const AudioInBuffer *buffer )
{
	const short	*in = buffer->buffer;
	const int	channels = capture.info.channels == 1 ? 1 : 2;
	const int	count = CAPTURE_SIZE / ( sizeof( short ) * channels );
	int			i, side;

	for( i = 0; i < count; i++, in += channels ) {
		for( side = 0; side < 2; side++ ) {
			const int	level = abs( in[side % channels] );

			if( level > capture.info.peak[side] )
				capture.info.peak[side] = level;
		}
		capture.ring[capture.head++ % CAPTURE_RING] = ( in[0] + in[channels - 1] ) / 2;
	}
	// nobody read them: the oldest go
	if( capture.head - capture.tail > CAPTURE_RING )
		capture.tail = capture.head - CAPTURE_RING;
}

/*
===============
NX_StartCapture
===============
*/
void NX_StartCapture( void )
{
	Com_Memset( &capture.info, 0, sizeof( capture.info ) );
	capture.head = capture.tail = 0;
	capture.retries = 0;
	NX_CloseCapture();
	capture.wanted = NX_OpenCapture();
}

/*
===============
NX_AvailableCaptureSamples
===============
*/
int NX_AvailableCaptureSamples( void )
{
	int		i;

	if( !capture.wanted )
		return capture.head - capture.tail;

	// the finished ones come one at a time
	for( i = 0; capture.open && i < CAPTURE_BUFFERS; i++ ) {
		AudioInBuffer	*buffer = NULL;
		u32				count = 0;

		Result rc = audinGetReleasedAudioInBuffer( &buffer, &count );
		if( R_FAILED( rc ) || ( count && ( !buffer || buffer < capture.buffers || buffer >= capture.buffers + CAPTURE_BUFFERS ) ) ) {
			NX_StopCapture();
			NX_CaptureFailed( "audinGetReleasedAudioInBuffer", rc );
			return 0;
		}
		if( !count )
			break;
		NX_ReadBuffer( buffer );
		capture.dataTime = Sys_Milliseconds();
		capture.retries = 0;
		rc = audinAppendAudioInBuffer( buffer );
		if( R_FAILED( rc ) ) {
			NX_StopCapture();
			NX_CaptureFailed( "audinAppendAudioInBuffer", rc );
			return 0;
		}
	}

	// it can stop for good, after sleep mode for one
	if( capture.open && Sys_Milliseconds() - capture.dataTime > CAPTURE_STALLED ) {
		NX_CloseCapture();
		capture.info.restarts++;
		if( ++capture.retries > CAPTURE_RETRIES ) {
			NX_CaptureFailed( "no sound came in", 0 );
			capture.wanted = qfalse;
		} else {
			capture.wanted = NX_OpenCapture();
		}
	}
	return capture.head - capture.tail;
}

/*
===============
NX_Capture
===============
*/
void NX_Capture( int samples, byte *data )
{
	short	*out = (short *)data;
	int		i;

	for( i = 0; i < samples; i++ )
		out[i] = capture.tail != capture.head ? capture.ring[capture.tail++ % CAPTURE_RING] : 0;
}

/*
===============
NX_StopCapture
===============
*/
void NX_StopCapture( void )
{
	NX_CloseCapture();
	capture.wanted = qfalse;
	capture.head = capture.tail = 0;
}

const nxCaptureInfo_t *NX_CaptureInfo( void )
{
	return &capture.info;
}

#endif
