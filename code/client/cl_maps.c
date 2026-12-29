/*
===========================================================================
cl_maps.c -- the map browser

Maps, pictures and ratings come from ..::LvL (lvlworld.com). The list of maps
is one copy kept on GitHub, built by misc/switch/map-index, so that the game
doesn't have to read LvL's list pages. LvL's downloads are for web browsers,
so a map is downloaded on a phone and sent over the local network to the game
(cl_mapsend.c).

The menus (q3_ui/ui_maps.c) ask with the "maps_*" commands and read the
answers from the "maps_*" cvars.

Only one request runs at a time, with a pause between requests to LvL, and
everything already fetched is kept on the SD card (baseq3/mapcache).
===========================================================================
*/

#include "client.h"

#define MAPS_PER_PAGE	12

#ifdef USE_CURL

#include "../qcommon/unzip.h"

#define MAX_INDEX		6000
#define MAX_BODY		( 8 * 1024 * 1024 )
#define MAX_PAK			( 512 * 1024 * 1024 )
#define MAX_CANDIDATES	12
#define MAX_PAKS		8			// in one zip
#define MAX_MINE		512			// installed maps
#define MAX_PAK_BSPS	16			// maps listed for one installed pak
#define MAX_WEB_SHOTS	64			// screenshots on one LvL page
#define RECORD_FILE		"mapcache/installed.txt"	// pak and LvL number
#define INDEX_AGE		( 12 * 60 * 60 )
#define DETAIL_AGE		( 7 * 24 * 60 * 60 )
#define SITE_GAP		400			// ms between requests to LvL
#define MIN_BACKOFF		30			// seconds, doubled while LvL keeps refusing
#define MAX_BACKOFF		900
#define INDEX_FILE		"mapcache/index.txt"
#define INDEX_TIME		"mapcache/index.time"
#define INDEX_HEADER	"maps-index 2\n"
#define UPLOAD_TEMP		"mapcache/upload.tmp"
#define UNPACK_TEMP		"mapcache/unpack.tmp"
#define USER_AGENT		"ioquake3nx-map-browser (+https://github.com/SixSilica/quake3-switch)"

#define SORT_DATE		0
#define SORT_RATING		1
#define SORT_FEATURED	2
#define SORT_COUNT		3

typedef enum {
	VIEW_NONE,
	VIEW_LIST,
	VIEW_SEARCH,
	VIEW_INSTALLED
} view_t;

typedef enum {
	XF_NONE,
	XF_INDEX,		// the list of maps
	XF_THUMB,
	XF_LARGE,
	XF_REVIEW,		// a map's page, for its rating and details
	XF_META,		// the names of the maps inside a zip
	XF_SHOTS,		// a map's page of screenshots
	XF_SHOT			// one of those
} xfer_t;

typedef struct {
	int		id;
	int		rating;		// hundredths, -1 for no votes
	int		votes;
	int		featured;	// place among the featured maps, 0 if not one
	int		types;		// a bit for each game type, as TYPES in the index script
	char	zip[64];
	char	title[48];
	char	author[32];
} mapEntry_t;

typedef struct {
	mapEntry_t	e;
	int			thumb;		// 0 unknown, 1 ready, -1 none
	int			mine;		// place in the installed maps, or -1
} gridEntry_t;

// a custom map pak on the SD card
typedef struct {
	char		pak[256];	// where it is
	char		bsps[MAX_PAK_BSPS][64];
	int			numBsps;	// how many of those are filled
	int			totalBsps;
	qboolean	code;		// it has game code too: a mod, not a map
	int			bytes;
	mapEntry_t	e;			// from LvL if found there, else the id is 0
} myMap_t;

static cvar_t	*cl_mapSite;
static cvar_t	*cl_mapIndex;

static struct {
	view_t		view;
	int			sort;
	qboolean	ascending;
	int			type;				// only maps for this game type, 0 for all
	int			page;
	char		query[32];

	gridEntry_t	grid[MAPS_PER_PAGE];
	int			gridCount;
	qboolean	gridReady;

	mapEntry_t	*index;				// newest first
	int			indexCount;
	int			*results;			// what the view shows, as places in the index
	int			matches;			// how many
	qboolean	indexLoaded;
	qboolean	indexTypes;			// it says which game types they are for
	qboolean	indexTried;			// asked for a newer list

	myMap_t		*mine;				// installed maps
	int			mineCount;
	int			openMine;			// the one whose page is open, or -1
	char		shots[MAX_PAK_BSPS][64];	// the open pack's maps that have a picture
	int			numShots;

	// LvL's screenshots of the open map, fetched one at a time as they are looked at
	char		web[MAX_WEB_SHOTS][64];	// file names without the size
	int			webCount;
	qboolean	wantWeb;			// the list hasn't been asked for
	qboolean	webSmall;			// there are only small ones
	int			webShown;			// the one on the page, or -1
	int			webPicture;			// 0 unknown, 1 ready, -1 on its way, -2 none
	int			webAsked;			// the one being fetched
	int			deletes;

	// the map page
	qboolean	open;
	mapEntry_t	detail;
	char		date[24];
	char		size[24];
	char		types[64];
	xfer_t		wantDetails;		// XF_REVIEW, then XF_META, then nothing
	qboolean	detailsGood;		// worth keeping
	int			large;				// like thumb
	qboolean	installed;
	char		candidates[MAX_CANDIDATES][64];
	int			numCandidates;
	char		status[128];		// about sending a file
	qboolean	received;			// the status says how that went
	char		sendUrl[64];		// the page a phone can send a file to
	int			installs;

	char		message[128];
	qboolean	failed;				// there is no list to show
	qboolean	dirty;
} maps;

static struct {
	xfer_t		type;
	CURL		*curl;
	char		url[512];
	int			key;
	byte		*data;
	int			length;
	int			capacity;
	int			retryAfter;
} xf;

static CURLM	*multi;

// these outlast the browser, so that opening it again doesn't hurry LvL
static int		siteWait;		// when it may next be asked
static int		siteBackoff;	// seconds, 0 while it is answering

/*
=======================================================================
TEXT
=======================================================================
*/

// accented letters, U+00C0 to U+00FF and U+0100 to U+017F, without the accents
static const char latin1[] =
	"AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";
static const char latinA[] =
	"AaAaAaCcCcCcCcDd" "DdEeEeEeEeEeGgGg" "GgGgHhHhIiIiIiIi" "IiIiJjKkkLlLlLlL"
	"lLlNnNnNnnNnOoOo" "OoOoRrRrRrSsSsSs" "SsTtTtTtUuUuUuUu" "UuUuWwYyYZzZzZzs";

// HTML between "in" and "end" as plain text the game's font can draw
static void Maps_Text( const char *in, const char *end, char *out, int size ) {
	int			length, c, i, extra;
	qboolean	space;

	length = 0;
	space = qfalse;
	while( in < end && *in && length < size - 1 ) {
		c = (byte)*in;
		if( c == '<' ) {
			while( in < end && *in && *in != '>' ) {
				in++;
			}
			if( in < end && *in ) {
				in++;
			}
			continue;
		}
		if( c == '&' ) {
			const char *semi = strchr( in, ';' );

			if( semi && semi < end && semi - in < 10 ) {
				if( in[1] == '#' ) {
					c = in[2] == 'x' ? (int)strtol( in + 3, NULL, 16 ) : atoi( in + 2 );
				} else if( !Q_strncmp( in, "&amp;", 5 ) ) {
					c = '&';
				} else if( !Q_strncmp( in, "&lt;", 4 ) ) {
					c = '<';
				} else if( !Q_strncmp( in, "&gt;", 4 ) ) {
					c = '>';
				} else if( !Q_strncmp( in, "&quot;", 6 ) ) {
					c = '"';
				} else if( !Q_strncmp( in, "&nbsp;", 6 ) ) {
					c = ' ';
				} else {
					c = '?';
				}
				in = semi + 1;
			} else {
				in++;
			}
		} else if( c >= 0x80 ) {
			// UTF-8
			extra = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
			c &= 0x3F >> extra;
			in++;
			for( i = 0; i < extra && ( (byte)*in & 0xC0 ) == 0x80; i++ ) {
				c = ( c << 6 ) | ( *in++ & 0x3F );
			}
		} else {
			in++;
		}

		if( c >= 0xC0 && c <= 0xFF ) {
			c = latin1[c - 0xC0];
		} else if( c >= 0x100 && c <= 0x17F ) {
			c = latinA[c - 0x100];
		} else if( c == 0x2018 || c == 0x2019 || c == 0x201C || c == 0x201D || c == '"' ) {
			c = '\'';
		} else if( c == 0x2013 || c == 0x2014 ) {
			c = '-';
		} else if( c == 0xA0 || ( c > 0 && c < 32 ) ) {
			c = ' ';
		} else if( c == '\\' ) {
			c = '/';
		} else if( c == ';' ) {
			c = ',';
		} else if( c == '^' ) {
			continue;		// would color the text
		} else if( c >= 127 || c <= 0 ) {
			c = '?';
		}

		if( c == ' ' ) {
			space = length > 0;
			continue;
		}
		if( space && length < size - 2 ) {
			out[length++] = ' ';
		}
		space = qfalse;
		out[length++] = c;
	}
	out[length] = 0;
}

// the first "what" from p that starts before end
static const char *Maps_Find( const char *p, const char *end, const char *what ) {
	const char *found;

	if( !p ) {
		return NULL;
	}
	found = strstr( p, what );
	return found && found < end ? found : NULL;
}

// the text after "start" up to "stop"
static qboolean Maps_Between( const char *p, const char *end, const char *start,
	const char *stop, char *out, int size ) {
	const char *from, *to;

	out[0] = 0;
	from = Maps_Find( p, end, start );
	if( !from ) {
		return qfalse;
	}
	from += strlen( start );
	to = Maps_Find( from, end, stop );
	if( !to ) {
		return qfalse;
	}
	Maps_Text( from, to, out, size );
	return qtrue;
}

