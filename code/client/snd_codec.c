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

static snd_codec_t *codecs;

// what the folders hold, listed once each until the sound system restarts
#define MAX_LOOSE_DIRS	128

typedef struct {
	char	dir[MAX_QPATH];
	char	**files;
	int		numFiles;
} looseDir_t;

static looseDir_t	looseDirs[MAX_LOOSE_DIRS];
static int			numLooseDirs;
static cvar_t		*s_userSounds;

/*
=================
S_CodecForExtension
=================
*/
static snd_codec_t *S_CodecForExtension( const char *ext )
{
	snd_codec_t *codec;

	for( codec = codecs; codec; codec = codec->next )
	{
		if( !Q_stricmp( ext, codec->ext ) )
			break;
	}

	return codec;
}

/*
=================
S_CodecFindLoose

Finds the user's own copy of a sound: a file outside of the pk3s with the same
name, in any format
=================
*/
static snd_codec_t *S_CodecFindLoose( const char *filename, char *found, int foundSize )
{
	looseDir_t	*dir, spare;
	snd_codec_t	*codec, *match = NULL;
	char		path[ MAX_QPATH ], name[ MAX_OSPATH ], wanted[ MAX_OSPATH ];
	char		*slash;
	int			i;

	Q_strncpyz( path, filename, sizeof( path ) );
	slash = strrchr( path, '/' );
	if( !slash )
		return NULL;
	*slash = '\0';
	COM_StripExtension( slash + 1, wanted, sizeof( wanted ) );

	for( i = 0; i < numLooseDirs; i++ )
	{
		if( !Q_stricmp( looseDirs[i].dir, path ) )
			break;
	}

	if( i < numLooseDirs )
		dir = &looseDirs[i];
	else
	{
		dir = numLooseDirs < MAX_LOOSE_DIRS ? &looseDirs[numLooseDirs++] : &spare;
		Q_strncpyz( dir->dir, path, sizeof( dir->dir ) );
		dir->files = FS_ListLooseFiles( path, &dir->numFiles );
	}

	for( i = 0; i < dir->numFiles; i++ )
	{
		codec = S_CodecForExtension( COM_GetExtension( dir->files[i] ) );
		if( !codec )
			continue;

		COM_StripExtension( dir->files[i], name, sizeof( name ) );
		if( Q_stricmp( name, wanted ) )
			continue;

		match = codec;
		Com_sprintf( found, foundSize, "%s/%s", path, dir->files[i] );

		// the same format as the game's is taken first
		if( !Q_stricmp( COM_GetExtension( filename ), codec->ext ) )
			break;
	}

	if( dir == &spare )
		FS_FreeFileList( spare.files );

	return match;
}

/*
=================
S_CodecGetSound

Opens/loads a sound, tries codec based on the sound's file extension
then tries all supported codecs.
=================
*/
static void *S_CodecGetSound(const char *filename, snd_info_t *info)
{
	snd_codec_t *codec;
	snd_codec_t *orgCodec = NULL;
	qboolean	orgNameFailed = qfalse;
	char		localName[ MAX_QPATH ];
	const char	*ext;
	char		altName[ MAX_QPATH ];
	void		*rtn = NULL;
	char		looseName[ MAX_OSPATH ];

	// a shuffled track of the user's is opened as it is: its name can be longer
	// than a game file's, and can also be one that a pk3 has
	if( !info && S_UserMusicIsTrack( filename ) )
	{
		codec = S_CodecForExtension( COM_GetExtension( filename ) );
		if( !codec )
			return NULL;

		FS_SetLooseOnly( qtrue );
		rtn = codec->open( filename );
		FS_SetLooseOnly( qfalse );
		return rtn;
	}

	if( s_userSounds && s_userSounds->integer )
	{
		codec = S_CodecFindLoose( filename, looseName, sizeof( looseName ) );
		if( codec )
		{
			FS_SetLooseOnly( qtrue );
			if( info )
				rtn = codec->load( looseName, info );
			else
				rtn = codec->open( looseName );
			FS_SetLooseOnly( qfalse );

			// a file that can't be played leaves the game's own
			if( rtn )
				return rtn;
		}
	}

	Q_strncpyz(localName, filename, MAX_QPATH);

	ext = COM_GetExtension(localName);

	if( *ext )
	{
		// Look for the correct loader and use it
		for( codec = codecs; codec; codec = codec->next )
		{
			if( !Q_stricmp( ext, codec->ext ) )
			{
				// Load
				if( info )
					rtn = codec->load(localName, info);
				else
					rtn = codec->open(localName);
				break;
			}
		}

		// A loader was found
		if( codec )
		{
			if( !rtn )
			{
				// Loader failed, most likely because the file isn't there;
				// try again without the extension
				orgNameFailed = qtrue;
				orgCodec = codec;
				COM_StripExtension( filename, localName, MAX_QPATH );
			}
			else
			{
				// Something loaded
				return rtn;
			}
		}
	}

	// Try and find a suitable match using all
	// the sound codecs supported
	for( codec = codecs; codec; codec = codec->next )
	{
		if( codec == orgCodec )
			continue;

		Com_sprintf( altName, sizeof (altName), "%s.%s", localName, codec->ext );

		// Load
		if( info )
			rtn = codec->load(altName, info);
		else
			rtn = codec->open(altName);

		if( rtn )
		{
			if( orgNameFailed )
			{
				Com_DPrintf(S_COLOR_YELLOW "WARNING: %s not present, using %s instead\n",
						filename, altName );
			}

			return rtn;
		}
	}

	Com_Printf(S_COLOR_YELLOW "WARNING: Failed to %s sound %s!\n", info ? "load" : "open", filename);

	return NULL;
}

