/*
===========================================================================
Copyright (C) 1999-2005 Id Software, Inc.
Copyright (C) 2005 Stuart Dalton (badcdev@gmail.com)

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

#include "client.h"
#include "snd_codec.h"
#include "snd_local.h"
#include "snd_public.h"

cvar_t *s_volume;
cvar_t *s_muted;
cvar_t *s_musicVolume;
cvar_t *s_doppler;
cvar_t *s_backend;
cvar_t *s_muteWhenMinimized;
cvar_t *s_muteWhenUnfocused;

static soundInterface_t si;

/*
=================
S_ValidateInterface
=================
*/
static qboolean S_ValidSoundInterface( soundInterface_t *si )
{
	if( !si->Shutdown ) return qfalse;
	if( !si->StartSound ) return qfalse;
	if( !si->StartLocalSound ) return qfalse;
	if( !si->StartBackgroundTrack ) return qfalse;
	if( !si->StopBackgroundTrack ) return qfalse;
	if( !si->RawSamples ) return qfalse;
	if( !si->StopAllSounds ) return qfalse;
	if( !si->ClearLoopingSounds ) return qfalse;
	if( !si->AddLoopingSound ) return qfalse;
	if( !si->AddRealLoopingSound ) return qfalse;
	if( !si->StopLoopingSound ) return qfalse;
	if( !si->Respatialize ) return qfalse;
	if( !si->UpdateEntityPosition ) return qfalse;
	if( !si->Update ) return qfalse;
	if( !si->DisableSounds ) return qfalse;
	if( !si->BeginRegistration ) return qfalse;
	if( !si->RegisterSound ) return qfalse;
	if( !si->ClearSoundBuffer ) return qfalse;
	if( !si->SoundInfo ) return qfalse;
	if( !si->SoundList ) return qfalse;

#ifdef USE_VOIP
	if( !si->StartCapture ) return qfalse;
	if( !si->AvailableCaptureSamples ) return qfalse;
	if( !si->Capture ) return qfalse;
	if( !si->StopCapture ) return qfalse;
	if( !si->MasterGain ) return qfalse;
#endif

	return qtrue;
}

/*
A sound that couldn't be loaded has the handle 0, which is also the one for hitting
someone. From anything but the player, that is a missing file: a speaker in a map would
play it over and over
*/
#define MISSING_SOUND( sfx, entnum )	( ( sfx ) == 0 && ( entnum ) != clc.clientNum )

/*
=================
S_StartSound
=================
*/
void S_StartSound( vec3_t origin, int entnum, int entchannel, sfxHandle_t sfx )
{
	if( MISSING_SOUND( sfx, entnum ) ) {
		return;
	}
	if( si.StartSound ) {
		si.StartSound( origin, entnum, entchannel, sfx );
	}
}

/*
=================
S_StartLocalSound
=================
*/
void S_StartLocalSound( sfxHandle_t sfx, int channelNum )
{
	if( si.StartLocalSound ) {
		si.StartLocalSound( sfx, channelNum );
	}
}

/*
=================================================================

The user's own music: the files in the music folder that are not inside a pk3,
shuffled, in place of the game's music

=================================================================
*/
#define MAX_USER_TRACKS		4096

static cvar_t		*s_userMusic;
static cvar_t		*s_userSounds;

static char			**userFiles;
static int			userOrder[MAX_USER_TRACKS];
static int			numUserTracks, nextUserTrack;
static char			userTrack[MAX_OSPATH];		// the one last picked
static qboolean		userPlaying;
static char			gameIntro[MAX_QPATH], gameLoop[MAX_QPATH];	// what the game asked for

static void S_UserMusicFree( void )
{
	if( userFiles )
		FS_FreeFileList( userFiles );
	userFiles = NULL;
	numUserTracks = nextUserTrack = 0;
}

// lists the folder again, so new files are found, and shuffles it
static void S_UserMusicShuffle( void )
{
	unsigned int	random;
	int				i, j, swap;

	S_UserMusicFree();
	userFiles = FS_ListLooseFiles( "music", &numUserTracks );
	if( numUserTracks > MAX_USER_TRACKS )
		numUserTracks = MAX_USER_TRACKS;

	for( i = 0; i < numUserTracks; i++ )
		userOrder[i] = i;

	for( i = numUserTracks - 1; i > 0; i-- )
	{
		Com_RandomBytes( (byte *)&random, sizeof( random ) );
		j = random % ( i + 1 );
		swap = userOrder[i];
		userOrder[i] = userOrder[j];
		userOrder[j] = swap;
	}

	// don't let a new round open with the track that ended the last
	if( numUserTracks > 1 && !strncmp( userTrack, "music/", 6 )
		&& !strcmp( userFiles[userOrder[0]], userTrack + 6 ) )
	{
		swap = userOrder[0];
		userOrder[0] = userOrder[numUserTracks - 1];
		userOrder[numUserTracks - 1] = swap;
	}
}

