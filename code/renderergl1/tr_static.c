/*
===========================================================================
The parts of a map that don't move, joined and kept in the graphics chip's memory.

A detailed map can have ten thousand tiny surfaces in view. Going through them one by
one, and sending every vertex again each frame, took much longer than drawing them.

When a map loads, surfaces with the same shader that can be seen from the same places
are joined, and their vertexes are given to OpenGL once. After that a frame only has to
say which parts to draw. What needs its vertexes changed all the time (turbulent water,
deforms, reflections), or is in fog, is still drawn from the original surfaces, and so
is anything lit by a dynamic light. Marks and shadows are cut from the original surfaces.

This program is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free Software
Foundation; either version 2 of the License, or (at your option) any later
version.
===========================================================================
*/

#include "tr_local.h"

#define CHUNK_VERTS		2048
#define CHUNK_INDEXES	8192

typedef struct {
	msurface_t	*surf;
	unsigned	places;			// a hash of the clusters it is in
	int			firstLeaf;
	int			numPlaces;
} joinSurf_t;

GLuint	r_staticVerts, r_staticIndexes;		// OpenGL's buffers, 0 if there are none

void R_FreeStaticWorld( void ) {
	if ( r_staticVerts ) {
		qglDeleteBuffersARB( 1, &r_staticVerts );
		qglDeleteBuffersARB( 1, &r_staticIndexes );
	}
	r_staticVerts = r_staticIndexes = 0;
}

static qboolean R_CanJoin( const msurface_t *surf ) {
	const shader_t	*shader = surf->shader;

	return ( *surf->data == SF_FACE || *surf->data == SF_TRIANGLES ) && !shader->isSky
		&& shader->sort > SS_ENVIRONMENT && !shader->playsVideo && !shader->numDeforms;
}

static int QDECL R_CompareJoins( const void *a, const void *b ) {
	const joinSurf_t	*ja = a, *jb = b;
	const msurface_t	*sa = ja->surf, *sb = jb->surf;

	if ( sa->shader != sb->shader ) {
		return sa->shader->index < sb->shader->index ? -1 : 1;
	}
	if ( sa->fogIndex != sb->fogIndex ) {
		return sa->fogIndex - sb->fogIndex;
	}
	// near each other in the buffer if they are in the map
	if ( ja->firstLeaf != jb->firstLeaf ) {
		return ja->firstLeaf - jb->firstLeaf;
	}
	if ( ja->places != jb->places ) {
		return ja->places < jb->places ? -1 : 1;
	}
	return sa < sb ? -1 : sa > sb;
}

static qboolean R_Joined( const joinSurf_t *a, const joinSurf_t *b ) {
	return a->surf->shader == b->surf->shader && a->surf->fogIndex == b->surf->fogIndex
		&& a->firstLeaf == b->firstLeaf && a->places == b->places && a->numPlaces == b->numPlaces;
}

static void R_CountSurface( const msurface_t *surf, int *verts, int *indexes ) {
	if ( *surf->data == SF_FACE ) {
		*verts += ( (srfSurfaceFace_t *)surf->data )->numPoints;
		*indexes += ( (srfSurfaceFace_t *)surf->data )->numIndices;
	} else {
		*verts += ( (srfTriangles_t *)surf->data )->numVerts;
		*indexes += ( (srfTriangles_t *)surf->data )->numIndexes;
	}
}

/*
=================
What goes to OpenGL, a piece at a time
=================
*/
static struct {
	staticVert_t	verts[CHUNK_VERTS];
	glIndex_t		indexes[CHUNK_INDEXES];
	int				numVerts, numIndexes;		// in these
	int				sentVerts, sentIndexes;
} chunk;

static void R_SendVerts( void ) {
	qglBufferSubDataARB( GL_ARRAY_BUFFER, chunk.sentVerts * sizeof( chunk.verts[0] ),
		chunk.numVerts * sizeof( chunk.verts[0] ), chunk.verts );
	chunk.sentVerts += chunk.numVerts;
	chunk.numVerts = 0;
}

