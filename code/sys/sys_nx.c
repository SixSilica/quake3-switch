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

#include "../qcommon/q_shared.h"
#include "../qcommon/qcommon.h"
#include "sys_local.h"
#include "../qcommon/vm_local.h"

#include <switch.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <errno.h>
#include <stdio.h>
#include <dirent.h>
#include <unistd.h>
#include <sys/time.h>
#include <pwd.h>
#include <libgen.h>
#include <fcntl.h>
#include <sys/wait.h>
#ifdef USE_CURL
#include <curl/curl.h>
#endif

qboolean stdinIsATTY;

// Used to determine where to store user-specific files
static char homePath[ MAX_OSPATH ] = { 0 };

// Used to store the Steam Quake 3 installation path
static char steamPath[ MAX_OSPATH ] = { 0 };

// Used to store the GOG Quake 3 installation path
static char gogPath[ MAX_OSPATH ] = { 0 };

/*
==================
Sys_FullMemory

The Album gives an app only a few hundred MB. Holding R while opening a game
gives it nearly all of the Switch's memory.
==================
*/
qboolean Sys_FullMemory( void )
{
	const AppletType type = appletGetAppletType( );

	return type == AppletType_Application || type == AppletType_SystemApplication;
}

/*
==================
Sys_DefaultHomePath
==================
*/
char *Sys_DefaultHomePath(void)
{
	return homePath;
}

/*
================
Sys_SteamPath
================
*/
char *Sys_SteamPath( void )
{
	return steamPath;
}

/*
================
Sys_GogPath
================
*/
char *Sys_GogPath( void )
{
	return gogPath;
}

/*
================
Sys_Milliseconds
================
*/
/* base time in seconds, that's our origin
   timeval:tv_sec is an int:
   assuming this wraps every 0x7fffffff - ~68 years since the Epoch (1970) - we're safe till 2038 */
unsigned long sys_timeBase = 0;
/* current time in ms, using sys_timeBase as origin
   NOTE: sys_timeBase*1000 + curtime -> ms since the Epoch
     0x7fffffff ms - ~24 days
   although timeval:tv_usec is an int, I'm not sure wether it is actually used as an unsigned int
     (which would affect the wrap period) */
int Sys_Milliseconds (void)
{
	struct timeval tp;

	gettimeofday(&tp, NULL);

	if (!sys_timeBase)
	{
		sys_timeBase = tp.tv_sec;
		return tp.tv_usec/1000;
	}

	// (the render thread asks too)
	return (tp.tv_sec - sys_timeBase)*1000 + tp.tv_usec/1000;
}

/*
==================
Sys_RandomBytes
==================
*/
qboolean Sys_RandomBytes( byte *string, int len )
{
	FILE *fp;

	fp = fopen( "/dev/urandom", "r" );
	if( !fp )
		return qfalse;

	setvbuf( fp, NULL, _IONBF, 0 ); // don't buffer reads from /dev/urandom

	if( fread( string, sizeof( byte ), len, fp ) != len )
	{
		fclose( fp );
		return qfalse;
	}

	fclose( fp );
	return qtrue;
}

/*
==================
Sys_GetCurrentUser
==================
*/
char *Sys_GetCurrentUser( void )
{
	return "player";
}

#define MEM_THRESHOLD 96*1024*1024

/*
=================
Sys_LocalAddress

The Switch's address on the local network in network byte order, or 0
=================
*/
unsigned int Sys_LocalAddress( void )
{
	u32 address = 0;

	if( R_SUCCEEDED( nifmInitialize( NifmServiceType_User ) ) )
	{
		if( R_FAILED( nifmGetCurrentIpAddress( &address ) ) )
			address = 0;
		nifmExit();
	}
	return address;
}

/*
==================
Sys_LowPhysicalMemory

TODO
==================
*/
qboolean Sys_LowPhysicalMemory( void )
{
	return qfalse;
}

/*
==============
Sys_Basename
==============
*/
const char *Sys_Basename( char *path )
{
	static char base[ MAX_OSPATH ] = { 0 };
	int length;

	length = strlen( path ) - 1;

	// Skip trailing slashes
	while( length > 0 && path[ length ] == '\\' )
		length--;

	while( length > 0 && path[ length - 1 ] != '\\' )
		length--;

	Q_strncpyz( base, &path[ length ], sizeof( base ) );

	length = strlen( base ) - 1;

	// Strip trailing slashes
	while( length > 0 && base[ length ] == '\\' )
    base[ length-- ] = '\0';

	return base;
}

/*
==============
Sys_Dirname
==============
*/
const char *Sys_Dirname( char *path )
{
	static char dir[ MAX_OSPATH ] = { 0 };
	int length;

	Q_strncpyz( dir, path, sizeof( dir ) );
	length = strlen( dir ) - 1;

	while( length > 0 && dir[ length ] != '\\' )
		length--;

	dir[ length ] = '\0';

	return dir;
}

