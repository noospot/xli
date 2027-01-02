// path.c
//
// functions dealing with the image path
//
//
//
// 19891003 Copyright 1989, 1990, 1991 Jim Frost. See file "copyright.h".
//
//

#define  _POSIX_C_SOURCE  200809L

#include <dirent.h>
#include <pwd.h>

#include "xli.h"

static unsigned int NumPaths = 0;
static unsigned int NumExts = 0;
static strbyte* Paths[BUFSIZ];
static strbyte* Exts[BUFSIZ];
static const strbyte* PathToken = "path=";
static const strbyte* ExtToken = "extension=";
static bool ConfigLoaded = FALSE;
static strbyte UserConfigPath[BUFSIZ];

#define PATH_VOID 0
#define PATH_DIR 1
#define PATH_EXT  2

// d: configuration file path and extension directives
static bool readPathsAndExts( strbyte* name )
{
	FILE* f = fopen( name, "r" );
	if ( f == NULL ) {
		// perror( name );
		return ( FALSE );
	}

	strbyte line[BUFSIZ];
	unsigned int secnum = PATH_VOID;
	unsigned int linenum = 0;

	while ( fgets( line, sizeof( line ), f ) != NULL ) {
		size_t linelen = strlen( line );
		unsigned int a = 0;
		unsigned int b = 0;
		strbyte tokenbuf[BUFSIZ];
		strbyte buf[BUFSIZ];

		linenum = linenum + 1;

		// strip trailing CR/LF
		while ( linelen > 0 && ( line[linelen - 1] == '\n' || line[linelen - 1] == '\r' ) ) {
			line[linelen - 1] = '\0';
			linelen = linelen - 1;
		}

		// skip blank or comment-only lines
		while ( a < linelen && isspace( ( byte ) line[a] ) != 0 ) {
			a = a + 1;
		}
		if ( a >= linelen || line[a] == '#' ) {
			goto next_config_line;
		}

		// unescape '\' and stop at unescaped '#' comment
		while ( a < linelen && b < ( sizeof( tokenbuf ) - 1 ) ) {
			if ( line[a] == '\\' ) {
				if ( ( a + 1 ) < linelen ) {
					a = a + 1;
					tokenbuf[b] = line[a];
					b = b + 1;
				}
			} else if ( line[a] == '#' ) {
				break;
			} else {
				tokenbuf[b] = line[a];
				b = b + 1;
			}
			a = a + 1;
		}
		tokenbuf[b] = '\0';

		// trim trailing whitespace
		while ( b > 0 && isspace( ( byte ) tokenbuf[b - 1] ) != 0 ) {
			b = b - 1;
			tokenbuf[b] = '\0';
		}
		if ( b == 0 ) {
			goto next_config_line;
		}

		size_t path_tok_len = strlen( PathToken );
		size_t ext_tok_len = strlen( ExtToken );
		const strbyte* val_start = NULL;

		if ( strncmp( tokenbuf, PathToken, path_tok_len ) == 0 ) {
			secnum = PATH_DIR;
			val_start = tokenbuf + path_tok_len;
		} else if ( strncmp( tokenbuf, ExtToken, ext_tok_len ) == 0 ) {
			secnum = PATH_EXT;
			val_start = tokenbuf + ext_tok_len;
		} else {
			val_start = tokenbuf;
		}

		while ( *val_start != '\0' && isspace( ( byte ) *val_start ) != 0 ) {
			val_start = val_start + 1;
		}
		if ( *val_start == '\0' ) {
			goto next_config_line;
		}

		snprintf( buf, sizeof( buf ), "%s", val_start );

		if ( secnum == PATH_VOID ) {
			fprintf( stderr, "%s: %u: Syntax error\n", name, linenum );
			fclose( f );
			return ( TRUE );
		} else if ( secnum == PATH_DIR ) {
			if ( NumPaths < ( unsigned int ) ( BUFSIZ - 1 ) ) {
				Paths[NumPaths] = expandPath( buf );
				NumPaths = NumPaths + 1;
			} else {
				fprintf( stderr, "%s: %u: Path table overflow\n", name, linenum );
				fclose( f );
				return ( TRUE );
			}
		} else if ( secnum == PATH_EXT ) {
			if ( NumExts < ( unsigned int ) ( BUFSIZ - 1 ) ) {
				Exts[NumExts] = dupString( buf );
				NumExts = NumExts + 1;
			} else {
				fprintf( stderr, "%s: %u: Extension table overflow\n", name, linenum );
				fclose( f );
				return ( TRUE );
			}
		}

next_config_line:
		;
	}

	if ( ferror( f ) != 0 ) {
		fprintf( stderr, "%s: read error\n", name );
	}

	fclose( f );
	return ( TRUE );
}