static void R_SendIndexes( void ) {
	qglBufferSubDataARB( GL_ELEMENT_ARRAY_BUFFER, chunk.sentIndexes * sizeof( chunk.indexes[0] ),
		chunk.numIndexes * sizeof( chunk.indexes[0] ), chunk.indexes );
	chunk.sentIndexes += chunk.numIndexes;
	chunk.numIndexes = 0;
}

static void R_AddStaticVert( const float *xyz, const float *st, const float *lightmap, const byte *color,
	srfStatic_t *group ) {
	staticVert_t	*v;
	int				i;

	if ( chunk.numVerts == CHUNK_VERTS ) {
		R_SendVerts();
	}
	v = &chunk.verts[chunk.numVerts++];
	VectorCopy( xyz, v->xyz );
	v->st[0] = st[0];
	v->st[1] = st[1];
	v->lightmap[0] = lightmap[0];
	v->lightmap[1] = lightmap[1];
	for ( i = 0; i < 4; i++ ) {
		v->colors[STATIC_EXACT][i] = v->colors[STATIC_EXACT_SOLID][i] = color[i];
		// as ComputeColors has it
		v->colors[STATIC_VERTEX][i] = v->colors[STATIC_VERTEX_SOLID][i] =
			i < 3 && tr.identityLight != 1 ? color[i] * tr.identityLight : color[i];
	}
	v->colors[STATIC_EXACT_SOLID][3] = v->colors[STATIC_VERTEX_SOLID][3] = 255;
	AddPointToBounds( xyz, group->bounds[0], group->bounds[1] );
}

static void R_AddStaticIndexes( const int *indexes, int count, int firstVert ) {
	int		i;

	for ( i = 0; i < count; i++ ) {
		if ( chunk.numIndexes == CHUNK_INDEXES ) {
			R_SendIndexes();
		}
		chunk.indexes[chunk.numIndexes++] = firstVert + indexes[i];
	}
}

static void R_AddStaticSurface( const msurface_t *surf, srfStatic_t *group ) {
	const int	firstVert = chunk.sentVerts + chunk.numVerts;
	int			i;

	if ( *surf->data == SF_FACE ) {
		const srfSurfaceFace_t	*face = (srfSurfaceFace_t *)surf->data;

		for ( i = 0; i < face->numPoints; i++ ) {
			const float	*p = face->points[i];

			R_AddStaticVert( p, p + 3, p + 5, (const byte *)( p + 7 ), group );
		}
		R_AddStaticIndexes( (const int *)( (const byte *)face + face->ofsIndices ), face->numIndices, firstVert );
	} else {
		const srfTriangles_t	*tri = (srfTriangles_t *)surf->data;

		for ( i = 0; i < tri->numVerts; i++ ) {
			const drawVert_t	*p = &tri->verts[i];

			R_AddStaticVert( p->xyz, p->st, p->lightmap, p->color, group );
		}
		R_AddStaticIndexes( tri->indexes, tri->numIndexes, firstVert );
	}
}

