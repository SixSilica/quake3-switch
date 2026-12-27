/*
===========================================================================
MP3 and FLAC playback, decoded by David Reid's public domain dr_libs.

This file is part of Quake III Arena source code.

Quake III Arena source code is free software; you can redistribute it
and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.
===========================================================================
*/

#include "client.h"
#include "snd_codec.h"

#define DR_MP3_IMPLEMENTATION
#define DR_MP3_NO_STDIO
#include "../dr_libs/dr_mp3.h"

#define DR_FLAC_IMPLEMENTATION
#define DR_FLAC_NO_STDIO
#define DR_FLAC_NO_OGG
#include "../dr_libs/dr_flac.h"

#define DR_SAMPLEWIDTH	2

/*
=================
Reading and seeking, which may be inside a pk3
=================
*/
static size_t S_DR_Read( void *userData, void *buffer, size_t bytes )
{
	snd_stream_t	*stream = userData;
	int				got;

	if( bytes > (size_t)( stream->length - stream->pos ) )
		bytes = stream->length - stream->pos;
	if( !bytes )
		return 0;

	got = FS_Read( buffer, bytes, stream->file );
	stream->pos += got;
	return got;
}

static qboolean S_DR_Seek( snd_stream_t *stream, int offset, int origin )
{
	const int	base = origin == 1 ? stream->pos : origin == 2 ? stream->length : 0;
	const int	target = base + offset;

	if( target < 0 || target > stream->length )
		return qfalse;

	// a pk3 can only be read forwards, so going back means starting over
	if( target >= stream->pos )
	{
		if( FS_Seek( stream->file, target - stream->pos, FS_SEEK_CUR ) < 0 )
			return qfalse;
	}
	else if( FS_Seek( stream->file, target, FS_SEEK_SET ) < 0 )
		return qfalse;

	stream->pos = target;
	return qtrue;
}

// both libraries number the origins start, current, end
static drmp3_bool32 S_MP3_Seek( void *userData, int offset, drmp3_seek_origin origin )
{
	return S_DR_Seek( userData, offset, origin );
}

static drflac_bool32 S_FLAC_Seek( void *userData, int offset, drflac_seek_origin origin )
{
	return S_DR_Seek( userData, offset, origin );
}

static drflac_bool32 S_FLAC_Tell( void *userData, drflac_int64 *cursor )
{
	*cursor = ( (snd_stream_t *)userData )->pos;
	return DRFLAC_TRUE;
}

/*
=================
MP3
=================
*/
static snd_stream_t *S_MP3_CodecOpenStream( const char *filename )
{
	snd_stream_t	*stream;
	drmp3			*mp3;

	stream = S_CodecUtilOpen( filename, &mp3_codec );
	if( !stream )
		return NULL;

	mp3 = Z_Malloc( sizeof( *mp3 ) );
	if( !drmp3_init( mp3, S_DR_Read, S_MP3_Seek, NULL, NULL, stream, NULL ) )
	{
		Z_Free( mp3 );
		S_CodecUtilClose( &stream );
		return NULL;
	}
	if( mp3->channels < 1 || mp3->channels > 2 )
	{
		drmp3_uninit( mp3 );
		Z_Free( mp3 );
		S_CodecUtilClose( &stream );
		return NULL;
	}

	// the length is only needed to load a whole sound, and means decoding it all
	stream->info.rate = mp3->sampleRate;
	stream->info.width = DR_SAMPLEWIDTH;
	stream->info.channels = mp3->channels;
	stream->info.samples = 0;
	stream->info.size = 0;
	stream->info.dataofs = 0;
	stream->ptr = mp3;

	return stream;
}

static void S_MP3_CodecCloseStream( snd_stream_t *stream )
{
	if( !stream )
		return;

	drmp3_uninit( stream->ptr );
	Z_Free( stream->ptr );
	S_CodecUtilClose( &stream );
}

static int S_MP3_CodecReadStream( snd_stream_t *stream, int bytes, void *buffer )
{
	int		frameSize;

	if( !stream || !buffer || bytes <= 0 )
		return 0;

	frameSize = stream->info.channels * DR_SAMPLEWIDTH;
	return drmp3_read_pcm_frames_s16( stream->ptr, bytes / frameSize, buffer ) * frameSize;
}

/*
=================
FLAC
=================
*/
static snd_stream_t *S_FLAC_CodecOpenStream( const char *filename )
{
	snd_stream_t	*stream;
	drflac			*flac;

	stream = S_CodecUtilOpen( filename, &flac_codec );
	if( !stream )
		return NULL;

	flac = drflac_open( S_DR_Read, S_FLAC_Seek, S_FLAC_Tell, stream, NULL );
	if( !flac || flac->channels < 1 || flac->channels > 2 )
	{
		if( flac )
			drflac_close( flac );
		S_CodecUtilClose( &stream );
		return NULL;
	}

	stream->info.rate = flac->sampleRate;
	stream->info.width = DR_SAMPLEWIDTH;
	stream->info.channels = flac->channels;
	stream->info.samples = flac->totalPCMFrameCount;	// 0 if the file doesn't say
	stream->info.size = stream->info.samples * stream->info.channels * DR_SAMPLEWIDTH;
	stream->info.dataofs = 0;
	stream->ptr = flac;

	return stream;
}

static void S_FLAC_CodecCloseStream( snd_stream_t *stream )
{
	if( !stream )
		return;

	drflac_close( stream->ptr );
	S_CodecUtilClose( &stream );
}

static int S_FLAC_CodecReadStream( snd_stream_t *stream, int bytes, void *buffer )
{
	int		frameSize;

	if( !stream || !buffer || bytes <= 0 )
		return 0;

	frameSize = stream->info.channels * DR_SAMPLEWIDTH;
	return drflac_read_pcm_frames_s16( stream->ptr, bytes / frameSize, buffer ) * frameSize;
}

/*
=================
Loading a whole sound at once, for sound effects
=================
*/
static void *S_DR_Load( snd_codec_t *codec, const char *filename, snd_info_t *info )
{
	snd_stream_t	*stream;
	byte			*buffer;
	int				frames, frameSize;

	stream = codec->open( filename );
	if( !stream )
		return NULL;

	frames = stream->info.samples;
	if( codec == &mp3_codec )
		frames = drmp3_get_pcm_frame_count( stream->ptr );

	if( frames <= 0 )
	{
		codec->close( stream );
		return NULL;
	}

	frameSize = stream->info.channels * DR_SAMPLEWIDTH;
	*info = stream->info;
	info->samples = frames;
	info->size = frames * frameSize;

	// freed by the caller
	buffer = Hunk_AllocateTempMemory( info->size );
	if( codec->read( stream, info->size, buffer ) <= 0 )
	{
		Hunk_FreeTempMemory( buffer );
		buffer = NULL;
	}

	codec->close( stream );
	return buffer;
}

static void *S_MP3_CodecLoad( const char *filename, snd_info_t *info )
{
	return S_DR_Load( &mp3_codec, filename, info );
}

static void *S_FLAC_CodecLoad( const char *filename, snd_info_t *info )
{
	return S_DR_Load( &flac_codec, filename, info );
}

snd_codec_t mp3_codec =
{
	"mp3",
	S_MP3_CodecLoad,
	S_MP3_CodecOpenStream,
	S_MP3_CodecReadStream,
	S_MP3_CodecCloseStream,
	NULL
};

snd_codec_t flac_codec =
{
	"flac",
	S_FLAC_CodecLoad,
	S_FLAC_CodecOpenStream,
	S_FLAC_CodecReadStream,
	S_FLAC_CodecCloseStream,
	NULL
};
