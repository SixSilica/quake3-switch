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
#include "tr_local.h"
#include <setjmp.h>
#include <SDL_timer.h>

/*
=====================
R_PerformanceCounters
=====================
*/
void R_PerformanceCounters( void ) {
	if ( !r_speeds->integer ) {
		// clear the counters even if we aren't printing
		Com_Memset( &tr.pc, 0, sizeof( tr.pc ) );
		Com_Memset( &backEnd.pc, 0, sizeof( backEnd.pc ) );
		return;
	}

	if (r_speeds->integer == 1) {
		ri.Printf (PRINT_ALL, "%i/%i shaders/surfs %i leafs %i verts %i/%i tris %.2f mtex %.2f dc\n",
			backEnd.pc.c_shaders, backEnd.pc.c_surfaces, tr.pc.c_leafs, backEnd.pc.c_vertexes, 
			backEnd.pc.c_indexes/3, backEnd.pc.c_totalIndexes/3, 
			R_SumOfUsedImages()/(1000000.0f), backEnd.pc.c_overDraw / (float)(glConfig.vidWidth * glConfig.vidHeight) ); 
	} else if (r_speeds->integer == 2) {
		ri.Printf (PRINT_ALL, "(patch) %i sin %i sclip  %i sout %i bin %i bclip %i bout\n",
			tr.pc.c_sphere_cull_patch_in, tr.pc.c_sphere_cull_patch_clip, tr.pc.c_sphere_cull_patch_out, 
			tr.pc.c_box_cull_patch_in, tr.pc.c_box_cull_patch_clip, tr.pc.c_box_cull_patch_out );
		ri.Printf (PRINT_ALL, "(md3) %i sin %i sclip  %i sout %i bin %i bclip %i bout\n",
			tr.pc.c_sphere_cull_md3_in, tr.pc.c_sphere_cull_md3_clip, tr.pc.c_sphere_cull_md3_out, 
			tr.pc.c_box_cull_md3_in, tr.pc.c_box_cull_md3_clip, tr.pc.c_box_cull_md3_out );
	} else if (r_speeds->integer == 3) {
		ri.Printf (PRINT_ALL, "viewcluster: %i\n", tr.viewCluster );
	} else if (r_speeds->integer == 4) {
		if ( backEnd.pc.c_dlightVertexes ) {
			ri.Printf (PRINT_ALL, "dlight srf:%i  culled:%i  verts:%i  tris:%i\n", 
				tr.pc.c_dlightSurfaces, tr.pc.c_dlightSurfacesCulled,
				backEnd.pc.c_dlightVertexes, backEnd.pc.c_dlightIndexes / 3 );
		}
	} 
	else if (r_speeds->integer == 5 )
	{
		ri.Printf( PRINT_ALL, "zFar: %.0f\n", tr.viewParms.zFar );
	}
	else if (r_speeds->integer == 6 )
	{
		ri.Printf( PRINT_ALL, "flare adds:%i tests:%i renders:%i\n", 
			backEnd.pc.c_flareAdds, backEnd.pc.c_flareTests, backEnd.pc.c_flareRenders );
	}

	Com_Memset( &tr.pc, 0, sizeof( tr.pc ) );
	Com_Memset( &backEnd.pc, 0, sizeof( backEnd.pc ) );
}


/*
=============================================================================

THE RENDER THREAD

With r_smp a frame is drawn by another thread, on another CPU core, while this
one works on the next. What it draws from is the frame's own backEndData, and
things that only change here after waiting for it with R_WaitRenderThread. As
OpenGL answers to one thread at a time, anything here that uses it calls
R_SyncRenderThread first, which also takes OpenGL back.

=============================================================================
*/

typedef enum {
	JOB_DRAW,
	JOB_LETGO,		// give OpenGL up
	JOB_QUIT
} renderJob_t;

static struct {
	qboolean	running;		// there is a thread
	qboolean	broken;			// it can't be used here
	qboolean	busy;			// with a job
	qboolean	hasGL;			// OpenGL is the thread's at the moment
	renderJob_t	job;
	const void	*cmds;
	qboolean	failed;			// it couldn't get OpenGL
	int			(*jobClock)( void );
	int			jobMsec;