/*
=================
R_BuildStaticWorld

After everything else of the map has been loaded
=================
*/
void R_BuildStaticWorld( world_t *world ) {
	const bmodel_t	*map = &world->bmodels[0];
	const int		first = map->firstSurface - world->surfaces;
	joinSurf_t		*joins;
	int				*groupOf;			// for each surface of the map, 1 + the number of its group
	msurface_t		*groups, **members, **lists;
	srfStatic_t		*data;
	int				numJoins = 0, numGroups = 0, numVerts = 0, numIndexes = 0, numLists = 0;
	int				i, j, k, size;
	GLint			ok = 0;

	R_FreeStaticWorld();
	if ( !r_staticWorld->integer || !qglGenBuffersARB || map->numSurfaces < 1 ) {
		return;
	}
	R_SyncRenderThread();

	size = PAD( map->numSurfaces * sizeof( joinSurf_t ), 16 );
	joins = ri.Hunk_AllocateTempMemory( size + map->numSurfaces * sizeof( int ) );
	groupOf = (int *)( (byte *)joins + size );
	Com_Memset( joins, 0, size + map->numSurfaces * sizeof( int ) );

	// where each can be seen from
	for ( i = world->numDecisionNodes; i < world->numnodes; i++ ) {
		const mnode_t	*leaf = &world->nodes[i];

		if ( leaf->cluster < 0 ) {
			continue;
		}
		for ( j = 0; j < leaf->nummarksurfaces; j++ ) {
			const int	n = leaf->firstmarksurface[j] - world->surfaces - first;
			unsigned	hash;

			if ( n < 0 || n >= map->numSurfaces ) {
				continue;
			}
			if ( !joins[n].surf ) {
				joins[n].surf = leaf->firstmarksurface[j];
				joins[n].firstLeaf = i;
			}
			// adding up, so the order doesn't matter
			hash = ( leaf->cluster + 1 ) * 2654435761u;
			hash ^= hash >> 15;
			joins[n].places += hash * 2246822519u;
			joins[n].numPlaces++;
		}
	}
	for ( i = 0; i < map->numSurfaces; i++ ) {
		if ( joins[i].surf && R_CanJoin( joins[i].surf ) ) {
			joins[numJoins++] = joins[i];
		}
	}
	if ( !numJoins ) {
		ri.Hunk_FreeTempMemory( joins );
		return;
	}
	qsort( joins, numJoins, sizeof( joins[0] ), R_CompareJoins );

	for ( i = 0; i < numJoins; i++ ) {
		if ( !i || !R_Joined( &joins[i - 1], &joins[i] ) ) {
			numGroups++;
		}
		groupOf[joins[i].surf - map->firstSurface] = numGroups;
		R_CountSurface( joins[i].surf, &numVerts, &numIndexes );
	}

	// room for them
	while ( qglGetError() != GL_NO_ERROR ) {
	}
	qglGenBuffersARB( 1, &r_staticVerts );
	qglGenBuffersARB( 1, &r_staticIndexes );
	qglBindBufferARB( GL_ARRAY_BUFFER, r_staticVerts );
	qglBufferDataARB( GL_ARRAY_BUFFER, numVerts * sizeof( staticVert_t ), NULL, GL_STATIC_DRAW );
	qglBindBufferARB( GL_ELEMENT_ARRAY_BUFFER, r_staticIndexes );
	qglBufferDataARB( GL_ELEMENT_ARRAY_BUFFER, numIndexes * sizeof( glIndex_t ), NULL, GL_STATIC_DRAW );
	ok = qglGetError() == GL_NO_ERROR;

	if ( ok ) {
		groups = ri.Hunk_Alloc( numGroups * sizeof( groups[0] ), h_low );
		data = ri.Hunk_Alloc( numGroups * sizeof( data[0] ), h_low );
		members = ri.Hunk_Alloc( numJoins * sizeof( members[0] ), h_low );

		Com_Memset( &chunk, 0, sizeof( chunk ) );
		for ( i = 0, k = -1; i < numJoins; i++ ) {
			srfStatic_t	*group;

			if ( groupOf[joins[i].surf - map->firstSurface] - 1 != k ) {
				k++;
				groups[k].shader = joins[i].surf->shader;
				groups[k].fogIndex = joins[i].surf->fogIndex;
				groups[k].data = (surfaceType_t *)&data[k];
				data[k].surfaceType = SF_STATIC;
				data[k].firstIndex = chunk.sentIndexes + chunk.numIndexes;
				data[k].members = &members[i];
				ClearBounds( data[k].bounds[0], data[k].bounds[1] );
			}
			group = &data[k];
			members[i] = joins[i].surf;
			group->numMembers++;
			R_AddStaticSurface( joins[i].surf, group );
			group->numIndexes = chunk.sentIndexes + chunk.numIndexes - group->firstIndex;
		}
		R_SendVerts();
		R_SendIndexes();
		ok = qglGetError() == GL_NO_ERROR;
	}
	qglBindBufferARB( GL_ARRAY_BUFFER, 0 );
	qglBindBufferARB( GL_ELEMENT_ARRAY_BUFFER, 0 );
	if ( !ok ) {
		ri.Printf( PRINT_WARNING, "No room to keep the map in graphics memory\n" );
		R_FreeStaticWorld();
		ri.Hunk_FreeTempMemory( joins );
		return;
	}

	// each leaf's surfaces again, with the groups in place of what is in them. The
	// surfaces' own viewCounts say which are in already
	for ( k = 0; k < 2; k++ ) {
		static int	stamp;

		lists = k ? ri.Hunk_Alloc( numLists * sizeof( lists[0] ), h_low ) : NULL;
		numLists = 0;
		stamp = -2;
		for ( i = 0; i < numGroups; i++ ) {
			groups[i].viewCount = 0;
		}
		for ( i = world->numDecisionNodes; i < world->numnodes; i++, stamp-- ) {
			mnode_t	*leaf = &world->nodes[i];

			if ( k ) {
				leaf->firstdrawsurface = lists + numLists;
			}
			leaf->numdrawsurfaces = 0;
			for ( j = 0; j < leaf->nummarksurfaces; j++ ) {
				msurface_t	*surf = leaf->firstmarksurface[j];
				const int	n = surf - map->firstSurface;

				if ( n >= 0 && n < map->numSurfaces && groupOf[n] ) {
					surf = &groups[groupOf[n] - 1];
					if ( surf->viewCount == stamp ) {
						continue;
					}
					surf->viewCount = stamp;
				}
				if ( k ) {
					lists[numLists] = surf;
				}
				numLists++;
				leaf->numdrawsurfaces++;
			}
		}
	}
	ri.Hunk_FreeTempMemory( joins );

	for ( i = 0; i < numGroups; i++ ) {
		srfStatic_t	*group = &data[i];

		groups[i].viewCount = 0;
		VectorAdd( group->bounds[0], group->bounds[1], group->center );
		VectorScale( group->center, 0.5f, group->center );
	}
	ri.Printf( PRINT_ALL, "joined %i surfaces into %i, %i KB in graphics memory\n", numJoins, numGroups,
		(int)( ( numVerts * sizeof( staticVert_t ) + numIndexes * sizeof( glIndex_t ) ) / 1024 ) );
}