/*
=================
S_CodecInit
=================
*/
void S_CodecInit()
{
	codecs = NULL;
	s_userSounds = Cvar_Get( "s_userSounds", "0", CVAR_ARCHIVE );
	s_userSounds->modified = qfalse;

// The last one registered is tried first, so what already worked still wins
	S_CodecRegister(&mp3_codec);
	S_CodecRegister(&flac_codec);

#ifdef USE_CODEC_OPUS
	S_CodecRegister(&opus_codec);
#endif

#ifdef USE_CODEC_VORBIS
	S_CodecRegister(&ogg_codec);
#endif

// Register wav codec last so that it is always tried first when a file extension was not found
	S_CodecRegister(&wav_codec);
}

/*
=================
S_CodecShutdown
=================
*/
void S_CodecShutdown()
{
	int i;

	for( i = 0; i < numLooseDirs; i++ )
		FS_FreeFileList( looseDirs[i].files );
	numLooseDirs = 0;

	codecs = NULL;
}

/*
=================
S_CodecRegister
=================
*/
void S_CodecRegister(snd_codec_t *codec)
{
	codec->next = codecs;
	codecs = codec;
}

/*
=================
S_CodecLoad
=================
*/
void *S_CodecLoad(const char *filename, snd_info_t *info)
{
	return S_CodecGetSound(filename, info);
}

/*
=================
S_CodecOpenStream
=================
*/
snd_stream_t *S_CodecOpenStream(const char *filename)
{
	return S_CodecGetSound(filename, NULL);
}

void S_CodecCloseStream(snd_stream_t *stream)
{
	stream->codec->close(stream);
}

int S_CodecReadStream(snd_stream_t *stream, int bytes, void *buffer)
{
	return stream->codec->read(stream, bytes, buffer);
}

//=======================================================================
// Util functions (used by codecs)

/*
=================
S_CodecUtilOpen
=================
*/
snd_stream_t *S_CodecUtilOpen(const char *filename, snd_codec_t *codec)
{
	snd_stream_t *stream;
	fileHandle_t hnd;
	int length;

	// Try to open the file
	length = FS_FOpenFileRead(filename, &hnd, qtrue);
	if(!hnd)
	{
		Com_DPrintf("Can't read sound file %s\n", filename);
		return NULL;
	}

	// Allocate a stream
	stream = Z_Malloc(sizeof(snd_stream_t));
	if(!stream)
	{
		FS_FCloseFile(hnd);
		return NULL;
	}

	// Copy over, return
	stream->codec = codec;
	stream->file = hnd;
	stream->length = length;
	return stream;
}

/*
=================
S_CodecUtilClose
=================
*/
void S_CodecUtilClose(snd_stream_t **stream)
{
	FS_FCloseFile((*stream)->file);
	Z_Free(*stream);
	*stream = NULL;
}
