/*
=======================================================================

QR CODE

Just enough to show a server address: version 3 (29x29), error
correction level L, byte mode, mask 0. Holds up to 53 characters.
This file needs no headers.

=======================================================================
*/

#define QRS			29		// must match QR_SIZE in ui_local.h
#define QR_DATA		55		// data codewords
#define QR_ECC		15		// error correction codewords

static unsigned char	qrFixed[QRS][QRS];		// not available for data

static void QR_Set( unsigned char m[QRS][QRS], int x, int y, int dark ) {
	m[y][x] = dark ? 1 : 0;
	qrFixed[y][x] = 1;
}

// multiplication in GF(256)
static int QR_Multiply( int x, int y ) {
	int		i, z;

	z = 0;
	for( i = 7; i >= 0; i-- ) {
		z = ( z << 1 ) ^ ( ( z >> 7 ) * 0x11D );
		z ^= ( ( y >> i ) & 1 ) * x;
	}
	return z;
}

// Reed-Solomon codewords for the data
static void QR_Ecc( const unsigned char *data, unsigned char *ecc ) {
	int		gen[QR_ECC];
	int		root, factor;
	int		i, j;

	for( i = 0; i < QR_ECC; i++ ) {
		gen[i] = 0;
		ecc[i] = 0;
	}
	gen[QR_ECC - 1] = 1;
	root = 1;
	for( i = 0; i < QR_ECC; i++ ) {
		for( j = 0; j < QR_ECC; j++ ) {
			gen[j] = QR_Multiply( gen[j], root );
			if( j + 1 < QR_ECC ) {
				gen[j] ^= gen[j + 1];
			}
		}
		root = QR_Multiply( root, 2 );
	}

	for( i = 0; i < QR_DATA; i++ ) {
		factor = data[i] ^ ecc[0];
		for( j = 0; j < QR_ECC - 1; j++ ) {
			ecc[j] = ecc[j + 1];
		}
		ecc[QR_ECC - 1] = 0;
		for( j = 0; j < QR_ECC; j++ ) {
			ecc[j] ^= QR_Multiply( gen[j], factor );
		}
	}
}

static void QR_AddBits( unsigned char *data, int *length, int value, int count ) {
	int		i;

	for( i = count - 1; i >= 0; i--, (*length)++ ) {
		data[*length >> 3] |= ( ( value >> i ) & 1 ) << ( 7 - ( *length & 7 ) );
	}
}

// a finder pattern and the white border around it
static void QR_Finder( unsigned char m[QRS][QRS], int cx, int cy ) {
	int		x, y, dx, dy, d;

	for( dy = -4; dy <= 4; dy++ ) {
		for( dx = -4; dx <= 4; dx++ ) {
			x = cx + dx;
			y = cy + dy;
			if( x < 0 || y < 0 || x >= QRS || y >= QRS ) {
				continue;
			}
			d = dx < 0 ? -dx : dx;
			if( ( dy < 0 ? -dy : dy ) > d ) {
				d = dy < 0 ? -dy : dy;
			}
			QR_Set( m, x, y, d != 2 && d != 4 );
		}
	}
}

/*
=================
QR_Encode

Fills modules[y][x] with 1 for dark. Returns 0 if the text is too long.
=================
*/
int QR_Encode( const char *text, unsigned char m[QRS][QRS] ) {
	unsigned char	codewords[QR_DATA + QR_ECC];
	int				length, textlen;
	int				i, j, x, y, bit, upward;
	int				format, rem;

	for( textlen = 0; text[textlen]; textlen++ ) {
	}
	if( textlen > QR_DATA - 2 ) {
		return 0;
	}

	// the data: mode, length, the text, then padding
	for( i = 0; i < QR_DATA + QR_ECC; i++ ) {
		codewords[i] = 0;
	}
	length = 0;
	QR_AddBits( codewords, &length, 4, 4 );
	QR_AddBits( codewords, &length, textlen, 8 );
	for( i = 0; i < textlen; i++ ) {
		QR_AddBits( codewords, &length, text[i] & 255, 8 );
	}
	QR_AddBits( codewords, &length, 0, 4 );
	for( i = length >> 3, j = 0; i < QR_DATA; i++, j++ ) {
		codewords[i] = ( j & 1 ) ? 0x11 : 0xEC;
	}
	QR_Ecc( codewords, codewords + QR_DATA );

	// the fixed patterns
	for( y = 0; y < QRS; y++ ) {
		for( x = 0; x < QRS; x++ ) {
			m[y][x] = 0;
			qrFixed[y][x] = 0;
		}
	}
	for( i = 0; i < QRS; i++ ) {
		QR_Set( m, 6, i, !( i & 1 ) );
		QR_Set( m, i, 6, !( i & 1 ) );
	}
	QR_Finder( m, 3, 3 );
	QR_Finder( m, QRS - 4, 3 );
	QR_Finder( m, 3, QRS - 4 );
	for( y = -2; y <= 2; y++ ) {		// alignment pattern
		for( x = -2; x <= 2; x++ ) {
			QR_Set( m, 22 + x, 22 + y, x == -2 || x == 2 || y == -2 || y == 2 || ( !x && !y ) );
		}
	}

	// format information: level L, mask 0
	format = 1 << 3;
	rem = format << 10;
	for( i = 14; i >= 10; i-- ) {
		if( rem & ( 1 << i ) ) {
			rem ^= 0x537 << ( i - 10 );
		}
	}
	format = ( ( format << 10 ) | rem ) ^ 0x5412;
	for( i = 0; i <= 5; i++ ) {
		QR_Set( m, 8, i, ( format >> i ) & 1 );
	}
	QR_Set( m, 8, 7, ( format >> 6 ) & 1 );
	QR_Set( m, 8, 8, ( format >> 7 ) & 1 );
	QR_Set( m, 7, 8, ( format >> 8 ) & 1 );
	for( i = 9; i < 15; i++ ) {
		QR_Set( m, 14 - i, 8, ( format >> i ) & 1 );
	}
	for( i = 0; i < 8; i++ ) {
		QR_Set( m, QRS - 1 - i, 8, ( format >> i ) & 1 );
	}
	for( i = 8; i < 15; i++ ) {
		QR_Set( m, 8, QRS - 15 + i, ( format >> i ) & 1 );
	}
	QR_Set( m, 8, QRS - 8, 1 );

	// the codewords, up and down two columns at a time from the right
	bit = 0;
	upward = 1;
	for( x = QRS - 1; x > 0; x -= 2, upward = !upward ) {
		if( x == 6 ) {
			x--;		// the timing column
		}
		for( i = 0; i < QRS; i++ ) {
			y = upward ? QRS - 1 - i : i;
			for( j = 0; j < 2; j++ ) {
				if( qrFixed[y][x - j] ) {
					continue;
				}
				if( bit < ( QR_DATA + QR_ECC ) * 8 ) {
					m[y][x - j] = ( codewords[bit >> 3] >> ( 7 - ( bit & 7 ) ) ) & 1;
					bit++;
				}
				m[y][x - j] ^= !( ( x - j + y ) & 1 );		// mask 0
			}
		}
	}
	return 1;
}