/*
==============
Sys_FOpen
==============
*/
FILE *Sys_FOpen( const char *ospath, const char *mode ) {
	struct stat buf;

	// check if path exists and is a directory
	if ( !stat( ospath, &buf ) && S_ISDIR( buf.st_mode ) )
		return NULL;

	return fopen( ospath, mode );
}

/*
==================
Sys_Mkdir
==================
*/
qboolean Sys_Mkdir( const char *path )
{
	int result = mkdir( path, 0750 );

	if( result != 0 )
		return errno == EEXIST;

	return qtrue;
}

/*
==================
Sys_Mkfifo
==================
*/
FILE *Sys_Mkfifo( const char *ospath )
{
	FILE	*fifo;
	int	result;
	int	fn;
	struct	stat buf;

	// if file already exists AND is a pipefile, remove it
	if( !stat( ospath, &buf ) && S_ISFIFO( buf.st_mode ) )
		FS_Remove( ospath );

	result = -1; // mkfifo( ospath, 0600 );
	if( result != 0 )
		return NULL;

	fifo = fopen( ospath, "w+" );
	if( fifo )
	{
		fn = fileno( fifo );
		fcntl( fn, F_SETFL, O_NONBLOCK );
	}

	return fifo;
}

/*
==================
Sys_Cwd
==================
*/
char *Sys_Cwd( void )
{
	static char cwd[MAX_OSPATH];

	char *result = getcwd( cwd, sizeof( cwd ) - 1 );
	if( result != cwd )
		return NULL;

	cwd[MAX_OSPATH-1] = 0;

	return cwd;
}

/*
==============================================================

DIRECTORY SCANNING

==============================================================
*/

#define MAX_FOUND_FILES 0x1000

/*
==================
Sys_ListFilteredFiles
==================
*/
void Sys_ListFilteredFiles( const char *basedir, char *subdirs, char *filter, char **list, int *numfiles )
{
	char          search[MAX_OSPATH], newsubdirs[MAX_OSPATH];
	char          filename[MAX_OSPATH];
	DIR           *fdir;
	struct dirent *d;
	struct stat   st;

	if ( *numfiles >= MAX_FOUND_FILES - 1 ) {
		return;
	}

	if (strlen(subdirs)) {
		Com_sprintf( search, sizeof(search), "%s/%s", basedir, subdirs );
	}
	else {
		Com_sprintf( search, sizeof(search), "%s", basedir );
	}

	if ((fdir = opendir(search)) == NULL) {
		return;
	}

	while ((d = readdir(fdir)) != NULL) {
		Com_sprintf(filename, sizeof(filename), "%s/%s", search, d->d_name);
		if (stat(filename, &st) == -1)
			continue;

		if (st.st_mode & S_IFDIR) {
			if (Q_stricmp(d->d_name, ".") && Q_stricmp(d->d_name, "..")) {
				if (strlen(subdirs)) {
					Com_sprintf( newsubdirs, sizeof(newsubdirs), "%s/%s", subdirs, d->d_name);
				}
				else {
					Com_sprintf( newsubdirs, sizeof(newsubdirs), "%s", d->d_name);
				}
				Sys_ListFilteredFiles( basedir, newsubdirs, filter, list, numfiles );
			}
		}
		if ( *numfiles >= MAX_FOUND_FILES - 1 ) {
			break;
		}
		Com_sprintf( filename, sizeof(filename), "%s/%s", subdirs, d->d_name );
		if (!Com_FilterPath( filter, filename, qfalse ))
			continue;
		list[ *numfiles ] = CopyString( filename );
		(*numfiles)++;
	}

	closedir(fdir);
}