	// an error is raised, and text printed, by the main thread
	jmp_buf		bail;
	int			errorCode;
	qboolean	error;
	char		errorText[MAXPRINTMSG];
	char		printText[MAXPRINTMSG];
} smp;

// Only the main thread touches these. A job gets its own clock before
// dispatch, so disabling the overlay never races an outstanding draw.
static frameTiming_t timing;
static int (*frameClock)( void );

void RE_FrameTiming( frameTiming_t *out, int (*clockMsec)( void ) ) {
	*out = timing;
	Com_Memset( &timing, 0, sizeof( timing ) );
	frameClock = clockMsec;
}

static refimport_t	real;		// ri without the two below

static void QDECL R_Error( int code, const char *fmt, ... ) __attribute__ ((noreturn, format (printf, 2, 3)));
static void QDECL R_Error( int code, const char *fmt, ... ) {
	char	text[MAXPRINTMSG];
	va_list	args;

	va_start( args, fmt );
	Q_vsnprintf( text, sizeof( text ), fmt, args );
	va_end( args );

	if ( GLimp_OnRenderThread() ) {
		Q_strncpyz( smp.errorText, text, sizeof( smp.errorText ) );
		smp.errorCode = code;
		smp.error = qtrue;
		longjmp( smp.bail, 1 );
	}
	real.Error( code, "%s", text );
}

static void QDECL R_Printf( int level, const char *fmt, ... ) __attribute__ ((format (printf, 2, 3)));
static void QDECL R_Printf( int level, const char *fmt, ... ) {
	char	text[MAXPRINTMSG];
	va_list	args;

	va_start( args, fmt );
	Q_vsnprintf( text, sizeof( text ), fmt, args );
	va_end( args );

	if ( GLimp_OnRenderThread() ) {
		if ( level != PRINT_DEVELOPER ) {
			Q_strcat( smp.printText, sizeof( smp.printText ), text );
		}
		return;
	}
	real.Printf( level, "%s", text );
}

// this frame isn't drawn: the game only goes through the motions
static qboolean	hidden;

void R_HookImports( void ) {
	real = ri;
	ri.Error = R_Error;
	ri.Printf = R_Printf;
}

// runs in the thread
static void R_RenderThread( void ) {
	while ( 1 ) {
		GLimp_WaitForJob();

		if ( smp.job == JOB_DRAW ) {
			if ( !smp.hasGL ) {
				smp.hasGL = GLimp_TakeContext( qtrue );
			}
			if ( !smp.hasGL ) {
				smp.failed = qtrue;
			} else if ( !setjmp( smp.bail ) ) {
				unsigned start = smp.jobClock ? smp.jobClock() : 0;

				RB_ExecuteRenderCommands( smp.cmds );
				if ( smp.jobClock ) {
					smp.jobMsec = (unsigned)smp.jobClock() - start;
				}
			}
		} else if ( smp.hasGL ) {
			GLimp_TakeContext( qfalse );
			smp.hasGL = qfalse;
		}

		if ( smp.job == JOB_QUIT ) {
			return;
		}
		GLimp_JobDone();
	}
}

static void R_GiveJob( renderJob_t job ) {
	smp.job = job;
	smp.busy = job != JOB_QUIT;
	GLimp_GiveJob();
}

// Main thread only. Worker lifetime is independent of the test: it can
// already be idle after a load, an earlier slow frame or a split view.
static struct {
	int mode, completed;
	unsigned start, last, activeMsec;
	qboolean waiting, running, done, pending;
} warmup;

static void R_WarmupStatus( const char *state ) {
	char text[96], status[112];

	if ( warmup.completed ) {
		Com_sprintf( text, sizeof( text ), "%s (%i completed draw%s)", state, warmup.completed,
			warmup.completed == 1 ? "" : "s" );
	} else {
		Q_strncpyz( text, state, sizeof( text ) );
	}
	Com_sprintf( status, sizeof( status ), "mode %i: %s", warmup.mode, text );
	ri.Cvar_Set( "r_smpWarmupStatus", status );
	ri.Printf( PRINT_ALL, "SMP warmup %i: %s\n", warmup.mode, text );
}

