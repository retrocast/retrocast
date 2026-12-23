/* What rdp_gpu.c packs and rdp.hlsl reads: a job's words, a span's, the tables' */
#ifndef N64_GPU_LAYOUT_H
#define N64_GPU_LAYOUT_H

#define TILE 8                  /* pixels of the scaled copy; a bin is one tile */
#define RAM_HALVES 0x400000u    /* RDRAM, in 16 bits */
#define TABLE_DIVIDE 65         /* blend_divide, four to a word, after rcp_base's 65 */
#define TABLE_WORDS (TABLE_DIVIDE + 0x8000 / 4)
#define SPAN_WORDS 16           /* start << 16 | end, base_x, 2 unused, left << 16 | right of 4 sublines, colours, S T Z W */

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
#define JOB_DZ 44               /* dz, dz_log, the blender's four selectors, the alpha compare's reference */
#define JOB_PICK 48             /* of each channel: a, b, c, d in a byte each: 0 to 3 texel 0's channel, 4 to 7 the shade's, 255 the constant */
#define JOB_CONST 52            /* a of the four channels, b, c, d */
#define JOB_TILE 68             /* fmt | size << 3 | palette << 5; addr | row << 16; clamp, mirror, shifts and masks; TMEM's place; slo shi tlo thi */
#define JOB_YL 76
#define JOB_FLAGS 77
#define JOB_LOG2 78             /* its own scale: 0 for a rectangle */
#define JOB_FIRST 79            /* its first line at that scale, how many, and the first one's span */
#define JOB_LINES 80
#define JOB_SPAN 81
#define JOB_FOG 82
#define JOB_BLEND 83
#define JOB_WORDS 84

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
#define FLAG_TEXEL 0x40000
#define FLAG_SHADE 0x80000
#define SHIFT_Z_MODE 20
#define SHIFT_CVG_DEST 22
#define SHIFT_RGB_DITHER 24
#define SHIFT_A_DITHER 26

#endif