// a zip or bsp name that is safe to put in a URL or a file name
static qboolean Maps_SafeName( const char *name ) {
	const char *p;

	if( !name[0] || name[0] == '.' || strstr( name, ".." ) ) {
		return qfalse;
	}
	for( p = name; *p; p++ ) {
		if( (byte)*p < 32 || (byte)*p >= 127 || strchr( "/\\\"';%?#<>|*:", *p ) ) {
			return qfalse;
		}
	}
	return qtrue;
}

static const char *Maps_Escape( const char *name ) {
	static char	out[256];
	int			length;

	for( length = 0; *name && length < (int)sizeof( out ) - 4; name++ ) {
		if( isalnum( (byte)*name ) || strchr( "._~-", *name ) ) {
			out[length++] = *name;
		} else {
			Com_sprintf( out + length, 4, "%%%02X", (byte)*name );
			length += 3;
		}
	}
	out[length] = 0;
	return out;
}

static int Maps_Now( void ) {
	qtime_t t;

	return Com_RealTime( &t );
}

static void Maps_Message( const char *message ) {
	if( strcmp( maps.message, message ) ) {
		Q_strncpyz( maps.message, message, sizeof( maps.message ) );
		maps.dirty = qtrue;
	}
}

static void Maps_Status( const char *status ) {
	if( strcmp( maps.status, status ) ) {
		Q_strncpyz( maps.status, status, sizeof( maps.status ) );
		maps.dirty = qtrue;
	}
}

/*
=======================================================================
THE LIST OF MAPS
=======================================================================
*/

// nothing that would upset an info string, the console or the font
static void Maps_Clean( char *text ) {
	for( ; *text; text++ ) {
		if( (byte)*text < 32 || (byte)*text >= 127 ) {
			*text = '?';
		} else if( *text == '\\' ) {
			*text = '/';
		} else if( *text == '"' ) {
			*text = '\'';
		} else if( *text == ';' || *text == '^' ) {
			*text = ',';
		}
	}
}

// one line: id, zip, title, author, rating, votes, featured place, game types
static qboolean Maps_ParseEntry( char *line, mapEntry_t *e ) {
	char	*field[7], *types;
	int		i;

	field[0] = line;
	for( i = 1; i < 7; i++ ) {
		field[i] = strchr( field[i - 1], '\t' );
		if( !field[i] ) {
			return qfalse;
		}
		*field[i]++ = 0;
	}
	e->id = atoi( field[0] );
	Q_strncpyz( e->zip, field[1], sizeof( e->zip ) );
	Q_strncpyz( e->title, field[2], sizeof( e->title ) );
	Q_strncpyz( e->author, field[3], sizeof( e->author ) );
	Maps_Clean( e->title );
	Maps_Clean( e->author );
	e->rating = atoi( field[4] );
	e->votes = atoi( field[5] );
	e->featured = atoi( field[6] );
	// lists from before the game types end there
	types = strchr( field[6], '\t' );
	e->types = types ? atoi( types + 1 ) : 0;
	return e->id > 0 && Maps_SafeName( e->zip );
}

// changes "text", and returns how many maps it listed
static int Maps_ParseIndex( char *text ) {
	char	*line, *next;

	if( strncmp( text, INDEX_HEADER, strlen( INDEX_HEADER ) ) ) {
		return 0;
	}
	if( !maps.index ) {
		maps.index = malloc( MAX_INDEX * sizeof( *maps.index ) );
		maps.results = malloc( MAX_INDEX * sizeof( *maps.results ) );
	}
	if( !maps.index || !maps.results ) {
		return 0;
	}
	maps.indexCount = 0;
	maps.indexTypes = qfalse;
	maps.matches = 0;
	for( line = text + strlen( INDEX_HEADER ); *line && maps.indexCount < MAX_INDEX; line = next ) {
		next = strchr( line, '\n' );
		if( next ) {
			*next++ = 0;
		} else {
			next = line + strlen( line );
		}
		if( Maps_ParseEntry( line, &maps.index[maps.indexCount] ) ) {
			if( maps.index[maps.indexCount].types ) {
				maps.indexTypes = qtrue;
			}
			maps.indexCount++;
		}
	}
	return maps.indexCount;
}

// the copy on the SD card
static void Maps_LoadIndex( void ) {
	char	*text;

	if( maps.indexLoaded || FS_ReadFile( INDEX_FILE, (void **)&text ) <= 0 ) {
		return;
	}
	maps.indexLoaded = Maps_ParseIndex( text ) > 0;
	FS_FreeFile( text );
}

static qboolean Maps_IndexStale( void ) {
	char	*text;
	int		when = 0, now = Maps_Now();

	if( FS_ReadFile( INDEX_TIME, (void **)&text ) > 0 ) {
		when = atoi( text );
		FS_FreeFile( text );
	}
	return now - when > INDEX_AGE || when - now > INDEX_AGE;
}

// whether the game type that was asked for allows this map
static qboolean Maps_TypeWanted( const mapEntry_t *e ) {
	return !maps.type || ( e->types & ( 1 << ( maps.type - 1 ) ) );
}

static void Maps_Search( void ) {
	int rank, i;

	// title starts with it, title has it, author has it, file name has it
	for( rank = 0; rank < 4; rank++ ) {
		for( i = 0; i < maps.indexCount; i++ ) {
			mapEntry_t	*e = &maps.index[i];
			const char	*inTitle = Q_stristr( e->title, maps.query );
			int			is;

			if( !Maps_TypeWanted( e ) ) {
				continue;
			}
			if( inTitle == e->title ) {
				is = 0;
			} else if( inTitle ) {
				is = 1;
			} else if( Q_stristr( e->author, maps.query ) ) {
				is = 2;
			} else if( Q_stristr( e->zip, maps.query ) ) {
				is = 3;
			} else {
				continue;
			}
			if( is == rank ) {
				maps.results[maps.matches++] = i;
			}
		}
	}
}

static int QDECL Maps_ByRating( const void *a, const void *b ) {
	const mapEntry_t *x = &maps.index[*(const int *)a], *y = &maps.index[*(const int *)b];

	if( x->rating != y->rating ) {
		return y->rating - x->rating;
	}
	if( x->votes != y->votes ) {
		return y->votes - x->votes;
	}
	return *(const int *)a - *(const int *)b;
}

static int QDECL Maps_ByFeatured( const void *a, const void *b ) {
	return maps.index[*(const int *)a].featured - maps.index[*(const int *)b].featured;
}

// works out what the view shows
static void Maps_Select( void ) {
	int i;

	maps.matches = 0;
	if( maps.view == VIEW_SEARCH ) {
		Maps_Search();
		return;
	}
	for( i = 0; i < maps.indexCount; i++ ) {
		if( ( maps.sort == SORT_RATING && maps.index[i].rating < 0 )
			|| ( maps.sort == SORT_FEATURED && !maps.index[i].featured )
			|| !Maps_TypeWanted( &maps.index[i] ) ) {
			continue;
		}
		maps.results[maps.matches++] = i;
	}
	if( maps.sort == SORT_RATING ) {
		qsort( maps.results, maps.matches, sizeof( *maps.results ), Maps_ByRating );
	} else if( maps.sort == SORT_FEATURED ) {
		qsort( maps.results, maps.matches, sizeof( *maps.results ), Maps_ByFeatured );
	}
}

/*
=======================================================================
ONE MAP'S DETAILS
=======================================================================
*/

static void Maps_AddCandidate( const char *name ) {
	int i;

	if( !Maps_SafeName( name ) || strlen( name ) >= sizeof( maps.candidates[0] )
		|| maps.numCandidates >= MAX_CANDIDATES ) {
		return;
	}
	for( i = 0; i < maps.numCandidates; i++ ) {
		if( !Q_stricmp( maps.candidates[i], name ) ) {
			return;
		}
	}
	Q_strncpyz( maps.candidates[maps.numCandidates++], name, sizeof( maps.candidates[0] ) );
}

// what zip names often add to the map's name
static const char *mapPrefixes[] = { "map-", "map_", "map.", "q3map-", "q3map_", "q3-", "q3_" };

// guesses at the map's name from the zip's, for when the site does not say
static void Maps_GuessCandidates( void ) {
	const char	*zip = maps.detail.zip;
	int			i;

	Maps_AddCandidate( zip );
	for( i = 0; i < ARRAY_LEN( mapPrefixes ); i++ ) {
		int length = strlen( mapPrefixes[i] );

		if( !Q_stricmpn( zip, mapPrefixes[i], length ) ) {
			Maps_AddCandidate( zip + length );
		}
	}
}

// "includes": [{ "bsp": "tig_gng", "title": "..." }]
static void Maps_ParseMeta( const char *body ) {
	const char	*p = body;
	char		name[64];

	while( ( p = strstr( p, "\"bsp\"" ) ) != NULL ) {
		const char *from, *to;

		p += 5;
		from = strchr( p, '"' );
		to = from ? strchr( from + 1, '"' ) : NULL;
		if( !to ) {
			break;
		}
		if( to - from - 1 < (int)sizeof( name ) ) {
			Q_strncpyz( name, from + 1, to - from );
			Maps_AddCandidate( name );
		}
		p = to + 1;
	}
}

static qboolean Maps_Installed( void ) {
	int i;

	for( i = 0; i < maps.numCandidates; i++ ) {
		if( FS_ReadFile( va( "maps/%s.bsp", maps.candidates[i] ), NULL ) > 0 ) {
			return qtrue;
		}
	}
	return qfalse;
}

// "4.70/5 from 31 votes" or "No votes yet"
static void Maps_ParseRating( const char *body ) {
	const char	*end = body + strlen( body );
	const char	*p = strstr( body, ">Ranked:</div>" );
	const char	*votes;
	char		text[96];
	int			i;

	if( !p ) {
		return;
	}
	Maps_Between( p + 1, end, "</div>", "</a>", text, sizeof( text ) );
	votes = strstr( text, "from " );
	if( isdigit( (byte)text[0] ) ) {
		maps.detail.rating = (int)( atof( text ) * 100 + 0.5 );
		maps.detail.votes = votes ? atoi( votes + 5 ) : 0;
	} else {
		maps.detail.rating = -1;
		maps.detail.votes = 0;
	}
	// so that the grid agrees with the map's page
	for( i = 0; i < maps.indexCount; i++ ) {
		if( maps.index[i].id == maps.detail.id ) {
			maps.index[i].rating = maps.detail.rating;
			maps.index[i].votes = maps.detail.votes;
			break;
		}
	}
}