// until it has drawn what it was given
void R_WaitRenderThread( void ) {
	unsigned start;

	if ( !smp.busy ) {
		return;
	}
	start = frameClock ? frameClock() : 0;
	GLimp_WaitForDone();
	smp.busy = qfalse;
	if ( frameClock ) {
		timing.waitMsec += (unsigned)frameClock() - start;
		// Also collect early waits (portals, readbacks, mode switches).
		if ( smp.job == JOB_DRAW && smp.jobClock && !smp.failed && !smp.error ) {
			timing.completed = qtrue;
			timing.workerMsec = smp.jobMsec;
		}
	}

	if ( warmup.pending ) {
		warmup.pending = qfalse;
		if ( smp.failed || smp.error ) {
			warmup.done = qtrue;
			warmup.running = qfalse;
			R_WarmupStatus( "draw failed" );
		} else {
			warmup.completed++;
			if ( warmup.mode == 1 ) {
				warmup.done = qtrue;
				warmup.running = qfalse;
				R_WarmupStatus( "finished" );
			}
		}
	}

	// The next frame may be single-threaded. Recover here, including
	// when a texture upload waits before the next EndFrame.
	if ( smp.failed ) {
		smp.failed = qfalse;
		smp.broken = qtrue;
		if ( !GLimp_TakeContext( qtrue ) ) {
			ri.Error( ERR_FATAL, "Couldn't recover the main OpenGL context" );
		}
		ri.Printf( PRINT_ALL, "The thread for drawing couldn't use OpenGL: going on without\n" );
	}
	if ( smp.printText[0] ) {
		ri.Printf( PRINT_ALL, "%s", smp.printText );
		smp.printText[0] = '\0';
	}
	if ( smp.error ) {
		smp.error = qfalse;
		ri.Error( smp.errorCode, "%s", smp.errorText );
	}
}

// ...and OpenGL is this thread's again
void R_SyncRenderThread( void ) {
	R_WaitRenderThread();

	if ( smp.hasGL ) {
		R_GiveJob( JOB_LETGO );
		R_WaitRenderThread();
		GLimp_TakeContext( qtrue );
	}
}

void R_StopRenderThread( void ) {
	smp.error = qfalse;
	R_SyncRenderThread();
	if ( smp.running ) {
		R_GiveJob( JOB_QUIT );
		GLimp_StopRenderThread();
		smp.running = qfalse;
	}
	smp.broken = qfalse;
	if ( warmup.mode ) {
		Com_Memset( &warmup, 0, sizeof( warmup ) );
		ri.Cvar_Set( "r_smpWarmupStatus", "idle" );
	}
}

/*
With a single view, drawing after the rest of the game is a little quicker to show what
the player did, so that is how it's done while it is fast enough. If a second goes by
under 57 fps, or under com_maxfps, the thread is used for 10 seconds, and for longer
each time that it turns out to be needed still.
*/
static qboolean R_FramesTooSlow( void ) {
	static struct {
		qboolean	threaded;
		int			last, until, keep;
		int			time, frames;		// added up
	} pace;
	const int	now = ri.Milliseconds();
	const int	took = now - pace.last;

	pace.last = now;
	if ( took < 0 || took > 500 ) {
		// it was loading
		Com_Memset( &pace, 0, sizeof( pace ) );
		pace.last = now;
		return qfalse;
	}
	if ( pace.threaded ) {
		if ( now < pace.until ) {
			return qtrue;
		}
		pace.threaded = qfalse;
		pace.time = pace.frames = 0;
	}

	pace.time += took;
	pace.frames++;
	if ( pace.time >= 1000 ) {
		const int	maxfps = ri.Cvar_VariableIntegerValue( "com_maxfps" );
		const float	wanted = maxfps > 0 ? MIN( maxfps * 0.95f, 57.0f ) : 57.0f;

		if ( pace.frames * 1000.0f / pace.time < wanted ) {
			pace.keep = pace.keep && now - pace.until < 5000 ? MIN( pace.keep * 2, 120000 ) : 10000;
			pace.until = now + pace.keep;
			pace.threaded = qtrue;
			ri.Printf( PRINT_DEVELOPER, "Drawing on another core for %i seconds\n", pace.keep / 1000 );
		}
		pace.time = pace.frames = 0;
	}
	return pace.threaded;
}

