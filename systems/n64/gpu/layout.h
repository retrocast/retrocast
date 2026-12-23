/* How rdp_pack.c lays a drawing out for rdp.hlsl: places in 32-bit words. For C and HLSL. */
#ifndef N64_GPU_LAYOUT_H
#define N64_GPU_LAYOUT_H

#define TILE 8                  /* pixels of the scaled copy; a bin is one tile */
#define RAM_HALVES 0x400000u    /* RDRAM, in 16 bits */

/* The tables: 1/w's 65 numbers, then bytes, four to a word */
#define TABLE_DIVIDE 65         /* the blender's divider */
#define TABLE_GAMMA (TABLE_DIVIDE + 0x8000 / 4)
#define TABLE_WORDS (TABLE_GAMMA + 0x4000 / 4)

/* A register state: TMEM's bytes, then the 8 tiles' words */
#define STATE_TILES 4096
#define STATE_BYTES (4096 + 8 * 32)
/* fmt | size << 3 | palette << 5; addr | row << 16; clamp, mirror, shifts and masks; unused; slo shi tlo thi */

#define SPAN_WORDS 16           /* start << 16 | end, base_x, valid, lod_length, left << 16 | right of 4 sublines, colours, S T Z W */

#define JOB_XH 0                /* xh xm xl yh */
#define JOB_DXHDY 4             /* dxhdy dxmdy dxldy ym */
#define JOB_SCISSOR 8           /* sxlo sylo sxhi syhi */
#define JOB_C 12                /* prim's c, cdx ...: four words each */
#define JOB_CDX 16
#define JOB_CDE 20
#define JOB_CDY 24
#define JOB_T 28
#define JOB_TDX 32
#define JOB_TDE 36
#define JOB_TDY 40
#define JOB_DZ 44               /* dz, dz_log, both cycles' selectors of the blender in 2 bits each, the noise's seed */
#define JOB_PICK 48             /* of each cycle: what a, b, c, d take, a byte each: FROM_ for the colours | FROM_ for the alpha << 4 */
#define JOB_YL 50
#define JOB_STATE 51            /* its register state's place */
#define JOB_CONST 52            /* a of the four channels, b, c, d where FROM_CONST, of each cycle */
#define JOB_CONVERT 84          /* K0 to K3 */
#define JOB_FLAGS 88
#define JOB_MORE 89
#define JOB_LOG2 90             /* its own scale: 0 for a rectangle */
#define JOB_FIRST 91            /* its first line at that scale, how many, and the first one's span; one more follows its last */
#define JOB_LINES 92
#define JOB_SPAN 93
#define JOB_FOG 94
#define JOB_BLEND 95            /* its alpha is the alpha compare's reference */
#define JOB_LOD 96              /* tile | max_level << 4 | prim_min_lod << 8 */
#define JOB_FILL 97
#define JOB_WORDS 100

#define FROM_CONST 0
#define FROM_COMBINED 1
#define FROM_TEXEL0 2
#define FROM_TEXEL1 3
#define FROM_SHADE 4
#define FROM_ALPHA 4            /* added: that one's alpha, for the colours */
#define FROM_LOD 9
#define FROM_NOISE 10

#define FLAG_FLIP 0x1
#define FLAG_OFFSET 0x2
#define FLAG_INTERLACE 0x4
#define FLAG_KEEP_ODD 0x8
#define FLAG_PERSPECTIVE 0x10
#define FLAG_TLUT 0x20
#define FLAG_TLUT_IA 0x40
#define FLAG_QUAD 0x80
#define FLAG_MID 0x100
#define FLAG_FORCE_BLEND 0x200
#define FLAG_ALPHA_CVG 0x400
#define FLAG_CVG_ALPHA 0x800
#define FLAG_COLOR_ON_CVG 0x1000
#define FLAG_IMAGE_READ 0x2000
#define FLAG_Z_UPDATE 0x4000
#define FLAG_Z_COMPARE 0x8000
#define FLAG_AA 0x10000
#define FLAG_ALPHA_TEST 0x20000
#define FLAG_TEXEL0 0x40000
#define FLAG_SHADE 0x80000
#define SHIFT_Z_MODE 20
#define SHIFT_CVG_DEST 22
#define SHIFT_RGB_DITHER 24
#define SHIFT_A_DITHER 26

#define MORE_TWO 0x1            /* two cycles */
#define MORE_COPY 0x2
#define MORE_FILL 0x4
#define MORE_TEXEL1 0x8
#define MORE_LATER0 0x10
#define MORE_LATER1 0x20
#define MORE_LOD 0x40
#define MORE_NOISE 0x80
#define MORE_BILERP0 0x100
#define MORE_BILERP1 0x200
#define MORE_CONVERT_ONE 0x400
#define MORE_SHARPEN 0x800
#define MORE_DETAIL 0x1000
#define MORE_TEX_LOD 0x2000
#define MORE_ALPHA_DITHER 0x4000

/* A cell (scaled.h): where it is, which words, RDRAM's 64 bytes in order, their ninth bits' 32 */
#define CELL_WORDS 26

/* The VI's lists: each line of the picture's two filtered lines (slot << 16 | slot), then the slots' lines * 2 + broken */
#define VI_ROWS 1152
#define VI_COUNT 3200           /* a filtered line's longest */

#endif