static void Maps_ParseReview( const char *body ) {
	const char	*end = body + strlen( body );
	const char	*p, *stop;
	char		text[96];
	int			length;

	Maps_Between( body, end, "<div class=\"s66Head\">", "</div>", text, sizeof( text ) );
	if( text[0] ) {
		Q_strncpyz( maps.detail.title, text, sizeof( maps.detail.title ) );
	}
	Maps_Between( body, end, "<div class=\"s34Head\"><div>", "</div>", text, sizeof( text ) );
	if( text[0] ) {
		Q_strncpyz( maps.detail.author, text, sizeof( maps.detail.author ) );
	}

	// game types: a row of links under the author
	maps.types[0] = 0;
	p = Maps_Find( strstr( body, "<div class=\"s34Head\">" ), end, "<div class=\"fSml\">" );
	stop = Maps_Find( p, end, "</div>" );
	length = 0;
	while( stop && ( p = Maps_Find( p, stop, "<a " ) ) != NULL ) {
		const char *close = Maps_Find( p, stop, "</a>" );

		if( !close ) {
			break;
		}
		Maps_Text( p, close, text, sizeof( text ) );
		Com_sprintf( maps.types + length, sizeof( maps.types ) - length, "%s%s",
			length ? ", " : "", text );
		length += strlen( maps.types + length );
		p = close;
	}

	p = strstr( body, "<i>Added:</i>" );
	Maps_Between( p, end, "\">", "</a>", maps.date, sizeof( maps.date ) );

	p = strstr( body, ">File:</div>" );
	Maps_Between( p, end, "(Binary)\">", "</span>", maps.size, sizeof( maps.size ) );

	Maps_ParseRating( body );
}

// details1, time, date, size, types, rating, votes, map names: tabs between
static void Maps_SaveDetails( void ) {
	char	text[1024];
	int		i;

	Com_sprintf( text, sizeof( text ), "details1\t%d\t%s\t%s\t%s\t%d\t%d", Maps_Now(),
		maps.date, maps.size, maps.types, maps.detail.rating, maps.detail.votes );
	for( i = 0; i < maps.numCandidates; i++ ) {
		Q_strcat( text, sizeof( text ), "\t" );
		Q_strcat( text, sizeof( text ), maps.candidates[i] );
	}
	FS_WriteFile( va( "mapcache/%d.txt", maps.detail.id ), text, strlen( text ) );
}

// qtrue if what was kept is new enough not to ask again
static qboolean Maps_LoadDetails( void ) {
	char		*text, *field, *next;
	qboolean	fresh = qfalse;
	int			i;

	if( FS_ReadFile( va( "mapcache/%d.txt", maps.detail.id ), (void **)&text ) <= 0 ) {
		return qfalse;
	}
	if( !Q_strncmp( text, "details1\t", 9 ) ) {
		for( i = 0, field = text; field; i++, field = next ) {
			next = strchr( field, '\t' );
			if( next ) {
				*next++ = 0;
			}
			switch( i ) {
			case 0:
				break;
			case 1:
				fresh = Maps_Now() - atoi( field ) < DETAIL_AGE;
				break;
			case 2:
				Q_strncpyz( maps.date, field, sizeof( maps.date ) );
				break;
			case 3:
				Q_strncpyz( maps.size, field, sizeof( maps.size ) );
				break;
			case 4:
				Q_strncpyz( maps.types, field, sizeof( maps.types ) );
				break;
			case 5:
				maps.detail.rating = atoi( field );
				break;
			case 6:
				maps.detail.votes = atoi( field );
				break;
			default:
				Maps_AddCandidate( field );
				break;
			}
		}
	}
	FS_FreeFile( text );
	return fresh;
}

/*
=======================================================================
SCREENSHOTS

A pack's page only has one picture, but LvL has a page of screenshots for most
maps, which show the rest of them. The list is kept as shots1, time, small only,
file names: tabs between
=======================================================================
*/

static void Maps_SaveWebShots( void ) {
	char	text[MAX_WEB_SHOTS * sizeof( maps.web[0] ) + 64];
	int		i;

	Com_sprintf( text, sizeof( text ), "shots1\t%d\t%d", Maps_Now(), maps.webSmall ? 1 : 0 );
	for( i = 0; i < maps.webCount; i++ ) {
		Q_strcat( text, sizeof( text ), "\t" );
		Q_strcat( text, sizeof( text ), maps.web[i] );
	}
	FS_WriteFile( va( "mapcache/%d_s.txt", maps.detail.id ), text, strlen( text ) );
}

// qfalse if the list has to be asked for
static qboolean Maps_LoadWebShots( void ) {
	char	*text, *field, *next;
	int		i, when = 0;

	if( FS_ReadFile( va( "mapcache/%d_s.txt", maps.detail.id ), (void **)&text ) <= 0 ) {
		return qfalse;
	}
	if( !Q_strncmp( text, "shots1\t", 7 ) ) {
		for( i = 0, field = text; field; i++, field = next ) {
			next = strchr( field, '\t' );
			if( next ) {
				*next++ = 0;
			}
			if( i == 1 ) {
				when = atoi( field );
			} else if( i == 2 ) {
				maps.webSmall = atoi( field ) != 0;
			} else if( i > 2 && maps.webCount < MAX_WEB_SHOTS ) {
				Q_strncpyz( maps.web[maps.webCount++], field, sizeof( maps.web[0] ) );
			}
		}
	}
	FS_FreeFile( text );
	// the pictures are kept by their place in the list, so it stays as it is
	return maps.webCount || Maps_Now() - when < DETAIL_AGE;
}

// the small pictures along the page are named "/levels/<zip>/<name>320x240.jpg"
static void Maps_ParseWebShots( const char *body ) {
	static const char	size[] = "320x240.jpg";
	const char			*p, *name, *folder;
	char				zip[128], text[64];
	int					i, length, zipLength;

	Q_strncpyz( zip, Maps_Escape( maps.detail.zip ), sizeof( zip ) );
	maps.webCount = 0;
	for( p = strstr( body, size ); p && maps.webCount < MAX_WEB_SHOTS; p = strstr( p + 1, size ) ) {
		for( name = p; name > body && ( isalnum( (byte)name[-1] ) || strchr( "._-+!()[]%~", name[-1] ) ); name-- ) {
		}
		length = p - name;
		if( length < 1 || length >= sizeof( text ) || name - body < 10 || name[-1] != '/' ) {
			continue;
		}
		// not a picture of another map
		zipLength = strlen( zip );
		folder = name - 1 - zipLength;
		if( folder - body < 8 || Q_strncmp( folder, zip, zipLength ) ) {
			zipLength = strlen( maps.detail.zip );
			folder = name - 1 - zipLength;
			if( folder - body < 8 || Q_strncmp( folder, maps.detail.zip, zipLength ) ) {
				continue;
			}
		}
		if( Q_strncmp( folder - 8, "/levels/", 8 ) ) {
			continue;
		}
		Q_strncpyz( text, name, length + 1 );
		// nor the one that is on the map's page already
		if( !Q_stricmp( text, zip ) || !Q_stricmp( text, maps.detail.zip ) || strstr( text, ".." ) ) {
			continue;
		}
		for( i = 0; i < maps.webCount && strcmp( maps.web[i], text ); i++ ) {
		}
		if( i == maps.webCount ) {
			Q_strncpyz( maps.web[maps.webCount++], text, sizeof( maps.web[0] ) );
		}
	}
}

static const char *Maps_WebShotFile( int shot ) {
	return va( "mapcache/%d_s%d.jpg", maps.detail.id, shot );
}

/*
=======================================================================
REQUESTS
=======================================================================
*/

static size_t Maps_Write( void *buffer, size_t size, size_t count, void *unused ) {
	int length = size * count;

	if( xf.length + length + 1 > xf.capacity ) {
		int		capacity = xf.capacity ? xf.capacity : 65536;
		byte	*data;

		while( capacity < xf.length + length + 1 ) {
			capacity *= 2;
		}
		data = capacity <= MAX_BODY ? realloc( xf.data, capacity ) : NULL;
		if( !data ) {
			return 0;
		}
		xf.data = data;
		xf.capacity = capacity;
	}
	memcpy( xf.data + xf.length, buffer, length );
	xf.length += length;
	xf.data[xf.length] = 0;
	return length;
}

static size_t Maps_Header( void *buffer, size_t size, size_t count, void *unused ) {
	int length = size * count;

	if( length > 12 && !Q_stricmpn( buffer, "Retry-After:", 12 ) ) {
		char	value[16];
		int		copy = length - 12 < (int)sizeof( value ) - 1 ? length - 12 : (int)sizeof( value ) - 1;

		memcpy( value, (char *)buffer + 12, copy );
		value[copy] = 0;
		xf.retryAfter = atoi( value );
	}
	return length;
}

static void Maps_EndTransfer( void ) {
	if( xf.curl ) {
		qcurl_multi_remove_handle( multi, xf.curl );
		qcurl_easy_cleanup( xf.curl );
		xf.curl = NULL;
	}
	free( xf.data );
	xf.data = NULL;
	xf.length = xf.capacity = 0;
	xf.type = XF_NONE;
}