static void R_FinishWarmup( const char *state ) {
	// Account for the last job before publishing the final count.
	R_WaitRenderThread();
	if ( !warmup.done ) {
		warmup.running = qfalse;
		warmup.done = qtrue;
		R_WarmupStatus( state );
	}
}

// Mode 2 reproduces the ten-second automatic interval seen after pause.
// Wait for two seconds of eligible world frames, then request the worker
// independently of the slow-frame estimator. Never extend its timeout.
static qboolean R_WarmupFrame( qboolean eligible ) {
	const int mode = r_smpWarmup->integer == 2 ? 2 : !!r_smpWarmup->integer;
	unsigned now;

	if ( mode != warmup.mode ) {
		R_WaitRenderThread();
		Com_Memset( &warmup, 0, sizeof( warmup ) );
		warmup.mode = mode;
		R_WarmupStatus( mode ? "waiting for unpaced single view with r_smp 1" : "off" );
	}
	if ( !mode || warmup.done ) {
		return qfalse;
	}
	if ( smp.broken ) {
		warmup.running = qfalse;
		warmup.done = qtrue;
		R_WarmupStatus( "worker unavailable" );
		return qfalse;
	}
	if ( !eligible || ri.CL_FramesPaced() ) {
		warmup.waiting = qfalse;
		if ( warmup.running ) {
			R_FinishWarmup( "interrupted" );
		}
		return qfalse;
	}
	if ( mode != 2 ) {
		if ( smp.running ) {
			if ( !warmup.pending ) {
				warmup.done = qtrue;
				R_WarmupStatus( "worker already started" );
			}
			return qfalse;
		}
		warmup.running = qtrue;
		return qtrue;
	}

	now = SDL_GetTicks();
	if ( !warmup.running ) {
		if ( !warmup.waiting || now - warmup.last > 500 ) {
			warmup.waiting = qtrue;
			warmup.start = now;
		}
		warmup.last = now;
		if ( now - warmup.start < 2000 ) {
			return qfalse;
		}
		warmup.running = qtrue;
		warmup.start = now;
		R_WarmupStatus( "running" );
	} else {
		// A load or system overlay can block the next EndFrame. Use the
		// same gap threshold as the automatic renderer and bound retries.
		if ( now - warmup.start >= 30000 ) {
			R_FinishWarmup( "timed out" );
			return qfalse;
		}
		if ( now - warmup.last <= 500 ) {
			warmup.activeMsec += now - warmup.last;
		}
		warmup.last = now;
	}
	if ( warmup.activeMsec >= 10000 ) {
		R_FinishWarmup( "finished" );
		return qfalse;
	}
	return qtrue;
}

// whether the frame that is ready can be drawn by the thread
static qboolean R_UseRenderThread( void ) {
	qboolean use, test;
	const qboolean available = r_smp->integer && !smp.broken && !r_skipBackEnd->integer
		&& !hidden && tr.worldScenes > 0;
	const qboolean automatic = tr.worldScenes == 1 && r_smp->integer == 1;

	use = available && ( !automatic || R_FramesTooSlow() );
	if ( !use && !r_smpWarmup->integer && !warmup.mode ) {
		return qfalse;
	}
	// These need the rest of the game while drawing.
	if ( !available || tr.mainThreadFrame || r_showImages->integer || r_measureOverdraw->integer
		|| r_logFile->integer || r_anaglyphMode->integer || glConfig.stereoEnabled || GLimp_DisplayChanging() ) {
		if ( r_smpWarmup->integer || warmup.mode ) {
			R_WarmupFrame( qfalse );
		}
		return qfalse;
	}
	test = R_WarmupFrame( automatic );
	if ( smp.broken || ( !use && !test ) ) {
		return qfalse;
	}
	if ( !smp.running ) {
		if ( !GLimp_StartRenderThread( R_RenderThread ) ) {
			ri.Printf( PRINT_ALL, "No thread for drawing: going on without\n" );
			smp.broken = qtrue;
			return qfalse;
		}
		smp.running = qtrue;
	}
	return qtrue;
}