/*
==================
Sys_ListFiles
==================
*/
char **Sys_ListFiles( const char *directory, const char *extension, char *filter, int *numfiles, qboolean wantsubs )
{
	struct dirent *d;
	DIR           *fdir;
	qboolean      dironly = wantsubs;
	char          search[MAX_OSPATH];
	int           nfiles;
	char          **listCopy;
	char          *list[MAX_FOUND_FILES];
	int           i;
	struct stat   st;

	int           extLen;

	if (filter) {

		nfiles = 0;
		Sys_ListFilteredFiles( directory, "", filter, list, &nfiles );

		list[ nfiles ] = NULL;
		*numfiles = nfiles;

		if (!nfiles)
			return NULL;

		listCopy = Z_Malloc( ( nfiles + 1 ) * sizeof( *listCopy ) );
		for ( i = 0 ; i < nfiles ; i++ ) {
			listCopy[i] = list[i];
		}
		listCopy[i] = NULL;

		return listCopy;
	}

	if ( !extension)
		extension = "";

	if ( extension[0] == '/' && extension[1] == 0 ) {
		extension = "";
		dironly = qtrue;
	}

	extLen = strlen( extension );

	// search
	nfiles = 0;

	if ((fdir = opendir(directory)) == NULL) {
		*numfiles = 0;
		return NULL;
	}

	while ((d = readdir(fdir)) != NULL) {
		Com_sprintf(search, sizeof(search), "%s/%s", directory, d->d_name);
		if (stat(search, &st) == -1)
			continue;
		if ((dironly && !(st.st_mode & S_IFDIR)) ||
			(!dironly && (st.st_mode & S_IFDIR)))
			continue;

		if (*extension) {
			if ( strlen( d->d_name ) < extLen ||
				Q_stricmp(
					d->d_name + strlen( d->d_name ) - extLen,
					extension ) ) {
				continue; // didn't match
			}
		}

		if ( nfiles == MAX_FOUND_FILES - 1 )
			break;
		list[ nfiles ] = CopyString( d->d_name );
		nfiles++;
	}

	list[ nfiles ] = NULL;

	closedir(fdir);

	// return a copy of the list
	*numfiles = nfiles;

	if ( !nfiles ) {
		return NULL;
	}

	listCopy = Z_Malloc( ( nfiles + 1 ) * sizeof( *listCopy ) );
	for ( i = 0 ; i < nfiles ; i++ ) {
		listCopy[i] = list[i];
	}
	listCopy[i] = NULL;

	return listCopy;
}

/*
==================
Sys_FreeFileList
==================
*/
void Sys_FreeFileList( char **list )
{
	int i;

	if ( !list ) {
		return;
	}

	for ( i = 0 ; list[i] ; i++ ) {
		Z_Free( list[i] );
	}

	Z_Free( list );
}

/*
==================
Sys_Sleep

Block execution for msec or until input is received.
==================
*/
void Sys_Sleep( int msec )
{
	if( msec == 0 )
		return;

	if( msec < 0 )
		msec = 10;

	usleep( msec * 1000 );
}

/*
==============
Sys_ErrorDialog

Display an error message
==============
*/
void Sys_ErrorDialog( const char *error )
{
	char buffer[ 1024 ];
	unsigned int size;
	FILE *f = NULL;
	const char *ospath = "./crashlog.txt";

	Sys_Print( va( "%s\n", error ) );

	// We might be crashing because we maxed out the Quake MAX_FILE_HANDLES,
	// which will come through here, so we don't want to recurse forever by
	// calling FS_FOpenFileWrite()...use the Unix system APIs instead.
	f = fopen( ospath, "w" );
	if( f == NULL )
	{
		Com_Printf( "ERROR: couldn't open %s\n", ospath );
		return;
	}

	// We're crashing, so we don't care much if write() or close() fails.
	while( ( size = CON_LogRead( buffer, sizeof( buffer ) ) ) > 0 ) {
		if( fwrite( buffer, size, 1, f ) < 1 ) {
			Com_Printf( "ERROR: couldn't fully write to %s\n", ospath );
			break;
		}
	}

	fclose( f );
}

/*
==============
Sys_GLimpSafeInit

Unix specific "safe" GL implementation initialisation
==============
*/
void Sys_GLimpSafeInit( void )
{
	// NOP
}

/*
==============
Sys_GLimpInit

Unix specific GL implementation initialisation
==============
*/
void Sys_GLimpInit( void )
{
	// NOP
}

void Sys_SetFloatEnv(void)
{
	// NOP
}

/*
==============
Sys_MoveToOwnCore, Sys_MoveBack

New threads, such as the one mixing sound, start on the same CPU core as this
one while two others do nothing. Moving the game to one of those leaves this
core to them.
==============
*/
static int firstCore = -1;
static u64 firstCores;

static void Sys_MoveToOwnCore( void )
{
	u64 allowed = 0;
	s32 ideal;
	int core;
	const int now = svcGetCurrentProcessorNumber( );

	if ( R_FAILED( svcGetThreadCoreMask( &ideal, &firstCores, CUR_THREAD_HANDLE ) )
		|| R_FAILED( svcGetInfo( &allowed, InfoType_CoreMask, CUR_PROCESS_HANDLE, 0 ) ) ) {
		return;
	}

	// core 3 is the system's
	for ( core = 0; core < 3; core++ ) {
		if ( core != now && ( allowed & BIT( core ) )
			&& R_SUCCEEDED( svcSetThreadCoreMask( CUR_THREAD_HANDLE, core, BIT( core ) ) ) ) {
			firstCore = now;
			return;
		}
	}
}

// the homebrew menu carries on in this thread
static void Sys_MoveBack( void )
{
	if ( firstCore >= 0 ) {
		svcSetThreadCoreMask( CUR_THREAD_HANDLE, firstCore, firstCores );
		firstCore = -1;
	}
}

