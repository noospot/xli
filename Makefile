# xli Makefile
# 


# optional images filetypes (1 = enable, 0 = disable)
HAS_JPEG = 1
HAS_PNG  = 1
HAS_TIFF = 1
HAS_WEBP = 1
HAS_EXIF = 1

# packed streams support (1 = enable, 0 = disable)
HAVE_GUNZIP   = 1
# - HAVE_BUNZIP2:  use bunzip2 -c on .bz2 files
HAVE_BUNZIP2  = 0
# - NO_UNCOMPRESS: disable pipe-based decompression (.Z / .gz / .bz2)
NO_UNCOMPRESS = 0



MISC_DEFINES=
PKG_CONFIG=pkg-config
SYSPATHFILE=/etc/xlirc
INSTALLDIR=/usr/bin
SHELL= /bin/sh
MAKE= make
STD_CC= gcc
GCC= gcc
CC= gcc
CP= cp
LN= ln -s
RM= rm -f
MV= mv -f
LIBS= -lX11 -lm -lXext

ifeq ($(HAS_JPEG),1)
	CPPFLAGS += -DHAS_JPEG `$(PKG_CONFIG) --cflags libjpeg`
	LIBS     += `$(PKG_CONFIG) --libs libjpeg`
	OPT_SRCS += jpeg.c
	OPT_OBJS += jpeg.o
endif

ifeq ($(HAS_PNG),1)
#	CPPFLAGS += -DHAS_PNG `$(PKG_CONFIG) --cflags libpng`
# subst to hide libpng related warnings
	CPPFLAGS += -DHAS_PNG $(subst -I,-isystem ,$(shell $(PKG_CONFIG) --cflags libpng))
	LIBS     += `$(PKG_CONFIG) --libs libpng`
	OPT_SRCS += png.c
	OPT_OBJS += png.o
endif

ifeq ($(HAS_TIFF),1)
	CPPFLAGS += -DHAS_TIFF
	LIBS     += -ltiff
	OPT_SRCS += tiff.c
	OPT_OBJS += tiff.o
endif

ifeq ($(HAS_WEBP),1)
	CPPFLAGS += -DHAS_WEBP
	LIBS     += -lwebp -lwebpdemux
	OPT_SRCS += webp.c
	OPT_OBJS += webp.o
endif

ifeq ($(HAS_EXIF),1)
	CPPFLAGS += -DHAS_EXIF
	LIBS     += -lexif
	OPT_SRCS += exif.c
	OPT_OBJS += exif.o
endif


ifeq ($(HAVE_GUNZIP),1)
	MISC_DEFINES += -DHAVE_GUNZIP
endif

ifeq ($(HAVE_BUNZIP2),1)
	MISC_DEFINES += -DHAVE_BUNZIP2
endif

ifeq ($(NO_UNCOMPRESS),1)
	MISC_DEFINES += -DNO_UNCOMPRESS
endif

GCCFLAGS= -fstrength-reduce -finline-functions
# CFLAGS += -std=c99 -D_POSIX_C_SOURCE=200809L 
CFLAGS += -Wall -Wextra  -DSYSPATHFILE=\"$(SYSPATHFILE)\" $(OPTIONALFLAGS) $(EXTRAFLAGS) $(GCCFLAGS) $(MISC_DEFINES)

MISC= Makefile.std README ABOUTGAMMA CHANGES TODO INSTALL xli.1 xliguide.txt 

BINMISC= chkgamma.jpg

INCS= cmuwmrast.h copyright.h fbm.h g3.h gif.h image.h imagetypes.h \
      img.h kljcpyrght.h mac.h mcidas.h mrmcpyrght.h options.h \
      pbm.h rle.h sunraster.h tgncpyrght.h xli.h xwd.h mit.cpyrght rgbtab.h \
      tga.h bmp.h ddxli.h

SRCS1= bright.c clip.c cmuwmrast.c compact.c dither.c faces.c fbm.c \
       fill.c g3.c gif.c halftone.c imagetypes.c img.c mac.c  \
       merge.c misc.c new.c options.c path.c pbm.c pcx.c \
       reduce.c rle.c rlelib.c root.c rotate.c send.c sgi.c smooth.c \
       sunraster.c value.c window.c xbm.c xli.c \
       xpm.c xwd.c zio.c zoom.c ddxli.c tga.c bmp.c $(OPT_SRCS)