// d: load user or system image paths and extensions once
void loadPathsAndExts( void )
{
	static int havepaths = 0;
	if ( havepaths != 0 ) {
		return;
	}

	havepaths = 1;
	ConfigLoaded = FALSE;
	memset( UserConfigPath, 0, sizeof( UserConfigPath ) );
	strbyte* homedir = NULL;

	homedir = getenv( "HOME" );
	if ( homedir == NULL || homedir[0] == '\0' ) {
		struct passwd* pw = getpwuid( getuid() );
		if ( pw == NULL ) {
			fprintf( stderr, "Cannot determine home directory.\n" );
			homedir = NULL;
		} else {
			homedir = pw->pw_dir;
		}
	}

	if ( homedir != NULL ) {
		snprintf( UserConfigPath, sizeof( UserConfigPath ), "%s/.xlirc", homedir );
		if ( access( UserConfigPath, R_OK ) == 0 ) {
			if ( readPathsAndExts( UserConfigPath ) ) {
				ConfigLoaded = TRUE;
				return;
			}
		}
	}

#ifdef SYSPATHFILE
	if ( readPathsAndExts( SYSPATHFILE ) ) {
		ConfigLoaded = TRUE;
	}
#endif
}

// d: verify dest stat entry is not a directory and is readable
static int fileIsOk( strbyte* fullname, struct stat* sbuf )
{
	unsigned int mode_fmt = ( unsigned int ) ( sbuf->st_mode & S_IFMT );
	if ( mode_fmt == ( unsigned int ) S_IFDIR ) {
		errno = EISDIR;
		return -1;
	}

	return access( fullname, R_OK );
}

// d: check candidate path and optional compressed suffixes
static int tryCandidatePath( strbyte* candidate, struct stat* sbuf )
{

	size_t cur_len;
	size_t suf_len;

	if ( stat( candidate, sbuf ) == 0 ) {
		return fileIsOk( candidate, sbuf );
	}

#ifndef NO_UNCOMPRESS

	cur_len = strlen( candidate );

	suf_len = strlen( ".Z" );
	if ( ( cur_len + suf_len + 1 ) <= ( size_t ) BUFSIZ ) {
		snprintf( candidate + cur_len, ( size_t ) BUFSIZ - cur_len, "%s", ".Z" );
		if ( stat( candidate, sbuf ) == 0 ) {
			return fileIsOk( candidate, sbuf );
		}
		candidate[cur_len] = '\0';
	}

#ifdef HAVE_GUNZIP
	int status_gz;
	suf_len = strlen( ".gz" );
	if ( ( cur_len + suf_len + 1 ) <= ( size_t ) BUFSIZ ) {
		snprintf( candidate + cur_len, ( size_t ) BUFSIZ - cur_len, "%s", ".gz" );
		status_gz = stat( candidate, sbuf );
		if ( status_gz == 0 ) {
			return fileIsOk( candidate, sbuf );
		}
		candidate[cur_len] = '\0';
	}
#endif

#ifdef HAVE_BUNZIP2
	int status_bz;
	suf_len = strlen( ".bz2" );
	if ( ( cur_len + suf_len + 1 ) <= ( size_t ) BUFSIZ ) {
		snprintf( candidate + cur_len, ( size_t ) BUFSIZ - cur_len, "%s", ".bz2" );
		status_bz = stat( candidate, sbuf );
		if ( status_bz == 0 ) {
			return fileIsOk( candidate, sbuf );
		}
		candidate[cur_len] = '\0';
	}
#endif
#endif

	return 1;
}

// d: locate an image file with name, configured paths, and extensions
// return -1 if access denied or not found, 0 if ok.
int findImage( strbyte* name, strbyte* fullname )
{
	if ( name == NULL || fullname == NULL ) {
		errno = EINVAL;
		return -1;
	}

	snprintf( fullname, ( size_t ) BUFSIZ, "%s", name );
	if ( strcmp( name, "stdin" ) == 0 ) {
		return 0;
	}

	struct stat sbuf;
	int status = tryCandidatePath( fullname, &sbuf );
	if ( status <= 0 ) {
		return status;
	}

	unsigned int p = 0;
	while ( p < NumPaths ) {
		snprintf( fullname, ( size_t ) BUFSIZ, "%s/%s", Paths[p], name );
		status = tryCandidatePath( fullname, &sbuf );
		if ( status <= 0 ) {
			return status;
		}

		unsigned int e = 0;
		while ( e < NumExts ) {
			snprintf( fullname, ( size_t ) BUFSIZ, "%s/%s%s", Paths[p], name, Exts[e] );
			status = tryCandidatePath( fullname, &sbuf );
			if ( status <= 0 ) {
				return status;
			}
			e = e + 1;
		}

		p = p + 1;
	}

	unsigned int e_ext = 0;
	while ( e_ext < NumExts ) {
		snprintf( fullname, ( size_t ) BUFSIZ, "%s%s", name, Exts[e_ext] );
		status = tryCandidatePath( fullname, &sbuf );
		if ( status <= 0 ) {
			return status;
		}
		e_ext = e_ext + 1;
	}

	errno = ENOENT;
	return -1;
}

// d: report missing user and system-wide configuration files
static void reportMissingConfigs( void )
{
	if ( UserConfigPath[0] != '\0' ) {
		fprintf( stderr, "user config %s ... not found.\n", UserConfigPath );
	}
#ifdef SYSPATHFILE
	fprintf( stderr, "system-wide config %s ... not found.\n", SYSPATHFILE );
#endif
}

