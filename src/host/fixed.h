#ifndef STL_FIXED_H
#define STL_FIXED_H
#include "dxso.h"

/* Buffer 0 replaces shader constants only for the corresponding fixed stage.
 * D3D row-major matrices are consumed as transposed Metal column matrices. */
typedef struct {
    float world[16], view[16], projection[16], texture[8][16], viewport[4];
    uint32_t transformed, diffuse, specular, lighting;
    uint32_t coords[8], flags[8], ambient, color_vertex, source[4];
    uint32_t material[17], enabled[8], light[8][26];
    uint32_t fog_mode, range_fog, dimensions[8];
} ff_vertex;
typedef struct {
    uint32_t stage[8][33], factor, specular;
} ff_pixel;

/* The caller owns the returned source. Each texture occupies a 4-bit slot:
 * 0 absent, 1 2D, 2 cube, 3 volume, 4 depth. */
char *dxso_fixed(int pixel, uint32_t textures);
#endif
