// cmuwmrast.h
// 
// header for ITC (CMU WM) raster files.
// ITC is essentially a byte reversed Sun raster, 1 plane, no encoding.
// 




#ifndef XLI_CMUWMRAST_H
#define XLI_CMUWMRAST_H

struct cmuwm_header {
	byte magic[4];
	byte width[4];
	byte height[4];
	byte depth[2];
};

#define CMUWM_MAGIC 0xf10040bb

#endif /* XLI_CMUWMRAST_H */