static qboolean Maps_Start( xfer_t type, const char *url, int key ) {
	if( !CL_cURL_Init() ) {
		maps.failed = qtrue;
		Maps_Message( "Could not load cURL" );
		return qfalse;
	}
	if( !multi ) {
		multi = qcurl_multi_init();
	}
	xf.curl = multi ? qcurl_easy_init() : NULL;
	if( !xf.curl ) {
		maps.failed = qtrue;
		Maps_Message( "Could not start a request" );
		return qfalse;
	}

	xf.type = type;
	xf.key = key;
	xf.retryAfter = 0;
	Q_strncpyz( xf.url, url, sizeof( xf.url ) );
	if( type != XF_INDEX ) {
		siteWait = Sys_Milliseconds() + SITE_GAP;
	}

	Com_DPrintf( "maps: %s\n", xf.url );
	qcurl_easy_setopt( xf.curl, CURLOPT_URL, xf.url );
	qcurl_easy_setopt( xf.curl, CURLOPT_USERAGENT, USER_AGENT );
	qcurl_easy_setopt( xf.curl, CURLOPT_WRITEFUNCTION, Maps_Write );
	qcurl_easy_setopt( xf.curl, CURLOPT_HEADERFUNCTION, Maps_Header );
	qcurl_easy_setopt( xf.curl, CURLOPT_FOLLOWLOCATION, 1L );
	qcurl_easy_setopt( xf.curl, CURLOPT_MAXREDIRS, 5L );
#if LIBCURL_VERSION_NUM >= 0x075500
	qcurl_easy_setopt( xf.curl, CURLOPT_PROTOCOLS_STR, "http,https" );
#else
	qcurl_easy_setopt( xf.curl, CURLOPT_PROTOCOLS, (long)( CURLPROTO_HTTP | CURLPROTO_HTTPS ) );
#endif
	qcurl_easy_setopt( xf.curl, CURLOPT_NOSIGNAL, 1L );
	qcurl_easy_setopt( xf.curl, CURLOPT_CONNECTTIMEOUT, 15L );
	qcurl_easy_setopt( xf.curl, CURLOPT_TIMEOUT, 45L );
	qcurl_easy_setopt( xf.curl, CURLOPT_ACCEPT_ENCODING, "" );
	qcurl_multi_add_handle( multi, xf.curl );
	return qtrue;
}

static void Maps_StartSite( xfer_t type, const char *path, int key ) {
	Maps_Start( type, va( "%s/%s", cl_mapSite->string, path ), key );
}

/*
=======================================================================
ANSWERS
=======================================================================
*/

static void Maps_IndexArrived( CURLcode result, long code ) {
	if( result == CURLE_OK && code == 200 && xf.data
		&& !strncmp( (char *)xf.data, INDEX_HEADER, strlen( INDEX_HEADER ) ) ) {
		const char *now = va( "%d", Maps_Now() );

		FS_WriteFile( INDEX_FILE, xf.data, xf.length );
		FS_WriteFile( INDEX_TIME, now, strlen( now ) );
		maps.indexLoaded = Maps_ParseIndex( (char *)xf.data ) > 0;
		maps.gridReady = qfalse;
	}
	// an older copy does if there is one, and installed maps show without any
	if( !maps.indexLoaded && maps.view != VIEW_INSTALLED ) {
		maps.failed = qtrue;
		if( result != CURLE_OK ) {
			Maps_Message( va( "Could not get the map list: %s", qcurl_easy_strerror( result ) ) );
		} else {
			Maps_Message( va( "Could not get the map list (HTTP %ld)", code ) );
		}
	}
}

// LvL said it has had enough: leave it alone for longer each time
static void Maps_BackOff( void ) {
	siteBackoff = siteBackoff ? siteBackoff * 2 : MIN_BACKOFF;
	if( xf.retryAfter > siteBackoff ) {
		siteBackoff = xf.retryAfter;
	}
	if( siteBackoff > MAX_BACKOFF ) {
		siteBackoff = MAX_BACKOFF;
	}
	siteWait = Sys_Milliseconds() + siteBackoff * 1000;
	Com_Printf( "maps: LvL is busy, waiting %d seconds\n", siteBackoff );
}

static void Maps_Finished( CURLcode result ) {
	long		code = 0;
	xfer_t		type = xf.type;
	int			key = xf.key, i;
	const char	*body;
	qboolean	ok, mine;

	qcurl_easy_getinfo( xf.curl, CURLINFO_RESPONSE_CODE, &code );
	ok = result == CURLE_OK && code == 200 && xf.data;
	body = ok ? (const char *)xf.data : "";
	mine = maps.open && maps.detail.id == key;
	maps.dirty = qtrue;

	if( type == XF_INDEX ) {
		Maps_IndexArrived( result, code );
		Maps_EndTransfer();
		return;
	}

	if( code == 429 || code == 503 ) {
		// what was asked for is still wanted
		Maps_BackOff();
		for( i = 0; type == XF_THUMB && i < maps.gridCount; i++ ) {
			if( maps.grid[i].e.id == key ) {
				maps.grid[i].thumb = 0;
			}
		}
		if( type == XF_LARGE && mine ) {
			maps.large = 0;
		}
		if( type == XF_SHOT && mine && maps.webPicture < 0 ) {
			maps.webPicture = 0;
		}
		Maps_EndTransfer();
		return;
	}
	if( ok ) {
		siteBackoff = 0;
	}
	siteWait = Sys_Milliseconds() + SITE_GAP;

	switch( type ) {
	case XF_THUMB:
	case XF_LARGE: {
		qboolean jpeg = ok && xf.length > 3 && xf.data[0] == 0xFF && xf.data[1] == 0xD8;

		if( jpeg ) {
			FS_WriteFile( va( type == XF_THUMB ? "mapcache/%d.jpg" : "mapcache/%d_l.jpg", key ),
				xf.data, xf.length );
		}
		if( type == XF_LARGE ) {
			if( mine ) {
				maps.large = jpeg ? 1 : -1;
			}
			break;
		}
		for( i = 0; i < maps.gridCount; i++ ) {
			if( maps.grid[i].e.id == key ) {
				maps.grid[i].thumb = jpeg ? 1 : -1;
			}
		}
		break;
	}

	case XF_REVIEW:
		if( !mine ) {
			break;
		}
		maps.detailsGood = ok;
		if( ok ) {
			Maps_ParseReview( body );
		}
		maps.wantDetails = XF_META;
		break;

	case XF_META:
		if( !mine ) {
			break;
		}
		maps.wantDetails = XF_NONE;
		if( ok && body[0] == '{' ) {
			Maps_ParseMeta( body );
			if( maps.detailsGood ) {
				Maps_SaveDetails();
			}
		}
		maps.installed = Maps_Installed();
		break;

	case XF_SHOTS:
		if( !mine ) {
			break;
		}
		maps.wantWeb = qfalse;
		// a map without any has no such page
		if( ok || ( result == CURLE_OK && code == 404 ) ) {
			Maps_ParseWebShots( body );
			Maps_SaveWebShots();
		}
		break;

	case XF_SHOT:
		if( !mine ) {
			break;
		}
		if( ok && xf.length > 3 && xf.data[0] == 0xFF && xf.data[1] == 0xD8 ) {
			FS_WriteFile( Maps_WebShotFile( maps.webAsked ), xf.data, xf.length );
			if( maps.webShown == maps.webAsked ) {
				maps.webPicture = 1;
			}
		} else if( result == CURLE_OK && !maps.webSmall ) {
			// not in that size, then
			maps.webSmall = qtrue;
			Maps_SaveWebShots();
			if( maps.webShown == maps.webAsked ) {
				maps.webPicture = 0;
			}
		} else if( maps.webShown == maps.webAsked ) {
			maps.webPicture = -2;
		}
		break;

	default:
		break;
	}
	Maps_EndTransfer();
}

static void Maps_Pump( void ) {
	CURLMsg		*msg;
	int			running, left, i;

	for( i = 0; i < 4; i++ ) {
		if( qcurl_multi_perform( multi, &running ) == CURLM_CALL_MULTI_PERFORM ) {
			continue;
		}
		break;
	}
	while( ( msg = qcurl_multi_info_read( multi, &left ) ) != NULL ) {
		if( msg->msg == CURLMSG_DONE && msg->easy_handle == xf.curl ) {
			Maps_Finished( msg->data.result );
			return;
		}
	}
}

/*
=======================================================================
INSTALLED MAPS
=======================================================================
*/

static char *Maps_OSPath( const char *qpath );
static const char *Maps_BaseName( const char *path );

static myMap_t		scanning;		// the pak being looked through
static const char	*scanPak;

// keeps the pak if it is a custom map: not the game's own, and no game code
static void Maps_ScanEnd( void ) {
	const char *file;

	if( !scanPak ) {
		return;
	}
	file = Maps_BaseName( scanPak );
	if( scanning.totalBsps && !scanning.code && maps.mineCount < MAX_MINE
		&& !( !Q_stricmpn( file, "pak", 3 ) && isdigit( (byte)file[3] ) )
		&& strlen( scanPak ) < sizeof( scanning.pak ) ) {
		Q_strncpyz( scanning.pak, scanPak, sizeof( scanning.pak ) );
		maps.mine[maps.mineCount++] = scanning;
	}
	scanPak = NULL;
}

// names in a loaded pak are already lower case
static void Maps_ScanFile( const char *pak, const char *name ) {
	char	bsp[64];
	int		length;

	if( pak != scanPak ) {
		Maps_ScanEnd();
		scanPak = pak;
		memset( &scanning, 0, sizeof( scanning ) );
	}
	length = strlen( name );
	if( length > 4 && !strcmp( name + length - 4, ".qvm" ) ) {
		scanning.code = qtrue;
	} else if( length > 9 && length - 9 < (int)sizeof( bsp ) && !Q_strncmp( name, "maps/", 5 )
		&& !strcmp( name + length - 4, ".bsp" ) && !strchr( name + 5, '/' ) ) {
		Q_strncpyz( bsp, name + 5, length - 8 );
		if( !Maps_SafeName( bsp ) ) {
			return;
		}
		if( scanning.numBsps < MAX_PAK_BSPS ) {
			Q_strncpyz( scanning.bsps[scanning.numBsps++], bsp, sizeof( bsp ) );
		}
		scanning.totalBsps++;
	}
}