/*
=================
R_ShaderIsStatic

Whether all it does to the vertexes is one color for all of them, or theirs, and moving
the texture as a whole
=================
*/
static qboolean R_CheckStatic( const shader_t *shader ) {
	int		i, b, m;

	if ( shader->isSky || shader->numDeforms || shader->playsVideo ) {
		return qfalse;
	}
	for ( i = 0; i < MAX_SHADER_STAGES && shader->stages[i]; i++ ) {
		const shaderStage_t	*stage = shader->stages[i];

		switch ( stage->rgbGen ) {
		case CGEN_IDENTITY:
		case CGEN_IDENTITY_LIGHTING:
		case CGEN_CONST:
		case CGEN_WAVEFORM:
			if ( stage->alphaGen != AGEN_SKIP && stage->alphaGen != AGEN_IDENTITY
				&& stage->alphaGen != AGEN_CONST && stage->alphaGen != AGEN_WAVEFORM ) {
				return qfalse;
			}
			break;
		case CGEN_EXACT_VERTEX:
		case CGEN_VERTEX:
			if ( stage->alphaGen != AGEN_SKIP && stage->alphaGen != AGEN_IDENTITY
				&& stage->alphaGen != AGEN_VERTEX ) {
				return qfalse;
			}
			break;
		default:
			return qfalse;
		}

		for ( b = 0; b < NUM_TEXTURE_BUNDLES; b++ ) {
			const textureBundle_t	*bundle = &stage->bundle[b];

			if ( b && !bundle->image[0] ) {
				break;
			}
			if ( bundle->isVideoMap || ( bundle->tcGen != TCGEN_TEXTURE && bundle->tcGen != TCGEN_LIGHTMAP ) ) {
				return qfalse;
			}
			for ( m = 0; m < bundle->numTexMods; m++ ) {
				if ( bundle->texMods[m].type == TMOD_TURBULENT || bundle->texMods[m].type == TMOD_ENTITY_TRANSLATE ) {
					return qfalse;
				}
			}
		}
	}
	return i > 0;
}

qboolean R_ShaderIsStatic( shader_t *shader ) {
	if ( !shader->isStatic ) {
		shader->isStatic = R_CheckStatic( shader ) ? 1 : -1;
	}
	return shader->isStatic > 0;
}