// the next track that can be played, or NULL
static const char *S_UserMusicPick( void )
{
	snd_stream_t	*stream;
	int				tries;

	if( nextUserTrack >= numUserTracks )
		S_UserMusicShuffle();

	for( tries = numUserTracks; tries > 0; tries-- )
	{
		if( nextUserTrack >= numUserTracks )
			S_UserMusicShuffle();
		if( !numUserTracks )
			break;

		Com_sprintf( userTrack, sizeof( userTrack ), "music/%s",
			userFiles[userOrder[nextUserTrack++]] );

		stream = S_CodecOpenStream( userTrack );
		if( stream )
		{
			S_CodecCloseStream( stream );
			return userTrack;
		}
	}

	userTrack[0] = '\0';
	return NULL;
}

qboolean S_UserMusicIsTrack( const char *filename )
{
	return userTrack[0] && !strcmp( filename, userTrack );
}

qboolean S_UserMusicPlaying( void )
{
	return userPlaying;
}

void S_UserMusicStopped( void )
{
	userPlaying = qfalse;
}

// starts the next track, or returns qfalse if there is none
qboolean S_UserMusicAdvance( void )
{
	const char *track;

	if( !si.StartBackgroundTrack )
		return qfalse;

	track = S_UserMusicPick();
	if( !track )
		return qfalse;

	Com_DPrintf( "Custom track: %s\n", track );
	si.StartBackgroundTrack( track, NULL );
	userPlaying = qtrue;
	return qtrue;
}

// follows the two settings when they change
static void S_UserAudioUpdate( void )
{
	if( s_userSounds->modified )
	{
		// every sound has to be loaded again
		s_userSounds->modified = qfalse;
		Cbuf_AddText( "snd_restart\n" );
	}

	if( !s_userMusic->modified )
		return;
	s_userMusic->modified = qfalse;

	if( s_userMusic->integer )
	{
		if( clc.state == CA_ACTIVE && !userPlaying )
			S_UserMusicAdvance();
	}
	else if( userPlaying )
	{
		userPlaying = qfalse;
		if( si.StopBackgroundTrack )
			si.StopBackgroundTrack();
		if( clc.state == CA_ACTIVE && si.StartBackgroundTrack )
			si.StartBackgroundTrack( gameIntro, gameLoop );
	}
}

/*
=================
S_StartBackgroundTrack

The game's music, from the maps and the menus
=================
*/
void S_StartBackgroundTrack( const char *intro, const char *loop )
{
	if( si.StartBackgroundTrack ) {
		Q_strncpyz( gameIntro, intro ? intro : "", sizeof( gameIntro ) );
		Q_strncpyz( gameLoop, loop ? loop : "", sizeof( gameLoop ) );

		// a custom track carries on through map restarts and the like
		if( s_userMusic->integer && ( userPlaying || S_UserMusicAdvance() ) )
			return;

		userPlaying = qfalse;
		si.StartBackgroundTrack( intro, loop );
	}
}

/*
=================
S_StopBackgroundTrack
=================
*/
void S_StopBackgroundTrack( void )
{
	// Team Arena's menus stop the music and start it again, as you move around
	// them, which mustn't cut a custom track short
	if( userPlaying && s_userMusic->integer ) {
		gameIntro[0] = gameLoop[0] = '\0';
		return;
	}

	if( si.StopBackgroundTrack ) {
		si.StopBackgroundTrack( );
	}
}

/*
=================
S_CloseBackgroundTrack

Stops any music, custom tracks too, so that its file is let go. Returns qtrue
if a custom track was playing.
=================
*/
qboolean S_CloseBackgroundTrack( void )
{
	qboolean custom = userPlaying;

	userPlaying = qfalse;
	if( si.StopBackgroundTrack ) {
		si.StopBackgroundTrack( );
	}
	return custom;
}

/*
=================
S_RawSamples
=================
*/
void S_RawSamples (int stream, int samples, int rate, int width, int channels,
		   const byte *data, float volume, int entityNum)
{
	if(si.RawSamples)
		si.RawSamples(stream, samples, rate, width, channels, data, volume, entityNum);
}

