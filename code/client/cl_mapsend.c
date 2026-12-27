/*
===========================================================================
cl_mapsend.c -- "Send to Switch" and sharing a map

While the map browser's send screen is open, this serves one small web page on
the local network. A phone that scans the screen's QR code gets the page,
downloads the map from LvL as usual, and sends the file back to the game.

For an installed map it instead offers that one .pk3 to download.

It only listens while that screen is open, only answers private network
addresses, and the address has a random part that only the screen shows.
===========================================================================
*/

#include "client.h"

#if defined(USE_CURL) && !defined(_WIN32)

#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>

#define FIRST_PORT		8642
#define PORTS			8
#define SEND_CLIENTS		8		// browsers open spare connections
#define MAX_HEADER		4096
#define MAX_UPLOAD		( 512 * 1024 * 1024 )
#define PER_FRAME		( 2 * 1024 * 1024 )		// so the screen keeps drawing
#define IDLE_TIME		60000
#define CHUNK			65536

#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL	0
#endif

typedef struct {
	int				sock;			// -1 when free
	int				lastTime;

	char			header[MAX_HEADER];
	int				headerLength;

	qboolean		uploading;
	int				expected;
	int				received;
	fileHandle_t	file;
	char			name[96];

	char			*reply;			// NULL until there is something to send
	int				replyLength;
	int				replySent;

	FILE			*source;		// the map being downloaded, after the header
	int				sourceRead;
	qboolean		closing;		// all sent, waiting for the other end
} client_t;

static struct {
	int			sock;				// listening, -1 when stopped
	client_t	clients[SEND_CLIENTS];
	char		token[12];
	int			mapId;
	char		title[48];
	char		file[MAX_OSPATH];	// the map on offer, or "" when receiving
	char		fileName[96];
	int			fileSize;
	qboolean	delivered;			// it has been downloaded once
} server = { -1 };

static void MapSend_NonBlocking( int sock ) {
	fcntl( sock, F_SETFL, fcntl( sock, F_GETFL, 0 ) | O_NONBLOCK );
}

// the address of this device on the local network, or 0
static unsigned int MapSend_Address( void ) {
#ifdef __SWITCH__
	return Sys_LocalAddress();
#else
	struct sockaddr_in	address;
	socklen_t			length = sizeof( address );
	unsigned int		result = 0;
	int					sock;

	// connecting a UDP socket picks the route without sending anything
	sock = socket( AF_INET, SOCK_DGRAM, 0 );
	if( sock < 0 ) {
		return 0;
	}
	memset( &address, 0, sizeof( address ) );
	address.sin_family = AF_INET;
	address.sin_port = htons( 9 );
	address.sin_addr.s_addr = htonl( 0x0A010101 );
	if( !connect( sock, (struct sockaddr *)&address, sizeof( address ) )
		&& !getsockname( sock, (struct sockaddr *)&address, &length ) ) {
		result = address.sin_addr.s_addr;
	}
	close( sock );
	return result;
#endif
}

static qboolean MapSend_IsLocal( unsigned int address ) {
	unsigned int a = ntohl( address );

	return ( a >> 24 ) == 10 || ( a >> 24 ) == 127 || ( a >> 20 ) == 0xAC1
		|| ( a >> 16 ) == 0xC0A8 || ( a >> 16 ) == 0xA9FE;
}

static void MapSend_Drop( client_t *c ) {
	if( c->sock < 0 ) {
		return;
	}
	if( c->source ) {
		int i, others = 0;

		fclose( c->source );
		c->source = NULL;
		// browsers may drop one connection and fetch on another
		for( i = 0; i < SEND_CLIENTS; i++ ) {
			others += server.clients[i].source != NULL;
		}
		if( !others ) {
			CL_Maps_SendStatus( server.delivered ? va( "Sent %s", server.fileName )
				: "The download stopped. Try again" );
		}
	}
	if( c->file ) {
		FS_FCloseFile( c->file );
		c->file = 0;
		CL_Maps_RemoveUpload();
		CL_Maps_SendStatus( "The file did not all arrive. Try again" );
	}
	close( c->sock );
	free( c->reply );
	c->reply = NULL;
	c->sock = -1;
}

static void MapSend_Reply( client_t *c, const char *status, const char *type, const char *body ) {
	int size = strlen( body ) + 256;

	c->reply = malloc( size );
	if( !c->reply ) {
		MapSend_Drop( c );
		return;
	}
	Com_sprintf( c->reply, size, "HTTP/1.1 %s\r\nContent-Type: %s; charset=utf-8\r\n"
		"Content-Length: %d\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n%s",
		status, type, (int)strlen( body ), body );
	c->replyLength = strlen( c->reply );
	c->replySent = 0;
}