OBJS1= bright.o clip.o cmuwmrast.o compact.o dither.o faces.o fbm.o \
       fill.o g3.o gif.o halftone.o imagetypes.o img.o mac.o  \
       merge.o misc.o new.o options.o path.o pbm.o pcx.o \
       reduce.o rle.o rlelib.o root.o rotate.o send.o sgi.o smooth.o \
       sunraster.o value.o window.o xbm.o xli.o \
       xpm.o xwd.o zio.o zoom.o ddxli.o tga.o bmp.o $(OPT_OBJS)


ALLTXT= $(MISC) $(INCS) $(SRCS1)

ALL= $(ALLTXT) $(BINMISC)

# standard build with gcc
std:
	@echo "Building standard distribution."
	@$(MAKE) all CC=$(GCC) EXTRAFLAGS="$(GCCFLAGS)"


#install: $(SYSPATHFILE)
#	$(RM) $(INSTALLDIR)/xli
#	$(CP) xli $(INSTALLDIR)/xli


xli: $(OBJS1)
	$(GCC) $(CFLAGS) $(CPPFLAGS) $(LDFLAGS) $(GCCFLAGS) -o xli $(OBJS1) $(LIBS)

all: xli


.PHONY: clean
clean:
	$(RM) *.o *~ xli *.tar *.tar.gz *.orig
	$(RM) -r debian/xli debian/tmp debian/.debhelper
	$(RM) debian/files debian/*.substvars debian/*.debhelper* debian/debhelper-build-stamp
	
	
.PHONY: style
style:
	astyle --style=1tbs --add-one-line-braces --indent=tab=6 --attach-extern-c --indent-switches --attach-closing-while --indent-preproc-block --min-conditional-indent=1 -D --align-pointer=type -n *.c *.h

	
	
.PHONY: debian
debian:
	dpkg-buildpackage -rfakeroot -D -b -uc

$(SYSPATHFILE):
	@echo "*** Creating default $(SYSPATHFILE) since none found."
	@echo "*** See the xli manual page about the contents "
	@echo "*** $(SYSPATHFILE) could have."
	cp /dev/null $(SYSPATHFILE)
	echo "path= ~/Images" \
		>> $(SYSPATHFILE)
	echo "extension=.bmp .gif .itc .jpg .jpeg .ras .rle .sgi .sun .tga .tif .tiff .pbm .pcx .pgm .ppm .webp .xbm .xpm .xwd" \
		>>$(SYSPATHFILE)

# text manual
xli.txt: xli.1
	$(RM) xli.txt
	nroff -man -Tascii xli.1 | col -b > xli.txt

# Devel compiler flags
# Enforce ISO C99 standard compliance
DEVEL_CFLAGS  = -std=c99
# Expose POSIX.1-2008 functions and types
DEVEL_CFLAGS += -D_POSIX_C_SOURCE=200809L
# Enable standard set of common compiler warnings
DEVEL_CFLAGS += -Wall
# Enable extra warnings not covered by -Wall
DEVEL_CFLAGS += -Wextra
# Require explicit parameter types in function declarations
DEVEL_CFLAGS += -Wstrict-prototypes
# Warn on K&R-style function definitions without parameter types
DEVEL_CFLAGS += -Wold-style-definition
# Warn when a local variable hides another variable in an outer scope
DEVEL_CFLAGS += -Wshadow
# Warn if a function marked 'inline' cannot actually be inlined
DEVEL_CFLAGS += -Winline
# Warn if compiling requires padding to align struct fields
DEVEL_CFLAGS += -Wpadded
# Warn if string literals exceed ISO C99 minimum length limits
DEVEL_CFLAGS += -Woverlength-strings
# Warn when functions are not protected by stack smashing guards
DEVEL_CFLAGS += -Wstack-protector
# Warn if the 'long long' type is used
DEVEL_CFLAGS += -Wlong-long
# Enable AddressSanitizer to detect memory leaks and out-of-bounds bugs
DEVEL_CFLAGS += -fsanitize=address
# Enable UndefinedBehaviorSanitizer to catch integer overflows and bad shifts
DEVEL_CFLAGS += -fsanitize=undefined
# Keep frame pointers for accurate stack traces during crashes
DEVEL_CFLAGS += -fno-omit-frame-pointer
# Include debug symbols for gdb and sanitizer backtraces
DEVEL_CFLAGS += -g
# Define DEBUG macro to enable debug-only code paths
DEVEL_CFLAGS += -DDEBUG
# Pass system config file path as a C string literal
DEVEL_CFLAGS += -DSYSPATHFILE=\\\"$(SYSPATHFILE)\\\"

.PHONY: devel
devel:
	@echo Building a devel version of xli.
	@$(MAKE) clean
	@$(MAKE) xli CFLAGS="$(DEVEL_CFLAGS)"