// which map a file from the phone was, kept as "file<tab>number" lines
static char recordText[32768];

static void Maps_ReadRecord( void ) {
	fileHandle_t	f;
	long			length;

	recordText[0] = 0;
	length = FS_SV_FOpenFileRead( va( "%s/%s", com_basegame->string, RECORD_FILE ), &f );
	if( !f ) {
		return;
	}
	if( length > (long)sizeof( recordText ) - 1 ) {
		length = sizeof( recordText ) - 1;
	}
	if( length > 0 ) {
		FS_Read( recordText, length, f );
		recordText[length] = 0;
	}
	FS_FCloseFile( f );
}

static int Maps_Recorded( const char *file ) {
	const char	*line = recordText;
	int			length = strlen( file );

	while( line && *line ) {
		if( !Q_stricmpn( line, file, length ) && line[length] == '\t' ) {
			return atoi( line + length + 1 );
		}
		line = strchr( line, '\n' );
		if( line ) {
			line++;
		}
	}
	return 0;
}

// remembers that "file" is LvL's map "id", or forgets the file when id is 0
static void Maps_Record( const char *file, int id ) {
	static char		out[sizeof( recordText ) + 128];
	const char		*line, *next;
	int				length = strlen( file ), used = 0;
	fileHandle_t	f;

	Maps_ReadRecord();
	for( line = recordText; *line; line = next ) {
		next = strchr( line, '\n' );
		next = next ? next + 1 : line + strlen( line );
		if( !Q_stricmpn( line, file, length ) && line[length] == '\t' ) {
			continue;
		}
		memcpy( out + used, line, next - line );
		used += next - line;
	}
	out[used] = 0;
	if( id ) {
		Q_strcat( out, sizeof( out ), va( "%s\t%d\n", file, id ) );
	}
	f = FS_SV_FOpenFileWrite( va( "%s/%s", com_basegame->string, RECORD_FILE ) );
	if( f ) {
		FS_Write( out, strlen( out ), f );
		FS_FCloseFile( f );
	}
}

static const char *Maps_Bare( const char *name ) {
	int i;

	for( i = 0; i < ARRAY_LEN( mapPrefixes ); i++ ) {
		int length = strlen( mapPrefixes[i] );

		if( !Q_stricmpn( name, mapPrefixes[i], length ) && name[length] ) {
			return name + length;
		}
	}
	return name;
}

// finds the pak on LvL's list: by what the phone sent, its name, or its map
static void Maps_Match( myMap_t *m ) {
	const mapEntry_t	*found = NULL;
	char				name[64];
	const char			*file = Maps_BaseName( m->pak ), *bsp;
	int					i, rank, best = 4, recorded;

	recorded = Maps_Recorded( file );
	COM_StripExtension( file, name, sizeof( name ) );
	// a map pack is only known by its name
	bsp = m->totalBsps == 1 ? m->bsps[0] : "";

	for( i = 0; i < maps.indexCount && best; i++ ) {
		const mapEntry_t *e = &maps.index[i];

		if( recorded && e->id == recorded ) {
			rank = 0;
		} else if( !Q_stricmp( e->zip, name ) ) {
			rank = 1;
		} else if( !Q_stricmp( e->zip, bsp ) ) {
			rank = 2;
		} else if( !Q_stricmp( Maps_Bare( e->zip ), Maps_Bare( name ) )
			|| !Q_stricmp( Maps_Bare( e->zip ), bsp ) ) {
			rank = 3;
		} else {
			continue;
		}
		if( rank < best ) {
			best = rank;
			found = e;
		}
	}

	if( found ) {
		m->e = *found;
		return;
	}
	memset( &m->e, 0, sizeof( m->e ) );
	m->e.rating = -2;		// nothing to show
	Q_strncpyz( m->e.title, *bsp ? bsp : name, sizeof( m->e.title ) );
	Maps_Clean( m->e.title );
}

static int QDECL Maps_ByName( const void *a, const void *b ) {
	return strcmp( a, b );
}

static int QDECL Maps_ByTitle( const void *a, const void *b ) {
	const myMap_t	*x = a, *y = b;
	int				order = Q_stricmp( x->e.title, y->e.title );

	return order ? order : strcmp( x->pak, y->pak );
}

static void Maps_ScanInstalled( void ) {
	FILE	*f;
	int		i;

	if( !maps.mine ) {
		maps.mine = malloc( MAX_MINE * sizeof( *maps.mine ) );
	}
	maps.mineCount = 0;
	if( !maps.mine ) {
		return;
	}
	scanPak = NULL;
	FS_WalkPaks( com_basegame->string, Maps_ScanFile );
	Maps_ScanEnd();

	Maps_ReadRecord();
	for( i = 0; i < maps.mineCount; i++ ) {
		myMap_t *m = &maps.mine[i];

		qsort( m->bsps, m->numBsps, sizeof( m->bsps[0] ), Maps_ByName );
		Maps_Match( m );
		f = fopen( m->pak, "rb" );
		if( f ) {
			fseek( f, 0, SEEK_END );
			m->bytes = ftell( f );
			fclose( f );
		}
	}
	qsort( maps.mine, maps.mineCount, sizeof( *maps.mine ), Maps_ByTitle );
}

// For a pack on the SD card: its maps that came with a picture, for the map
// page to go through
static void Maps_FindShots( void ) {
	const myMap_t	*m = NULL;
	int				i;

	maps.numShots = 0;
	if( maps.openMine >= 0 && maps.openMine < maps.mineCount ) {
		m = &maps.mine[maps.openMine];
	} else if( maps.detail.id ) {
		// opened from LvL's list: is it one that has been installed?
		Maps_ScanInstalled();
		for( i = 0; i < maps.mineCount && !m; i++ ) {
			if( maps.mine[i].e.id == maps.detail.id ) {
				m = &maps.mine[i];
			}
		}
	}
	if( !m ) {
		return;
	}
	for( i = 0; i < m->numBsps; i++ ) {
		if( FS_ReadFile( va( "levelshots/%s.jpg", m->bsps[i] ), NULL ) > 0
			|| FS_ReadFile( va( "levelshots/%s.tga", m->bsps[i] ), NULL ) > 0
			|| FS_ReadFile( va( "levelshots/%s.png", m->bsps[i] ), NULL ) > 0 ) {
			Q_strncpyz( maps.shots[maps.numShots++], m->bsps[i], sizeof( maps.shots[0] ) );
		}
	}
}

// removes a map's pak and what was made for it
static qboolean Maps_Delete( const myMap_t *m ) {
	qboolean	ok, music;
	int			i, j, n;

	// the game has to let go of the file first
	music = S_CloseBackgroundTrack();
	S_StopAllSounds();
	FS_ReleasePak( m->pak );
	ok = remove( m->pak ) == 0;
	if( ok ) {
		// the menu entries written for it, unless another pak has the same map
		for( i = 0; i < m->numBsps; i++ ) {
			qboolean shared = qfalse;

			for( n = 0; n < maps.mineCount && !shared; n++ ) {
				for( j = 0; j < maps.mine[n].numBsps && &maps.mine[n] != m; j++ ) {
					if( !strcmp( maps.mine[n].bsps[j], m->bsps[i] ) ) {
						shared = qtrue;
						break;
					}
				}
			}
			if( !shared ) {
				remove( Maps_OSPath( va( "scripts/mapbrowser_%s.arena", m->bsps[i] ) ) );
			}
		}
		Maps_Record( Maps_BaseName( m->pak ), 0 );
		Com_Printf( "Deleted %s\n", Maps_BaseName( m->pak ) );
	}
	FS_Restart( clc.checksumFeed );
	if( music ) {
		S_StartBackgroundTrack( "", "" );
	}
	maps.installs++;		// the menus' list of maps is out of date
	return ok;
}

/*
=======================================================================
WHAT TO ASK FOR NEXT
=======================================================================
*/

static void Maps_GridAdd( const mapEntry_t *e, int mine ) {
	gridEntry_t *g = &maps.grid[maps.gridCount++];

	g->e = *e;
	g->mine = mine;
	g->thumb = !e->id ? -1 : FS_FileExists( va( "mapcache/%d.jpg", e->id ) ) ? 1 : 0;
}

// fills the grid, or asks for the list and returns qfalse
static qboolean Maps_Resolve( void ) {
	int i;

	Maps_LoadIndex();
	// installed maps make do with whatever list there is
	if( !maps.indexTried && ( !maps.indexLoaded
		|| ( maps.view != VIEW_INSTALLED && ( Maps_IndexStale() || ( maps.type && !maps.indexTypes ) ) ) ) ) {
		maps.indexTried = qtrue;
		Maps_Message( "Loading..." );
		if( Maps_Start( XF_INDEX, cl_mapIndex->string, 0 ) || maps.view != VIEW_INSTALLED ) {
			return qfalse;
		}
		maps.failed = qfalse;
	}

	if( maps.view == VIEW_INSTALLED ) {
		Maps_ScanInstalled();
		maps.matches = maps.mineCount;
	} else if( maps.indexLoaded ) {
		Maps_Select();
	} else {
		return qfalse;
	}
	maps.gridCount = 0;
	for( i = 0; i < MAPS_PER_PAGE; i++ ) {
		int n = maps.page * MAPS_PER_PAGE + i;

		if( n >= maps.matches ) {
			break;
		}
		if( maps.view == VIEW_INSTALLED ) {
			Maps_GridAdd( &maps.mine[n].e, n );
			continue;
		}
		if( maps.ascending && maps.view == VIEW_LIST ) {
			n = maps.matches - 1 - n;
		}
		Maps_GridAdd( &maps.index[maps.results[n]], -1 );
	}
	maps.gridReady = qtrue;
	maps.dirty = qtrue;
	Maps_Message( maps.gridCount ? ""
		: maps.view == VIEW_INSTALLED ? "No maps installed yet"
		: maps.type && !maps.indexTypes ? "The map list has no game types yet" : "No maps found" );
	return qtrue;
}

