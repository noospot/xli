//  imagetypes.h
//
//  supported image types and the imagetypes array declaration.
//  to add a new image type, only the makefile and this header need to be
//  changed.
//
// 19891015 jim frost
//
//


#ifndef XLI_IMAGETYPES_H
#define XLI_IMAGETYPES_H

Image* facesLoad( strbyte* fullname, ImageOptions* image_ops, bool verbose );
Image* pbmLoad( strbyte* fullname, ImageOptions* image_ops, bool verbose );
Image* sunRasterLoad( strbyte* fullname, ImageOptions* image_ops, bool verbose );
Image* gifLoad( strbyte* fullname, ImageOptions* image_ops, bool verbose );
#ifdef HAS_JPEG
	Image* jpegLoad( strbyte* fullname, ImageOptions* image_ops, bool verbose );
#endif
#ifdef HAS_JXL
	Image* jxlLoad( strbyte* fullname, ImageOptions* image_ops, bool verbose );
#endif
Image* rleLoad( strbyte* fullname, ImageOptions* image_ops, bool verbose );
Image* bmpLoad( strbyte* fullname, ImageOptions* image_ops, bool verbose );

Image* xwdLoad( strbyte* fullname, ImageOptions* image_ops, bool verbose );
Image* xbmLoad( strbyte* fullname, ImageOptions* image_ops, bool verbose );
Image* xpmLoad( strbyte* fullname, ImageOptions* image_ops, bool verbose );
Image* g3Load( strbyte* fullname, ImageOptions* image_ops, bool verbose );
Image* fbmLoad( strbyte* fullname, ImageOptions* image_ops, bool verbose );
Image* pcxLoad( strbyte* fullname, ImageOptions* image_ops, bool verbose );
Image* imgLoad( strbyte* fullname, ImageOptions* image_ops, bool verbose );
Image* macLoad( strbyte* fullname, ImageOptions* image_ops, bool verbose );
Image* cmuwmLoad( strbyte* fullname, ImageOptions* image_ops, bool verbose );

Image* tgaLoad( strbyte* fullname, ImageOptions* image_ops, bool verbose );
#ifdef HAS_PNG
	Image* pngLoad( strbyte* fullname, ImageOptions* opt, bool verbose );
#endif
#ifdef HAS_WEBP
	Image* webpLoad( strbyte* filename_with_path, ImageOptions* image_ops, bool verbose );
#endif
#ifdef HAS_TIFF
	Image* tiffLoad( strbyte* filename_with_path, ImageOptions* image_ops, bool verbose );
#endif
Image* sgiLoad( strbyte* fullname, ImageOptions* image_ops, bool verbose );

int facesIdent( strbyte* fullname, strbyte* name );
int pbmIdent( strbyte* fullname, strbyte* name );
int sunRasterIdent( strbyte* fullname, strbyte* name );
int gifIdent( strbyte* fullname, strbyte* name );
#ifdef HAS_JPEG
	int jpegIdent( strbyte* fullname, strbyte* name );
#endif
#ifdef HAS_JXL
	int jxlIdent( strbyte* fullname, strbyte* name );
#endif
int rleIdent( strbyte* fullname, strbyte* name );
int bmpIdent( strbyte* fullname, strbyte* name );

int xwdIdent( strbyte* fullname, strbyte* name );
int xbmIdent( strbyte* fullname, strbyte* name );
int xpmIdent( strbyte* fullname, strbyte* name );
int g3Ident( strbyte* fullname, strbyte* name );
int fbmIdent( strbyte* fullname, strbyte* name );
int pcxIdent( strbyte* fullname, strbyte* name );
int imgIdent( strbyte* fullname, strbyte* name );
int macIdent( strbyte* fullname, strbyte* name );
int cmuwmIdent( strbyte* fullname, strbyte* name );

int tgaIdent( strbyte* fullname, strbyte* name );
#ifdef HAS_PNG
	int pngIdent( strbyte* fullname, strbyte* name );
#endif
#ifdef HAS_WEBP
	int webpIdent( strbyte* filename_with_path, strbyte* name );
#endif
#ifdef HAS_TIFF
	int tiffIdent( strbyte* filename_with_path, strbyte* name );
#endif
int sgiIdent( strbyte* fullname, strbyte* name );

#endif /* XLI_IMAGETYPES_H */
