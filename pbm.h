// pbm.h
// 
// PBM header file
// 
// 19891015 jim frost
// 

typedef struct {
	byte width[2];
	byte height[2];
} PBMCompact;

#define PM_SCALE(a, b, c) (long)((a) * (c))/(b)