#define PAGE_HEAD( name ) \
	"<!DOCTYPE html><meta charset=\"utf-8\">" \
	"<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">" \
	"<title>" name "</title>" \
	"<style>body{font:18px sans-serif;background:#111;color:#eee;max-width:30em;margin:1.5em auto;padding:0 1em}" \
	"a{color:#fc3}input{font:inherit;max-width:100%%}" \
	"button,a.b{font:inherit;background:#a00;color:#fff;border:0;border-radius:6px;padding:.6em 1.2em}" \
	"a.b{display:inline-block;text-decoration:none}" \
	"button:disabled{background:#555}</style>"

static void MapSend_Escape( const char *in, char *out, int size ) {
	int length = 0;

	for( ; *in && length < size - 7; in++ ) {
		if( *in == '<' || *in == '>' || *in == '&' || *in == '"' ) {
			Com_sprintf( out + length, 7, "&#%d;", *in );
			length += strlen( out + length );
		} else {
			out[length++] = *in;
		}
	}
	out[length] = 0;
}

static void MapSend_Page( client_t *c ) {
	static char	page[3072];
	char		title[256], steps[256];

	MapSend_Escape( server.title, title, sizeof( title ) );

	// from a map's page there is something to download first
	if( server.mapId > 0 ) {
		Com_sprintf( steps, sizeof( steps ),
			"<p>1. <a href=\"https://lvlworld.com/download/id:%d\" target=\"_blank\" rel=\"noopener\">"
			"Download the map from LvL</a></p>"
			"<p>2. Choose the file you downloaded:", server.mapId );
	} else {
		Q_strncpyz( steps, "<p>Choose a map file (.zip or .pk3):", sizeof( steps ) );
	}

	Com_sprintf( page, sizeof( page ),
		PAGE_HEAD( "Send to Switch" )
		"<h2>%s</h2>"
		"%s<br><input type=\"file\" id=\"f\"></p>"
		"<p><button id=\"b\">Send to Switch</button></p>"
		"<p id=\"s\"></p>"
		"%s"
		"<script>"
		"var f=document.getElementById('f'),b=document.getElementById('b'),s=document.getElementById('s');"
		"b.onclick=function(){"
		"var file=f.files[0];if(!file){s.textContent='Choose a file first';return}"
		"var x=new XMLHttpRequest();"
		"x.open('POST',location.pathname+'/upload?name='+encodeURIComponent(file.name));"
		"x.upload.onprogress=function(e){if(e.lengthComputable)s.textContent='Sending '+Math.round(100*e.loaded/e.total)+'%%'};"
		"x.onload=function(){s.textContent=x.responseText;b.disabled=false};"
		"x.onerror=function(){s.textContent='Could not reach the Switch. Is its screen still open?';b.disabled=false};"
		"b.disabled=true;s.textContent='Sending...';x.send(file)}"
		"</script>",
		title, steps,
		server.mapId > 0 ? "<p><small>Map data from ..::LvL (lvlworld.com)</small></p>" : "" );
	MapSend_Reply( c, "200 OK", "text/html", page );
}

static void MapSend_SharePage( client_t *c ) {
	static char	page[3072];
	char		title[256], name[512], lvl[384], size[32];

	MapSend_Escape( server.title, title, sizeof( title ) );
	MapSend_Escape( server.fileName, name, sizeof( name ) );
	if( server.fileSize < 1024 * 1024 ) {
		Com_sprintf( size, sizeof( size ), "%d KB", ( server.fileSize + 1023 ) / 1024 );
	} else {
		Com_sprintf( size, sizeof( size ), "%.1f MB", server.fileSize / ( 1024.0 * 1024.0 ) );
	}
	lvl[0] = 0;
	if( server.mapId > 0 ) {
		Com_sprintf( lvl, sizeof( lvl ),
			"<p><a href=\"https://lvlworld.com/review/id:%d\" target=\"_blank\" rel=\"noopener\">"
			"See it on LvL</a></p><p><small>Map data from ..::LvL (lvlworld.com)</small></p>", server.mapId );
	}
	Com_sprintf( page, sizeof( page ),
		PAGE_HEAD( "Map from your Switch" )
		"<h2>%s</h2><p>%s<br>%s</p>"
		"<p><a class=\"b\" href=\"%s/file\" download>Download</a></p>%s",
		title, name, size, server.token, lvl );
	MapSend_Reply( c, "200 OK", "text/html", page );
}

// the header of the download; MapSend_Send follows it with the file
static void MapSend_Download( client_t *c, qboolean headOnly ) {
	char	plain[96], encoded[288];
	int		i, length = 0;

	for( i = 0; server.fileName[i]; i++ ) {
		int ch = (byte)server.fileName[i];

		plain[i] = ch >= 32 && ch < 127 && ch != '"' && ch != '\\' ? ch : '_';
		if( isalnum( ch ) || ch == '.' || ch == '-' || ch == '_' ) {
			encoded[length++] = ch;
		} else {
			Com_sprintf( encoded + length, 4, "%%%02X", ch );
			length += 3;
		}
	}
	plain[i] = 0;
	encoded[length] = 0;

	c->reply = malloc( CHUNK );
	if( !c->reply ) {
		MapSend_Drop( c );
		return;
	}
	if( !headOnly ) {
		c->source = Sys_FOpen( server.file, "rb" );
		if( !c->source ) {
			free( c->reply );
			MapSend_Reply( c, "404 Not Found", "text/plain", "Could not read the file" );
			return;
		}
	}
	Com_sprintf( c->reply, CHUNK, "HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\n"
		"Content-Length: %d\r\nContent-Disposition: attachment; filename=\"%s\"; filename*=UTF-8''%s\r\n"
		"Cache-Control: no-store\r\nConnection: close\r\n\r\n", server.fileSize, plain, encoded );
	c->replyLength = strlen( c->reply );
	c->replySent = 0;
}

// "%20" and the like, in place
static void MapSend_Decode( char *text ) {
	char *out = text;

	while( *text ) {
		if( *text == '%' && isxdigit( (byte)text[1] ) && isxdigit( (byte)text[2] ) ) {
			char hex[3] = { text[1], text[2], 0 };

			*out++ = strtol( hex, NULL, 16 );
			text += 3;
		} else {
			*out++ = *text++;
		}
	}
	*out = 0;
}

static void MapSend_Finish( client_t *c ) {
	char	result[256];

	FS_FCloseFile( c->file );
	c->file = 0;
	c->uploading = qfalse;
	CL_Maps_Received( c->name, result, sizeof( result ) );
	// installing can take a moment, which should not count against the phone
	c->lastTime = Sys_Milliseconds();
	MapSend_Reply( c, "200 OK", "text/plain", result );
}

static qboolean MapSend_Write( client_t *c, const void *data, int length ) {
	if( length > c->expected - c->received ) {
		length = c->expected - c->received;
	}
	if( length > 0 && FS_Write( data, length, c->file ) != length ) {
		FS_FCloseFile( c->file );
		c->file = 0;
		c->uploading = qfalse;
		CL_Maps_RemoveUpload();
		CL_Maps_SendStatus( "The SD card is full" );
		MapSend_Reply( c, "507 Insufficient Storage", "text/plain", "The SD card is full" );
		return qfalse;
	}
	c->received += length;
	if( c->received >= c->expected ) {
		MapSend_Finish( c );
		return qfalse;
	}
	CL_Maps_SendStatus( va( "Receiving... %d%%", (int)( 100.0 * c->received / c->expected ) ) );
	return qtrue;
}

// the header has all arrived; "body" is what came along with it
static void MapSend_Request( client_t *c, const char *body, int bodyLength ) {
	char		method[8], path[256], *name;
	const char	*p;
	int			i;

	if( sscanf( c->header, "%7s %255s", method, path ) != 2 || path[0] != '/'
		|| strncmp( path + 1, server.token, strlen( server.token ) ) ) {
		MapSend_Reply( c, "404 Not Found", "text/plain", "Not found" );
		return;
	}
	p = path + 1 + strlen( server.token );

	// sharing a map takes nothing in
	if( server.file[0] ) {
		if( !strcmp( method, "GET" ) && !*p ) {
			MapSend_SharePage( c );
		} else if( ( !strcmp( method, "GET" ) || !strcmp( method, "HEAD" ) ) && !strcmp( p, "/file" ) ) {
			MapSend_Download( c, !strcmp( method, "HEAD" ) );
		} else {
			MapSend_Reply( c, "404 Not Found", "text/plain", "Not found" );
		}
		return;
	}

	if( !strcmp( method, "GET" ) && !*p ) {
		MapSend_Page( c );
		return;
	}
	if( strcmp( method, "POST" ) || strncmp( p, "/upload", 7 ) ) {
		MapSend_Reply( c, "404 Not Found", "text/plain", "Not found" );
		return;
	}
	for( i = 0; i < SEND_CLIENTS; i++ ) {
		if( server.clients[i].uploading ) {
			MapSend_Reply( c, "409 Conflict", "text/plain", "Another file is still arriving" );
			return;
		}
	}

	name = strstr( p, "?name=" );
	Q_strncpyz( c->name, name ? name + 6 : "map.zip", sizeof( c->name ) );
	MapSend_Decode( c->name );

	p = Q_stristr( c->header, "\nContent-Length:" );
	c->expected = p ? atoi( p + 16 ) : 0;
	if( c->expected <= 0 || c->expected > MAX_UPLOAD ) {
		MapSend_Reply( c, "413 Payload Too Large", "text/plain", "That file can't be sent" );
		return;
	}
	c->file = CL_Maps_OpenUpload();
	if( !c->file ) {
		MapSend_Reply( c, "500 Internal Server Error", "text/plain", "Could not write to the SD card" );
		return;
	}
	c->uploading = qtrue;
	c->received = 0;
	CL_Maps_SendStatus( "Receiving..." );

	if( Q_stristr( c->header, "\nExpect: 100-continue" ) ) {
		const char *go = "HTTP/1.1 100 Continue\r\n\r\n";

		send( c->sock, go, strlen( go ), MSG_NOSIGNAL );
	}
	if( bodyLength > 0 ) {
		MapSend_Write( c, body, bodyLength );
	}
}

static void MapSend_Send( client_t *c ) {
	int sent = 0, n;

	while( sent < PER_FRAME ) {
		if( c->replySent >= c->replyLength ) {
			if( !c->source || c->sourceRead >= server.fileSize ) {
				break;
			}
			n = fread( c->reply, 1, CHUNK, c->source );
			if( n <= 0 ) {
				MapSend_Drop( c );
				return;
			}
			c->replyLength = n;
			c->replySent = 0;
			c->sourceRead += n;
		}
		n = send( c->sock, c->reply + c->replySent, c->replyLength - c->replySent, MSG_NOSIGNAL );
		if( n > 0 ) {
			c->replySent += n;
			sent += n;
			c->lastTime = Sys_Milliseconds();
		} else if( n < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR ) {
			MapSend_Drop( c );
			return;
		} else {
			break;
		}
	}

	if( c->replySent < c->replyLength || ( c->source && c->sourceRead < server.fileSize ) ) {
		if( c->source && sent && c->sourceRead ) {
			CL_Maps_SendStatus( va( "Sending... %d%%", (int)( 100.0
				* ( c->sourceRead - ( c->replyLength - c->replySent ) ) / server.fileSize ) ) );
		}
		return;
	}
	shutdown( c->sock, SHUT_WR );
	if( !c->source ) {
		MapSend_Drop( c );
		return;
	}
	// closing at once could cut off the end of a download
	fclose( c->source );
	c->source = NULL;
	c->closing = qtrue;
	server.delivered = qtrue;
	CL_Maps_SendStatus( va( "Sent %s", server.fileName ) );
}

static void MapSend_Client( client_t *c ) {
	static byte	buffer[65536];
	int			taken = 0, n;

	if( c->closing ) {
		n = recv( c->sock, buffer, sizeof( buffer ), 0 );
		if( !n || ( n < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR )
			|| Sys_Milliseconds() - c->lastTime > IDLE_TIME ) {
			MapSend_Drop( c );
		}
		return;
	}

	while( c->sock >= 0 && !c->reply && taken < PER_FRAME ) {
		if( c->uploading ) {
			n = recv( c->sock, buffer, sizeof( buffer ), 0 );
		} else {
			n = recv( c->sock, c->header + c->headerLength, MAX_HEADER - 1 - c->headerLength, 0 );
		}
		if( n < 0 && ( errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR ) ) {
			break;
		}
		if( n <= 0 ) {
			MapSend_Drop( c );
			return;
		}
		taken += n;
		c->lastTime = Sys_Milliseconds();

		if( c->uploading ) {
			if( !MapSend_Write( c, buffer, n ) ) {
				break;
			}
		} else {
			char *end;

			c->headerLength += n;
			c->header[c->headerLength] = 0;
			end = strstr( c->header, "\r\n\r\n" );
			if( end ) {
				const char	*body = end + 4;
				int			length = c->header + c->headerLength - body;

				end[2] = 0;
				MapSend_Request( c, body, length );
			} else if( c->headerLength >= MAX_HEADER - 1 ) {
				MapSend_Drop( c );
				return;
			}
		}
	}

	if( c->sock >= 0 && c->reply ) {
		MapSend_Send( c );
	}

	if( c->sock >= 0 && Sys_Milliseconds() - c->lastTime > IDLE_TIME ) {
		MapSend_Drop( c );
	}
}

void CL_MapSend_Frame( void ) {
	struct sockaddr_in	address;
	socklen_t			length;
	int					i, sock;

	if( server.sock < 0 ) {
		return;
	}

	for( ;; ) {
		length = sizeof( address );
		sock = accept( server.sock, (struct sockaddr *)&address, &length );
		if( sock < 0 ) {
			break;
		}
		for( i = 0; i < SEND_CLIENTS && server.clients[i].sock >= 0; i++ ) {
		}
		if( i == SEND_CLIENTS || !MapSend_IsLocal( address.sin_addr.s_addr ) ) {
			close( sock );
			continue;
		}
		MapSend_NonBlocking( sock );
		if( server.file[0] ) {
			// a roomier buffer, as this is only topped up once a frame
			int size = 256 * 1024;

			setsockopt( sock, SOL_SOCKET, SO_SNDBUF, &size, sizeof( size ) );
		}
		memset( &server.clients[i], 0, sizeof( server.clients[i] ) );
		server.clients[i].sock = sock;
		server.clients[i].lastTime = Sys_Milliseconds();
	}

	for( i = 0; i < SEND_CLIENTS; i++ ) {
		if( server.clients[i].sock >= 0 ) {
			MapSend_Client( &server.clients[i] );
		}
	}
}

void CL_MapSend_Stop( void ) {
	int i;

	if( server.sock < 0 ) {
		return;
	}
	for( i = 0; i < SEND_CLIENTS; i++ ) {
		MapSend_Drop( &server.clients[i] );
	}
	close( server.sock );
	server.sock = -1;
}

// starts serving the page for a map, and gives the address for the QR code;
// with "file" the page offers that file, and otherwise it takes one
qboolean CL_MapSend_Start( int mapId, const char *title, const char *file, char *url, int size ) {
	struct sockaddr_in	address;
	unsigned int		ip, random;
	const byte			*b;
	int					i, port, on = 1;

	CL_MapSend_Stop();
	url[0] = 0;

	ip = MapSend_Address();
	if( !ip || ( ntohl( ip ) >> 24 ) == 127 || !MapSend_IsLocal( ip ) ) {
		return qfalse;
	}

	server.sock = socket( AF_INET, SOCK_STREAM, IPPROTO_TCP );
	if( server.sock < 0 ) {
		return qfalse;
	}
	setsockopt( server.sock, SOL_SOCKET, SO_REUSEADDR, &on, sizeof( on ) );
	memset( &address, 0, sizeof( address ) );
	address.sin_family = AF_INET;
	address.sin_addr.s_addr = htonl( INADDR_ANY );
	for( port = FIRST_PORT; port < FIRST_PORT + PORTS; port++ ) {
		address.sin_port = htons( port );
		if( !bind( server.sock, (struct sockaddr *)&address, sizeof( address ) ) ) {
			break;
		}
	}
	if( port == FIRST_PORT + PORTS || listen( server.sock, SEND_CLIENTS ) ) {
		close( server.sock );
		server.sock = -1;
		return qfalse;
	}
	MapSend_NonBlocking( server.sock );

	for( i = 0; i < SEND_CLIENTS; i++ ) {
		server.clients[i].sock = -1;
	}
	Com_RandomBytes( (byte *)&random, sizeof( random ) );
	Com_sprintf( server.token, sizeof( server.token ), "%08x", random );
	server.mapId = mapId;
	Q_strncpyz( server.title, title, sizeof( server.title ) );
	server.file[0] = 0;
	server.fileName[0] = 0;
	server.fileSize = 0;
	server.delivered = qfalse;
	if( file ) {
		const char	*slash = strrchr( file, '/' );
		FILE		*f = Sys_FOpen( file, "rb" );

		Q_strncpyz( server.file, file, sizeof( server.file ) );
		Q_strncpyz( server.fileName, slash ? slash + 1 : file, sizeof( server.fileName ) );
		if( f ) {
			if( !fseek( f, 0, SEEK_END ) ) {
				server.fileSize = ftell( f );
			}
			fclose( f );
		}
	}

	b = (const byte *)&ip;
	Com_sprintf( url, size, "http://%d.%d.%d.%d:%d/%s", b[0], b[1], b[2], b[3], port, server.token );
	return qtrue;
}

#else // !USE_CURL || _WIN32

qboolean CL_MapSend_Start( int mapId, const char *title, const char *file, char *url, int size ) {
	url[0] = 0;
	return qfalse;
}

void CL_MapSend_Stop( void ) {
}

void CL_MapSend_Frame( void ) {
}

#endif