static void Maps_Next( void ) {
	const char	*zip;
	int			i;

	if( !maps.open ) {
		if( maps.view == VIEW_NONE || maps.failed ) {
			return;
		}
		if( !maps.gridReady && !Maps_Resolve() ) {
			return;
		}
	}

	// everything below asks LvL
	if( Sys_Milliseconds() - siteWait < 0 ) {
		if( siteBackoff && !maps.open ) {
			for( i = 0; i < maps.gridCount; i++ ) {
				if( !maps.grid[i].thumb ) {
					Maps_Message( va( "LvL is busy, trying again in %d seconds",
						( siteWait - Sys_Milliseconds() ) / 1000 + 1 ) );
				}
			}
		}
		return;
	}
	if( !maps.open && siteBackoff && maps.gridCount ) {
		Maps_Message( "" );
	}

	if( maps.open ) {
		zip = va( "%s", Maps_Escape( maps.detail.zip ) );
		if( !maps.large ) {
			maps.large = -1;	// until it arrives
			Maps_StartSite( XF_LARGE, va( "levels/%s/%slg.jpg", zip, zip ), maps.detail.id );
		} else if( maps.wantDetails == XF_REVIEW ) {
			Maps_StartSite( XF_REVIEW, va( "review/id:%d", maps.detail.id ), maps.detail.id );
		} else if( maps.webShown >= 0 && !maps.webPicture ) {
			maps.webPicture = -1;	// until it arrives
			maps.webAsked = maps.webShown;
			Maps_StartSite( XF_SHOT, va( "levels/%s/%s%s.jpg", zip, maps.web[maps.webShown],
				maps.webSmall ? "320x240" : "lg" ), maps.detail.id );
		} else if( maps.wantWeb ) {
			Maps_StartSite( XF_SHOTS, va( "shot/id:%d", maps.detail.id ), maps.detail.id );
		} else if( maps.wantDetails == XF_META ) {
			Maps_StartSite( XF_META, va( "switchdata/zip:%s", zip ), maps.detail.id );
		}
		return;
	}

	for( i = 0; i < maps.gridCount; i++ ) {
		gridEntry_t *g = &maps.grid[i];

		if( !g->thumb ) {
			zip = va( "%s", Maps_Escape( g->e.zip ) );
			g->thumb = -1;		// until it arrives
			Maps_StartSite( XF_THUMB, va( "levels/%s/%s320x240.jpg", zip, zip ), g->e.id );
			return;
		}
	}
}

/*
=======================================================================
INSTALLING WHAT A PHONE SENT
=======================================================================
*/

// maps go into the base game, so that they are there under any mod too
static char *Maps_OSPath( const char *qpath ) {
	return FS_BuildOSPath( Cvar_VariableString( "fs_homepath" ), com_basegame->string, qpath );
}

static void Maps_Remove( const char *qpath ) {
	remove( Maps_OSPath( qpath ) );
}

fileHandle_t CL_Maps_OpenUpload( void ) {
	maps.received = qfalse;
	return FS_SV_FOpenFileWrite( va( "%s/%s", com_basegame->string, UPLOAD_TEMP ) );
}

void CL_Maps_RemoveUpload( void ) {
	Maps_Remove( UPLOAD_TEMP );
}

void CL_Maps_SendStatus( const char *status ) {
	Maps_Status( status );
}

// the file's name without folders
static const char *Maps_BaseName( const char *path ) {
	const char *p;

	for( p = path + strlen( path ); p > path && p[-1] != '/' && p[-1] != '\\'; p-- ) {
	}
	return p;
}

// what to call a pak that came as "from"
static void Maps_PakName( const char *from, const char *bsp, char *out, int size ) {
	char	name[64];
	int		i, length;

	Q_strncpyz( name, Maps_BaseName( from ), sizeof( name ) - 4 );
	length = strlen( name );
	if( length > 4 && ( !Q_stricmp( name + length - 4, ".zip" )
		|| !Q_stricmp( name + length - 4, ".pk3" ) ) ) {
		name[length - 4] = 0;
	}
	if( !name[0] || name[0] == '.' ) {
		Q_strncpyz( name, bsp, sizeof( name ) - 4 );
	}
	for( i = 0; name[i]; i++ ) {
		if( !isalnum( (byte)name[i] ) && !strchr( "._-+!()[]", name[i] ) ) {
			name[i] = '_';
		}
	}
	// keep clear of the game's own paks
	Com_sprintf( out, size, "%s%s.pk3",
		!Q_stricmpn( name, "pak", 3 ) && isdigit( (byte)name[3] ) ? "map-" : "", name );
}

/*
A map pak has no business replacing game code or settings. Returns the
reason to refuse it, or NULL, with the maps inside and whether it lists them
for the menus.
*/
static const char *Maps_CheckPak( const char *ospath, char bsps[][64], int *numBsps,
	int maxBsps, qboolean *hasArena ) {
	unzFile			zip;
	unz_file_info	info;
	char			name[MAX_QPATH * 2];
	const char		*bad = NULL;
	int				err, length;

	*numBsps = 0;
	*hasArena = qfalse;
	zip = unzOpen( ospath );
	if( !zip ) {
		return "That is not a map pak";
	}
	for( err = unzGoToFirstFile( zip ); err == UNZ_OK && !bad; err = unzGoToNextFile( zip ) ) {
		if( unzGetCurrentFileInfo( zip, &info, name, sizeof( name ), NULL, 0, NULL, 0 ) != UNZ_OK ) {
			break;
		}
		name[sizeof( name ) - 1] = 0;
		Q_strlwr( name );
		length = strlen( name );

		if( COM_CompareExtension( name, ".qvm" ) || COM_CompareExtension( name, ".dll" )
			|| COM_CompareExtension( name, ".so" ) || COM_CompareExtension( name, ".dylib" )
			|| !strcmp( name, "default.cfg" ) || !strcmp( name, "q3config.cfg" )
			|| !strcmp( name, "autoexec.cfg" ) ) {
			bad = "Not installed: the pak would replace game code or settings";
		} else if( !Q_strncmp( name, "maps/", 5 ) && length > 9
			&& !strcmp( name + length - 4, ".bsp" ) && !strchr( name + 5, '/' ) ) {
			if( *numBsps < maxBsps && length - 9 < 64 ) {
				Q_strncpyz( bsps[*numBsps], name + 5, length - 8 );
				( *numBsps )++;
			}
		} else if( !Q_strncmp( name, "scripts/", 8 )
			&& ( COM_CompareExtension( name, ".arena" ) || !strcmp( name, "scripts/arenas.txt" ) ) ) {
			*hasArena = qtrue;
		}
	}
	unzClose( zip );
	if( !bad && !*numBsps ) {
		bad = "There is no map in that file";
	}
	return bad;
}

// is "path" the file LvL has as "zip"? Browsers may add " (1)" to a name
static qboolean Maps_NamedAfter( const char *path, const char *zip ) {
	const char	*name = Maps_BaseName( path );
	int			length = strlen( zip );

	return length && !Q_stricmpn( name, zip, length )
		&& ( !name[length] || strchr( ". (", name[length] ) );
}

// the map on LvL's list that a file is named after, or NULL
static const mapEntry_t *Maps_FindZip( const char *from, const char *sent ) {
	int i;

	Maps_LoadIndex();
	for( i = 0; i < maps.indexCount; i++ ) {
		if( Maps_NamedAfter( sent, maps.index[i].zip ) || Maps_NamedAfter( from, maps.index[i].zip ) ) {
			return &maps.index[i];
		}
	}
	return NULL;
}

// moves the pak in "temp" into the game, and says how that went in "out".
// "from" is the pak's name, and "sent" the file it arrived in
static qboolean Maps_InstallPak( const char *temp, const char *from, const char *sent,
	char *out, int size ) {
	static char		bsps[16][64];
	char			pak[96];
	const char		*bad;
	int				numBsps, i, j, id;
	const char		*title;
	qboolean		hasArena, thisMap, openArena;
	fileHandle_t	f;

	bad = Maps_CheckPak( Maps_OSPath( temp ), bsps, &numBsps, ARRAY_LEN( bsps ), &hasArena );
	if( bad ) {
		Maps_Remove( temp );
		Q_strncpyz( out, bad, size );
		return qfalse;
	}

	Maps_PakName( from, bsps[0], pak, sizeof( pak ) );
	if( FS_SV_FOpenFileRead( va( "%s/%s", com_basegame->string, pak ), &f ) >= 0 && f ) {
		// never overwrite a pak
		FS_FCloseFile( f );
		Maps_Remove( temp );
		Com_sprintf( out, size, "%.60s is already there", pak );
		return qfalse;
	}
	// two calls to va() here are safe: it has two buffers
	FS_SV_Rename( va( "%s/%s", com_basegame->string, temp ),
		va( "%s/%s", com_basegame->string, pak ), qfalse );

	// is it the map whose page is open?
	thisMap = maps.open && ( Maps_NamedAfter( from, maps.detail.zip )
		|| Maps_NamedAfter( sent, maps.detail.zip ) );
	for( i = 0; i < numBsps && maps.open; i++ ) {
		for( j = 0; j < maps.numCandidates; j++ ) {
			if( !Q_stricmp( bsps[i], maps.candidates[j] ) ) {
				thisMap = qtrue;
			}
		}
	}

	// which of LvL's maps it is, if it can be told
	id = 0;
	title = "";
	if( thisMap ) {
		id = maps.detail.id;
		title = maps.detail.title;
	} else if( !maps.open ) {
		const mapEntry_t *e = Maps_FindZip( from, sent );

		if( e ) {
			id = e->id;
			title = e->title;
		}
	}

	// the menus only know a map that has an arena entry
	openArena = !Q_stricmp( com_basegame->string, "baseoa" );
	for( i = 0; i < numBsps; i++ ) {
		if( thisMap ) {
			Maps_AddCandidate( bsps[i] );
		}
		if( !hasArena && Maps_SafeName( bsps[i] ) ) {
			char entry[256];
			const char *types;

			// OpenArena has modes of its own that play on the same maps
			if( Q_stristr( bsps[i], "ctf" ) ) {
				types = openArena ? "ctf ctfelimination dd" : "ctf";
			} else {
				types = openArena ? "ffa tourney team elimination lms" : "ffa tourney team";
			}
			Com_sprintf( entry, sizeof( entry ), "{\nmap \"%s\"\nlongname \"%s\"\ntype \"%s\"\n}\n",
				bsps[i], id && numBsps == 1 ? title : bsps[i], types );

			f = FS_SV_FOpenFileWrite( va( "%s/scripts/mapbrowser_%s.arena", com_basegame->string,
				bsps[i] ) );
			if( f ) {
				FS_Write( entry, strlen( entry ), f );
				FS_FCloseFile( f );
			}
		}
	}
	if( id ) {
		Maps_Record( pak, id );
	}

	Com_Printf( "Installed %s\n", pak );
	Com_sprintf( out, size, "Installed %.60s", pak );
	return qtrue;
}

