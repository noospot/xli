# Makefile for xli
# 


# optionnal images filetypes (1 = enable, 0 = disable)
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
SYSPATHFILE=/usr/lib/X11/xlirc
INSTALLDIR=/usr/bin/X11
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
	CPPFLAGS += -DHAS_PNG `$(PKG_CONFIG) --cflags libpng`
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
CFLAGS += -Wall -Wextra  -DSYSPATHFILE=\"$(SYSPATHFILE)\" $(OPTIONALFLAGS) $(EXTRAFLAGS) $(GCCFLAGS) $(MISC_DEFINES)

MISC= Makefile.std README ABOUTGAMMA CHANGES TODO INSTALL xli.man xliguide.txt 

BINMISC= chkgamma.jpg

INCS= cmuwmrast.h copyright.h fbm.h g3.h gif.h image.h imagetypes.h \
      img.h kljcpyrght.h mac.h mcidas.h mrmcpyrght.h options.h \
      pbm.h rle.h sunraster.h tgncpyrght.h xli.h xwd.h mit.cpyrght rgbtab.h \
      tga.h bmp.h ddxli.h

SRCS1= bright.c clip.c cmuwmrast.c compact.c dither.c faces.c fbm.c \
       fill.c  g3.c gif.c halftone.c imagetypes.c img.c mac.c  \
       merge.c misc.c new.c options.c path.c pbm.c pcx.c \
       reduce.c rle.c rlelib.c root.c rotate.c send.c sgi.c smooth.c \
       sunraster.c value.c window.c xbm.c xli.c \
       xpixmap.c xwd.c zio.c zoom.c ddxli.c tga.c bmp.c $(OPT_SRCS)

OBJS1= bright.o clip.o cmuwmrast.o compact.o dither.o faces.o fbm.o \
       fill.o  g3.o gif.o halftone.o imagetypes.o img.o mac.o  \
       merge.o misc.o new.o options.o path.o pbm.o pcx.o \
       reduce.o rle.o rlelib.o root.o rotate.o send.o sgi.o smooth.o \
       sunraster.o value.o window.o xbm.o xli.o \
       xpixmap.o xwd.o zio.o zoom.o ddxli.o tga.o bmp.o $(OPT_OBJS)


ALLTXT= $(MISC) $(INCS) $(SRCS1)

ALL= $(ALLTXT) $(BINMISC)

# standard build with gcc
std:
	@echo "Building standard distribution."
	@$(MAKE) all CC=$(GCC) EXTRAFLAGS="$(GCCFLAGS)"

# system-v build with cc
sysv:
	@echo "Building standard distribution for System-V."
	$(MAKE) all CC=$(STD_CC) EXTRAFLAGS="-DSYSV"

# sysv build with gcc
sysv-gcc:
	@echo "Building System-V distribution with GNU cc."
	$(MAKE) all CC=$(GCC) EXTRAFLAGS="-DSYSV $(GCCFLAGS)"

#install:: $(SYSPATHFILE)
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
	@echo "*** See the xli manual page for details on the contents"
	@echo "*** of this file."
	cp /dev/null $(SYSPATHFILE)
	echo "path= /usr/local/images" \
		>> $(SYSPATHFILE)
	echo "extension=.gif .jpg .rle .csun .msun .sun .face .xbm .bm" \
		>>$(SYSPATHFILE)

# manual page

xli.1: xli.man
	$(RM) xli.1
	nroff -T37 -man xli.man > xli.1

# text manual
xli.txt: xli.man
	$(RM) xli.txt
	nroff -man -Tlp xli.man | col -b > xli.txt

# debuggable versions

debug:
	@echo Building a debugging version of xli.
	make xli CFLAGS="-Wall -Wextra -Wstrict-prototypes -Winline -Wpadded   -Woverlength-strings -Wstack-protector -Wlong-long  -Wold-style-definition -fsanitize=address  -fno-omit-frame-pointer -g -DDEBUG -DSYSPATHFILE=\\\"$(SYSPATHFILE)\\\""

debug-sysv:
	@echo Building a debugging version of xli for System-V.
	make xli CC=$(STD_CC) CFLAGS="-g -DDEBUG -DSYSPATHFILE=\\\"$(SYSPATHFILE)\\\" -DSYSV"