/*
=================
S_StopAllSounds
=================
*/
void S_StopAllSounds( void )
{
	if( si.StopAllSounds ) {
		si.StopAllSounds( );
	}
}

/*
=================
S_ClearLoopingSounds
=================
*/
void S_ClearLoopingSounds( qboolean killall )
{
	if( si.ClearLoopingSounds ) {
		si.ClearLoopingSounds( killall );
	}
}

/*
=================
S_AddLoopingSound
=================
*/
void S_AddLoopingSound( int entityNum, const vec3_t origin,
		const vec3_t velocity, sfxHandle_t sfx )
{
	if( sfx == 0 ) {
		return;		// missing
	}
	if( si.AddLoopingSound ) {
		si.AddLoopingSound( entityNum, origin, velocity, sfx );
	}
}

/*
=================
S_AddRealLoopingSound
=================
*/
void S_AddRealLoopingSound( int entityNum, const vec3_t origin,
		const vec3_t velocity, sfxHandle_t sfx )
{
	if( sfx == 0 ) {
		return;		// missing
	}
	if( si.AddRealLoopingSound ) {
		si.AddRealLoopingSound( entityNum, origin, velocity, sfx );
	}
}

/*
=================
S_StopLoopingSound
=================
*/
void S_StopLoopingSound( int entityNum )
{
	if( si.StopLoopingSound ) {
		si.StopLoopingSound( entityNum );
	}
}

#ifdef __SWITCH__	// split screen
/*
=================
Split-screen has one set of speakers and a listener for each player. A sound is
played as the player nearest to it would hear it.
=================
*/
static struct {
	int entityNum;
	vec3_t origin, axis[3];
} ears[4];			// [0] is player 1
static int earMask;	// bit n: ears[n + 1] are in use

void S_SplitListener( int n, int entityNum, const vec3_t origin, vec3_t axis[3] )
{
	int i;

	if( n < 0 || n > 2 )
		return;
	ears[n + 1].entityNum = entityNum;
	VectorCopy( origin, ears[n + 1].origin );
	for( i = 0; i < 3; i++ )
		VectorCopy( axis[i], ears[n + 1].axis[i] );
}

void S_SplitListeners( int mask )
{
	earMask = mask;
}

// moves a sound's place so player 1's ears hear it as the nearest ears would
void S_SplitPlace( vec3_t origin )
{
	vec3_t rel;
	float best, d;
	int i, from = 0;

	if( !earMask )
		return;
	best = DistanceSquared( origin, ears[0].origin );
	for( i = 1; i < 4; i++ )
	{
		if( !( earMask & ( 1 << ( i - 1 ) ) ) )
			continue;
		d = DistanceSquared( origin, ears[i].origin );
		if( d < best )
		{
			best = d;
			from = i;
		}
	}
	if( !from )
		return;
	VectorSubtract( origin, ears[from].origin, rel );
	VectorCopy( ears[0].origin, origin );
	for( i = 0; i < 3; i++ )
		VectorMA( origin, DotProduct( rel, ears[from].axis[i] ), ears[0].axis[i], origin );
}

// whether it is one of the other players' own sounds
qboolean S_SplitHearing( int entityNum, const vec3_t origin )
{
	int i;

	for( i = 1; i < 4; i++ )
	{
		if( ( earMask & ( 1 << ( i - 1 ) ) ) && ears[i].entityNum == entityNum
			&& DistanceSquared( origin, ears[i].origin ) <= THIRD_PERSON_THRESHOLD_SQ )
			return qtrue;
	}
	return qfalse;
}
#endif

/*
=================
S_Respatialize
=================
*/
void S_Respatialize( int entityNum, const vec3_t origin,
		vec3_t axis[3], int inwater )
{
#ifdef __SWITCH__	// split screen
	int i;

	VectorCopy( origin, ears[0].origin );
	for( i = 0; i < 3; i++ )
		VectorCopy( axis[i], ears[0].axis[i] );
#endif
	if( si.Respatialize ) {
		si.Respatialize( entityNum, origin, axis, inwater );
	}
}

#if defined( USE_VOIP ) && defined( __SWITCH__ )	// voice chat
#define EARSHOT		1200	// a little less than where sounds fade out completely

static vec3_t clientOrigins[MAX_CLIENTS];