// d: list entries in each configured path directory
void listImages( void )
{
	if ( NumPaths == 0 ) {
		if ( !ConfigLoaded ) {
			reportMissingConfigs();
		}
		fprintf( stderr, "No image path.\n" );
		return;
	}

	unsigned int a = 0;
	while ( a < NumPaths ) {
		printf( "%s:\n", Paths[a] );

		DIR* dir = opendir( Paths[a] );
		if ( dir == NULL ) {
			printf( "%s: %s\n", Paths[a], strerror( errno ) );
			goto next_path_dir;
		}

		errno = 0;
		struct dirent* ent = readdir( dir );
		while ( ent != NULL ) {
			if ( strcmp( ent->d_name, "." ) == 0 ||
			      strcmp( ent->d_name, ".." ) == 0 ) {
				goto next_dir_entry;
			}

			printf( "%s\n", ent->d_name );

next_dir_entry:
			ent = readdir( dir );
		}

		if ( errno != 0 ) {
			fprintf( stderr, "readdir %s: %s\n", Paths[a], strerror( errno ) );
		}

		closedir( dir );
		printf( "\n" );

next_path_dir:
		a = a + 1;
	}
}

// d: print configured image paths and extensions
void showPath( void )
{
	if ( NumPaths == 0 && NumExts == 0 ) {
		if ( !ConfigLoaded ) {
			reportMissingConfigs();
		}
		fprintf( stderr, "No image path.\n" );
		return;
	}

	if ( NumPaths == 0 ) {
		fprintf( stderr, "No image path.\n" );
	}
	if ( NumExts == 0 ) {
		fprintf( stderr, "No extensions.\n" );
	}

	if ( NumPaths != 0 ) {
		printf( "Image path:" );
		unsigned int a = 0;
		while ( a < NumPaths ) {
			printf( " %s", Paths[a] );
			a = a + 1;
		}
		printf( "\n" );
	}

	if ( NumExts != 0 ) {
		printf( "Image extensions:" );
		unsigned int e = 0;
		while ( e < NumExts ) {
			printf( " %s", Exts[e] );
			e = e + 1;
		}
		printf( "\n" );
	}
}

// d: expand tilde and environment variables in a path string
strbyte* expandPath( strbyte* p )
{
	CURRFUNC( "expandPath" );

	if ( p == NULL ) {
		return NULL;
	}

	strbyte buf1[BUFSIZ];
	strbyte buf2[BUFSIZ];
	memset( buf1, 0, sizeof( buf1 ) );
	memset( buf2, 0, sizeof( buf2 ) );

	size_t b1 = 0;
	size_t b2 = 0;
	int var = 0;

	while ( *p != '\0' ) {
		if ( isspace( ( byte ) *p ) != 0 ) {
			break;
		}

		if ( *p == '$' ) {
			var = var + 1;
		} else if ( *p == '~' ) {
			buf1[b1] = '\0';
			const strbyte* home_val = getenv( "HOME" );
			if ( home_val != NULL ) {
				size_t rem = ( size_t ) BUFSIZ - b1;
				if ( rem > 1 ) {
					snprintf( buf1 + b1, rem, "%s", home_val );
					b1 = strlen( buf1 );
				}
			} else {
				fprintf( stderr, "expandPath: HOME is unset\n" );
			}
			var = 0;
		} else if ( *p == '/' || *p == '}' ) {
			if ( var != 0 ) {
				buf1[b1] = '\0';
				buf2[b2] = '\0';
				const strbyte* env_val = getenv( buf2 );
				if ( env_val != NULL ) {
					size_t rem = ( size_t ) BUFSIZ - b1;
					if ( rem > 1 ) {
						snprintf( buf1 + b1, rem, "%s", env_val );
						b1 = strlen( buf1 );
					}
				} else {
					fprintf( stderr, "expandPath: unset variable '%s'\n", buf2 );
				}
				buf2[0] = '\0';
				b2 = 0;
				var = 0;
			}
			if ( *p == '/' ) {
				if ( ( b1 + 1 ) < ( size_t ) BUFSIZ ) {
					buf1[b1] = *p;
					b1 = b1 + 1;
				}
			}
		} else if ( var != 0 ) {
			if ( *p != '{' ) {
				if ( ( b2 + 1 ) < ( size_t ) BUFSIZ ) {
					buf2[b2] = *p;
					b2 = b2 + 1;
				}
			}
		} else {
			if ( ( b1 + 1 ) < ( size_t ) BUFSIZ ) {
				buf1[b1] = *p;
				b1 = b1 + 1;
			}
		}

		p = p + 1;
	}

	buf1[b1] = '\0';
	size_t out_len = strlen( buf1 );
	if ( out_len > 0 ) {
		strbyte* ptr = ( strbyte* ) lcalloc( ( unsigned int ) ( out_len + 1 ) );
		memcpy( ptr, buf1, out_len + 1 );
		return ptr;
	}

	return NULL;
}