/*
====================
R_IssueRenderCommands
====================
*/
void R_IssueRenderCommands( qboolean runPerformanceCounters ) {
	renderCommandList_t	*cmdList;

	cmdList = &backEndData->commands;
	assert(cmdList);
	// add an end-of-list command
	*(int *)(cmdList->cmds + cmdList->used) = RC_END_OF_LIST;

	// clear it out, in case this is a sync and not a buffer flip
	cmdList->used = 0;

	if ( runPerformanceCounters ) {
		R_PerformanceCounters();
	}

	// actually start the commands going
	if ( !r_skipBackEnd->integer && !hidden ) {
		unsigned start = frameClock ? frameClock() : 0;

		RB_ExecuteRenderCommands( cmdList->cmds );
		if ( frameClock ) {
			timing.inlineMsec += (unsigned)frameClock() - start;
		}
	}
}


/*
====================
R_IssuePendingRenderCommands

Issue any pending commands and wait for them to complete.
====================
*/
void R_IssuePendingRenderCommands( void ) {
	if ( !tr.registered ) {
		return;
	}
	R_SyncRenderThread();
	R_IssueRenderCommands( qfalse );
}

/*
============
R_GetCommandBufferReserved

make sure there is enough command space
============
*/
void *R_GetCommandBufferReserved( int bytes, int reservedBytes ) {
	static int			lastWarning = -5000;
	renderCommandList_t	*cmdList;

	cmdList = &backEndData->commands;
	bytes = PAD(bytes, sizeof(void *));

	// always leave room for the end of list command
	if ( cmdList->used + bytes + sizeof( int ) + reservedBytes > MAX_RENDER_COMMANDS ) {
		if ( bytes > MAX_RENDER_COMMANDS - sizeof( int ) ) {
			ri.Error( ERR_FATAL, "R_GetCommandBuffer: bad size %i", bytes );
		}
		// if we run out of room, just start dropping commands
		// (saying so for each of them would take longer than drawing them)
		if ( ri.Milliseconds() - lastWarning > 5000 ) {
			lastWarning = ri.Milliseconds();
			ri.Printf( PRINT_WARNING, "Too much to draw in one frame\n" );
		}
		return NULL;
	}

	cmdList->used += bytes;

	return cmdList->cmds + cmdList->used - bytes;
}

/*
=============
R_GetCommandBuffer

returns NULL if there is not enough space for important commands
=============
*/
void *R_GetCommandBuffer( int bytes ) {
	return R_GetCommandBufferReserved( bytes, PAD( sizeof( swapBuffersCommand_t ), sizeof(void *) ) );
}


/*
=============
R_AddDrawSurfCmd

=============
*/
void	R_AddDrawSurfCmd( drawSurf_t *drawSurfs, int numDrawSurfs ) {
	drawSurfsCommand_t	*cmd;

	cmd = R_GetCommandBuffer( sizeof( *cmd ) );
	if ( !cmd ) {
		return;
	}
	cmd->commandId = RC_DRAW_SURFS;

	cmd->drawSurfs = drawSurfs;
	cmd->numDrawSurfs = numDrawSurfs;

	cmd->refdef = tr.refdef;
	cmd->viewParms = tr.viewParms;
}


