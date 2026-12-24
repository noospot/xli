# xli Makefile
# 


# optional images filetypes (1 = enable, 0 = disable)
HAS_JPEG = 1
HAS_JXL = 1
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

ifeq ($(HAS_JXL),1)
	CPPFLAGS += -DHAS_JXL `$(PKG_CONFIG) --cflags libjxl`
	LIBS     += `$(PKG_CONFIG) --libs libjxl` -ljxl_threads
	OPT_SRCS += jxl.c
	OPT_OBJS += jxl.o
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

# devel versions
devel:
	@echo Building a devel version of xli.
	@$(MAKE) xli CFLAGS="-std=c99 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Wstrict-prototypes -Winline -Wpadded -Woverlength-strings -Wstack-protector -Wlong-long -Wold-style-definition -fsanitize=address -fno-omit-frame-pointer -g -DDEBUG -DSYSPATHFILE=\\\"$(SYSPATHFILE)\\\""