/*
=================
S_EntityInEarshot
=================
*/
qboolean S_EntityInEarshot( int client )
{
	int i;

	for( i = 0; i < 4; i++ )
	{
		if( ( !i || ( earMask & ( 1 << ( i - 1 ) ) ) )
			&& DistanceSquared( clientOrigins[client], ears[i].origin ) < EARSHOT * EARSHOT )
			return qtrue;
	}
	return qfalse;
}
#endif

/*
=================
S_UpdateEntityPosition
=================
*/
void S_UpdateEntityPosition( int entityNum, const vec3_t origin )
{
#if defined( USE_VOIP ) && defined( __SWITCH__ )	// voice chat
	if( entityNum >= 0 && entityNum < MAX_CLIENTS )
		VectorCopy( origin, clientOrigins[entityNum] );
#endif
	if( si.UpdateEntityPosition ) {
		si.UpdateEntityPosition( entityNum, origin );
	}
}

/*
=================
S_Update
=================
*/
void S_Update( void )
{
#ifdef __SWITCH__	// background
	if( CL_Away() == AWAY_HOME )
	{
		if( !s_muted->integer )
		{
			s_muted->integer = qtrue;
			s_muted->modified = qtrue;
		}
	}
	else
#endif
	if(s_muted->integer)
	{
		if(!(s_muteWhenMinimized->integer && com_minimized->integer) &&
		   !(s_muteWhenUnfocused->integer && com_unfocused->integer))
		{
			s_muted->integer = qfalse;
			s_muted->modified = qtrue;
		}
	}
	else
	{
		if((s_muteWhenMinimized->integer && com_minimized->integer) ||
		   (s_muteWhenUnfocused->integer && com_unfocused->integer))
		{
			s_muted->integer = qtrue;
			s_muted->modified = qtrue;
		}
	}
	
	if( si.Update ) {
		S_UserAudioUpdate();
		si.Update( );
	}
}

/*
=================
S_DisableSounds
=================
*/
void S_DisableSounds( void )
{
	if( si.DisableSounds ) {
		si.DisableSounds( );
	}
}

/*
=================
S_BeginRegistration
=================
*/
void S_BeginRegistration( void )
{
	if( si.BeginRegistration ) {
		si.BeginRegistration( );
	}
}

/*
=================
S_RegisterSound
=================
*/
sfxHandle_t	S_RegisterSound( const char *sample, qboolean compressed )
{
	if( si.RegisterSound ) {
		return si.RegisterSound( sample, compressed );
	} else {
		return 0;
	}
}

/*
=================
S_ClearSoundBuffer
=================
*/
void S_ClearSoundBuffer( void )
{
	if( si.ClearSoundBuffer ) {
		si.ClearSoundBuffer( );
	}
}

/*
=================
S_SoundInfo
=================
*/
void S_SoundInfo( void )
{
	if( si.SoundInfo ) {
		si.SoundInfo( );
	}
}

/*
=================
S_SoundList
=================
*/
void S_SoundList( void )
{
	if( si.SoundList ) {
		si.SoundList( );
	}
}


#ifdef USE_VOIP
/*
=================
S_StartCapture
=================
*/
void S_StartCapture( void )
{
#ifdef __SWITCH__	// voice chat
	// neither sound system can record there
	NX_StartCapture( );
#else
	if( si.StartCapture ) {
		si.StartCapture( );
	}
#endif
}

/*
=================
S_AvailableCaptureSamples
=================
*/
int S_AvailableCaptureSamples( void )
{
#ifdef __SWITCH__	// voice chat
	return NX_AvailableCaptureSamples( );
#else
	if( si.AvailableCaptureSamples ) {
		return si.AvailableCaptureSamples( );
	}
	return 0;
#endif
}

/*
=================
S_Capture
=================
*/
void S_Capture( int samples, byte *data )
{
#ifdef __SWITCH__	// voice chat
	NX_Capture( samples, data );
#else
	if( si.Capture ) {
		si.Capture( samples, data );
	}
#endif
}

/*
=================
S_StopCapture
=================
*/
void S_StopCapture( void )
{
#ifdef __SWITCH__	// voice chat
	NX_StopCapture( );
#else
	if( si.StopCapture ) {
		si.StopCapture( );
	}
#endif
}

/*
=================
S_MasterGain
=================
*/
void S_MasterGain( float gain )
{
	if( si.MasterGain ) {
		si.MasterGain( gain );
	}
}
#endif

//=============================================================================