qboolean RE_CopySplitView( int x, int y, int w, int h, int dx, int dy ) {
	splitViewCommand_t *cmd;

	if ( !tr.registered || !qglBlitFramebuffer || r_norefresh->integer || glConfig.stereoEnabled
		|| r_anaglyphMode->integer || !Q_stricmp( r_drawBuffer->string, "GL_FRONT" )
		|| w <= 0 || h <= 0 || x < 0 || y < 0 || dx < 0 || dy < 0
		|| x > glConfig.vidWidth - w || dx > glConfig.vidWidth - w
		|| y > glConfig.vidHeight - h || dy > glConfig.vidHeight - h
		|| ( abs( x - dx ) < w && abs( y - dy ) < h ) ) {
		return qfalse;
	}
	cmd = R_GetCommandBuffer( sizeof( *cmd ) );
	if ( !cmd ) return qfalse;
	cmd->commandId = RC_SPLIT_VIEW;
	cmd->x = x;
	cmd->y = glConfig.vidHeight - y - h;
	cmd->w = w;
	cmd->h = h;
	cmd->dx = dx;
	cmd->dy = glConfig.vidHeight - dy - h;
	return qtrue;
}

/*
=============
RE_SetColor

Passing NULL will set the color to white
=============
*/
void	RE_SetColor( const float *rgba ) {
	setColorCommand_t	*cmd;

  if ( !tr.registered ) {
    return;
  }
	cmd = R_GetCommandBuffer( sizeof( *cmd ) );
	if ( !cmd ) {
		return;
	}
	cmd->commandId = RC_SET_COLOR;
	if ( !rgba ) {
		static float colorWhite[4] = { 1, 1, 1, 1 };

		rgba = colorWhite;
	}

	cmd->color[0] = rgba[0];
	cmd->color[1] = rgba[1];
	cmd->color[2] = rgba[2];
	cmd->color[3] = rgba[3];
}


/*
=============
RE_StretchPic
=============
*/
void RE_StretchPic ( float x, float y, float w, float h, 
					  float s1, float t1, float s2, float t2, qhandle_t hShader ) {
	stretchPicCommand_t	*cmd;

  if (!tr.registered) {
    return;
  }
	cmd = R_GetCommandBuffer( sizeof( *cmd ) );
	if ( !cmd ) {
		return;
	}
	cmd->commandId = RC_STRETCH_PIC;
	cmd->shader = R_GetShaderByHandle( hShader );
	if ( cmd->shader->playsVideo ) {
		tr.mainThreadFrame = qtrue;
	}
	cmd->x = x;
	cmd->y = y;
	cmd->w = w;
	cmd->h = h;
	cmd->s1 = s1;
	cmd->t1 = t1;
	cmd->s2 = s2;
	cmd->t2 = t2;
}

#define MODE_RED_CYAN	1
#define MODE_RED_BLUE	2
#define MODE_RED_GREEN	3
#define MODE_GREEN_MAGENTA 4
#define MODE_MAX	MODE_GREEN_MAGENTA

void R_SetColorMode(GLboolean *rgba, stereoFrame_t stereoFrame, int colormode)
{
	rgba[0] = rgba[1] = rgba[2] = rgba[3] = GL_TRUE;
	
	if(colormode > MODE_MAX)
	{
		if(stereoFrame == STEREO_LEFT)
			stereoFrame = STEREO_RIGHT;
		else if(stereoFrame == STEREO_RIGHT)
			stereoFrame = STEREO_LEFT;
		
		colormode -= MODE_MAX;
	}
	
	if(colormode == MODE_GREEN_MAGENTA)
	{
		if(stereoFrame == STEREO_LEFT)
			rgba[0] = rgba[2] = GL_FALSE;
		else if(stereoFrame == STEREO_RIGHT)
			rgba[1] = GL_FALSE;
	}
	else
	{
		if(stereoFrame == STEREO_LEFT)
			rgba[1] = rgba[2] = GL_FALSE;
		else if(stereoFrame == STEREO_RIGHT)
		{
			rgba[0] = GL_FALSE;
		
			if(colormode == MODE_RED_BLUE)
				rgba[1] = GL_FALSE;
			else if(colormode == MODE_RED_GREEN)
				rgba[2] = GL_FALSE;
		}
	}
}