// copies the current file in a zip out to "temp"
static qboolean Maps_Unpack( unzFile zip, const char *temp ) {
	static byte		buffer[65536];
	fileHandle_t	f;
	int				n, total = 0;

	if( unzOpenCurrentFile( zip ) != UNZ_OK ) {
		return qfalse;
	}
	f = FS_SV_FOpenFileWrite( va( "%s/%s", com_basegame->string, temp ) );
	if( !f ) {
		unzCloseCurrentFile( zip );
		return qfalse;
	}
	while( ( n = unzReadCurrentFile( zip, buffer, sizeof( buffer ) ) ) > 0 ) {
		if( total > MAX_PAK - n || FS_Write( buffer, n, f ) != n ) {
			n = -1;
			break;
		}
		total += n;
	}
	FS_FCloseFile( f );
	// closing checks the data against the zip's checksum
	if( unzCloseCurrentFile( zip ) != UNZ_OK ) {
		n = -1;
	}
	if( n ) {
		Maps_Remove( temp );
	}
	return n == 0;
}

// a map pak, or a zip with map paks in it
static int Maps_InstallUpload( const char *from, char *result, int size ) {
	unzFile			zip;
	unz_file_info	info;
	char			name[MAX_QPATH * 2], lower[MAX_QPATH * 2], said[128];
	int				err, length, installed = 0, paks = 0;
	qboolean		isPak = qfalse;

	zip = unzOpen( Maps_OSPath( UPLOAD_TEMP ) );
	if( !zip ) {
		Q_strncpyz( result, "That is not a .zip or .pk3 file", size );
		return 0;
	}
	Q_strncpyz( result, "There is no map in that file", size );

	for( err = unzGoToFirstFile( zip ); err == UNZ_OK; err = unzGoToNextFile( zip ) ) {
		if( unzGetCurrentFileInfo( zip, &info, name, sizeof( name ), NULL, 0, NULL, 0 ) != UNZ_OK ) {
			break;
		}
		name[sizeof( name ) - 1] = 0;
		if( !Q_stricmpn( name, "maps/", 5 ) && COM_CompareExtension( name, ".bsp" ) ) {
			isPak = qtrue;
		}
	}
	if( isPak ) {
		unzClose( zip );
		return Maps_InstallPak( UPLOAD_TEMP, from, from, result, size ) ? 1 : 0;
	}

	for( err = unzGoToFirstFile( zip ); err == UNZ_OK && paks < MAX_PAKS; err = unzGoToNextFile( zip ) ) {
		if( unzGetCurrentFileInfo( zip, &info, name, sizeof( name ), NULL, 0, NULL, 0 ) != UNZ_OK ) {
			break;
		}
		name[sizeof( name ) - 1] = 0;
		Q_strncpyz( lower, name, sizeof( lower ) );
		Q_strlwr( lower );
		length = strlen( lower );
		// not the copies that macOS adds
		if( length < 5 || strcmp( lower + length - 4, ".pk3" ) || strstr( lower, "__macosx/" )
			|| !Q_strncmp( Maps_BaseName( lower ), "._", 2 ) ) {
			continue;
		}
		paks++;
		if( !Maps_Unpack( zip, UNPACK_TEMP ) ) {
			Q_strncpyz( said, "Could not unpack that file", sizeof( said ) );
		} else if( Maps_InstallPak( UNPACK_TEMP, name, from, said, sizeof( said ) ) ) {
			installed++;
			Q_strncpyz( result, said, size );
		}
		if( !installed ) {
			Q_strncpyz( result, said, size );
		}
	}
	unzClose( zip );
	return installed;
}

// a file from the phone has all arrived
void CL_Maps_Received( const char *name, char *result, int size ) {
	int installed = Maps_InstallUpload( name, result, size );

	Maps_Remove( UPLOAD_TEMP );

	if( installed ) {
		// let the game see the new paks; only safe while nothing is running
		if( clc.state == CA_DISCONNECTED && !com_sv_running->integer ) {
			S_StopBackgroundTrack();
			S_StopAllSounds();
			FS_Restart( clc.checksumFeed );
			maps.installs++;
		} else {
			Q_strcat( result, size, ". Restart the game to play it" );
		}
		if( maps.open ) {
			maps.installed = Maps_Installed();
			Maps_FindShots();
		}
	}
	maps.received = qtrue;
	Maps_Status( result );
	maps.dirty = qtrue;
}

/*
=======================================================================
TELLING THE MENUS
=======================================================================
*/

static void Maps_Set( const char *cvar, const char *value ) {
	Cvar_Get( cvar, "", CVAR_ROM | CVAR_TEMP );
	Cvar_Set( cvar, value );
}

static void Maps_RatingText( int rating, char *out, int size ) {
	if( rating < -1 ) {
		out[0] = 0;
	} else if( rating < 0 ) {
		Q_strncpyz( out, "-", size );
	} else {
		Com_sprintf( out, size, "%d.%02d", rating / 100, rating % 100 );
	}
}

static void Maps_Publish( void ) {
	char	rating[8];
	char	value[MAX_CVAR_VALUE_STRING];
	int		i;

	if( !maps.dirty ) {
		return;
	}
	maps.dirty = qfalse;

	Maps_Set( "maps_total", va( "%d", maps.view == VIEW_NONE || !maps.gridReady ? 0 : maps.matches ) );
	Maps_Set( "maps_page", va( "%d", maps.page ) );
	Maps_Set( "maps_message", maps.message );
	Maps_Set( "maps_installs", va( "%d", maps.installs ) );
	Maps_Set( "maps_deletes", va( "%d", maps.deletes ) );

	for( i = 0; i < MAPS_PER_PAGE; i++ ) {
		value[0] = 0;
		if( maps.gridReady && i < maps.gridCount ) {
			gridEntry_t *g = &maps.grid[i];

			Maps_RatingText( g->e.rating, rating, sizeof( rating ) );
			Com_sprintf( value, sizeof( value ), "\\i\\%d\\z\\%s\\n\\%s\\a\\%s\\r\\%s\\p\\%d",
				g->e.id, g->e.zip, g->e.title, g->e.author, rating,
				g->thumb > 0 ? 1 : 0 );
			// an installed map has its own picture to fall back on
			if( g->mine >= 0 && g->mine < maps.mineCount ) {
				Q_strcat( value, sizeof( value ), va( "\\l\\%s", maps.mine[g->mine].bsps[0] ) );
			}
		}
		Maps_Set( va( "maps_e%d", i ), value );
	}

	Maps_Set( "maps_send", maps.sendUrl );
	Maps_Set( "maps_dl", maps.status );

	if( !maps.open ) {
		Maps_Set( "maps_info", "" );
		Maps_Set( "maps_info2", "" );
		Maps_Set( "maps_info3", "" );
		Maps_Set( "maps_pics", "0" );
		Maps_Set( "maps_shots", "0" );
		return;
	}

	for( i = 0; i < maps.numShots; i++ ) {
		Maps_Set( va( "maps_pic%d", i ), maps.shots[i] );
	}
	Maps_Set( "maps_pics", va( "%d", maps.numShots ) );
	Maps_Set( "maps_shots", va( "%d", maps.webCount ) );
	Maps_Set( "maps_shotpic", va( "\\n\\%d\\p\\%d", maps.webShown, maps.webPicture ) );

	// about the file, for an installed map
	value[0] = 0;
	if( maps.openMine >= 0 && maps.openMine < maps.mineCount ) {
		const myMap_t	*m = &maps.mine[maps.openMine];
		char			names[56];

		names[0] = 0;
		for( i = 0; i < m->numBsps; i++ ) {
			Q_strcat( names, sizeof( names ), va( "%s%s", i ? ", " : "", m->bsps[i] ) );
		}
		Com_sprintf( value, sizeof( value ), "\\f\\%.60s\\l\\%s\\k\\%s\\n\\%d\\b\\%s",
			Maps_BaseName( m->pak ), m->bsps[0],
			m->bytes < 1024 * 1024 ? va( "%d KB", ( m->bytes + 1023 ) / 1024 )
				: va( "%.1f MB", m->bytes / ( 1024.0 * 1024.0 ) ),
			m->totalBsps, names );
	}
	Maps_Set( "maps_info3", value );
	Com_sprintf( value, sizeof( value ), "\\i\\%d\\z\\%s\\n\\%s\\a\\%s",
		maps.detail.id, maps.detail.zip, maps.detail.title, maps.detail.author );
	Maps_Set( "maps_info", value );
	Maps_RatingText( maps.detail.rating, rating, sizeof( rating ) );
	Com_sprintf( value, sizeof( value ), "\\r\\%s\\v\\%d\\d\\%s\\s\\%s\\t\\%s\\p\\%d\\h\\%d",
		rating, maps.detail.votes, maps.date, maps.size, maps.types, maps.large > 0 ? 1 : 0,
		maps.installed ? 1 : 0 );
	Maps_Set( "maps_info2", value );
}

/*
=======================================================================
COMMANDS
=======================================================================
*/