/*
==============
Sys_WaitForScreen

Waits for the screen to be updated. If it already was since the last time, as
after a slow frame, this doesn't wait at all
==============
*/
static ViDisplay screen;
static Event screenUpdated;
static int screenState = 0;		// 1 = there to wait for, -1 = not

void Sys_WaitForScreen( void )
{
	static u64 last = 0;
	static int missed = 0;
	const u64 frame = 1000000000ull / 60;
	u64 now;

	if ( !screenState ) {
		screenState = ( R_SUCCEEDED( viOpenDefaultDisplay( &screen ) )
			&& R_SUCCEEDED( viGetDisplayVsyncEvent( &screen, &screenUpdated ) ) ) ? 1 : -1;
	}
	if ( screenState > 0 ) {
		if ( R_SUCCEEDED( eventWait( &screenUpdated, 3 * frame ) ) ) {
			missed = 0;
			return;
		}
		// (one can be missed when the Switch goes to sleep)
		if ( ++missed > 3 ) {
			eventClose( &screenUpdated );
			screenState = -1;
		}
	}

	// 60 a second by the clock is the next best
	now = armTicksToNs( armGetSystemTick( ) );
	if ( now - last < frame ) {
		svcSleepThread( last + frame - now );
		last += frame;
	} else {
		last = now;
	}
}

/*
==============
Sys_InBackground

Whether the HOME menu or the keyboard is in front, while the game runs behind it.
Otherwise the system stops the game then, and there is nothing to ask
==============
*/
static qboolean keepRunning = qfalse;

away_t Sys_InBackground( void )
{
	const AppletFocusState focus = appletGetFocusState( );

	if ( !keepRunning || focus == AppletFocusState_InFocus ) {
		return AWAY_NOT;
	}
	return focus == AppletFocusState_Background ? AWAY_HOME : AWAY_KEYBOARD;
}

/*
==============
Sys_StopInBackground

Before every frame: tells the system whether to stop the game behind the HOME menu.
qtrue if there is no frame to be had now
==============
*/
qboolean Sys_StopInBackground( void )
{
	static Result failed = 0;
	const qboolean wanted = CL_KeepRunning( );

	// (behind something, the system wouldn't say when that is over)
	if ( Sys_InBackground( ) == AWAY_NOT ) {
		if ( wanted != keepRunning && R_SUCCEEDED( failed ) ) {
			failed = appletSetFocusHandlingMode( wanted ? AppletFocusHandlingMode_NoSuspend
				: AppletFocusHandlingMode_SuspendHomeSleep );
			if ( R_SUCCEEDED( failed ) ) {
				keepRunning = wanted;
			} else {
				// opened from the album, for one
				Com_DPrintf( "Can't run behind the HOME menu (0x%x)\n", failed );
			}
		}
		return qfalse;
	}

	// the others have left: wait for the player, as when it is stopped
	if ( !wanted && Sys_InBackground( ) == AWAY_HOME ) {
		svcSleepThread( 50000000 );
		return qtrue;
	}
	return qfalse;
}

/*
==============
Sys_PlatformInit

Unix specific initialisation
==============
*/
void Sys_PlatformInit( void )
{
	Sys_MoveToOwnCore( );
	appletLockExit( );
	socketInitializeDefault();
#ifdef USE_CURL
	// done here so that Sys_PlatformExit can undo it
	curl_global_init( CURL_GLOBAL_DEFAULT );
#endif
#ifdef NXLINK_DEBUG
	nxlinkStdio();
#endif

	stdinIsATTY = qfalse;
}

/*
==============
Sys_PlatformExit

Unix specific deinitialisation
==============
*/
void Sys_PlatformExit( void )
{
#ifdef USE_CURL
	// curl holds the system's SSL service open after its first use, and
	// leaving that open crashes the Switch on exit
	curl_global_cleanup();
#endif
#ifndef NO_VM_COMPILED
	VM_FreeAllCode( );
#endif
	if ( screenState > 0 ) {
		eventClose( &screenUpdated );
		screenState = 0;
	}
	socketExit();
	appletUnlockExit( );
	Sys_MoveBack( );
}

/*
==============
Sys_SetEnv

set/unset environment variables (empty value removes it)
==============
*/

void Sys_SetEnv(const char *name, const char *value)
{
	if(value && *value)
		setenv(name, value, 1);
	else
		unsetenv(name);
}

/*
==============
Sys_PID
==============
*/
int Sys_PID( void )
{
	return 1;
}

/*
==============
Sys_PIDIsRunning
==============
*/
qboolean Sys_PIDIsRunning( int pid )
{
	return qtrue;
}

/*
=================
Sys_DllExtension

Check if filename should be allowed to be loaded as a DLL.
=================
*/
qboolean Sys_DllExtension( const char *name ) {
	return qfalse;
}