/*
====================
RE_BeginFrame

If running in stereo, RE_BeginFrame will be called twice
for each RE_EndFrame
====================
*/
void RE_BeginFrame( stereoFrame_t stereoFrame ) {
	drawBufferCommand_t	*cmd = NULL;
	colorMaskCommand_t *colcmd = NULL;

	if ( !tr.registered ) {
		return;
	}
	tr.frameCount++;
	tr.frameSceneNum = 0;
	if ( hidden != ri.CL_Hidden() ) {
		R_IssuePendingRenderCommands();
		hidden = !hidden;
	}

	//
	// do overdraw measurement
	//
	if ( r_measureOverdraw->integer )
	{
		if ( glConfig.stencilBits < 4 )
		{
			ri.Printf( PRINT_ALL, "Warning: not enough stencil bits to measure overdraw: %d\n", glConfig.stencilBits );
			ri.Cvar_Set( "r_measureOverdraw", "0" );
			r_measureOverdraw->modified = qfalse;
		}
		else if ( r_shadows->integer == 2 )
		{
			ri.Printf( PRINT_ALL, "Warning: stencil shadows and overdraw measurement are mutually exclusive\n" );
			ri.Cvar_Set( "r_measureOverdraw", "0" );
			r_measureOverdraw->modified = qfalse;
		}
		else
		{
			R_IssuePendingRenderCommands();
			qglEnable( GL_STENCIL_TEST );
			qglStencilMask( ~0U );
			qglClearStencil( 0U );
			qglStencilFunc( GL_ALWAYS, 0U, ~0U );
			qglStencilOp( GL_KEEP, GL_INCR, GL_INCR );
		}
		r_measureOverdraw->modified = qfalse;
	}
	else
	{
		// this is only reached if it was on and is now off
		if ( r_measureOverdraw->modified ) {
			R_IssuePendingRenderCommands();
			qglDisable( GL_STENCIL_TEST );
		}
		r_measureOverdraw->modified = qfalse;
	}

	//
	// texturemode stuff
	//
	if ( r_textureMode->modified ) {
		R_IssuePendingRenderCommands();
		GL_TextureMode( r_textureMode->string );
		r_textureMode->modified = qfalse;
	}

	//
	// gamma stuff
	//
	if ( r_gamma->modified ) {
		r_gamma->modified = qfalse;

		R_IssuePendingRenderCommands();
		R_SetColorMappings();
	}

	// check for errors
	if ( !r_ignoreGLErrors->integer )
	{
		int	err;

		R_IssuePendingRenderCommands();
		if ((err = qglGetError()) != GL_NO_ERROR)
			ri.Error(ERR_FATAL, "RE_BeginFrame() - glGetError() failed (0x%x)!", err);
	}

	if (glConfig.stereoEnabled) {
		if( !(cmd = R_GetCommandBuffer(sizeof(*cmd))) )
			return;
			
		cmd->commandId = RC_DRAW_BUFFER;
		
		if ( stereoFrame == STEREO_LEFT ) {
			cmd->buffer = (int)GL_BACK_LEFT;
		} else if ( stereoFrame == STEREO_RIGHT ) {
			cmd->buffer = (int)GL_BACK_RIGHT;
		} else {
			ri.Error( ERR_FATAL, "RE_BeginFrame: Stereo is enabled, but stereoFrame was %i", stereoFrame );
		}
	}
	else
	{
		if(r_anaglyphMode->integer)
		{
			if(r_anaglyphMode->modified)
			{
				// clear both, front and backbuffer.
				qglColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
				qglClearColor(0.0f, 0.0f, 0.0f, 1.0f);
				
				qglDrawBuffer(GL_FRONT);
				qglClear(GL_COLOR_BUFFER_BIT);
				qglDrawBuffer(GL_BACK);
				qglClear(GL_COLOR_BUFFER_BIT);
				
				r_anaglyphMode->modified = qfalse;
			}
			
			if(stereoFrame == STEREO_LEFT)
			{
				if( !(cmd = R_GetCommandBuffer(sizeof(*cmd))) )
					return;
				
				if( !(colcmd = R_GetCommandBuffer(sizeof(*colcmd))) )
					return;
			}
			else if(stereoFrame == STEREO_RIGHT)
			{
				clearDepthCommand_t *cldcmd;
				
				if( !(cldcmd = R_GetCommandBuffer(sizeof(*cldcmd))) )
					return;

				cldcmd->commandId = RC_CLEARDEPTH;

				if( !(colcmd = R_GetCommandBuffer(sizeof(*colcmd))) )
					return;
			}
			else
				ri.Error( ERR_FATAL, "RE_BeginFrame: Stereo is enabled, but stereoFrame was %i", stereoFrame );

			R_SetColorMode(colcmd->rgba, stereoFrame, r_anaglyphMode->integer);
			colcmd->commandId = RC_COLORMASK;
		}
		else
		{
			if(stereoFrame != STEREO_CENTER)
				ri.Error( ERR_FATAL, "RE_BeginFrame: Stereo is disabled, but stereoFrame was %i", stereoFrame );

			if( !(cmd = R_GetCommandBuffer(sizeof(*cmd))) )
				return;
		}

		if(cmd)
		{
			cmd->commandId = RC_DRAW_BUFFER;

			if(r_anaglyphMode->modified)
			{
				qglColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
				r_anaglyphMode->modified = qfalse;
			}

			if (!Q_stricmp(r_drawBuffer->string, "GL_FRONT"))
				cmd->buffer = (int)GL_FRONT;
			else
				cmd->buffer = (int)GL_BACK;
		}
	}
	
	tr.refdef.stereoFrame = stereoFrame;
}