// drops the current request: what the screen shows is about to change
static void Maps_Interrupt( void ) {
	if( xf.type == XF_INDEX ) {
		maps.indexTried = qfalse;
	}
	Maps_EndTransfer();
}

static void Maps_SendStop( void ) {
	CL_MapSend_Stop();
	maps.sendUrl[0] = 0;
	// keep what became of a file, but not "waiting"
	if( !maps.received ) {
		Maps_Status( "" );
	}
	maps.dirty = qtrue;
}

static void Maps_Show( view_t view, int page ) {
	Maps_Interrupt();
	Maps_SendStop();
	// having failed to get a list, ask again
	if( !maps.indexLoaded ) {
		maps.indexTried = qfalse;
	}
	maps.view = view;
	maps.page = page > 0 ? page : 0;
	maps.open = qfalse;
	maps.gridReady = qfalse;
	maps.gridCount = 0;
	maps.openMine = -1;
	maps.failed = qfalse;
	maps.dirty = qtrue;
	Maps_Message( "Loading..." );
}

// 0 for every game type, or a place in the index script's TYPES from 1
static void Maps_SetType( const char *type ) {
	maps.type = Com_Clamp( 0, 30, atoi( type ) );
}

// maps_list <sort> <ascending> <page> <game type>
static void Maps_List_f( void ) {
	int sort = atoi( Cmd_Argv( 1 ) );

	maps.sort = sort >= 0 && sort < SORT_COUNT ? sort : SORT_DATE;
	maps.ascending = atoi( Cmd_Argv( 2 ) ) != 0;
	Maps_SetType( Cmd_Argv( 4 ) );
	Maps_Show( VIEW_LIST, atoi( Cmd_Argv( 3 ) ) );
}

// maps_search <text> <page> <game type>
static void Maps_Search_f( void ) {
	Q_strncpyz( maps.query, Cmd_Argv( 1 ), sizeof( maps.query ) );
	Maps_SetType( Cmd_Argv( 3 ) );
	Maps_Show( VIEW_SEARCH, atoi( Cmd_Argv( 2 ) ) );
}

// maps_installed <page>
static void Maps_Installed_f( void ) {
	Maps_Show( VIEW_INSTALLED, atoi( Cmd_Argv( 1 ) ) );
}

// removes the installed map whose page is open
static void Maps_Delete_f( void ) {
	if( !maps.open || maps.openMine < 0 || maps.openMine >= maps.mineCount ) {
		return;
	}
	if( clc.state != CA_DISCONNECTED || com_sv_running->integer ) {
		Maps_Status( "Leave the game first" );
		return;
	}
	Maps_Interrupt();
	if( Maps_Delete( &maps.mine[maps.openMine] ) ) {
		maps.openMine = -1;
		maps.deletes++;
	} else {
		Maps_Status( "Could not delete that file" );
	}
	maps.dirty = qtrue;
}

// maps_open <slot on the grid>
static void Maps_Open_f( void ) {
	int slot = atoi( Cmd_Argv( 1 ) );

	if( !maps.gridReady || slot < 0 || slot >= maps.gridCount ) {
		return;
	}
	Maps_Interrupt();
	Maps_SendStop();
	maps.open = qtrue;
	maps.detail = maps.grid[slot].e;
	maps.openMine = maps.view == VIEW_INSTALLED ? maps.grid[slot].mine : -1;
	maps.date[0] = maps.size[0] = maps.types[0] = 0;
	maps.numCandidates = 0;
	// an installed map that isn't on LvL has nothing to ask for
	maps.large = -1;
	maps.wantDetails = XF_NONE;
	maps.detailsGood = qfalse;
	if( maps.detail.id ) {
		maps.large = FS_FileExists( va( "mapcache/%d_l.jpg", maps.detail.id ) ) ? 1 : 0;
		Maps_GuessCandidates();
		if( !Maps_LoadDetails() ) {
			maps.wantDetails = XF_REVIEW;
		}
	}
	maps.installed = Maps_Installed();
	Maps_FindShots();
	// a pack that is here has pictures of its own, with the maps' names
	maps.webCount = 0;
	maps.webSmall = qfalse;
	maps.webShown = -1;
	maps.webPicture = 0;
	maps.wantWeb = maps.detail.id && maps.numShots < 2 && !Maps_LoadWebShots();
	maps.received = qfalse;
	Maps_Status( "" );
	Maps_Message( "" );
	maps.dirty = qtrue;
}

// maps_shot <number>: one of LvL's screenshots is being looked at, or -1 for none
static void Maps_Shot_f( void ) {
	int shot = atoi( Cmd_Argv( 1 ) );

	if( !maps.open || shot >= maps.webCount ) {
		return;
	}
	maps.webShown = shot;
	maps.webPicture = shot >= 0 && FS_FileExists( Maps_WebShotFile( shot ) ) ? 1 : 0;
	maps.dirty = qtrue;
}

// back from the map page to the grid
static void Maps_Back_f( void ) {
	Maps_Interrupt();
	Maps_SendStop();
	maps.open = qfalse;
	maps.gridReady = qfalse;
	maps.dirty = qtrue;
}

// lets a phone or PC send the open map's file, or from the grid any map
static void Maps_Send_f( void ) {
	if( maps.view == VIEW_NONE ) {
		return;
	}
	maps.received = qfalse;
	if( CL_MapSend_Start( maps.open ? maps.detail.id : 0, maps.open ? maps.detail.title : "Add a map",
		NULL, maps.sendUrl, sizeof( maps.sendUrl ) ) ) {
		Maps_Status( "Waiting for the file..." );
	} else {
		Maps_Status( "No Wi-Fi connection" );
	}
	maps.dirty = qtrue;
}

// offers the open installed map's file to a phone or PC
static void Maps_Share_f( void ) {
	if( !maps.open || maps.openMine < 0 || maps.openMine >= maps.mineCount ) {
		return;
	}
	maps.received = qfalse;
	if( CL_MapSend_Start( maps.detail.id, maps.detail.title, maps.mine[maps.openMine].pak,
		maps.sendUrl, sizeof( maps.sendUrl ) ) ) {
		Maps_Status( "Waiting for your phone or PC..." );
	} else {
		Maps_Status( "No Wi-Fi connection" );
	}
	maps.dirty = qtrue;
}

static void Maps_SendStop_f( void ) {
	Maps_SendStop();
}

void CL_Maps_Abort( void ) {
	Maps_Interrupt();
	if( multi ) {
		qcurl_multi_cleanup( multi );
		multi = NULL;
	}
}

static void Maps_Close_f( void ) {
	CL_Maps_Abort();
	Maps_SendStop();
	free( maps.index );
	free( maps.results );
	free( maps.mine );
	maps.index = NULL;
	maps.results = NULL;
	maps.mine = NULL;
	maps.mineCount = 0;
	maps.openMine = -1;
	maps.indexLoaded = qfalse;
	maps.indexTried = qfalse;
	maps.indexCount = 0;
	maps.matches = 0;
	maps.view = VIEW_NONE;
	maps.open = qfalse;
	maps.gridReady = qfalse;
	maps.gridCount = 0;
	maps.message[0] = 0;
	maps.dirty = qtrue;
	Maps_Publish();
}

void CL_Maps_Frame( void ) {
	// a connection takes over the card and the network
	if( maps.view != VIEW_NONE && clc.state > CA_DISCONNECTED && clc.state < CA_CINEMATIC ) {
		Maps_Close_f();
		return;
	}
	CL_MapSend_Frame();
	if( xf.type != XF_NONE ) {
		Maps_Pump();
	}
	if( xf.type == XF_NONE && maps.view != VIEW_NONE ) {
		Maps_Next();
	}
	Maps_Publish();
}

void CL_Maps_Init( void ) {
	// not saved, so that a later version can change where these point
	cl_mapSite = Cvar_Get( "cl_mapSite", "https://lvlworld.com", CVAR_PROTECTED );
	cl_mapIndex = Cvar_Get( "cl_mapIndex",
		"https://raw.githubusercontent.com/SixSilica/quake3-switch/mapindex/index.txt",
		CVAR_PROTECTED );

	Cmd_AddCommand( "maps_list", Maps_List_f );
	Cmd_AddCommand( "maps_search", Maps_Search_f );
	Cmd_AddCommand( "maps_shot", Maps_Shot_f );
	Cmd_AddCommand( "maps_installed", Maps_Installed_f );
	Cmd_AddCommand( "maps_delete", Maps_Delete_f );
	Cmd_AddCommand( "maps_open", Maps_Open_f );
	Cmd_AddCommand( "maps_back", Maps_Back_f );
	Cmd_AddCommand( "maps_send", Maps_Send_f );
	Cmd_AddCommand( "maps_share", Maps_Share_f );
	Cmd_AddCommand( "maps_send_stop", Maps_SendStop_f );
	Cmd_AddCommand( "maps_close", Maps_Close_f );
}

void CL_Maps_Shutdown( void ) {
	Maps_Close_f();

	Cmd_RemoveCommand( "maps_list" );
	Cmd_RemoveCommand( "maps_search" );
	Cmd_RemoveCommand( "maps_shot" );
	Cmd_RemoveCommand( "maps_installed" );
	Cmd_RemoveCommand( "maps_delete" );
	Cmd_RemoveCommand( "maps_open" );
	Cmd_RemoveCommand( "maps_back" );
	Cmd_RemoveCommand( "maps_send" );
	Cmd_RemoveCommand( "maps_share" );
	Cmd_RemoveCommand( "maps_send_stop" );
	Cmd_RemoveCommand( "maps_close" );
}

#else // USE_CURL

static void Maps_Unavailable_f( void ) {
	Cvar_Set( "maps_message", "This build has no internet support" );
}

void CL_Maps_Init( void ) {
	Cmd_AddCommand( "maps_list", Maps_Unavailable_f );
}

void CL_Maps_Shutdown( void ) {
	Cmd_RemoveCommand( "maps_list" );
}

void CL_Maps_Frame( void ) {
}

void CL_Maps_Abort( void ) {
}

#endif // USE_CURL