/*
=================
S_Play_f
=================
*/
void S_Play_f( void ) {
	int 		i;
	int			c;
	sfxHandle_t	h;

	if( !si.RegisterSound || !si.StartLocalSound ) {
		return;
	}

	c = Cmd_Argc();

	if( c < 2 ) {
		Com_Printf ("Usage: play <sound filename> [sound filename] [sound filename] ...\n");
		return;
	}

	for( i = 1; i < c; i++ ) {
		h = si.RegisterSound( Cmd_Argv(i), qfalse );

		if( h ) {
			si.StartLocalSound( h, CHAN_LOCAL_SOUND );
		}
	}
}

/*
=================
S_Music_f
=================
*/
void S_Music_f( void ) {
	int		c;

	if( !si.StartBackgroundTrack ) {
		return;
	}

	c = Cmd_Argc();

	// a track asked for by name takes over from the shuffle
	userPlaying = qfalse;

	if ( c == 2 ) {
		si.StartBackgroundTrack( Cmd_Argv(1), NULL );
	} else if ( c == 3 ) {
		si.StartBackgroundTrack( Cmd_Argv(1), Cmd_Argv(2) );
	} else {
		Com_Printf ("Usage: music <musicfile> [loopfile]\n");
		return;
	}

}

/*
=================
S_Music_f
=================
*/
void S_StopMusic_f( void )
{
	if(!si.StopBackgroundTrack)
		return;

	si.StopBackgroundTrack();
}


//=============================================================================

/*
=================
S_Init
=================
*/
void S_Init( void )
{
	cvar_t		*cv;
	qboolean	started = qfalse;

	Com_Printf( "------ Initializing Sound ------\n" );

	s_volume = Cvar_Get( "s_volume", "0.8", CVAR_ARCHIVE );
	s_musicVolume = Cvar_Get( "s_musicvolume", "0.25", CVAR_ARCHIVE );
	s_muted = Cvar_Get("s_muted", "0", CVAR_ROM);
	s_doppler = Cvar_Get( "s_doppler", "1", CVAR_ARCHIVE );
	s_backend = Cvar_Get( "s_backend", "", CVAR_ROM );
	s_muteWhenMinimized = Cvar_Get( "s_muteWhenMinimized", "0", CVAR_ARCHIVE );
	s_muteWhenUnfocused = Cvar_Get( "s_muteWhenUnfocused", "0", CVAR_ARCHIVE );

	cv = Cvar_Get( "s_initsound", "1", 0 );
	if( !cv->integer ) {
		Com_Printf( "Sound disabled.\n" );
	} else {

		S_CodecInit( );

		s_userMusic = Cvar_Get( "s_userMusic", "0", CVAR_ARCHIVE );
		s_userMusic->modified = qfalse;
		s_userSounds = Cvar_Get( "s_userSounds", "0", CVAR_ARCHIVE );
		gameIntro[0] = gameLoop[0] = '\0';

		Cmd_AddCommand( "play", S_Play_f );
		Cmd_AddCommand( "music", S_Music_f );
		Cmd_AddCommand( "stopmusic", S_StopMusic_f );
		Cmd_AddCommand( "s_list", S_SoundList );
		Cmd_AddCommand( "s_stop", S_StopAllSounds );
		Cmd_AddCommand( "s_info", S_SoundInfo );

		cv = Cvar_Get( "s_useOpenAL", "1", CVAR_ARCHIVE | CVAR_LATCH );
		if( cv->integer ) {
			//OpenAL
			started = S_AL_Init( &si );
			Cvar_Set( "s_backend", "OpenAL" );
		}

		if( !started ) {
			started = S_Base_Init( &si );
			Cvar_Set( "s_backend", "base" );
		}

		if( started ) {
			if( !S_ValidSoundInterface( &si ) ) {
				Com_Error( ERR_FATAL, "Sound interface invalid" );
			}

			S_SoundInfo( );
			Com_Printf( "Sound initialization successful.\n" );
		} else {
			Com_Printf( "Sound initialization failed.\n" );
		}
	}

	Com_Printf( "--------------------------------\n");
}

/*
=================
S_Shutdown
=================
*/
void S_Shutdown( void )
{
	if( si.Shutdown ) {
		si.Shutdown( );
	}

	Com_Memset( &si, 0, sizeof( soundInterface_t ) );

	Cmd_RemoveCommand( "play" );
	Cmd_RemoveCommand( "music");
	Cmd_RemoveCommand( "stopmusic");
	Cmd_RemoveCommand( "s_list" );
	Cmd_RemoveCommand( "s_stop" );
	Cmd_RemoveCommand( "s_info" );

	S_UserMusicFree( );
	userPlaying = qfalse;
	S_CodecShutdown( );
}