/*
=============
RE_EndFrame

Returns the number of msec spent in the back end
=============
*/
void RE_EndFrame( int *frontEndMsec, int *backEndMsec ) {
	swapBuffersCommand_t	*cmd;
	int						backEndTime;

	if ( !tr.registered ) {
		return;
	}
	cmd = R_GetCommandBufferReserved( sizeof( *cmd ), 0 );
	if ( !cmd ) {
		return;
	}
	cmd->commandId = RC_SWAP_BUFFERS;
	cmd->paced = ri.CL_FramesPaced();
	cmd->trace = r_swapTrace->integer;
#ifdef __SWITCH__	// display brightness
	cmd->gain = tr.frameGain;
#endif

	if ( R_UseRenderThread() ) {
		renderCommandList_t	*cmdList = &backEndData->commands;

		// it may still be on the last frame
		R_WaitRenderThread();
		backEndTime = backEnd.pc.msec;
		R_PerformanceCounters();

		if ( !smp.broken ) {
			if ( !smp.hasGL ) {
				GLimp_TakeContext( qfalse );
			}
			*(int *)(cmdList->cmds + cmdList->used) = RC_END_OF_LIST;
			smp.cmds = cmdList->cmds;
			warmup.pending = warmup.running;
			smp.jobClock = frameClock;
			timing.threaded = qtrue;
			R_GiveJob( JOB_DRAW );
		} else {
			R_IssueRenderCommands( qfalse );
		}
	} else {
		R_SyncRenderThread();
		R_IssueRenderCommands( qtrue );
		backEndTime = backEnd.pc.msec;
		backEnd.pc.msec = 0;
	}

	timing.submitted = !hidden && !r_skipBackEnd->integer;
	backEndData = backEndBuffers[ backEndData == backEndBuffers[0] ];
	R_InitNextFrame();
	tr.worldScenes = 0;
	tr.mainThreadFrame = qfalse;

	if ( frontEndMsec ) {
		*frontEndMsec = tr.frontEndMsec;
	}
	tr.frontEndMsec = 0;
	if ( backEndMsec ) {
		*backEndMsec = backEndTime;
	}
}

/*
=============
RE_TakeVideoFrame
=============
*/
void RE_TakeVideoFrame( int width, int height,
		byte *captureBuffer, byte *encodeBuffer, qboolean motionJpeg )
{
	videoFrameCommand_t	*cmd;

	if( !tr.registered ) {
		return;
	}

	cmd = R_GetCommandBuffer( sizeof( *cmd ) );
	if( !cmd ) {
		return;
	}

	cmd->commandId = RC_VIDEOFRAME;
	tr.mainThreadFrame = qtrue;

	cmd->width = width;
	cmd->height = height;
	cmd->captureBuffer = captureBuffer;
	cmd->encodeBuffer = encodeBuffer;
	cmd->motionJpeg = motionJpeg;
}
