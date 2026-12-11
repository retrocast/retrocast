/* The game table: where each chip of a game goes, which CPS-B and graphics
 * ROM mapper (PAL) its board has, its 68000's clock, its DIP switch
 * defaults and menu choices, extra inputs (cps1.h). The layouts, configs,
 * mappers, DIP switches and CRCs are MAME 0.289's (cps1.cpp, cps1_v.cpp; docs/sources.md):
 * every set it lists on these boards, generated. Keep the layout: the build's
 * detection reads this file (cmake/detect_system.cmake). */
#include "cps1.h"

#define K 1024

/* Graphics ROM mappers: bank sizes, then ranges (layers, first, last, bank)
 * in 64-byte units (cps1.h). */
#define MAPPER_AR22B {{0x4000, 0x4000, 0x0, 0x0}, 4, {{CPS1_GFX_SPRITES, 0x0000, 0x2FFF, 0}, {CPS1_GFX_SCROLL1, 0x3000, 0x3FFF, 0}, {CPS1_GFX_SCROLL2, 0x4000, 0x5FFF, 1}, {CPS1_GFX_SCROLL3, 0x6000, 0x7FFF, 1}}}
#define MAPPER_AR24B {{0x8000, 0x0, 0x0, 0x0}, 4, {{CPS1_GFX_SPRITES, 0x0000, 0x2FFF, 0}, {CPS1_GFX_SCROLL1, 0x3000, 0x3FFF, 0}, {CPS1_GFX_SCROLL2, 0x4000, 0x5FFF, 0}, {CPS1_GFX_SCROLL3, 0x6000, 0x7FFF, 0}}}
#define MAPPER_ARA63B {{0x8000, 0x8000, 0x0, 0x0}, 2, {{CPS1_GFX_SPRITES | CPS1_GFX_SCROLL1 | CPS1_GFX_SCROLL2 | CPS1_GFX_SCROLL3, 0x0000, 0x7FFF, 0}, {CPS1_GFX_SPRITES | CPS1_GFX_SCROLL1 | CPS1_GFX_SCROLL2 | CPS1_GFX_SCROLL3, 0x8000, 0xFFFF, 1}}}
#define MAPPER_CA22B {{0x4000, 0x4000, 0x0, 0x0}, 7, {{CPS1_GFX_SPRITES, 0x0000, 0x2FFF, 0}, {CPS1_GFX_SCROLL2, 0x0000, 0x2FFF, 0}, {CPS1_GFX_SCROLL3, 0x3000, 0x3FFF, 0}, {CPS1_GFX_SCROLL3, 0x4000, 0x4FFF, 1}, {CPS1_GFX_SCROLL1, 0x5000, 0x57FF, 1}, {CPS1_GFX_SPRITES, 0x5800, 0x7FFF, 1}, {CPS1_GFX_SCROLL2, 0x5800, 0x7FFF, 1}}}
#define MAPPER_CA24B {{0x8000, 0x0, 0x0, 0x0}, 6, {{CPS1_GFX_SPRITES, 0x0000, 0x2FFF, 0}, {CPS1_GFX_SCROLL2, 0x0000, 0x2FFF, 0}, {CPS1_GFX_SCROLL3, 0x3000, 0x4FFF, 0}, {CPS1_GFX_SCROLL1, 0x5000, 0x57FF, 0}, {CPS1_GFX_SPRITES, 0x5800, 0x7FFF, 0}, {CPS1_GFX_SCROLL2, 0x5800, 0x7FFF, 0}}}
#define MAPPER_CC63B {{0x8000, 0x8000, 0x0, 0x0}, 6, {{CPS1_GFX_SPRITES, 0x0000, 0x7FFF, 0}, {CPS1_GFX_SCROLL2, 0x0000, 0x7FFF, 0}, {CPS1_GFX_SPRITES, 0x8000, 0xFFFF, 1}, {CPS1_GFX_SCROLL1, 0x8000, 0xFFFF, 1}, {CPS1_GFX_SCROLL2, 0x8000, 0xFFFF, 1}, {CPS1_GFX_SCROLL3, 0x8000, 0xFFFF, 1}}}
#define MAPPER_CD63B {{0x8000, 0x8000, 0x0, 0x0}, 2, {{CPS1_GFX_SPRITES | CPS1_GFX_SCROLL1 | CPS1_GFX_SCROLL2 | CPS1_GFX_SCROLL3, 0x0000, 0x7FFF, 0}, {CPS1_GFX_SPRITES | CPS1_GFX_SCROLL1 | CPS1_GFX_SCROLL2 | CPS1_GFX_SCROLL3, 0x8000, 0xFFFF, 1}}}
#define MAPPER_CK22B {{0x4000, 0x4000, 0x0, 0x0}, 4, {{CPS1_GFX_SPRITES, 0x0000, 0x2FFF, 0}, {CPS1_GFX_SCROLL1, 0x3000, 0x3FFF, 0}, {CPS1_GFX_SCROLL2, 0x4000, 0x6FFF, 1}, {CPS1_GFX_SCROLL3, 0x7000, 0x7FFF, 1}}}
#define MAPPER_CK24B {{0x8000, 0x0, 0x0, 0x0}, 4, {{CPS1_GFX_SPRITES, 0x0000, 0x2FFF, 0}, {CPS1_GFX_SCROLL1, 0x3000, 0x3FFF, 0}, {CPS1_GFX_SCROLL2, 0x4000, 0x6FFF, 0}, {CPS1_GFX_SCROLL3, 0x7000, 0x7FFF, 0}}}
#define MAPPER_CP1B1F {{0x10000, 0x0, 0x0, 0x0}, 1, {{CPS1_GFX_SPRITES | CPS1_GFX_SCROLL1 | CPS1_GFX_SCROLL2 | CPS1_GFX_SCROLL3, 0x0000, 0xFFFF, 0}}}
#define MAPPER_CP1B1F_BOOT {{0x10000, 0x10000, 0x0, 0x0}, 4, {{CPS1_GFX_SPRITES | CPS1_GFX_SCROLL1 | CPS1_GFX_SCROLL2 | CPS1_GFX_SCROLL3, 0x0000, 0x7FFF, 0}, {CPS1_GFX_SPRITES | CPS1_GFX_SCROLL1 | CPS1_GFX_SCROLL2 | CPS1_GFX_SCROLL3, 0x10000, 0x17FFF, 0}, {CPS1_GFX_SPRITES | CPS1_GFX_SCROLL1 | CPS1_GFX_SCROLL2 | CPS1_GFX_SCROLL3, 0x8000, 0xFFFF, 1}, {CPS1_GFX_SPRITES | CPS1_GFX_SCROLL1 | CPS1_GFX_SCROLL2 | CPS1_GFX_SCROLL3, 0x18000, 0x1FFFF, 1}}}
#define MAPPER_DAM63B {{0x8000, 0x8000, 0x0, 0x0}, 5, {{CPS1_GFX_SPRITES, 0x0000, 0x1FFF, 0}, {CPS1_GFX_SCROLL1, 0x2000, 0x2FFF, 0}, {CPS1_GFX_SCROLL2, 0x4000, 0x7FFF, 0}, {CPS1_GFX_SCROLL3, 0x0000, 0x1FFFF, 1}, {CPS1_GFX_SPRITES, 0x2000, 0x3FFF, 1}}}
#define MAPPER_DM22A {{0x4000, 0x4000, 0x2000, 0x2000}, 5, {{CPS1_GFX_SPRITES, 0x0000, 0x1FFF, 0}, {CPS1_GFX_SCROLL1, 0x2000, 0x3FFF, 0}, {CPS1_GFX_SCROLL2, 0x4000, 0x7FFF, 1}, {CPS1_GFX_SCROLL3, 0x0000, 0x1FFFF, 2}, {CPS1_GFX_SPRITES, 0x2000, 0x3FFF, 3}}}
#define MAPPER_DM620 {{0x8000, 0x2000, 0x2000, 0x0}, 3, {{CPS1_GFX_SCROLL3, 0x8000, 0xBFFF, 1}, {CPS1_GFX_SPRITES, 0x2000, 0x3FFF, 2}, {CPS1_GFX_STARS | CPS1_GFX_SPRITES | CPS1_GFX_SCROLL1 | CPS1_GFX_SCROLL2 | CPS1_GFX_SCROLL3, 0x0000, 0x1FFFF, 0}}}
#define MAPPER_KD22B {{0x4000, 0x4000, 0x4000, 0x4000}, 6, {{CPS1_GFX_SPRITES, 0x0000, 0x3FFF, 0}, {CPS1_GFX_SPRITES, 0x4000, 0x7FFF, 1}, {CPS1_GFX_SPRITES, 0x8000, 0x8FFF, 2}, {CPS1_GFX_SCROLL2, 0x9000, 0xBFFF, 2}, {CPS1_GFX_SCROLL1, 0xC000, 0xD7FF, 3}, {CPS1_GFX_SCROLL3, 0xD800, 0xFFFF, 3}}}
#define MAPPER_KD29B {{0x8000, 0x8000, 0x0, 0x0}, 5, {{CPS1_GFX_SPRITES, 0x0000, 0x7FFF, 0}, {CPS1_GFX_SPRITES, 0x8000, 0x8FFF, 1}, {CPS1_GFX_SCROLL2, 0x9000, 0xBFFF, 1}, {CPS1_GFX_SCROLL1, 0xC000, 0xD7FF, 1}, {CPS1_GFX_SCROLL3, 0xD800, 0xFFFF, 1}}}
#define MAPPER_KR22B {{0x4000, 0x4000, 0x4000, 0x4000}, 7, {{CPS1_GFX_SPRITES | CPS1_GFX_SCROLL2, 0x0000, 0x3FFF, 0}, {CPS1_GFX_SPRITES | CPS1_GFX_SCROLL2, 0x4000, 0x7FFF, 1}, {CPS1_GFX_SPRITES | CPS1_GFX_SCROLL2, 0x8000, 0x87FF, 2}, {CPS1_GFX_SCROLL1, 0x8800, 0x97FF, 2}, {CPS1_GFX_SPRITES | CPS1_GFX_SCROLL2, 0x9800, 0xBFFF, 2}, {CPS1_GFX_SPRITES | CPS1_GFX_SCROLL2, 0xC000, 0xCFFF, 3}, {CPS1_GFX_SCROLL3, 0xD000, 0xFFFF, 3}}}
#define MAPPER_KR63B {{0x8000, 0x8000, 0x0, 0x0}, 6, {{CPS1_GFX_SPRITES, 0x0000, 0x7FFF, 0}, {CPS1_GFX_SCROLL2, 0x0000, 0x7FFF, 0}, {CPS1_GFX_SCROLL1, 0x8000, 0x9FFF, 1}, {CPS1_GFX_SPRITES, 0x8000, 0xCFFF, 1}, {CPS1_GFX_SCROLL2, 0x8000, 0xCFFF, 1}, {CPS1_GFX_SCROLL3, 0xD000, 0xFFFF, 1}}}
#define MAPPER_LW621 {{0x8000, 0x8000, 0x0, 0x0}, 5, {{CPS1_GFX_SPRITES, 0x0000, 0x7FFF, 0}, {CPS1_GFX_SCROLL1, 0x0000, 0x1FFFF, 0}, {CPS1_GFX_STARS, 0x0000, 0x1FFFF, 1}, {CPS1_GFX_SCROLL2, 0x0000, 0x1FFFF, 1}, {CPS1_GFX_SCROLL3, 0x0000, 0x1FFFF, 1}}}
#define MAPPER_LWCHR {{0x8000, 0x8000, 0x0, 0x0}, 5, {{CPS1_GFX_SPRITES, 0x0000, 0x7FFF, 0}, {CPS1_GFX_SCROLL1, 0x0000, 0x1FFFF, 0}, {CPS1_GFX_STARS, 0x0000, 0x1FFFF, 1}, {CPS1_GFX_SCROLL2, 0x0000, 0x1FFFF, 1}, {CPS1_GFX_SCROLL3, 0x0000, 0x1FFFF, 1}}}
#define MAPPER_MB63B {{0x8000, 0x8000, 0x8000, 0x0}, 3, {{CPS1_GFX_SPRITES | CPS1_GFX_SCROLL1 | CPS1_GFX_SCROLL2 | CPS1_GFX_SCROLL3, 0x0000, 0x7FFF, 0}, {CPS1_GFX_SPRITES | CPS1_GFX_SCROLL1 | CPS1_GFX_SCROLL2 | CPS1_GFX_SCROLL3, 0x8000, 0xFFFF, 1}, {CPS1_GFX_SPRITES | CPS1_GFX_SCROLL1 | CPS1_GFX_SCROLL2 | CPS1_GFX_SCROLL3, 0x10000, 0x17FFF, 2}}}
#define MAPPER_MS22B {{0x4000, 0x4000, 0x0, 0x0}, 4, {{CPS1_GFX_SPRITES, 0x0000, 0x3FFF, 0}, {CPS1_GFX_SCROLL1, 0x4000, 0x4FFF, 1}, {CPS1_GFX_SCROLL2, 0x5000, 0x6FFF, 1}, {CPS1_GFX_SCROLL3, 0x7000, 0x7FFF, 1}}}
#define MAPPER_MS24B {{0x8000, 0x0, 0x0, 0x0}, 4, {{CPS1_GFX_SPRITES, 0x0000, 0x3FFF, 0}, {CPS1_GFX_SCROLL1, 0x4000, 0x4FFF, 0}, {CPS1_GFX_SCROLL2, 0x5000, 0x6FFF, 0}, {CPS1_GFX_SCROLL3, 0x7000, 0x7FFF, 0}}}
#define MAPPER_NM24B {{0x8000, 0x0, 0x0, 0x0}, 6, {{CPS1_GFX_SPRITES, 0x0000, 0x3FFF, 0}, {CPS1_GFX_SCROLL2, 0x0000, 0x3FFF, 0}, {CPS1_GFX_SCROLL1, 0x4000, 0x47FF, 0}, {CPS1_GFX_SPRITES, 0x4800, 0x67FF, 0}, {CPS1_GFX_SCROLL2, 0x4800, 0x67FF, 0}, {CPS1_GFX_SCROLL3, 0x6800, 0x7FFF, 0}}}
#define MAPPER_O224B {{0x8000, 0x4000, 0x0, 0x0}, 7, {{CPS1_GFX_SCROLL1, 0x0000, 0x0BFF, 0}, {CPS1_GFX_SCROLL2, 0x0C00, 0x3BFF, 0}, {CPS1_GFX_SCROLL3, 0x3C00, 0x4BFF, 0}, {CPS1_GFX_SPRITES, 0x4C00, 0x7FFF, 0}, {CPS1_GFX_SPRITES, 0x8000, 0xA7FF, 1}, {CPS1_GFX_SCROLL2, 0xA800, 0xB7FF, 1}, {CPS1_GFX_SCROLL3, 0xB800, 0xBFFF, 1}}}
#define MAPPER_PKB10B {{0x8000, 0x0, 0x0, 0x0}, 3, {{CPS1_GFX_SCROLL1, 0x0000, 0x0FFF, 0}, {CPS1_GFX_SPRITES | CPS1_GFX_SCROLL2, 0x1000, 0x5FFF, 0}, {CPS1_GFX_SCROLL3, 0x6000, 0x7FFF, 0}}}
#define MAPPER_PS63B {{0x8000, 0x8000, 0x0, 0x0}, 2, {{CPS1_GFX_SPRITES | CPS1_GFX_SCROLL1 | CPS1_GFX_SCROLL2 | CPS1_GFX_SCROLL3, 0x0000, 0x7FFF, 0}, {CPS1_GFX_SPRITES | CPS1_GFX_SCROLL1 | CPS1_GFX_SCROLL2 | CPS1_GFX_SCROLL3, 0x8000, 0xFFFF, 1}}}
#define MAPPER_Q522B {{0x4000, 0x4000, 0x0, 0x0}, 4, {{CPS1_GFX_SPRITES | CPS1_GFX_SCROLL2, 0x0000, 0x3FFF, 0}, {CPS1_GFX_SPRITES | CPS1_GFX_SCROLL2, 0x4000, 0x6FFF, 1}, {CPS1_GFX_SCROLL3, 0x7000, 0x77FF, 1}, {CPS1_GFX_SCROLL1, 0x7800, 0x7FFF, 1}}}
#define MAPPER_QAD63B {{0x8000, 0x0, 0x0, 0x0}, 1, {{CPS1_GFX_SPRITES | CPS1_GFX_SCROLL1 | CPS1_GFX_SCROLL2 | CPS1_GFX_SCROLL3, 0x0000, 0x7FFF, 0}}}
#define MAPPER_QD22B {{0x4000, 0x0, 0x0, 0x0}, 4, {{CPS1_GFX_SPRITES, 0x0000, 0x3FFF, 0}, {CPS1_GFX_SCROLL1, 0x0000, 0x3FFF, 0}, {CPS1_GFX_SCROLL2, 0x0000, 0x3FFF, 0}, {CPS1_GFX_SCROLL3, 0x0000, 0x3FFF, 0}}}
#define MAPPER_RCM63B {{0x8000, 0x8000, 0x8000, 0x8000}, 4, {{CPS1_GFX_SPRITES | CPS1_GFX_SCROLL1 | CPS1_GFX_SCROLL2 | CPS1_GFX_SCROLL3, 0x0000, 0x7FFF, 0}, {CPS1_GFX_SPRITES | CPS1_GFX_SCROLL1 | CPS1_GFX_SCROLL2 | CPS1_GFX_SCROLL3, 0x8000, 0xFFFF, 1}, {CPS1_GFX_SPRITES | CPS1_GFX_SCROLL1 | CPS1_GFX_SCROLL2 | CPS1_GFX_SCROLL3, 0x10000, 0x17FFF, 2}, {CPS1_GFX_SPRITES | CPS1_GFX_SCROLL1 | CPS1_GFX_SCROLL2 | CPS1_GFX_SCROLL3, 0x18000, 0x1FFFF, 3}}}
#define MAPPER_RT22B {{0x4000, 0x4000, 0x4000, 0x4000}, 8, {{CPS1_GFX_SPRITES, 0x0000, 0x3FFF, 0}, {CPS1_GFX_SPRITES, 0x4000, 0x53FF, 1}, {CPS1_GFX_SCROLL1, 0x5400, 0x6FFF, 1}, {CPS1_GFX_SCROLL3, 0x7000, 0x7FFF, 1}, {CPS1_GFX_SCROLL3, 0x0000, 0x3FFF, 2}, {CPS1_GFX_SCROLL2, 0x2800, 0x3FFF, 2}, {CPS1_GFX_SCROLL2, 0x4000, 0x7FFF, 3}, {CPS1_GFX_SPRITES, 0x5400, 0x7FFF, 3}}}
#define MAPPER_RT24B {{0x8000, 0x8000, 0x0, 0x0}, 6, {{CPS1_GFX_SPRITES, 0x0000, 0x53FF, 0}, {CPS1_GFX_SCROLL1, 0x5400, 0x6FFF, 0}, {CPS1_GFX_SCROLL3, 0x7000, 0x7FFF, 0}, {CPS1_GFX_SCROLL3, 0x0000, 0x3FFF, 1}, {CPS1_GFX_SCROLL2, 0x2800, 0x7FFF, 1}, {CPS1_GFX_SPRITES, 0x5400, 0x7FFF, 1}}}
#define MAPPER_S222B {{0x4000, 0x4000, 0x0, 0x0}, 5, {{CPS1_GFX_SPRITES, 0x0000, 0x3FFF, 0}, {CPS1_GFX_SPRITES, 0x4000, 0x43FF, 1}, {CPS1_GFX_SCROLL1, 0x4400, 0x4BFF, 1}, {CPS1_GFX_SCROLL3, 0x4C00, 0x5FFF, 1}, {CPS1_GFX_SCROLL2, 0x6000, 0x7FFF, 1}}}
#define MAPPER_S224B {{0x8000, 0x0, 0x0, 0x0}, 4, {{CPS1_GFX_SPRITES, 0x0000, 0x43FF, 0}, {CPS1_GFX_SCROLL1, 0x4400, 0x4BFF, 0}, {CPS1_GFX_SCROLL3, 0x4C00, 0x5FFF, 0}, {CPS1_GFX_SCROLL2, 0x6000, 0x7FFF, 0}}}
#define MAPPER_S9263B {{0x8000, 0x8000, 0x8000, 0x0}, 6, {{CPS1_GFX_SPRITES, 0x0000, 0x7FFF, 0}, {CPS1_GFX_SPRITES, 0x8000, 0xFFFF, 1}, {CPS1_GFX_SPRITES, 0x10000, 0x11FFF, 2}, {CPS1_GFX_SCROLL3, 0x2000, 0x3FFF, 2}, {CPS1_GFX_SCROLL1, 0x4000, 0x4FFF, 2}, {CPS1_GFX_SCROLL2, 0x5000, 0x7FFF, 2}}}
#define MAPPER_SFZ63B {{0x8000, 0x8000, 0x8000, 0x8000}, 4, {{CPS1_GFX_SPRITES | CPS1_GFX_SCROLL1 | CPS1_GFX_SCROLL2 | CPS1_GFX_SCROLL3, 0x0000, 0x7FFF, 0}, {CPS1_GFX_SPRITES | CPS1_GFX_SCROLL1 | CPS1_GFX_SCROLL2 | CPS1_GFX_SCROLL3, 0x8000, 0xFFFF, 1}, {CPS1_GFX_SPRITES | CPS1_GFX_SCROLL1 | CPS1_GFX_SCROLL2 | CPS1_GFX_SCROLL3, 0x10000, 0x17FFF, 2}, {CPS1_GFX_SPRITES | CPS1_GFX_SCROLL1 | CPS1_GFX_SCROLL2 | CPS1_GFX_SCROLL3, 0x18000, 0x1FFFF, 3}}}
#define MAPPER_ST22B {{0x4000, 0x4000, 0x4000, 0x4000}, 7, {{CPS1_GFX_STARS, 0x0000, 0x1FFFF, 0}, {CPS1_GFX_SPRITES, 0x0000, 0x3FFF, 0}, {CPS1_GFX_SPRITES, 0x4000, 0x4FFF, 1}, {CPS1_GFX_SCROLL2, 0x4000, 0x7FFF, 1}, {CPS1_GFX_SCROLL3, 0x0000, 0x3FFF, 2}, {CPS1_GFX_SCROLL3, 0x4000, 0x7FFF, 3}, {CPS1_GFX_SCROLL1, 0x7000, 0x7FFF, 3}}}
#define MAPPER_ST24M1 {{0x8000, 0x8000, 0x0, 0x0}, 5, {{CPS1_GFX_STARS, 0x0000, 0x03FF, 0}, {CPS1_GFX_SPRITES, 0x0000, 0x4FFF, 0}, {CPS1_GFX_SCROLL2, 0x4000, 0x7FFF, 0}, {CPS1_GFX_SCROLL3, 0x0000, 0x7FFF, 1}, {CPS1_GFX_SCROLL1, 0x7000, 0x7FFF, 1}}}
#define MAPPER_STF29 {{0x8000, 0x8000, 0x8000, 0x0}, 6, {{CPS1_GFX_SPRITES, 0x0000, 0x7FFF, 0}, {CPS1_GFX_SPRITES, 0x8000, 0xFFFF, 1}, {CPS1_GFX_SPRITES, 0x10000, 0x11FFF, 2}, {CPS1_GFX_SCROLL3, 0x2000, 0x3FFF, 2}, {CPS1_GFX_SCROLL1, 0x4000, 0x4FFF, 2}, {CPS1_GFX_SCROLL2, 0x5000, 0x7FFF, 2}}}
#define MAPPER_TK22B {{0x4000, 0x4000, 0x4000, 0x4000}, 5, {{CPS1_GFX_SPRITES, 0x0000, 0x3FFF, 0}, {CPS1_GFX_SPRITES, 0x4000, 0x5FFF, 1}, {CPS1_GFX_SCROLL1, 0x6000, 0x7FFF, 1}, {CPS1_GFX_SCROLL3, 0x0000, 0x3FFF, 2}, {CPS1_GFX_SCROLL2, 0x4000, 0x7FFF, 3}}}
#define MAPPER_TK24B1 {{0x8000, 0x8000, 0x0, 0x0}, 4, {{CPS1_GFX_SPRITES, 0x0000, 0x5FFF, 0}, {CPS1_GFX_SCROLL1, 0x6000, 0x7FFF, 0}, {CPS1_GFX_SCROLL2, 0x4000, 0x7FFF, 1}, {CPS1_GFX_SCROLL3, 0x0000, 0x3FFF, 1}}}
#define MAPPER_TK263B {{0x8000, 0x8000, 0x0, 0x0}, 2, {{CPS1_GFX_SPRITES | CPS1_GFX_SCROLL1 | CPS1_GFX_SCROLL2 | CPS1_GFX_SCROLL3, 0x0000, 0x7FFF, 0}, {CPS1_GFX_SPRITES | CPS1_GFX_SCROLL1 | CPS1_GFX_SCROLL2 | CPS1_GFX_SCROLL3, 0x8000, 0xFFFF, 1}}}
#define MAPPER_TN2292 {{0x8000, 0x8000, 0x8000, 0x0}, 3, {{CPS1_GFX_STARS | CPS1_GFX_SPRITES | CPS1_GFX_SCROLL1 | CPS1_GFX_SCROLL2 | CPS1_GFX_SCROLL3, 0x0000, 0x7FFF, 0}, {CPS1_GFX_STARS | CPS1_GFX_SPRITES | CPS1_GFX_SCROLL1 | CPS1_GFX_SCROLL2 | CPS1_GFX_SCROLL3, 0x8000, 0xFFFF, 1}, {CPS1_GFX_STARS | CPS1_GFX_SPRITES | CPS1_GFX_SCROLL1 | CPS1_GFX_SCROLL2 | CPS1_GFX_SCROLL3, 0x10000, 0x17FFF, 2}}}
#define MAPPER_VA22B {{0x4000, 0x4000, 0x0, 0x0}, 2, {{CPS1_GFX_SPRITES | CPS1_GFX_SCROLL1 | CPS1_GFX_SCROLL2 | CPS1_GFX_SCROLL3, 0x0000, 0x3FFF, 0}, {CPS1_GFX_SPRITES | CPS1_GFX_SCROLL1 | CPS1_GFX_SCROLL2 | CPS1_GFX_SCROLL3, 0x4000, 0x7FFF, 1}}}
#define MAPPER_VA24B {{0x8000, 0x0, 0x0, 0x0}, 1, {{CPS1_GFX_SPRITES | CPS1_GFX_SCROLL1 | CPS1_GFX_SCROLL2 | CPS1_GFX_SCROLL3, 0x0000, 0x7FFF, 0}}}
#define MAPPER_VA63B {{0x8000, 0x0, 0x0, 0x0}, 1, {{CPS1_GFX_SPRITES | CPS1_GFX_SCROLL1 | CPS1_GFX_SCROLL2 | CPS1_GFX_SCROLL3, 0x0000, 0x7FFF, 0}}}
#define MAPPER_WL22B {{0x4000, 0x4000, 0x4000, 0x0}, 5, {{CPS1_GFX_SPRITES, 0x0000, 0x3FFF, 0}, {CPS1_GFX_SPRITES, 0x4000, 0x4FFF, 1}, {CPS1_GFX_SCROLL3, 0x5000, 0x6FFF, 1}, {CPS1_GFX_SCROLL1, 0x7000, 0x7FFF, 1}, {CPS1_GFX_SCROLL2, 0x0000, 0x3FFF, 2}}}
#define MAPPER_WL24B {{0x8000, 0x4000, 0x0, 0x0}, 4, {{CPS1_GFX_SPRITES, 0x0000, 0x4FFF, 0}, {CPS1_GFX_SCROLL3, 0x5000, 0x6FFF, 0}, {CPS1_GFX_SCROLL1, 0x7000, 0x7FFF, 0}, {CPS1_GFX_SCROLL2, 0x0000, 0x3FFF, 1}}}
#define MAPPER_YI22B {{0x4000, 0x4000, 0x0, 0x0}, 4, {{CPS1_GFX_SPRITES, 0x0000, 0x1FFF, 0}, {CPS1_GFX_SCROLL3, 0x2000, 0x3FFF, 0}, {CPS1_GFX_SCROLL1, 0x4000, 0x47FF, 1}, {CPS1_GFX_SCROLL2, 0x4800, 0x7FFF, 1}}}
#define MAPPER_YI24B {{0x8000, 0x0, 0x0, 0x0}, 4, {{CPS1_GFX_SPRITES, 0x0000, 0x1FFF, 0}, {CPS1_GFX_SCROLL3, 0x2000, 0x3FFF, 0}, {CPS1_GFX_SCROLL1, 0x4000, 0x47FF, 0}, {CPS1_GFX_SCROLL2, 0x4800, 0x7FFF, 0}}}
#define MAPPER_PANG3B4 {{0x8000, 0x8000, 0x0, 0x0}, 6, {{CPS1_GFX_SPRITES, 0x0000, 0x7FFF, 0}, {CPS1_GFX_SCROLL2, 0x0000, 0x7FFF, 0}, {CPS1_GFX_SPRITES, 0x8000, 0xFFFF, 1}, {CPS1_GFX_SCROLL1, 0x8000, 0xFFFF, 1}, {CPS1_GFX_SCROLL2, 0x8000, 0xFFFF, 1}, {CPS1_GFX_SCROLL3, 0x8000, 0xFFFF, 1}}}
#define MAPPER_POKONYAN {{0x8000, 0x8000, 0x8000, 0x0}, 4, {{CPS1_GFX_SPRITES, 0x0000, 0x2FFF, 0}, {CPS1_GFX_SCROLL1, 0x7000, 0x7FFF, 0}, {CPS1_GFX_SCROLL3, 0x3000, 0x3FFF, 0}, {CPS1_GFX_SCROLL2, 0x4000, 0x6FFF, 0}}}

/* CPS-B configs (MAME's CPS_B_* and, for hacks and bootlegs, HACK_B_*): ID port and value,
 * multiplier ports, layer control, priority masks, palette control, layer enable bits (cps1.h). */
#define CPSB_01 {CPS1_NONE, 0x0000, CPS1_NONE, CPS1_NONE, CPS1_NONE, CPS1_NONE, 0x26, {0x28, 0x2A, 0x2C, 0x2E}, 0x30, {0x02, 0x04, 0x08, 0x30, 0x30}}
#define CPSB_02 {0x20, 0x0002, CPS1_NONE, CPS1_NONE, CPS1_NONE, CPS1_NONE, 0x2C, {0x2A, 0x28, 0x26, 0x24}, 0x22, {0x02, 0x04, 0x08, 0x00, 0x00}}
#define CPSB_03 {0x24, 0x0003, CPS1_NONE, CPS1_NONE, CPS1_NONE, CPS1_NONE, 0x30, {0x2E, 0x2C, 0x2A, 0x28}, 0x26, {0x20, 0x10, 0x08, 0x00, 0x00}}
#define CPSB_04 {0x20, 0x0004, CPS1_NONE, CPS1_NONE, CPS1_NONE, CPS1_NONE, 0x2E, {0x26, 0x30, 0x28, 0x32}, 0x2A, {0x02, 0x04, 0x08, 0x00, 0x00}}
#define CPSB_05 {0x20, 0x0005, CPS1_NONE, CPS1_NONE, CPS1_NONE, CPS1_NONE, 0x28, {0x2A, 0x2C, 0x2E, 0x30}, 0x32, {0x02, 0x08, 0x20, 0x14, 0x14}}
#define CPSB_11 {0x32, 0x0401, CPS1_NONE, CPS1_NONE, CPS1_NONE, CPS1_NONE, 0x26, {0x28, 0x2A, 0x2C, 0x2E}, 0x30, {0x08, 0x10, 0x20, 0x00, 0x00}}
#define CPSB_12 {0x20, 0x0402, CPS1_NONE, CPS1_NONE, CPS1_NONE, CPS1_NONE, 0x2C, {0x2A, 0x28, 0x26, 0x24}, 0x22, {0x02, 0x04, 0x08, 0x00, 0x00}}
#define CPSB_13 {0x2E, 0x0403, CPS1_NONE, CPS1_NONE, CPS1_NONE, CPS1_NONE, 0x22, {0x24, 0x26, 0x28, 0x2A}, 0x2C, {0x20, 0x02, 0x04, 0x00, 0x00}}
#define CPSB_14 {0x1E, 0x0404, CPS1_NONE, CPS1_NONE, CPS1_NONE, CPS1_NONE, 0x12, {0x14, 0x16, 0x18, 0x1A}, 0x1C, {0x08, 0x20, 0x10, 0x00, 0x00}}
#define CPSB_15 {0x0E, 0x0405, CPS1_NONE, CPS1_NONE, CPS1_NONE, CPS1_NONE, 0x02, {0x04, 0x06, 0x08, 0x0A}, 0x0C, {0x04, 0x02, 0x20, 0x00, 0x00}}
#define CPSB_16 {0x00, 0x0406, CPS1_NONE, CPS1_NONE, CPS1_NONE, CPS1_NONE, 0x0C, {0x0A, 0x08, 0x06, 0x04}, 0x02, {0x10, 0x0A, 0x0A, 0x00, 0x00}}
#define CPSB_17 {0x08, 0x0407, CPS1_NONE, CPS1_NONE, CPS1_NONE, CPS1_NONE, 0x14, {0x12, 0x10, 0x0E, 0x0C}, 0x0A, {0x08, 0x14, 0x02, 0x00, 0x00}}
#define CPSB_18 {0x10, 0x0408, CPS1_NONE, CPS1_NONE, CPS1_NONE, CPS1_NONE, 0x1C, {0x1A, 0x18, 0x16, 0x14}, 0x12, {0x10, 0x08, 0x02, 0x00, 0x00}}
#define CPSB_21_BT1 {0x32, 0x0800, 0x0E, 0x0C, 0x0A, 0x08, 0x28, {0x26, 0x24, 0x22, 0x20}, 0x30, {0x20, 0x04, 0x08, 0x12, 0x12}}
#define CPSB_21_BT2 {CPS1_NONE, 0xFFFF, 0x1E, 0x1C, 0x1A, 0x18, 0x20, {0x2E, 0x2C, 0x2A, 0x28}, 0x30, {0x30, 0x08, 0x30, 0x00, 0x00}}
#define CPSB_21_BT3 {CPS1_NONE, 0xFFFF, 0x06, 0x04, 0x02, 0x00, 0x20, {0x2E, 0x2C, 0x2A, 0x28}, 0x30, {0x20, 0x12, 0x12, 0x00, 0x00}}
#define CPSB_21_BT4 {CPS1_NONE, 0xFFFF, 0x06, 0x04, 0x02, 0x00, 0x28, {0x26, 0x24, 0x22, 0x20}, 0x30, {0x20, 0x10, 0x02, 0x00, 0x00}}
#define CPSB_21_BT5 {0x32, 0xFFFF, 0x0E, 0x0C, 0x0A, 0x08, 0x20, {0x2E, 0x2C, 0x2A, 0x28}, 0x30, {0x20, 0x04, 0x02, 0x00, 0x00}}
#define CPSB_21_BT6 {CPS1_NONE, 0xFFFF, CPS1_NONE, CPS1_NONE, CPS1_NONE, CPS1_NONE, 0x20, {0x2E, 0x2C, 0x2A, 0x28}, 0x30, {0x20, 0x14, 0x14, 0x00, 0x00}}
#define CPSB_21_BT7 {CPS1_NONE, 0xFFFF, CPS1_NONE, CPS1_NONE, CPS1_NONE, CPS1_NONE, 0x2C, {CPS1_NONE, CPS1_NONE, CPS1_NONE, CPS1_NONE}, 0x12, {0x14, 0x02, 0x14, 0x00, 0x00}}
#define CPSB_21_DEF {0x32, 0xFFFF, 0x00, 0x02, 0x04, 0x06, 0x26, {0x28, 0x2A, 0x2C, 0x2E}, 0x30, {0x02, 0x04, 0x08, 0x30, 0x30}}
#define CPSB_21_QS1 {CPS1_NONE, 0xFFFF, CPS1_NONE, CPS1_NONE, CPS1_NONE, CPS1_NONE, 0x22, {0x24, 0x26, 0x28, 0x2A}, 0x2C, {0x10, 0x08, 0x04, 0x00, 0x00}}
#define CPSB_21_QS2 {CPS1_NONE, 0xFFFF, CPS1_NONE, CPS1_NONE, CPS1_NONE, CPS1_NONE, 0x0A, {0x0C, 0x0E, 0x00, 0x02}, 0x04, {0x16, 0x16, 0x16, 0x00, 0x00}}
#define CPSB_21_QS3 {0x0E, 0x0C00, CPS1_NONE, CPS1_NONE, CPS1_NONE, CPS1_NONE, 0x12, {0x14, 0x16, 0x08, 0x0A}, 0x0C, {0x04, 0x02, 0x20, 0x00, 0x00}}
#define CPSB_21_QS4 {0x2E, 0x0C01, CPS1_NONE, CPS1_NONE, CPS1_NONE, CPS1_NONE, 0x16, {0x00, 0x02, 0x28, 0x2A}, 0x2C, {0x04, 0x08, 0x10, 0x00, 0x00}}
#define CPSB_21_QS5 {0x1E, 0x0C02, CPS1_NONE, CPS1_NONE, CPS1_NONE, CPS1_NONE, 0x2A, {0x2C, 0x2E, 0x30, 0x32}, 0x1C, {0x04, 0x08, 0x10, 0x00, 0x00}}
#define HACK_B_1 {CPS1_NONE, 0xFFFF, CPS1_NONE, CPS1_NONE, CPS1_NONE, CPS1_NONE, 0x14, {0x12, 0x10, 0x0E, 0x0C}, 0x0A, {0x0E, 0x0E, 0x0E, 0x30, 0x30}}
#define HACK_B_2 {CPS1_NONE, 0xFFFF, 0x0E, 0x0C, 0x0A, 0x08, 0x28, {0x26, 0x24, 0x22, 0x20}, 0x22, {0x20, 0x04, 0x08, 0x12, 0x12}}
#define HACK_B_4 {CPS1_NONE, 0xFFFF, CPS1_NONE, CPS1_NONE, CPS1_NONE, CPS1_NONE, 0x28, {0x26, 0x24, 0x22, 0x20}, 0x30, {0x40, 0x10, 0x02, 0x00, 0x00}}

/* The DIP switches the menu offers: bank, mask, key, MAME's name, choices,
 * then each choice's bits (cps1.h). */
static const Cps1Dip DIPS_0[] = {{0, 0x07, "coin_a", "Coin A", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x01, 0x02, 0x07, 0x06, 0x05, 0x04, 0x03}}, {0, 0x38, "coin_b", "Coin B", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x08, 0x10, 0x38, 0x30, 0x28, 0x20, 0x18}}, {0, 0x40, "demo_sounds", "Demo Sounds", "default=Board default|off=Off|on=On", {0x00, 0x40}}, {0, 0x80, "flip_screen", "Flip Screen", "default=Board default|off=Off|on=On", {0x80, 0x00}}, {1, 0x07, "difficulty", "Difficulty", "default=Board default|0-easiest=0 (Easiest)|1=1|2=2|3-normal=3 (Normal)|4=4|5=5|6=6|7-hardest=7 (Hardest)", {0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01, 0x00}}, {1, 0x80, "freeze", "Freeze", "default=Board default|off=Off|on=On", {0x80, 0x00}}, {0}};
static const Cps1Dip DIPS_1[] = {{0, 0x07, "difficulty", "Difficulty", "default=Board default|0-easiest=0 (Easiest)|1=1|2=2|3-normal=3 (Normal)|4=4|5=5|6=6|7-hardest=7 (Hardest)", {0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01, 0x00}}, {1, 0x07, "coin_a", "Coin A", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|2c-2c=2 Coins/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x01, 0x02, 0x07, 0x06, 0x05, 0x04, 0x03}}, {1, 0x38, "coin_b", "Coin B", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|2c-2c=2 Coins/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x08, 0x10, 0x38, 0x30, 0x28, 0x20, 0x18}}, {1, 0x40, "speed_up", "Speed up", "default=Board default|off=Off|on=On", {0x40, 0x00}}, {1, 0x80, "flip_screen", "Flip Screen", "default=Board default|off=Off|on=On", {0x80, 0x00}}, {2, 0x01, "slow_motion", "Slow Motion", "default=Board default|off=Off|on=On", {0x01, 0x00}}, {2, 0x02, "slowest_motion", "Slowest Motion", "default=Board default|off=Off|on=On", {0x02, 0x00}}, {2, 0xc0, "freeze", "Freeze", "default=Board default|off=Off|off-2=Off|on=On|on-with-alignment-character=On with Alignment Character", {0xc0, 0x80, 0x40, 0x00}}, {0}};
static const Cps1Dip DIPS_2[] = {{0, 0x07, "coin_a", "Coin A", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x01, 0x02, 0x07, 0x06, 0x05, 0x04, 0x03}}, {0, 0x38, "coin_b", "Coin B", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x08, 0x10, 0x38, 0x30, 0x28, 0x20, 0x18}}, {0, 0xc0, "cabinet", "Cabinet", "default=Board default|upright-1-player=Upright 1 Player|upright-2-players=Upright 2 Players|cocktail=Cocktail", {0xc0, 0x80, 0x00}}, {1, 0x07, "difficulty", "Difficulty", "default=Board default|1-easiest=1 (Easiest)|2=2|3=3|4-normal=4 (Normal)|5=5|6=6|7=7|8-hardest=8 (Hardest)", {0x04, 0x05, 0x06, 0x07, 0x03, 0x02, 0x01, 0x00}}, {1, 0x30, "bonus_life", "Bonus Life", "default=Board default|10k-30k-and-every-30k=10K, 30K and every 30K|20k-50k-and-every-70k=20K, 50K and every 70K|30k-60k-and-every-70k=30K, 60K and every 70K|40k-70k-and-every-80k=40K, 70K and every 80K", {0x20, 0x10, 0x30, 0x00}}, {2, 0x03, "lives", "Lives", "default=Board default|3=3|4=4|5=5|6=6", {0x03, 0x02, 0x01, 0x00}}, {2, 0x10, "flip_screen", "Flip Screen", "default=Board default|off=Off|on=On", {0x10, 0x00}}, {2, 0x20, "demo_sounds", "Demo Sounds", "default=Board default|on=On|off=Off", {0x20, 0x00}}, {2, 0x40, "allow_continue", "Allow Continue", "default=Board default|no=No|yes=Yes", {0x00, 0x40}}, {2, 0x80, "game_mode", "Game Mode", "default=Board default|game=Game|test=Test", {0x80, 0x00}}, {0}};
static const Cps1Dip DIPS_3[] = {{0, 0xc0, "cabinet", "Cabinet", "default=Board default|upright-1-player=Upright 1 Player|upright-2-players=Upright 2 Players|cocktail=Cocktail", {0xc0, 0x80, 0x00}}, {1, 0x80, "freeze", "Freeze", "default=Board default|off=Off|on=On", {0x80, 0x00}}, {2, 0x03, "lives", "Lives", "default=Board default|2=2|3=3|4=4|5=5", {0x00, 0x03, 0x02, 0x01}}, {2, 0x10, "flip_screen", "Flip Screen", "default=Board default|off=Off|on=On", {0x10, 0x00}}, {2, 0x20, "demo_sounds", "Demo Sounds", "default=Board default|on=On|off=Off", {0x20, 0x00}}, {2, 0x40, "allow_continue", "Allow Continue", "default=Board default|no=No|yes=Yes", {0x00, 0x40}}, {2, 0x80, "game_mode", "Game Mode", "default=Board default|game=Game|test=Test", {0x80, 0x00}}, {0}};
static const Cps1Dip DIPS_4[] = {{0, 0x07, "coin_a", "Coin A", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x01, 0x02, 0x07, 0x06, 0x05, 0x04, 0x03}}, {0, 0x38, "coin_b", "Coin B", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x08, 0x10, 0x38, 0x30, 0x28, 0x20, 0x18}}, {0, 0xc0, "cabinet", "Cabinet", "default=Board default|upright-1-player=Upright 1 Player|upright-2-players=Upright 2 Players|cocktail=Cocktail", {0xc0, 0x80, 0x00}}, {1, 0x07, "difficulty", "Difficulty", "default=Board default|1-easiest=1 (Easiest)|2=2|3=3|4-normal=4 (Normal)|5=5|6=6|7=7|8-hardest=8 (Hardest)", {0x04, 0x05, 0x06, 0x07, 0x03, 0x02, 0x01, 0x00}}, {1, 0x30, "bonus_life", "Bonus Life", "default=Board default|10k-30k-and-every-30k=10K, 30K and every 30K|20k-50k-and-every-70k=20K, 50K and every 70K|30k-60k-and-every-70k=30K, 60K and every 70K|40k-70k-and-every-80k=40K, 70K and every 80K", {0x20, 0x10, 0x30, 0x00}}, {1, 0x80, "freeze", "Freeze", "default=Board default|off=Off|on=On", {0x80, 0x00}}, {2, 0x03, "lives", "Lives", "default=Board default|3=3|4=4|5=5|6=6", {0x03, 0x02, 0x01, 0x00}}, {2, 0x10, "flip_screen", "Flip Screen", "default=Board default|off=Off|on=On", {0x10, 0x00}}, {2, 0x20, "demo_sounds", "Demo Sounds", "default=Board default|on=On|off=Off", {0x20, 0x00}}, {2, 0x40, "allow_continue", "Allow Continue", "default=Board default|no=No|yes=Yes", {0x00, 0x40}}, {2, 0x80, "game_mode", "Game Mode", "default=Board default|game=Game|test=Test", {0x80, 0x00}}, {0}};
static const Cps1Dip DIPS_5[] = {{0, 0x07, "coin_a", "Coin A", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x01, 0x02, 0x07, 0x06, 0x05, 0x04, 0x03}}, {0, 0x38, "coin_b", "Coin B", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x08, 0x10, 0x38, 0x30, 0x28, 0x20, 0x18}}, {0, 0xc0, "cabinet", "Cabinet", "default=Board default|upright-1-player=Upright 1 Player|upright-2-players=Upright 2 Players|cocktail=Cocktail", {0xc0, 0x80, 0x00}}, {1, 0x07, "difficulty", "Difficulty", "default=Board default|1-easiest=1 (Easiest)|2=2|3=3|4-normal=4 (Normal)|5=5|6=6|7=7|8-hardest=8 (Hardest)", {0x04, 0x05, 0x06, 0x07, 0x03, 0x02, 0x01, 0x00}}, {1, 0x30, "bonus_life", "Bonus Life", "default=Board default|10k-30k-and-every-30k=10K, 30K and every 30K|20k-50k-and-every-70k=20K, 50K and every 70K|30k-60k-and-every-70k=30K, 60K and every 70K|40k-70k-and-every-80k=40K, 70K and every 80K", {0x20, 0x10, 0x30, 0x00}}, {1, 0x80, "freeze", "Freeze", "default=Board default|off=Off|on=On", {0x80, 0x00}}, {2, 0x0f, "starting_level", "Starting Level", "default=Board default|level-1-1-3-lives=Level 1-1 (3 lives)|level-1-2-4-lives=Level 1-2 (4 lives)|level-2-1-5-lives=Level 2-1 (5 lives)|level-2-2-6-lives=Level 2-2 (6 lives)|level-3-1-3-lives=Level 3-1 (3 lives)|level-3-2-4-lives=Level 3-2 (4 lives)|level-4-1-5-lives=Level 4-1 (5 lives)|level-4-2-6-lives=Level 4-2 (6 lives)|level-5-1-3-lives=Level 5-1 (3 lives)|level-5-2-4-lives=Level 5-2 (4 lives)|level-6-5-lives=Level 6 (5 lives)|level-6-6-lives=Level 6 (6 lives)", {0x0f, 0x0e, 0x0d, 0x0c, 0x0b, 0x0a, 0x09, 0x08, 0x07, 0x06, 0x05, 0x04}}, {2, 0x10, "flip_screen", "Flip Screen", "default=Board default|off=Off|on=On", {0x10, 0x00}}, {2, 0x20, "demo_sounds", "Demo Sounds", "default=Board default|on=On|off=Off", {0x20, 0x00}}, {2, 0x40, "allow_continue", "Allow Continue", "default=Board default|no=No|yes=Yes", {0x00, 0x40}}, {2, 0x80, "game_mode", "Game Mode", "default=Board default|game=Game|test=Test", {0x80, 0x00}}, {0}};
static const Cps1Dip DIPS_6[] = {{0, 0x07, "coin_a", "Coin A", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x01, 0x02, 0x07, 0x06, 0x05, 0x04, 0x03}}, {0, 0x38, "coin_b", "Coin B", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x08, 0x10, 0x38, 0x30, 0x28, 0x20, 0x18}}, {0, 0xc0, "cabinet", "Cabinet", "default=Board default|upright-1-player=Upright 1 Player|upright-2-players=Upright 2 Players|cocktail=Cocktail", {0xc0, 0x80, 0x00}}, {1, 0x07, "difficulty", "Difficulty", "default=Board default|1-easiest=1 (Easiest)|2=2|3=3|4-normal=4 (Normal)|5=5|6=6|7=7|8-hardest=8 (Hardest)", {0x04, 0x05, 0x06, 0x07, 0x03, 0x02, 0x01, 0x00}}, {1, 0x30, "bonus_life", "Bonus Life", "default=Board default|20k-40k-then-every-60k=20K, 40K then every 60K|30k-50k-then-every-70k=30K, 50K then every 70K|20k-60k-only=20K & 60K only|30k-60k-only=30K & 60K only", {0x30, 0x20, 0x10, 0x00}}, {1, 0xc0, "internal_diff_on_life_loss", "Internal Diff. on Life Loss", "default=Board default|3=-3|1=-1|default-2=Default", {0xc0, 0x00, 0x80}}, {2, 0x03, "lives", "Lives", "default=Board default|2=2|3=3|4=4|5=5", {0x00, 0x03, 0x02, 0x01}}, {2, 0x04, "freeze", "Freeze", "default=Board default|off=Off|on=On", {0x04, 0x00}}, {2, 0x08, "free_play", "Free Play", "default=Board default|off=Off|on=On", {0x08, 0x00}}, {2, 0x10, "flip_screen", "Flip Screen", "default=Board default|off=Off|on=On", {0x10, 0x00}}, {2, 0x20, "demo_sounds", "Demo Sounds", "default=Board default|off=Off|on=On", {0x00, 0x20}}, {2, 0x40, "allow_continue", "Allow Continue", "default=Board default|no=No|yes=Yes", {0x00, 0x40}}, {2, 0x80, "game_mode", "Game Mode", "default=Board default|game=Game|test=Test", {0x80, 0x00}}, {0}};
static const Cps1Dip DIPS_7[] = {{0, 0x07, "coin_a", "Coin A", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x01, 0x02, 0x07, 0x06, 0x05, 0x04, 0x03}}, {0, 0x38, "coin_b", "Coin B", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x08, 0x10, 0x38, 0x30, 0x28, 0x20, 0x18}}, {0, 0xc0, "cabinet", "Cabinet", "default=Board default|upright-1-player=Upright 1 Player|upright-2-players=Upright 2 Players|cocktail=Cocktail", {0xc0, 0x80, 0x00}}, {1, 0x07, "difficulty", "Difficulty", "default=Board default|1-easiest=1 (Easiest)|2=2|3=3|4-normal=4 (Normal)|5=5|6=6|7=7|8-hardest=8 (Hardest)", {0x04, 0x05, 0x06, 0x07, 0x03, 0x02, 0x01, 0x00}}, {1, 0x08, "2_coins_to_start_1_to_continue", "2 Coins to Start, 1 to Continue", "default=Board default|off=Off|on=On", {0x08, 0x00}}, {1, 0x30, "bonus_life", "Bonus Life", "default=Board default|20k-40k-then-every-60k=20K, 40K then every 60K|30k-50k-then-every-70k=30K, 50K then every 70K|20k-60k-only=20K & 60K only|30k-60k-only=30K & 60K only", {0x30, 0x20, 0x10, 0x00}}, {1, 0xc0, "internal_diff_on_life_loss", "Internal Diff. on Life Loss", "default=Board default|3=-3|1=-1|default-2=Default", {0xc0, 0x00, 0x80}}, {2, 0x03, "lives", "Lives", "default=Board default|2=2|3=3|4=4|5=5", {0x00, 0x03, 0x02, 0x01}}, {2, 0x04, "freeze", "Freeze", "default=Board default|off=Off|on=On", {0x04, 0x00}}, {2, 0x08, "free_play", "Free Play", "default=Board default|off=Off|on=On", {0x08, 0x00}}, {2, 0x10, "flip_screen", "Flip Screen", "default=Board default|off=Off|on=On", {0x10, 0x00}}, {2, 0x20, "demo_sounds", "Demo Sounds", "default=Board default|off=Off|on=On", {0x00, 0x20}}, {2, 0x40, "allow_continue", "Allow Continue", "default=Board default|no=No|yes=Yes", {0x00, 0x40}}, {2, 0x80, "game_mode", "Game Mode", "default=Board default|game=Game|test=Test", {0x80, 0x00}}, {0}};
static const Cps1Dip DIPS_8[] = {{0, 0x07, "coin_a", "Coin A", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|2c-1c-1-to-continue=2 Coins/1 Credit (1 to continue)|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits", {0x01, 0x02, 0x03, 0x00, 0x07, 0x06, 0x05, 0x04}}, {0, 0x38, "coin_b", "Coin B", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|2c-1c-1-to-continue=2 Coins/1 Credit (1 to continue)|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits", {0x08, 0x10, 0x18, 0x00, 0x38, 0x30, 0x28, 0x20}}, {0, 0x80, "free_play", "Free Play", "default=Board default|off=Off|on=On", {0x80, 0x00}}, {1, 0x07, "difficulty", "Difficulty", "default=Board default|1-easiest=1 (Easiest)|2=2|3=3|4-normal=4 (Normal)|5=5|6=6|7=7|8-hardest=8 (Hardest)", {0x04, 0x05, 0x06, 0x07, 0x03, 0x02, 0x01, 0x00}}, {2, 0x01, "freeze", "Freeze", "default=Board default|off=Off|on=On", {0x01, 0x00}}, {2, 0x02, "turbo_mode", "Turbo Mode", "default=Board default|off=Off|on=On", {0x02, 0x00}}, {2, 0x10, "flip_screen", "Flip Screen", "default=Board default|off=Off|on=On", {0x10, 0x00}}, {2, 0x20, "demo_sounds", "Demo Sounds", "default=Board default|off=Off|on=On", {0x00, 0x20}}, {2, 0x40, "allow_continue", "Allow Continue", "default=Board default|no=No|yes=Yes", {0x00, 0x40}}, {2, 0x80, "game_mode", "Game Mode", "default=Board default|game=Game|test=Test", {0x80, 0x00}}, {0}};
static const Cps1Dip DIPS_9[] = {{2, 0x10, "flip_screen", "Flip Screen", "default=Board default|off=Off|on=On", {0x10, 0x00}}, {2, 0x40, "allow_continue", "Allow Continue", "default=Board default|no=No|yes=Yes", {0x00, 0x40}}, {2, 0x80, "game_mode", "Game Mode", "default=Board default|game=Game|test=Test", {0x80, 0x00}}, {0}};
static const Cps1Dip DIPS_10[] = {{0, 0x07, "coin_a", "Coin A", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|2c-1c-1-to-continue=2 Coins/1 Credit (1 to continue)|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits", {0x01, 0x02, 0x03, 0x00, 0x07, 0x06, 0x05, 0x04}}, {0, 0x38, "coin_b", "Coin B", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|2c-1c-1-to-continue=2 Coins/1 Credit (1 to continue)|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits", {0x08, 0x10, 0x18, 0x00, 0x38, 0x30, 0x28, 0x20}}, {1, 0x07, "difficulty", "Difficulty", "default=Board default|0-easiest=0 (Easiest)|1=1|2=2|3-normal=3 (Normal)|4=4|5=5|6=6|7-hardest=7 (Hardest)", {0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01, 0x00}}, {1, 0x18, "damage", "Damage", "default=Board default|small=Small|normal=Normal|big=Big|biggest=Biggest", {0x10, 0x18, 0x08, 0x00}}, {2, 0x04, "free_play", "Free Play", "default=Board default|off=Off|on=On", {0x04, 0x00}}, {2, 0x08, "freeze", "Freeze", "default=Board default|off=Off|on=On", {0x08, 0x00}}, {2, 0x10, "flip_screen", "Flip Screen", "default=Board default|off=Off|on=On", {0x10, 0x00}}, {2, 0x20, "demo_sounds", "Demo Sounds", "default=Board default|off=Off|on=On", {0x20, 0x00}}, {2, 0x40, "allow_continue", "Allow Continue", "default=Board default|no=No|yes=Yes", {0x40, 0x00}}, {2, 0x80, "game_mode", "Game Mode", "default=Board default|game=Game|test=Test", {0x80, 0x00}}, {0}};
static const Cps1Dip DIPS_11[] = {{0, 0x07, "coin_a", "Coin A", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x01, 0x02, 0x07, 0x06, 0x05, 0x04, 0x03}}, {0, 0x38, "coin_b", "Coin B", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x08, 0x10, 0x38, 0x30, 0x28, 0x20, 0x18}}, {0, 0x40, "2_coins_to_start_1_to_continue", "2 Coins to Start, 1 to Continue", "default=Board default|off=Off|on=On", {0x40, 0x00}}, {1, 0x07, "difficulty_level_1", "Difficulty Level 1", "default=Board default|easiest=Easiest|easier=Easier|easy=Easy|normal=Normal|medium=Medium|hard=Hard|harder=Harder|hardest=Hardest", {0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01, 0x00}}, {1, 0x18, "difficulty_level_2", "Difficulty Level 2", "default=Board default|easy=Easy|normal=Normal|hard=Hard|hardest=Hardest", {0x18, 0x10, 0x08, 0x00}}, {1, 0x60, "bonus_life", "Bonus Life", "default=Board default|100k=100k|200k=200k|100k-and-every-200k=100k and every 200k|none=None", {0x60, 0x40, 0x20, 0x00}}, {2, 0x03, "lives", "Lives", "default=Board default|1=1|2=2|3=3|4=4", {0x00, 0x03, 0x02, 0x01}}, {2, 0x04, "free_play", "Free Play", "default=Board default|off=Off|on=On", {0x04, 0x00}}, {2, 0x08, "freeze", "Freeze", "default=Board default|off=Off|on=On", {0x08, 0x00}}, {2, 0x10, "flip_screen", "Flip Screen", "default=Board default|off=Off|on=On", {0x10, 0x00}}, {2, 0x20, "demo_sounds", "Demo Sounds", "default=Board default|off=Off|on=On", {0x20, 0x00}}, {2, 0x40, "allow_continue", "Allow Continue", "default=Board default|no=No|yes=Yes", {0x40, 0x00}}, {2, 0x80, "game_mode", "Game Mode", "default=Board default|game=Game|test=Test", {0x80, 0x00}}, {0}};
static const Cps1Dip DIPS_12[] = {{0, 0x07, "coin_a", "Coin A", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x01, 0x02, 0x07, 0x06, 0x05, 0x04, 0x03}}, {0, 0x38, "coin_b", "Coin B", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x08, 0x10, 0x38, 0x30, 0x28, 0x20, 0x18}}, {0, 0x40, "2_coins_to_start_1_to_continue", "2 Coins to Start, 1 to Continue", "default=Board default|off=Off|on=On", {0x40, 0x00}}, {1, 0x07, "difficulty", "Difficulty", "default=Board default|0-easiest=0 (Easiest)|1=1|2=2|3-normal=3 (Normal)|4=4|5=5|6=6|7-hardest=7 (Hardest)", {0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01, 0x00}}, {1, 0x18, "level_up_timer", "Level Up Timer", "default=Board default|more-slowly=More Slowly|slowly=Slowly|quickly=Quickly|more-quickly=More Quickly", {0x18, 0x10, 0x08, 0x00}}, {1, 0x60, "bullet_s_speed", "Bullet's Speed", "default=Board default|very-slow=Very Slow|slow=Slow|fast=Fast|very-fast=Very Fast", {0x60, 0x40, 0x20, 0x00}}, {1, 0x80, "initial_vitality", "Initial Vitality", "default=Board default|3-bars=3 Bars|4-bars=4 Bars", {0x80, 0x00}}, {2, 0x01, "throttle_game_speed", "Throttle Game Speed", "default=Board default|off=Off|on=On", {0x00, 0x01}}, {2, 0x04, "free_play", "Free Play", "default=Board default|off=Off|on=On", {0x04, 0x00}}, {2, 0x08, "freeze", "Freeze", "default=Board default|off=Off|on=On", {0x08, 0x00}}, {2, 0x10, "flip_screen", "Flip Screen", "default=Board default|off=Off|on=On", {0x10, 0x00}}, {2, 0x20, "demo_sounds", "Demo Sounds", "default=Board default|off=Off|on=On", {0x20, 0x00}}, {2, 0x40, "allow_continue", "Allow Continue", "default=Board default|no=No|yes=Yes", {0x40, 0x00}}, {2, 0x80, "game_mode", "Game Mode", "default=Board default|game=Game|test=Test", {0x80, 0x00}}, {0}};
static const Cps1Dip DIPS_13[] = {{0, 0x07, "coinage", "Coinage", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x01, 0x02, 0x07, 0x06, 0x05, 0x04, 0x03}}, {0, 0x40, "2_coins_to_start_1_to_continue", "2 Coins to Start, 1 to Continue", "default=Board default|off=Off|on=On", {0x40, 0x00}}, {1, 0x07, "difficulty", "Difficulty", "default=Board default|0-easiest=0 (Easiest)|1=1|2=2|3-normal=3 (Normal)|4=4|5=5|6=6|7-hardest=7 (Hardest)", {0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01, 0x00}}, {1, 0x08, "coin_slots", "Coin Slots", "default=Board default|1=1|3=3", {0x00, 0x08}}, {1, 0x10, "play_mode", "Play Mode", "default=Board default|2-players=2 Players|3-players=3 Players", {0x00, 0x10}}, {2, 0x08, "freeze", "Freeze", "default=Board default|off=Off|on=On", {0x08, 0x00}}, {2, 0x10, "flip_screen", "Flip Screen", "default=Board default|off=Off|on=On", {0x10, 0x00}}, {2, 0x20, "demo_sounds", "Demo Sounds", "default=Board default|off=Off|on=On", {0x20, 0x00}}, {2, 0x40, "allow_continue", "Allow Continue", "default=Board default|no=No|yes=Yes", {0x40, 0x00}}, {0}};
static const Cps1Dip DIPS_14[] = {{0, 0x07, "coin_a", "Coin A", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x01, 0x02, 0x07, 0x06, 0x05, 0x04, 0x03}}, {0, 0x38, "coin_b", "Coin B", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x08, 0x10, 0x38, 0x30, 0x28, 0x20, 0x18}}, {1, 0x07, "difficulty", "Difficulty", "default=Board default|0-easiest=0 (Easiest)|1=1|2=2|3-normal=3 (Normal)|4=4|5=5|6=6|7-hardest=7 (Hardest)", {0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01, 0x00}}, {1, 0x38, "lives", "Lives", "default=Board default|1=1|2=2|3=3|4=4", {0x10, 0x18, 0x08, 0x00}}, {2, 0x04, "free_play", "Free Play", "default=Board default|off=Off|on=On", {0x04, 0x00}}, {2, 0x08, "freeze", "Freeze", "default=Board default|off=Off|on=On", {0x08, 0x00}}, {2, 0x10, "flip_screen", "Flip Screen", "default=Board default|off=Off|on=On", {0x10, 0x00}}, {2, 0x20, "demo_sounds", "Demo Sounds", "default=Board default|off=Off|on=On", {0x20, 0x00}}, {2, 0x40, "allow_continue", "Allow Continue", "default=Board default|no=No|yes=Yes", {0x40, 0x00}}, {2, 0x80, "game_mode", "Game Mode", "default=Board default|game=Game|test=Test", {0x80, 0x00}}, {0}};
static const Cps1Dip DIPS_15[] = {{0, 0x07, "coin_a", "Coin A", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x01, 0x02, 0x07, 0x06, 0x05, 0x04, 0x03}}, {0, 0x38, "coin_b", "Coin B", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x08, 0x10, 0x38, 0x30, 0x28, 0x20, 0x18}}, {0, 0x40, "2_coins_to_start_1_to_continue", "2 Coins to Start, 1 to Continue", "default=Board default|off=Off|on=On", {0x40, 0x00}}, {1, 0x07, "player_s_vitality_consumption", "Player's vitality consumption", "default=Board default|1-easiest=1 (Easiest)|2=2|3=3|4-normal=4 (Normal)|5=5|6=6|7=7|8-hardest=8 (Hardest)", {0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01, 0x00}}, {1, 0x38, "enemy_s_vitality_and_attacking", "Enemy's vitality and attacking power", "default=Board default|1-easiest=1 (Easiest)|2=2|3=3|4-normal=4 (Normal)|5=5|6=6|7=7|8-hardest=8 (Hardest)", {0x20, 0x28, 0x30, 0x38, 0x18, 0x10, 0x08, 0x00}}, {1, 0x40, "stage_select", "Stage Select", "default=Board default|off=Off|on=On", {0x40, 0x00}}, {2, 0x03, "vitality_packs", "Vitality Packs", "default=Board default|1=1|2=2|3-2-when-continue=3 (2 when continue)|4-3-when-continue=4 (3 when continue)", {0x00, 0x03, 0x02, 0x01}}, {2, 0x04, "free_play", "Free Play", "default=Board default|off=Off|on=On", {0x04, 0x00}}, {2, 0x08, "freeze", "Freeze", "default=Board default|off=Off|on=On", {0x08, 0x00}}, {2, 0x10, "flip_screen", "Flip Screen", "default=Board default|off=Off|on=On", {0x10, 0x00}}, {2, 0x20, "demo_sounds", "Demo Sounds", "default=Board default|off=Off|on=On", {0x20, 0x00}}, {2, 0x40, "allow_continue", "Allow Continue", "default=Board default|no=No|yes=Yes", {0x40, 0x00}}, {2, 0x80, "game_mode", "Game Mode", "default=Board default|game=Game|test=Test", {0x80, 0x00}}, {0}};
static const Cps1Dip DIPS_16[] = {{0, 0x07, "coin_a", "Coin A", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x01, 0x02, 0x07, 0x06, 0x05, 0x04, 0x03}}, {0, 0x38, "coin_b", "Coin B", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x08, 0x10, 0x38, 0x30, 0x28, 0x20, 0x18}}, {0, 0x40, "2_coins_to_start_1_to_continue", "2 Coins to Start, 1 to Continue", "default=Board default|off=Off|on=On", {0x40, 0x00}}, {1, 0x07, "difficulty_level_enemy_s_streng", "Difficulty Level (Enemy's Strength)", "default=Board default|1-easiest=1 (Easiest)|2=2|3=3|4-normal=4 (Normal)|5=5|6=6|7=7|8-hardest=8 (Hardest)", {0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01, 0x00}}, {1, 0x18, "difficulty_level_player_s_stren", "Difficulty Level (Player's Strength)", "default=Board default|easy=Easy|normal=Normal|hard=Hard|hardest=Hardest", {0x10, 0x18, 0x08, 0x00}}, {2, 0x04, "free_play", "Free Play", "default=Board default|off=Off|on=On", {0x04, 0x00}}, {2, 0x08, "freeze", "Freeze", "default=Board default|off=Off|on=On", {0x08, 0x00}}, {2, 0x10, "flip_screen", "Flip Screen", "default=Board default|off=Off|on=On", {0x10, 0x00}}, {2, 0x20, "demo_sounds", "Demo Sounds", "default=Board default|off=Off|on=On", {0x20, 0x00}}, {2, 0x40, "allow_continue", "Allow Continue", "default=Board default|no=No|yes=Yes", {0x40, 0x00}}, {2, 0x80, "game_mode", "Game Mode", "default=Board default|game=Game|test=Test", {0x80, 0x00}}, {0}};
static const Cps1Dip DIPS_17[] = {{0, 0x07, "coin_a", "Coin A", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x01, 0x02, 0x07, 0x06, 0x05, 0x04, 0x03}}, {0, 0x38, "coin_b", "Coin B", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x08, 0x10, 0x38, 0x30, 0x28, 0x20, 0x18}}, {0, 0x40, "2_coins_to_start_1_to_continue", "2 Coins to Start, 1 to Continue", "default=Board default|off=Off|on=On", {0x40, 0x00}}, {1, 0x07, "difficulty", "Difficulty", "default=Board default|0-easiest=0 (Easiest)|1=1|2=2|3-normal=3 (Normal)|4=4|5=5|6=6|7-hardest=7 (Hardest)", {0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01, 0x00}}, {1, 0x18, "life_bar", "Life Bar", "default=Board default|minimum=Minimum|medium=Medium|maximum=Maximum", {0x00, 0x18, 0x08}}, {2, 0x03, "lives", "Lives", "default=Board default|1=1|2=2|3=3|4=4", {0x02, 0x03, 0x01, 0x00}}, {2, 0x04, "free_play", "Free Play", "default=Board default|off=Off|on=On", {0x04, 0x00}}, {2, 0x08, "freeze", "Freeze", "default=Board default|off=Off|on=On", {0x08, 0x00}}, {2, 0x10, "flip_screen", "Flip Screen", "default=Board default|off=Off|on=On", {0x10, 0x00}}, {2, 0x20, "demo_sounds", "Demo Sounds", "default=Board default|off=Off|on=On", {0x20, 0x00}}, {2, 0x40, "allow_continue", "Allow Continue", "default=Board default|no=No|yes=Yes", {0x40, 0x00}}, {2, 0x80, "game_mode", "Game Mode", "default=Board default|game=Game|test=Test", {0x80, 0x00}}, {0}};
static const Cps1Dip DIPS_18[] = {{0, 0x07, "coin_a", "Coin A", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x01, 0x02, 0x07, 0x06, 0x05, 0x04, 0x03}}, {0, 0x38, "coin_b", "Coin B", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x08, 0x10, 0x38, 0x30, 0x28, 0x20, 0x18}}, {0, 0x40, "2_coins_to_start_1_to_continue", "2 Coins to Start, 1 to Continue", "default=Board default|off=Off|on=On", {0x40, 0x00}}, {1, 0x07, "difficulty", "Difficulty", "default=Board default|0-easiest=0 (Easiest)|1=1|2=2|3-normal=3 (Normal)|4=4|5=5|6=6|7-hardest=7 (Hardest)", {0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01, 0x00}}, {2, 0x04, "free_play", "Free Play", "default=Board default|off=Off|on=On", {0x04, 0x00}}, {2, 0x08, "freeze", "Freeze", "default=Board default|off=Off|on=On", {0x08, 0x00}}, {2, 0x10, "flip_screen", "Flip Screen", "default=Board default|off=Off|on=On", {0x10, 0x00}}, {2, 0x20, "demo_sounds", "Demo Sounds", "default=Board default|off=Off|on=On", {0x20, 0x00}}, {2, 0x40, "allow_continue", "Allow Continue", "default=Board default|no=No|yes=Yes", {0x40, 0x00}}, {2, 0x80, "game_mode", "Game Mode", "default=Board default|game=Game|test=Test", {0x80, 0x00}}, {0}};
static const Cps1Dip DIPS_19[] = {{0, 0x07, "coin_a", "Coin A", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x01, 0x02, 0x07, 0x06, 0x05, 0x04, 0x03}}, {0, 0x38, "coin_b", "Coin B", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x08, 0x10, 0x38, 0x30, 0x28, 0x20, 0x18}}, {0, 0x40, "2_coins_to_start_1_to_continue", "2 Coins to Start, 1 to Continue", "default=Board default|off=Off|on=On", {0x40, 0x00}}, {1, 0x07, "difficulty", "Difficulty", "default=Board default|0-easiest=0 (Easiest)|1=1|2=2|3-normal=3 (Normal)|4=4|5=5|6=6|7-hardest=7 (Hardest)", {0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01, 0x00}}, {1, 0x08, "2_players_game", "2 Players Game", "default=Board default|1-credit-no-continue=1 Credit/No Continue|2-credits-winner-continue=2 Credits/Winner Continue", {0x08, 0x00}}, {2, 0x04, "free_play", "Free Play", "default=Board default|off=Off|on=On", {0x04, 0x00}}, {2, 0x08, "freeze", "Freeze", "default=Board default|off=Off|on=On", {0x08, 0x00}}, {2, 0x10, "flip_screen", "Flip Screen", "default=Board default|off=Off|on=On", {0x10, 0x00}}, {2, 0x20, "demo_sounds", "Demo Sounds", "default=Board default|off=Off|on=On", {0x20, 0x00}}, {2, 0x40, "allow_continue", "Allow Continue", "default=Board default|no=No|yes=Yes", {0x40, 0x00}}, {2, 0x80, "game_mode", "Game Mode", "default=Board default|game=Game|test=Test", {0x80, 0x00}}, {0}};
static const Cps1Dip DIPS_20[] = {{0, 0x07, "coin_a", "Coin A", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x01, 0x02, 0x07, 0x06, 0x05, 0x04, 0x03}}, {0, 0x38, "coin_b", "Coin B", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x08, 0x10, 0x38, 0x30, 0x28, 0x20, 0x18}}, {0, 0x80, "freeze", "Freeze", "default=Board default|off=Off|on=On", {0x80, 0x00}}, {1, 0x03, "lives_midnight_wanderers", "Lives (Midnight Wanderers)", "default=Board default|1=1|2=2|3=3|5=5", {0x03, 0x02, 0x01, 0x00}}, {1, 0x0c, "difficulty_midnight_wanderers", "Difficulty (Midnight Wanderers)", "default=Board default|easy=Easy|normal=Normal|hard=Hard|hardest=Hardest", {0x0c, 0x08, 0x04, 0x00}}, {1, 0x30, "lives_chariot", "Lives (Chariot)", "default=Board default|1=1|2=2|3=3|5=5", {0x30, 0x20, 0x10, 0x00}}, {1, 0xc0, "difficulty_chariot", "Difficulty (Chariot)", "default=Board default|easy=Easy|normal=Normal|hard=Hard|hardest=Hardest", {0xc0, 0x80, 0x40, 0x00}}, {2, 0x03, "lives_don_t_pull", "Lives (Don't Pull)", "default=Board default|1=1|2=2|3=3|5=5", {0x03, 0x02, 0x01, 0x00}}, {2, 0x0c, "difficulty_don_t_pull", "Difficulty (Don't Pull)", "default=Board default|easy=Easy|normal=Normal|hard=Hard|hardest=Hardest", {0x0c, 0x08, 0x04, 0x00}}, {2, 0x10, "flip_screen", "Flip Screen", "default=Board default|off=Off|on=On", {0x10, 0x00}}, {2, 0x20, "demo_sounds", "Demo Sounds", "default=Board default|off=Off|on=On", {0x20, 0x00}}, {2, 0x40, "allow_continue", "Allow Continue", "default=Board default|no=No|yes=Yes", {0x40, 0x00}}, {2, 0x80, "game_mode", "Game Mode", "default=Board default|game=Game|test=Test", {0x80, 0x00}}, {0}};
static const Cps1Dip DIPS_21[] = {{0, 0x07, "coinage", "Coinage", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x01, 0x02, 0x07, 0x06, 0x05, 0x04, 0x03}}, {0, 0x08, "coin_slots", "Coin Slots", "default=Board default|1=1|3=3", {0x00, 0x08}}, {0, 0x10, "play_mode", "Play Mode", "default=Board default|2-players=2 Players|3-players=3 Players", {0x00, 0x10}}, {0, 0x40, "2_coins_to_start_1_to_continue", "2 Coins to Start, 1 to Continue", "default=Board default|off=Off|on=On", {0x40, 0x00}}, {1, 0x07, "difficulty", "Difficulty", "default=Board default|0-easiest=0 (Easiest)|1=1|2=2|3-normal=3 (Normal)|4=4|5=5|6=6|7-hardest=7 (Hardest)", {0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01, 0x00}}, {1, 0x38, "lives", "Lives", "default=Board default|1=1|2=2|3=3|4=4|5=5|6=6|7=7|8=8", {0x30, 0x38, 0x28, 0x20, 0x18, 0x10, 0x08, 0x00}}, {1, 0xc0, "bonus_life", "Bonus Life", "default=Board default|80k-and-every-400k=80k and every 400k|160k-and-every-450k=160k and every 450k|200k-and-every-450k=200k and every 450k|none=None", {0x80, 0x40, 0xc0, 0x00}}, {2, 0x04, "free_play", "Free Play", "default=Board default|off=Off|on=On", {0x04, 0x00}}, {2, 0x08, "freeze", "Freeze", "default=Board default|off=Off|on=On", {0x08, 0x00}}, {2, 0x10, "flip_screen", "Flip Screen", "default=Board default|off=Off|on=On", {0x10, 0x00}}, {2, 0x20, "demo_sounds", "Demo Sounds", "default=Board default|off=Off|on=On", {0x20, 0x00}}, {2, 0x40, "allow_continue", "Allow Continue", "default=Board default|no=No|yes=Yes", {0x40, 0x00}}, {2, 0x80, "game_mode", "Game Mode", "default=Board default|game=Game|test=Test", {0x80, 0x00}}, {0}};
static const Cps1Dip DIPS_22[] = {{0, 0x07, "coinage", "Coinage", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x01, 0x02, 0x07, 0x06, 0x05, 0x04, 0x03}}, {0, 0x08, "coin_slots", "Coin Slots", "default=Board default|1=1|3=3", {0x00, 0x08}}, {0, 0x10, "play_mode", "Play Mode", "default=Board default|2-players=2 Players|3-players=3 Players", {0x00, 0x10}}, {0, 0x40, "2_coins_to_start_1_to_continue", "2 Coins to Start, 1 to Continue", "default=Board default|off=Off|on=On", {0x40, 0x00}}, {1, 0x07, "difficulty", "Difficulty", "default=Board default|0-easiest=0 (Easiest)|1=1|2=2|3-normal=3 (Normal)|4=4|5=5|6=6|7-hardest=7 (Hardest)", {0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01, 0x00}}, {1, 0x38, "lives", "Lives", "default=Board default|1=1|2=2|3=3|4=4|5=5|6=6|7=7|8=8", {0x30, 0x38, 0x28, 0x20, 0x18, 0x10, 0x08, 0x00}}, {1, 0xc0, "bonus_life", "Bonus Life", "default=Board default|80k-and-every-400k=80k and every 400k|100k-and-every-450k=100k and every 450k|160k-and-every-450k=160k and every 450k|none=None", {0x80, 0xc0, 0x40, 0x00}}, {2, 0x04, "free_play", "Free Play", "default=Board default|off=Off|on=On", {0x04, 0x00}}, {2, 0x08, "freeze", "Freeze", "default=Board default|off=Off|on=On", {0x08, 0x00}}, {2, 0x10, "flip_screen", "Flip Screen", "default=Board default|off=Off|on=On", {0x10, 0x00}}, {2, 0x20, "demo_sounds", "Demo Sounds", "default=Board default|off=Off|on=On", {0x20, 0x00}}, {2, 0x40, "allow_continue", "Allow Continue", "default=Board default|no=No|yes=Yes", {0x40, 0x00}}, {2, 0x80, "game_mode", "Game Mode", "default=Board default|game=Game|test=Test", {0x80, 0x00}}, {0}};
static const Cps1Dip DIPS_23[] = {{0, 0x07, "coinage", "Coinage", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x01, 0x02, 0x07, 0x06, 0x05, 0x04, 0x03}}, {0, 0x40, "2_coins_to_start_1_to_continue", "2 Coins to Start, 1 to Continue", "default=Board default|off=Off|on=On", {0x40, 0x00}}, {1, 0x07, "difficulty_1", "Difficulty 1", "default=Board default|1-easiest=1 (Easiest)|2=2|3=3|4-normal=4 (Normal)|5=5|6=6|7=7|8-hardest=8 (Hardest)", {0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01, 0x00}}, {1, 0x18, "difficulty_2", "Difficulty 2", "default=Board default|easy=Easy|normal=Normal|hard=Hard|hardest=Hardest", {0x18, 0x10, 0x08, 0x00}}, {1, 0xc0, "play_mode", "Play Mode", "default=Board default|1-players=1 Players|2-players=2 Players|3-players=3 Players|4-players=4 Players", {0x40, 0xc0, 0x80, 0x00}}, {2, 0x03, "lives", "Lives", "default=Board default|1=1|2=2|3=3|4=4", {0x00, 0x03, 0x02, 0x01}}, {2, 0x04, "free_play", "Free Play", "default=Board default|off=Off|on=On", {0x04, 0x00}}, {2, 0x08, "freeze", "Freeze", "default=Board default|off=Off|on=On", {0x08, 0x00}}, {2, 0x10, "flip_screen", "Flip Screen", "default=Board default|off=Off|on=On", {0x10, 0x00}}, {2, 0x20, "demo_sounds", "Demo Sounds", "default=Board default|off=Off|on=On", {0x20, 0x00}}, {2, 0x40, "allow_continue", "Allow Continue", "default=Board default|no=No|yes=Yes", {0x40, 0x00}}, {2, 0x80, "game_mode", "Game Mode", "default=Board default|game=Game|test=Test", {0x80, 0x00}}, {0}};
static const Cps1Dip DIPS_24[] = {{0, 0x07, "coinage", "Coinage", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x01, 0x02, 0x07, 0x06, 0x05, 0x04, 0x03}}, {0, 0x40, "2_coins_to_start_1_to_continue", "2 Coins to Start, 1 to Continue", "default=Board default|off=Off|on=On", {0x40, 0x00}}, {1, 0x07, "enemy_s_attack_frequency", "Enemy's attack frequency", "default=Board default|1-easiest=1 (Easiest)|2=2|3=3|4-normal=4 (Normal)|5=5|6=6|7=7|8-hardest=8 (Hardest)", {0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01, 0x00}}, {1, 0x38, "enemy_s_attack_power", "Enemy's attack power", "default=Board default|1-easiest=1 (Easiest)|2=2|3=3|4-normal=4 (Normal)|5=5|6=6|7=7|8-hardest=8 (Hardest)", {0x00, 0x08, 0x10, 0x38, 0x30, 0x28, 0x20, 0x18}}, {1, 0x40, "coin_slots", "Coin Slots", "default=Board default|1=1|3=3", {0x00, 0x40}}, {1, 0x80, "play_mode", "Play Mode", "default=Board default|2-players=2 Players|3-players=3 Players", {0x00, 0x80}}, {2, 0x03, "lives", "Lives", "default=Board default|1=1|2=2|3=3|4=4", {0x00, 0x03, 0x02, 0x01}}, {2, 0x04, "free_play", "Free Play", "default=Board default|off=Off|on=On", {0x04, 0x00}}, {2, 0x08, "freeze", "Freeze", "default=Board default|off=Off|on=On", {0x08, 0x00}}, {2, 0x10, "flip_screen", "Flip Screen", "default=Board default|off=Off|on=On", {0x10, 0x00}}, {2, 0x20, "demo_sounds", "Demo Sounds", "default=Board default|off=Off|on=On", {0x20, 0x00}}, {2, 0x40, "allow_continue", "Allow Continue", "default=Board default|no=No|yes=Yes", {0x40, 0x00}}, {2, 0x80, "game_mode", "Game Mode", "default=Board default|game=Game|test=Test", {0x80, 0x00}}, {0}};
static const Cps1Dip DIPS_25[] = {{0, 0x07, "coin_a", "Coin A", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x01, 0x02, 0x07, 0x06, 0x05, 0x04, 0x03}}, {0, 0x38, "coin_b", "Coin B", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x08, 0x10, 0x38, 0x30, 0x28, 0x20, 0x18}}, {0, 0x40, "2_coins_to_start_1_to_continue", "2 Coins to Start, 1 to Continue", "default=Board default|off=Off|on=On", {0x40, 0x00}}, {1, 0x07, "difficulty", "Difficulty", "default=Board default|0-easiest=0 (Easiest)|1=1|2=2|3-normal=3 (Normal)|4=4|5=5|6=6|7-hardest=7 (Hardest)", {0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01, 0x00}}, {1, 0x08, "2_players_game", "2 Players Game", "default=Board default|2-credits-winner-continue=2 Credits/Winner Continue|1-credit-no-continue=1 Credit/No Continue", {0x08, 0x00}}, {2, 0x04, "free_play", "Free Play", "default=Board default|off=Off|on=On", {0x04, 0x00}}, {2, 0x08, "freeze", "Freeze", "default=Board default|off=Off|on=On", {0x08, 0x00}}, {2, 0x10, "flip_screen", "Flip Screen", "default=Board default|off=Off|on=On", {0x10, 0x00}}, {2, 0x20, "demo_sounds", "Demo Sounds", "default=Board default|off=Off|on=On", {0x20, 0x00}}, {2, 0x40, "allow_continue", "Allow Continue", "default=Board default|no=No|yes=Yes", {0x40, 0x00}}, {2, 0x80, "game_mode", "Game Mode", "default=Board default|game=Game|test=Test", {0x80, 0x00}}, {0}};
static const Cps1Dip DIPS_26[] = {{0, 0x07, "coin_a", "Coin A", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x01, 0x02, 0x07, 0x06, 0x05, 0x04, 0x03}}, {0, 0x38, "coin_b", "Coin B", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x08, 0x10, 0x38, 0x30, 0x28, 0x20, 0x18}}, {0, 0x40, "2_coins_to_start_1_to_continue", "2 Coins to Start, 1 to Continue", "default=Board default|off=Off|on=On", {0x40, 0x00}}, {1, 0x07, "difficulty", "Difficulty", "default=Board default|0-easiest=0 (Easiest)|1=1|2=2|3-normal=3 (Normal)|4=4|5=5|6=6|7-hardest=7 (Hardest)", {0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01, 0x00}}, {2, 0x01, "turbo_mode", "Turbo Mode", "default=Board default|off=Off|on=On", {0x01, 0x00}}, {2, 0x04, "free_play", "Free Play", "default=Board default|off=Off|on=On", {0x04, 0x00}}, {2, 0x08, "freeze", "Freeze", "default=Board default|off=Off|on=On", {0x08, 0x00}}, {2, 0x10, "flip_screen", "Flip Screen", "default=Board default|off=Off|on=On", {0x10, 0x00}}, {2, 0x20, "demo_sounds", "Demo Sounds", "default=Board default|off=Off|on=On", {0x20, 0x00}}, {2, 0x40, "allow_continue", "Allow Continue", "default=Board default|no=No|yes=Yes", {0x40, 0x00}}, {2, 0x80, "game_mode", "Game Mode", "default=Board default|game=Game|test=Test", {0x80, 0x00}}, {0}};
static const Cps1Dip DIPS_27[] = {{0, 0x07, "coin_a", "Coin A", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x01, 0x02, 0x07, 0x06, 0x05, 0x04, 0x03}}, {0, 0x38, "coin_b", "Coin B", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x08, 0x10, 0x38, 0x30, 0x28, 0x20, 0x18}}, {0, 0x40, "2_coins_to_start_1_to_continue", "2 Coins to Start, 1 to Continue", "default=Board default|off=Off|on=On", {0x40, 0x00}}, {1, 0x07, "difficulty", "Difficulty", "default=Board default|0-easiest=0 (Easiest)|1=1|2=2|3-normal=3 (Normal)|4=4|5=5|6=6|7-hardest=7 (Hardest)", {0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01, 0x00}}, {1, 0xf0, "turbo_vs_cpu", "Turbo Vs CPU", "default=Board default|off=Off|fixed-1=Fixed 1|fixed-2=Fixed 2|fixed-3=Fixed 3|fixed-4=Fixed 4|fixed-5=Fixed 5|fixed-6=Fixed 6|fixed-7=Fixed 7|progressive-1=Progressive 1|progressive-2=Progressive 2|progressive-3=Progressive 3|progressive-4=Progressive 4|progressive-5=Progressive 5|progressive-6=Progressive 6|progressive-7=Progressive 7|progressive-8=Progressive 8", {0xf0, 0xe0, 0xd0, 0xc0, 0xb0, 0xa0, 0x90, 0x80, 0x70, 0x60, 0x50, 0x40, 0x30, 0x20, 0x10, 0x00}}, {2, 0x01, "projectile_path", "Projectile Path", "default=Board default|homing=Homing|zigzag=Zigzag", {0x01, 0x00}}, {2, 0x04, "free_play", "Free Play", "default=Board default|off=Off|on=On", {0x04, 0x00}}, {2, 0x08, "freeze", "Freeze", "default=Board default|off=Off|on=On", {0x08, 0x00}}, {2, 0x10, "flip_screen", "Flip Screen", "default=Board default|off=Off|on=On", {0x10, 0x00}}, {2, 0x20, "demo_sounds", "Demo Sounds", "default=Board default|off=Off|on=On", {0x20, 0x00}}, {2, 0x40, "allow_continue", "Allow Continue", "default=Board default|no=No|yes=Yes", {0x40, 0x00}}, {2, 0x80, "game_mode", "Game Mode", "default=Board default|game=Game|test=Test", {0x80, 0x00}}, {0}};
static const Cps1Dip DIPS_28[] = {{0, 0x07, "coin_a", "Coin A", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x01, 0x02, 0x07, 0x06, 0x05, 0x04, 0x03}}, {0, 0x38, "coin_b", "Coin B", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x08, 0x10, 0x38, 0x30, 0x28, 0x20, 0x18}}, {0, 0x40, "2_coins_to_start_1_to_continue", "2 Coins to Start, 1 to Continue", "default=Board default|off=Off|on=On", {0x40, 0x00}}, {0, 0x80, "shot_type", "Shot Type", "default=Board default|directional-shots-curve-up-or-d=Directional shots curve up or down|3d-wave-shots-slow-med-fast=3D wave shots slow-med-fast", {0x80, 0x00}}, {1, 0x07, "difficulty", "Difficulty", "default=Board default|0-easiest=0 (Easiest)|1=1|2=2|3-normal=3 (Normal)|4=4|5=5|6=6|7-hardest=7 (Hardest)", {0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01, 0x00}}, {1, 0x38, "game_speed", "Game speed", "default=Board default|extremely-fast=Extremely fast|very-fast=Very fast|fast=Fast|normal=Normal|slow=Slow|very-slow=Very slow|slowest=Slowest|speed-test-mode=Speed test mode", {0x38, 0x30, 0x28, 0x20, 0x18, 0x10, 0x00, 0x08}}, {1, 0x40, "guile_special_rapid_multiple_sh", "Guile special rapid multiple shots", "default=Board default|off=Off|on=On", {0x40, 0x00}}, {1, 0x80, "blanka_special_rapid_multiple_s", "Blanka special rapid multiple shots", "default=Board default|off=Off|on=On", {0x80, 0x00}}, {2, 0x01, "ken_special_rapid_multiple_shot", "Ken special rapid multiple shots", "default=Board default|off=Off|on=On", {0x01, 0x00}}, {2, 0x02, "ryu_special_rapid_multiple_shot", "Ryu special rapid multiple shots", "default=Board default|off=Off|on=On", {0x02, 0x00}}, {2, 0x04, "free_play", "Free Play", "default=Board default|off=Off|on=On", {0x04, 0x00}}, {2, 0x08, "freeze", "Freeze", "default=Board default|off=Off|on=On", {0x08, 0x00}}, {2, 0x10, "flip_screen", "Flip Screen", "default=Board default|off=Off|on=On", {0x10, 0x00}}, {2, 0x20, "demo_sounds", "Demo Sounds", "default=Board default|off=Off|on=On", {0x20, 0x00}}, {2, 0x40, "allow_continue", "Allow Continue", "default=Board default|no=No|yes=Yes", {0x40, 0x00}}, {2, 0x80, "game_mode", "Game Mode", "default=Board default|game=Game|test=Test", {0x80, 0x00}}, {0}};
static const Cps1Dip DIPS_29[] = {{0, 0x07, "coin_a", "Coin A", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x01, 0x02, 0x07, 0x06, 0x05, 0x04, 0x03}}, {0, 0x38, "coin_b", "Coin B", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x08, 0x10, 0x38, 0x30, 0x28, 0x20, 0x18}}, {0, 0x40, "2_coins_to_start_1_to_continue", "2 Coins to Start, 1 to Continue", "default=Board default|off=Off|on=On", {0x40, 0x00}}, {1, 0x07, "difficulty", "Difficulty", "default=Board default|0-easiest=0 (Easiest)|1=1|2=2|3-normal=3 (Normal)|4=4|5=5|6=6|7-hardest=7 (Hardest)", {0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01, 0x00}}, {1, 0x18, "game_speed", "Game Speed", "default=Board default|normal=Normal|fast=Fast|very-fast=Very Fast|extremely-fast=Extremely Fast", {0x18, 0x10, 0x08, 0x00}}, {1, 0x20, "turbo_mode_enable", "Turbo Mode Enable", "default=Board default|off=Off|on=On", {0x20, 0x00}}, {2, 0x04, "free_play", "Free Play", "default=Board default|off=Off|on=On", {0x04, 0x00}}, {2, 0x08, "freeze", "Freeze", "default=Board default|off=Off|on=On", {0x08, 0x00}}, {2, 0x10, "flip_screen", "Flip Screen", "default=Board default|off=Off|on=On", {0x10, 0x00}}, {2, 0x20, "demo_sounds", "Demo Sounds", "default=Board default|off=Off|on=On", {0x20, 0x00}}, {2, 0x40, "allow_continue", "Allow Continue", "default=Board default|no=No|yes=Yes", {0x40, 0x00}}, {2, 0x80, "game_mode", "Game Mode", "default=Board default|game=Game|test=Test", {0x80, 0x00}}, {0}};
static const Cps1Dip DIPS_30[] = {{0, 0x07, "coin_a", "Coin A", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x01, 0x02, 0x07, 0x06, 0x05, 0x04, 0x03}}, {0, 0x38, "coin_b", "Coin B", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x08, 0x10, 0x38, 0x30, 0x28, 0x20, 0x18}}, {0, 0x40, "2_coins_to_start_1_to_continue", "2 Coins to Start, 1 to Continue", "default=Board default|off=Off|on=On", {0x40, 0x00}}, {1, 0x07, "difficulty", "Difficulty", "default=Board default|0-easiest=0 (Easiest)|1=1|2=2|3-normal=3 (Normal)|4=4|5=5|6=6|7-hardest=7 (Hardest)", {0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01, 0x00}}, {1, 0x10, "it_needs_to_be_high", "It needs to be High", "default=Board default|def-str-low=DEF_STR ( Low )|def-str-high=DEF_STR ( High )", {0x10, 0x00}}, {2, 0x04, "free_play", "Free Play", "default=Board default|off=Off|on=On", {0x04, 0x00}}, {2, 0x08, "freeze", "Freeze", "default=Board default|off=Off|on=On", {0x08, 0x00}}, {2, 0x10, "flip_screen", "Flip Screen", "default=Board default|off=Off|on=On", {0x10, 0x00}}, {2, 0x20, "demo_sounds", "Demo Sounds", "default=Board default|off=Off|on=On", {0x20, 0x00}}, {2, 0x40, "allow_continue", "Allow Continue", "default=Board default|no=No|yes=Yes", {0x40, 0x00}}, {2, 0x80, "game_mode", "Game Mode", "default=Board default|game=Game|test=Test", {0x80, 0x00}}, {0}};
static const Cps1Dip DIPS_31[] = {{0, 0x07, "coinage", "Coinage", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x01, 0x02, 0x07, 0x06, 0x05, 0x04, 0x03}}, {0, 0x40, "2_coins_to_start_1_to_continue", "2 Coins to Start, 1 to Continue", "default=Board default|off=Off|on=On", {0x40, 0x00}}, {0, 0x80, "extended_test_mode", "Extended Test Mode", "default=Board default|off=Off|on=On", {0x80, 0x00}}, {1, 0x07, "difficulty", "Difficulty", "default=Board default|0=0|1=1|2=2|3=3|4=4", {0x06, 0x05, 0x04, 0x03, 0x02}}, {1, 0x18, "extend", "Extend", "default=Board default|n=N|e=E|d=D", {0x18, 0x10, 0x00}}, {1, 0xe0, "lives", "Lives", "default=Board default|1=1|2=2|3=3|4=4|5=5", {0x00, 0x80, 0xe0, 0xa0, 0xc0}}, {2, 0x04, "free_play", "Free Play", "default=Board default|off=Off|on=On", {0x04, 0x00}}, {2, 0x08, "freeze", "Freeze", "default=Board default|off=Off|on=On", {0x08, 0x00}}, {2, 0x10, "flip_screen", "Flip Screen", "default=Board default|off=Off|on=On", {0x10, 0x00}}, {2, 0x20, "demo_sounds", "Demo Sounds", "default=Board default|off=Off|on=On", {0x20, 0x00}}, {2, 0x40, "allow_continue", "Allow Continue", "default=Board default|no=No|yes=Yes", {0x00, 0x40}}, {2, 0x80, "game_mode", "Game Mode", "default=Board default|game=Game|test=Test", {0x80, 0x00}}, {0}};
static const Cps1Dip DIPS_32[] = {{0, 0x07, "coin_a", "Coin A", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x01, 0x02, 0x07, 0x06, 0x05, 0x04, 0x03}}, {0, 0x38, "coin_b", "Coin B", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x08, 0x10, 0x38, 0x30, 0x28, 0x20, 0x18}}, {0, 0x40, "2_coins_to_start_1_to_continue", "2 Coins to Start, 1 to Continue", "default=Board default|off=Off|on=On", {0x40, 0x00}}, {1, 0x07, "difficulty", "Difficulty", "default=Board default|0-easiest=0 (Easiest)|1=1|2=2|3-normal=3 (Normal)|4=4|5=5|6=6|7-hardest=7 (Hardest)", {0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01, 0x00}}, {1, 0x18, "bonus_life", "Bonus Life", "default=Board default|600k-and-every-1-400k=600k and every 1.400k|600k-2-000k-and-4500k=600k 2.000k and 4500k|1-200k-3-500k=1.200k 3.500k|2000k-only=2000k only", {0x18, 0x10, 0x08, 0x00}}, {2, 0x03, "lives", "Lives", "default=Board default|1=1|2=2|3=3|4=4", {0x02, 0x01, 0x03, 0x00}}, {2, 0x04, "free_play", "Free Play", "default=Board default|off=Off|on=On", {0x04, 0x00}}, {2, 0x08, "freeze", "Freeze", "default=Board default|off=Off|on=On", {0x08, 0x00}}, {2, 0x10, "flip_screen", "Flip Screen", "default=Board default|off=Off|on=On", {0x10, 0x00}}, {2, 0x20, "demo_sounds", "Demo Sounds", "default=Board default|off=Off|on=On", {0x20, 0x00}}, {2, 0x40, "allow_continue", "Allow Continue", "default=Board default|no=No|yes=Yes", {0x40, 0x00}}, {2, 0x80, "game_mode", "Game Mode", "default=Board default|game=Game|test=Test", {0x80, 0x00}}, {0}};
static const Cps1Dip DIPS_33[] = {{0, 0x07, "coinage", "Coinage", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x01, 0x02, 0x07, 0x06, 0x05, 0x04, 0x03}}, {0, 0x40, "2_coins_to_start_1_to_continue", "2 Coins to Start, 1 to Continue", "default=Board default|off=Off|on=On", {0x40, 0x00}}, {1, 0x07, "difficulty", "Difficulty", "default=Board default|easiest=Easiest|easy=Easy|normal=Normal|hard=Hard|hardest=Hardest", {0x06, 0x05, 0x04, 0x03, 0x02}}, {1, 0x18, "wisdom_questions_to_win_game", "Wisdom (questions to win game)", "default=Board default|easy=Easy|normal=Normal|hard=Hard|hardest=Hardest", {0x18, 0x10, 0x08, 0x00}}, {1, 0xe0, "lives", "Lives", "default=Board default|1=1|2=2|3=3|4=4|5=5", {0x60, 0x80, 0xa0, 0xc0, 0xe0}}, {2, 0x04, "free_play", "Free Play", "default=Board default|off=Off|on=On", {0x04, 0x00}}, {2, 0x08, "freeze", "Freeze", "default=Board default|off=Off|on=On", {0x08, 0x00}}, {2, 0x10, "flip_screen", "Flip Screen", "default=Board default|off=Off|on=On", {0x10, 0x00}}, {2, 0x20, "demo_sounds", "Demo Sounds", "default=Board default|off=Off|on=On", {0x00, 0x20}}, {2, 0x40, "allow_continue", "Allow Continue", "default=Board default|no=No|yes=Yes", {0x00, 0x40}}, {2, 0x80, "game_mode", "Game Mode", "default=Board default|game=Game|test=Test", {0x80, 0x00}}, {0}};
static const Cps1Dip DIPS_34[] = {{0, 0x07, "coinage", "Coinage", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x01, 0x02, 0x07, 0x06, 0x05, 0x04, 0x03}}, {0, 0x40, "2_coins_to_start_1_to_continue", "2 Coins to Start, 1 to Continue", "default=Board default|off=Off|on=On", {0x40, 0x00}}, {1, 0x07, "difficulty", "Difficulty", "default=Board default|0=0|1=1|2=2|3=3|4=4", {0x07, 0x06, 0x05, 0x04, 0x03}}, {1, 0xe0, "lives", "Lives", "default=Board default|1=1|2=2|3=3", {0xa0, 0xc0, 0xe0}}, {2, 0x04, "free_play", "Free Play", "default=Board default|off=Off|on=On", {0x04, 0x00}}, {2, 0x08, "freeze", "Freeze", "default=Board default|off=Off|on=On", {0x08, 0x00}}, {2, 0x10, "flip_screen", "Flip Screen", "default=Board default|off=Off|on=On", {0x10, 0x00}}, {2, 0x20, "demo_sounds", "Demo Sounds", "default=Board default|off=Off|on=On", {0x20, 0x00}}, {2, 0x40, "allow_continue", "Allow Continue", "default=Board default|no=No|yes=Yes", {0x00, 0x40}}, {2, 0x80, "game_mode", "Game Mode", "default=Board default|game=Game|test=Test", {0x80, 0x00}}, {0}};
static const Cps1Dip DIPS_35[] = {{2, 0x08, "freeze", "Freeze", "default=Board default|off=Off|on=On", {0x08, 0x00}}, {0}};
static const Cps1Dip DIPS_36[] = {{0, 0x03, "coin_a", "Coin A", "default=Board default|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits", {0x03, 0x02, 0x01, 0x00}}, {1, 0x07, "difficulty", "Difficulty", "default=Board default|extra-easy=Extra Easy|very-easy=Very Easy|easy=Easy|normal=Normal|hard=Hard|very-hard=Very Hard|extra-hard=Extra Hard|hardest=Hardest", {0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01, 0x00}}, {1, 0x70, "lives", "Lives", "default=Board default|start-4-continue-5=Start 4 Continue 5|start-3-continue-4=Start 3 Continue 4|start-2-continue-3=Start 2 Continue 3|start-1-continue-2=Start 1 Continue 2|start-4-continue-4=Start 4 Continue 4|start-3-continue-3=Start 3 Continue 3|start-2-continue-2=Start 2 Continue 2|start-1-continue-1=Start 1 Continue 1", {0x00, 0x10, 0x20, 0x30, 0x40, 0x50, 0x60, 0x70}}, {2, 0x03, "coin_slots", "Coin Slots", "default=Board default|2-players-1-shooter=2 Players 1 Shooter|3-players-1-shooter=3 Players 1 Shooter|3-players-3-shooters=3 Players 3 Shooters", {0x01, 0x02, 0x03}}, {0}};
static const Cps1Dip DIPS_37[] = {{0, 0x07, "coinage", "Coinage", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x01, 0x02, 0x07, 0x06, 0x05, 0x04, 0x03}}, {0, 0x08, "coin_slots", "Coin Slots", "default=Board default|1=1|3=3", {0x00, 0x08}}, {0, 0x10, "play_mode", "Play Mode", "default=Board default|2-players=2 Players|3-players=3 Players", {0x00, 0x10}}, {0, 0x40, "2_coins_to_start_1_to_continue", "2 Coins to Start, 1 to Continue", "default=Board default|off=Off|on=On", {0x40, 0x00}}, {1, 0x07, "difficulty_level_1", "Difficulty Level 1", "default=Board default|easiest=Easiest|easier=Easier|easy=Easy|normal=Normal|medium=Medium|hard=Hard|harder=Harder|hardest=Hardest", {0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01, 0x00}}, {1, 0x18, "difficulty_level_2", "Difficulty Level 2", "default=Board default|easy=Easy|normal=Normal|hard=Hard|hardest=Hardest", {0x18, 0x10, 0x08, 0x00}}, {1, 0x60, "bonus_life", "Bonus Life", "default=Board default|300k-and-700k=300k and 700k|500k-and-1000k=500k and 1000k|1000k=1000k|none=None", {0x60, 0x40, 0x20, 0x00}}, {2, 0x03, "lives", "Lives", "default=Board default|4=4|3=3|2=2|1=1", {0x00, 0x01, 0x02, 0x03}}, {2, 0x04, "free_play", "Free Play", "default=Board default|off=Off|on=On", {0x04, 0x00}}, {2, 0x08, "freeze", "Freeze", "default=Board default|off=Off|on=On", {0x08, 0x00}}, {2, 0x10, "flip_screen", "Flip Screen", "default=Board default|off=Off|on=On", {0x10, 0x00}}, {2, 0x20, "demo_sounds", "Demo Sounds", "default=Board default|off=Off|on=On", {0x20, 0x00}}, {2, 0x40, "allow_continue", "Allow Continue", "default=Board default|no=No|yes=Yes", {0x40, 0x00}}, {2, 0x80, "game_mode", "Game Mode", "default=Board default|game=Game|test=Test", {0x80, 0x00}}, {0}};
static const Cps1Dip DIPS_38[] = {{0, 0x07, "coinage", "Coinage", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x01, 0x02, 0x07, 0x06, 0x05, 0x04, 0x03}}, {0, 0x08, "2_coins_to_start_1_to_continue", "2 Coins to Start, 1 to Continue", "default=Board default|off=Off|on=On", {0x08, 0x00}}, {0, 0x30, "lives", "Lives", "default=Board default|1=1|2=2|3=3|4=4", {0x30, 0x20, 0x10, 0x00}}, {0, 0x40, "sound", "Sound", "default=Board default|q-sound=Q Sound|monaural=Monaural", {0x40, 0x00}}, {0, 0x80, "flip_screen", "Flip Screen", "default=Board default|off=Off|on=On", {0x80, 0x00}}, {1, 0x07, "difficulty", "Difficulty", "default=Board default|extra-easy=Extra Easy|very-easy=Very Easy|easy=Easy|normal=Normal|hard=Hard|very-hard=Very Hard|extra-hard=Extra Hard|hardest=Hardest", {0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01, 0x00}}, {1, 0x18, "extend", "Extend", "default=Board default|800000=800000|1800000=1800000|2800000=2800000|no-extend=No Extend", {0x18, 0x10, 0x08, 0x00}}, {1, 0x20, "allow_continue", "Allow Continue", "default=Board default|no=No|yes=Yes", {0x20, 0x00}}, {1, 0x40, "demo_sounds", "Demo Sounds", "default=Board default|off=Off|on=On", {0x40, 0x00}}, {0}};
static const Cps1Dip DIPS_39[] = {{0, 0x07, "coinage", "Coinage", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x01, 0x02, 0x07, 0x06, 0x05, 0x04, 0x03}}, {0, 0x08, "coin_slots", "Coin Slots", "default=Board default|1=1|2=2", {0x08, 0x00}}, {1, 0x07, "difficulty", "Difficulty", "default=Board default|0-easiest=0 (Easiest)|1=1|2=2|3-normal=3 (Normal)|4=4|5=5|6=6|7-hardest=7 (Hardest)", {0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01, 0x00}}, {1, 0xc0, "vs_play_mode", "Vs Play Mode", "default=Board default|1-game-match=1 Game Match|3-games-match=3 Games Match|5-games-match=5 Games Match|7-games-match=7 Games Match", {0xc0, 0x80, 0x40, 0x00}}, {2, 0x08, "freeze", "Freeze", "default=Board default|off=Off|on=On", {0x08, 0x00}}, {2, 0x10, "flip_screen", "Flip Screen", "default=Board default|off=Off|on=On", {0x10, 0x00}}, {2, 0x20, "demo_sounds", "Demo Sounds", "default=Board default|off=Off|on=On", {0x20, 0x00}}, {2, 0x80, "game_mode", "Game Mode", "default=Board default|game=Game|test=Test", {0x80, 0x00}}, {0}};
static const Cps1Dip DIPS_40[] = {{0, 0x07, "coinage", "Coinage", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x01, 0x02, 0x07, 0x06, 0x05, 0x04, 0x03}}, {0, 0x40, "2_coins_to_start_1_to_continue", "2 Coins to Start, 1 to Continue", "default=Board default|off=Off|on=On", {0x40, 0x00}}, {1, 0x07, "difficulty", "Difficulty", "default=Board default|0-easiest=0 (Easiest)|1=1|2=2|3-normal=3 (Normal)|4=4|5=5|6=6|7-hardest=7 (Hardest)", {0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01, 0x00}}, {1, 0xe0, "lives", "Lives", "default=Board default|1=1|2=2|3=3|4=4|5=5", {0x60, 0x80, 0xe0, 0xa0, 0xc0}}, {2, 0x02, "infinite_lives_cheat", "Infinite Lives (Cheat)", "default=Board default|off=Off|on=On", {0x02, 0x00}}, {2, 0x04, "free_play", "Free Play", "default=Board default|off=Off|on=On", {0x04, 0x00}}, {2, 0x08, "freeze", "Freeze", "default=Board default|off=Off|on=On", {0x08, 0x00}}, {2, 0x10, "flip_screen", "Flip Screen", "default=Board default|off=Off|on=On", {0x10, 0x00}}, {2, 0x20, "demo_sounds", "Demo Sounds", "default=Board default|off=Off|on=On", {0x20, 0x00}}, {2, 0x40, "allow_continue", "Allow Continue", "default=Board default|no=No|yes=Yes", {0x00, 0x40}}, {2, 0x80, "game_mode", "Game Mode", "default=Board default|game=Game|test=Test", {0x80, 0x00}}, {0}};
static const Cps1Dip DIPS_41[] = {{0, 0x1f, "coinage", "Coinage", "default=Board default|9c-1c=9 Coins/1 Credit|8c-1c=8 Coins/1 Credit|7c-1c=7 Coins/1 Credit|6c-1c=6 Coins/1 Credit|5c-1c=5 Coins/1 Credit|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|2-coins-to-start-1-to-continue=2 Coins to Start, 1 to Continue|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-5c=1 Coin/5 Credits|1c-6c=1 Coin/6 Credits|1c-7c=1 Coin/7 Credits|1c-8c=1 Coin/8 Credits|1c-9c=1 Coin/9 Credits|free-play=Free Play", {0x0f, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x0e, 0x1f, 0x1e, 0x1d, 0x1c, 0x1b, 0x1a, 0x19, 0x18, 0x17, 0x0d}}, {0, 0x60, "coin_slots", "Coin slots", "default=Board default|1-common=1, Common|2-common=2, Common|2-individual=2, Individual", {0x20, 0x60, 0x40}}, {1, 0x03, "difficulty", "Difficulty", "default=Board default|easy=Easy|normal=Normal|hard=Hard|hardest=Hardest", {0x03, 0x02, 0x01, 0x00}}, {1, 0x0c, "time", "Time", "default=Board default|100=100|90=90|70=70|60=60", {0x0c, 0x08, 0x04, 0x00}}, {1, 0x40, "voice", "Voice", "default=Board default|off=Off|on=On", {0x00, 0x40}}, {2, 0x01, "flip_screen", "Flip Screen", "default=Board default|off=Off|on=On", {0x01, 0x00}}, {2, 0x02, "demo_sounds", "Demo Sounds", "default=Board default|off=Off|on=On", {0x00, 0x02}}, {2, 0x04, "allow_continue", "Allow Continue", "default=Board default|no=No|yes=Yes", {0x00, 0x04}}, {2, 0x80, "game_mode", "Game Mode", "default=Board default|game=Game|test=Test", {0x80, 0x00}}, {0}};
static const Cps1Dip DIPS_42[] = {{0, 0x1f, "coinage", "Coinage", "default=Board default|9c-1c=9 Coins/1 Credit|8c-1c=8 Coins/1 Credit|7c-1c=7 Coins/1 Credit|6c-1c=6 Coins/1 Credit|5c-1c=5 Coins/1 Credit|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|2-coins-to-start-1-to-continue=2 Coins to Start, 1 to Continue|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-5c=1 Coin/5 Credits|1c-6c=1 Coin/6 Credits|1c-7c=1 Coin/7 Credits|1c-8c=1 Coin/8 Credits|1c-9c=1 Coin/9 Credits|free-play=Free Play", {0x0f, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x0e, 0x1f, 0x1e, 0x1d, 0x1c, 0x1b, 0x1a, 0x19, 0x18, 0x17, 0x0d}}, {0, 0x60, "coin_slots", "Coin slots", "default=Board default|1-common=1, Common|2-common=2, Common|2-individual=2, Individual", {0x20, 0x60, 0x40}}, {1, 0x03, "difficulty", "Difficulty", "default=Board default|easy=Easy|normal=Normal|hard=Hard|hardest=Hardest", {0x03, 0x02, 0x01, 0x00}}, {1, 0x0c, "time", "Time", "default=Board default|100=100|90=90|70=70|60=60", {0x0c, 0x08, 0x04, 0x00}}, {2, 0x01, "flip_screen", "Flip Screen", "default=Board default|off=Off|on=On", {0x01, 0x00}}, {2, 0x02, "demo_sounds", "Demo Sounds", "default=Board default|off=Off|on=On", {0x00, 0x02}}, {2, 0x04, "allow_continue", "Allow Continue", "default=Board default|no=No|yes=Yes", {0x00, 0x04}}, {2, 0x80, "game_mode", "Game Mode", "default=Board default|game=Game|test=Test", {0x80, 0x00}}, {0}};
static const Cps1Dip DIPS_43[] = {{0, 0x03, "coinage", "Coinage", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit", {0x00, 0x01, 0x03, 0x02}}, {1, 0x03, "demo_sounds", "Demo Sounds", "default=Board default|off=Off|every-4=Every 4|every-2=Every 2|on=On", {0x00, 0x01, 0x02, 0x03}}, {1, 0x04, "prize_mode", "Prize Mode", "default=Board default|not-used=Not Used|used=Used", {0x00, 0x04}}, {1, 0x08, "credit_mode", "Credit Mode", "default=Board default|off=Off|on=On", {0x08, 0x00}}, {1, 0x10, "max_stage", "Max Stage", "default=Board default|2=2|3=3", {0x00, 0x10}}, {1, 0x20, "card_check", "Card Check", "default=Board default|off=Off|on=On", {0x20, 0x00}}, {2, 0x02, "body_check", "Body Check", "default=Board default|off=Off|on=On", {0x02, 0x00}}, {2, 0x08, "screen_stop", "Screen Stop", "default=Board default|off=Off|on=On", {0x08, 0x00}}, {2, 0x10, "flip_screen", "Flip Screen", "default=Board default|off=Off|on=On", {0x10, 0x00}}, {0}};
static const Cps1Dip DIPS_45[] = {{0, 0x07, "coinage", "Coinage", "default=Board default|4c-1c=4 Coins/1 Credit|3c-1c=3 Coins/1 Credit|2c-1c=2 Coins/1 Credit|1c-1c=1 Coin/1 Credit|1c-2c=1 Coin/2 Credits|1c-3c=1 Coin/3 Credits|1c-4c=1 Coin/4 Credits|1c-6c=1 Coin/6 Credits", {0x00, 0x01, 0x02, 0x07, 0x06, 0x05, 0x04, 0x03}}, {1, 0x07, "game_level", "Game level", "default=Board default|easy-3=Easy 3|easy-2=Easy 2|easy-1=Easy 1|normal=Normal|hard-1=Hard 1|hard-2=Hard 2|hard-3=Hard 3|hard-4=Hard 4", {0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01, 0x00}}, {1, 0x18, "player", "Player", "default=Board default|1=1|2=2|3=3|4=4", {0x08, 0x10, 0x18, 0x00}}, {1, 0x60, "extend", "Extend", "default=Board default|30k-250k-1m-3m-7m=30K, 250K, 1M, 3M, 7M|80k-500k-2m-5m-10m=80K, 500k, 2M, 5M, 10M|250k-1m-3m-7m-15m=250K, 1M, 3M, 7M, 15M|not-extend=Not extend", {0x00, 0x20, 0x40, 0x60}}, {1, 0x80, "free_play", "Free play", "default=Board default|off=Off|on=On", {0x80, 0x00}}, {2, 0x10, "flip_screen", "Flip Screen", "default=Board default|off=Off|on=On", {0x10, 0x00}}, {2, 0x20, "demo_sounds", "Demo Sounds", "default=Board default|off=Off|on=On", {0x20, 0x00}}, {2, 0x40, "allow_continue", "Allow Continue", "default=Board default|no=No|yes=Yes", {0x40, 0x00}}, {0}};

const Cps1Game cps1_games[] = {
    /* MAME forgottn (forgottn), CPS_B_01 mapper_LW621 */
    {"forgottn", "Forgotten Worlds (World, newer)", CPS1_PLAIN, {1024 * K, 4096 * K, 64 * K, 256 * K}, CPSB_01, 31, {
        {0x73e920b7, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* lw40.12f */
        {0x58210b9e, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* lw41.12h */
        {0xbea45994, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* lw42.13f */
        {0x539b2339, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* lw43.13h */
        {0xfd252a26, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* lw-07.10g */
        {0x4bd75fee, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000000, 0, 0, 0},  /* lw_2.2b */
        {0x65f41485, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000001, 0, 0, 0},  /* lw_1.2a */
        {0x25a8e43c, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 0},  /* lw-08.9b */
        {0xb4b6241b, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000004, 0, 0, 0},  /* lw_18.5e */
        {0xc5eea115, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000005, 0, 0, 0},  /* lw_17.5c */
        {0xb385954e, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000006, 0, 0, 0},  /* lw_30.8h */
        {0x7bda1ac6, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000007, 0, 0, 0},  /* lw_29.8f */
        {0x50cf757f, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100000, 0, 0, 0},  /* lw_4.3b */
        {0xc03ef278, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100001, 0, 0, 0},  /* lw_3.3a */
        {0xdf1a3665, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100004, 0, 0, 0},  /* lw_20.7e */
        {0x15af8440, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100005, 0, 0, 0},  /* lw_19.7c */
        {0x30967a15, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100006, 0, 0, 0},  /* lw_32.9h */
        {0xc49d37fb, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100007, 0, 0, 0},  /* lw_31.9f */
        {0x43e6c5c8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 0},  /* lw-02.6b */
        {0x82862cce, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200002, 0, 0, 0},  /* lw_14.10b */
        {0xb81c0e96, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200003, 0, 0, 0},  /* lw_13.10a */
        {0x5b9edffc, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 0},  /* lw-06.9d */
        {0x57bcd032, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200006, 0, 0, 0},  /* lw_26.10e */
        {0xbac91554, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200007, 0, 0, 0},  /* lw_25.10c */
        {0x40b26554, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300002, 0, 0, 0},  /* lw_16.11b */
        {0x1b7d2e07, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300003, 0, 0, 0},  /* lw_15.11a */
        {0xa805ad30, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300006, 0, 0, 0},  /* lw_28.11e */
        {0x103c1bd2, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300007, 0, 0, 0},  /* lw_27.11c */
        {0x59df2a63, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* lw_37.13c */
        {0x807d051f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* lw-03u.12e */
        {0xe6cd098e, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 0},  /* lw-04u.13e */
    }, MAPPER_LW621, 10, {0xFF, 0xFC, 0xFF}, CPS1_NONE, CPS1_NONE, NULL, 1, 0x200000, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_0},
    /* MAME forgottna (forgottn), CPS_B_01 mapper_LW621 */
    {"forgottna", "Forgotten Worlds (World)", CPS1_PLAIN, {1024 * K, 4096 * K, 64 * K, 256 * K}, CPSB_01, 28, {
        {0x73e920b7, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 1},  /* lw11.12f */
        {0x50d7012d, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* lw15.12h */
        {0xbea45994, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 1},  /* lw10.13f */
        {0x539b2339, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 1},  /* lw14.13h */
        {0xfd252a26, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 1},  /* lw-07.10g */
        {0x4bd75fee, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000000, 0, 0, 1},  /* lw_2.2b */
        {0x65f41485, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000001, 0, 0, 1},  /* lw_1.2a */
        {0x25a8e43c, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* lw-08.9b */
        {0xe4552fd7, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* lw-05.6d */
        {0xb385954e, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000006, 0, 0, 1},  /* lw_30.8h */
        {0x7bda1ac6, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000007, 0, 0, 1},  /* lw_29.8f */
        {0x50cf757f, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100000, 0, 0, 1},  /* lw_4.3b */
        {0xc03ef278, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100001, 0, 0, 1},  /* lw_3.3a */
        {0x30967a15, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100006, 0, 0, 1},  /* lw_32.9h */
        {0xc49d37fb, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100007, 0, 0, 1},  /* lw_31.9f */
        {0x43e6c5c8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* lw-02.6b */
        {0x82862cce, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200002, 0, 0, 1},  /* lw_14.10b */
        {0xb81c0e96, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200003, 0, 0, 1},  /* lw_13.10a */
        {0x5b9edffc, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* lw-06.9d */
        {0x57bcd032, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200006, 0, 0, 1},  /* lw_26.10e */
        {0xbac91554, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200007, 0, 0, 1},  /* lw_25.10c */
        {0x40b26554, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300002, 0, 0, 1},  /* lw_16.11b */
        {0x1b7d2e07, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300003, 0, 0, 1},  /* lw_15.11a */
        {0xa805ad30, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300006, 0, 0, 1},  /* lw_28.11e */
        {0x103c1bd2, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300007, 0, 0, 1},  /* lw_27.11c */
        {0x59df2a63, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* lw_00.13c */
        {0x807d051f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* lw-03u.12e */
        {0xe6cd098e, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* lw-04u.13e */
    }, MAPPER_LW621, 10, {0xFF, 0xFC, 0xFF}, CPS1_NONE, CPS1_NONE, "forgottn", 1, 0x200000, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_0},
    /* MAME forgottnu (forgottn), CPS_B_01 mapper_LW621 */
    {"forgottnu", "Forgotten Worlds (USA, B-Board 88621B-2, Rev. C)", CPS1_PLAIN, {1024 * K, 4096 * K, 64 * K, 256 * K}, CPSB_01, 25, {
        {0xe62742b6, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* lw11c.12f */
        {0x1b70f216, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* lw15c.12h */
        {0x8f5ea3f5, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* lw10c.13f */
        {0x708e7472, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* lw14c.13h */
        {0xfd252a26, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 1},  /* lw-07.10g */
        {0x4bd75fee, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000000, 0, 0, 1},  /* lw_2.2b */
        {0x65f41485, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000001, 0, 0, 1},  /* lw_1.2a */
        {0x25a8e43c, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* lw-08.9b */
        {0xe4552fd7, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* lw-05.6d */
        {0xb385954e, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000006, 0, 0, 1},  /* lw_30.8h */
        {0x7bda1ac6, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000007, 0, 0, 1},  /* lw_29.8f */
        {0x50cf757f, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100000, 0, 0, 1},  /* lw_4.3b */
        {0xc03ef278, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100001, 0, 0, 1},  /* lw_3.3a */
        {0x30967a15, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100006, 0, 0, 1},  /* lw_32.9h */
        {0xc49d37fb, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100007, 0, 0, 1},  /* lw_31.9f */
        {0x43e6c5c8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* lw-02.6b */
        {0x82862cce, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200002, 0, 0, 1},  /* lw_14.10b */
        {0xb81c0e96, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200003, 0, 0, 1},  /* lw_13.10a */
        {0x5b9edffc, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* lw-06.9d */
        {0x8e058ef5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 0},  /* lw-13.10d */
        {0x40b26554, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300002, 0, 0, 1},  /* lw_16.11b */
        {0x1b7d2e07, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300003, 0, 0, 1},  /* lw_15.11a */
        {0x59df2a63, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* lw_00.13c */
        {0x807d051f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* lw-03u.12e */
        {0xe6cd098e, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* lw-04u.13e */
    }, MAPPER_LW621, 10, {0xFF, 0xFC, 0xFF}, CPS1_NONE, CPS1_NONE, "forgottn", 1, 0x200000, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_0},
    /* MAME forgottnue (forgottn), CPS_B_01 mapper_LWCHR */
    {"forgottnue", "Forgotten Worlds (USA, B-Board 88618B-2, Rev. E)", CPS1_PLAIN, {1024 * K, 4096 * K, 64 * K, 256 * K}, CPSB_01, 16, {
        {0x82656910, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* lw11e.14f */
        {0xfb1e2bd0, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* lw15e.14g */
        {0x3ce81dbe, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* lw10e.13f */
        {0x472eaad1, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* lw14e.13g */
        {0xfd252a26, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 1},  /* lw-07.13e */
        {0x0318f298, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* lw-01.9d */
        {0x25a8e43c, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* lw-08.9f */
        {0xe4552fd7, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* lw-05.9e */
        {0x8e6a832b, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* lw-12.9g */
        {0x43e6c5c8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* lw-02.12d */
        {0x899cb4ad, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 0},  /* lw-09.12f */
        {0x5b9edffc, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* lw-06.12e */
        {0x8e058ef5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 0},  /* lw-13.12g */
        {0x59df2a63, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* lw_00.14a */
        {0x807d051f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* lw-03u.14c */
        {0xe6cd098e, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* lw-04u.13c */
    }, MAPPER_LWCHR, 10, {0xFF, 0xFC, 0xFF}, CPS1_NONE, CPS1_NONE, "forgottn", 1, 0x200000, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_0},
    /* MAME forgottnuc (forgottn), CPS_B_01 mapper_LWCHR */
    {"forgottnuc", "Forgotten Worlds (USA, B-Board 88618B-2, Rev. C)", CPS1_PLAIN, {1024 * K, 4096 * K, 64 * K, 256 * K}, CPSB_01, 16, {
        {0xe62742b6, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* lw11c.14f */
        {0x1b70f216, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* lw15c.14g */
        {0x8f5ea3f5, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* lw10c.13f */
        {0x708e7472, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* lw14c.13g */
        {0xfd252a26, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 1},  /* lw-07.13e */
        {0x0318f298, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* lw-01.9d */
        {0x25a8e43c, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* lw-08.9f */
        {0xe4552fd7, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* lw-05.9e */
        {0x8e6a832b, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* lw-12.9g */
        {0x43e6c5c8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* lw-02.12d */
        {0x899cb4ad, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 0},  /* lw-09.12f */
        {0x5b9edffc, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* lw-06.12e */
        {0x8e058ef5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 0},  /* lw-13.12g */
        {0x59df2a63, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* lw_00.14a */
        {0x807d051f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* lw-03u.14c */
        {0xe6cd098e, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* lw-04u.13c */
    }, MAPPER_LWCHR, 10, {0xFF, 0xFC, 0xFF}, CPS1_NONE, CPS1_NONE, "forgottn", 1, 0x200000, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_0},
    /* MAME forgottnua (forgottn), CPS_B_01 mapper_LWCHR */
    {"forgottnua", "Forgotten Worlds (USA, B-Board 88618B-2, Rev. A)", CPS1_PLAIN, {1024 * K, 4096 * K, 64 * K, 256 * K}, CPSB_01, 16, {
        {0xddf78831, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* lwu_11a.14f */
        {0xf7ce2097, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* lwu_15a.14g */
        {0x8cb38c81, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* lwu_10a.13f */
        {0xd70ef9fd, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* lwu_14a.13g */
        {0xfd252a26, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 1},  /* lw-07.13e */
        {0x0318f298, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* lw-01.9d */
        {0x25a8e43c, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* lw-08.9f */
        {0xe4552fd7, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* lw-05.9e */
        {0x8e6a832b, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* lw-12.9g */
        {0x43e6c5c8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* lw-02.12d */
        {0x899cb4ad, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 0},  /* lw-09.12f */
        {0x5b9edffc, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* lw-06.12e */
        {0x8e058ef5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 0},  /* lw-13.12g */
        {0x59df2a63, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* lwu_00.14a */
        {0x807d051f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* lw-03u.14c */
        {0xe6cd098e, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* lw-04u.13c */
    }, MAPPER_LWCHR, 10, {0xFF, 0xFC, 0xFF}, CPS1_NONE, CPS1_NONE, "forgottn", 1, 0x200000, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_0},
    /* MAME forgottnuaa (forgottn), CPS_B_01 mapper_LWCHR */
    {"forgottnuaa", "Forgotten Worlds (USA, B-Board 88618B-2, Rev. AA)", CPS1_PLAIN, {1024 * K, 4096 * K, 64 * K, 256 * K}, CPSB_01, 16, {
        {0x73e920b7, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 1},  /* lwu_11aa.14f */
        {0xe47524b9, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* lwu_15aa.14g */
        {0xbea45994, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 1},  /* lwu_10aa.13f */
        {0x539b2339, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 1},  /* lwu_14aa.13g */
        {0xfd252a26, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 1},  /* lw-07.13e */
        {0x0318f298, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* lw-01.9d */
        {0x25a8e43c, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* lw-08.9f */
        {0xe4552fd7, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* lw-05.9e */
        {0x8e6a832b, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* lw-12.9g */
        {0x43e6c5c8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* lw-02.12d */
        {0x899cb4ad, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 0},  /* lw-09.12f */
        {0x5b9edffc, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* lw-06.12e */
        {0x8e058ef5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 0},  /* lw-13.12g */
        {0x59df2a63, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* lwu_00.14a */
        {0x807d051f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* lw-03u.14c */
        {0xe6cd098e, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* lw-04u.13c */
    }, MAPPER_LWCHR, 10, {0xFF, 0xFC, 0xFF}, CPS1_NONE, CPS1_NONE, "forgottn", 1, 0x200000, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_0},
    /* MAME forgottnj (forgottn), CPS_B_01 mapper_LWCHR */
    {"forgottnj", "Forgotten Worlds (Japan) (English prototype)", CPS1_PLAIN, {1024 * K, 4096 * K, 64 * K, 256 * K}, CPSB_01, 16, {
        {0xc9a6b319, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* 11.14f */
        {0x524f920e, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* 15.14g */
        {0xff7e41d9, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* 10.13f */
        {0x80c3a813, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* 14.13g */
        {0xfd252a26, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 1},  /* lw-07.13e */
        {0x0318f298, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* lw-01.9d */
        {0x25a8e43c, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* lw-08.9f */
        {0xe4552fd7, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* lw-05.9e */
        {0x8e6a832b, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* lw-12.9g */
        {0x43e6c5c8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* lw-02.12d */
        {0x899cb4ad, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 0},  /* lw-09.12f */
        {0x5b9edffc, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* lw-06.12e */
        {0x8e058ef5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 0},  /* lw-13.12g */
        {0x3bc962ea, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* 00.14a */
        {0x807d051f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* lw-03u.14c */
        {0xe6cd098e, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* lw-04u.13c */
    }, MAPPER_LWCHR, 10, {0xFC, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, "forgottn", 1, 0x200000, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_1},
    /* MAME lostwrld (forgottn), CPS_B_01 mapper_LWCHR */
    {"lostwrld", "Lost Worlds (Japan)", CPS1_PLAIN, {1024 * K, 4096 * K, 64 * K, 256 * K}, CPSB_01, 16, {
        {0x67e42546, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* lw_11c.14f */
        {0x402e2a46, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* lw_15c.14g */
        {0xc46479d7, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* lw_10c.13f */
        {0x97670f4a, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* lw_14c.13g */
        {0xfd252a26, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 1},  /* lw-07.13e */
        {0x0318f298, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* lw-01.9d */
        {0x25a8e43c, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* lw-08.9f */
        {0xe4552fd7, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* lw-05.9e */
        {0x8e6a832b, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* lw-12.9g */
        {0x43e6c5c8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* lw-02.12d */
        {0x899cb4ad, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 0},  /* lw-09.12f */
        {0x5b9edffc, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* lw-06.12e */
        {0x8e058ef5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 0},  /* lw-13.12g */
        {0x59df2a63, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* lw_00b.14a */
        {0xce2159e7, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* lw-03.14c */
        {0x39305536, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 0},  /* lw-04.13c */
    }, MAPPER_LWCHR, 10, {0xFF, 0xFC, 0xFF}, CPS1_NONE, CPS1_NONE, "forgottn", 1, 0x200000, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_0},
    /* MAME lostwrldo (forgottn), CPS_B_01 mapper_LWCHR */
    {"lostwrldo", "Lost Worlds (Japan Old Ver.)", CPS1_PLAIN, {1024 * K, 4096 * K, 64 * K, 256 * K}, CPSB_01, 16, {
        {0x61e2cc56, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* lw_11.14f */
        {0x8a0c18d3, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* lw_15.14g */
        {0x23bca4d5, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* lw_10.13f */
        {0x3a023771, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* lw_14.13g */
        {0xfd252a26, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 1},  /* lw-07.13e */
        {0x0318f298, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* lw-01.9d */
        {0x25a8e43c, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* lw-08.9f */
        {0xe4552fd7, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* lw-05.9e */
        {0x8e6a832b, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* lw-12.9g */
        {0x43e6c5c8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* lw-02.12d */
        {0x899cb4ad, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 0},  /* lw-09.12f */
        {0x5b9edffc, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* lw-06.12e */
        {0x8e058ef5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 0},  /* lw-13.12g */
        {0x59df2a63, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* lw_00b.14a */
        {0xce2159e7, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* lw-03.14c */
        {0x39305536, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 0},  /* lw-04.13c */
    }, MAPPER_LWCHR, 10, {0xFF, 0xFC, 0xFF}, CPS1_NONE, CPS1_NONE, "forgottn", 1, 0x200000, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_0},
    /* MAME ghouls (cps1_10MHz), CPS_B_01 mapper_DM620 */
    {"ghouls", "Ghouls'n Ghosts (World)", CPS1_PLAIN, {1024 * K, 3072 * K, 64 * K, 0 * K}, CPSB_01, 26, {
        {0x166a58a2, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* dme_29.10h */
        {0x7ac8407a, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* dme_30.10j */
        {0xf734b2be, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* dme_27.9h */
        {0x03d3e714, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* dme_28.9j */
        {0x3ea1b0f2, 512 * K, CPS1_R_MAIN, CPS1_LOAD_PLAIN, 0x080000, 0, 0, 0},  /* dm-17.7j */
        {0x0ba9c0b0, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* dm-05.3a */
        {0x5d760ab9, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 0},  /* dm-07.3f */
        {0x4ba90b59, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* dm-06.3c */
        {0x4bdee9de, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* dm-08.3g */
        {0xae24bb19, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200000, 0, 0, 0},  /* 09.4a */
        {0xd34e271a, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200001, 0, 0, 0},  /* 18.7a */
        {0x3f70dd37, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200002, 0, 0, 0},  /* 13.4e */
        {0x7e69e2e6, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200003, 0, 0, 0},  /* 22.7e */
        {0x37c9b6c6, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200004, 0, 0, 0},  /* 11.4c */
        {0x2f1345b4, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200005, 0, 0, 0},  /* 20.7c */
        {0x3c2a212a, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200006, 0, 0, 0},  /* 15.4g */
        {0x889aac05, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200007, 0, 0, 0},  /* 24.7g */
        {0xbcc0f28c, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x280000, 0, 0, 0},  /* 10.4b */
        {0x2a40166a, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x280001, 0, 0, 0},  /* 19.7b */
        {0x20f85c03, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x280002, 0, 0, 0},  /* 14.4f */
        {0x8426144b, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x280003, 0, 0, 0},  /* 23.7f */
        {0xda088d61, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x280004, 0, 0, 0},  /* 12.4d */
        {0x17e11df0, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x280005, 0, 0, 0},  /* 21.7d */
        {0xf187ba1c, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x280006, 0, 0, 0},  /* 16.4h */
        {0x29f79c78, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x280007, 0, 0, 0},  /* 25.7h */
        {0x3692f6e5, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* 26.10a */
    }, MAPPER_DM620, 10, {0xFF, 0xFD, 0xFF}, CPS1_NONE, CPS1_NONE, NULL, 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_2},
    /* MAME ghoulsu (cps1_10MHz), CPS_B_01 mapper_DM620 */
    {"ghoulsu", "Ghouls'n Ghosts (USA)", CPS1_PLAIN, {1024 * K, 3072 * K, 64 * K, 0 * K}, CPSB_01, 26, {
        {0x334d85b2, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* dmu_29.10h */
        {0xcee8ceb5, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* dmu_30.10j */
        {0x4a524140, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* dmu_27.9h */
        {0x94aae205, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* dmu_28.9j */
        {0x3ea1b0f2, 512 * K, CPS1_R_MAIN, CPS1_LOAD_PLAIN, 0x080000, 0, 0, 1},  /* dm-17.7j */
        {0x0ba9c0b0, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* dm-05.3a */
        {0x5d760ab9, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* dm-07.3f */
        {0x4ba90b59, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* dm-06.3c */
        {0x4bdee9de, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* dm-08.3g */
        {0xae24bb19, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200000, 0, 0, 1},  /* 09.4a */
        {0xd34e271a, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200001, 0, 0, 1},  /* 18.7a */
        {0x3f70dd37, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200002, 0, 0, 1},  /* 13.4e */
        {0x7e69e2e6, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200003, 0, 0, 1},  /* 22.7e */
        {0x37c9b6c6, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200004, 0, 0, 1},  /* 11.4c */
        {0x2f1345b4, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200005, 0, 0, 1},  /* 20.7c */
        {0x3c2a212a, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200006, 0, 0, 1},  /* 15.4g */
        {0x889aac05, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200007, 0, 0, 1},  /* 24.7g */
        {0xbcc0f28c, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x280000, 0, 0, 1},  /* 10.4b */
        {0x2a40166a, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x280001, 0, 0, 1},  /* 19.7b */
        {0x20f85c03, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x280002, 0, 0, 1},  /* 14.4f */
        {0x8426144b, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x280003, 0, 0, 1},  /* 23.7f */
        {0xda088d61, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x280004, 0, 0, 1},  /* 12.4d */
        {0x17e11df0, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x280005, 0, 0, 1},  /* 21.7d */
        {0xf187ba1c, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x280006, 0, 0, 1},  /* 16.4h */
        {0x29f79c78, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x280007, 0, 0, 1},  /* 25.7h */
        {0x3692f6e5, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* 26.10a */
    }, MAPPER_DM620, 10, {0xFF, 0xF7, 0xFF}, CPS1_NONE, CPS1_NONE, "ghouls", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_3},
    /* MAME daimakai (cps1_10MHz), CPS_B_01 mapper_DM22A */
    {"daimakai", "Daimakaimura (Japan)", CPS1_PLAIN, {1024 * K, 3072 * K, 64 * K, 0 * K}, CPSB_01, 41, {
        {0x82fd1798, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* dmj_38.12f */
        {0x35366ccc, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* dmj_39.12h */
        {0xa17c170a, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* dmj_40.13f */
        {0x6af0b391, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* dmj_41.13h */
        {0x384d60c4, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* dm_33.10f */
        {0x19abe30f, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* dm_34.10h */
        {0xc04b85c8, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* dm_35.11f */
        {0x89be83de, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* dm_36.11h */
        {0x8b98dc48, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000000, 0, 0, 0},  /* dm_02.4b */
        {0x80896c33, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000001, 0, 0, 0},  /* dm_01.4a */
        {0xc2e7d9ef, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000002, 0, 0, 0},  /* dm_10.9b */
        {0xc9c4afa5, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000003, 0, 0, 0},  /* dm_09.9a */
        {0x1aa0db99, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000004, 0, 0, 0},  /* dm_18.5e */
        {0xdc6ed8ad, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000005, 0, 0, 0},  /* dm_17.5c */
        {0xd9d3f8bd, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000006, 0, 0, 0},  /* dm_30.8h */
        {0x49a48796, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000007, 0, 0, 0},  /* dm_29.8f */
        {0xa4f4f8f0, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100000, 0, 0, 0},  /* dm_04.5b */
        {0xb1033e62, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100001, 0, 0, 0},  /* dm_03.5a */
        {0x10fdd76a, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100002, 0, 0, 0},  /* dm_12.10b */
        {0x9040cb04, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100003, 0, 0, 0},  /* dm_11.10a */
        {0x281d0b3e, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100004, 0, 0, 0},  /* dm_20.7e */
        {0x2623b52f, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100005, 0, 0, 0},  /* dm_19.7c */
        {0x99692344, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100006, 0, 0, 0},  /* dm_32.9h */
        {0x54acb729, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100007, 0, 0, 0},  /* dm_31.9f */
        {0xae24bb19, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200000, 0, 0, 1},  /* dm_06.7b */
        {0xd34e271a, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200001, 0, 0, 1},  /* dm_05.7a */
        {0x3f70dd37, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200002, 0, 0, 1},  /* dm_14.11b */
        {0x7e69e2e6, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200003, 0, 0, 1},  /* dm_13.11a */
        {0x37c9b6c6, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200004, 0, 0, 1},  /* dm_22.8e */
        {0x2f1345b4, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200005, 0, 0, 1},  /* dm_21.8c */
        {0x3c2a212a, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200006, 0, 0, 1},  /* dm_26.10e */
        {0x889aac05, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200007, 0, 0, 1},  /* dm_25.10c */
        {0xbcc0f28c, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x280000, 0, 0, 1},  /* dm_08.8b */
        {0x2a40166a, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x280001, 0, 0, 1},  /* dm_07.8a */
        {0x20f85c03, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x280002, 0, 0, 1},  /* dm_16.12b */
        {0x8426144b, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x280003, 0, 0, 1},  /* dm_15.12a */
        {0xda088d61, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x280004, 0, 0, 1},  /* dm_24.9e */
        {0x17e11df0, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x280005, 0, 0, 1},  /* dm_23.9c */
        {0xf187ba1c, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x280006, 0, 0, 1},  /* dm_28.11e */
        {0x29f79c78, 64 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x280007, 0, 0, 1},  /* dm_27.11c */
        {0x3692f6e5, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* 37.13c */
    }, MAPPER_DM22A, 10, {0xFF, 0xFD, 0xFF}, CPS1_NONE, CPS1_NONE, "ghouls", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_4},
    /* MAME daimakair (cps1_12MHz), CPS_B_21_DEF mapper_DAM63B */
    {"daimakair", "Daimakaimura (Japan Resale Ver.)", CPS1_PLAIN, {1024 * K, 4096 * K, 128 * K, 0 * K}, CPSB_21_DEF, 11, {
        {0xc3b248ec, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* damj_23.8f */
        {0x595ff2f3, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* damj_22.7f */
        {0x0ba9c0b0, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* dam_01.3a */
        {0x5d760ab9, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* dam_02.4a */
        {0x4ba90b59, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* dam_03.5a */
        {0x4bdee9de, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* dam_04.6a */
        {0x7dc61b94, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 0},  /* dam_05.7a */
        {0xfde89758, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 0},  /* dam_06.8a */
        {0xec351d78, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 0},  /* dam_07.9a */
        {0xee2acc1e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 0},  /* dam_08.10a */
        {0x0656ff53, 128 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* dam_09.12a */
    }, MAPPER_DAM63B, 12, {0xFF, 0xFD, 0xFF}, CPS1_NONE, CPS1_NONE, "ghouls", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_5},
    /* MAME strider (cps1_10MHz), CPS_B_01 mapper_ST24M1 */
    {"strider", "Strider (USA, B-Board 89624B-2)", CPS1_PLAIN, {1024 * K, 4096 * K, 64 * K, 256 * K}, CPSB_01, 16, {
        {0xda997474, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* 30.11f */
        {0x5463aaa3, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* 35.11h */
        {0xd20786db, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* 31.12f */
        {0x21aa2863, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* 36.12h */
        {0x9b3cfc08, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* st-14.8h */
        {0x4eee9aea, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* st-2.8a */
        {0x2d7f21e4, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 0},  /* st-11.10a */
        {0x7705aa46, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* st-5.4a */
        {0x5b18b722, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* st-9.6a */
        {0x005f000b, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 0},  /* st-1.7a */
        {0xb9441519, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 0},  /* st-10.9a */
        {0xb7d04e8b, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 0},  /* st-4.3a */
        {0x6b4713b4, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 0},  /* st-8.5a */
        {0x2ed403bc, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* 09.12b */
        {0x4386bc80, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* 18.11c */
        {0x444536d7, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 0},  /* 19.12c */
    }, MAPPER_ST24M1, 10, {0xFF, 0x8D, 0xFF}, CPS1_NONE, CPS1_NONE, NULL, 0, 0x000000, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_6},
    /* MAME striderua (cps1_10MHz), CPS_B_01 mapper_ST24M1 */
    {"striderua", "Strider (USA, B-Board 89624B-3)", CPS1_PLAIN, {1024 * K, 4096 * K, 64 * K, 256 * K}, CPSB_01, 16, {
        {0x66aec273, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* 30.11f */
        {0x50e0e865, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* 35.11h */
        {0xeae93bd1, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* 31.12f */
        {0xb904a31d, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* 36.12h */
        {0x9b3cfc08, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 1},  /* st-14.8h */
        {0x4eee9aea, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* st-2.8a */
        {0x2d7f21e4, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* st-11.10a */
        {0x7705aa46, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* st-5.4a */
        {0x5b18b722, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* st-9.6a */
        {0x005f000b, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* st-1.7a */
        {0xb9441519, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* st-10.9a */
        {0xb7d04e8b, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* st-4.3a */
        {0x6b4713b4, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* st-8.5a */
        {0x08d63519, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* 09.12b */
        {0x4386bc80, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* 18.11c */
        {0x444536d7, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* 19.12c */
    }, MAPPER_ST24M1, 10, {0xFF, 0x8D, 0xFF}, CPS1_NONE, CPS1_NONE, "strider", 0, 0x000000, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_7},
    /* MAME strideruc (cps1_10MHz), CPS_B_17 mapper_ST24M1 */
    {"strideruc", "Strider (USA, B-Board 90629B-3, buggy Street Fighter II conversion)", CPS1_PLAIN, {1024 * K, 4096 * K, 64 * K, 256 * K}, CPSB_17, 13, {
        {0xe0fb5657, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* 34.8f */
        {0x9b3cfc08, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 1},  /* 33.6f */
        {0x4eee9aea, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* 6.8a */
        {0x2d7f21e4, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* 8.10a */
        {0x7705aa46, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* 5.7a */
        {0x5b18b722, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* 7.9a */
        {0x005f000b, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* 15.8c */
        {0xb9441519, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* 17.10c */
        {0xb7d04e8b, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* 14.7c */
        {0x6b4713b4, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* 16.9c */
        {0x08d63519, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* 9.12a */
        {0x4386bc80, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* 18.11c */
        {0x444536d7, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* 19.12c */
    }, MAPPER_ST24M1, 10, {0xFF, 0x8D, 0xFF}, CPS1_NONE, CPS1_NONE, "strider", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_7},
    /* MAME striderj (cps1_10MHz), CPS_B_01 mapper_ST22B */
    {"striderj", "Strider Hiryu (Japan)", CPS1_PLAIN, {1024 * K, 4096 * K, 64 * K, 256 * K}, CPSB_01, 43, {
        {0x53c7b006, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* sth_36.12f */
        {0x4037f65f, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* sth_42.12h */
        {0x80e8877d, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* sth_37.13f */
        {0x6b3fa466, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* sth_43.13h */
        {0xbea770b5, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* sth_34.10f */
        {0x43b922dc, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* sth_40.10h */
        {0x5cc429da, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* sth_35.11f */
        {0x50af457f, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* sth_41.11h */
        {0x1ef6bfbd, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000000, 0, 0, 0},  /* sth_09.4b */
        {0x1e21b0c1, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000001, 0, 0, 0},  /* sth_01.4a */
        {0x063263ae, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000002, 0, 0, 0},  /* sth_13.9b */
        {0xec9f8714, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000003, 0, 0, 0},  /* sth_05.9a */
        {0x6356f4d2, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000004, 0, 0, 0},  /* sth_24.5e */
        {0xb4f73d86, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000005, 0, 0, 0},  /* sth_17.5c */
        {0xee5abfc2, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000006, 0, 0, 0},  /* sth_38.8h */
        {0x44a206a3, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000007, 0, 0, 0},  /* sth_32.8f */
        {0xdf3dd3bc, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100000, 0, 0, 0},  /* sth_10.5b */
        {0xc75f9ea0, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100001, 0, 0, 0},  /* sth_02.5a */
        {0x6c03e19d, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100002, 0, 0, 0},  /* sth_14.10b */
        {0xd84f5478, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100003, 0, 0, 0},  /* sth_06.10a */
        {0x921e506a, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100004, 0, 0, 0},  /* sth_25.7e */
        {0x5b318956, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100005, 0, 0, 0},  /* sth_18.7c */
        {0x9321d6aa, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100006, 0, 0, 0},  /* sth_39.9h */
        {0xb47ddfc7, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100007, 0, 0, 0},  /* sth_33.9f */
        {0x2484f241, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200000, 0, 0, 0},  /* sth_11.7b */
        {0xaaa07245, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200001, 0, 0, 0},  /* sth_03.7a */
        {0xe415d943, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200002, 0, 0, 0},  /* sth_15.11b */
        {0x97d072d2, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200003, 0, 0, 0},  /* sth_07.11a */
        {0x0ebfcb02, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200004, 0, 0, 0},  /* sth_26.8e */
        {0x257ce683, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200005, 0, 0, 0},  /* sth_19.8c */
        {0x98ac8cd1, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200006, 0, 0, 0},  /* sth_28.10e */
        {0x538d9423, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200007, 0, 0, 0},  /* sth_21.10c */
        {0xf670a477, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300000, 0, 0, 0},  /* sth_12.8b */
        {0x853d3e01, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300001, 0, 0, 0},  /* sth_04.8a */
        {0x4092019f, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300002, 0, 0, 0},  /* sth_16.12b */
        {0x2ce9b4c7, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300003, 0, 0, 0},  /* sth_08.12a */
        {0xf82c88d9, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300004, 0, 0, 0},  /* sth_27.9e */
        {0xeb584dd4, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300005, 0, 0, 0},  /* sth_20.9c */
        {0x34ae2997, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300006, 0, 0, 0},  /* sth_29.11e */
        {0x78dd9c48, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300007, 0, 0, 0},  /* sth_22.11c */
        {0x2ed403bc, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sth_23.13c */
        {0x4386bc80, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sth_30.12e */
        {0x444536d7, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* sth_31.13e */
    }, MAPPER_ST22B, 10, {0xFF, 0x8D, 0xFF}, CPS1_NONE, CPS1_NONE, "strider", 0, 0x000000, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_6},
    /* MAME striderjr (cps1_12MHz), CPS_B_21_DEF mapper_ST24M1 */
    {"striderjr", "Strider Hiryu (Japan Resale Ver.)", CPS1_PLAIN, {1024 * K, 4096 * K, 64 * K, 256 * K}, CPSB_21_DEF, 13, {
        {0x046e7b12, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* sthj_23.8f */
        {0x9b3cfc08, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 1},  /* sthj_22.7f */
        {0x4eee9aea, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* sth_01.3a */
        {0x2d7f21e4, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* sth_02.4a */
        {0x7705aa46, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* sth_03.5a */
        {0x5b18b722, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* sth_04.6a */
        {0x005f000b, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* sth_05.7a */
        {0xb9441519, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* sth_06.8a */
        {0xb7d04e8b, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* sth_07.9a */
        {0x6b4713b4, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* sth_08.10a */
        {0x08d63519, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* sth_09.12a */
        {0x4386bc80, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sth_18.11c */
        {0x444536d7, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* sth_19.12c */
    }, MAPPER_ST24M1, 12, {0xFF, 0x8D, 0xFF}, CPS1_NONE, CPS1_NONE, "strider", 0, 0x000000, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_6},
    /* MAME dynwar (cps1_10MHz), CPS_B_02 mapper_TK24B1 */
    {"dynwar", "Dynasty Wars (USA, B-Board 89624B-?)", CPS1_PLAIN, {1024 * K, 4096 * K, 64 * K, 256 * K}, CPSB_02, 16, {
        {0xf9ec6d68, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* 30.11f */
        {0xe41fff2f, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* 35.11h */
        {0xe3de76ff, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* 31.12f */
        {0x7a13cfbf, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* 36.12h */
        {0x93654bcf, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* tkm-9.8h */
        {0xf64bb6a0, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* tkm-5.7a */
        {0x21fe6274, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 0},  /* tkm-8.9a */
        {0x0bf228cb, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* tkm-6.3a */
        {0x1255dfb1, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* tkm-7.5a */
        {0x44f7661e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 0},  /* tkm-1.8a */
        {0xa54c515d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 0},  /* tkm-4.10a */
        {0xca5c687c, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 0},  /* tkm-2.4a */
        {0xf9fe6591, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 0},  /* tkm-3.6a */
        {0xb3b79d4f, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* tke_17.12b */
        {0xac6e307d, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* tke_18.11c */
        {0x068741db, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 0},  /* tke_19.12c */
    }, MAPPER_TK24B1, 10, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, NULL, 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_8},
    /* MAME dynwara (cps1_10MHz), CPS_B_02 mapper_TK22B */
    {"dynwara", "Dynasty Wars (USA, B-Board 88622B-3)", CPS1_PLAIN, {1024 * K, 4096 * K, 64 * K, 256 * K}, CPSB_02, 43, {
        {0x895991d1, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* tke_36.12f */
        {0xc898d2e8, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* tke_42.12h */
        {0xb228d58c, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* tke_37.13f */
        {0x1a14375a, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* tke_43.13h */
        {0x8f663d00, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* 34.10f */
        {0x1586dbf3, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* 40.10h */
        {0x9db93d7a, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* 35.11f */
        {0x1aae69a4, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* 41.11h */
        {0xc3e83c69, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000000, 0, 0, 0},  /* 09.4b */
        {0x187b2886, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000001, 0, 0, 0},  /* 01.4a */
        {0x0273d87d, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000002, 0, 0, 0},  /* 13.9b */
        {0x339378b8, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000003, 0, 0, 0},  /* 05.9a */
        {0xc6909b6f, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000004, 0, 0, 0},  /* 24.5e */
        {0x2e2f8320, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000005, 0, 0, 0},  /* 17.5c */
        {0xcd7923ed, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000006, 0, 0, 0},  /* 38.8h */
        {0x21a0a453, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000007, 0, 0, 0},  /* 32.8f */
        {0xff28f8d0, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100000, 0, 0, 0},  /* 10.5b */
        {0xcc83c02f, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100001, 0, 0, 0},  /* 02.5a */
        {0x58d9b32f, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100002, 0, 0, 0},  /* 14.10b */
        {0x6f9edd75, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100003, 0, 0, 0},  /* 06.10a */
        {0x152ea74a, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100004, 0, 0, 0},  /* 25.7e */
        {0x1833f932, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100005, 0, 0, 0},  /* 18.7c */
        {0xbc09b360, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100006, 0, 0, 0},  /* 39.9h */
        {0x89de1533, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100007, 0, 0, 0},  /* 33.9f */
        {0x29eaf490, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200000, 0, 0, 0},  /* 11.7b */
        {0x7bf51337, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200001, 0, 0, 0},  /* 03.7a */
        {0xd36cdb91, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200002, 0, 0, 0},  /* 15.11b */
        {0xe04af054, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200003, 0, 0, 0},  /* 07.11a */
        {0x07fc714b, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200004, 0, 0, 0},  /* 26.8e */
        {0x7114e5c6, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200005, 0, 0, 0},  /* 19.8c */
        {0xaf62bf07, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200006, 0, 0, 0},  /* 28.10e */
        {0x523f462a, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200007, 0, 0, 0},  /* 21.10c */
        {0x38652339, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300000, 0, 0, 0},  /* 12.8b */
        {0x4951bc0f, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300001, 0, 0, 0},  /* 04.8a */
        {0x381608ae, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300002, 0, 0, 0},  /* 16.12b */
        {0xb475d4e9, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300003, 0, 0, 0},  /* 08.12a */
        {0xa27e81fa, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300004, 0, 0, 0},  /* 27.9e */
        {0x002796dc, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300005, 0, 0, 0},  /* 20.9c */
        {0x6b41f82d, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300006, 0, 0, 0},  /* 29.11e */
        {0x52145369, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300007, 0, 0, 0},  /* 22.11c */
        {0xb3b79d4f, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* 23.13c */
        {0xac6e307d, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* tke_30.12e */
        {0x068741db, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* tke_31.13e */
    }, MAPPER_TK22B, 10, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, "dynwar", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_8},
    /* MAME dynwarj (cps1_10MHz), CPS_B_02 mapper_TK22B */
    {"dynwarj", "Tenchi wo Kurau (Japan)", CPS1_PLAIN, {1024 * K, 4096 * K, 64 * K, 256 * K}, CPSB_02, 43, {
        {0x1a516657, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* 36.12f */
        {0x12a290a0, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* 42.12h */
        {0x932fc943, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* 37.13f */
        {0x872ad76d, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* 43.13h */
        {0x8f663d00, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* 34.10f */
        {0x1586dbf3, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* 40.10h */
        {0x9db93d7a, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* 35.11f */
        {0x1aae69a4, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* 41.11h */
        {0xc3e83c69, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000000, 0, 0, 0},  /* 09.4b */
        {0x187b2886, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000001, 0, 0, 0},  /* 01.4a */
        {0x0273d87d, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000002, 0, 0, 0},  /* 13.9b */
        {0x339378b8, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000003, 0, 0, 0},  /* 05.9a */
        {0xc6909b6f, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000004, 0, 0, 0},  /* 24.5e */
        {0x2e2f8320, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000005, 0, 0, 0},  /* 17.5c */
        {0xcd7923ed, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000006, 0, 0, 0},  /* 38.8h */
        {0x21a0a453, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000007, 0, 0, 0},  /* 32.8f */
        {0xff28f8d0, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100000, 0, 0, 0},  /* 10.5b */
        {0xcc83c02f, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100001, 0, 0, 0},  /* 02.5a */
        {0x18fb232c, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100002, 0, 0, 0},  /* 14.10b */
        {0x6f9edd75, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100003, 0, 0, 0},  /* 06.10a */
        {0x152ea74a, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100004, 0, 0, 0},  /* 25.7e */
        {0x1833f932, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100005, 0, 0, 0},  /* 18.7c */
        {0xbc09b360, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100006, 0, 0, 0},  /* 39.9h */
        {0x89de1533, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100007, 0, 0, 0},  /* 33.9f */
        {0x29eaf490, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200000, 0, 0, 0},  /* 11.7b */
        {0x7bf51337, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200001, 0, 0, 0},  /* 03.7a */
        {0xd36cdb91, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200002, 0, 0, 0},  /* 15.11b */
        {0xe04af054, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200003, 0, 0, 0},  /* 07.11a */
        {0x07fc714b, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200004, 0, 0, 0},  /* 26.8e */
        {0x7114e5c6, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200005, 0, 0, 0},  /* 19.8c */
        {0xaf62bf07, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200006, 0, 0, 0},  /* 28.10e */
        {0x523f462a, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200007, 0, 0, 0},  /* 21.10c */
        {0x38652339, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300000, 0, 0, 0},  /* 12.8b */
        {0x4951bc0f, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300001, 0, 0, 0},  /* 04.8a */
        {0x381608ae, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300002, 0, 0, 0},  /* 16.12b */
        {0xb475d4e9, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300003, 0, 0, 0},  /* 08.12a */
        {0xa27e81fa, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300004, 0, 0, 0},  /* 27.9e */
        {0x002796dc, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300005, 0, 0, 0},  /* 20.9c */
        {0x6b41f82d, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300006, 0, 0, 0},  /* 29.11e */
        {0x52145369, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300007, 0, 0, 0},  /* 22.11c */
        {0xb3b79d4f, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* 23.13c */
        {0x7e5f6cb4, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* 30.12e */
        {0x4a30c737, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 0},  /* 31.13e */
    }, MAPPER_TK22B, 10, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, "dynwar", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_8},
    /* MAME dynwarjr (cps1_12MHz), CPS_B_21_DEF mapper_TK22B */
    {"dynwarjr", "Tenchi wo Kurau (Japan Resale Ver.)", CPS1_PLAIN, {1024 * K, 4096 * K, 128 * K, 256 * K}, CPSB_21_DEF, 13, {
        {0x088a3009, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* tk1j_23.8f */
        {0x93654bcf, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 1},  /* tk1j_22.7f */
        {0xf64bb6a0, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* tk1_01.3a */
        {0x21fe6274, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* tk1_02.4a */
        {0x0bf228cb, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* tk1_03.5a */
        {0x1255dfb1, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* tk1_04.6a */
        {0x44f7661e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* tk1_05.7a */
        {0xa54c515d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* tk1_06.8a */
        {0xca5c687c, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* tk1_07.9a */
        {0xf9fe6591, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* tk1_08.10a */
        {0xdb77d899, 128 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* tk1_09.12a */
        {0x7e5f6cb4, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* tk1_18.11c */
        {0x4a30c737, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 0},  /* tk1_19.12c */
    }, MAPPER_TK22B, 12, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, "dynwar", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_8},
    /* MAME willow (cps1_10MHz), CPS_B_03 mapper_WL24B */
    {"willow", "Willow (World)", CPS1_PLAIN, {1024 * K, 3072 * K, 64 * K, 256 * K}, CPSB_03, 20, {
        {0x15372aa2, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* wle_30.11f */
        {0x2e64623b, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* wle_35.11h */
        {0x0eb48a83, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* wlu_31.12f */
        {0x36100209, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* wlu_36.12h */
        {0xdfd9f643, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* wlm-32.8h */
        {0xafa74b73, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* wlm-7.7a */
        {0x12a0dc0b, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 0},  /* wlm-5.9a */
        {0xc6f2abce, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* wlm-3.3a */
        {0x4aa4c6d3, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* wlm-1.5a */
        {0x6f0adee5, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200000, 0, 0, 0},  /* wl_24.7d */
        {0x9cf3027d, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200001, 0, 0, 0},  /* wl_14.7c */
        {0xf09c8ecf, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200002, 0, 0, 0},  /* wl_26.9d */
        {0xe35407aa, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200003, 0, 0, 0},  /* wl_16.9c */
        {0x84992350, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200004, 0, 0, 0},  /* wl_20.3d */
        {0xb87b5a36, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200005, 0, 0, 0},  /* wl_10.3c */
        {0xfd3f89f0, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200006, 0, 0, 0},  /* wl_22.5d */
        {0x7da49d69, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200007, 0, 0, 0},  /* wl_12.5c */
        {0xf6b3d060, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* wl_09.12b */
        {0xbde23d4d, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* wl_18.11c */
        {0x683898f5, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 0},  /* wl_19.12c */
    }, MAPPER_WL24B, 10, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, NULL, 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_9},
    /* MAME willowu (cps1_10MHz), CPS_B_03 mapper_WL24B */
    {"willowu", "Willow (USA)", CPS1_PLAIN, {1024 * K, 3072 * K, 64 * K, 256 * K}, CPSB_03, 20, {
        {0xd604dbb1, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* wlu_30.11f */
        {0x7a791e77, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* 35.11h */
        {0x0eb48a83, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 1},  /* wlu_31.12f */
        {0x36100209, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 1},  /* wlu_36.12h */
        {0xdfd9f643, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 1},  /* wlm-32.8h */
        {0xafa74b73, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* wlm-7.7a */
        {0x12a0dc0b, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* wlm-5.9a */
        {0xc6f2abce, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* wlm-3.3a */
        {0x4aa4c6d3, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* wlm-1.5a */
        {0x6f0adee5, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200000, 0, 0, 1},  /* wl_24.7d */
        {0x9cf3027d, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200001, 0, 0, 1},  /* wl_14.7c */
        {0xf09c8ecf, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200002, 0, 0, 1},  /* wl_26.9d */
        {0xe35407aa, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200003, 0, 0, 1},  /* wl_16.9c */
        {0x84992350, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200004, 0, 0, 1},  /* wl_20.3d */
        {0xb87b5a36, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200005, 0, 0, 1},  /* wl_10.3c */
        {0xfd3f89f0, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200006, 0, 0, 1},  /* wl_22.5d */
        {0x7da49d69, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200007, 0, 0, 1},  /* wl_12.5c */
        {0xf6b3d060, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* wl_09.12b */
        {0xbde23d4d, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* wl_18.11c */
        {0x683898f5, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* wl_19.12c */
    }, MAPPER_WL24B, 10, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, "willow", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_9},
    /* MAME willowuo (cps1_10MHz), CPS_B_03 mapper_WL24B */
    {"willowuo", "Willow (USA Old Ver.)", CPS1_PLAIN, {1024 * K, 3072 * K, 64 * K, 256 * K}, CPSB_03, 20, {
        {0xd604dbb1, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* wlu_30.11f */
        {0xdaee72fe, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* wlu_35.11h */
        {0x0eb48a83, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 1},  /* wlu_31.12f */
        {0x36100209, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 1},  /* wlu_36.12h */
        {0xdfd9f643, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 1},  /* wlm-32.8h */
        {0xafa74b73, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* wlm-7.7a */
        {0x12a0dc0b, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* wlm-5.9a */
        {0xc6f2abce, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* wlm-3.3a */
        {0x4aa4c6d3, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* wlm-1.5a */
        {0x6f0adee5, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200000, 0, 0, 1},  /* wl_24.7d */
        {0x9cf3027d, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200001, 0, 0, 1},  /* wl_14.7c */
        {0xf09c8ecf, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200002, 0, 0, 1},  /* wl_26.9d */
        {0xe35407aa, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200003, 0, 0, 1},  /* wl_16.9c */
        {0x84992350, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200004, 0, 0, 1},  /* wl_20.3d */
        {0xb87b5a36, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200005, 0, 0, 1},  /* wl_10.3c */
        {0xfd3f89f0, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200006, 0, 0, 1},  /* wl_22.5d */
        {0x7da49d69, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200007, 0, 0, 1},  /* wl_12.5c */
        {0xf6b3d060, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* wl_09.12b */
        {0xbde23d4d, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* wl_18.11c */
        {0x683898f5, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* wl_19.12c */
    }, MAPPER_WL24B, 10, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, "willow", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_9},
    /* MAME willowj (cps1_10MHz), CPS_B_03 mapper_WL22B */
    {"willowj", "Willow (Japan)", CPS1_PLAIN, {1024 * K, 3072 * K, 64 * K, 256 * K}, CPSB_03, 35, {
        {0x2b0d7cbc, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* wl_36.12f */
        {0x1ac39615, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* wl_42.12h */
        {0x30a717fa, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* wl_37.13f */
        {0xd0dddc9e, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* wl_43.13h */
        {0x23a84f7a, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* wl_34.10f */
        {0xc7a0ed21, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* wl_40.10h */
        {0x5eff7951, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* wl_35.11f */
        {0x8d6477a3, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* wl_41.11h */
        {0x05aa71b4, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000000, 0, 0, 0},  /* wl_09.4b */
        {0x08c2df12, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000001, 0, 0, 0},  /* wl_01.4a */
        {0x1f7c87cd, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000002, 0, 0, 0},  /* wl_13.9b */
        {0xf5254bf2, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000003, 0, 0, 0},  /* wl_05.9a */
        {0xd9d73ba1, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000004, 0, 0, 0},  /* wl_24.5e */
        {0xa652f30c, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000005, 0, 0, 0},  /* wl_17.5c */
        {0xf6f9111b, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000006, 0, 0, 0},  /* wl_38.8h */
        {0x10f64027, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000007, 0, 0, 0},  /* wl_32.8f */
        {0xdbba0a3f, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100000, 0, 0, 0},  /* wl_10.5b */
        {0x86fba7a5, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100001, 0, 0, 0},  /* wl_02.5a */
        {0x7d5798b2, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100002, 0, 0, 0},  /* wl_14.10b */
        {0x1f052948, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100003, 0, 0, 0},  /* wl_06.10a */
        {0x857d17d2, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100004, 0, 0, 0},  /* wl_25.7e */
        {0x316c7fbc, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100005, 0, 0, 0},  /* wl_18.7c */
        {0xe6fce9b0, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100006, 0, 0, 0},  /* wl_39.9h */
        {0xa15d5517, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100007, 0, 0, 0},  /* wl_33.9f */
        {0x6f0adee5, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200000, 0, 0, 1},  /* wl_11.7b */
        {0x9cf3027d, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200001, 0, 0, 1},  /* wl_03.7a */
        {0xf09c8ecf, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200002, 0, 0, 1},  /* wl_15.11b */
        {0xe35407aa, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200003, 0, 0, 1},  /* wl_07.11a */
        {0x84992350, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200004, 0, 0, 1},  /* wl_26.8e */
        {0xb87b5a36, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200005, 0, 0, 1},  /* wl_19.8c */
        {0xfd3f89f0, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200006, 0, 0, 1},  /* wl_28.10e */
        {0x7da49d69, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200007, 0, 0, 1},  /* wl_21.10c */
        {0xf6b3d060, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* wl_23.13c */
        {0xbde23d4d, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* wl_30.12e */
        {0x683898f5, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* wl_31.13e */
    }, MAPPER_WL22B, 10, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, "willow", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_9},
    /* MAME unsquad (cps1_10MHz), CPS_B_11 mapper_AR24B */
    {"unsquad", "U.N. Squadron (USA)", CPS1_PLAIN, {1024 * K, 2048 * K, 64 * K, 128 * K}, CPSB_11, 11, {
        {0x24d8f88d, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* aru_30.11f */
        {0x8b954b59, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* aru_35.11h */
        {0x33e9694b, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* aru_31.12f */
        {0x7cc8fb9e, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* aru_36.12h */
        {0xae1d7fb0, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* ar-32m.8h */
        {0xbf4575d8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* ar-5m.7a */
        {0xa02945f4, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 0},  /* ar-7m.9a */
        {0x5965ca8d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* ar-1m.3a */
        {0xac6db17d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* ar-3m.5a */
        {0xf3dd1367, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* ar_09.12b */
        {0x584b43a9, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* aru_18.11c */
    }, MAPPER_AR24B, 10, {0xFF, 0xFC, 0x9F}, CPS1_NONE, CPS1_NONE, NULL, 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_10},
    /* MAME area88 (cps1_10MHz), CPS_B_11 mapper_AR22B */
    {"area88", "Area 88 (Japan)", CPS1_PLAIN, {1024 * K, 2048 * K, 64 * K, 128 * K}, CPSB_11, 26, {
        {0x65030392, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* ar_36.12f */
        {0xc48170de, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* ar_42.12h */
        {0x33e9694b, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 1},  /* ar_37.13f */
        {0x7cc8fb9e, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 1},  /* ar_43.13h */
        {0xf6e80386, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* ar_34.10f */
        {0xbe36c145, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* ar_40.10h */
        {0x86d98ff3, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* ar_35.11f */
        {0x758893d3, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* ar_41.11h */
        {0xdb9376f8, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000000, 0, 0, 0},  /* ar_09.4b */
        {0x392151b4, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000001, 0, 0, 0},  /* ar_01.4a */
        {0x81436481, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000002, 0, 0, 0},  /* ar_13.9b */
        {0xe246ed9f, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000003, 0, 0, 0},  /* ar_05.9a */
        {0x9cd6e2a3, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000004, 0, 0, 0},  /* ar_24.5e */
        {0x0b8e0df4, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000005, 0, 0, 0},  /* ar_17.5c */
        {0x8b9e75b9, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000006, 0, 0, 0},  /* ar_38.8h */
        {0xdb6acdcf, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000007, 0, 0, 0},  /* ar_32.8f */
        {0x4219b622, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100000, 0, 0, 0},  /* ar_10.5b */
        {0xbac5dec5, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100001, 0, 0, 0},  /* ar_02.5a */
        {0xe6bae179, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100002, 0, 0, 0},  /* ar_14.10b */
        {0xc8f04223, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100003, 0, 0, 0},  /* ar_06.10a */
        {0x15ccf981, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100004, 0, 0, 0},  /* ar_25.7e */
        {0x9336db6a, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100005, 0, 0, 0},  /* ar_18.7c */
        {0x9b8e1363, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100006, 0, 0, 0},  /* ar_39.9h */
        {0x3968f4b5, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100007, 0, 0, 0},  /* ar_33.9f */
        {0xf3dd1367, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ar_23.13c */
        {0x584b43a9, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ar_30.12e */
    }, MAPPER_AR22B, 10, {0xFF, 0xFC, 0x9F}, CPS1_NONE, CPS1_NONE, "unsquad", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_10},
    /* MAME area88r (cps1_12MHz), CPS_B_21_DEF mapper_ARA63B */
    {"area88r", "Area 88 (Japan Resale Ver.)", CPS1_PLAIN, {1024 * K, 2048 * K, 128 * K, 128 * K}, CPSB_21_DEF, 8, {
        {0x7045d6cb, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* araj_23.8f */
        {0x9913002e, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* araj_22.7f */
        {0xbf4575d8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* ara_01.3a */
        {0xa02945f4, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* ara_02.4a */
        {0x5965ca8d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* ara_03.5a */
        {0xac6db17d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* ara_04.6a */
        {0xaf88359c, 128 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* ara_09.12a */
        {0x584b43a9, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ara_18.11c */
    }, MAPPER_ARA63B, 12, {0xFF, 0xFC, 0x9F}, CPS1_NONE, CPS1_NONE, "unsquad", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_10},
    /* MAME ffight (cps1_10MHz), CPS_B_04 mapper_S224B */
    {"ffight", "Final Fight (World, set 1)", CPS1_PLAIN, {1024 * K, 2048 * K, 64 * K, 256 * K}, CPSB_04, 12, {
        {0xf9a5ce83, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* ff_36.11f */
        {0x65f11215, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* ff_42.11h */
        {0xe1033784, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* ff_37.12f */
        {0x995e968a, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* ffe_43.12h */
        {0xc747696e, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* ff-32m.8h */
        {0x9c284108, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* ff-5m.7a */
        {0xa7584dfb, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 0},  /* ff-7m.9a */
        {0x0b605e44, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* ff-1m.3a */
        {0x52291cd2, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* ff-3m.5a */
        {0xb8367eb5, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* ff_09.12b */
        {0x375c66e7, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* ff_18.11c */
        {0x1ef137f9, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 0},  /* ff_19.12c */
    }, MAPPER_S224B, 10, {0xFF, 0xF4, 0x9F}, CPS1_NONE, CPS1_NONE, NULL, 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_11},
    /* MAME ffighta (cps1_10MHz), CPS_B_04 mapper_S224B */
    {"ffighta", "Final Fight (World, set 2)", CPS1_PLAIN, {1024 * K, 2048 * K, 64 * K, 256 * K}, CPSB_04, 12, {
        {0x2347bf51, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* ffe_30.11f */
        {0x5f694ecc, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* ffe_35.11h */
        {0x6dc6b792, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* ffe_31.12f */
        {0xb36a0b99, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* ffe_36.12h */
        {0xc747696e, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 1},  /* ff-32m.8h */
        {0x9c284108, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* ff-5m.7a */
        {0xa7584dfb, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* ff-7m.9a */
        {0x0b605e44, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* ff-1m.3a */
        {0x52291cd2, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* ff-3m.5a */
        {0xb8367eb5, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ffe_23.12b */
        {0x375c66e7, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ff_18.11c */
        {0x1ef137f9, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* ff_19.12c */
    }, MAPPER_S224B, 10, {0xFF, 0xF4, 0x9F}, CPS1_NONE, CPS1_NONE, "ffight", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_11},
    /* MAME ffightu (cps1_10MHz), CPS_B_04 mapper_S224B */
    {"ffightu", "Final Fight (USA, set 1)", CPS1_PLAIN, {1024 * K, 2048 * K, 64 * K, 256 * K}, CPSB_04, 12, {
        {0xf9a5ce83, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 1},  /* ff_36.11f */
        {0x65f11215, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 1},  /* ff_42.11h */
        {0xe1033784, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 1},  /* ff_37.12f */
        {0x4ca65947, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* ffu_43.12h */
        {0xc747696e, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 1},  /* ff-32m.8h */
        {0x9c284108, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* ff-5m.7a */
        {0xa7584dfb, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* ff-7m.9a */
        {0x0b605e44, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* ff-1m.3a */
        {0x52291cd2, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* ff-3m.5a */
        {0xb8367eb5, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ff_09.12b */
        {0x375c66e7, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ff_18.11c */
        {0x1ef137f9, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* ff_19.12c */
    }, MAPPER_S224B, 10, {0xFF, 0xF4, 0x9F}, CPS1_NONE, CPS1_NONE, "ffight", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_11},
    /* MAME ffightu1 (cps1_10MHz), CPS_B_04 mapper_S224B */
    {"ffightu1", "Final Fight (USA, set 2)", CPS1_PLAIN, {1024 * K, 2048 * K, 64 * K, 256 * K}, CPSB_04, 15, {
        {0xf9a5ce83, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 1},  /* ff_36.11f */
        {0x65f11215, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 1},  /* ff_42.11h */
        {0xe1033784, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 1},  /* ff_37.12f */
        {0x4ca65947, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* ffu_43.12h */
        {0x0c8dc3fc, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* ff_34.9f */
        {0x8075bab9, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* ff_40.9h */
        {0x4a934121, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* ff_35.10f */
        {0x2af68154, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* ff_41.10h */
        {0x9c284108, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* ff-5m.7a */
        {0xa7584dfb, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* ff-7m.9a */
        {0x0b605e44, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* ff-1m.3a */
        {0x52291cd2, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* ff-3m.5a */
        {0xb8367eb5, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ff_09.12b */
        {0x375c66e7, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ff_18.11c */
        {0x1ef137f9, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* ff_19.12c */
    }, MAPPER_S224B, 10, {0xFF, 0xF4, 0x9F}, CPS1_NONE, CPS1_NONE, "ffight", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_11},
    /* MAME ffightua (cps1_10MHz), CPS_B_01 mapper_S224B */
    {"ffightua", "Final Fight (USA 900112)", CPS1_PLAIN, {1024 * K, 2048 * K, 64 * K, 256 * K}, CPSB_01, 12, {
        {0xe2a48af9, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* ffu_36.11f */
        {0xf4bb480e, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* ffu_42.11h */
        {0xc371c667, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* ffu_37.12f */
        {0x2f5771f9, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* ffu_43.12h */
        {0xc747696e, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 1},  /* ff-32m.8h */
        {0x9c284108, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* ff-5m.7a */
        {0xa7584dfb, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* ff-7m.9a */
        {0x0b605e44, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* ff-1m.3a */
        {0x52291cd2, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* ff-3m.5a */
        {0xb8367eb5, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ff_09.12b */
        {0x375c66e7, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ff_18.11c */
        {0x1ef137f9, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* ff_19.12c */
    }, MAPPER_S224B, 10, {0xFF, 0xF4, 0x9F}, CPS1_NONE, CPS1_NONE, "ffight", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_11},
    /* MAME ffightub (cps1_10MHz), CPS_B_03 mapper_S224B */
    {"ffightub", "Final Fight (USA 900424)", CPS1_PLAIN, {1024 * K, 2048 * K, 64 * K, 256 * K}, CPSB_03, 12, {
        {0xe619eb30, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* ffu_30_3.11f */
        {0xbca85263, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* ffu_35_3.11h */
        {0x59abd207, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* ffu_31_3.12f */
        {0xdf46ece8, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* ffu_36_3.12h */
        {0xc747696e, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 1},  /* ff-32m.8h */
        {0x9c284108, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* ff-5m.7a */
        {0xa7584dfb, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* ff-7m.9a */
        {0x0b605e44, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* ff-1m.3a */
        {0x52291cd2, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* ff-3m.5a */
        {0xb8367eb5, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ff_09.12b */
        {0x375c66e7, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ff_18.11c */
        {0x1ef137f9, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* ff_19.12c */
    }, MAPPER_S224B, 10, {0xFF, 0xF4, 0x9F}, CPS1_NONE, CPS1_NONE, "ffight", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_11},
    /* MAME ffightuc (cps1_10MHz), CPS_B_05 mapper_S224B */
    {"ffightuc", "Final Fight (USA 900613)", CPS1_PLAIN, {1024 * K, 2048 * K, 64 * K, 256 * K}, CPSB_05, 12, {
        {0xed988977, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* ffu_30.11f */
        {0x07bf1c21, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* ffu_35.11h */
        {0xdba5a476, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* ffu_31.12f */
        {0x4d89f542, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* ffu_36.12h */
        {0xc747696e, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 1},  /* ff-32m.8h */
        {0x9c284108, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* ff-5m.7a */
        {0xa7584dfb, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* ff-7m.9a */
        {0x0b605e44, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* ff-1m.3a */
        {0x52291cd2, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* ff-3m.5a */
        {0xb8367eb5, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ff_23.12b */
        {0x375c66e7, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ff_18.11c */
        {0x1ef137f9, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* ff_19.12c */
    }, MAPPER_S224B, 10, {0xFF, 0xF4, 0x9F}, CPS1_NONE, CPS1_NONE, "ffight", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_11},
    /* MAME ffightj (cps1_10MHz), CPS_B_04 mapper_S222B */
    {"ffightj", "Final Fight (Japan)", CPS1_PLAIN, {1024 * K, 2048 * K, 64 * K, 256 * K}, CPSB_04, 27, {
        {0xf9a5ce83, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 1},  /* ff36.bin */
        {0x65f11215, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 1},  /* ff42.bin */
        {0xe1033784, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 1},  /* ff37.bin */
        {0xb6dee1c3, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* ff43.bin */
        {0x0c8dc3fc, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* ffj_34.10f */
        {0x8075bab9, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* ffj_40.10h */
        {0x4a934121, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* ffj_35.11f */
        {0x2af68154, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* ffj_41.11h */
        {0x5b116d0d, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000000, 0, 0, 0},  /* ffj_09.4b */
        {0x815b1797, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000001, 0, 0, 0},  /* ffj_01.4a */
        {0x8721a7da, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000002, 0, 0, 0},  /* ffj_13.9b */
        {0xd0fcd4b5, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000003, 0, 0, 0},  /* ffj_05.9a */
        {0xa1ab607a, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000004, 0, 0, 0},  /* ffj_24.5e */
        {0x2dc18cf4, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000005, 0, 0, 0},  /* ffj_17.5c */
        {0x6535a57f, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000006, 0, 0, 0},  /* ffj_38.8h */
        {0xc8bc4a57, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000007, 0, 0, 0},  /* ffj_32.8f */
        {0x624a924a, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100000, 0, 0, 0},  /* ffj_10.5b */
        {0x5d91f694, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100001, 0, 0, 0},  /* ffj_02.5a */
        {0x0a2e9101, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100002, 0, 0, 0},  /* ffj_14.10b */
        {0x1c18f042, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100003, 0, 0, 0},  /* ffj_06.10a */
        {0x6e8181ea, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100004, 0, 0, 0},  /* ffj_25.7e */
        {0xb19ede59, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100005, 0, 0, 0},  /* ffj_18.7c */
        {0x9416b477, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100006, 0, 0, 0},  /* ffj_39.9h */
        {0x7369fa07, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100007, 0, 0, 0},  /* ffj_33.9f */
        {0xb8367eb5, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ff_23.bin */
        {0x375c66e7, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ffj_30.bin */
        {0x1ef137f9, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* ffj_31.bin */
    }, MAPPER_S222B, 10, {0xFF, 0xF4, 0x9F}, CPS1_NONE, CPS1_NONE, "ffight", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_11},
    /* MAME ffightj1 (cps1_10MHz), CPS_B_01 mapper_S222B */
    {"ffightj1", "Final Fight (Japan 900112)", CPS1_PLAIN, {1024 * K, 2048 * K, 64 * K, 256 * K}, CPSB_01, 27, {
        {0xe2a48af9, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* ffj_36.12f */
        {0xf4bb480e, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* ffj_42.12h */
        {0xc371c667, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* ffj_37.13f */
        {0x6f81f194, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* ffj_43.13h */
        {0x0c8dc3fc, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* ffj_34.10f */
        {0x8075bab9, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* ffj_40.10h */
        {0x4a934121, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* ffj_35.11f */
        {0x2af68154, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* ffj_41.11h */
        {0x5b116d0d, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000000, 0, 0, 0},  /* ffj_09.4b */
        {0x815b1797, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000001, 0, 0, 0},  /* ffj_01.4a */
        {0x8721a7da, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000002, 0, 0, 0},  /* ffj_13.9b */
        {0xd0fcd4b5, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000003, 0, 0, 0},  /* ffj_05.9a */
        {0xa1ab607a, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000004, 0, 0, 0},  /* ffj_24.5e */
        {0x2dc18cf4, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000005, 0, 0, 0},  /* ffj_17.5c */
        {0x6535a57f, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000006, 0, 0, 0},  /* ffj_38.8h */
        {0xc8bc4a57, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000007, 0, 0, 0},  /* ffj_32.8f */
        {0x624a924a, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100000, 0, 0, 0},  /* ffj_10.5b */
        {0x5d91f694, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100001, 0, 0, 0},  /* ffj_02.5a */
        {0x0a2e9101, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100002, 0, 0, 0},  /* ffj_14.10b */
        {0x1c18f042, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100003, 0, 0, 0},  /* ffj_06.10a */
        {0x6e8181ea, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100004, 0, 0, 0},  /* ffj_25.7e */
        {0xb19ede59, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100005, 0, 0, 0},  /* ffj_18.7c */
        {0x9416b477, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100006, 0, 0, 0},  /* ffj_39.9h */
        {0x7369fa07, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100007, 0, 0, 0},  /* ffj_33.9f */
        {0xb8367eb5, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ff_23.13b */
        {0x375c66e7, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ffj_30.12c */
        {0x1ef137f9, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* ffj_31.13c */
    }, MAPPER_S222B, 10, {0xFF, 0xF4, 0x9F}, CPS1_NONE, CPS1_NONE, "ffight", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_11},
    /* MAME ffightj2 (cps1_10MHz), CPS_B_02 mapper_S222B */
    {"ffightj2", "Final Fight (Japan 900305)", CPS1_PLAIN, {1024 * K, 2048 * K, 64 * K, 256 * K}, CPSB_02, 27, {
        {0x088ed1c9, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* ffj_36a.12f */
        {0xc4c491e6, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* ffj_42a.12h */
        {0x708557ff, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* ffj_37a.13f */
        {0xc004004a, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* ffj_43a.13h */
        {0x0c8dc3fc, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* ff_34.10f */
        {0x8075bab9, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* ff_40.10h */
        {0x4a934121, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* ff_35.11f */
        {0x2af68154, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* ff_41.11h */
        {0x5b116d0d, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000000, 0, 0, 0},  /* ff_09.4b */
        {0x815b1797, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000001, 0, 0, 0},  /* ff_01.4a */
        {0x8721a7da, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000002, 0, 0, 0},  /* ff_13.9b */
        {0xd0fcd4b5, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000003, 0, 0, 0},  /* ff_05.9a */
        {0xa1ab607a, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000004, 0, 0, 0},  /* ff_24.5e */
        {0x2dc18cf4, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000005, 0, 0, 0},  /* ff_17.5c */
        {0x6535a57f, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000006, 0, 0, 0},  /* ff_38.8h */
        {0xc8bc4a57, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000007, 0, 0, 0},  /* ff_32.8f */
        {0x624a924a, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100000, 0, 0, 0},  /* ff_10.5b */
        {0x5d91f694, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100001, 0, 0, 0},  /* ff_02.5a */
        {0x0a2e9101, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100002, 0, 0, 0},  /* ff_14.10b */
        {0x1c18f042, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100003, 0, 0, 0},  /* ff_06.10a */
        {0x6e8181ea, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100004, 0, 0, 0},  /* ff_25.7e */
        {0xb19ede59, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100005, 0, 0, 0},  /* ff_18.7c */
        {0x9416b477, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100006, 0, 0, 0},  /* ff_39.9h */
        {0x7369fa07, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100007, 0, 0, 0},  /* ff_33.9f */
        {0xb8367eb5, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ff_23.13c */
        {0x375c66e7, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ff_30.12e */
        {0x1ef137f9, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* ff_31.13e */
    }, MAPPER_S222B, 10, {0xFF, 0xF4, 0x9F}, CPS1_NONE, CPS1_NONE, "ffight", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_11},
    /* MAME ffightj3 (cps1_10MHz), CPS_B_03 mapper_S222B */
    {"ffightj3", "Final Fight (Japan 900405)", CPS1_PLAIN, {1024 * K, 2048 * K, 64 * K, 256 * K}, CPSB_03, 27, {
        {0xe619eb30, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* ffj_36.12f */
        {0xbca85263, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* ffj_42.12h */
        {0xa8127e4e, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* ffj_37.13f */
        {0x56ccd34a, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* ffj_43.13h */
        {0x0c8dc3fc, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* ffj_34.10f */
        {0x8075bab9, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* ffj_40.10h */
        {0x4a934121, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* ffj_35.11f */
        {0x2af68154, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* ffj_41.11h */
        {0x5b116d0d, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000000, 0, 0, 0},  /* ff_09.4b */
        {0x815b1797, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000001, 0, 0, 0},  /* ff_01.4a */
        {0x8721a7da, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000002, 0, 0, 0},  /* ff_13.9b */
        {0xd0fcd4b5, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000003, 0, 0, 0},  /* ff_05.9a */
        {0xa1ab607a, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000004, 0, 0, 0},  /* ff_24.5e */
        {0x2dc18cf4, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000005, 0, 0, 0},  /* ff_17.5c */
        {0x6535a57f, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000006, 0, 0, 0},  /* ff_38.8h */
        {0xc8bc4a57, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000007, 0, 0, 0},  /* ff_32.8f */
        {0x624a924a, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100000, 0, 0, 0},  /* ff_10.5b */
        {0x5d91f694, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100001, 0, 0, 0},  /* ff_02.5a */
        {0x0a2e9101, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100002, 0, 0, 0},  /* ff_14.10b */
        {0x1c18f042, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100003, 0, 0, 0},  /* ff_06.10a */
        {0x6e8181ea, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100004, 0, 0, 0},  /* ff_25.7e */
        {0xb19ede59, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100005, 0, 0, 0},  /* ff_18.7c */
        {0x9416b477, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100006, 0, 0, 0},  /* ff_39.9h */
        {0x7369fa07, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100007, 0, 0, 0},  /* ff_33.9f */
        {0xb8367eb5, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ff_23.13b */
        {0x375c66e7, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ffj_30.12e */
        {0x1ef137f9, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* ffj_31.13e */
    }, MAPPER_S222B, 10, {0xFF, 0xF4, 0x9F}, CPS1_NONE, CPS1_NONE, "ffight", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_11},
    /* MAME ffightj4 (cps1_10MHz), CPS_B_05 mapper_S222B */
    {"ffightj4", "Final Fight (Japan 900613)", CPS1_PLAIN, {1024 * K, 2048 * K, 64 * K, 256 * K}, CPSB_05, 27, {
        {0xed988977, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* ff_36.12f */
        {0x07bf1c21, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* ffj_42.12h */
        {0xdba5a476, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* ff_37.13f */
        {0xfbeca028, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* ffj_43.13h */
        {0x0c8dc3fc, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* ff_34.10f */
        {0x8075bab9, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* ffj_40.10h */
        {0x4a934121, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* ff_35.11f */
        {0x2af68154, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* ffj_41.11h */
        {0x5b116d0d, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000000, 0, 0, 0},  /* ff_09.4b */
        {0x815b1797, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000001, 0, 0, 0},  /* ff_01.4a */
        {0x8721a7da, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000002, 0, 0, 0},  /* ff_13.9b */
        {0xd0fcd4b5, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000003, 0, 0, 0},  /* ff_05.9a */
        {0xa1ab607a, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000004, 0, 0, 0},  /* ff_24.5e */
        {0x2dc18cf4, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000005, 0, 0, 0},  /* ff_17.5c */
        {0x6535a57f, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000006, 0, 0, 0},  /* ffj_38.8h */
        {0xc8bc4a57, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000007, 0, 0, 0},  /* ff_32.8f */
        {0x624a924a, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100000, 0, 0, 0},  /* ff_10.5b */
        {0x5d91f694, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100001, 0, 0, 0},  /* ff_02.5a */
        {0x0a2e9101, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100002, 0, 0, 0},  /* ff_14.10b */
        {0x1c18f042, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100003, 0, 0, 0},  /* ff_06.10a */
        {0x6e8181ea, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100004, 0, 0, 0},  /* ff_25.7e */
        {0xb19ede59, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100005, 0, 0, 0},  /* ff_18.7c */
        {0x9416b477, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100006, 0, 0, 0},  /* ffj_39.9h */
        {0x7369fa07, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100007, 0, 0, 0},  /* ff_33.9f */
        {0xb8367eb5, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ff_23.13b */
        {0x375c66e7, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ff_30.12c */
        {0x1ef137f9, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* ff_31.13c */
    }, MAPPER_S222B, 10, {0xFF, 0xF4, 0x9F}, CPS1_NONE, CPS1_NONE, "ffight", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_11},
    /* MAME ffightjh (cps1_10MHz), CPS_B_01 mapper_S224B */
    {"ffightjh", "Street Smart / Final Fight (Japan, hack)", CPS1_PLAIN, {1024 * K, 2048 * K, 64 * K, 256 * K}, CPSB_01, 9, {
        {0xae3dda7f, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* ff_23.8f */
        {0xb2d5a3aa, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* ff_22.7f */
        {0x969d18e2, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* ff_1.3a */
        {0x02b59f99, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 0},  /* ff_2.4a */
        {0x01d507ae, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* ff_3.5a */
        {0xf7c4ceb0, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* ff_4.6a */
        {0xb8367eb5, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ff_9.12a */
        {0x375c66e7, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ff_18.11c */
        {0x1ef137f9, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* ff_19.12c */
    }, MAPPER_S224B, 10, {0xFF, 0xF4, 0x9F}, CPS1_NONE, CPS1_NONE, "ffight", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_11},
    /* MAME ffightae (cps1_12MHz), CPS_B_21_DEF mapper_S224B */
    {"ffightae", "Final Fight 30th Anniversary Edition (World, hack)", CPS1_PLAIN, {1024 * K, 2048 * K, 64 * K, 256 * K}, CPSB_21_DEF, 9, {
        {0x86def74f, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* ff-23m.8h */
        {0xcbdd8689, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* ff-22m.7h */
        {0x91a909bd, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* ff-5m.7a */
        {0x89f8b4cd, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 0},  /* ff-7m.9a */
        {0xd5469303, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* ff-1m.3a */
        {0x0c6302bf, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* ff-3m.5a */
        {0xb8367eb5, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ff_09.12b */
        {0x375c66e7, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ff_18.11c */
        {0x1ef137f9, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* ff_19.12c */
    }, MAPPER_S224B, 12, {0xFF, 0xF4, 0x9F}, 0x36, CPS1_NONE, "ffight", 0, -1, CPS1_EXTRA_P3, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_11},
    /* MAME 1941 (cps1_10MHz), CPS_B_05 mapper_YI24B */
    {"1941", "1941: Counter Attack (World 900227)", CPS1_PLAIN, {1024 * K, 2048 * K, 64 * K, 256 * K}, CPSB_05, 12, {
        {0x4249ec61, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* 41em_30.11f */
        {0xddbee5eb, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* 41em_35.11h */
        {0x584e88e5, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* 41em_31.12f */
        {0x3cfc31d0, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* 41em_36.12h */
        {0x4e9648ca, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* 41-32m.8h */
        {0x01d1cb11, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* 41-5m.7a */
        {0xaeaa3509, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 0},  /* 41-7m.9a */
        {0xff77985a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* 41-1m.3a */
        {0x983be58f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* 41-3m.5a */
        {0x0f9d8527, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* 41_9.12b */
        {0xd1f15aeb, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* 41_18.11c */
        {0x15aec3a6, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 0},  /* 41_19.12c */
    }, MAPPER_YI24B, 10, {0xFF, 0xFC, 0x9F}, CPS1_NONE, CPS1_NONE, NULL, 0, -1, CPS1_EXTRA_NONE, 270, 0, CPS1_INIT_NONE, 0, 0, DIPS_12},
    /* MAME 1941r1 (cps1_10MHz), CPS_B_05 mapper_YI24B */
    {"1941r1", "1941: Counter Attack (World)", CPS1_PLAIN, {1024 * K, 2048 * K, 64 * K, 256 * K}, CPSB_05, 12, {
        {0x9deb1e75, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* 41e_30.11f */
        {0xd63942b3, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* 41e_35.11h */
        {0xdf201112, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* 41e_31.12f */
        {0x816a818f, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* 41e_36.12h */
        {0x4e9648ca, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 1},  /* 41-32m.8h */
        {0x01d1cb11, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* 41-5m.7a */
        {0xaeaa3509, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* 41-7m.9a */
        {0xff77985a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* 41-1m.3a */
        {0x983be58f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* 41-3m.5a */
        {0x0f9d8527, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* 41_9.12b */
        {0xd1f15aeb, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* 41_18.11c */
        {0x15aec3a6, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* 41_19.12c */
    }, MAPPER_YI24B, 10, {0xFF, 0xFC, 0x9F}, CPS1_NONE, CPS1_NONE, "1941", 0, -1, CPS1_EXTRA_NONE, 270, 0, CPS1_INIT_NONE, 0, 0, DIPS_12},
    /* MAME 1941u (cps1_10MHz), CPS_B_05 mapper_YI24B */
    {"1941u", "1941: Counter Attack (USA 900227)", CPS1_PLAIN, {1024 * K, 2048 * K, 64 * K, 256 * K}, CPSB_05, 12, {
        {0xbe5439d0, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* 41u_30.11f */
        {0x6ac96595, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* 41u_35.11h */
        {0x9811d6eb, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* 41u_31.12f */
        {0xa87e6137, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* 41u_36.12h */
        {0x4e9648ca, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 1},  /* 41-32m.8h */
        {0x01d1cb11, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* 41-5m.7a */
        {0xaeaa3509, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* 41-7m.9a */
        {0xff77985a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* 41-1m.3a */
        {0x983be58f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* 41-3m.5a */
        {0x0f9d8527, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* 41_9.12b */
        {0xd1f15aeb, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* 41e_18.11c */
        {0x15aec3a6, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* 41_19.12c */
    }, MAPPER_YI24B, 10, {0xFF, 0xFC, 0x9F}, CPS1_NONE, CPS1_NONE, "1941", 0, -1, CPS1_EXTRA_NONE, 270, 0, CPS1_INIT_NONE, 0, 0, DIPS_12},
    /* MAME 1941j (cps1_10MHz), CPS_B_05 mapper_YI22B */
    {"1941j", "1941: Counter Attack (Japan)", CPS1_PLAIN, {1024 * K, 2048 * K, 64 * K, 256 * K}, CPSB_05, 27, {
        {0x7fbd42ab, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* 41_36.12f */
        {0xc7781f89, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* 41_42.12h */
        {0xc6464b0b, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* 41_37.13f */
        {0x440fc0b5, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* 41_43.13h */
        {0xb5f341ec, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* 41_34.10f */
        {0x3979837d, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* 41_40.10h */
        {0x95cc979a, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* 41_35.11f */
        {0x57496819, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* 41_41.11h */
        {0xbe1b6bc2, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000000, 0, 0, 0},  /* 41_09.4b */
        {0xd8946fc1, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000001, 0, 0, 0},  /* 41_01.4a */
        {0x2e06d0ec, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000002, 0, 0, 0},  /* 41_13.9b */
        {0xd8ba28e0, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000003, 0, 0, 0},  /* 41_05.9a */
        {0x5aa43cee, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000004, 0, 0, 0},  /* 41_24.5e */
        {0xbbeff902, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000005, 0, 0, 0},  /* 41_17.5c */
        {0x8889c0aa, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000006, 0, 0, 0},  /* 41_38.8h */
        {0xf0168249, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000007, 0, 0, 0},  /* 41_32.8f */
        {0xb7eb6a6d, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100000, 0, 0, 0},  /* 41_10.5b */
        {0x802e8153, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100001, 0, 0, 0},  /* 41_02.5a */
        {0x5a33f676, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100002, 0, 0, 0},  /* 41_14.10b */
        {0x4e53650b, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100003, 0, 0, 0},  /* 41_06.10a */
        {0x94add360, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100004, 0, 0, 0},  /* 41_25.7e */
        {0xa5e1c1f3, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100005, 0, 0, 0},  /* 41_18.7c */
        {0x5b5c3949, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100006, 0, 0, 0},  /* 41_39.9h */
        {0x7a31b0e2, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100007, 0, 0, 0},  /* 41_33.9f */
        {0x0f9d8527, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* 41_23.13b */
        {0xd1f15aeb, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* 41_30.12c */
        {0x15aec3a6, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* 41_31.13c */
    }, MAPPER_YI22B, 10, {0xFF, 0xFC, 0x9F}, CPS1_NONE, CPS1_NONE, "1941", 0, -1, CPS1_EXTRA_NONE, 270, 0, CPS1_INIT_NONE, 0, 0, DIPS_12},
    /* MAME mercs (cps1_10MHz), CPS_B_12 mapper_O224B */
    {"mercs", "Mercs (World 900302)", CPS1_PLAIN, {1024 * K, 3072 * K, 64 * K, 256 * K}, CPSB_12, 20, {
        {0xe17f9bf7, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* so2_30e.11f */
        {0x78e63575, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* so2_35e.11h */
        {0x51204d36, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* so2_31e.12f */
        {0x9cfba8b4, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* so2_36e.12h */
        {0x2eb5cf0c, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* so2-32m.8h */
        {0xaa6102af, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* so2-6m.8a */
        {0x839e6869, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 0},  /* so2-8m.10a */
        {0x597c2875, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* so2-2m.4a */
        {0x912a9ca0, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* so2-4m.6a */
        {0x3f254efe, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200000, 0, 0, 0},  /* so2_24.7d */
        {0xf5a8905e, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200001, 0, 0, 0},  /* so2_14.7c */
        {0xf3aa5a4a, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200002, 0, 0, 0},  /* so2_26.9d */
        {0xb43cd1a8, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200003, 0, 0, 0},  /* so2_16.9c */
        {0x8ca751a3, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200004, 0, 0, 0},  /* so2_20.3d */
        {0xe9f569fd, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200005, 0, 0, 0},  /* so2_10.3c */
        {0xfce9a377, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200006, 0, 0, 0},  /* so2_22.5d */
        {0xb7df8a06, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200007, 0, 0, 0},  /* so2_12.5c */
        {0xd09d7c7a, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* so2_09.12b */
        {0xbbea1643, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* so2_18.11c */
        {0xac58aa71, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 0},  /* so2_19.12c */
    }, MAPPER_O224B, 10, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, NULL, 0, -1, CPS1_EXTRA_P3, 270, 0, CPS1_INIT_NONE, 0, 0, DIPS_13},
    /* MAME mercsu (cps1_10MHz), CPS_B_12 mapper_O224B */
    {"mercsu", "Mercs (USA 900608)", CPS1_PLAIN, {1024 * K, 3072 * K, 64 * K, 256 * K}, CPSB_12, 20, {
        {0xe4e725d7, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* so2_30a.11f */
        {0xe7843445, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* so2_35a.11h */
        {0xc0b91dea, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* so2_31a.12f */
        {0x591edf6c, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* so2_36a.12h */
        {0x2eb5cf0c, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 1},  /* so2-32m.8h */
        {0xaa6102af, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* so2-6m.8a */
        {0x839e6869, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* so2-8m.10a */
        {0x597c2875, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* so2-2m.4a */
        {0x912a9ca0, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* so2-4m.6a */
        {0x3f254efe, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200000, 0, 0, 1},  /* so2_24.7d */
        {0xf5a8905e, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200001, 0, 0, 1},  /* so2_14.7c */
        {0xf3aa5a4a, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200002, 0, 0, 1},  /* so2_26.9d */
        {0xb43cd1a8, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200003, 0, 0, 1},  /* so2_16.9c */
        {0x8ca751a3, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200004, 0, 0, 1},  /* so2_20.3d */
        {0xe9f569fd, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200005, 0, 0, 1},  /* so2_10.3c */
        {0xfce9a377, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200006, 0, 0, 1},  /* so2_22.5d */
        {0xb7df8a06, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200007, 0, 0, 1},  /* so2_12.5c */
        {0xd09d7c7a, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* so2_09.12b */
        {0xbbea1643, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* so2_18.11c */
        {0xac58aa71, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* so2_19.12c */
    }, MAPPER_O224B, 10, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "mercs", 0, -1, CPS1_EXTRA_P3, 270, 0, CPS1_INIT_NONE, 0, 0, DIPS_13},
    /* MAME mercsur1 (cps1_10MHz), CPS_B_12 mapper_O224B */
    {"mercsur1", "Mercs (USA 900302)", CPS1_PLAIN, {1024 * K, 3072 * K, 64 * K, 256 * K}, CPSB_12, 20, {
        {0xe17f9bf7, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 1},  /* so2_30.11f */
        {0x4477df61, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* so2_35.11h */
        {0x51204d36, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 1},  /* so2_31.12f */
        {0x9cfba8b4, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 1},  /* so2_36.12h */
        {0x2eb5cf0c, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 1},  /* so2-32m.8h */
        {0xaa6102af, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* so2-6m.8a */
        {0x839e6869, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* so2-8m.10a */
        {0x597c2875, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* so2-2m.4a */
        {0x912a9ca0, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* so2-4m.6a */
        {0x3f254efe, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200000, 0, 0, 1},  /* so2_24.7d */
        {0xf5a8905e, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200001, 0, 0, 1},  /* so2_14.7c */
        {0xf3aa5a4a, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200002, 0, 0, 1},  /* so2_26.9d */
        {0xb43cd1a8, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200003, 0, 0, 1},  /* so2_16.9c */
        {0x8ca751a3, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200004, 0, 0, 1},  /* so2_20.3d */
        {0xe9f569fd, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200005, 0, 0, 1},  /* so2_10.3c */
        {0xfce9a377, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200006, 0, 0, 1},  /* so2_22.5d */
        {0xb7df8a06, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200007, 0, 0, 1},  /* so2_12.5c */
        {0xd09d7c7a, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* so2_09.12b */
        {0xbbea1643, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* so2_18.11c */
        {0xac58aa71, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* so2_19.12c */
    }, MAPPER_O224B, 10, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "mercs", 0, -1, CPS1_EXTRA_P3, 270, 0, CPS1_INIT_NONE, 0, 0, DIPS_13},
    /* MAME mercsj (cps1_10MHz), CPS_B_12 mapper_O224B */
    {"mercsj", "Senjou no Ookami II (Japan 900302)", CPS1_PLAIN, {1024 * K, 3072 * K, 64 * K, 256 * K}, CPSB_12, 35, {
        {0xe17f9bf7, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 1},  /* so2_36.12f */
        {0x2c3884c6, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* so2_42.12h */
        {0x51204d36, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 1},  /* so2_37.13f */
        {0x9cfba8b4, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 1},  /* so2_43.13h */
        {0xb8dae95f, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* so2_34.10f */
        {0xde37771c, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* so2_40.10h */
        {0x7d24394d, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* so2_35.11f */
        {0x914f85e0, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* so2_41.11h */
        {0x690c261d, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000000, 0, 0, 0},  /* so2_09.4b */
        {0x31fd2715, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000001, 0, 0, 0},  /* so2_01.4a */
        {0xb5e48282, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000002, 0, 0, 0},  /* so2_13.9b */
        {0x54bed82c, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000003, 0, 0, 0},  /* so2_05.9a */
        {0x78b6f0cb, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000004, 0, 0, 0},  /* so2_24.5e */
        {0xe78bb308, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000005, 0, 0, 0},  /* so2_17.5c */
        {0x0010a9a2, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000006, 0, 0, 0},  /* so2_38.8h */
        {0x75dffc9a, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000007, 0, 0, 0},  /* so2_32.8f */
        {0x2f871714, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100000, 0, 0, 0},  /* so2_10.5b */
        {0xb4b2a0b7, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100001, 0, 0, 0},  /* so2_02.5a */
        {0x737a744b, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100002, 0, 0, 0},  /* so2_14.10b */
        {0x9d756f51, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100003, 0, 0, 0},  /* so2_06.10a */
        {0x6d0e05d6, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100004, 0, 0, 0},  /* so2_25.7e */
        {0x96f61f4e, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100005, 0, 0, 0},  /* so2_18.7c */
        {0xd52ba336, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100006, 0, 0, 0},  /* so2_39.9h */
        {0x39b90d25, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100007, 0, 0, 0},  /* so2_33.9f */
        {0x3f254efe, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200000, 0, 0, 1},  /* so2_11.7b */
        {0xf5a8905e, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200001, 0, 0, 1},  /* so2_03.7a */
        {0xf3aa5a4a, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200002, 0, 0, 1},  /* so2_15.11b */
        {0xb43cd1a8, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200003, 0, 0, 1},  /* so2_07.11a */
        {0x8ca751a3, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200004, 0, 0, 1},  /* so2_26.8e */
        {0xe9f569fd, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200005, 0, 0, 1},  /* so2_19.8c */
        {0xfce9a377, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200006, 0, 0, 1},  /* so2_28.10e */
        {0xb7df8a06, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200007, 0, 0, 1},  /* so2_21.10c */
        {0xd09d7c7a, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* so2_23.13b */
        {0xbbea1643, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* so2_30.12c */
        {0xac58aa71, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* so2_31.13c */
    }, MAPPER_O224B, 10, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "mercs", 0, -1, CPS1_EXTRA_P3, 270, 0, CPS1_INIT_NONE, 0, 0, DIPS_13},
    /* MAME mtwins (cps1_10MHz), CPS_B_14 mapper_CK24B */
    {"mtwins", "Mega Twins (World 900619)", CPS1_PLAIN, {1024 * K, 2048 * K, 64 * K, 256 * K}, CPSB_14, 12, {
        {0x9a2a2db1, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* che_30.11f */
        {0xa7f96b02, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* che_35.11h */
        {0xbbff8a99, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* che_31.12f */
        {0x0fa00c39, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* che_36.12h */
        {0x9b70bd41, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* ck-32m.8h */
        {0x4ec75f15, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* ck-5m.7a */
        {0xd85d00d6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 0},  /* ck-7m.9a */
        {0xf33ca9d4, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* ck-1m.3a */
        {0x0ba2047f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* ck-3m.5a */
        {0x4d4255b7, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* ch_09.12b */
        {0xf909e8de, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* ch_18.11c */
        {0xfc158cf7, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 0},  /* ch_19.12c */
    }, MAPPER_CK24B, 10, {0xFF, 0xDC, 0x9F}, CPS1_NONE, CPS1_NONE, NULL, 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_14},
    /* MAME chikij (cps1_10MHz), CPS_B_14 mapper_CK22B */
    {"chikij", "Chiki Chiki Boys (Japan 900619)", CPS1_PLAIN, {1024 * K, 2048 * K, 64 * K, 256 * K}, CPSB_14, 27, {
        {0xec1328d8, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* chj_36a.12f */
        {0x4ae13503, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* chj_42a.12h */
        {0x46d2cf7b, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* chj_37a.13f */
        {0x8d387fe8, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* chj_43a.13h */
        {0x609ed2f9, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* ch_34.10f */
        {0xbe0d8301, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* ch_40.10h */
        {0xb810867f, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* ch_35.11f */
        {0x8ad96155, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* ch_41.11h */
        {0x567ab3ca, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000000, 0, 0, 0},  /* ch_09.4b */
        {0x7f3b7b56, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000001, 0, 0, 0},  /* ch_01.4a */
        {0x12a7a8ba, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000002, 0, 0, 0},  /* ch_13.9b */
        {0x6c1afb9a, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000003, 0, 0, 0},  /* ch_05.9a */
        {0x9cb6e6bc, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000004, 0, 0, 0},  /* ch_24.5e */
        {0xfe490846, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000005, 0, 0, 0},  /* ch_17.5c */
        {0x6e5c8cb6, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000006, 0, 0, 0},  /* ch_38.8h */
        {0x317d27b0, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000007, 0, 0, 0},  /* ch_32.8f */
        {0xe8251a9b, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100000, 0, 0, 0},  /* ch_10.5b */
        {0x7c8c88fb, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100001, 0, 0, 0},  /* ch_02.5a */
        {0x4012ec4b, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100002, 0, 0, 0},  /* ch_14.10b */
        {0x81884b2b, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100003, 0, 0, 0},  /* ch_06.10a */
        {0x1dfcbac5, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100004, 0, 0, 0},  /* ch_25.7e */
        {0x516a34d1, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100005, 0, 0, 0},  /* ch_18.7c */
        {0x872fb2a4, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100006, 0, 0, 0},  /* ch_39.9h */
        {0x30dc5ded, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100007, 0, 0, 0},  /* ch_33.9f */
        {0x4d4255b7, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ch_23.13b */
        {0xf909e8de, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ch_30.12c */
        {0xfc158cf7, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* ch_31.13c */
    }, MAPPER_CK22B, 10, {0xFF, 0xDC, 0x9F}, CPS1_NONE, CPS1_NONE, "mtwins", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_14},
    /* MAME msword (cps1_10MHz), CPS_B_13 mapper_MS24B */
    {"msword", "Magic Sword: Heroic Fantasy (World 900725)", CPS1_PLAIN, {1024 * K, 2048 * K, 64 * K, 256 * K}, CPSB_13, 12, {
        {0x03fc8dbc, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* mse_30.11f */
        {0xd5bf66cd, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* mse_35.11h */
        {0x30332bcf, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* mse_31.12f */
        {0x8f7d6ce9, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* mse_36.12h */
        {0x2475ddfc, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* ms-32m.8h */
        {0xc00fe7e2, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* ms-5m.7a */
        {0x4ccacac5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 0},  /* ms-7m.9a */
        {0x0d2bbe00, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* ms-1m.3a */
        {0x3a1a5bf4, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* ms-3m.5a */
        {0x57b29519, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* ms_09.12b */
        {0xfb64e90d, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* ms_18.11c */
        {0x74f892b9, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 0},  /* ms_19.12c */
    }, MAPPER_MS24B, 10, {0xFF, 0xBC, 0x9F}, CPS1_NONE, CPS1_NONE, NULL, 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_15},
    /* MAME mswordr1 (cps1_10MHz), CPS_B_13 mapper_MS24B */
    {"mswordr1", "Magic Sword: Heroic Fantasy (World 900623)", CPS1_PLAIN, {1024 * K, 2048 * K, 64 * K, 256 * K}, CPSB_13, 12, {
        {0x21c1f078, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* ms_30.11f */
        {0xa540a73a, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* ms_35.11h */
        {0xd7e762b5, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* ms_31.12f */
        {0x66f2dcdb, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* ms_36.12h */
        {0x2475ddfc, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 1},  /* ms-32m.8h */
        {0xc00fe7e2, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* ms-5m.7a */
        {0x4ccacac5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* ms-7m.9a */
        {0x0d2bbe00, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* ms-1m.3a */
        {0x3a1a5bf4, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* ms-3m.5a */
        {0x57b29519, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ms_09.12b */
        {0xfb64e90d, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ms_18.11c */
        {0x74f892b9, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* ms_19.12c */
    }, MAPPER_MS24B, 10, {0xFF, 0xBC, 0x9F}, CPS1_NONE, CPS1_NONE, "msword", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_15},
    /* MAME mswordu (cps1_10MHz), CPS_B_13 mapper_MS24B */
    {"mswordu", "Magic Sword: Heroic Fantasy (USA 900725)", CPS1_PLAIN, {1024 * K, 2048 * K, 64 * K, 256 * K}, CPSB_13, 12, {
        {0xd963c816, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* msu_30.11f */
        {0x72f179b3, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* msu_35.11h */
        {0x20cd7904, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* msu_31.12f */
        {0xbf88c080, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* msu_36.12h */
        {0x2475ddfc, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 1},  /* ms-32m.8h */
        {0xc00fe7e2, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* ms-5m.7a */
        {0x4ccacac5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* ms-7m.9a */
        {0x0d2bbe00, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* ms-1m.3a */
        {0x3a1a5bf4, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* ms-3m.5a */
        {0x57b29519, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ms_09.12b */
        {0xfb64e90d, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ms_18.11c */
        {0x74f892b9, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* ms_19.12c */
    }, MAPPER_MS24B, 10, {0xFF, 0xBC, 0x9F}, CPS1_NONE, CPS1_NONE, "msword", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_15},
    /* MAME mswordj (cps1_10MHz), CPS_B_13 mapper_MS22B */
    {"mswordj", "Magic Sword: Heroic Fantasy (Japan 900623)", CPS1_PLAIN, {1024 * K, 2048 * K, 64 * K, 256 * K}, CPSB_13, 27, {
        {0x04f0ef50, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* msj_36.12f */
        {0x9fcbb9cd, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* msj_42.12h */
        {0x6c060d70, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* msj_37.13f */
        {0xaec77787, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* msj_43.13h */
        {0x0e59a62d, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* ms_34.10f */
        {0xbabade3a, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* ms_40.10h */
        {0x03da99d1, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* ms_35.11f */
        {0xfadf99ea, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* ms_41.11h */
        {0x4adee6f6, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000000, 0, 0, 0},  /* ms_09.4b */
        {0xf7ab1b88, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000001, 0, 0, 0},  /* ms_01.4a */
        {0xe01adc4b, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000002, 0, 0, 0},  /* ms_13.9b */
        {0xf62c2369, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000003, 0, 0, 0},  /* ms_05.9a */
        {0xbe64a3a1, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000004, 0, 0, 0},  /* ms_24.5e */
        {0x0bc1665f, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000005, 0, 0, 0},  /* ms_17.5c */
        {0x904a2ed5, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000006, 0, 0, 0},  /* ms_38.8h */
        {0x3d89c530, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000007, 0, 0, 0},  /* ms_32.8f */
        {0xf02c0718, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100000, 0, 0, 0},  /* ms_10.5b */
        {0xd071a405, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100001, 0, 0, 0},  /* ms_02.5a */
        {0xdfb2e4df, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100002, 0, 0, 0},  /* ms_14.10b */
        {0xd3ce2a91, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100003, 0, 0, 0},  /* ms_06.10a */
        {0x0f199d56, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100004, 0, 0, 0},  /* ms_25.7e */
        {0x1ba76df2, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100005, 0, 0, 0},  /* ms_18.7c */
        {0x01efce86, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100006, 0, 0, 0},  /* ms_39.9h */
        {0xce25defc, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100007, 0, 0, 0},  /* ms_33.9f */
        {0x57b29519, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ms_23.13b */
        {0xfb64e90d, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ms_30.12c */
        {0x74f892b9, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* ms_31.13c */
    }, MAPPER_MS22B, 10, {0xFF, 0xBC, 0x9F}, CPS1_NONE, CPS1_NONE, "msword", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_15},
    /* MAME cawing (cps1_10MHz), CPS_B_16 mapper_CA24B */
    {"cawing", "Carrier Air Wing (World 901012)", CPS1_PLAIN, {1024 * K, 2048 * K, 64 * K, 256 * K}, CPSB_16, 12, {
        {0x91fceacd, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* cae_30a.11f */
        {0x3ef03083, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* cae_35a.11h */
        {0xe5b75caf, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* cae_31a.12f */
        {0xc73fd713, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* cae_36a.12h */
        {0x0c4837d4, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* ca-32m.8h */
        {0x66d4cc37, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* ca-5m.7a */
        {0xb6f896f2, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 0},  /* ca-7m.9a */
        {0x4d0620fd, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* ca-1m.3a */
        {0x0b0341c3, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* ca-3m.5a */
        {0x96fe7485, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* ca_9.12b */
        {0x4a613a2c, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* ca_18.11c */
        {0x74584493, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 0},  /* ca_19.12c */
    }, MAPPER_CA24B, 10, {0xFF, 0xFC, 0x9F}, CPS1_NONE, CPS1_NONE, NULL, 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_16},
    /* MAME cawingr1 (cps1_10MHz), CPS_B_16 mapper_CA24B */
    {"cawingr1", "Carrier Air Wing (World 901009)", CPS1_PLAIN, {1024 * K, 2048 * K, 64 * K, 256 * K}, CPSB_16, 12, {
        {0x23305cd5, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* cae_30.11f */
        {0x69419113, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* cae_35.11h */
        {0x9008dfb3, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* cae_31.12f */
        {0x4dbf6f8e, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* cae_36.12h */
        {0x0c4837d4, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 1},  /* ca-32m.8h */
        {0x66d4cc37, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* ca-5m.7a */
        {0xb6f896f2, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* ca-7m.9a */
        {0x4d0620fd, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* ca-1m.3a */
        {0x0b0341c3, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* ca-3m.5a */
        {0x96fe7485, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* cae_09.12b */
        {0x4a613a2c, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* cae_18.11c */
        {0x74584493, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* cae_19.12c */
    }, MAPPER_CA24B, 10, {0xFF, 0xFC, 0x9F}, CPS1_NONE, CPS1_NONE, "cawing", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_16},
    /* MAME cawingu (cps1_10MHz), CPS_B_05 mapper_CA22B */
    {"cawingu", "Carrier Air Wing (USA 901130)", CPS1_PLAIN, {1024 * K, 2048 * K, 64 * K, 256 * K}, CPSB_05, 27, {
        {0xc2574c0c, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* cau_36.12f */
        {0xd89e00be, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* cau_42.12h */
        {0x8e6d4f8a, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* cau_37.13f */
        {0xece07955, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* cau_43.13h */
        {0x5fda906e, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* cau_34.10f */
        {0x736c1835, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* cau_40.10h */
        {0x74c2ddf0, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* cau_35.11f */
        {0x2a44bfe5, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* cau_41.11h */
        {0xd4b17c3a, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000000, 0, 0, 0},  /* cau_09.4b */
        {0x34c3094e, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000001, 0, 0, 0},  /* cau_01.4a */
        {0x9d5c7911, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000002, 0, 0, 0},  /* cau_13.9b */
        {0xf042cc7b, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000003, 0, 0, 0},  /* cau_05.9a */
        {0x0eac450f, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000004, 0, 0, 0},  /* cau_24.5e */
        {0x4fab0d0c, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000005, 0, 0, 0},  /* cau_17.5c */
        {0xcb96ed24, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000006, 0, 0, 0},  /* cau_38.8h */
        {0x433a0859, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000007, 0, 0, 0},  /* cau_32.8f */
        {0x4af10ef2, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100000, 0, 0, 0},  /* cau_10.5b */
        {0x3e1f5b34, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100001, 0, 0, 0},  /* cau_02.5a */
        {0x2bef78c4, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100002, 0, 0, 0},  /* cau_14.10b */
        {0x3777ede1, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100003, 0, 0, 0},  /* cau_06.10a */
        {0x859ee531, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100004, 0, 0, 0},  /* cau_25.7e */
        {0x4c52edf1, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100005, 0, 0, 0},  /* cau_18.7c */
        {0x147be975, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100006, 0, 0, 0},  /* cau_39.9h */
        {0x8560c130, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100007, 0, 0, 0},  /* cau_33.9f */
        {0x96fe7485, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* cau_23.13b */
        {0x4a613a2c, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* cau_30.12c */
        {0x74584493, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* cau_31.13c */
    }, MAPPER_CA22B, 10, {0xFF, 0xFC, 0x9F}, CPS1_NONE, CPS1_NONE, "cawing", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_16},
    /* MAME cawingur1 (cps1_10MHz), CPS_B_16 mapper_CA24B */
    {"cawingur1", "Carrier Air Wing (USA 901012)", CPS1_PLAIN, {1024 * K, 2048 * K, 64 * K, 256 * K}, CPSB_16, 12, {
        {0x91fceacd, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 1},  /* cau_30a.11f */
        {0xf090d9b2, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* cau_35a.11h */
        {0xe5b75caf, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 1},  /* cau_31a.12f */
        {0xc73fd713, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 1},  /* cau_36a.12h */
        {0x0c4837d4, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 1},  /* ca-32m.8h */
        {0x66d4cc37, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* ca-5m.7a */
        {0xb6f896f2, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* ca-7m.9a */
        {0x4d0620fd, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* ca-1m.3a */
        {0x0b0341c3, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* ca-3m.5a */
        {0x96fe7485, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* cau_09.12b */
        {0x4a613a2c, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* cau_18.11c */
        {0x74584493, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* cau_19.12c */
    }, MAPPER_CA24B, 10, {0xFF, 0xFC, 0x9F}, CPS1_NONE, CPS1_NONE, "cawing", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_16},
    /* MAME cawingj (cps1_10MHz), CPS_B_16 mapper_CA22B */
    {"cawingj", "U.S. Navy (Japan 901012)", CPS1_PLAIN, {1024 * K, 2048 * K, 64 * K, 256 * K}, CPSB_16, 27, {
        {0x91fceacd, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 1},  /* caj_36a.12f */
        {0x039f8362, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* caj_42a.12h */
        {0xe5b75caf, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 1},  /* caj_37a.13f */
        {0xc73fd713, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 1},  /* caj_43a.13h */
        {0x51ea57f4, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* caj_34.10f */
        {0x2ab71ae1, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* caj_40.10h */
        {0x01d71973, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* caj_35.11f */
        {0x3a43b538, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* caj_41.11h */
        {0x41b0f9a6, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000000, 0, 0, 0},  /* caj_09.4b */
        {0x1002d0b8, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000001, 0, 0, 0},  /* caj_01.4a */
        {0x6f3948b2, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000002, 0, 0, 0},  /* caj_13.9b */
        {0x207373d7, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000003, 0, 0, 0},  /* caj_05.9a */
        {0xe356aad7, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000004, 0, 0, 0},  /* caj_24.5e */
        {0x540f2fd8, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000005, 0, 0, 0},  /* caj_17.5c */
        {0x2464d4ab, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000006, 0, 0, 0},  /* caj_38.8h */
        {0x9b5836b3, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000007, 0, 0, 0},  /* caj_32.8f */
        {0xbf8a5f52, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100000, 0, 0, 0},  /* caj_10.5b */
        {0x125b018d, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100001, 0, 0, 0},  /* caj_02.5a */
        {0x8458e7d7, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100002, 0, 0, 0},  /* caj_14.10b */
        {0xcf80e164, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100003, 0, 0, 0},  /* caj_06.10a */
        {0xcdd0204d, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100004, 0, 0, 0},  /* caj_25.7e */
        {0x29c1d4b1, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100005, 0, 0, 0},  /* caj_18.7c */
        {0xeea23b67, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100006, 0, 0, 0},  /* caj_39.9h */
        {0xdde3891f, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100007, 0, 0, 0},  /* caj_33.9f */
        {0x96fe7485, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* caj_23.13b */
        {0x4a613a2c, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* caj_30.12c */
        {0x74584493, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* caj_31.13c */
    }, MAPPER_CA22B, 10, {0xFF, 0xFC, 0x9F}, CPS1_NONE, CPS1_NONE, "cawing", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_16},
    /* MAME cawingjr (cps1_12MHz), CPS_B_21_DEF mapper_ARA63B */
    {"cawingjr", "U.S. Navy (Japan Resale Ver. 901130)", CPS1_PLAIN, {1024 * K, 2048 * K, 128 * K, 256 * K}, CPSB_21_DEF, 9, {
        {0xbbe45b1e, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* usnj_23.8f */
        {0x54872f9f, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* usnj_22.7f */
        {0xc08ffb8b, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* usn_01.3a */
        {0x37b1b27a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 0},  /* usn_02.4a */
        {0x9f89a540, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* usn_03.5a */
        {0x1f31f1d0, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* usn_04.6a */
        {0x0eb8a1d4, 128 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* usn_09.12f */
        {0x4a613a2c, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* usn_18.11c */
        {0x74584493, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* usn_19.12c */
    }, MAPPER_ARA63B, 12, {0xFF, 0xFC, 0x9F}, CPS1_NONE, CPS1_NONE, "cawing", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_16},
    /* MAME nemo (cps1_10MHz), CPS_B_15 mapper_NM24B */
    {"nemo", "Nemo (World 901130)", CPS1_PLAIN, {1024 * K, 2048 * K, 64 * K, 256 * K}, CPSB_15, 12, {
        {0xd2c03e56, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* nme_30a.11f */
        {0x5fd31661, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* nme_35a.11h */
        {0xb2bd4f6f, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* nme_31a.12f */
        {0xee9450e3, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* nme_36a.12h */
        {0xd6d1add3, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* nm-32m.8h */
        {0x487b8747, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* nm-5m.7a */
        {0x203dc8c6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 0},  /* nm-7m.9a */
        {0x9e878024, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* nm-1m.3a */
        {0xbb01e6b6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* nm-3m.5a */
        {0x0f4b0581, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* nme_09.12b */
        {0xbab333d4, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* nme_18.11c */
        {0x2650a0a8, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 0},  /* nme_19.12c */
    }, MAPPER_NM24B, 10, {0xFF, 0xFC, 0x9F}, CPS1_NONE, CPS1_NONE, NULL, 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_17},
    /* MAME nemor1 (cps1_10MHz), CPS_B_15 mapper_NM24B */
    {"nemor1", "Nemo (World 901109)", CPS1_PLAIN, {1024 * K, 2048 * K, 64 * K, 256 * K}, CPSB_15, 12, {
        {0x71b333db, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* nme_30.11f */
        {0xd153bc18, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* nme_35.11h */
        {0x7e83dbd2, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* nme_31.12f */
        {0x6aeeec81, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* nme_36.12h */
        {0xd6d1add3, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 1},  /* nm-32m.8h */
        {0x487b8747, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* nm-5m.7a */
        {0x203dc8c6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* nm-7m.9a */
        {0x9e878024, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* nm-1m.3a */
        {0xbb01e6b6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* nm-3m.5a */
        {0x0f4b0581, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* nme_09.12b */
        {0xbab333d4, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* nme_18.11c */
        {0x2650a0a8, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* nme_19.12c */
    }, MAPPER_NM24B, 10, {0xFF, 0xFC, 0x9F}, CPS1_NONE, CPS1_NONE, "nemo", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_17},
    /* MAME nemoj (cps1_10MHz), CPS_B_15 mapper_NM24B */
    {"nemoj", "Nemo (Japan 901120, 88622B-3 ROM board)", CPS1_PLAIN, {1024 * K, 2048 * K, 64 * K, 256 * K}, CPSB_15, 27, {
        {0xdaeceabb, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* nmj_36a.12f */
        {0x55024740, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* nmj_42a.12h */
        {0x619068b6, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* nmj_37a.13f */
        {0xa948a53b, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* nmj_43a.13h */
        {0x5737feed, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* nmj_34.10f */
        {0x8a4099f3, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* nmj_40.10h */
        {0xbd11a7f8, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* nmj_35.11f */
        {0x6309603d, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* nmj_41.11h */
        {0x9d60d286, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000000, 0, 0, 0},  /* nmj_09.4b */
        {0x8a83f7c4, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000001, 0, 0, 0},  /* nmj_01.4a */
        {0xa4909fe0, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000002, 0, 0, 0},  /* nmj_13.9b */
        {0x16db1e61, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000003, 0, 0, 0},  /* nmj_05.9a */
        {0x3312c648, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000004, 0, 0, 0},  /* nmj_24.5e */
        {0xccfc50e2, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000005, 0, 0, 0},  /* nmj_17.5c */
        {0xae98a997, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000006, 0, 0, 0},  /* nmj_38.8h */
        {0xb3704dde, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000007, 0, 0, 0},  /* nmj_32.8f */
        {0x33c1388c, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100000, 0, 0, 0},  /* nmj_10.5b */
        {0x84c69469, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100001, 0, 0, 0},  /* nmj_02.5a */
        {0x66612270, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100002, 0, 0, 0},  /* nmj_14.10b */
        {0x8b9bcf95, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100003, 0, 0, 0},  /* nmj_06.10a */
        {0xacfc84d2, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100004, 0, 0, 0},  /* nmj_25.7e */
        {0x4347deed, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100005, 0, 0, 0},  /* nmj_18.7c */
        {0x6a274ecd, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100006, 0, 0, 0},  /* nmj_39.9h */
        {0xc469dc74, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100007, 0, 0, 0},  /* nmj_33.9f */
        {0x8d3c5a42, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* nmj_23.13b */
        {0xbab333d4, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* nmj_30.12c */
        {0x2650a0a8, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* nmj_31.13c */
    }, MAPPER_NM24B, 10, {0xFF, 0xFC, 0x9F}, CPS1_NONE, CPS1_NONE, "nemo", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_17},
    /* MAME nemoja (cps1_10MHz), CPS_B_15 mapper_NM24B */
    {"nemoja", "Nemo (Japan 901120, 89625B-1 ROM board)", CPS1_PLAIN, {1024 * K, 2048 * K, 64 * K, 256 * K}, CPSB_15, 27, {
        {0xdaeceabb, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* nmj_36a.12f */
        {0x55024740, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* nmj_42a.12h */
        {0x619068b6, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* nmj_37a.13f */
        {0xa948a53b, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* nmj_43a.13h */
        {0x5737feed, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* nm_34.10f */
        {0x8a4099f3, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* nm_40.10h */
        {0xbd11a7f8, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* nm_35.11f */
        {0x6309603d, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* nm_41.11h */
        {0x9d60d286, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000000, 0, 0, 0},  /* nm_09.4b */
        {0x8a83f7c4, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000001, 0, 0, 0},  /* nm_01.4a */
        {0xa4909fe0, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000002, 0, 0, 0},  /* nm_13.9b */
        {0x16db1e61, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000003, 0, 0, 0},  /* nm_05.9a */
        {0x3312c648, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000004, 0, 0, 0},  /* nm_24.5e */
        {0xccfc50e2, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000005, 0, 0, 0},  /* nm_17.5c */
        {0xae98a997, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000006, 0, 0, 0},  /* nm_38.8h */
        {0xb3704dde, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000007, 0, 0, 0},  /* nm_32.8f */
        {0x33c1388c, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100000, 0, 0, 0},  /* nm_10.5b */
        {0x84c69469, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100001, 0, 0, 0},  /* nm_02.5a */
        {0x66612270, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100002, 0, 0, 0},  /* nm_14.10b */
        {0x8b9bcf95, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100003, 0, 0, 0},  /* nm_06.10a */
        {0xacfc84d2, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100004, 0, 0, 0},  /* nm_25.7e */
        {0x4347deed, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100005, 0, 0, 0},  /* nm_18.7c */
        {0x6a274ecd, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100006, 0, 0, 0},  /* nm_39.9h */
        {0xc469dc74, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100007, 0, 0, 0},  /* nm_33.9f */
        {0x8d3c5a42, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* nm_23.13b */
        {0xbab333d4, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* nm_30.12c */
        {0x2650a0a8, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* nm_31.13c */
    }, MAPPER_NM24B, 10, {0xFF, 0xFC, 0x9F}, CPS1_NONE, CPS1_NONE, "nemo", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_17},
    /* MAME sf2 (cps1_10MHz), CPS_B_11 mapper_STF29 */
    {"sf2", "Street Fighter II: The World Warrior (World 910522)", CPS1_PLAIN, {1024 * K, 6144 * K, 64 * K, 256 * K}, CPSB_11, 23, {
        {0xfe39ee33, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* sf2e_30g.11e */
        {0xfb92cd74, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* sf2e_37g.11f */
        {0x69a0a301, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* sf2e_31g.12e */
        {0x5e22db70, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* sf2e_38g.12f */
        {0x8bf9f1e5, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* sf2e_28g.9e */
        {0x626ef934, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* sf2e_35g.9f */
        {0xbb4af315, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* sf2_29b.10e */
        {0xc02a13eb, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* sf2_36b.10f */
        {0x22c9cc8e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* sf2-5m.4a */
        {0x57213be8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 0},  /* sf2-7m.6a */
        {0xba529b4f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* sf2-1m.3a */
        {0x4b1b33a8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* sf2-3m.5a */
        {0x2c7e2229, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 0},  /* sf2-6m.4c */
        {0xb5548f17, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 0},  /* sf2-8m.6c */
        {0x14b84312, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 0},  /* sf2-2m.3c */
        {0x5e9cd89a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 0},  /* sf2-4m.5c */
        {0x994bfa58, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 0},  /* sf2-13m.4d */
        {0x3e66ad9d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 0},  /* sf2-15m.6d */
        {0xc1befaa8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 0},  /* sf2-9m.3d */
        {0x0627c831, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 0},  /* sf2-11m.5d */
        {0xa4823a1b, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* sf2_9.12a */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* sf2_18.11c */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 0},  /* sf2_19.12c */
    }, MAPPER_STF29, 10, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, NULL, 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_18},
    /* MAME sf2ea (cps1_10MHz), CPS_B_17 mapper_STF29 */
    {"sf2ea", "Street Fighter II: The World Warrior (World 910204)", CPS1_PLAIN, {1024 * K, 6144 * K, 64 * K, 256 * K}, CPSB_17, 23, {
        {0xbc02c14c, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* sf2e_30a.11e */
        {0x1c1266b3, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* sf2e_37a.11f */
        {0x8b8221e6, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* sf2e_31a.12e */
        {0x2d42d82a, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* sf2e_38a.12f */
        {0x852e10ec, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* sf2_28a.9e */
        {0x3b075de1, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* sf2_35a.9f */
        {0xfdd0b5c1, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* sf2_29.10e */
        {0xdb66b127, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* sf2_36.10f */
        {0x22c9cc8e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* sf2-5m.4a */
        {0x57213be8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* sf2-7m.6a */
        {0xba529b4f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* sf2-1m.3a */
        {0x4b1b33a8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* sf2-3m.5a */
        {0x2c7e2229, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* sf2-6m.4c */
        {0xb5548f17, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* sf2-8m.6c */
        {0x14b84312, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* sf2-2m.3c */
        {0x5e9cd89a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* sf2-4m.5c */
        {0x994bfa58, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* sf2-13m.4d */
        {0x3e66ad9d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* sf2-15m.6d */
        {0xc1befaa8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* sf2-9m.3d */
        {0x0627c831, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* sf2-11m.5d */
        {0xa4823a1b, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_9.12a */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_18.11c */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* sf2_19.12c */
    }, MAPPER_STF29, 10, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_18},
    /* MAME sf2eb (cps1_10MHz), CPS_B_17 mapper_STF29 */
    {"sf2eb", "Street Fighter II: The World Warrior (World 910214)", CPS1_PLAIN, {1024 * K, 6144 * K, 64 * K, 256 * K}, CPSB_17, 23, {
        {0x57bd7051, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* sf2e_30b.11e */
        {0x62691cdd, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* sf2e_37b.11f */
        {0xa673143d, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* sf2e_31b.12e */
        {0x4c2ccef7, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* sf2e_38b.12f */
        {0x4009955e, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* sf2_28b.9e */
        {0x8c1f3994, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* sf2_35b.9f */
        {0xbb4af315, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 1},  /* sf2_29b.10e */
        {0xc02a13eb, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 1},  /* sf2_36b.10f */
        {0x22c9cc8e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* sf2-5m.4a */
        {0x57213be8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* sf2-7m.6a */
        {0xba529b4f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* sf2-1m.3a */
        {0x4b1b33a8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* sf2-3m.5a */
        {0x2c7e2229, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* sf2-6m.4c */
        {0xb5548f17, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* sf2-8m.6c */
        {0x14b84312, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* sf2-2m.3c */
        {0x5e9cd89a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* sf2-4m.5c */
        {0x994bfa58, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* sf2-13m.4d */
        {0x3e66ad9d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* sf2-15m.6d */
        {0xc1befaa8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* sf2-9m.3d */
        {0x0627c831, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* sf2-11m.5d */
        {0xa4823a1b, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_9.12a */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_18.11c */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* sf2_19.12c */
    }, MAPPER_STF29, 10, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_18},
    /* MAME sf2ed (cps1_10MHz), CPS_B_05 mapper_STF29 */
    {"sf2ed", "Street Fighter II: The World Warrior (World 910318)", CPS1_PLAIN, {1024 * K, 6144 * K, 64 * K, 256 * K}, CPSB_05, 23, {
        {0x4bb2657c, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* sf2e_30d.11e */
        {0x102f4561, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* sf2e_37d.11f */
        {0xd57b67d7, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* sf2e_31d.12e */
        {0x9c8916ef, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* sf2e_38d.12f */
        {0x175819d1, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* sf2e_28d.9e */
        {0x82060da4, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* sf2e_35d.9f */
        {0xbb4af315, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 1},  /* sf2_29b.10e */
        {0xc02a13eb, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 1},  /* sf2_36b.10f */
        {0x22c9cc8e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* sf2-5m.4a */
        {0x57213be8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* sf2-7m.6a */
        {0xba529b4f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* sf2-1m.3a */
        {0x4b1b33a8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* sf2-3m.5a */
        {0x2c7e2229, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* sf2-6m.4c */
        {0xb5548f17, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* sf2-8m.6c */
        {0x14b84312, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* sf2-2m.3c */
        {0x5e9cd89a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* sf2-4m.5c */
        {0x994bfa58, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* sf2-13m.4d */
        {0x3e66ad9d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* sf2-15m.6d */
        {0xc1befaa8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* sf2-9m.3d */
        {0x0627c831, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* sf2-11m.5d */
        {0xa4823a1b, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_9.12a */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_18.11c */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* sf2_19.12c */
    }, MAPPER_STF29, 10, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_18},
    /* MAME sf2ee (cps1_10MHz), CPS_B_18 mapper_STF29 */
    {"sf2ee", "Street Fighter II: The World Warrior (World 910228)", CPS1_PLAIN, {1024 * K, 6144 * K, 64 * K, 256 * K}, CPSB_18, 23, {
        {0xf37cd088, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* sf2e_30e.11e */
        {0xc39468e6, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* sf2e_37e.11f */
        {0x7c4771b4, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* sf2e_31e.12e */
        {0xa4bd0cd9, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* sf2e_38e.12f */
        {0xe3b95625, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* sf2e_28e.9e */
        {0x3648769a, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* sf2e_35e.9f */
        {0xbb4af315, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 1},  /* sf2_29b.10e */
        {0xc02a13eb, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 1},  /* sf2_36b.10f */
        {0x22c9cc8e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* sf2-5m.4a */
        {0x57213be8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* sf2-7m.6a */
        {0xba529b4f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* sf2-1m.3a */
        {0x4b1b33a8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* sf2-3m.5a */
        {0x2c7e2229, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* sf2-6m.4c */
        {0xb5548f17, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* sf2-8m.6c */
        {0x14b84312, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* sf2-2m.3c */
        {0x5e9cd89a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* sf2-4m.5c */
        {0x994bfa58, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* sf2-13m.4d */
        {0x3e66ad9d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* sf2-15m.6d */
        {0xc1befaa8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* sf2-9m.3d */
        {0x0627c831, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* sf2-11m.5d */
        {0xa4823a1b, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_9.12a */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_18.11c */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* sf2_19.12c */
    }, MAPPER_STF29, 10, {0xFF, 0xFC, 0x9F}, 0x3C, CPS1_NONE, "sf2", 0, -1, CPS1_EXTRA_KICKS, 0, 1, CPS1_INIT_NONE, 0, 0, DIPS_18},
    /* MAME sf2ef (cps1_10MHz), CPS_B_15 mapper_STF29 */
    {"sf2ef", "Street Fighter II: The World Warrior (World 910411)", CPS1_PLAIN, {1024 * K, 6144 * K, 64 * K, 256 * K}, CPSB_15, 23, {
        {0xfe39ee33, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 1},  /* sf2e_30f.11e */
        {0xb58a741b, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* sf2e_37f.11f */
        {0x69a0a301, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 1},  /* sf2e_31f.12e */
        {0x1510e4e2, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* sf2e_38f.12f */
        {0xacd8175b, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* sf2e_28f.9e */
        {0xc0a80bd1, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* sf2e_35f.9f */
        {0xbb4af315, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 1},  /* sf2_29b.10e */
        {0xc02a13eb, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 1},  /* sf2_36b.10f */
        {0x22c9cc8e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* sf2-5m.4a */
        {0x57213be8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* sf2-7m.6a */
        {0xba529b4f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* sf2-1m.3a */
        {0x4b1b33a8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* sf2-3m.5a */
        {0x2c7e2229, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* sf2-6m.4c */
        {0xb5548f17, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* sf2-8m.6c */
        {0x14b84312, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* sf2-2m.3c */
        {0x5e9cd89a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* sf2-4m.5c */
        {0x994bfa58, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* sf2-13m.4d */
        {0x3e66ad9d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* sf2-15m.6d */
        {0xc1befaa8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* sf2-9m.3d */
        {0x0627c831, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* sf2-11m.5d */
        {0xa4823a1b, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_9.12a */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_18.11c */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* sf2_19.12c */
    }, MAPPER_STF29, 10, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_18},
    /* MAME sf2em (cps1_10MHz), CPS_B_17 mapper_STF29 */
    {"sf2em", "Street Fighter II: The World Warrior (World 910129)", CPS1_PLAIN, {1024 * K, 6144 * K, 64 * K, 256 * K}, CPSB_17, 23, {
        {0x997bdac4, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* sf2e_30.11e */
        {0xf11b3d64, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* sf2e_37.11f */
        {0x53e54744, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* sf2e_31.12e */
        {0x5ff4dc81, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* sf2e_38.12f */
        {0x55d88c35, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* sf2_28.9e */
        {0x4b964478, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* sf2_35.9f */
        {0xfdd0b5c1, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* sf2_29.10e */
        {0xdb66b127, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* sf2_36.10f */
        {0x22c9cc8e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* sf2-5m.4a */
        {0x57213be8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* sf2-7m.6a */
        {0xba529b4f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* sf2-1m.3a */
        {0x4b1b33a8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* sf2-3m.5a */
        {0x2c7e2229, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* sf2-6m.4c */
        {0xb5548f17, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* sf2-8m.6c */
        {0x14b84312, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* sf2-2m.3c */
        {0x5e9cd89a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* sf2-4m.5c */
        {0x994bfa58, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* sf2-13m.4d */
        {0x3e66ad9d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* sf2-15m.6d */
        {0xc1befaa8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* sf2-9m.3d */
        {0x0627c831, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* sf2-11m.5d */
        {0xa4823a1b, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_9.12a */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_18.11c */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* sf2_19.12c */
    }, MAPPER_STF29, 10, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_18},
    /* MAME sf2en (cps1_10MHz), CPS_B_17 mapper_STF29 */
    {"sf2en", "Street Fighter II: The World Warrior (World 910204, conversion)", CPS1_PLAIN, {1024 * K, 6144 * K, 64 * K, 256 * K}, CPSB_17, 35, {
        {0xbc02c14c, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* epr-b-05.12f */
        {0x1c1266b3, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* epr-b-09.12h */
        {0x8b8221e6, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* epr-b-06.13f */
        {0x2d42d82a, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* epr-b-10.13h */
        {0x852e10ec, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* epr-b-03.10f */
        {0x3b075de1, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* epr-b-07.10h */
        {0xfdd0b5c1, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* epr-b-04.11f */
        {0xdb66b127, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* epr-b-08.11h */
        {0x88f3485a, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000000, 0, 0, 0},  /* epr-b-18.5e */
        {0x63d63e0c, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000001, 0, 0, 0},  /* epr-b-13.5c */
        {0x25ae23bc, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000002, 0, 0, 0},  /* epr-b-24.8h */
        {0xe5819676, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000003, 0, 0, 0},  /* epr-b-23.8f */
        {0x84afb959, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000004, 0, 0, 0},  /* epr-b-07.4b */
        {0xab21635d, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000005, 0, 0, 0},  /* epr-b-01.4a */
        {0x2ce56f9f, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000006, 0, 0, 0},  /* epr-b-10.9b */
        {0x0ad7fb2b, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000007, 0, 0, 0},  /* epr-b-04.9a */
        {0x031525cc, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200000, 0, 0, 0},  /* epr-b-19.8e */
        {0xc97046a5, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200001, 0, 0, 0},  /* epr-b-14.8c */
        {0xacbbdb09, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200002, 0, 0, 0},  /* epr-b-21.10e */
        {0xfa6f32d9, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200003, 0, 0, 0},  /* epr-b-16.10c */
        {0x14756473, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200004, 0, 0, 0},  /* epr-b-08.7b */
        {0xee3d878a, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200005, 0, 0, 0},  /* epr-b-02.7a */
        {0xdbbfd400, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200006, 0, 0, 0},  /* epr-b-11.11b */
        {0x37635e97, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200007, 0, 0, 0},  /* epr-b-05.11a */
        {0x27cae573, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400000, 0, 0, 0},  /* epr-b-20.9e */
        {0x14e46ab1, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400001, 0, 0, 0},  /* epr-b-15.9c */
        {0xf241f0c7, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400002, 0, 0, 0},  /* epr-b-22.11e */
        {0xf187086b, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400003, 0, 0, 0},  /* epr-b-17.11c */
        {0x4894aa8f, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400004, 0, 0, 0},  /* epr-b-09.8b */
        {0xe8877e9d, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400005, 0, 0, 0},  /* epr-b-03.8a */
        {0xc9d4ed76, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400006, 0, 0, 0},  /* epr-b-12.12b */
        {0x67dcc295, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400007, 0, 0, 0},  /* epr-b-06.12a */
        {0xa4823a1b, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* 27c512.13b */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* epr-b-01.12c */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* epr-b-02.13c */
    }, MAPPER_STF29, 10, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_18},
    /* MAME sf2ua (cps1_10MHz), CPS_B_17 mapper_STF29 */
    {"sf2ua", "Street Fighter II: The World Warrior (USA 910206)", CPS1_PLAIN, {1024 * K, 6144 * K, 64 * K, 256 * K}, CPSB_17, 23, {
        {0x08beb861, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* sf2u_30a.11e */
        {0xb7638d69, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* sf2u_37a.11f */
        {0x0d5394e0, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* sf2u_31a.12e */
        {0x42d6a79e, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* sf2u_38a.12f */
        {0x387a175c, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* sf2u_28a.9e */
        {0xa1a5adcc, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* sf2u_35a.9f */
        {0xbb4af315, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 1},  /* sf2_29b.10e */
        {0xc02a13eb, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 1},  /* sf2_36b.10f */
        {0x22c9cc8e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* sf2-5m.4a */
        {0x57213be8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* sf2-7m.6a */
        {0xba529b4f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* sf2-1m.3a */
        {0x4b1b33a8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* sf2-3m.5a */
        {0x2c7e2229, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* sf2-6m.4c */
        {0xb5548f17, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* sf2-8m.6c */
        {0x14b84312, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* sf2-2m.3c */
        {0x5e9cd89a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* sf2-4m.5c */
        {0x994bfa58, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* sf2-13m.4d */
        {0x3e66ad9d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* sf2-15m.6d */
        {0xc1befaa8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* sf2-9m.3d */
        {0x0627c831, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* sf2-11m.5d */
        {0xa4823a1b, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_9.12a */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_18.11c */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* sf2_19.12c */
    }, MAPPER_STF29, 10, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_18},
    /* MAME sf2ub (cps1_10MHz), CPS_B_17 mapper_STF29 */
    {"sf2ub", "Street Fighter II: The World Warrior (USA 910214)", CPS1_PLAIN, {1024 * K, 6144 * K, 64 * K, 256 * K}, CPSB_17, 23, {
        {0x57bd7051, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* sf2u_30b.11e */
        {0x4a54d479, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* sf2u_37b.11f */
        {0xa673143d, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* sf2u_31b.12e */
        {0x4c2ccef7, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* sf2u_38b.12f */
        {0x4009955e, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* sf2u_28b.9e */
        {0x8c1f3994, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* sf2u_35b.9f */
        {0xbb4af315, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 1},  /* sf2_29b.10e */
        {0xc02a13eb, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 1},  /* sf2_36b.10f */
        {0x22c9cc8e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* sf2-5m.4a */
        {0x57213be8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* sf2-7m.6a */
        {0xba529b4f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* sf2-1m.3a */
        {0x4b1b33a8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* sf2-3m.5a */
        {0x2c7e2229, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* sf2-6m.4c */
        {0xb5548f17, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* sf2-8m.6c */
        {0x14b84312, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* sf2-2m.3c */
        {0x5e9cd89a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* sf2-4m.5c */
        {0x994bfa58, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* sf2-13m.4d */
        {0x3e66ad9d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* sf2-15m.6d */
        {0xc1befaa8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* sf2-9m.3d */
        {0x0627c831, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* sf2-11m.5d */
        {0xa4823a1b, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_9.12a */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_18.11c */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* sf2_19.12c */
    }, MAPPER_STF29, 10, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_18},
    /* MAME sf2uc (cps1_10MHz), CPS_B_12 mapper_STF29 */
    {"sf2uc", "Street Fighter II: The World Warrior (USA 910306)", CPS1_PLAIN, {1024 * K, 6144 * K, 64 * K, 256 * K}, CPSB_12, 23, {
        {0x6cb59385, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* sf2u_30c.11e */
        {0x32e2c278, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* sf2u_37c.11f */
        {0xc4fff4a9, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* sf2u_31c.12e */
        {0x8210fc0e, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* sf2u_38c.12f */
        {0x6eddd5e8, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* sf2u_28c.9e */
        {0x6bcb404c, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* sf2u_35c.9f */
        {0xbb4af315, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 1},  /* sf2_29b.10e */
        {0xc02a13eb, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 1},  /* sf2_36b.10f */
        {0x22c9cc8e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* sf2-5m.4a */
        {0x57213be8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* sf2-7m.6a */
        {0xba529b4f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* sf2-1m.3a */
        {0x4b1b33a8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* sf2-3m.5a */
        {0x2c7e2229, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* sf2-6m.4c */
        {0xb5548f17, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* sf2-8m.6c */
        {0x14b84312, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* sf2-2m.3c */
        {0x5e9cd89a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* sf2-4m.5c */
        {0x994bfa58, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* sf2-13m.4d */
        {0x3e66ad9d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* sf2-15m.6d */
        {0xc1befaa8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* sf2-9m.3d */
        {0x0627c831, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* sf2-11m.5d */
        {0xa4823a1b, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_9.12a */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_18.11c */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* sf2_19.12c */
    }, MAPPER_STF29, 10, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_18},
    /* MAME sf2ud (cps1_10MHz), CPS_B_05 mapper_STF29 */
    {"sf2ud", "Street Fighter II: The World Warrior (USA 910318)", CPS1_PLAIN, {1024 * K, 6144 * K, 64 * K, 256 * K}, CPSB_05, 23, {
        {0x4bb2657c, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* sf2u_30d.11e */
        {0xb33b42f2, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* sf2u_37d.11f */
        {0xd57b67d7, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* sf2u_31d.12e */
        {0x9c8916ef, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* sf2u_38d.12f */
        {0x175819d1, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* sf2u_28d.9e */
        {0x82060da4, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* sf2u_35d.9f */
        {0xbb4af315, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 1},  /* sf2_29b.10e */
        {0xc02a13eb, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 1},  /* sf2_36b.10f */
        {0x22c9cc8e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* sf2-5m.4a */
        {0x57213be8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* sf2-7m.6a */
        {0xba529b4f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* sf2-1m.3a */
        {0x4b1b33a8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* sf2-3m.5a */
        {0x2c7e2229, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* sf2-6m.4c */
        {0xb5548f17, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* sf2-8m.6c */
        {0x14b84312, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* sf2-2m.3c */
        {0x5e9cd89a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* sf2-4m.5c */
        {0x994bfa58, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* sf2-13m.4d */
        {0x3e66ad9d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* sf2-15m.6d */
        {0xc1befaa8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* sf2-9m.3d */
        {0x0627c831, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* sf2-11m.5d */
        {0xa4823a1b, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_9.12a */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_18.11c */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* sf2_19.12c */
    }, MAPPER_STF29, 10, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_18},
    /* MAME sf2ue (cps1_10MHz), CPS_B_18 mapper_STF29 */
    {"sf2ue", "Street Fighter II: The World Warrior (USA 910228)", CPS1_PLAIN, {1024 * K, 6144 * K, 64 * K, 256 * K}, CPSB_18, 23, {
        {0xf37cd088, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* sf2u_30e.11e */
        {0x6c61a513, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* sf2u_37e.11f */
        {0x7c4771b4, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* sf2u_31e.12e */
        {0xa4bd0cd9, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* sf2u_38e.12f */
        {0xe3b95625, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* sf2u_28e.9e */
        {0x3648769a, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* sf2u_35e.9f */
        {0xbb4af315, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 1},  /* sf2_29b.10e */
        {0xc02a13eb, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 1},  /* sf2_36b.10f */
        {0x22c9cc8e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* sf2-5m.4a */
        {0x57213be8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* sf2-7m.6a */
        {0xba529b4f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* sf2-1m.3a */
        {0x4b1b33a8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* sf2-3m.5a */
        {0x2c7e2229, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* sf2-6m.4c */
        {0xb5548f17, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* sf2-8m.6c */
        {0x14b84312, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* sf2-2m.3c */
        {0x5e9cd89a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* sf2-4m.5c */
        {0x994bfa58, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* sf2-13m.4d */
        {0x3e66ad9d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* sf2-15m.6d */
        {0xc1befaa8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* sf2-9m.3d */
        {0x0627c831, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* sf2-11m.5d */
        {0xa4823a1b, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_9.12a */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_18.11c */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* sf2_19.12c */
    }, MAPPER_STF29, 10, {0xFF, 0xFC, 0x9F}, 0x3C, CPS1_NONE, "sf2", 0, -1, CPS1_EXTRA_KICKS, 0, 1, CPS1_INIT_NONE, 0, 0, DIPS_18},
    /* MAME sf2uf (cps1_10MHz), CPS_B_15 mapper_STF29 */
    {"sf2uf", "Street Fighter II: The World Warrior (USA 910411)", CPS1_PLAIN, {1024 * K, 6144 * K, 64 * K, 256 * K}, CPSB_15, 23, {
        {0xfe39ee33, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 1},  /* sf2u_30f.11e */
        {0x169e7388, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* sf2u_37f.11f */
        {0x69a0a301, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 1},  /* sf2u_31f.12e */
        {0x1510e4e2, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* sf2u_38f.12f */
        {0xacd8175b, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* sf2u_28f.9e */
        {0xc0a80bd1, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* sf2u_35f.9f */
        {0xbb4af315, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 1},  /* sf2_29b.10e */
        {0xc02a13eb, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 1},  /* sf2_36b.10f */
        {0x22c9cc8e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* sf2-5m.4a */
        {0x57213be8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* sf2-7m.6a */
        {0xba529b4f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* sf2-1m.3a */
        {0x4b1b33a8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* sf2-3m.5a */
        {0x2c7e2229, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* sf2-6m.4c */
        {0xb5548f17, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* sf2-8m.6c */
        {0x14b84312, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* sf2-2m.3c */
        {0x5e9cd89a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* sf2-4m.5c */
        {0x994bfa58, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* sf2-13m.4d */
        {0x3e66ad9d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* sf2-15m.6d */
        {0xc1befaa8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* sf2-9m.3d */
        {0x0627c831, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* sf2-11m.5d */
        {0xa4823a1b, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_9.12a */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_18.11c */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* sf2_19.12c */
    }, MAPPER_STF29, 10, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_18},
    /* MAME sf2ug (cps1_10MHz), CPS_B_11 mapper_STF29 */
    {"sf2ug", "Street Fighter II: The World Warrior (USA 910522, Rev. G)", CPS1_PLAIN, {1024 * K, 6144 * K, 64 * K, 256 * K}, CPSB_11, 23, {
        {0xfe39ee33, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 1},  /* sf2u_30g.11e */
        {0x5886cae7, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* sf2u_37g.11f */
        {0x69a0a301, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 1},  /* sf2u_31g.12e */
        {0x5e22db70, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 1},  /* sf2u_38g.12f */
        {0x8bf9f1e5, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 1},  /* sf2u_28g.9e */
        {0x626ef934, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 1},  /* sf2u_35g.9f */
        {0xbb4af315, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 1},  /* sf2_29b.10e */
        {0xc02a13eb, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 1},  /* sf2_36b.10f */
        {0x22c9cc8e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* sf2-5m.4a */
        {0x57213be8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* sf2-7m.6a */
        {0xba529b4f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* sf2-1m.3a */
        {0x4b1b33a8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* sf2-3m.5a */
        {0x2c7e2229, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* sf2-6m.4c */
        {0xb5548f17, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* sf2-8m.6c */
        {0x14b84312, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* sf2-2m.3c */
        {0x5e9cd89a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* sf2-4m.5c */
        {0x994bfa58, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* sf2-13m.4d */
        {0x3e66ad9d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* sf2-15m.6d */
        {0xc1befaa8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* sf2-9m.3d */
        {0x0627c831, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* sf2-11m.5d */
        {0xa4823a1b, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_9.12a */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_18.11c */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* sf2_19.12c */
    }, MAPPER_STF29, 10, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_18},
    /* MAME sf2uh (cps1_10MHz), CPS_B_13 mapper_STF29 */
    {"sf2uh", "Street Fighter II: The World Warrior (USA 910522, Rev. H)", CPS1_PLAIN, {1024 * K, 6144 * K, 64 * K, 256 * K}, CPSB_13, 23, {
        {0xfe39ee33, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 1},  /* sf2u_30h.11e */
        {0xe4dffbfe, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* sf2u_37h.11f */
        {0x69a0a301, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 1},  /* sf2u_31h.12e */
        {0xa659f678, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* sf2u_38h.12f */
        {0x8a5c8ee0, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* sf2u_28h.9e */
        {0xc828fc4d, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* sf2u_35h.9f */
        {0xbb4af315, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 1},  /* sf2_29b.10e */
        {0xc02a13eb, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 1},  /* sf2_36b.10f */
        {0x22c9cc8e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* sf2-5m.4a */
        {0x57213be8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* sf2-7m.6a */
        {0xba529b4f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* sf2-1m.3a */
        {0x4b1b33a8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* sf2-3m.5a */
        {0x2c7e2229, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* sf2-6m.4c */
        {0xb5548f17, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* sf2-8m.6c */
        {0x14b84312, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* sf2-2m.3c */
        {0x5e9cd89a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* sf2-4m.5c */
        {0x994bfa58, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* sf2-13m.4d */
        {0x3e66ad9d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* sf2-15m.6d */
        {0xc1befaa8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* sf2-9m.3d */
        {0x0627c831, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* sf2-11m.5d */
        {0xa4823a1b, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_9.12a */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_18.11c */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* sf2_19.12c */
    }, MAPPER_STF29, 10, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_18},
    /* MAME sf2ui (cps1_10MHz), CPS_B_14 mapper_STF29 */
    {"sf2ui", "Street Fighter II: The World Warrior (USA 910522, Rev. I)", CPS1_PLAIN, {1024 * K, 6144 * K, 64 * K, 256 * K}, CPSB_14, 23, {
        {0xfe39ee33, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 1},  /* sf2u_30i.11e */
        {0x9df707dd, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* sf2u_37i.11f */
        {0x69a0a301, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 1},  /* sf2u_31i.12e */
        {0x4cb46daf, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* sf2u_38i.12f */
        {0x1580be4c, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* sf2u_28i.9e */
        {0x1468d185, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* sf2u_35i.9f */
        {0xbb4af315, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 1},  /* sf2_29b.10e */
        {0xc02a13eb, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 1},  /* sf2_36b.10f */
        {0x22c9cc8e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* sf2-5m.4a */
        {0x57213be8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* sf2-7m.6a */
        {0xba529b4f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* sf2-1m.3a */
        {0x4b1b33a8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* sf2-3m.5a */
        {0x2c7e2229, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* sf2-6m.4c */
        {0xb5548f17, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* sf2-8m.6c */
        {0x14b84312, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* sf2-2m.3c */
        {0x5e9cd89a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* sf2-4m.5c */
        {0x994bfa58, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* sf2-13m.4d */
        {0x3e66ad9d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* sf2-15m.6d */
        {0xc1befaa8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* sf2-9m.3d */
        {0x0627c831, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* sf2-11m.5d */
        {0xa4823a1b, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_9.12a */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_18.11c */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* sf2_19.12c */
    }, MAPPER_STF29, 10, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_18},
    /* MAME sf2uk (cps1_10MHz), CPS_B_17 mapper_STF29 */
    {"sf2uk", "Street Fighter II: The World Warrior (USA 911101)", CPS1_PLAIN, {1024 * K, 6144 * K, 64 * K, 256 * K}, CPSB_17, 23, {
        {0x8f66076c, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* sf2u_30k.11e */
        {0x4e1f6a83, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* sf2u_37k.11f */
        {0xf9f89f60, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* sf2u_31k.12e */
        {0x6ce0a85a, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* sf2u_38k.12f */
        {0x8e958f31, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* sf2u_28k.9e */
        {0xfce76fad, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* sf2u_35k.9f */
        {0xbb4af315, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 1},  /* sf2u_29a.10e */
        {0xc02a13eb, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 1},  /* sf2u_36a.10f */
        {0x22c9cc8e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* sf2-5m.4a */
        {0x57213be8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* sf2-7m.6a */
        {0xba529b4f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* sf2-1m.3a */
        {0x4b1b33a8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* sf2-3m.5a */
        {0x2c7e2229, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* sf2-6m.4c */
        {0xb5548f17, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* sf2-8m.6c */
        {0x14b84312, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* sf2-2m.3c */
        {0x5e9cd89a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* sf2-4m.5c */
        {0x994bfa58, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* sf2-13m.4d */
        {0x3e66ad9d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* sf2-15m.6d */
        {0xc1befaa8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* sf2-9m.3d */
        {0x0627c831, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* sf2-11m.5d */
        {0xa4823a1b, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_09.12a */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_18.11c */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* sf2_19.12c */
    }, MAPPER_STF29, 10, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_18},
    /* MAME sf2um (cps1_10MHz), CPS_B_17 mapper_STF29 */
    {"sf2um", "Street Fighter II: The World Warrior (USA 920312)", CPS1_PLAIN, {1024 * K, 6144 * K, 64 * K, 256 * K}, CPSB_17, 23, {
        {0x34a1ce02, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* sf-2u_30m.11e */
        {0x8cbff19c, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* sf-2u_37m.11f */
        {0x64ebc8d2, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* sf-2u_31m.12e */
        {0x73847443, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* sf-2u_38m.12f */
        {0xeee2b426, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* sf-2u_28m.9e */
        {0xeca8b452, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* sf-2u_35m.9f */
        {0xbb4af315, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 1},  /* sf-2u_29m.10e */
        {0xc02a13eb, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 1},  /* sf-2u_36m.10f */
        {0x22c9cc8e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* sf2-5m.4a */
        {0x57213be8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* sf2-7m.6a */
        {0xba529b4f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* sf2-1m.3a */
        {0x4b1b33a8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* sf2-3m.5a */
        {0x2c7e2229, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* sf2-6m.4c */
        {0xb5548f17, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* sf2-8m.6c */
        {0x14b84312, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* sf2-2m.3c */
        {0x5e9cd89a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* sf2-4m.5c */
        {0x994bfa58, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* sf2-13m.4d */
        {0x3e66ad9d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* sf2-15m.6d */
        {0xc1befaa8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* sf2-9m.3d */
        {0x0627c831, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* sf2-11m.5d */
        {0xa4823a1b, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_09.12a */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_18.11c */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* sf2_19.12c */
    }, MAPPER_STF29, 10, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_18},
    /* MAME sf2j (cps1_10MHz), CPS_B_13 mapper_STF29 */
    {"sf2j", "Street Fighter II: The World Warrior (Japan 911210, CPS-B-13)", CPS1_PLAIN, {1024 * K, 6144 * K, 64 * K, 256 * K}, CPSB_13, 23, {
        {0x79022b31, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* sf2j30.bin */
        {0x516776ec, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* sf2j37.bin */
        {0xfe15cb39, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* sf2j31.bin */
        {0x38614d70, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* sf2j38.bin */
        {0xd283187a, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* sf2j28.bin */
        {0xd28158e4, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* sf2j35.bin */
        {0xbb4af315, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 1},  /* sf2_29a.bin */
        {0xc02a13eb, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 1},  /* sf2_36a.bin */
        {0x22c9cc8e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* sf2_06.8a */
        {0x57213be8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* sf2_08.10a */
        {0xba529b4f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* sf2_05.7a */
        {0x4b1b33a8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* sf2_07.9a */
        {0x2c7e2229, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* sf2_15.8c */
        {0xb5548f17, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* sf2_17.10c */
        {0x14b84312, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* sf2_14.7c */
        {0x5e9cd89a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* sf2_16.9c */
        {0x994bfa58, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* sf2_25.8d */
        {0x3e66ad9d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* sf2_27.10d */
        {0xc1befaa8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* sf2_24.7d */
        {0x0627c831, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* sf2_26.9d */
        {0xa4823a1b, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_09.bin */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_18.bin */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* sf2_19.bin */
    }, MAPPER_STF29, 10, {0xFF, 0xF4, 0x9F}, 0x36, CPS1_NONE, "sf2", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_19},
    /* MAME sf2j17 (cps1_10MHz), CPS_B_17 mapper_STF29 */
    {"sf2j17", "Street Fighter II: The World Warrior (Japan 911210, CPS-B-17)", CPS1_PLAIN, {1024 * K, 6144 * K, 64 * K, 256 * K}, CPSB_17, 23, {
        {0x79022b31, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* sf2_30l.11e */
        {0x04ba20c7, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* sf2j_37l.11f */
        {0xfe15cb39, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* sf2_31l.12e */
        {0x65cb1883, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* sf2_38l.12f */
        {0xd283187a, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* sf2_28l.9e */
        {0xe3266622, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* sf2_35l.9f */
        {0xbb4af315, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 1},  /* sf2_29l.10e */
        {0xc02a13eb, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 1},  /* sf2_36l.10f */
        {0x22c9cc8e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* sf2_06.8a */
        {0x57213be8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* sf2_08.10a */
        {0xba529b4f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* sf2_05.7a */
        {0x4b1b33a8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* sf2_07.9a */
        {0x2c7e2229, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* sf2_15.8c */
        {0xb5548f17, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* sf2_17.10c */
        {0x14b84312, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* sf2_14.7c */
        {0x5e9cd89a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* sf2_16.9c */
        {0x994bfa58, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* sf2_25.8d */
        {0x3e66ad9d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* sf2_27.10d */
        {0xc1befaa8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* sf2_24.7d */
        {0x0627c831, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* sf2_26.9d */
        {0xa4823a1b, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_09.12a */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_18.11c */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* sf2_19.12c */
    }, MAPPER_STF29, 10, {0xFF, 0xF4, 0x9F}, 0x36, CPS1_NONE, "sf2", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_19},
    /* MAME sf2ja (cps1_10MHz), CPS_B_17 mapper_STF29 */
    {"sf2ja", "Street Fighter II: The World Warrior (Japan 910214)", CPS1_PLAIN, {1024 * K, 6144 * K, 64 * K, 256 * K}, CPSB_17, 23, {
        {0x57bd7051, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* sf2j_30a.11e */
        {0x1e1f6844, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* sf2j_37a.11f */
        {0xa673143d, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* sf2j_31a.12e */
        {0x4c2ccef7, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* sf2j_38a.12f */
        {0x4009955e, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* sf2j_28a.9e */
        {0x8c1f3994, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* sf2j_35a.9f */
        {0xbb4af315, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 1},  /* sf2j_29a.10e */
        {0xc02a13eb, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 1},  /* sf2j_36a.10f */
        {0x22c9cc8e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* sf2_06.8a */
        {0x57213be8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* sf2_08.10a */
        {0xba529b4f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* sf2_05.7a */
        {0x4b1b33a8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* sf2_07.9a */
        {0x2c7e2229, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* sf2_15.8c */
        {0xb5548f17, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* sf2_17.10c */
        {0x14b84312, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* sf2_14.7c */
        {0x5e9cd89a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* sf2_16.9c */
        {0x994bfa58, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* sf2_25.8d */
        {0x3e66ad9d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* sf2_27.10d */
        {0xc1befaa8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* sf2_24.7d */
        {0x0627c831, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* sf2_26.9d */
        {0xa4823a1b, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2j_09.12a */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2j_18.11c */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* sf2j_19.12c */
    }, MAPPER_STF29, 10, {0xFF, 0xF4, 0x9F}, 0x36, CPS1_NONE, "sf2", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_19},
    /* MAME sf2jc (cps1_10MHz), CPS_B_12 mapper_STF29 */
    {"sf2jc", "Street Fighter II: The World Warrior (Japan 910306)", CPS1_PLAIN, {1024 * K, 6144 * K, 64 * K, 256 * K}, CPSB_12, 23, {
        {0x8add35ec, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* sf2j_30c.11e */
        {0x0d74a256, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* sf2j_37c.11f */
        {0xc4fff4a9, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* sf2j_31c.12e */
        {0x8210fc0e, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* sf2j_38c.12f */
        {0x6eddd5e8, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* sf2j_28c.9e */
        {0x6bcb404c, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* sf2j_35c.9f */
        {0xbb4af315, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 1},  /* sf2j_29a.10e */
        {0xc02a13eb, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 1},  /* sf2j_36a.10f */
        {0x22c9cc8e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* sf2_06.8a */
        {0x57213be8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* sf2_08.10a */
        {0xba529b4f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* sf2_05.7a */
        {0x4b1b33a8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* sf2_07.9a */
        {0x2c7e2229, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* sf2_15.8c */
        {0xb5548f17, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* sf2_17.10c */
        {0x14b84312, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* sf2_14.7c */
        {0x5e9cd89a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* sf2_16.9c */
        {0x994bfa58, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* sf2_25.8d */
        {0x3e66ad9d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* sf2_27.10d */
        {0xc1befaa8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* sf2_24.7d */
        {0x0627c831, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* sf2_26.9d */
        {0xa4823a1b, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_09.12a */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2j_18.11c */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* sf2j_19.12c */
    }, MAPPER_STF29, 10, {0xFF, 0xF4, 0x9F}, 0x36, CPS1_NONE, "sf2", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_19},
    /* MAME sf2jf (cps1_10MHz), CPS_B_15 mapper_STF29 */
    {"sf2jf", "Street Fighter II: The World Warrior (Japan 910411)", CPS1_PLAIN, {1024 * K, 6144 * K, 64 * K, 256 * K}, CPSB_15, 23, {
        {0xfe39ee33, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 1},  /* sf2j_30f.11e */
        {0xc1428cc6, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* sf2j_37f.11f */
        {0x69a0a301, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 1},  /* sf2j_31f.12e */
        {0x1510e4e2, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* sf2j_38f.12f */
        {0xacd8175b, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* sf2j_28f.9e */
        {0xc0a80bd1, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* sf2j_35f.9f */
        {0xbb4af315, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 1},  /* sf2j_29a.10e */
        {0xc02a13eb, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 1},  /* sf2j_36a.10f */
        {0x22c9cc8e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* sf2_06.8a */
        {0x57213be8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* sf2_08.10a */
        {0xba529b4f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* sf2_05.7a */
        {0x4b1b33a8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* sf2_07.9a */
        {0x2c7e2229, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* sf2_15.8c */
        {0xb5548f17, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* sf2_17.10c */
        {0x14b84312, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* sf2_14.7c */
        {0x5e9cd89a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* sf2_16.9c */
        {0x994bfa58, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* sf2_25.8d */
        {0x3e66ad9d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* sf2_27.10d */
        {0xc1befaa8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* sf2_24.7d */
        {0x0627c831, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* sf2_26.9d */
        {0xa4823a1b, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_09.12a */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_18.11c */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* sf2_19.12c */
    }, MAPPER_STF29, 10, {0xFF, 0xF4, 0x9F}, 0x36, CPS1_NONE, "sf2", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_19},
    /* MAME sf2jh (cps1_10MHz), CPS_B_13 mapper_STF29 */
    {"sf2jh", "Street Fighter II: The World Warrior (Japan 910522)", CPS1_PLAIN, {1024 * K, 6144 * K, 64 * K, 256 * K}, CPSB_13, 23, {
        {0xfe39ee33, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 1},  /* sf2j_30h.11e */
        {0x330304b0, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* sf2j_37h.11f */
        {0x69a0a301, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 1},  /* sf2j_31h.12e */
        {0xa659f678, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* sf2j_38h.12f */
        {0x8a5c8ee0, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* sf2j_28h.9e */
        {0xc828fc4d, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* sf2j_35h.9f */
        {0xbb4af315, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 1},  /* sf2j_29a.10e */
        {0xc02a13eb, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 1},  /* sf2j_36a.10f */
        {0x22c9cc8e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* sf2_06.8a */
        {0x57213be8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* sf2_08.10a */
        {0xba529b4f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* sf2_05.7a */
        {0x4b1b33a8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* sf2_07.9a */
        {0x2c7e2229, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* sf2_15.8c */
        {0xb5548f17, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* sf2_17.10c */
        {0x14b84312, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* sf2_14.7c */
        {0x5e9cd89a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* sf2_16.9c */
        {0x994bfa58, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* sf2_25.8d */
        {0x3e66ad9d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* sf2_27.10d */
        {0xc1befaa8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* sf2_24.7d */
        {0x0627c831, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* sf2_26.9d */
        {0xa4823a1b, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_09.12a */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_18.11c */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* sf2_19.12c */
    }, MAPPER_STF29, 10, {0xFF, 0xF4, 0x9F}, 0x36, CPS1_NONE, "sf2", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_19},
    /* MAME sf2jl (cps1_10MHz), CPS_B_17 mapper_STF29 */
    {"sf2jl", "Street Fighter II: The World Warrior (Japan 920312)", CPS1_PLAIN, {1024 * K, 6144 * K, 64 * K, 256 * K}, CPSB_17, 23, {
        {0x34a1ce02, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* sf-2_30l.11e */
        {0x5b630ed2, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* sf-2_37l.11f */
        {0x64ebc8d2, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* sf-2_31l.12e */
        {0x73847443, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* sf-2_38l.12f */
        {0xeee2b426, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* sf-2_28l.9e */
        {0xeca8b452, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* sf-2_35l.9f */
        {0xbb4af315, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 1},  /* sf2j_29a.10e */
        {0xc02a13eb, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 1},  /* sf2j_36a.10f */
        {0x22c9cc8e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* sf2_06.8a */
        {0x57213be8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* sf2_08.10a */
        {0xba529b4f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* sf2_05.7a */
        {0x4b1b33a8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* sf2_07.9a */
        {0x2c7e2229, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* sf2_15.8c */
        {0xb5548f17, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* sf2_17.10c */
        {0x14b84312, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* sf2_14.7c */
        {0x5e9cd89a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* sf2_16.9c */
        {0x994bfa58, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* sf2_25.8d */
        {0x3e66ad9d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* sf2_27.10d */
        {0xc1befaa8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* sf2_24.7d */
        {0x0627c831, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* sf2_26.9d */
        {0xa4823a1b, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2j_09.12a */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2j_18.11c */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* sf2j_19.12c */
    }, MAPPER_STF29, 10, {0xFF, 0xF4, 0x9F}, 0x36, CPS1_NONE, "sf2", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_19},
    /* MAME sf2ebbl (cps1_10MHz), CPS_B_17 mapper_STF29 */
    {"sf2ebbl", "Street Fighter II: The World Warrior (TAB Austria, bootleg, set 1)", CPS1_PLAIN, {1024 * K, 6144 * K, 64 * K, 256 * K}, CPSB_17, 27, {
        {0xa258b4d5, 256 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* 12.bin */
        {0x59ccd474, 256 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* 09.bin */
        {0x82097d63, 256 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* 11.bin */
        {0x0c83844d, 256 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* 10.bin */
        {0x22c9cc8e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* 1b_yf082.bin */
        {0x57213be8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* 1d_yf028.bin */
        {0xba529b4f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* 1a_yf087.bin */
        {0x4b1b33a8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* 1c_yf088.bin */
        {0x2c7e2229, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* 1f_yf085.bin */
        {0xb5548f17, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* 1h_yf115.bin */
        {0x14b84312, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* 1e_yf111.bin */
        {0x5e9cd89a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* 1g_yf002.bin */
        {0x994bfa58, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* 1j_yf117.bin */
        {0x3e66ad9d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* 1l_ye040.bin */
        {0xc1befaa8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* 1i_yf038.bin */
        {0x0627c831, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* 1k_ye039.bin */
        {0xa505621e, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400000, 0, 0x010000, 0},  /* 05.bin */
        {0xa505621e, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400004, 0x010000, 0x010000, 0},  /* 05.bin */
        {0xde6271fb, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400002, 0, 0x010000, 0},  /* 07.bin */
        {0xde6271fb, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400006, 0x010000, 0x010000, 0},  /* 07.bin */
        {0x23775344, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400001, 0, 0x010000, 0},  /* 06.bin */
        {0x23775344, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400005, 0x010000, 0x010000, 0},  /* 06.bin */
        {0x81c9550f, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400003, 0, 0x010000, 0},  /* 08.bin */
        {0x81c9550f, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400007, 0x010000, 0x010000, 0},  /* 08.bin */
        {0xa4823a1b, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* 03.bin */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* 02.bin */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* 01.bin */
    }, MAPPER_STF29, 10, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_SF2HACK, 0, 0x41, DIPS_18},
    /* MAME sf2ebbl2 (cps1_10MHz), CPS_B_17 mapper_STF29 */
    {"sf2ebbl2", "Street Fighter II: The World Warrior (TAB Austria, bootleg, set 3)", CPS1_PLAIN, {1024 * K, 6144 * K, 64 * K, 256 * K}, CPSB_17, 23, {
        {0xa258b4d5, 256 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* 27c020.7 */
        {0x59ccd474, 256 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* 27c020.5 */
        {0x82097d63, 256 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* 27c020.6 */
        {0x0c83844d, 256 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* 27c020.4 */
        {0xa258de13, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0x080000, 0},  /* a-se235.bin */
        {0xa258de13, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0x080000, 0x080000, 0},  /* a-se235.bin */
        {0xc781bf87, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0x080000, 0},  /* c-se005.bin */
        {0xc781bf87, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0x080000, 0x080000, 0},  /* c-se005.bin */
        {0x5726cab8, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0x080000, 0},  /* b-se194.bin */
        {0x5726cab8, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0x080000, 0x080000, 0},  /* b-se194.bin */
        {0x4dd24197, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0x080000, 0},  /* d-se064.bin */
        {0x4dd24197, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0x080000, 0x080000, 0},  /* d-se064.bin */
        {0x187667cc, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0x080000, 0},  /* e-sf004.bin */
        {0x187667cc, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0x080000, 0x080000, 0},  /* e-sf004.bin */
        {0x5b585071, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0x080000, 0},  /* f-sf001.bin */
        {0x5b585071, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0x080000, 0x080000, 0},  /* f-sf001.bin */
        {0x84427d1b, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 0},  /* 27c1024.10 */
        {0x55bc790c, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 0},  /* 27c1024.12 */
        {0xf8725add, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 0},  /* 27c1024.9 */
        {0xc2a5373e, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 0},  /* 27c1024.11 */
        {0xa4823a1b, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* 27c512.3 */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* 27c010.2 */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* 27c010.1 */
    }, MAPPER_STF29, 10, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_SF2HACK, 0, 0x41, DIPS_18},
    /* MAME sf2ebbl3 (cps1_10MHz), CPS_B_17 mapper_STF29 */
    {"sf2ebbl3", "Street Fighter II: The World Warrior (TAB Austria, bootleg, set 4)", CPS1_PLAIN, {1024 * K, 6144 * K, 64 * K, 256 * K}, CPSB_17, 29, {
        {0x963200d2, 512 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* ce91e-b.bin */
        {0x02e88ec7, 512 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* ce91e-a.bin */
        {0x22c9cc8e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* 1-b-yf197.07 */
        {0x57213be8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* 1-d-yf207.12 */
        {0x84afb959, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000004, 0, 0, 0},  /* 27020.1 */
        {0xab21635d, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000005, 0, 0, 0},  /* 27020.3 */
        {0x2ce56f9f, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000006, 0, 0, 0},  /* 27020.5 */
        {0x0ad7fb2b, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000007, 0, 0, 0},  /* 27020.7 */
        {0x031525cc, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200000, 0, 0, 0},  /* 27020.2 */
        {0xc97046a5, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200001, 0, 0, 0},  /* 27020.4 */
        {0xb5548f17, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* 1-h-yg010.10 */
        {0x14b84312, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* 1-e-yg003.02 */
        {0xdbbfd400, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200006, 0, 0, 0},  /* 27020.6 */
        {0x37635e97, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200007, 0, 0, 0},  /* 27020.8 */
        {0x994bfa58, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* 1-j-yf213.09 */
        {0x3e66ad9d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* wm91m-11-yd025.11 */
        {0xc1befaa8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* 1-i-yf224.03 */
        {0x0627c831, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* 1-k-yf036.06 */
        {0xa505621e, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400000, 0, 0x010000, 0},  /* 27010.09hi */
        {0xa505621e, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400004, 0x010000, 0x010000, 0},  /* 27010.09hi */
        {0xde6271fb, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400002, 0, 0x010000, 0},  /* 27010.11 */
        {0xde6271fb, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400006, 0x010000, 0x010000, 0},  /* 27010.11 */
        {0x23775344, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400001, 0, 0x010000, 0},  /* 27010.09lo */
        {0x23775344, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400005, 0x010000, 0x010000, 0},  /* 27010.09lo */
        {0x81c9550f, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400003, 0, 0x010000, 0},  /* 27010.06 */
        {0x81c9550f, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400007, 0x010000, 0x010000, 0},  /* 27010.06 */
        {0xa4823a1b, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* 27512.3 */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* 27010.2 */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* 27010.1 */
    }, MAPPER_STF29, 10, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_SF2HACK, 0, 0x41, DIPS_18},
    /* MAME sf2rk (cps1_10MHz), CPS_B_17 mapper_STF29 */
    {"sf2rk", "Street Fighter II: The World Warrior (RK, bootleg)", CPS1_PLAIN, {1024 * K, 6144 * K, 64 * K, 256 * K}, CPSB_17, 24, {
        {0x49422b6f, 512 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* w6.u222 */
        {0x7e9c8c2f, 512 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* w5.u196 */
        {0x4296de4d, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0x080000, 0},  /* 01 rk098 */
        {0x4296de4d, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0x080000, 0x080000, 0},  /* 01 rk098 */
        {0x16cf11d0, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0x080000, 0},  /* 03 rk097 */
        {0x16cf11d0, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0x080000, 0x080000, 0},  /* 03 rk097 */
        {0x68ca7fce, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0x080000, 0},  /* 02 rk037 */
        {0x68ca7fce, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0x080000, 0x080000, 0},  /* 02 rk037 */
        {0x9f46f926, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0x080000, 0},  /* 04 rk033 */
        {0x9f46f926, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0x080000, 0x080000, 0},  /* 04 rk033 */
        {0x4c161fa9, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0x080000, 0},  /* 05 rk116 */
        {0x4c161fa9, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0x080000, 0x080000, 0},  /* 05 rk116 */
        {0xec949f8c, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0x080000, 0},  /* 06 rk077 */
        {0xec949f8c, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0x080000, 0x080000, 0},  /* 06 rk077 */
        {0x6de44671, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400004, 0, 0x010000, 0},  /* w-1 */
        {0x6de44671, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400000, 0x010000, 0x010000, 0},  /* w-1 */
        {0xbf0cd819, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400005, 0, 0x010000, 0},  /* w-3 */
        {0xbf0cd819, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400001, 0x010000, 0x010000, 0},  /* w-3 */
        {0xe8f14362, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400006, 0, 0x010000, 0},  /* w-2 */
        {0xe8f14362, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400002, 0x010000, 0x010000, 0},  /* w-2 */
        {0x76f9f91f, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400007, 0, 0x010000, 0},  /* w-4 */
        {0x76f9f91f, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400003, 0x010000, 0x010000, 0},  /* w-4 */
        {0xa4823a1b, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* 1.rk */
        {0x6cfffb11, 256 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* w7.u210 */
    }, MAPPER_STF29, 10, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_SF2RK, 0, 0x41, DIPS_18},
    /* MAME sf2qp1 (cps1_10MHz), CPS_B_17 mapper_STF29 */
    {"sf2qp1", "Street Fighter II: The World Warrior (Quicken Pt-I, bootleg)", CPS1_PLAIN, {1024 * K, 6144 * K, 64 * K, 256 * K}, CPSB_17, 19, {
        {0x3a9458ee, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0x040000, 0},  /* stfii-qkn-cps-17.33 */
        {0x3a9458ee, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x0C0000, 0x040000, 0x040000, 0},  /* stfii-qkn-cps-17.33 */
        {0x4ed215d8, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0x040000, 0},  /* stfii-qkn-cps-17.34 */
        {0x4ed215d8, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x040000, 0x040000, 0x040000, 0},  /* stfii-qkn-cps-17.34 */
        {0x22c9cc8e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* sf2_06.bin */
        {0x57213be8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* sf2_08.bin */
        {0xba529b4f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* sf2_05.bin */
        {0x4b1b33a8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* sf2_07.bin */
        {0x2c7e2229, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* sf2_15.bin */
        {0xb5548f17, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* sf2_17.bin */
        {0x14b84312, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* sf2_14.bin */
        {0x5e9cd89a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* sf2_16.bin */
        {0x994bfa58, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* sf2_25.bin */
        {0x3e66ad9d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* sf2_27.bin */
        {0xc1befaa8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* sf2_24.bin */
        {0x0627c831, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* sf2_26.bin */
        {0xa4823a1b, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_09.bin */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_18.bin */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* sf2_19.bin */
    }, MAPPER_STF29, 10, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_18},
    /* MAME sf2qp2 (cps1_10MHz), CPS_B_14 mapper_STF29 */
    {"sf2qp2", "Street Fighter II: The World Warrior (Quicken, bootleg)", CPS1_PLAIN, {1024 * K, 6144 * K, 64 * K, 256 * K}, CPSB_14, 19, {
        {0x43aa343d, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0x040000, 0},  /* qkn.33 */
        {0x43aa343d, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x0C0000, 0x040000, 0x040000, 0},  /* qkn.33 */
        {0xd03b553f, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0x040000, 0},  /* qkn.34 */
        {0xd03b553f, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x040000, 0x040000, 0x040000, 0},  /* qkn.34 */
        {0x22c9cc8e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* sf2_06.bin */
        {0x57213be8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* sf2_08.bin */
        {0xba529b4f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* sf2_05.bin */
        {0x4b1b33a8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* sf2_07.bin */
        {0x2c7e2229, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* sf2_15.bin */
        {0xb5548f17, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* sf2_17.bin */
        {0x14b84312, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* sf2_14.bin */
        {0x5e9cd89a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* sf2_16.bin */
        {0x994bfa58, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* sf2_25.bin */
        {0x3e66ad9d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* sf2_27.bin */
        {0xc1befaa8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* sf2_24.bin */
        {0x0627c831, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* sf2_26.bin */
        {0xa4823a1b, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_09.bin */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_18.bin */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* sf2_19.bin */
    }, MAPPER_STF29, 10, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_18},
    /* MAME sf2thndr (cps1_10MHz), CPS_B_17 mapper_STF29 */
    {"sf2thndr", "Street Fighter II: The World Warrior (Thunder Edition, bootleg, set 1)", CPS1_PLAIN, {1024 * K, 6144 * K, 64 * K, 256 * K}, CPSB_17, 23, {
        {0xd3cd6d18, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* 17_30.11e */
        {0xe892716e, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* 17_37.11f */
        {0xa673143d, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* sf2u_31b.12e */
        {0x4c2ccef7, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* sf2u_38b.12f */
        {0x4009955e, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* sf2u_28b.9e */
        {0x8c1f3994, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* sf2u_35b.9f */
        {0x8830b54d, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* 17_29.10e */
        {0x3f13ada3, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* 17_36.10f */
        {0x22c9cc8e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* sf2_06.bin */
        {0x57213be8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* sf2_08.bin */
        {0xba529b4f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* sf2_05.bin */
        {0x4b1b33a8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* sf2_07.bin */
        {0x2c7e2229, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* sf2_15.bin */
        {0xb5548f17, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* sf2_17.bin */
        {0x14b84312, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* sf2_14.bin */
        {0x5e9cd89a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* sf2_16.bin */
        {0x994bfa58, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* sf2_25.bin */
        {0x3e66ad9d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* sf2_27.bin */
        {0xc1befaa8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* sf2_24.bin */
        {0x0627c831, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* sf2_26.bin */
        {0xa4823a1b, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_09.bin */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_18.bin */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* sf2_19.bin */
    }, MAPPER_STF29, 10, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_SF2THNDR, 0, 0, DIPS_18},
    /* MAME sf2thndr2 (cps1_10MHz), CPS_B_17 mapper_STF29 */
    {"sf2thndr2", "Street Fighter II: The World Warrior (Thunder Edition, bootleg, set 2)", CPS1_PLAIN, {1024 * K, 6144 * K, 64 * K, 256 * K}, CPSB_17, 23, {
        {0xeec8cbe3, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* 31.bin */
        {0x1c0fc4e1, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* 38.bin */
        {0xa673143d, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* 30.bin */
        {0x4c2ccef7, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* 37.bin */
        {0x4009955e, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* 28.bin */
        {0x8c1f3994, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* 35.bin */
        {0xbb4af315, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 1},  /* 29.bin */
        {0xc02a13eb, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 1},  /* 36.bin */
        {0x22c9cc8e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* sf2_06.bin */
        {0x57213be8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* sf2_08.bin */
        {0xba529b4f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* sf2_05.bin */
        {0x4b1b33a8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* sf2_07.bin */
        {0x2c7e2229, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* sf2_15.bin */
        {0xb5548f17, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* sf2_17.bin */
        {0x14b84312, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* sf2_14.bin */
        {0x5e9cd89a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* sf2_16.bin */
        {0x994bfa58, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* sf2_25.bin */
        {0x3e66ad9d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* sf2_27.bin */
        {0xc1befaa8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* sf2_24.bin */
        {0x0627c831, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* sf2_26.bin */
        {0xa4823a1b, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_09.bin */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sf2_18.bin */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* sf2_19.bin */
    }, MAPPER_STF29, 10, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_SF2THNDR, 0, 0, DIPS_18},
    /* MAME sf2rules (cps1_10MHz), HACK_B_1 mapper_S9263B */
    {"sf2rules", "Street Fighter II: The World Warrior (bootleg with rules screen)", CPS1_PLAIN, {1024 * K, 6144 * K, 64 * K, 256 * K}, HACK_B_1, 24, {
        {0xfff85f9b, 512 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* prh2.u222 */
        {0x65c28bc9, 512 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* prl1.u196 */
        {0xa258de13, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0x080000, 0},  /* ycecmkr001.u70 */
        {0xa258de13, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0x080000, 0x080000, 0},  /* ycecmkr001.u70 */
        {0xc781bf87, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0x080000, 0},  /* ycecmkr003.u69 */
        {0xc781bf87, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0x080000, 0x080000, 0},  /* ycecmkr003.u69 */
        {0x5726cab8, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0x080000, 0},  /* ycecmkr002.u68 */
        {0x5726cab8, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0x080000, 0x080000, 0},  /* ycecmkr002.u68 */
        {0xbc90c12f, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0x080000, 0},  /* ycecdwc011.u64 */
        {0xbc90c12f, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0x080000, 0x080000, 0},  /* ycecdwc011.u64 */
        {0x187667cc, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0x080000, 0},  /* ycecdwc012.u19 */
        {0x187667cc, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0x080000, 0x080000, 0},  /* ycecdwc012.u19 */
        {0x5b585071, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0x080000, 0},  /* ycecdwc013.u18 */
        {0x5b585071, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0x080000, 0x080000, 0},  /* ycecdwc013.u18 */
        {0x6de44671, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400004, 0, 0x010000, 0},  /* grp1.u31 */
        {0x6de44671, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400000, 0x010000, 0x010000, 0},  /* grp1.u31 */
        {0xe8f14362, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400006, 0, 0x010000, 0},  /* grp3.u29 */
        {0xe8f14362, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400002, 0x010000, 0x010000, 0},  /* grp3.u29 */
        {0xbf0cd819, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400005, 0, 0x010000, 0},  /* grp2.u30 */
        {0xbf0cd819, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400001, 0x010000, 0x010000, 0},  /* grp2.u30 */
        {0x76f9f91f, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400007, 0, 0x010000, 0},  /* grp4.u28 */
        {0x76f9f91f, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400003, 0x010000, 0x010000, 0},  /* grp4.u28 */
        {0xa4823a1b, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sound.u191 */
        {0x6cfffb11, 256 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* voice.u210 */
    }, MAPPER_S9263B, 10, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_SF2HACK, 0, 0x41, DIPS_18},
    /* MAME 3wonders (cps1_10MHz), CPS_B_21_BT1 mapper_RT24B */
    {"3wonders", "Three Wonders (World 910520)", CPS1_PLAIN, {1024 * K, 4096 * K, 64 * K, 256 * K}, CPSB_21_BT1, 19, {
        {0xef5b8b33, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* rte_30a.11f */
        {0x7d705529, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* rte_35a.11h */
        {0x32835e5e, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* rte_31a.12f */
        {0x7637975f, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* rte_36a.12h */
        {0x054137c8, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* rt_28a.9f */
        {0x7264cb1b, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* rt_33a.9h */
        {0xcddaa919, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* rte_29a.10f */
        {0xed52e7e5, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* rte_34a.10h */
        {0x86aef804, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* rt-5m.7a */
        {0x4f057110, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 0},  /* rt-7m.9a */
        {0x902489d0, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* rt-1m.3a */
        {0xe35ce720, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* rt-3m.5a */
        {0x13cb0e7c, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 0},  /* rt-6m.8a */
        {0x1f055014, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 0},  /* rt-8m.10a */
        {0xe9a034f4, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 0},  /* rt-2m.4a */
        {0xdf0eea8b, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 0},  /* rt-4m.6a */
        {0xabfca165, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* rt_9.12b */
        {0x26b211ab, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* rt_18.11c */
        {0xdbe64ad0, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 0},  /* rt_19.12c */
    }, MAPPER_RT24B, 10, {0xFF, 0x9A, 0x99}, CPS1_NONE, CPS1_NONE, NULL, 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_20},
    /* MAME 3wondersr1 (cps1_10MHz), CPS_B_21_BT1 mapper_RT24B */
    {"3wondersr1", "Three Wonders (World 910513)", CPS1_PLAIN, {1024 * K, 4096 * K, 64 * K, 256 * K}, CPSB_21_BT1, 19, {
        {0x0d541519, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* rte_30.11f */
        {0x73dd0e20, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* rte_35.11h */
        {0x33e0337d, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* rte_31.12f */
        {0xa8865243, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* rte_36.12h */
        {0x054137c8, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 1},  /* rte_28.9f */
        {0x7264cb1b, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 1},  /* rte_33.9h */
        {0x9a8df1e4, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* rte_29.10f */
        {0x6348a79d, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* rte_34.10h */
        {0x86aef804, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* rt-5m.7a */
        {0x4f057110, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* rt-7m.9a */
        {0x902489d0, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* rt-1m.3a */
        {0xe35ce720, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* rt-3m.5a */
        {0x13cb0e7c, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* rt-6m.8a */
        {0x1f055014, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* rt-8m.10a */
        {0xe9a034f4, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* rt-2m.4a */
        {0xdf0eea8b, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* rt-4m.6a */
        {0x7d5a77a7, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* rt_9.12b */
        {0xf6dc0d3d, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* rt_18.11c */
        {0xdbe64ad0, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* rt_19.12c */
    }, MAPPER_RT24B, 10, {0xFF, 0x9A, 0x99}, CPS1_NONE, CPS1_NONE, "3wonders", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_20},
    /* MAME 3wondersu (cps1_10MHz), CPS_B_21_BT1 mapper_RT24B */
    {"3wondersu", "Three Wonders (USA 910520)", CPS1_PLAIN, {1024 * K, 4096 * K, 64 * K, 256 * K}, CPSB_21_BT1, 19, {
        {0x0b156fd8, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* rtu_30a.11f */
        {0x57350bf4, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* rtu_35a.11h */
        {0x0e723fcc, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* rtu_31a.12f */
        {0x523a45dc, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* rtu_36a.12h */
        {0x054137c8, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 1},  /* rt_28a.9f */
        {0x7264cb1b, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 1},  /* rt_33a.9h */
        {0x37ba3e20, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* rtu_29a.10f */
        {0xf99f46c0, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* rtu_34a.10h */
        {0x86aef804, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* rt-5m.7a */
        {0x4f057110, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* rt-7m.9a */
        {0x902489d0, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* rt-1m.3a */
        {0xe35ce720, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* rt-3m.5a */
        {0x13cb0e7c, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* rt-6m.8a */
        {0x1f055014, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* rt-8m.10a */
        {0xe9a034f4, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* rt-2m.4a */
        {0xdf0eea8b, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* rt-4m.6a */
        {0xabfca165, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* rt_9.12b */
        {0x26b211ab, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* rt_18.11c */
        {0xdbe64ad0, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* rt_19.12c */
    }, MAPPER_RT24B, 10, {0xFF, 0x9A, 0x99}, CPS1_NONE, CPS1_NONE, "3wonders", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_20},
    /* MAME wonder3 (cps1_10MHz), CPS_B_21_BT1 mapper_RT22B */
    {"wonder3", "Wonder 3 (Japan 910520)", CPS1_PLAIN, {1024 * K, 4096 * K, 64 * K, 256 * K}, CPSB_21_BT1, 43, {
        {0xe3741247, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* rtj_36.12f */
        {0xb4baa117, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* rtj_42.12h */
        {0xa1f677b0, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* rtj_37.13f */
        {0x85337a47, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* rtj_43.13h */
        {0x054137c8, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 1},  /* rt_34.10f */
        {0x7264cb1b, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 1},  /* rt_40.10h */
        {0xe72f9ea3, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* rtj_35.11f */
        {0xa11ee998, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* rtj_41.11h */
        {0x2c40e480, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000000, 0, 0, 0},  /* rt_09.4b */
        {0x3e11f8cd, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000001, 0, 0, 0},  /* rt_01.4a */
        {0x51009117, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000002, 0, 0, 0},  /* rt_13.9b */
        {0x283fd470, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000003, 0, 0, 0},  /* rt_05.9a */
        {0xee4484ce, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000004, 0, 0, 0},  /* rt_24.5e */
        {0xe5dcddeb, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000005, 0, 0, 0},  /* rt_17.5c */
        {0xb2940c2d, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000006, 0, 0, 0},  /* rt_38.8h */
        {0x08e2b758, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000007, 0, 0, 0},  /* rt_32.8f */
        {0xe3f3ff94, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100000, 0, 0, 0},  /* rt_10.5b */
        {0xfcffd73c, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100001, 0, 0, 0},  /* rt_02.5a */
        {0x5c546d9a, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100002, 0, 0, 0},  /* rt_14.10b */
        {0xd9650bc4, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100003, 0, 0, 0},  /* rt_06.10a */
        {0x11b28831, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100004, 0, 0, 0},  /* rt_25.7e */
        {0xce1afb7c, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100005, 0, 0, 0},  /* rt_18.7c */
        {0xea7ac9ee, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100006, 0, 0, 0},  /* rt_39.9h */
        {0xd6a99384, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100007, 0, 0, 0},  /* rt_33.9f */
        {0x04f3c298, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200000, 0, 0, 0},  /* rt_11.7b */
        {0x98087e08, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200001, 0, 0, 0},  /* rt_03.7a */
        {0xb6aba565, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200002, 0, 0, 0},  /* rt_15.11b */
        {0xc62defa1, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200003, 0, 0, 0},  /* rt_07.11a */
        {0x532f542e, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200004, 0, 0, 0},  /* rt_26.8e */
        {0x1f0f72bd, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200005, 0, 0, 0},  /* rt_19.8c */
        {0x6064e499, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200006, 0, 0, 0},  /* rt_28.10e */
        {0x20012ddc, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200007, 0, 0, 0},  /* rt_21.10c */
        {0xe54664cc, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300000, 0, 0, 0},  /* rt_12.8b */
        {0x4d7b9a1a, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300001, 0, 0, 0},  /* rt_04.8a */
        {0x37c96cfc, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300002, 0, 0, 0},  /* rt_16.12b */
        {0x75f4975b, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300003, 0, 0, 0},  /* rt_08.12a */
        {0xec6edc0f, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300004, 0, 0, 0},  /* rt_27.9e */
        {0x4fe52659, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300005, 0, 0, 0},  /* rt_20.9c */
        {0x8fa77f9f, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300006, 0, 0, 0},  /* rt_29.11e */
        {0x228a0d4a, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300007, 0, 0, 0},  /* rt_22.11c */
        {0xabfca165, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* rt_23.13b */
        {0x26b211ab, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* rt_30.12c */
        {0xdbe64ad0, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* rt_31.13c */
    }, MAPPER_RT22B, 10, {0xFF, 0x9A, 0x99}, CPS1_NONE, CPS1_NONE, "3wonders", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_20},
    /* MAME 3wondersb (cps1_10MHz), CPS_B_21_BT1 mapper_RT24B */
    {"3wondersb", "Three Wonders (bootleg)", CPS1_PLAIN, {1024 * K, 4096 * K, 64 * K, 256 * K}, CPSB_21_BT1, 12, {
        {0x47887cf3, 512 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* 274001.4 */
        {0xe79eacb3, 512 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* 274001.3 */
        {0x47cf8dfb, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000000, 0, 0, 0},  /* 274001.12 */
        {0x3bc2ef5e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000001, 0, 0, 0},  /* 274001.8 */
        {0xa0d27605, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000002, 0, 0, 0},  /* 274001.10 */
        {0x312d790c, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000003, 0, 0, 0},  /* 274001.6 */
        {0x8112bbb4, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000004, 0, 0, 0},  /* 274001.11 */
        {0x58307167, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000005, 0, 0, 0},  /* 274001.7 */
        {0xcb73759d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000006, 0, 0, 0},  /* 274001.9 */
        {0x3f765ae8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000007, 0, 0, 0},  /* 274001.5 */
        {0xabfca165, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* 27512.2 */
        {0x3c4348cf, 256 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* 27020.1 */
    }, MAPPER_RT24B, 10, {0xFF, 0x9A, 0x99}, 0x36, CPS1_NONE, "3wonders", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0x88, DIPS_20},
    /* MAME 3wondersh (cps1_10MHz), HACK_B_2 mapper_RT24B */
    {"3wondersh", "Three Wonders (hack)", CPS1_PLAIN, {1024 * K, 4096 * K, 64 * K, 256 * K}, HACK_B_2, 27, {
        {0xe6071884, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* 22.bin */
        {0xa28447b7, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* 26.bin */
        {0xfd3d6509, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* 23.bin */
        {0x999cba3d, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* 27.bin */
        {0x054137c8, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 1},  /* rt_28a.9f */
        {0x7264cb1b, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 1},  /* rt_33a.9h */
        {0xcddaa919, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 1},  /* rte_29a.10f */
        {0xed52e7e5, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 1},  /* rte_34a.10h */
        {0xc997bca2, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000000, 0, 0, 0},  /* 16.bin */
        {0x3eea321a, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000001, 0, 0, 0},  /* 6.bin */
        {0x98acdfd4, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000002, 0, 0, 0},  /* 18.bin */
        {0xdc9ca6f9, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000003, 0, 0, 0},  /* 8.bin */
        {0x0d8a6007, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000004, 0, 0, 0},  /* 12.bin */
        {0xd75563b9, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000005, 0, 0, 0},  /* 2.bin */
        {0x84369a28, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000006, 0, 0, 0},  /* 14.bin */
        {0xd4831578, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000007, 0, 0, 0},  /* 4.bin */
        {0x040edff5, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200000, 0, 0, 0},  /* 17.bin */
        {0xc7c0468c, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200001, 0, 0, 0},  /* 7.bin */
        {0x9fef114f, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200002, 0, 0, 0},  /* 19.bin */
        {0x48cbfba5, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200003, 0, 0, 0},  /* 9.bin */
        {0x8fc3d7d1, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200004, 0, 0, 0},  /* 13.bin */
        {0xc65e9a86, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200005, 0, 0, 0},  /* 3.bin */
        {0xf239341a, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200006, 0, 0, 0},  /* 15.bin */
        {0x947ac944, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200007, 0, 0, 0},  /* 5.bin */
        {0xabfca165, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* rt_9.12b */
        {0x26b211ab, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* rt_18.11c */
        {0xdbe64ad0, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* rt_19.12c */
    }, MAPPER_RT24B, 10, {0xFF, 0x9A, 0x99}, CPS1_NONE, CPS1_NONE, "3wonders", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_20},
    /* MAME kod (cps1_10MHz), CPS_B_21_BT2 mapper_KD29B */
    {"kod", "The King of Dragons (World 910805)", CPS1_PLAIN, {1024 * K, 4096 * K, 64 * K, 256 * K}, CPSB_21_BT2, 19, {
        {0xfcb5efe2, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* kde_30a.11e */
        {0xf22e5266, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* kde_37a.11f */
        {0xc710d722, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* kde_31a.12e */
        {0x57d6ed3a, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* kde_38a.12f */
        {0x9367bcd9, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* kd_28.9e */
        {0x4ca6a48a, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* kd_35.9f */
        {0x0360fa72, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* kd_29.10e */
        {0x95a3cef8, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* kd_36a.10f */
        {0xe45b8701, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* kd-5m.4a */
        {0xa7750322, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 0},  /* kd-7m.6a */
        {0x5f74bf78, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* kd-1m.3a */
        {0x5e5303bf, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* kd-3m.5a */
        {0x113358f3, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 0},  /* kd-6m.4c */
        {0x38853c44, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 0},  /* kd-8m.6c */
        {0x9ef36604, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 0},  /* kd-2m.3c */
        {0x402b9b4f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 0},  /* kd-4m.5c */
        {0xbac6ec26, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* kd_9.12a */
        {0x4c63181d, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* kd_18.11c */
        {0x92941b80, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 0},  /* kd_19.12c */
    }, MAPPER_KD29B, 10, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, NULL, 0, -1, CPS1_EXTRA_P3, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_21},
    /* MAME kodr1 (cps1_10MHz), CPS_B_21_BT2 mapper_KD29B */
    {"kodr1", "The King of Dragons (World 910711)", CPS1_PLAIN, {1024 * K, 4096 * K, 64 * K, 256 * K}, CPSB_21_BT2, 19, {
        {0xc7414fd4, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* kde_30.11e */
        {0xa5bf40d2, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* kde_37.11f */
        {0x1fffc7bd, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* kde_31.12e */
        {0x89e57a82, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* kde_38.12f */
        {0x9367bcd9, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 1},  /* kde_28.9e */
        {0x4ca6a48a, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 1},  /* kde_35.9f */
        {0x6a0ba878, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* kde_29.10e */
        {0xb509b39d, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* kde_36.10f */
        {0xe45b8701, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* kd-5m.4a */
        {0xa7750322, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* kd-7m.6a */
        {0x5f74bf78, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* kd-1m.3a */
        {0x5e5303bf, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* kd-3m.5a */
        {0x113358f3, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* kd-6m.4c */
        {0x38853c44, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* kd-8m.6c */
        {0x9ef36604, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* kd-2m.3c */
        {0x402b9b4f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* kd-4m.5c */
        {0xf5514510, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* kd_9.12a */
        {0x69ecb2c8, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* kd_18.11c */
        {0x02d851c1, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 0},  /* kd_19.12c */
    }, MAPPER_KD29B, 10, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "kod", 0, -1, CPS1_EXTRA_P3, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_22},
    /* MAME kodr2 (cps1_10MHz), CPS_B_21_BT2 mapper_KD29B */
    {"kodr2", "The King of Dragons (World 910731)", CPS1_PLAIN, {1024 * K, 4096 * K, 64 * K, 256 * K}, CPSB_21_BT2, 19, {
        {0xf8dc4ce3, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* kde_30.11e */
        {0xd1276c1c, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* kde_37.11f */
        {0x309debd8, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* kde_31.12e */
        {0x76cd5738, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* kde_38.12f */
        {0x9367bcd9, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 1},  /* kd_28.9e */
        {0x4ca6a48a, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 1},  /* kd_35.9f */
        {0x0360fa72, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 1},  /* kd_29.10e */
        {0x3c66c32b, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* kd_36.10f */
        {0xe45b8701, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* kd-5m.4a */
        {0xa7750322, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* kd-7m.6a */
        {0x5f74bf78, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* kd-1m.3a */
        {0x5e5303bf, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* kd-3m.5a */
        {0x113358f3, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* kd-6m.4c */
        {0x38853c44, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* kd-8m.6c */
        {0x9ef36604, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* kd-2m.3c */
        {0x402b9b4f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* kd-4m.5c */
        {0xbac6ec26, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* kd_9.12a */
        {0x4c63181d, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* kd_18.11c */
        {0x92941b80, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* kd_19.12c */
    }, MAPPER_KD29B, 10, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "kod", 0, -1, CPS1_EXTRA_P3, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_22},
    /* MAME kodu (cps1_10MHz), CPS_B_21_BT2 mapper_KD29B */
    {"kodu", "The King of Dragons (USA 910910)", CPS1_PLAIN, {1024 * K, 4096 * K, 64 * K, 256 * K}, CPSB_21_BT2, 19, {
        {0x825817f9, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* kdu_30b.11e */
        {0xd2422dfb, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* kdu_37b.11f */
        {0x9af36039, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* kdu_31b.12e */
        {0xbe8405a1, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* kdu_38b.12f */
        {0x9367bcd9, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 1},  /* kdu_28.9e */
        {0x4ca6a48a, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 1},  /* kdu_35.9f */
        {0x0360fa72, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 1},  /* kdu_29.10e */
        {0x95a3cef8, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 1},  /* kdu_36a.10f */
        {0xe45b8701, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* kd-5m.4a */
        {0xa7750322, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* kd-7m.6a */
        {0x5f74bf78, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* kd-1m.3a */
        {0x5e5303bf, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* kd-3m.5a */
        {0x113358f3, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* kd-6m.4c */
        {0x38853c44, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* kd-8m.6c */
        {0x9ef36604, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* kd-2m.3c */
        {0x402b9b4f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* kd-4m.5c */
        {0xbac6ec26, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* kd_09.12a */
        {0x4c63181d, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* kd_18.11c */
        {0x92941b80, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* kd_19.12c */
    }, MAPPER_KD29B, 10, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "kod", 0, -1, CPS1_EXTRA_P3, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_21},
    /* MAME kodj (cps1_10MHz), CPS_B_21_BT2 mapper_KD29B */
    {"kodj", "The King of Dragons (Japan 910805, B-Board 90629B-3)", CPS1_PLAIN, {1024 * K, 4096 * K, 64 * K, 256 * K}, CPSB_21_BT2, 16, {
        {0xebc788ad, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* kdj_30a.11e */
        {0xe55c3529, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* kdj_37a.11f */
        {0xc710d722, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 1},  /* kdj_31a.12e */
        {0x57d6ed3a, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 1},  /* kdj_38a.12f */
        {0x9bd7ad4b, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* kd_33.6f */
        {0xe45b8701, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* kd_06.8a */
        {0xa7750322, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* kd_08.10a */
        {0x5f74bf78, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* kd_05.7a */
        {0x5e5303bf, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* kd_07.9a */
        {0x113358f3, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* kd_15.8c */
        {0x38853c44, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* kd_17.10c */
        {0x9ef36604, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* kd_14.7c */
        {0x402b9b4f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* kd_16.9c */
        {0xbac6ec26, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* kd_09.12a */
        {0x4c63181d, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* kd_18.11c */
        {0x92941b80, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* kd_19.12c */
    }, MAPPER_KD29B, 10, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "kod", 0, -1, CPS1_EXTRA_P3, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_21},
    /* MAME kodja (cps1_10MHz), CPS_B_21_BT2 mapper_KD22B */
    {"kodja", "The King of Dragons (Japan 910805, B-Board 89625B-1)", CPS1_PLAIN, {1024 * K, 4096 * K, 64 * K, 256 * K}, CPSB_21_BT2, 43, {
        {0xebc788ad, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* kdj_36a.12f */
        {0xe55c3529, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* kdj_42a.12h */
        {0xc710d722, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 1},  /* kdj_37a.13f */
        {0x57d6ed3a, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 1},  /* kdj_43a.13h */
        {0x9367bcd9, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 1},  /* kd_34.10f */
        {0x4ca6a48a, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 1},  /* kd_40.10h */
        {0x0360fa72, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 1},  /* kd_35.11f */
        {0x95a3cef8, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 1},  /* kd_41a.11h */
        {0x401a98e3, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000000, 0, 0, 0},  /* kd_9.4b */
        {0x5894399a, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000001, 0, 0, 0},  /* kd_1.4a */
        {0xb6685131, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000002, 0, 0, 0},  /* kd_13.9b */
        {0xc29b9ab3, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000003, 0, 0, 0},  /* kd_5.9a */
        {0x97008fdb, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000004, 0, 0, 0},  /* kd_24.5e */
        {0xdc9a83d3, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000005, 0, 0, 0},  /* kd_17.5c */
        {0x9c3dd2d1, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000006, 0, 0, 0},  /* kd_38.8h */
        {0x1b2a802a, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000007, 0, 0, 0},  /* kd_32.8f */
        {0xe788ae96, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100000, 0, 0, 0},  /* kd_10.5b */
        {0xb022e3e3, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100001, 0, 0, 0},  /* kd_2.5a */
        {0x4840c5ef, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100002, 0, 0, 0},  /* kd_14.10b */
        {0x519faee4, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100003, 0, 0, 0},  /* kd_6.10a */
        {0x5d0fa853, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100004, 0, 0, 0},  /* kd_25.7e */
        {0x6ad3b2bb, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100005, 0, 0, 0},  /* kd_18.7c */
        {0xd7920213, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100006, 0, 0, 0},  /* kd_39.9h */
        {0x65c2bed6, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100007, 0, 0, 0},  /* kd_33.9f */
        {0x147e3310, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200000, 0, 0, 0},  /* kd_11.7b */
        {0x5d18bc83, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200001, 0, 0, 0},  /* kd_3.7a */
        {0x57359746, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200002, 0, 0, 0},  /* kd_15.11b */
        {0x7fe03079, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200003, 0, 0, 0},  /* kd_7.11a */
        {0x57e5fab5, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200004, 0, 0, 0},  /* kd_26.8e */
        {0xb1f30f7c, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200005, 0, 0, 0},  /* kd_19.8c */
        {0x3a424135, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200006, 0, 0, 0},  /* kd_28.10e */
        {0xce10d2c3, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200007, 0, 0, 0},  /* kd_21.10c */
        {0xa6042aa2, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300000, 0, 0, 0},  /* kd_12.8b */
        {0x0ce0ba30, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300001, 0, 0, 0},  /* kd_4.8a */
        {0x63dcb7e0, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300002, 0, 0, 0},  /* kd_16.12b */
        {0xc69b77ae, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300003, 0, 0, 0},  /* kd_8.12a */
        {0x40d7bfed, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300004, 0, 0, 0},  /* kd_27.9e */
        {0x01c1f399, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300005, 0, 0, 0},  /* kd_20.9c */
        {0xa1eeac03, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300006, 0, 0, 0},  /* kd_29.11e */
        {0x5ade98eb, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300007, 0, 0, 0},  /* kd_22.11c */
        {0xbac6ec26, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* kd_23.13b */
        {0x4c63181d, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* kd_30.12c */
        {0x92941b80, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* kd_31.13c */
    }, MAPPER_KD22B, 10, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "kod", 0, -1, CPS1_EXTRA_P3, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_21},
    /* MAME captcomm (cps1_10MHz), CPS_B_21_BT3 mapper_CC63B */
    {"captcomm", "Captain Commando (World 911202)", CPS1_PLAIN, {1280 * K, 4096 * K, 64 * K, 256 * K}, CPSB_21_BT3, 15, {
        {0x42c814c5, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* cce_23f.8f */
        {0x0fd34195, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* cc_22f.7f */
        {0x3a794f25, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x100000, 0, 0, 0},  /* cc_24f.9e */
        {0xfc3c2906, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x100001, 0, 0, 0},  /* cc_28f.9f */
        {0x7261d8ba, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* cc-5m.3a */
        {0x6a60f949, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 0},  /* cc-7m.5a */
        {0x00637302, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* cc-1m.4a */
        {0xcc87cf61, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* cc-3m.6a */
        {0x28718bed, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 0},  /* cc-6m.7a */
        {0xd4acc53a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 0},  /* cc-8m.9a */
        {0x0c69f151, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 0},  /* cc-2m.8a */
        {0x1f9ebb97, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 0},  /* cc-4m.10a */
        {0x698e8b58, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* cc_09.11a */
        {0x6de2c2db, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* cc_18.11c */
        {0xb99091ae, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 0},  /* cc_19.12c */
    }, MAPPER_CC63B, 10, {0xFF, 0xF4, 0x9F}, 0x36, 0x38, NULL, 0, -1, CPS1_EXTRA_P4, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_23},
    /* MAME captcommr1 (cps1_10MHz), CPS_B_21_BT3 mapper_CC63B */
    {"captcommr1", "Captain Commando (World 911014)", CPS1_PLAIN, {1280 * K, 4096 * K, 64 * K, 256 * K}, CPSB_21_BT3, 15, {
        {0x19c58ece, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* cce_23d.8f */
        {0xa91949b7, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* cc_22d.7f */
        {0x680e543f, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x100000, 0, 0, 0},  /* cc_24d.9e */
        {0x8820039f, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x100001, 0, 0, 0},  /* cc_28d.9f */
        {0x7261d8ba, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* cc-5m.3a */
        {0x6a60f949, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* cc-7m.5a */
        {0x00637302, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* cc-1m.4a */
        {0xcc87cf61, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* cc-3m.6a */
        {0x28718bed, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* cc-6m.7a */
        {0xd4acc53a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* cc-8m.9a */
        {0x0c69f151, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* cc-2m.8a */
        {0x1f9ebb97, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* cc-4m.10a */
        {0x698e8b58, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* cc_09.11a */
        {0x6de2c2db, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* cc_18.11c */
        {0xb99091ae, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* cc_19.12c */
    }, MAPPER_CC63B, 10, {0xFF, 0xF4, 0x9F}, 0x36, 0x38, "captcomm", 0, -1, CPS1_EXTRA_P4, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_23},
    /* MAME captcommu (cps1_10MHz), CPS_B_21_BT3 mapper_CC63B */
    {"captcommu", "Captain Commando (USA 910928)", CPS1_PLAIN, {1280 * K, 4096 * K, 64 * K, 256 * K}, CPSB_21_BT3, 15, {
        {0x03da44fd, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* ccu_23b.8f */
        {0x9b82a052, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* ccu_22c.7f */
        {0x84ff99b2, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x100000, 0, 0, 0},  /* ccu_24b.9e */
        {0xfbcec223, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x100001, 0, 0, 0},  /* ccu_28b.9f */
        {0x7261d8ba, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* cc-5m.3a */
        {0x6a60f949, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* cc-7m.5a */
        {0x00637302, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* cc-1m.4a */
        {0xcc87cf61, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* cc-3m.6a */
        {0x28718bed, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* cc-6m.7a */
        {0xd4acc53a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* cc-8m.9a */
        {0x0c69f151, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* cc-2m.8a */
        {0x1f9ebb97, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* cc-4m.10a */
        {0x698e8b58, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ccu_09.11a */
        {0x6de2c2db, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ccu_18.11c */
        {0xb99091ae, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* ccu_19.12c */
    }, MAPPER_CC63B, 10, {0xFF, 0xF4, 0x9F}, 0x36, 0x38, "captcomm", 0, -1, CPS1_EXTRA_P4, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_23},
    /* MAME captcommj (cps1_10MHz), CPS_B_21_BT3 mapper_CC63B */
    {"captcommj", "Captain Commando (Japan 911202)", CPS1_PLAIN, {1280 * K, 4096 * K, 64 * K, 256 * K}, CPSB_21_BT3, 15, {
        {0x5b482b62, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* ccj_23f.8f */
        {0x0fd34195, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 1},  /* ccj_22f.7f */
        {0x3a794f25, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x100000, 0, 0, 1},  /* ccj_24f.9e */
        {0xfc3c2906, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x100001, 0, 0, 1},  /* ccj_28f.9f */
        {0x7261d8ba, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* cc_01.3a */
        {0x6a60f949, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* cc_02.4a */
        {0x00637302, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* cc_03.5a */
        {0xcc87cf61, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* cc_04.6a */
        {0x28718bed, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* cc_05.7a */
        {0xd4acc53a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* cc_06.8a */
        {0x0c69f151, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* cc_07.9a */
        {0x1f9ebb97, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* cc_08.10a */
        {0x698e8b58, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ccj_09.12a */
        {0x6de2c2db, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ccj_18.11c */
        {0xb99091ae, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* ccj_19.12c */
    }, MAPPER_CC63B, 10, {0xFF, 0xF4, 0x9F}, 0x36, 0x38, "captcomm", 0, -1, CPS1_EXTRA_P4, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_23},
    /* MAME captcommjr1 (cps1_10MHz), CPS_B_21_BT3 mapper_CC63B */
    {"captcommjr1", "Captain Commando (Japan 910928)", CPS1_PLAIN, {1280 * K, 4096 * K, 64 * K, 256 * K}, CPSB_21_BT3, 15, {
        {0xe2a2d80e, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* ccj_23b.8f */
        {0x9b82a052, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* ccj_22c.7f */
        {0x84ff99b2, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x100000, 0, 0, 0},  /* ccj_24b.9e */
        {0xfbcec223, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x100001, 0, 0, 0},  /* ccj_28b.9f */
        {0x7261d8ba, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* cc_01.3a */
        {0x6a60f949, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* cc_02.4a */
        {0x00637302, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* cc_03.5a */
        {0xcc87cf61, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* cc_04.6a */
        {0x28718bed, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* cc_05.7a */
        {0xd4acc53a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* cc_06.8a */
        {0x0c69f151, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* cc_07.9a */
        {0x1f9ebb97, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* cc_08.10a */
        {0x698e8b58, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ccj_09.12a */
        {0x6de2c2db, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ccj_18.11c */
        {0xb99091ae, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* ccj_19.12c */
    }, MAPPER_CC63B, 10, {0xFF, 0xF4, 0x9F}, 0x36, 0x38, "captcomm", 0, -1, CPS1_EXTRA_P4, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_23},
    /* MAME captcommb (cps1_10MHz), CPS_B_21_BT3 mapper_CC63B */
    {"captcommb", "Captain Commando (bootleg)", CPS1_PLAIN, {1536 * K, 4096 * K, 64 * K, 256 * K}, CPSB_21_BT3, 22, {
        {0xcb71ed7a, 512 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* 25.bin */
        {0x47cb2e87, 512 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* 27.bin */
        {0x79794279, 256 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x100000, 0, 0, 0},  /* 24.bin */
        {0xb01077ba, 256 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x100001, 0, 0, 0},  /* 26.bin */
        {0xf863071c, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000000, 0, 0x040000, 0},  /* c91e-01.bin */
        {0xf863071c, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000004, 0x040000, 0x040000, 0},  /* c91e-01.bin */
        {0xf863071c, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200000, 0x080000, 0x040000, 0},  /* c91e-01.bin */
        {0xf863071c, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200004, 0x0C0000, 0x040000, 0},  /* c91e-01.bin */
        {0x4b03c308, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000001, 0, 0x040000, 0},  /* c91e-02.bin */
        {0x4b03c308, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000005, 0x040000, 0x040000, 0},  /* c91e-02.bin */
        {0x4b03c308, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200001, 0x080000, 0x040000, 0},  /* c91e-02.bin */
        {0x4b03c308, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200005, 0x0C0000, 0x040000, 0},  /* c91e-02.bin */
        {0x3383ea96, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000002, 0, 0x040000, 0},  /* c91e-03.bin */
        {0x3383ea96, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000006, 0x040000, 0x040000, 0},  /* c91e-03.bin */
        {0x3383ea96, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200002, 0x080000, 0x040000, 0},  /* c91e-03.bin */
        {0x3383ea96, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200006, 0x0C0000, 0x040000, 0},  /* c91e-03.bin */
        {0xb8e1f4cf, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000003, 0, 0x040000, 0},  /* c91e-04.bin */
        {0xb8e1f4cf, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000007, 0x040000, 0x040000, 0},  /* c91e-04.bin */
        {0xb8e1f4cf, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200003, 0x080000, 0x040000, 0},  /* c91e-04.bin */
        {0xb8e1f4cf, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200007, 0x0C0000, 0x040000, 0},  /* c91e-04.bin */
        {0x698e8b58, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* l.bin */
        {0x096115fb, 256 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* c91e-05.bin */
    }, MAPPER_CC63B, 10, {0xFF, 0xF4, 0x9F}, 0x36, 0x38, "captcomm", 0, -1, CPS1_EXTRA_P4, 0, 0, CPS1_INIT_NONE, 0, 0x43, DIPS_23},
    /* MAME knights (cps1_10MHz), CPS_B_21_BT4 mapper_KR63B */
    {"knights", "Knights of the Round (World 911127)", CPS1_PLAIN, {1024 * K, 4096 * K, 64 * K, 256 * K}, CPSB_21_BT4, 13, {
        {0x1b3997eb, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* kr_23e.8f */
        {0xd0b671a9, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* kr_22.7f */
        {0x9e36c1a4, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* kr-5m.3a */
        {0xc5832cae, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 0},  /* kr-7m.5a */
        {0xf095be2d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* kr-1m.4a */
        {0x179dfd96, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* kr-3m.6a */
        {0x1f4298d2, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 0},  /* kr-6m.7a */
        {0x37fa8751, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 0},  /* kr-8m.9a */
        {0x0200bc3d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 0},  /* kr-2m.8a */
        {0x0bb2b4e7, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 0},  /* kr-4m.10a */
        {0x5e44d9ee, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* kr_09.11a */
        {0xda69d15f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* kr_18.11c */
        {0xbfc654e9, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 0},  /* kr_19.12c */
    }, MAPPER_KR63B, 10, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, NULL, 0, -1, CPS1_EXTRA_P3, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_24},
    /* MAME knightsu (cps1_10MHz), CPS_B_21_BT4 mapper_KR63B */
    {"knightsu", "Knights of the Round (USA 911127)", CPS1_PLAIN, {1024 * K, 4096 * K, 64 * K, 256 * K}, CPSB_21_BT4, 13, {
        {0x252bc2ba, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* kr_23u.8f */
        {0xd0b671a9, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 1},  /* kr_22.7f */
        {0x9e36c1a4, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* kr-5m.3a */
        {0xc5832cae, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* kr-7m.5a */
        {0xf095be2d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* kr-1m.4a */
        {0x179dfd96, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* kr-3m.6a */
        {0x1f4298d2, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* kr-6m.7a */
        {0x37fa8751, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* kr-8m.9a */
        {0x0200bc3d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* kr-2m.8a */
        {0x0bb2b4e7, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* kr-4m.10a */
        {0x5e44d9ee, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* kr_09.11a */
        {0xda69d15f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* kr_18.11c */
        {0xbfc654e9, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* kr_19.12c */
    }, MAPPER_KR63B, 10, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "knights", 0, -1, CPS1_EXTRA_P3, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_24},
    /* MAME knightsj (cps1_10MHz), CPS_B_21_BT4 mapper_KR63B */
    {"knightsj", "Knights of the Round (Japan 911127, B-Board 91634B-2)", CPS1_PLAIN, {1024 * K, 4096 * K, 64 * K, 256 * K}, CPSB_21_BT4, 13, {
        {0xeae7417f, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* kr_23j.8f */
        {0xd0b671a9, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 1},  /* kr_22.7f */
        {0x9e36c1a4, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* kr_01.3a */
        {0xc5832cae, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* kr_02.4a */
        {0xf095be2d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* kr_03.5a */
        {0x179dfd96, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* kr_04.6a */
        {0x1f4298d2, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* kr_05.7a */
        {0x37fa8751, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* kr_06.8a */
        {0x0200bc3d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* kr_07.9a */
        {0x0bb2b4e7, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* kr_08.10a */
        {0x5e44d9ee, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* kr_09.12a */
        {0xda69d15f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* kr_18.11c */
        {0xbfc654e9, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* kr_19.12c */
    }, MAPPER_KR63B, 10, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "knights", 0, -1, CPS1_EXTRA_P3, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_24},
    /* MAME knightsja (cps1_10MHz), CPS_B_21_BT4 mapper_KR22B */
    {"knightsja", "Knights of the Round (Japan 911127, B-Board 89625B-1)", CPS1_PLAIN, {1024 * K, 4096 * K, 64 * K, 256 * K}, CPSB_21_BT4, 43, {
        {0xad3d1a8e, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* krj_36.12f */
        {0xe694a491, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* krj_42.12h */
        {0x85596094, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* krj_37.13f */
        {0x9198bf8f, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* krj_43.13h */
        {0xfe6eb08d, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* kr_34.10f */
        {0x1172806d, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* kr_40.10h */
        {0xf854b020, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* kr_35.11f */
        {0xeb52e78d, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* kr_41.11h */
        {0x08b76e10, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000000, 0, 0, 0},  /* kr_09.4b */
        {0x40cecf5c, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000001, 0, 0, 0},  /* kr_01.4a */
        {0x435aaa03, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000002, 0, 0, 0},  /* kr_13.9b */
        {0x5b8a615b, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000003, 0, 0, 0},  /* kr_05.9a */
        {0xde65153e, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000004, 0, 0, 0},  /* kr_24.5e */
        {0xb171c968, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000005, 0, 0, 0},  /* kr_17.5c */
        {0xf4466bf4, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000006, 0, 0, 0},  /* kr_38.8h */
        {0x87380ddd, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000007, 0, 0, 0},  /* kr_32.8f */
        {0x37006d66, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100000, 0, 0, 0},  /* kr_10.5b */
        {0xb54612e3, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100001, 0, 0, 0},  /* kr_02.5a */
        {0x0ae88766, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100002, 0, 0, 0},  /* kr_14.10b */
        {0xecb1a09a, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100003, 0, 0, 0},  /* kr_06.10a */
        {0x9aace189, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100004, 0, 0, 0},  /* kr_25.7e */
        {0x09fa14a5, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100005, 0, 0, 0},  /* kr_18.7c */
        {0xfd8a9aeb, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100006, 0, 0, 0},  /* kr_39.9h */
        {0x11803e95, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100007, 0, 0, 0},  /* kr_33.9f */
        {0xa967ceb3, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200000, 0, 0, 0},  /* kr_11.7b */
        {0xea10db07, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200001, 0, 0, 0},  /* kr_03.7a */
        {0x8140b83b, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200002, 0, 0, 0},  /* kr_15.11b */
        {0x6af10648, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200003, 0, 0, 0},  /* kr_07.11a */
        {0x8865d86b, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200004, 0, 0, 0},  /* kr_26.8e */
        {0x029f4abe, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200005, 0, 0, 0},  /* kr_19.8c */
        {0x5f84f92f, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200006, 0, 0, 0},  /* kr_28.10e */
        {0x01b35065, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200007, 0, 0, 0},  /* kr_21.10c */
        {0x03d945b1, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300000, 0, 0, 0},  /* kr_12.8b */
        {0xe30c8388, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300001, 0, 0, 0},  /* kr_04.8a */
        {0x40c39d1b, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300002, 0, 0, 0},  /* kr_16.12b */
        {0xd310c9e8, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300003, 0, 0, 0},  /* kr_08.12a */
        {0x3e041444, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300004, 0, 0, 0},  /* kr_27.9e */
        {0xbd4bffb8, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300005, 0, 0, 0},  /* kr_20.9c */
        {0x1387a076, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300006, 0, 0, 0},  /* kr_29.11e */
        {0xfd351922, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x300007, 0, 0, 0},  /* kr_22.11c */
        {0x5e44d9ee, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* kr_23.13b */
        {0xda69d15f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* kr_30.12c */
        {0xbfc654e9, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* kr_31.13c */
    }, MAPPER_KR22B, 10, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "knights", 0, -1, CPS1_EXTRA_P3, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_24},
    /* MAME knightsb2 (cps1_10MHz), HACK_B_4 mapper_KR63B */
    {"knightsb2", "Knights of the Round (bootleg, World 911127)", CPS1_PLAIN, {1024 * K, 4096 * K, 64 * K, 256 * K}, HACK_B_4, 20, {
        {0x95d00a7e, 512 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* left.code.040 */
        {0x5a9d0b64, 512 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* right.code.040 */
        {0x14a15fcd, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000000, 0, 0x040000, 0},  /* spe-a.japan9207d.mask1.801 */
        {0x14a15fcd, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000004, 0x040000, 0x040000, 0},  /* spe-a.japan9207d.mask1.801 */
        {0x14a15fcd, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200000, 0x080000, 0x040000, 0},  /* spe-a.japan9207d.mask1.801 */
        {0x14a15fcd, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200004, 0x0C0000, 0x040000, 0},  /* spe-a.japan9207d.mask1.801 */
        {0x250d2957, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000001, 0, 0x040000, 0},  /* spe-b.japan9207d.mask2.801 */
        {0x250d2957, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000005, 0x040000, 0x040000, 0},  /* spe-b.japan9207d.mask2.801 */
        {0x250d2957, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200001, 0x080000, 0x040000, 0},  /* spe-b.japan9207d.mask2.801 */
        {0x250d2957, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200005, 0x0C0000, 0x040000, 0},  /* spe-b.japan9207d.mask2.801 */
        {0x0721c26d, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000002, 0, 0x040000, 0},  /* spe-c.japan9207d.mask4.801 */
        {0x0721c26d, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000006, 0x040000, 0x040000, 0},  /* spe-c.japan9207d.mask4.801 */
        {0x0721c26d, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200002, 0x080000, 0x040000, 0},  /* spe-c.japan9207d.mask4.801 */
        {0x0721c26d, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200006, 0x0C0000, 0x040000, 0},  /* spe-c.japan9207d.mask4.801 */
        {0xdb97f56a, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000003, 0, 0x040000, 0},  /* spe-d.japan9207d.mask3.801 */
        {0xdb97f56a, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000007, 0x040000, 0x040000, 0},  /* spe-d.japan9207d.mask3.801 */
        {0xdb97f56a, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200003, 0x080000, 0x040000, 0},  /* spe-d.japan9207d.mask3.801 */
        {0xdb97f56a, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200007, 0x0C0000, 0x040000, 0},  /* spe-d.japan9207d.mask3.801 */
        {0x5e44d9ee, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sound.code.512 */
        {0x85f837a0, 256 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* spe-e.japan9208d.snd.mask.020 */
    }, MAPPER_KR63B, 10, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "knights", 0, -1, CPS1_EXTRA_P3, 0, 0, CPS1_INIT_NONE, 0, 0x40, DIPS_24},
    /* MAME sf2ce (cps1_12MHz), CPS_B_21_DEF mapper_S9263B */
    {"sf2ce", "Street Fighter II': Champion Edition (World 920513)", CPS1_PLAIN, {1536 * K, 6144 * K, 64 * K, 256 * K}, CPSB_21_DEF, 18, {
        {0x0aaa1a3a, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* s92e_23b.8f */
        {0x2bbe15ed, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* s92_22b.7f */
        {0x925a7877, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 0},  /* s92_21a.6f */
        {0x03b0d852, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* s92-1m.3a */
        {0x840289ec, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 0},  /* s92-3m.5a */
        {0xcdb5f027, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* s92-2m.4a */
        {0xe2799472, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* s92-4m.6a */
        {0xba8a2761, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 0},  /* s92-5m.7a */
        {0xe584bfb5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 0},  /* s92-7m.9a */
        {0x21e3f87d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 0},  /* s92-6m.8a */
        {0xbefc47df, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 0},  /* s92-8m.10a */
        {0x960687d5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 0},  /* s92-10m.3c */
        {0x978ecd18, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 0},  /* s92-12m.5c */
        {0xd6ec9a0a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 0},  /* s92-11m.4c */
        {0xed2c67f6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 0},  /* s92-13m.6c */
        {0x08f6b60e, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* s92_09.11a */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* s92_18.11c */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 0},  /* s92_19.12c */
    }, MAPPER_S9263B, 12, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, NULL, 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_18},
    /* MAME sf2ceea (cps1_12MHz), CPS_B_21_DEF mapper_S9263B */
    {"sf2ceea", "Street Fighter II': Champion Edition (World 920313)", CPS1_PLAIN, {1536 * K, 6144 * K, 64 * K, 256 * K}, CPSB_21_DEF, 18, {
        {0x3f846b74, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* s92e_23a.8f */
        {0x99f1cca4, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* s92_22a.7f */
        {0x925a7877, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 1},  /* s92_21a.6f */
        {0x03b0d852, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* s92-1m.3a */
        {0x840289ec, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* s92-3m.5a */
        {0xcdb5f027, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* s92-2m.4a */
        {0xe2799472, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* s92-4m.6a */
        {0xba8a2761, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* s92-5m.7a */
        {0xe584bfb5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* s92-7m.9a */
        {0x21e3f87d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* s92-6m.8a */
        {0xbefc47df, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* s92-8m.10a */
        {0x960687d5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* s92-10m.3c */
        {0x978ecd18, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* s92-12m.5c */
        {0xd6ec9a0a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* s92-11m.4c */
        {0xed2c67f6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* s92-13m.6c */
        {0x08f6b60e, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_09.11a */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_18.11c */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* s92_19.12c */
    }, MAPPER_S9263B, 12, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2ce", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_18},
    /* MAME sf2ceec (cps1_12MHz), CPS_B_21_DEF mapper_S9263B */
    {"sf2ceec", "Street Fighter II': Champion Edition (World 920803)", CPS1_PLAIN, {1536 * K, 6144 * K, 64 * K, 256 * K}, CPSB_21_DEF, 18, {
        {0x994b408d, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* s92e_23c.8f */
        {0x5fd8630b, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* s92_22c.7f */
        {0x925a7877, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 1},  /* s92_21a.6f */
        {0x03b0d852, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* s92-1m.3a */
        {0x840289ec, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* s92-3m.5a */
        {0xcdb5f027, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* s92-2m.4a */
        {0xe2799472, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* s92-4m.6a */
        {0xba8a2761, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* s92-5m.7a */
        {0xe584bfb5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* s92-7m.9a */
        {0x21e3f87d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* s92-6m.8a */
        {0xbefc47df, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* s92-8m.10a */
        {0x960687d5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* s92-10m.3c */
        {0x978ecd18, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* s92-12m.5c */
        {0xd6ec9a0a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* s92-11m.4c */
        {0xed2c67f6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* s92-13m.6c */
        {0x08f6b60e, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_09.11a */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_18.11c */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* s92_19.12c */
    }, MAPPER_S9263B, 12, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2ce", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_18},
    /* MAME sf2ceua (cps1_12MHz), CPS_B_21_DEF mapper_S9263B */
    {"sf2ceua", "Street Fighter II': Champion Edition (USA 920313)", CPS1_PLAIN, {1536 * K, 6144 * K, 64 * K, 256 * K}, CPSB_21_DEF, 18, {
        {0xac44415b, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* s92u_23a.8f */
        {0x99f1cca4, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* s92_22a.7f */
        {0x925a7877, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 1},  /* s92_21a.6f */
        {0x03b0d852, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* s92-1m.3a */
        {0x840289ec, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* s92-3m.5a */
        {0xcdb5f027, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* s92-2m.4a */
        {0xe2799472, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* s92-4m.6a */
        {0xba8a2761, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* s92-5m.7a */
        {0xe584bfb5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* s92-7m.9a */
        {0x21e3f87d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* s92-6m.8a */
        {0xbefc47df, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* s92-8m.10a */
        {0x960687d5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* s92-10m.3c */
        {0x978ecd18, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* s92-12m.5c */
        {0xd6ec9a0a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* s92-11m.4c */
        {0xed2c67f6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* s92-13m.6c */
        {0x08f6b60e, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_09.11a */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_18.11c */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* s92_19.12c */
    }, MAPPER_S9263B, 12, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2ce", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_18},
    /* MAME sf2ceub (cps1_12MHz), CPS_B_21_DEF mapper_S9263B */
    {"sf2ceub", "Street Fighter II': Champion Edition (USA 920513)", CPS1_PLAIN, {1536 * K, 6144 * K, 64 * K, 256 * K}, CPSB_21_DEF, 18, {
        {0x996a3015, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* s92u_23b.8f */
        {0x2bbe15ed, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 1},  /* s92_22b.7f */
        {0x925a7877, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 1},  /* s92_21a.6f */
        {0x03b0d852, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* s92-1m.3a */
        {0x840289ec, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* s92-3m.5a */
        {0xcdb5f027, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* s92-2m.4a */
        {0xe2799472, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* s92-4m.6a */
        {0xba8a2761, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* s92-5m.7a */
        {0xe584bfb5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* s92-7m.9a */
        {0x21e3f87d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* s92-6m.8a */
        {0xbefc47df, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* s92-8m.10a */
        {0x960687d5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* s92-10m.3c */
        {0x978ecd18, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* s92-12m.5c */
        {0xd6ec9a0a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* s92-11m.4c */
        {0xed2c67f6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* s92-13m.6c */
        {0x08f6b60e, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_09.11a */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_18.11c */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* s92_19.12c */
    }, MAPPER_S9263B, 12, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2ce", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_18},
    /* MAME sf2ceuc (cps1_12MHz), CPS_B_21_DEF mapper_S9263B */
    {"sf2ceuc", "Street Fighter II': Champion Edition (USA 920803)", CPS1_PLAIN, {1536 * K, 6144 * K, 64 * K, 256 * K}, CPSB_21_DEF, 18, {
        {0x0a8b6aa2, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* s92u_23c.8f */
        {0x5fd8630b, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* s92_22c.7f */
        {0x925a7877, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 1},  /* s92_21a.6f */
        {0x03b0d852, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* s92-1m.3a */
        {0x840289ec, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* s92-3m.5a */
        {0xcdb5f027, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* s92-2m.4a */
        {0xe2799472, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* s92-4m.6a */
        {0xba8a2761, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* s92-5m.7a */
        {0xe584bfb5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* s92-7m.9a */
        {0x21e3f87d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* s92-6m.8a */
        {0xbefc47df, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* s92-8m.10a */
        {0x960687d5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* s92-10m.3c */
        {0x978ecd18, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* s92-12m.5c */
        {0xd6ec9a0a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* s92-11m.4c */
        {0xed2c67f6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* s92-13m.6c */
        {0x08f6b60e, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_09.11a */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_18.11c */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* s92_19.12c */
    }, MAPPER_S9263B, 12, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2ce", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_18},
    /* MAME sf2cet (cps1_12MHz), CPS_B_21_DEF mapper_S9263B */
    {"sf2cet", "Street Fighter II': Champion Edition (Taiwan 920313)", CPS1_PLAIN, {1536 * K, 6144 * K, 64 * K, 256 * K}, CPSB_21_DEF, 18, {
        {0xd7c28ade, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* s92t_23a.8f */
        {0x99f1cca4, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* s92_22a.7f */
        {0x925a7877, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 1},  /* s92_21a.6f */
        {0x03b0d852, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* s92-1m.3a */
        {0x840289ec, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* s92-3m.5a */
        {0xcdb5f027, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* s92-2m.4a */
        {0xe2799472, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* s92-4m.6a */
        {0xba8a2761, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* s92-5m.7a */
        {0xe584bfb5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* s92-7m.9a */
        {0x21e3f87d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* s92-6m.8a */
        {0xbefc47df, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* s92-8m.10a */
        {0x960687d5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* s92-10m.3c */
        {0x978ecd18, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* s92-12m.5c */
        {0xd6ec9a0a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* s92-11m.4c */
        {0xed2c67f6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* s92-13m.6c */
        {0x08f6b60e, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_09.11a */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_18.11c */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* s92_19.12c */
    }, MAPPER_S9263B, 12, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2ce", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_18},
    /* MAME sf2ceja (cps1_12MHz), CPS_B_21_DEF mapper_S9263B */
    {"sf2ceja", "Street Fighter II': Champion Edition (Japan 920322)", CPS1_PLAIN, {1536 * K, 6144 * K, 64 * K, 256 * K}, CPSB_21_DEF, 18, {
        {0x4f42bb5a, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* s92j_23a.8f */
        {0xc4f64bcd, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* s92j_22a.7f */
        {0x925a7877, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 1},  /* s92_21a.6f */
        {0x03b0d852, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* s92_01.3a */
        {0x840289ec, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* s92_02.4a */
        {0xcdb5f027, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* s92_03.5a */
        {0xe2799472, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* s92_04.6a */
        {0xba8a2761, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* s92_05.7a */
        {0xe584bfb5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* s92_06.8a */
        {0x21e3f87d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* s92_07.9a */
        {0xbefc47df, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* s92_08.10a */
        {0x960687d5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* s92_10.3c */
        {0x978ecd18, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* s92_11.4c */
        {0xd6ec9a0a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* s92_12.5c */
        {0xed2c67f6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* s92_13.6c */
        {0x08f6b60e, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_09.12a */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_18.11c */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* s92_19.12c */
    }, MAPPER_S9263B, 12, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2ce", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_25},
    /* MAME sf2cejb (cps1_12MHz), CPS_B_21_DEF mapper_S9263B */
    {"sf2cejb", "Street Fighter II': Champion Edition (Japan 920513)", CPS1_PLAIN, {1536 * K, 6144 * K, 64 * K, 256 * K}, CPSB_21_DEF, 18, {
        {0x140876c5, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* s92j_23b.8f */
        {0x2fbb3bfe, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* s92j_22b.7f */
        {0x925a7877, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 1},  /* s92_21a.6f */
        {0x03b0d852, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* s92_01.3a */
        {0x840289ec, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* s92_02.4a */
        {0xcdb5f027, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* s92_03.5a */
        {0xe2799472, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* s92_04.6a */
        {0xba8a2761, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* s92_05.7a */
        {0xe584bfb5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* s92_06.8a */
        {0x21e3f87d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* s92_07.9a */
        {0xbefc47df, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* s92_08.10a */
        {0x960687d5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* s92_10.3c */
        {0x978ecd18, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* s92_11.4c */
        {0xd6ec9a0a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* s92_12.5c */
        {0xed2c67f6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* s92_13.6c */
        {0x08f6b60e, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_09.12a */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_18.11c */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* s92_19.12c */
    }, MAPPER_S9263B, 12, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2ce", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_25},
    /* MAME sf2cejc (cps1_12MHz), CPS_B_21_DEF mapper_S9263B */
    {"sf2cejc", "Street Fighter II': Champion Edition (Japan 920803)", CPS1_PLAIN, {1536 * K, 6144 * K, 64 * K, 256 * K}, CPSB_21_DEF, 18, {
        {0xf0120635, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* s92j_23c.8f */
        {0x8c0b2ed6, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* s92j_22c.7f */
        {0x925a7877, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 1},  /* s92j_21a.6f */
        {0x03b0d852, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* s92_01.3a */
        {0x840289ec, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* s92_02.4a */
        {0xcdb5f027, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* s92_03.5a */
        {0xe2799472, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* s92_04.6a */
        {0xba8a2761, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* s92_05.7a */
        {0xe584bfb5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* s92_06.8a */
        {0x21e3f87d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* s92_07.9a */
        {0xbefc47df, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* s92_08.10a */
        {0x960687d5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* s92_10.3c */
        {0x978ecd18, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* s92_11.4c */
        {0xd6ec9a0a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* s92_12.5c */
        {0xed2c67f6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* s92_13.6c */
        {0x08f6b60e, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_09.12a */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_18.11c */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* s92_19.12c */
    }, MAPPER_S9263B, 12, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2ce", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_25},
    /* MAME sf2bhh (cps1_12MHz), CPS_B_21_DEF mapper_S9263B */
    {"sf2bhh", "Street Fighter II': Champion Edition (Hung Hsi, bootleg)", CPS1_PLAIN, {1536 * K, 6144 * K, 64 * K, 256 * K}, CPSB_21_DEF, 20, {
        {0x5cf63a9e, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0x040000, 0},  /* 23 */
        {0x5cf63a9e, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x0C0000, 0x040000, 0x040000, 0},  /* 23 */
        {0x3ed72bca, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0x040000, 0},  /* 22 */
        {0x3ed72bca, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x040000, 0x040000, 0x040000, 0},  /* 22 */
        {0x925a7877, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 1},  /* s92_21a.6f */
        {0x03b0d852, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* s92-1m.3a */
        {0x840289ec, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* s92-3m.5a */
        {0xcdb5f027, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* s92-2m.4a */
        {0xe2799472, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* s92-4m.6a */
        {0xba8a2761, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* s92-5m.7a */
        {0xe584bfb5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* s92-7m.9a */
        {0x21e3f87d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* s92-6m.8a */
        {0xbefc47df, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* s92-8m.10a */
        {0x960687d5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* s92-10m.3c */
        {0x978ecd18, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* s92-12m.5c */
        {0xd6ec9a0a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* s92-11m.4c */
        {0xed2c67f6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* s92-13m.6c */
        {0x08f6b60e, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_09.11a */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_18.11c */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* s92_19.12c */
    }, MAPPER_S9263B, 12, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2ce", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_SF2RB, 0, 0, DIPS_26},
    /* MAME sf2cebltw (cps1_12MHz), CPS_B_21_DEF mapper_S9263B */
    {"sf2cebltw", "Street Fighter II': Champion Edition ('Taiwan' bootleg with PAL)", CPS1_PLAIN, {1536 * K, 6144 * K, 64 * K, 256 * K}, CPSB_21_DEF, 24, {
        {0x035ee5d9, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* 27.12e */
        {0x353dbde1, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* 31.12f */
        {0x005b54cc, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* 24.9e */
        {0xc184d26d, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* 28.9f */
        {0x524f5c55, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* 25.10e */
        {0xf06a12f2, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* 29.10f */
        {0x8312d055, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* 26.11e */
        {0xd0580ff2, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* 30.11f */
        {0x925a7877, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 1},  /* s92_21a.5f */
        {0x03b0d852, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* s92_01.bin */
        {0x840289ec, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* s92_02.bin */
        {0xcdb5f027, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* s92_03.bin */
        {0xe2799472, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* s92_04.bin */
        {0xba8a2761, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* s92_05.bin */
        {0xe584bfb5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* s92_06.bin */
        {0x21e3f87d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* s92_07.bin */
        {0xbefc47df, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* s92_08.bin */
        {0x960687d5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* s92_10.bin */
        {0x978ecd18, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* s92_11.bin */
        {0xd6ec9a0a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* s92_12.bin */
        {0xed2c67f6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* s92_13.bin */
        {0x08f6b60e, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_09.bin */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_18.bin */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* s92_19.bin */
    }, MAPPER_S9263B, 12, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2ce", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_26},
    /* MAME sf2rb (cps1_12MHz), CPS_B_21_DEF mapper_S9263B */
    {"sf2rb", "Street Fighter II': Champion Edition (Rainbow, bootleg, set 1)", CPS1_PLAIN, {1536 * K, 6144 * K, 64 * K, 256 * K}, CPSB_21_DEF, 18, {
        {0x450532b0, 512 * K, CPS1_R_MAIN, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* sf2d__23.rom */
        {0xfe9d9cf5, 512 * K, CPS1_R_MAIN, CPS1_LOAD_PLAIN, 0x080000, 0, 0, 0},  /* sf2d__22.rom */
        {0x925a7877, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 1},  /* s92_21a.bin */
        {0x03b0d852, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* s92_01.bin */
        {0x840289ec, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* s92_02.bin */
        {0xcdb5f027, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* s92_03.bin */
        {0xe2799472, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* s92_04.bin */
        {0xba8a2761, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* s92_05.bin */
        {0xe584bfb5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* s92_06.bin */
        {0x21e3f87d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* s92_07.bin */
        {0xbefc47df, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* s92_08.bin */
        {0x960687d5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* s92_10.bin */
        {0x978ecd18, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* s92_11.bin */
        {0xd6ec9a0a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* s92_12.bin */
        {0xed2c67f6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* s92_13.bin */
        {0x08f6b60e, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_09.bin */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_18.bin */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* s92_19.bin */
    }, MAPPER_S9263B, 12, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2ce", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_SF2RB, 0, 0, DIPS_27},
    /* MAME sf2rb2 (cps1_12MHz), CPS_B_21_DEF mapper_S9263B */
    {"sf2rb2", "Street Fighter II': Champion Edition (Rainbow, bootleg, set 2)", CPS1_PLAIN, {1536 * K, 6144 * K, 64 * K, 256 * K}, CPSB_21_DEF, 24, {
        {0x40296ecd, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* 27.bin */
        {0x87954a41, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* 31.bin */
        {0xa6974195, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* 26.bin */
        {0x8141fe32, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* 30.bin */
        {0x9ef8f772, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* 25.bin */
        {0x7d9c479c, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* 29.bin */
        {0x93579684, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* 24.bin */
        {0xff728865, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* 28.bin */
        {0x925a7877, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 1},  /* s92_21a.bin */
        {0x03b0d852, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* s92_01.bin */
        {0x840289ec, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* s92_02.bin */
        {0xcdb5f027, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* s92_03.bin */
        {0xe2799472, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* s92_04.bin */
        {0xba8a2761, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* s92_05.bin */
        {0xe584bfb5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* s92_06.bin */
        {0x21e3f87d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* s92_07.bin */
        {0xbefc47df, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* s92_08.bin */
        {0x960687d5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* s92_10.bin */
        {0x978ecd18, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* s92_11.bin */
        {0xd6ec9a0a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* s92_12.bin */
        {0xed2c67f6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* s92_13.bin */
        {0x08f6b60e, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_09.bin */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_18.bin */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* s92_19.bin */
    }, MAPPER_S9263B, 12, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2ce", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_SF2RB2, 0, 0, DIPS_27},
    /* MAME sf2rb3 (cps1_12MHz), CPS_B_21_DEF mapper_S9263B */
    {"sf2rb3", "Street Fighter II': Champion Edition (Rainbow, bootleg, set 3)", CPS1_PLAIN, {1536 * K, 6144 * K, 64 * K, 256 * K}, CPSB_21_DEF, 18, {
        {0x202f9e50, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* sf2_ce_rb.23 */
        {0x145e5219, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* sf2_ce_rb.22 */
        {0x925a7877, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 1},  /* s92_21a.bin */
        {0x03b0d852, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* s92_01.bin */
        {0x840289ec, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* s92_02.bin */
        {0xcdb5f027, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* s92_03.bin */
        {0xe2799472, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* s92_04.bin */
        {0xba8a2761, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* s92_05.bin */
        {0xe584bfb5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* s92_06.bin */
        {0x21e3f87d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* s92_07.bin */
        {0xbefc47df, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* s92_08.bin */
        {0x960687d5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* s92_10.bin */
        {0x978ecd18, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* s92_11.bin */
        {0xd6ec9a0a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* s92_12.bin */
        {0xed2c67f6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* s92_13.bin */
        {0x08f6b60e, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_09.bin */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_18.bin */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* s92_19.bin */
    }, MAPPER_S9263B, 12, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2ce", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_27},
    /* MAME sf2red (cps1_12MHz), CPS_B_21_DEF mapper_S9263B */
    {"sf2red", "Street Fighter II': Champion Edition (Red Wave, bootleg, set 1)", CPS1_PLAIN, {1536 * K, 6144 * K, 64 * K, 256 * K}, CPSB_21_DEF, 18, {
        {0x40276abb, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* sf2red.23 */
        {0x18daf387, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* sf2red.22 */
        {0x52c486bb, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 0},  /* sf2red.21 */
        {0x03b0d852, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* s92_01.bin */
        {0x840289ec, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* s92_02.bin */
        {0xcdb5f027, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* s92_03.bin */
        {0xe2799472, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* s92_04.bin */
        {0xba8a2761, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* s92_05.bin */
        {0xe584bfb5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* s92_06.bin */
        {0x21e3f87d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* s92_07.bin */
        {0xbefc47df, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* s92_08.bin */
        {0x960687d5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* s92_10.bin */
        {0x978ecd18, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* s92_11.bin */
        {0xd6ec9a0a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* s92_12.bin */
        {0xed2c67f6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* s92_13.bin */
        {0x08f6b60e, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_09.bin */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_18.bin */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* s92_19.bin */
    }, MAPPER_S9263B, 12, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2ce", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_18},
    /* MAME sf2reda (cps1_12MHz), CPS_B_21_DEF mapper_S9263B */
    {"sf2reda", "Street Fighter II': Champion Edition (Red Wave, bootleg, set 2)", CPS1_PLAIN, {1536 * K, 6144 * K, 64 * K, 256 * K}, CPSB_21_DEF, 21, {
        {0x04fff17b, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0x040000, 0},  /* stf champ wave rom 21.6f */
        {0x04fff17b, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x0C0000, 0x040000, 0x040000, 0},  /* stf champ wave rom 21.6f */
        {0xeb265dc7, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0x040000, 0},  /* stf champ wave rom 23.8f */
        {0xeb265dc7, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x140000, 0x040000, 0x040000, 0},  /* stf champ wave rom 23.8f */
        {0x27e80cb1, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0x040000, 0},  /* stf champ wave rom 22.7f */
        {0x27e80cb1, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x040000, 0x040000, 0x040000, 0},  /* stf champ wave rom 22.7f */
        {0x03b0d852, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* s92-1m.3a */
        {0x840289ec, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* s92-3m.5a */
        {0xcdb5f027, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* s92-2m.4a */
        {0xe2799472, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* s92-4m.6a */
        {0xba8a2761, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* s92-5m.7a */
        {0xe584bfb5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* s92-7m.9a */
        {0x21e3f87d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* s92-6m.8a */
        {0xbefc47df, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* s92-8m.10a */
        {0x960687d5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* s92-10m.3c */
        {0x978ecd18, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* s92-12m.5c */
        {0xd6ec9a0a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* s92-11m.4c */
        {0xed2c67f6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* s92-13m.6c */
        {0x08f6b60e, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_09.bin */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_18.bin */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* s92_19.bin */
    }, MAPPER_S9263B, 12, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2ce", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_18},
    /* MAME sf2redp2 (cps1_12MHz), CPS_B_21_DEF mapper_S9263B */
    {"sf2redp2", "Street Fighter II': Champion Edition (Red Wave PtII, bootleg)", CPS1_PLAIN, {1536 * K, 6144 * K, 64 * K, 256 * K}, CPSB_21_DEF, 18, {
        {0x2d3c4f72, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* sf2red.23 */
        {0x18daf387, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* sf2red.22 */
        {0xaaf693b5, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 0},  /* sf2red.21 */
        {0x03b0d852, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* s92_01.bin */
        {0x840289ec, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* s92_02.bin */
        {0xcdb5f027, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* s92_03.bin */
        {0xe2799472, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* s92_04.bin */
        {0xba8a2761, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* s92_05.bin */
        {0xe584bfb5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* s92_06.bin */
        {0x21e3f87d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* s92_07.bin */
        {0xbefc47df, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* s92_08.bin */
        {0x960687d5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* s92_10.bin */
        {0x978ecd18, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* s92_11.bin */
        {0xd6ec9a0a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* s92_12.bin */
        {0xed2c67f6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* s92_13.bin */
        {0x08f6b60e, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_09.bin */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_18.bin */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* s92_19.bin */
    }, MAPPER_S9263B, 12, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2ce", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_18},
    /* MAME sf2v004 (cps1_12MHz), CPS_B_21_DEF mapper_S9263B */
    {"sf2v004", "Street Fighter II': Champion Edition (V004, bootleg)", CPS1_PLAIN, {1536 * K, 6144 * K, 64 * K, 256 * K}, CPSB_21_DEF, 18, {
        {0x52d19f2c, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* sf2v004.23 */
        {0x4b26fde7, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* sf2v004.22 */
        {0x52c486bb, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 0},  /* sf2red.21 */
        {0x03b0d852, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* s92_01.bin */
        {0x840289ec, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* s92_02.bin */
        {0xcdb5f027, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* s92_03.bin */
        {0xe2799472, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* s92_04.bin */
        {0xba8a2761, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* s92_05.bin */
        {0xe584bfb5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* s92_06.bin */
        {0x21e3f87d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* s92_07.bin */
        {0xbefc47df, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* s92_08.bin */
        {0x960687d5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* s92_10.bin */
        {0x978ecd18, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* s92_11.bin */
        {0xd6ec9a0a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* s92_12.bin */
        {0xed2c67f6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* s92_13.bin */
        {0x08f6b60e, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_09.bin */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_18.bin */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* s92_19.bin */
    }, MAPPER_S9263B, 12, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2ce", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_18},
    /* MAME sf2acc (cps1_12MHz), CPS_B_21_DEF mapper_S9263B */
    {"sf2acc", "Street Fighter II': Champion Edition (Accelerator!, bootleg, set 1)", CPS1_PLAIN, {1280 * K, 6144 * K, 64 * K, 256 * K}, CPSB_21_DEF, 18, {
        {0xe7c8c5a6, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* sf2ca_23-c.bin */
        {0x99f1cca4, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* sf2ca_22-c.bin */
        {0xcf7fcc8c, 256 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 0},  /* sf2ca_21-c.bin */
        {0x03b0d852, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* s92_01.bin */
        {0x840289ec, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* s92_02.bin */
        {0xcdb5f027, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* s92_03.bin */
        {0xe2799472, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* s92_04.bin */
        {0xba8a2761, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* s92_05.bin */
        {0xe584bfb5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* s92_06.bin */
        {0x21e3f87d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* s92_07.bin */
        {0xbefc47df, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* s92_08.bin */
        {0x960687d5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* s92_10.bin */
        {0x978ecd18, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* s92_11.bin */
        {0xd6ec9a0a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* s92_12.bin */
        {0xed2c67f6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* s92_13.bin */
        {0x08f6b60e, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_09.bin */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_18.bin */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* s92_19.bin */
    }, MAPPER_S9263B, 12, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2ce", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_18},
    /* MAME sf2acca (cps1_12MHz), CPS_B_21_DEF mapper_S9263B */
    {"sf2acca", "Street Fighter II': Champion Edition (Accelerator!, bootleg, set 2)", CPS1_PLAIN, {1536 * K, 6144 * K, 64 * K, 256 * K}, CPSB_21_DEF, 18, {
        {0x35f9517b, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* 23-c.8f */
        {0x99f1cca4, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* 22-c.7f */
        {0x2ab2034f, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 0},  /* 21-c.6f */
        {0x03b0d852, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* s92_01.bin */
        {0x840289ec, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* s92_02.bin */
        {0xcdb5f027, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* s92_03.bin */
        {0xe2799472, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* s92_04.bin */
        {0xba8a2761, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* s92_05.bin */
        {0xe584bfb5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* s92_06.bin */
        {0x21e3f87d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* s92_07.bin */
        {0xbefc47df, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* s92_08.bin */
        {0x960687d5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* s92_10.bin */
        {0x978ecd18, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* s92_11.bin */
        {0xd6ec9a0a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* s92_12.bin */
        {0xed2c67f6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* s92_13.bin */
        {0x08f6b60e, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_09.bin */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_18.bin */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* s92_19.bin */
    }, MAPPER_S9263B, 12, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2ce", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_18},
    /* MAME sf2accp2 (cps1_12MHz), CPS_B_21_DEF mapper_S9263B */
    {"sf2accp2", "Street Fighter II': Champion Edition (Accelerator Pt.II, bootleg)", CPS1_PLAIN, {1280 * K, 6144 * K, 64 * K, 256 * K}, CPSB_21_DEF, 18, {
        {0x36c3ba2f, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* sf2ca-23.bin */
        {0x0550453d, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* sf2ca-22.bin */
        {0x4c1c43ba, 256 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 0},  /* sf2ca-21.bin */
        {0x03b0d852, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* s92_01.bin */
        {0x840289ec, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* s92_02.bin */
        {0xcdb5f027, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* s92_03.bin */
        {0xe2799472, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* s92_04.bin */
        {0xba8a2761, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* s92_05.bin */
        {0xe584bfb5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* s92_06.bin */
        {0x21e3f87d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* s92_07.bin */
        {0xbefc47df, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* s92_08.bin */
        {0x960687d5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* s92_10.bin */
        {0x978ecd18, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* s92_11.bin */
        {0xd6ec9a0a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* s92_12.bin */
        {0xed2c67f6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* s92_13.bin */
        {0x08f6b60e, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_09.bin */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_18.bin */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* s92_19.bin */
    }, MAPPER_S9263B, 12, {0x7F, 0xE4, 0x9D}, 0x36, CPS1_NONE, "sf2ce", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_28},
    /* MAME sf2amf2 (cps1_12MHz), CPS_B_21_DEF mapper_S9263B */
    {"sf2amf2", "Street Fighter II': Champion Edition (L735 Test Rom, bootleg, set 1)", CPS1_PLAIN, {1536 * K, 6144 * K, 64 * K, 256 * K}, CPSB_21_DEF, 26, {
        {0x03991fba, 512 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* m5m27c401.u222 */
        {0x39f15a1e, 512 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* m5m27c401.u196 */
        {0xaa4d55a6, 256 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x100000, 0, 0, 0},  /* 27020.u221 */
        {0x2bffa6f9, 256 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x100001, 0, 0, 0},  /* 27020.u195 */
        {0xa94a8b19, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0x080000, 0},  /* fun-u70.bin */
        {0xa94a8b19, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0x080000, 0x080000, 0},  /* fun-u70.bin */
        {0x0405f21f, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0x080000, 0},  /* fun-u68.bin */
        {0x0405f21f, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0x080000, 0x080000, 0},  /* fun-u68.bin */
        {0x05dc2043, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0x080000, 0},  /* fun-u69.bin */
        {0x05dc2043, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0x080000, 0x080000, 0},  /* fun-u69.bin */
        {0x055b64f1, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0x080000, 0},  /* fun-u67.bin */
        {0x055b64f1, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0x080000, 0x080000, 0},  /* fun-u67.bin */
        {0x1a518609, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0x080000, 0},  /* fun-u19.bin */
        {0x1a518609, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0x080000, 0x080000, 0},  /* fun-u19.bin */
        {0x84f9354f, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0x080000, 0},  /* fun-u18.bin */
        {0x84f9354f, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0x080000, 0x080000, 0},  /* fun-u18.bin */
        {0x6de44671, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400004, 0, 0x010000, 0},  /* grp1.u31 */
        {0x6de44671, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400000, 0x010000, 0x010000, 0},  /* grp1.u31 */
        {0xe8f14362, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400006, 0, 0x010000, 0},  /* grp3.u29 */
        {0xe8f14362, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400002, 0x010000, 0x010000, 0},  /* grp3.u29 */
        {0xbf0cd819, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400005, 0, 0x010000, 0},  /* grp2.u30 */
        {0xbf0cd819, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400001, 0x010000, 0x010000, 0},  /* grp2.u30 */
        {0x76f9f91f, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400007, 0, 0x010000, 0},  /* grp4.u28 */
        {0x76f9f91f, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400003, 0x010000, 0x010000, 0},  /* grp4.u28 */
        {0xa4823a1b, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* 27512.u191 */
        {0x6cfffb11, 256 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* fun-u210.bin */
    }, MAPPER_S9263B, 12, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2ce", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_SF2HACK, 0, 0x41, DIPS_29},
    /* MAME sf2amf3 (cps1_10MHz), CPS_B_21_DEF mapper_S9263B */
    {"sf2amf3", "Street Fighter II': Champion Edition (L735 Test Rom, bootleg, set 2)", CPS1_PLAIN, {1536 * K, 6144 * K, 64 * K, 256 * K}, CPSB_21_DEF, 26, {
        {0x0d305e8b, 512 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* u222.bin */
        {0x137d8665, 512 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* u196.bin */
        {0x0b3fe5dd, 256 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x100000, 0, 0, 0},  /* u221.bin */
        {0xdbee7b18, 256 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x100001, 0, 0, 0},  /* u195.bin */
        {0xa94a8b19, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0x080000, 0},  /* fun-u70.bin */
        {0xa94a8b19, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0x080000, 0x080000, 0},  /* fun-u70.bin */
        {0x0405f21f, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0x080000, 0},  /* fun-u68.bin */
        {0x0405f21f, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0x080000, 0x080000, 0},  /* fun-u68.bin */
        {0x05dc2043, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0x080000, 0},  /* fun-u69.bin */
        {0x05dc2043, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0x080000, 0x080000, 0},  /* fun-u69.bin */
        {0x055b64f1, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0x080000, 0},  /* fun-u67.bin */
        {0x055b64f1, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0x080000, 0x080000, 0},  /* fun-u67.bin */
        {0x1a518609, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0x080000, 0},  /* fun-u19.bin */
        {0x1a518609, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0x080000, 0x080000, 0},  /* fun-u19.bin */
        {0x84f9354f, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0x080000, 0},  /* fun-u18.bin */
        {0x84f9354f, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0x080000, 0x080000, 0},  /* fun-u18.bin */
        {0x6de44671, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400004, 0, 0x010000, 0},  /* grp1.u31 */
        {0x6de44671, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400000, 0x010000, 0x010000, 0},  /* grp1.u31 */
        {0xe8f14362, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400006, 0, 0x010000, 0},  /* grp3.u29 */
        {0xe8f14362, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400002, 0x010000, 0x010000, 0},  /* grp3.u29 */
        {0xbf0cd819, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400005, 0, 0x010000, 0},  /* grp2.u30 */
        {0xbf0cd819, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400001, 0x010000, 0x010000, 0},  /* grp2.u30 */
        {0x76f9f91f, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400007, 0, 0x010000, 0},  /* grp4.u28 */
        {0x76f9f91f, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400003, 0x010000, 0x010000, 0},  /* grp4.u28 */
        {0xa4823a1b, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* 27512.u191 */
        {0x6cfffb11, 256 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* fun-u210.bin */
    }, MAPPER_S9263B, 10, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2ce", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_SF2HACK, 0, 0x41, DIPS_29},
    /* MAME sf2dkot2 (cps1_12MHz), CPS_B_21_DEF mapper_S9263B */
    {"sf2dkot2", "Street Fighter II': Champion Edition (Double K.O. Turbo II, bootleg)", CPS1_PLAIN, {3072 * K, 6144 * K, 64 * K, 256 * K}, CPSB_21_DEF, 20, {
        {0x9bbfe420, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0x080000, 0},  /* turboii.23 */
        {0x9bbfe420, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x280000, 0, 0x080000, 0},  /* turboii.23 */
        {0x3e57ba19, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0x080000, 0},  /* turboii.22 */
        {0x3e57ba19, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x200000, 0, 0x080000, 0},  /* turboii.22 */
        {0xed4186bd, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 0},  /* turboii.21 */
        {0x03b0d852, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* s92_01.bin */
        {0x840289ec, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* s92_02.bin */
        {0xcdb5f027, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* s92_03.bin */
        {0xe2799472, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* s92_04.bin */
        {0xba8a2761, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* s92_05.bin */
        {0xe584bfb5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* s92_06.bin */
        {0x21e3f87d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* s92_07.bin */
        {0xbefc47df, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* s92_08.bin */
        {0x960687d5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* s92_10.bin */
        {0x978ecd18, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* s92_11.bin */
        {0xd6ec9a0a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* s92_12.bin */
        {0xed2c67f6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* s92_13.bin */
        {0x08f6b60e, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_09.bin */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_18.bin */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* s92_19.bin */
    }, MAPPER_S9263B, 12, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2ce", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_18},
    /* MAME sf2ceblp (cps1_10MHz), CPS_B_21_DEF mapper_S9263B */
    {"sf2ceblp", "Street Fighter II': Champion Edition (protected bootleg on non-dash board)", CPS1_PLAIN, {1280 * K, 6144 * K, 64 * K, 256 * K}, CPSB_21_DEF, 35, {
        {0xea78f9b4, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* 1k.31.e13 */
        {0xd30c263e, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* se.36.j13 */
        {0x005b54cc, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* 0e.30.e11 */
        {0xc184d26d, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* de.35.j11 */
        {0x524f5c55, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* bk.29.e10 */
        {0xf06a12f2, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* ff.34.j10 */
        {0xb7ad5214, 256 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* 8k.28.e9 */
        {0x6340b914, 256 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* tf.33.j9 */
        {0xa8b5633a, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000000, 0, 0, 0},  /* 24.e7 */
        {0x5db24ca7, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000001, 0, 0, 0},  /* 14.c7 */
        {0x82e8e384, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000002, 0, 0, 0},  /* 26.e9 */
        {0x1fd98ad0, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000003, 0, 0, 0},  /* 16.c9 */
        {0x8d5d0045, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000004, 0, 0, 0},  /* 20.e3 */
        {0xeb48f7f2, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000005, 0, 0, 0},  /* 10.c3 */
        {0x4109d637, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000006, 0, 0, 0},  /* 22.e5 */
        {0x5d21d8b3, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000007, 0, 0, 0},  /* 12.c5 */
        {0x72e923df, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200000, 0, 0, 0},  /* 25.e8 */
        {0x9a96be48, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200001, 0, 0, 0},  /* 15.c8 */
        {0x4a3a8d09, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200002, 0, 0, 0},  /* 27.e10 */
        {0xa917a922, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200003, 0, 0, 0},  /* 17.c10 */
        {0x55c2b455, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200004, 0, 0, 0},  /* 21.e4 */
        {0xff36859e, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200005, 0, 0, 0},  /* 11.c4 */
        {0xef9c2d4d, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200006, 0, 0, 0},  /* 23.e6 */
        {0xbc937c96, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200007, 0, 0, 0},  /* 13.c6 */
        {0x023baa18, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400000, 0, 0, 0},  /* 6.a8 */
        {0xa6ad6ef3, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400001, 0, 0, 0},  /* 5.a7 */
        {0x26fb340c, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400002, 0, 0, 0},  /* 8.a10 */
        {0xf56085ba, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400003, 0, 0, 0},  /* 7.a9 */
        {0x877b2b18, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400004, 0, 0, 0},  /* 1.a3 */
        {0x144aa4c9, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400005, 0, 0, 0},  /* 2.a4 */
        {0xf2c400b4, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400006, 0, 0, 0},  /* 4.a6 */
        {0x8053335d, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400007, 0, 0, 0},  /* 3.a5 */
        {0x08f6b60e, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* snd.9.b13 */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* 9k.18.c11 */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* lk.19.c13 */
    }, MAPPER_S9263B, 10, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2ce", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_SF2CEBLP, 0, 0, DIPS_18},
    /* MAME sf2m2 (cps1_12MHz), CPS_B_21_DEF mapper_S9263B */
    {"sf2m2", "Street Fighter II': Champion Edition (M2, bootleg)", CPS1_PLAIN, {1536 * K, 6144 * K, 64 * K, 256 * K}, CPSB_21_DEF, 18, {
        {0x9e6d058a, 512 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* ch222esp */
        {0xed2ff437, 512 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* ch196esp */
        {0x925a7877, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 1},  /* s92_21a.bin */
        {0x03b0d852, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* s92_01.bin */
        {0x840289ec, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* s92_02.bin */
        {0xcdb5f027, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* s92_03.bin */
        {0xe2799472, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* s92_04.bin */
        {0xba8a2761, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* s92_05.bin */
        {0xe584bfb5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* s92_06.bin */
        {0x21e3f87d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* s92_07.bin */
        {0xbefc47df, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* s92_08.bin */
        {0x960687d5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* s92_10.bin */
        {0x978ecd18, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* s92_11.bin */
        {0xd6ec9a0a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* s92_12.bin */
        {0xed2c67f6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* s92_13.bin */
        {0x08f6b60e, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_09.bin */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_18.bin */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* s92_19.bin */
    }, MAPPER_S9263B, 12, {0xFF, 0xEC, 0x9F}, 0x36, CPS1_NONE, "sf2ce", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_SF2HACK, 0, 0x41, DIPS_30},
    /* MAME sf2m4 (cps1_12MHz), HACK_B_1 mapper_S9263B */
    {"sf2m4", "Street Fighter II': Champion Edition (M4, bootleg)", CPS1_PLAIN, {1536 * K, 6144 * K, 64 * K, 256 * K}, HACK_B_1, 18, {
        {0x7133489e, 512 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* u222ne */
        {0xb07a4f90, 512 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* u196ne */
        {0x925a7877, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 1},  /* s92_21a.bin */
        {0x03b0d852, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* s92_01.bin */
        {0x840289ec, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* s92_02.bin */
        {0xcdb5f027, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* s92_03.bin */
        {0xe2799472, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* s92_04.bin */
        {0xba8a2761, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* s92_05.bin */
        {0xe584bfb5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* s92_06.bin */
        {0x21e3f87d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* s92_07.bin */
        {0xbefc47df, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* s92_08.bin */
        {0x960687d5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* s92_10.bin */
        {0x978ecd18, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* s92_11.bin */
        {0xd6ec9a0a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* s92_12.bin */
        {0xed2c67f6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* s92_13.bin */
        {0x08f6b60e, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_09.bin */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_18.bin */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* s92_19.bin */
    }, MAPPER_S9263B, 12, {0xFF, 0xF4, 0x9F}, 0x36, CPS1_NONE, "sf2ce", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_SF2HACK, 0, 0x41, DIPS_19},
    /* MAME sf2m5 (cps1_12MHz), CPS_B_21_DEF mapper_S9263B */
    {"sf2m5", "Street Fighter II': Champion Edition (M5, bootleg)", CPS1_PLAIN, {1536 * K, 6144 * K, 64 * K, 256 * K}, CPSB_21_DEF, 18, {
        {0x03991fba, 512 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* u222 */
        {0x39f15a1e, 512 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* u196 */
        {0x925a7877, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 1},  /* s92_21a.bin */
        {0x03b0d852, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* s92_01.bin */
        {0x840289ec, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* s92_02.bin */
        {0xcdb5f027, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* s92_03.bin */
        {0xe2799472, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* s92_04.bin */
        {0xba8a2761, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* s92_05.bin */
        {0xe584bfb5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* s92_06.bin */
        {0x21e3f87d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* s92_07.bin */
        {0xbefc47df, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* s92_08.bin */
        {0x960687d5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* s92_10.bin */
        {0x978ecd18, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* s92_11.bin */
        {0xd6ec9a0a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* s92_12.bin */
        {0xed2c67f6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* s92_13.bin */
        {0x08f6b60e, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_09.bin */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_18.bin */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* s92_19.bin */
    }, MAPPER_S9263B, 12, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2ce", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_SF2HACK, 0, 0x41, DIPS_18},
    /* MAME sf2m6 (cps1_12MHz), CPS_B_21_DEF mapper_S9263B */
    {"sf2m6", "Street Fighter II': Champion Edition (M6, bootleg)", CPS1_PLAIN, {1280 * K, 6144 * K, 64 * K, 256 * K}, CPSB_21_DEF, 26, {
        {0x0a3692be, 512 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* 27c040.u222 */
        {0x80454da7, 512 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* 27c040.u196 */
        {0x8226c11c, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x100000, 0, 0, 0},  /* 27c010.u221 */
        {0x924c6ce2, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x100001, 0, 0, 0},  /* 27c010.u195 */
        {0xa258de13, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0x080000, 0},  /* ycecmkr001.u70 */
        {0xa258de13, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0x080000, 0x080000, 0},  /* ycecmkr001.u70 */
        {0xc781bf87, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0x080000, 0},  /* ycecmkr003.u69 */
        {0xc781bf87, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0x080000, 0x080000, 0},  /* ycecmkr003.u69 */
        {0x5726cab8, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0x080000, 0},  /* ycecmkr002.u68 */
        {0x5726cab8, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0x080000, 0x080000, 0},  /* ycecmkr002.u68 */
        {0xbc90c12f, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0x080000, 0},  /* ycecdwc011.u64 */
        {0xbc90c12f, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0x080000, 0x080000, 0},  /* ycecdwc011.u64 */
        {0x187667cc, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0x080000, 0},  /* ycecdwc012.u19 */
        {0x187667cc, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0x080000, 0x080000, 0},  /* ycecdwc012.u19 */
        {0x5b585071, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0x080000, 0},  /* ycecdwc013.u18 */
        {0x5b585071, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0x080000, 0x080000, 0},  /* ycecdwc013.u18 */
        {0x6de44671, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400004, 0, 0x010000, 0},  /* grp1.u31 */
        {0x6de44671, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400000, 0x010000, 0x010000, 0},  /* grp1.u31 */
        {0xe8f14362, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400006, 0, 0x010000, 0},  /* grp3.u29 */
        {0xe8f14362, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400002, 0x010000, 0x010000, 0},  /* grp3.u29 */
        {0xbf0cd819, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400005, 0, 0x010000, 0},  /* grp2.u30 */
        {0xbf0cd819, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400001, 0x010000, 0x010000, 0},  /* grp2.u30 */
        {0x76f9f91f, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400007, 0, 0x010000, 0},  /* grp4.u28 */
        {0x76f9f91f, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x400003, 0x010000, 0x010000, 0},  /* grp4.u28 */
        {0xa4823a1b, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* sound.u191 */
        {0x6cfffb11, 256 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* voice.u210 */
    }, MAPPER_S9263B, 12, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2ce", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_SF2HACK, 0, 0x41, DIPS_18},
    /* MAME sf2m7 (cps1_12MHz), CPS_B_21_DEF mapper_S9263B */
    {"sf2m7", "Street Fighter II': Champion Edition (M7, bootleg)", CPS1_PLAIN, {1536 * K, 6144 * K, 64 * K, 256 * K}, CPSB_21_DEF, 20, {
        {0x1ca7adbd, 256 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* u222-2i */
        {0xf758408c, 256 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* u196-2i */
        {0x720cea3e, 256 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* u222-2s */
        {0x9932832c, 256 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* u196-2s */
        {0x925a7877, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 1},  /* s92_21a.bin */
        {0x03b0d852, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* s92_01.bin */
        {0x840289ec, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* s92_02.bin */
        {0xcdb5f027, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* s92_03.bin */
        {0xe2799472, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* s92_04.bin */
        {0xba8a2761, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* s92_05.bin */
        {0xe584bfb5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* s92_06.bin */
        {0x21e3f87d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* s92_07.bin */
        {0xbefc47df, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* s92_08.bin */
        {0x960687d5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* s92_10.bin */
        {0x978ecd18, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* s92_11.bin */
        {0xd6ec9a0a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* s92_12.bin */
        {0xed2c67f6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* s92_13.bin */
        {0x08f6b60e, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_09.bin */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_18.bin */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* s92_19.bin */
    }, MAPPER_S9263B, 12, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2ce", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_SF2HACK, 0, 0x41, DIPS_18},
    /* MAME sf2yyc (cps1_12MHz), CPS_B_21_DEF mapper_S9263B */
    {"sf2yyc", "Street Fighter II': Champion Edition (YYC, bootleg)", CPS1_PLAIN, {1536 * K, 6144 * K, 64 * K, 256 * K}, CPSB_21_DEF, 21, {
        {0x8f742fd5, 512 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* b12.rom */
        {0x8831ec7f, 512 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* b14.rom */
        {0x94a46525, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x100000, 0, 0x020000, 0},  /* b11.rom */
        {0x94a46525, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x140000, 0, 0x020000, 0},  /* b11.rom */
        {0x8fb3dd47, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x100001, 0, 0x020000, 0},  /* b13.rom */
        {0x8fb3dd47, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x140001, 0, 0x020000, 0},  /* b13.rom */
        {0x03b0d852, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* s92_01.bin */
        {0x840289ec, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* s92_02.bin */
        {0xcdb5f027, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* s92_03.bin */
        {0xe2799472, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* s92_04.bin */
        {0xba8a2761, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* s92_05.bin */
        {0xe584bfb5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* s92_06.bin */
        {0x21e3f87d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* s92_07.bin */
        {0xbefc47df, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* s92_08.bin */
        {0x960687d5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* s92_10.bin */
        {0x978ecd18, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* s92_11.bin */
        {0xd6ec9a0a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* s92_12.bin */
        {0xed2c67f6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* s92_13.bin */
        {0x08f6b60e, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_09.bin */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_18.bin */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* s92_19.bin */
    }, MAPPER_S9263B, 12, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2ce", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_SF2HACK, 0, 0x41, DIPS_18},
    /* MAME sf2koryu (cps1_12MHz), CPS_B_21_DEF mapper_S9263B */
    {"sf2koryu", "Street Fighter II': Champion Edition (Xiang Long, Chinese bootleg)", CPS1_PLAIN, {1280 * K, 6144 * K, 64 * K, 256 * K}, CPSB_21_DEF, 19, {
        {0x9236a79a, 512 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* u222.rom */
        {0xb23a869d, 512 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* u196.rom */
        {0x64e6e091, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x100000, 0, 0, 0},  /* u221.rom */
        {0xc95e4443, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x100001, 0, 0, 0},  /* u195.rom */
        {0x03b0d852, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* s92_01.bin */
        {0x840289ec, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* s92_02.bin */
        {0xcdb5f027, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* s92_03.bin */
        {0xe2799472, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* s92_04.bin */
        {0xba8a2761, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* s92_05.bin */
        {0xe584bfb5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* s92_06.bin */
        {0x21e3f87d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* s92_07.bin */
        {0xbefc47df, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* s92_08.bin */
        {0x960687d5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* s92_10.bin */
        {0x978ecd18, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* s92_11.bin */
        {0xd6ec9a0a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* s92_12.bin */
        {0xed2c67f6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* s92_13.bin */
        {0x08f6b60e, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_09.bin */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_18.bin */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* s92_19.bin */
    }, MAPPER_S9263B, 12, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2ce", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_SF2HACK, 0, 0x41, DIPS_18},
    /* MAME sf2dongb (cps1_12MHz), CPS_B_21_DEF mapper_S9263B */
    {"sf2dongb", "Street Fighter II': Champion Edition (Dongfang Bubai protection, bootleg)", CPS1_PLAIN, {1536 * K, 6144 * K, 64 * K, 256 * K}, CPSB_21_DEF, 18, {
        {0x19fffa37, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* 1.8f */
        {0x99f1cca4, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* 1.7f */
        {0x65c2c719, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 0},  /* 1.6f */
        {0x03b0d852, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* s92-1m.3a */
        {0x840289ec, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* s92-3m.5a */
        {0xcdb5f027, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* s92-2m.4a */
        {0xe2799472, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* s92-4m.6a */
        {0xba8a2761, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* s92-5m.7a */
        {0xe584bfb5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* s92-7m.9a */
        {0x21e3f87d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* s92-6m.8a */
        {0xbefc47df, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* s92-8m.10a */
        {0x960687d5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* s92-10m.3c */
        {0x978ecd18, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* s92-12m.5c */
        {0xd6ec9a0a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* s92-11m.4c */
        {0xed2c67f6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* s92-13m.6c */
        {0x08f6b60e, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_09.11a */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_18.11c */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* s92_19.12c */
    }, MAPPER_S9263B, 12, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2ce", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_SF2DONGB, 0, 0, DIPS_18},
    /* MAME sf2mkot (cps1_10MHz), CPS_B_21_DEF mapper_S9263B */
    {"sf2mkot", "Street Fighter II': Magic KO Turbo!! - Nightmare Crack", CPS1_PLAIN, {1280 * K, 6144 * K, 64 * K, 256 * K}, CPSB_21_DEF, 22, {
        {0xb01a94b6, 512 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* u222.bin */
        {0x20461c47, 512 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* u196.bin */
        {0x64e6e091, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x100000, 0, 0, 0},  /* u221.bin */
        {0xc95e4443, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x100001, 0, 0, 0},  /* u195.bin */
        {0xbaa0f81f, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0x080000, 0},  /* d21.u70 */
        {0xbaa0f81f, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0x080000, 0x080000, 0},  /* d21.u70 */
        {0x8edff95a, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0x080000, 0},  /* d24.u68 */
        {0x8edff95a, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0x080000, 0x080000, 0},  /* d24.u68 */
        {0x468962b1, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0x080000, 0},  /* d22.u69 */
        {0x468962b1, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0x080000, 0x080000, 0},  /* d22.u69 */
        {0x8165f536, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0x080000, 0},  /* d25.u64 */
        {0x8165f536, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0x080000, 0x080000, 0},  /* d25.u64 */
        {0x39d763d3, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0x080000, 0},  /* d23.u19 */
        {0x39d763d3, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0x080000, 0x080000, 0},  /* d23.u19 */
        {0x93ec42ae, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0x080000, 0},  /* d26.u18 */
        {0x93ec42ae, 1024 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0x080000, 0x080000, 0},  /* d26.u18 */
        {0x7e36ec84, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0x020000, 0},  /* moon-1.c173.u30 */
        {0x7e36ec84, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0x020000, 0x020000, 0},  /* moon-1.c173.u30 */
        {0x66403570, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0x020000, 0},  /* moon-2.c132.u29 */
        {0x66403570, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0x020000, 0x020000, 0},  /* moon-2.c132.u29 */
        {0x08f6b60e, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* conv2.u191 */
        {0x6cfffb11, 256 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* voice.u210 */
    }, MAPPER_S9263B, 10, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2ce", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_SF2HACK, 0, 0x41, DIPS_18},
    /* MAME cworld2j (cps1_12MHz), CPS_B_21_BT6 mapper_Q522B */
    {"cworld2j", "Adventure Quiz Capcom World 2 (Japan 920611)", CPS1_PLAIN, {1024 * K, 2048 * K, 64 * K, 256 * K}, CPSB_21_BT6, 27, {
        {0x38a08099, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* q5_36.12f */
        {0x4d29b3a4, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* q5_42.12h */
        {0xeb547ebc, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* q5_37.13f */
        {0x3ef65ea8, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* q5_43.13h */
        {0x7fcc1317, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* q5_34.10f */
        {0x7f14b7b4, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* q5_40.10h */
        {0xabacee26, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* q5_35.11f */
        {0xd3654067, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* q5_41.11h */
        {0x48496d80, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000000, 0, 0, 0},  /* q5_09.4b */
        {0xc5453f56, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000001, 0, 0, 0},  /* q5_01.4a */
        {0xc741ac52, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000002, 0, 0, 0},  /* q5_13.9b */
        {0x143e068f, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000003, 0, 0, 0},  /* q5_05.9a */
        {0xb419d139, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000004, 0, 0, 0},  /* q5_24.5e */
        {0xbd3b4d11, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000005, 0, 0, 0},  /* q5_17.5c */
        {0x9c24670c, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000006, 0, 0, 0},  /* q5_38.8h */
        {0x3ef9c7c2, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000007, 0, 0, 0},  /* q5_32.8f */
        {0x119e5e93, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100000, 0, 0, 0},  /* q5_10.5b */
        {0xa2cadcbe, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100001, 0, 0, 0},  /* q5_02.5a */
        {0xa8755f82, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100002, 0, 0, 0},  /* q5_14.10b */
        {0xc92a91fc, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100003, 0, 0, 0},  /* q5_06.10a */
        {0x979237cb, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100004, 0, 0, 0},  /* q5_25.7e */
        {0xc57da03c, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100005, 0, 0, 0},  /* q5_18.7c */
        {0xa5839b25, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100006, 0, 0, 0},  /* q5_39.9h */
        {0x04d03930, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100007, 0, 0, 0},  /* q5_33.9f */
        {0xe14dc524, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* q5_23.13b */
        {0xd10c1b68, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* q5_30.12c */
        {0x7d17e496, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 0},  /* q5_31.13c */
    }, MAPPER_Q522B, 12, {0xFF, 0xFE, 0xDF}, 0x36, CPS1_NONE, NULL, 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_31},
    /* MAME cworld2ja (cps1_12MHz), CPS_B_21_DEF mapper_Q522B */
    {"cworld2ja", "Adventure Quiz Capcom World 2 (Japan 920611, B-Board 90629B-3, no battery)", CPS1_PLAIN, {1024 * K, 2048 * K, 64 * K, 256 * K}, CPSB_21_DEF, 9, {
        {0xde54487f, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* q5 - 34_90629b.8f */
        {0x93248458, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* q5 - 33_90629b.6f */
        {0x09d0e7ce, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* q5 - 06_90629b.8a */
        {0x22e4ce9a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 0},  /* q5 - 08_90629b.10a */
        {0xf7b3aed6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* q5 - 05_90629b.7a */
        {0x520c6c88, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* q5 - 07_90629b.9a */
        {0xe14dc524, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* q5 - 09_90629b.12a */
        {0xd10c1b68, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* q5 - 18_90629b.11c */
        {0x7d17e496, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* q5 - 19_90629b.12c */
    }, MAPPER_Q522B, 12, {0xFF, 0xFE, 0xDF}, CPS1_NONE, CPS1_NONE, "cworld2j", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_31},
    /* MAME cworld2jb (cps1_12MHz), CPS_B_21_BT6 mapper_Q522B */
    {"cworld2jb", "Adventure Quiz Capcom World 2 (Japan 920611, B-Board 91634B-2)", CPS1_PLAIN, {1024 * K, 2048 * K, 64 * K, 256 * K}, CPSB_21_BT6, 9, {
        {0x709f577f, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* q5 - 23_91634b.8f */
        {0x93248458, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* q5 - 22_91634b.7f */
        {0x09d0e7ce, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* q5 - 01_91634b.3a */
        {0x22e4ce9a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 0},  /* q5 - 02_91634b.4a */
        {0xf7b3aed6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* q5 - 03_91634b.5a */
        {0x520c6c88, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* q5 - 04_91634b.6a */
        {0xe14dc524, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* q5 - 09_91634b.12a */
        {0xd10c1b68, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* q5 - 18_91634b.11c */
        {0x7d17e496, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* q5 - 19_91634b.12c */
    }, MAPPER_Q522B, 12, {0xFF, 0xFE, 0xDF}, 0x36, CPS1_NONE, "cworld2j", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_31},
    /* MAME varth (cps1_12MHz), CPS_B_04 mapper_VA24B */
    {"varth", "Varth: Operation Thunderstorm (World 920714)", CPS1_PLAIN, {1024 * K, 2048 * K, 64 * K, 256 * K}, CPSB_04, 15, {
        {0xadb8d391, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* vae_30b.11f */
        {0x44e5548f, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* vae_35b.11h */
        {0x1749a71c, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* vae_31b.12f */
        {0x5f2e2450, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* vae_36b.12h */
        {0xe524ca50, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* vae_28b.9f */
        {0xc0bbf8c9, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* vae_33b.9h */
        {0x6640996a, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* vae_29b.10f */
        {0xfa59be8a, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* vae_34b.10h */
        {0xb1fb726e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* va-5m.7a */
        {0x4c6588cd, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 0},  /* va-7m.9a */
        {0x0b1ace37, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* va-1m.3a */
        {0x44dfe706, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* va-3m.5a */
        {0x7a99446e, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* va_09.12b */
        {0xde30510e, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* va_18.11c */
        {0x0610a4ac, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 0},  /* va_19.12c */
    }, MAPPER_VA24B, 12, {0xFF, 0xF4, 0x9F}, CPS1_NONE, CPS1_NONE, NULL, 0, -1, CPS1_EXTRA_NONE, 270, 0, CPS1_INIT_NONE, 0, 0, DIPS_32},
    /* MAME varthr1 (cps1_12MHz), CPS_B_04 mapper_VA24B */
    {"varthr1", "Varth: Operation Thunderstorm (World 920612)", CPS1_PLAIN, {1024 * K, 2048 * K, 64 * K, 256 * K}, CPSB_04, 15, {
        {0x7fcd0091, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* vae_30a.11f */
        {0x35cf9509, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* vae_35a.11h */
        {0x15e5ee81, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* vae_31a.12f */
        {0x153a201e, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* vae_36a.12h */
        {0x7a0e0d25, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* vae_28a.9f */
        {0xf2365922, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* vae_33a.9h */
        {0x5e2cd2c3, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* vae_29a.10f */
        {0x3d9bdf83, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* vae_34a.10h */
        {0xb1fb726e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* va-5m.7a */
        {0x4c6588cd, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* va-7m.9a */
        {0x0b1ace37, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* va-1m.3a */
        {0x44dfe706, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* va-3m.5a */
        {0x7a99446e, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* va_09.12b */
        {0xde30510e, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* va_18.11c */
        {0x0610a4ac, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* va_19.12c */
    }, MAPPER_VA24B, 12, {0xFF, 0xF4, 0x9F}, CPS1_NONE, CPS1_NONE, "varth", 0, -1, CPS1_EXTRA_NONE, 270, 0, CPS1_INIT_NONE, 0, 0, DIPS_32},
    /* MAME varthu (cps1_12MHz), CPS_B_04 mapper_VA63B */
    {"varthu", "Varth: Operation Thunderstorm (USA 920612)", CPS1_PLAIN, {1024 * K, 2048 * K, 64 * K, 256 * K}, CPSB_04, 9, {
        {0xfbe68726, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* vau_23a.8f */
        {0x0ed71bbd, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* vau_22a.7f */
        {0xb1fb726e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* va-5m.3a */
        {0x4c6588cd, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* va-7m.5a */
        {0x0b1ace37, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* va-1m.4a */
        {0x44dfe706, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* va-3m.6a */
        {0x7a99446e, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* va_09.11a */
        {0xde30510e, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* va_18.11c */
        {0x0610a4ac, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* va_19.12c */
    }, MAPPER_VA63B, 12, {0xFF, 0xF4, 0x9F}, CPS1_NONE, CPS1_NONE, "varth", 0, -1, CPS1_EXTRA_NONE, 270, 0, CPS1_INIT_NONE, 0, 0, DIPS_32},
    /* MAME varthj (cps1_12MHz), CPS_B_21_BT5 mapper_VA22B */
    {"varthj", "Varth: Operation Thunderstorm (Japan 920714)", CPS1_PLAIN, {1024 * K, 2048 * K, 64 * K, 256 * K}, CPSB_21_BT5, 27, {
        {0x1d798d6a, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* vaj_36b.12f */
        {0x0f720233, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* vaj_42b.12h */
        {0x24414b17, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* vaj_37b.13f */
        {0x34b4b06c, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* vaj_43b.13h */
        {0x87c79aed, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* vaj_34b.10f */
        {0x210b4bd0, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* vaj_40b.10h */
        {0x6b0da69f, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* vaj_35b.11f */
        {0x6542c8a4, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* vaj_41b.11h */
        {0x183dfaa8, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000000, 0, 0, 0},  /* va_09.4b */
        {0xc41312b5, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000001, 0, 0, 0},  /* va_01.4a */
        {0x45537e69, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000002, 0, 0, 0},  /* va_13.9b */
        {0x7065d4e9, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000003, 0, 0, 0},  /* va_05.9a */
        {0x57191ccf, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000004, 0, 0, 0},  /* va_24.5e */
        {0x054f5a5b, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000005, 0, 0, 0},  /* va_17.5c */
        {0xe117a17e, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000006, 0, 0, 0},  /* va_38.8h */
        {0x3b4f40b2, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000007, 0, 0, 0},  /* va_32.8f */
        {0xd62750cd, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100000, 0, 0, 0},  /* va_10.5b */
        {0x11590325, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100001, 0, 0, 0},  /* va_02.5a */
        {0xdc2f4783, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100002, 0, 0, 0},  /* va_14.10b */
        {0x06e833ac, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100003, 0, 0, 0},  /* va_06.10a */
        {0x51d90690, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100004, 0, 0, 0},  /* va_25.7e */
        {0xa17817c0, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100005, 0, 0, 0},  /* va_18.7c */
        {0xb0b12f51, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100006, 0, 0, 0},  /* va_39.9h */
        {0x4b003af7, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100007, 0, 0, 0},  /* va_33.9f */
        {0x7a99446e, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* va_23.13c */
        {0xde30510e, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* va_30.12e */
        {0x0610a4ac, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* va_31.13e */
    }, MAPPER_VA22B, 12, {0xFF, 0xF4, 0x9F}, CPS1_NONE, CPS1_NONE, "varth", 0, -1, CPS1_EXTRA_NONE, 270, 0, CPS1_INIT_NONE, 0, 0, DIPS_32},
    /* MAME varthjr (cps1_12MHz), CPS_B_21_BT5 mapper_VA63B */
    {"varthjr", "Varth: Operation Thunderstorm (Japan Resale Ver. 920714)", CPS1_PLAIN, {1024 * K, 2048 * K, 64 * K, 256 * K}, CPSB_21_BT5, 9, {
        {0xad3d3522, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* vaj_23b.8f */
        {0x034e3e55, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* vaj_22b.7f */
        {0xb1fb726e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* va_01.3a */
        {0x4c6588cd, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* va_02.4a */
        {0x0b1ace37, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* va_03.5a */
        {0x44dfe706, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* va_04.6a */
        {0x7a99446e, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* va_09.12a */
        {0xde30510e, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* va_18.11c */
        {0x0610a4ac, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* va_19.12c */
    }, MAPPER_VA63B, 12, {0xFF, 0xF4, 0x9F}, CPS1_NONE, CPS1_NONE, "varth", 0, -1, CPS1_EXTRA_NONE, 270, 0, CPS1_INIT_NONE, 0, 0, DIPS_32},
    /* MAME qad (cps1_12MHz), CPS_B_21_BT7 mapper_QD22B */
    {"qad", "Quiz & Dragons: Capcom Quiz Game (USA 920701)", CPS1_PLAIN, {512 * K, 1024 * K, 64 * K, 256 * K}, CPSB_21_BT7, 15, {
        {0xde9c24a0, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* qdu_36a.12f */
        {0xcfe36f0c, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* qdu_42a.12h */
        {0x10d22320, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* qdu_37a.13f */
        {0x15e6beb9, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* qdu_43a.13h */
        {0x8c3f9f44, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000000, 0, 0, 0},  /* qd_09.4b */
        {0xf688cf8f, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000001, 0, 0, 0},  /* qd_01.4a */
        {0xafbd551b, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000002, 0, 0, 0},  /* qd_13.9b */
        {0xc3db0910, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000003, 0, 0, 0},  /* qd_05.9a */
        {0x2f1bd0ec, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000004, 0, 0, 0},  /* qd_24.5e */
        {0xa812f9e2, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000005, 0, 0, 0},  /* qd_17.5c */
        {0xccdddd1f, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000006, 0, 0, 0},  /* qd_38.8h */
        {0xa8d295d3, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000007, 0, 0, 0},  /* qd_32.8f */
        {0xcfb5264b, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* qd_23.13b */
        {0xf190da84, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* qdu_30.12c */
        {0xb7583f73, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 0},  /* qdu_31.13c */
    }, MAPPER_QD22B, 12, {0xFF, 0xF4, 0xFF}, 0x36, CPS1_NONE, NULL, 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_33},
    /* MAME qadjr (cps1_12MHz), CPS_B_21_DEF mapper_QAD63B */
    {"qadjr", "Quiz & Dragons: Capcom Quiz Game (Japan Resale Ver. 940921)", CPS1_PLAIN, {1024 * K, 2048 * K, 64 * K, 256 * K}, CPSB_21_DEF, 9, {
        {0x4d3553de, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* qad_23a.8f */
        {0x3191ddd0, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* qad_22a.7f */
        {0x9d853b57, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* qad_01.3a */
        {0xb35976c4, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 0},  /* qad_02.4a */
        {0xcea4ca8c, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* qad_03.5a */
        {0x41b74d1b, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* qad_04.6a */
        {0x733161cc, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* qad_09.12a */
        {0x2bfe6f6a, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* qad_18.11c */
        {0x13d3236b, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 0},  /* qad_19.12c */
    }, MAPPER_QAD63B, 12, {0xFF, 0xFD, 0xDF}, 0x36, 0x38, "qad", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_34},
    /* MAME wof (qsound), CPS_B_21_QS1 mapper_TK263B */
    {"wof", "Warriors of Fate (World 921031)", CPS1_QSOUND, {1024 * K, 4096 * K, 128 * K, 2048 * K}, CPSB_21_QS1, 15, {
        {0x0d708505, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* tk2e_23c.8f */
        {0x608c17e3, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* tk2e_22c.7f */
        {0x0d9cb9bf, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* tk2-1m.3a */
        {0x45227027, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 0},  /* tk2-3m.5a */
        {0xc5ca2460, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* tk2-2m.4a */
        {0xe349551c, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* tk2-4m.6a */
        {0x291f0f0b, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 0},  /* tk2-5m.7a */
        {0x3edeb949, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 0},  /* tk2-7m.9a */
        {0x1abd14d6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 0},  /* tk2-6m.8a */
        {0xb27948e3, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 0},  /* tk2-8m.10a */
        {0xc9183a0d, 128 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* tk2_qa.5k */
        {0x611268cf, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* tk2-q1.1k */
        {0x20f55ca9, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x080000, 0, 0, 0},  /* tk2-q2.2k */
        {0xbfcf6f52, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x100000, 0, 0, 0},  /* tk2-q3.3k */
        {0x36642e88, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x180000, 0, 0, 0},  /* tk2-q4.4k */
    }, MAPPER_TK263B, 12, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, NULL, 0, -1, CPS1_EXTRA_P3, 0, 0, CPS1_INIT_WOF, 0, 0, DIPS_35},
    /* MAME wofr1 (qsound), CPS_B_21_DEF mapper_TK263B */
    {"wofr1", "Warriors of Fate (World 921002)", CPS1_QSOUND, {1024 * K, 4096 * K, 128 * K, 2048 * K}, CPSB_21_DEF, 15, {
        {0x11fb2ed1, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* tk2e_23b.8f */
        {0x479b3f24, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* tk2e_22b.7f */
        {0x0d9cb9bf, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* tk2-1m.3a */
        {0x45227027, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* tk2-3m.5a */
        {0xc5ca2460, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* tk2-2m.4a */
        {0xe349551c, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* tk2-4m.6a */
        {0x291f0f0b, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* tk2-5m.7a */
        {0x3edeb949, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* tk2-7m.9a */
        {0x1abd14d6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* tk2-6m.8a */
        {0xb27948e3, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* tk2-8m.10a */
        {0xc9183a0d, 128 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* tk2_qa.5k */
        {0x611268cf, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* tk2-q1.1k */
        {0x20f55ca9, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x080000, 0, 0, 1},  /* tk2-q2.2k */
        {0xbfcf6f52, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x100000, 0, 0, 1},  /* tk2-q3.3k */
        {0x36642e88, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x180000, 0, 0, 1},  /* tk2-q4.4k */
    }, MAPPER_TK263B, 12, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, "wof", 0, -1, CPS1_EXTRA_P3, 0, 0, CPS1_INIT_WOF, 0, 0, DIPS_35},
    /* MAME wofu (qsound), CPS_B_21_QS1 mapper_TK263B */
    {"wofu", "Warriors of Fate (USA 921031)", CPS1_QSOUND, {1024 * K, 4096 * K, 128 * K, 2048 * K}, CPSB_21_QS1, 15, {
        {0x29b89c12, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* tk2u_23c.8f */
        {0xf5af4774, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* tk2u_22c.7f */
        {0x0d9cb9bf, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* tk2-1m.3a */
        {0x45227027, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* tk2-3m.5a */
        {0xc5ca2460, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* tk2-2m.4a */
        {0xe349551c, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* tk2-4m.6a */
        {0x291f0f0b, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* tk2-5m.7a */
        {0x3edeb949, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* tk2-7m.9a */
        {0x1abd14d6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* tk2-6m.8a */
        {0xb27948e3, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* tk2-8m.10a */
        {0xc9183a0d, 128 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* tk2_qa.5k */
        {0x611268cf, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* tk2-q1.1k */
        {0x20f55ca9, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x080000, 0, 0, 1},  /* tk2-q2.2k */
        {0xbfcf6f52, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x100000, 0, 0, 1},  /* tk2-q3.3k */
        {0x36642e88, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x180000, 0, 0, 1},  /* tk2-q4.4k */
    }, MAPPER_TK263B, 12, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, "wof", 0, -1, CPS1_EXTRA_P3, 0, 0, CPS1_INIT_WOF, 0, 0, DIPS_35},
    /* MAME wofa (qsound), CPS_B_21_DEF mapper_TK263B */
    {"wofa", "Sangokushi II (Asia 921005)", CPS1_QSOUND, {1024 * K, 4096 * K, 128 * K, 2048 * K}, CPSB_21_DEF, 15, {
        {0x2e024628, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* tk2a_23c.8f */
        {0x900ad4cd, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* tk2a_22c.7f */
        {0x0d9cb9bf, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* tk2-1m.3a */
        {0x45227027, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* tk2-3m.5a */
        {0xc5ca2460, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* tk2-2m.4a */
        {0xe349551c, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* tk2-4m.6a */
        {0x291f0f0b, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* tk2-5m.7a */
        {0x3edeb949, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* tk2-7m.9a */
        {0x1abd14d6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* tk2-6m.8a */
        {0xb27948e3, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* tk2-8m.10a */
        {0xc9183a0d, 128 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* tk2_qa.5k */
        {0x611268cf, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* tk2-q1.1k */
        {0x20f55ca9, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x080000, 0, 0, 1},  /* tk2-q2.2k */
        {0xbfcf6f52, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x100000, 0, 0, 1},  /* tk2-q3.3k */
        {0x36642e88, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x180000, 0, 0, 1},  /* tk2-q4.4k */
    }, MAPPER_TK263B, 12, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, "wof", 0, -1, CPS1_EXTRA_P3, 0, 0, CPS1_INIT_WOF, 0, 0, DIPS_35},
    /* MAME wofj (qsound), CPS_B_21_QS1 mapper_TK263B */
    {"wofj", "Tenchi wo Kurau II: Sekiheki no Tatakai (Japan 921031)", CPS1_QSOUND, {1024 * K, 4096 * K, 128 * K, 2048 * K}, CPSB_21_QS1, 15, {
        {0x9b215a68, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* tk2j_23c.8f */
        {0xb74b09ac, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* tk2j_22c.7f */
        {0x0d9cb9bf, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* tk2_01.3a */
        {0x45227027, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* tk2_02.4a */
        {0xc5ca2460, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* tk2_03.5a */
        {0xe349551c, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* tk2_04.6a */
        {0xe4a44d53, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 0},  /* tk2_05.7a */
        {0x58066ba8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 0},  /* tk2_06.8a */
        {0xd706568e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 0},  /* tk2_07.9a */
        {0xd4a19a02, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 0},  /* tk2_08.10a */
        {0xc9183a0d, 128 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* tk2_qa.5k */
        {0x611268cf, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* tk2-q1.1k */
        {0x20f55ca9, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x080000, 0, 0, 1},  /* tk2-q2.2k */
        {0xbfcf6f52, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x100000, 0, 0, 1},  /* tk2-q3.3k */
        {0x36642e88, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x180000, 0, 0, 1},  /* tk2-q4.4k */
    }, MAPPER_TK263B, 12, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, "wof", 0, -1, CPS1_EXTRA_P3, 0, 0, CPS1_INIT_WOF, 0, 0, DIPS_35},
    /* MAME wofhfh (wofhfh), CPS_B_21_DEF mapper_TK263B */
    {"wofhfh", "Huo Feng Huang (Chinese bootleg of Sangokushi II)", CPS1_PLAIN, {1024 * K, 4096 * K, 128 * K, 256 * K}, CPSB_21_DEF, 13, {
        {0x6ae4b312, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* 23 */
        {0x94e8d01a, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* 22 */
        {0x0d9cb9bf, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* 1 */
        {0x45227027, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* 2 */
        {0xc5ca2460, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* 3 */
        {0xe349551c, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* 4 */
        {0x34949d7b, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 0},  /* 5 */
        {0xdfa70971, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 0},  /* 6 */
        {0x073686a6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 0},  /* 7 */
        {0x5300f8db, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 0},  /* 8 */
        {0x86fe8a97, 128 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* 9 */
        {0xc04be720, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* 18 */
        {0xfbb8d8c1, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 0},  /* 19 */
    }, MAPPER_TK263B, 12, {0xFF, 0xEC, 0xFF}, 0x36, CPS1_NONE, "wof", 0, -1, CPS1_EXTRA_P3, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_36},
    /* MAME sf2hf (cps1_12MHz), CPS_B_21_DEF mapper_S9263B */
    {"sf2hf", "Street Fighter II': Hyper Fighting (World 921209)", CPS1_PLAIN, {1536 * K, 6144 * K, 64 * K, 256 * K}, CPSB_21_DEF, 18, {
        {0x2dd72514, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* s2te_23.8f */
        {0xaea6e035, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* s2te_22.7f */
        {0xfd200288, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 0},  /* s2te_21.6f */
        {0x03b0d852, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* s92-1m.3a */
        {0x840289ec, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 0},  /* s92-3m.5a */
        {0xcdb5f027, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* s92-2m.4a */
        {0xe2799472, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* s92-4m.6a */
        {0xba8a2761, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 0},  /* s92-5m.7a */
        {0xe584bfb5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 0},  /* s92-7m.9a */
        {0x21e3f87d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 0},  /* s92-6m.8a */
        {0xbefc47df, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 0},  /* s92-8m.10a */
        {0x960687d5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 0},  /* s92-10m.3c */
        {0x978ecd18, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 0},  /* s92-12m.5c */
        {0xd6ec9a0a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 0},  /* s92-11m.4c */
        {0xed2c67f6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 0},  /* s92-13m.6c */
        {0x08f6b60e, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* s92_09.11a */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* s92_18.11c */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 0},  /* s92_19.12c */
    }, MAPPER_S9263B, 12, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, NULL, 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_18},
    /* MAME sf2hfu (cps1_12MHz), CPS_B_21_DEF mapper_S9263B */
    {"sf2hfu", "Street Fighter II': Hyper Fighting (USA 921209)", CPS1_PLAIN, {1536 * K, 6144 * K, 64 * K, 256 * K}, CPSB_21_DEF, 18, {
        {0x89a1fc38, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* s2tu_23.8f */
        {0xaea6e035, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 1},  /* s2tu_22.7f */
        {0xfd200288, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 1},  /* s2tu_21.6f */
        {0x03b0d852, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* s92-1m.3a */
        {0x840289ec, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* s92-3m.5a */
        {0xcdb5f027, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* s92-2m.4a */
        {0xe2799472, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* s92-4m.6a */
        {0xba8a2761, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* s92-5m.7a */
        {0xe584bfb5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* s92-7m.9a */
        {0x21e3f87d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* s92-6m.8a */
        {0xbefc47df, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* s92-8m.10a */
        {0x960687d5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* s92-10m.3c */
        {0x978ecd18, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* s92-12m.5c */
        {0xd6ec9a0a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* s92-11m.4c */
        {0xed2c67f6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* s92-13m.6c */
        {0x08f6b60e, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_09.11a */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_18.11c */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* s92_19.12c */
    }, MAPPER_S9263B, 12, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2hf", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_18},
    /* MAME sf2hfj (cps1_12MHz), CPS_B_21_DEF mapper_S9263B */
    {"sf2hfj", "Street Fighter II' Turbo: Hyper Fighting (Japan 921209)", CPS1_PLAIN, {1536 * K, 6144 * K, 64 * K, 256 * K}, CPSB_21_DEF, 18, {
        {0xea73b4dc, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* s2tj_23.8f */
        {0xaea6e035, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 1},  /* s2tj_22.7f */
        {0xfd200288, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 1},  /* s2tj_21.6f */
        {0x03b0d852, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* s92_01.3a */
        {0x840289ec, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* s92_02.4a */
        {0xcdb5f027, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* s92_03.5a */
        {0xe2799472, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* s92_04.6a */
        {0xba8a2761, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* s92_05.7a */
        {0xe584bfb5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* s92_06.8a */
        {0x21e3f87d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* s92_07.9a */
        {0xbefc47df, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* s92_08.10a */
        {0x3c042686, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 0},  /* s2t_10.3c */
        {0x8b7e7183, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 0},  /* s2t_11.4c */
        {0x293c888c, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 0},  /* s2t_12.5c */
        {0x842b35a4, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 0},  /* s2t_13.6c */
        {0x08f6b60e, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_09.12a */
        {0x7f162009, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* s92_18.11c */
        {0xbeade53f, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* s92_19.12c */
    }, MAPPER_S9263B, 12, {0xFF, 0xFC, 0x9F}, 0x36, CPS1_NONE, "sf2hf", 0, -1, CPS1_EXTRA_KICKS, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_25},
    /* MAME dino (qsound), CPS_B_21_QS2 mapper_CD63B */
    {"dino", "Cadillacs and Dinosaurs (World 930201)", CPS1_QSOUND, {1536 * K, 4096 * K, 128 * K, 2048 * K}, CPSB_21_QS2, 16, {
        {0x8f4e585e, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* cde_23a.8f */
        {0x9278aa12, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* cde_22a.7f */
        {0x66d23de2, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 0},  /* cde_21a.6f */
        {0x8da4f917, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* cd-1m.3a */
        {0x6c40f603, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 0},  /* cd-3m.5a */
        {0x09c8fc2d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* cd-2m.4a */
        {0x637ff38f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* cd-4m.6a */
        {0x470befee, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 0},  /* cd-5m.7a */
        {0x22bfb7a3, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 0},  /* cd-7m.9a */
        {0xe7599ac4, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 0},  /* cd-6m.8a */
        {0x211b4b15, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 0},  /* cd-8m.10a */
        {0x605fdb0b, 128 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* cd_q.5k */
        {0x60927775, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* cd-q1.1k */
        {0x770f4c47, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x080000, 0, 0, 0},  /* cd-q2.2k */
        {0x2f273ffc, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x100000, 0, 0, 0},  /* cd-q3.3k */
        {0x2c67821d, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x180000, 0, 0, 0},  /* cd-q4.4k */
    }, MAPPER_CD63B, 12, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, NULL, 0, -1, CPS1_EXTRA_P3, 0, 0, CPS1_INIT_DINO, 0, 0, DIPS_35},
    /* MAME dinou (qsound), CPS_B_21_QS2 mapper_CD63B */
    {"dinou", "Cadillacs and Dinosaurs (USA 930201)", CPS1_QSOUND, {1536 * K, 4096 * K, 128 * K, 2048 * K}, CPSB_21_QS2, 16, {
        {0x7c2543cd, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* cdu_23a.8f */
        {0xd19f981e, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* cdu_22a.7f */
        {0x66d23de2, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 1},  /* cdu_21a.6f */
        {0x8da4f917, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* cd-1m.3a */
        {0x6c40f603, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* cd-3m.5a */
        {0x09c8fc2d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* cd-2m.4a */
        {0x637ff38f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* cd-4m.6a */
        {0x470befee, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* cd-5m.7a */
        {0x22bfb7a3, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* cd-7m.9a */
        {0xe7599ac4, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* cd-6m.8a */
        {0x211b4b15, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* cd-8m.10a */
        {0x605fdb0b, 128 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* cd_q.5k */
        {0x60927775, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* cd-q1.1k */
        {0x770f4c47, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x080000, 0, 0, 1},  /* cd-q2.2k */
        {0x2f273ffc, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x100000, 0, 0, 1},  /* cd-q3.3k */
        {0x2c67821d, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x180000, 0, 0, 1},  /* cd-q4.4k */
    }, MAPPER_CD63B, 12, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, "dino", 0, -1, CPS1_EXTRA_P3, 0, 0, CPS1_INIT_DINO, 0, 0, DIPS_35},
    /* MAME dinoa (qsound), CPS_B_21_QS2 mapper_CD63B */
    {"dinoa", "Cadillacs and Dinosaurs (Asia TW 930223)", CPS1_QSOUND, {1536 * K, 4096 * K, 128 * K, 2048 * K}, CPSB_21_QS2, 16, {
        {0xf477f7a0, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* cdt_23.8f */
        {0x1e534ca5, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* cdt_22.7f */
        {0x74b04329, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 0},  /* cdt_21.6f */
        {0x8da4f917, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* cd-1m.3a */
        {0x6c40f603, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* cd-3m.5a */
        {0x09c8fc2d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* cd-2m.4a */
        {0x637ff38f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* cd-4m.6a */
        {0x470befee, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* cd-5m.7a */
        {0x22bfb7a3, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* cd-7m.9a */
        {0xe7599ac4, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* cd-6m.8a */
        {0x211b4b15, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* cd-8m.10a */
        {0x605fdb0b, 128 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* cd_q.5k */
        {0x60927775, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* cd-q1.1k */
        {0x770f4c47, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x080000, 0, 0, 1},  /* cd-q2.2k */
        {0x2f273ffc, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x100000, 0, 0, 1},  /* cd-q3.3k */
        {0x2c67821d, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x180000, 0, 0, 1},  /* cd-q4.4k */
    }, MAPPER_CD63B, 12, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, "dino", 0, -1, CPS1_EXTRA_P3, 0, 0, CPS1_INIT_DINO, 0, 0, DIPS_35},
    /* MAME dinoj (qsound), CPS_B_21_QS2 mapper_CD63B */
    {"dinoj", "Cadillacs: Kyouryuu Shin Seiki (Japan 930201)", CPS1_QSOUND, {1536 * K, 4096 * K, 128 * K, 2048 * K}, CPSB_21_QS2, 16, {
        {0x5f3ece96, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* cdj_23a.8f */
        {0xa0d8de29, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* cdj_22a.7f */
        {0x66d23de2, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 1},  /* cdj_21a.6f */
        {0x8da4f917, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* cd_01.3a */
        {0x6c40f603, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* cd_02.4a */
        {0x09c8fc2d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* cd_03.5a */
        {0x637ff38f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* cd_04.6a */
        {0x470befee, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* cd_05.7a */
        {0x22bfb7a3, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* cd_06.8a */
        {0xe7599ac4, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* cd_07.9a */
        {0x211b4b15, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* cd_08.10a */
        {0x605fdb0b, 128 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* cd_q.5k */
        {0x60927775, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* cd-q1.1k */
        {0x770f4c47, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x080000, 0, 0, 1},  /* cd-q2.2k */
        {0x2f273ffc, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x100000, 0, 0, 1},  /* cd-q3.3k */
        {0x2c67821d, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x180000, 0, 0, 1},  /* cd-q4.4k */
    }, MAPPER_CD63B, 12, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, "dino", 0, -1, CPS1_EXTRA_P3, 0, 0, CPS1_INIT_DINO, 0, 0, DIPS_35},
    /* MAME dinohunt (wofhfh), CPS_B_21_DEF mapper_CD63B */
    {"dinohunt", "Dinosaur Hunter (Chinese bootleg of Cadillacs and Dinosaurs)", CPS1_PLAIN, {2048 * K, 4096 * K, 64 * K, 256 * K}, CPSB_21_DEF, 15, {
        {0x8d5ddc5d, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* u23 */
        {0xf72cd219, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* u22 */
        {0xbc275b76, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 0},  /* u21 */
        {0x8987c975, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x180000, 0, 0, 0},  /* u20 */
        {0xa01a9fb5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* u1 */
        {0xbdf02c17, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 0},  /* u2 */
        {0x058beefa, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* u3 */
        {0x5028a9f1, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* u4 */
        {0xd77f89ea, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 0},  /* u5 */
        {0xbfbcb034, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 0},  /* u6 */
        {0xa2544d4e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 0},  /* u7 */
        {0x8869bbb1, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 0},  /* u8 */
        {0x2eb16a83, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* u9 */
        {0x8d2899ba, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* u18 */
        {0xb34a4b42, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 0},  /* u19 */
    }, MAPPER_CD63B, 12, {0xFF, 0xD4, 0x9E}, CPS1_NONE, CPS1_NONE, "dino", 0, -1, CPS1_EXTRA_P3, 0, 0, CPS1_INIT_DINOHUNT, 0, 0, DIPS_37},
    /* MAME punisher (qsound), CPS_B_21_QS3 mapper_PS63B */
    {"punisher", "The Punisher (World 930422)", CPS1_QSOUND, {1536 * K, 4096 * K, 128 * K, 2048 * K}, CPSB_21_QS3, 22, {
        {0x389a99d2, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* pse_26.11e */
        {0x68fb06ac, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* pse_30.11f */
        {0x3eb181c3, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* pse_27.12e */
        {0x37108e7b, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* pse_31.12f */
        {0x0f434414, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* pse_24.9e */
        {0xb732345d, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* pse_28.9f */
        {0xb77102e2, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* pse_25.10e */
        {0xec037bce, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* pse_29.10f */
        {0x8affa5a9, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 0},  /* ps_21.6f */
        {0x77b7ccab, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* ps-1m.3a */
        {0x0122720b, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 0},  /* ps-3m.5a */
        {0x64fa58d4, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* ps-2m.4a */
        {0x60da42c8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* ps-4m.6a */
        {0xc54ea839, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 0},  /* ps-5m.7a */
        {0x04c5acbd, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 0},  /* ps-7m.9a */
        {0xa544f4cc, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 0},  /* ps-6m.8a */
        {0x8f02f436, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 0},  /* ps-8m.10a */
        {0x49ff4446, 128 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* ps_q.5k */
        {0x31fd8726, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* ps-q1.1k */
        {0x980a9eef, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x080000, 0, 0, 0},  /* ps-q2.2k */
        {0x0dd44491, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x100000, 0, 0, 0},  /* ps-q3.3k */
        {0xbed42f03, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x180000, 0, 0, 0},  /* ps-q4.4k */
    }, MAPPER_PS63B, 12, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, NULL, 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_PUNISHER, 0, 0, DIPS_35},
    /* MAME punisheru (qsound), CPS_B_21_QS3 mapper_PS63B */
    {"punisheru", "The Punisher (USA 930422)", CPS1_QSOUND, {1536 * K, 4096 * K, 128 * K, 2048 * K}, CPSB_21_QS3, 22, {
        {0x9236d121, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* psu_26.11e */
        {0x8320e501, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* psu_30.11f */
        {0x61c960a1, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* psu_27.12e */
        {0x78d4c298, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* psu_31.12f */
        {0x1cfecad7, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* psu_24.9e */
        {0xbdf921c1, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* psu_28.9f */
        {0xc51acc94, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* psu_25.10e */
        {0x52dce1ca, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* psu_29.10f */
        {0x8affa5a9, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 1},  /* ps_21.6f */
        {0x77b7ccab, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* ps-1m.3a */
        {0x0122720b, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* ps-3m.5a */
        {0x64fa58d4, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* ps-2m.4a */
        {0x60da42c8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* ps-4m.6a */
        {0xc54ea839, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* ps-5m.7a */
        {0x04c5acbd, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* ps-7m.9a */
        {0xa544f4cc, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* ps-6m.8a */
        {0x8f02f436, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* ps-8m.10a */
        {0x49ff4446, 128 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ps_q.5k */
        {0x31fd8726, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ps-q1.1k */
        {0x980a9eef, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x080000, 0, 0, 1},  /* ps-q2.2k */
        {0x0dd44491, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x100000, 0, 0, 1},  /* ps-q3.3k */
        {0xbed42f03, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x180000, 0, 0, 1},  /* ps-q4.4k */
    }, MAPPER_PS63B, 12, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, "punisher", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_PUNISHER, 0, 0, DIPS_35},
    /* MAME punisherh (qsound), CPS_B_21_QS3 mapper_PS63B */
    {"punisherh", "The Punisher (Hispanic 930422)", CPS1_QSOUND, {1536 * K, 4096 * K, 128 * K, 2048 * K}, CPSB_21_QS3, 22, {
        {0x6ad2bb83, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* psh_26.11e */
        {0x058d3659, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* psh_30.11f */
        {0x579f4fd3, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* psh_27.12e */
        {0x2c9f70b5, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* psh_31.12f */
        {0xfaa14841, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* psh_24.9e */
        {0x5c5b1f20, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* psh_28.9f */
        {0x724fdfda, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* psh_25.10e */
        {0x779cf901, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* psh_29.10f */
        {0x8affa5a9, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 1},  /* ps_21.6f */
        {0x77b7ccab, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* ps-1m.3a */
        {0x0122720b, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* ps-3m.5a */
        {0x64fa58d4, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* ps-2m.4a */
        {0x60da42c8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* ps-4m.6a */
        {0xc54ea839, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* ps-5m.7a */
        {0x04c5acbd, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* ps-7m.9a */
        {0xa544f4cc, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* ps-6m.8a */
        {0x8f02f436, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* ps-8m.10a */
        {0x49ff4446, 128 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ps_q.5k */
        {0x31fd8726, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ps-q1.1k */
        {0x980a9eef, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x080000, 0, 0, 1},  /* ps-q2.2k */
        {0x0dd44491, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x100000, 0, 0, 1},  /* ps-q3.3k */
        {0xbed42f03, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x180000, 0, 0, 1},  /* ps-q4.4k */
    }, MAPPER_PS63B, 12, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, "punisher", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_PUNISHER, 0, 0, DIPS_35},
    /* MAME punisherj (qsound), CPS_B_21_QS3 mapper_PS63B */
    {"punisherj", "The Punisher (Japan 930422)", CPS1_QSOUND, {1536 * K, 4096 * K, 128 * K, 2048 * K}, CPSB_21_QS3, 16, {
        {0x6b2fda52, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* psj_23.8f */
        {0xe01036bc, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* psj_22.7f */
        {0x8affa5a9, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 1},  /* psj_21.6f */
        {0x77b7ccab, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* ps_01.3a */
        {0x0122720b, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* ps_02.4a */
        {0x64fa58d4, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* ps_03.5a */
        {0x60da42c8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* ps_04.6a */
        {0xc54ea839, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* ps_05.7a */
        {0x04c5acbd, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* ps_06.8a */
        {0xa544f4cc, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* ps_07.9a */
        {0x8f02f436, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* ps_08.10a */
        {0x49ff4446, 128 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ps_q.5k */
        {0x31fd8726, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* ps-q1.1k */
        {0x980a9eef, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x080000, 0, 0, 1},  /* ps-q2.2k */
        {0x0dd44491, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x100000, 0, 0, 1},  /* ps-q3.3k */
        {0xbed42f03, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x180000, 0, 0, 1},  /* ps-q4.4k */
    }, MAPPER_PS63B, 12, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, "punisher", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_PUNISHER, 0, 0, DIPS_35},
    /* MAME punisherbz (wofhfh), CPS_B_21_DEF mapper_PS63B */
    {"punisherbz", "Biaofeng Zhanjing (Chinese bootleg of The Punisher)", CPS1_PLAIN, {2048 * K, 4096 * K, 64 * K, 256 * K}, CPSB_21_DEF, 15, {
        {0xbfa45d23, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* 23.096 */
        {0x092578a4, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* 22.096 */
        {0xd21ccddb, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 0},  /* 21.096 */
        {0xf9f334ce, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x180000, 0, 0, 0},  /* 20.096 */
        {0xad468e07, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* 1.096 */
        {0xb9fdb6b5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 0},  /* 2.096 */
        {0xbe0b1a78, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* 3.096 */
        {0xbba67a43, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* 4.096 */
        {0xc54ea839, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* ps_gfx5.rom */
        {0x04c5acbd, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* ps_gfx7.rom */
        {0xa544f4cc, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* ps_gfx6.rom */
        {0x8f02f436, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* ps_gfx8.rom */
        {0xb8367eb5, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* 9.512 */
        {0x375c66e7, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* 18.010 */
        {0xeb5ca884, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 0},  /* 19.010 */
    }, MAPPER_PS63B, 12, {0xEF, 0x94, 0xFF}, CPS1_NONE, CPS1_NONE, "punisher", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_38},
    /* MAME slammast (qsound), CPS_B_21_QS4 mapper_MB63B */
    {"slammast", "Saturday Night Slam Masters (World 930713)", CPS1_QSOUND, {2048 * K, 6144 * K, 128 * K, 4096 * K}, CPSB_21_QS4, 28, {
        {0x5394057a, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* mbe_23e.8f */
        {0x95d5e729, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* mbe_24b.9e */
        {0xb1c7cbcb, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* mbe_28b.9f */
        {0xa50d3fd4, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* mbe_25b.10e */
        {0x08e32e56, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* mbe_29b.10f */
        {0xd5007b05, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 0},  /* mbe_21a.6f */
        {0xaeb557b0, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x180000, 0, 0, 0},  /* mbe_20a.5f */
        {0x41468e06, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* mb-1m.3a */
        {0xf453aa9e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 0},  /* mb-3m.5a */
        {0x2ffbfea8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* mb-2m.4a */
        {0x1eb9841d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* mb-4m.6a */
        {0x506b9dc9, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 0},  /* mb-5m.7a */
        {0xaff8c2fb, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 0},  /* mb-7m.9a */
        {0xb76c70e9, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 0},  /* mb-6m.8a */
        {0xe60c9556, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 0},  /* mb-8m.10a */
        {0x97976ff5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 0},  /* mb-10m.3c */
        {0xb350a840, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 0},  /* mb-12m.5c */
        {0x8fb94743, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 0},  /* mb-11m.4c */
        {0xda810d5f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 0},  /* mb-13m.6c */
        {0xe21a03c4, 128 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* mb_qa.5k */
        {0x0630c3ce, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* mb-q1.1k */
        {0x354f9c21, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x080000, 0, 0, 0},  /* mb-q2.2k */
        {0x7838487c, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x100000, 0, 0, 0},  /* mb-q3.3k */
        {0xab66e087, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x180000, 0, 0, 0},  /* mb-q4.4k */
        {0xc789fef2, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x200000, 0, 0, 0},  /* mb-q5.1m */
        {0xecb81b61, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x280000, 0, 0, 0},  /* mb-q6.2m */
        {0x041e49ba, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x300000, 0, 0, 0},  /* mb-q7.3m */
        {0x59fe702a, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x380000, 0, 0, 0},  /* mb-q8.4m */
    }, MAPPER_MB63B, 12, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, NULL, 0, -1, CPS1_EXTRA_P4, 0, 0, CPS1_INIT_SLAMMAST, 1, 0, DIPS_35},
    /* MAME slammastu (qsound), CPS_B_21_QS4 mapper_MB63B */
    {"slammastu", "Saturday Night Slam Masters (USA 930713)", CPS1_QSOUND, {2048 * K, 6144 * K, 128 * K, 4096 * K}, CPSB_21_QS4, 28, {
        {0x224f0062, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* mbu_23e.8f */
        {0x95d5e729, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 1},  /* mbu_24b.9e */
        {0xb1c7cbcb, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 1},  /* mbu_28b.9f */
        {0xa50d3fd4, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 1},  /* mbu_25b.10e */
        {0x08e32e56, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 1},  /* mbu_29b.10f */
        {0xd5007b05, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 1},  /* mbu_21a.6f */
        {0xfc848af5, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x180000, 0, 0, 0},  /* mbu_20a.5f */
        {0x41468e06, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* mb-1m.3a */
        {0xf453aa9e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* mb-3m.5a */
        {0x2ffbfea8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* mb-2m.4a */
        {0x1eb9841d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* mb-4m.6a */
        {0x506b9dc9, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* mb-5m.7a */
        {0xaff8c2fb, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* mb-7m.9a */
        {0xb76c70e9, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* mb-6m.8a */
        {0xe60c9556, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* mb-8m.10a */
        {0x97976ff5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* mb-10m.3c */
        {0xb350a840, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* mb-12m.5c */
        {0x8fb94743, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* mb-11m.4c */
        {0xda810d5f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* mb-13m.6c */
        {0xe21a03c4, 128 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* mb_qa.5k */
        {0x0630c3ce, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* mb-q1.1k */
        {0x354f9c21, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x080000, 0, 0, 1},  /* mb-q2.2k */
        {0x7838487c, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x100000, 0, 0, 1},  /* mb-q3.3k */
        {0xab66e087, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x180000, 0, 0, 1},  /* mb-q4.4k */
        {0xc789fef2, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x200000, 0, 0, 1},  /* mb-q5.1m */
        {0xecb81b61, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x280000, 0, 0, 1},  /* mb-q6.2m */
        {0x041e49ba, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x300000, 0, 0, 1},  /* mb-q7.3m */
        {0x59fe702a, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x380000, 0, 0, 1},  /* mb-q8.4m */
    }, MAPPER_MB63B, 12, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, "slammast", 0, -1, CPS1_EXTRA_P4, 0, 0, CPS1_INIT_SLAMMAST, 1, 0, DIPS_35},
    /* MAME mbomberj (qsound), CPS_B_21_QS4 mapper_MB63B */
    {"mbomberj", "Muscle Bomber: The Body Explosion (Japan 930713)", CPS1_QSOUND, {2048 * K, 6144 * K, 128 * K, 4096 * K}, CPSB_21_QS4, 25, {
        {0x0d06036a, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* mbj_23e.8f */
        {0xacd38478, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* mbj_22b.7f */
        {0xd5007b05, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 1},  /* mbj_21a.6f */
        {0xaeb557b0, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x180000, 0, 0, 1},  /* mbj_20a.5f */
        {0xa53b1c81, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* mb_01.3a */
        {0x23fe10f6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 0},  /* mb_02.4a */
        {0xcb866c2f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* mb_03.5a */
        {0xc9143e75, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* mb_04.6a */
        {0x506b9dc9, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* mb_05.7a */
        {0xaff8c2fb, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* mb_06.8a */
        {0xb76c70e9, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* mb_07.9a */
        {0xe60c9556, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* mb_08.10a */
        {0x97976ff5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* mb_10.3c */
        {0xb350a840, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* mb_11.4c */
        {0x8fb94743, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* mb_12.5c */
        {0xda810d5f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* mb_13.6c */
        {0xe21a03c4, 128 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* mb_qa.5k */
        {0x0630c3ce, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* mb-q1.1k */
        {0x354f9c21, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x080000, 0, 0, 1},  /* mb-q2.2k */
        {0x7838487c, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x100000, 0, 0, 1},  /* mb-q3.3k */
        {0xab66e087, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x180000, 0, 0, 1},  /* mb-q4.4k */
        {0xc789fef2, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x200000, 0, 0, 1},  /* mb-q5.1m */
        {0xecb81b61, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x280000, 0, 0, 1},  /* mb-q6.2m */
        {0x041e49ba, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x300000, 0, 0, 1},  /* mb-q7.3m */
        {0x59fe702a, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x380000, 0, 0, 1},  /* mb-q8.4m */
    }, MAPPER_MB63B, 12, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, "slammast", 0, -1, CPS1_EXTRA_P4, 0, 0, CPS1_INIT_SLAMMAST, 1, 0, DIPS_35},
    /* MAME mbombrd (qsound), CPS_B_21_QS5 mapper_MB63B */
    {"mbombrd", "Muscle Bomber Duo: Ultimate Team Battle (World 931206)", CPS1_QSOUND, {2048 * K, 6144 * K, 128 * K, 4096 * K}, CPSB_21_QS5, 31, {
        {0x72b7451c, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* mbde_26.11e */
        {0xa036dc16, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* mbde_30.11f */
        {0x4086f534, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* mbde_27.12e */
        {0x085f47f0, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* mbde_31.12f */
        {0xc20895a5, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* mbde_24.9e */
        {0x2618d5e1, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* mbde_28.9f */
        {0x9bdb6b11, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* mbde_25.10e */
        {0x3f52d5e5, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* mbde_29.10f */
        {0x690c026a, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 0},  /* mbde_21.6f */
        {0xb8b2139b, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x180000, 0, 0, 0},  /* mbde_20.5f */
        {0x41468e06, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* mb-1m.3a */
        {0xf453aa9e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 0},  /* mb-3m.5a */
        {0x2ffbfea8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* mb-2m.4a */
        {0x1eb9841d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* mb-4m.6a */
        {0x506b9dc9, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 0},  /* mb-5m.7a */
        {0xaff8c2fb, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 0},  /* mb-7m.9a */
        {0xb76c70e9, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 0},  /* mb-6m.8a */
        {0xe60c9556, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 0},  /* mb-8m.10a */
        {0x97976ff5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 0},  /* mb-10m.3c */
        {0xb350a840, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 0},  /* mb-12m.5c */
        {0x8fb94743, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 0},  /* mb-11m.4c */
        {0xda810d5f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 0},  /* mb-13m.6c */
        {0xd6fa76d1, 128 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* mb_q.5k */
        {0x0630c3ce, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* mb-q1.1k */
        {0x354f9c21, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x080000, 0, 0, 0},  /* mb-q2.2k */
        {0x7838487c, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x100000, 0, 0, 0},  /* mb-q3.3k */
        {0xab66e087, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x180000, 0, 0, 0},  /* mb-q4.4k */
        {0xc789fef2, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x200000, 0, 0, 0},  /* mb-q5.1m */
        {0xecb81b61, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x280000, 0, 0, 0},  /* mb-q6.2m */
        {0x041e49ba, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x300000, 0, 0, 0},  /* mb-q7.3m */
        {0x59fe702a, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x380000, 0, 0, 0},  /* mb-q8.4m */
    }, MAPPER_MB63B, 12, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, NULL, 0, -1, CPS1_EXTRA_P4, 0, 0, CPS1_INIT_SLAMMAST, 0, 0, DIPS_35},
    /* MAME mbombrdj (qsound), CPS_B_21_QS5 mapper_MB63B */
    {"mbombrdj", "Muscle Bomber Duo: Heat Up Warriors (Japan 931206)", CPS1_QSOUND, {2048 * K, 6144 * K, 128 * K, 4096 * K}, CPSB_21_QS5, 31, {
        {0x72b7451c, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 1},  /* mbdj_26.11e */
        {0xbeff31cf, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* mbdj_30.11f */
        {0x4086f534, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 1},  /* mbdj_27.12e */
        {0x085f47f0, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 1},  /* mbdj_31.12f */
        {0xc20895a5, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 1},  /* mbdj_24.9e */
        {0x2618d5e1, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 1},  /* mbdj_28.9f */
        {0x9bdb6b11, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 1},  /* mbdj_25.10e */
        {0x3f52d5e5, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 1},  /* mbdj_29.10f */
        {0x690c026a, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 1},  /* mbdj_21.6f */
        {0xb8b2139b, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x180000, 0, 0, 1},  /* mbdj_20.5f */
        {0xa53b1c81, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* mb_01.3a */
        {0x23fe10f6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 0},  /* mb_02.4a */
        {0xcb866c2f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* mb_03.5a */
        {0xc9143e75, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* mb_04.6a */
        {0x506b9dc9, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* mb_05.7a */
        {0xaff8c2fb, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* mb_06.8a */
        {0xb76c70e9, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* mb_07.9a */
        {0xe60c9556, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* mb_08.10a */
        {0x97976ff5, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* mb_10.3c */
        {0xb350a840, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* mb_11.4c */
        {0x8fb94743, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* mb_12.5c */
        {0xda810d5f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* mb_13.6c */
        {0xe21a03c4, 128 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* mb_qa.5k */
        {0x0630c3ce, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* mb-q1.1k */
        {0x354f9c21, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x080000, 0, 0, 1},  /* mb-q2.2k */
        {0x7838487c, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x100000, 0, 0, 1},  /* mb-q3.3k */
        {0xab66e087, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x180000, 0, 0, 1},  /* mb-q4.4k */
        {0xc789fef2, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x200000, 0, 0, 1},  /* mb-q5.1m */
        {0xecb81b61, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x280000, 0, 0, 1},  /* mb-q6.2m */
        {0x041e49ba, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x300000, 0, 0, 1},  /* mb-q7.3m */
        {0x59fe702a, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x380000, 0, 0, 1},  /* mb-q8.4m */
    }, MAPPER_MB63B, 12, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, "mbombrd", 0, -1, CPS1_EXTRA_P4, 0, 0, CPS1_INIT_SLAMMAST, 0, 0, DIPS_35},
    /* MAME pnickj (cps1_12MHz), CPS_B_21_DEF mapper_PKB10B */
    {"pnickj", "Pnickies (Japan 940608)", CPS1_PLAIN, {256 * K, 2048 * K, 64 * K, 256 * K}, CPSB_21_DEF, 21, {
        {0x2d4ffb2b, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* pnij_36.12f */
        {0xc085dfaf, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* pnij_42.12h */
        {0x48177b0a, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000000, 0, 0, 0},  /* pnij_09.4b */
        {0x01a0f311, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000001, 0, 0, 0},  /* pnij_01.4a */
        {0x406451b0, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000002, 0, 0, 0},  /* pnij_13.9b */
        {0x8c515dc0, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000003, 0, 0, 0},  /* pnij_05.9a */
        {0xe2af981e, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000004, 0, 0, 0},  /* pnij_26.5e */
        {0xf17a0e56, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000005, 0, 0, 0},  /* pnij_18.5c */
        {0xeb75bd8c, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000006, 0, 0, 0},  /* pnij_38.8h */
        {0x84560bef, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000007, 0, 0, 0},  /* pnij_32.8f */
        {0xc2acc171, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100000, 0, 0, 0},  /* pnij_10.5b */
        {0x0e21fc33, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100001, 0, 0, 0},  /* pnij_02.5a */
        {0x7fe59b19, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100002, 0, 0, 0},  /* pnij_14.10b */
        {0x79f4bfe3, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100003, 0, 0, 0},  /* pnij_06.10a */
        {0x83d5cb0e, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100004, 0, 0, 0},  /* pnij_27.7e */
        {0xaf08b230, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100005, 0, 0, 0},  /* pnij_19.7c */
        {0x70fbe579, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100006, 0, 0, 0},  /* pnij_39.9h */
        {0x3ed2c680, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100007, 0, 0, 0},  /* pnij_33.9f */
        {0xe86f787a, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* pnij_17.13b */
        {0x5092257d, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* pnij_24.12c */
        {0x22109aaa, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 0},  /* pnij_25.13c */
    }, MAPPER_PKB10B, 12, {0xFF, 0xFC, 0xDF}, CPS1_NONE, CPS1_NONE, NULL, 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_39},
    /* MAME qtono2j (cps1_12MHz), CPS_B_21_DEF mapper_TN2292 */
    {"qtono2j", "Quiz Tonosama no Yabou 2: Zenkoku-ban (Japan 950123)", CPS1_PLAIN, {1024 * K, 4096 * K, 64 * K, 256 * K}, CPSB_21_DEF, 19, {
        {0x9226eb5e, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* tn2j_30.11e */
        {0xd1d30da1, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* tn2j_37.11f */
        {0x015e6a8a, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* tn2j_31.12e */
        {0x1f139bcc, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* tn2j_38.12f */
        {0x86d27f71, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* tn2j_28.9e */
        {0x7a1ab87d, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* tn2j_35.9f */
        {0x9c384e99, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* tn2j_29.10e */
        {0x4c4b2a0a, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* tn2j_36.10f */
        {0xf2016a34, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* tn2-02m.4a */
        {0x094e0fb1, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 0},  /* tn2-04m.6a */
        {0xcb950cf9, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* tn2-01m.3a */
        {0x18a5bf59, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* tn2-03m.5a */
        {0xd0edd30b, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 0},  /* tn2-11m.4c */
        {0x426621c3, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 0},  /* tn2-13m.6c */
        {0xa34ece70, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 0},  /* tn2-10m.3c */
        {0xe04ff2f4, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 0},  /* tn2-12m.5c */
        {0xe464b969, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* tn2j_09.12a */
        {0xa40bf9a7, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* tn2j_18.11c */
        {0x5b3b931e, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 0},  /* tn2j_19.12c */
    }, MAPPER_TN2292, 12, {0xFF, 0xFC, 0xDF}, 0x36, 0x38, NULL, 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_40},
    /* MAME megaman (cps1_12MHz), CPS_B_21_DEF mapper_RCM63B */
    {"megaman", "Mega Man: The Power Battle (CPS1, USA 951006)", CPS1_PLAIN, {1536 * K, 8192 * K, 64 * K, 256 * K}, CPSB_21_DEF, 22, {
        {0x1cd33c7a, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* rcmu_23b.8f */
        {0x708268c4, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* rcmu_22b.7f */
        {0x4376ea95, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 0},  /* rcmu_21a.6f */
        {0x6ecdf13f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* rcm_01.3a */
        {0x944d4f0f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 0},  /* rcm_02.4a */
        {0x36f3073c, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* rcm_03.5a */
        {0x54e622ff, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* rcm_04.6a */
        {0x5dd131fd, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 0},  /* rcm_05.7a */
        {0xf0faf813, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 0},  /* rcm_06.8a */
        {0x826de013, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 0},  /* rcm_07.9a */
        {0xfbff64cf, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 0},  /* rcm_08.10a */
        {0x4dc8ada9, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 0},  /* rcm_10.3c */
        {0xf2b9ee06, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 0},  /* rcm_11.4c */
        {0xfed5f203, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 0},  /* rcm_12.5c */
        {0x5069d4a9, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 0},  /* rcm_13.6c */
        {0x303be3bd, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x600000, 0, 0, 0},  /* rcm_14.7c */
        {0x4f2d372f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x600002, 0, 0, 0},  /* rcm_15.8c */
        {0x93d97fde, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x600004, 0, 0, 0},  /* rcm_16.9c */
        {0x92371042, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x600006, 0, 0, 0},  /* rcm_17.10c */
        {0x22ac8f5f, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* rcm_09.11a */
        {0x80f1f8aa, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* rcm_18.11c */
        {0xf257dbe1, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 0},  /* rcm_19.12c */
    }, MAPPER_RCM63B, 12, {0xFF, 0xFE, 0xFF}, CPS1_NONE, CPS1_NONE, NULL, 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_41},
    /* MAME megamana (cps1_12MHz), CPS_B_21_DEF mapper_RCM63B */
    {"megamana", "Mega Man: The Power Battle (CPS1, Asia 951006)", CPS1_PLAIN, {1536 * K, 8192 * K, 128 * K, 256 * K}, CPSB_21_DEF, 22, {
        {0x61e4a397, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* rcma_23b.8f */
        {0x708268c4, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 1},  /* rcma_22b.7f */
        {0x4376ea95, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 1},  /* rcma_21a.6f */
        {0x6ecdf13f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* rcm_01.3a */
        {0x944d4f0f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* rcm_02.4a */
        {0x36f3073c, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* rcm_03.5a */
        {0x54e622ff, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* rcm_04.6a */
        {0x5dd131fd, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* rcm_05.7a */
        {0xf0faf813, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* rcm_06.8a */
        {0x826de013, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* rcm_07.9a */
        {0xfbff64cf, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* rcm_08.10a */
        {0x4dc8ada9, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* rcm_10.3c */
        {0xf2b9ee06, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* rcm_11.4c */
        {0xfed5f203, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* rcm_12.5c */
        {0x5069d4a9, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* rcm_13.6c */
        {0x303be3bd, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x600000, 0, 0, 1},  /* rcm_14.7c */
        {0x4f2d372f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x600002, 0, 0, 1},  /* rcm_15.8c */
        {0x93d97fde, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x600004, 0, 0, 1},  /* rcm_16.9c */
        {0x92371042, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x600006, 0, 0, 1},  /* rcm_17.10c */
        {0x9632d6ef, 128 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* rcm_09.12a */
        {0x80f1f8aa, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* rcm_18.11c */
        {0xf257dbe1, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* rcm_19.12c */
    }, MAPPER_RCM63B, 12, {0xFF, 0xFE, 0xFF}, CPS1_NONE, CPS1_NONE, "megaman", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_41},
    /* MAME rockmanj (cps1_12MHz), CPS_B_21_DEF mapper_RCM63B */
    {"rockmanj", "Rockman: The Power Battle (CPS1, Japan 950922)", CPS1_PLAIN, {1536 * K, 8192 * K, 128 * K, 256 * K}, CPSB_21_DEF, 22, {
        {0xefd96cb2, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* rcm_23a.8f */
        {0x8729a689, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* rcm_22a.7f */
        {0x517ccde2, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 0},  /* rcm_21a.6f */
        {0x6ecdf13f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* rcm_01.3a */
        {0x944d4f0f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* rcm_02.4a */
        {0x36f3073c, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* rcm_03.5a */
        {0x54e622ff, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* rcm_04.6a */
        {0x5dd131fd, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* rcm_05.7a */
        {0xf0faf813, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* rcm_06.8a */
        {0x826de013, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* rcm_07.9a */
        {0xfbff64cf, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* rcm_08.10a */
        {0x4dc8ada9, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* rcm_10.3c */
        {0xf2b9ee06, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* rcm_11.4c */
        {0xfed5f203, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* rcm_12.5c */
        {0x5069d4a9, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* rcm_13.6c */
        {0x303be3bd, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x600000, 0, 0, 1},  /* rcm_14.7c */
        {0x4f2d372f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x600002, 0, 0, 1},  /* rcm_15.8c */
        {0x93d97fde, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x600004, 0, 0, 1},  /* rcm_16.9c */
        {0x92371042, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x600006, 0, 0, 1},  /* rcm_17.10c */
        {0x9632d6ef, 128 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* rcm_09.12a */
        {0x80f1f8aa, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* rcm_18.11c */
        {0xf257dbe1, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* rcm_19.12c */
    }, MAPPER_RCM63B, 12, {0xFF, 0xFE, 0xFF}, CPS1_NONE, CPS1_NONE, "megaman", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_42},
    /* MAME pokonyan (cps1_10MHz), CPS_B_21_DEF mapper_pokonyan */
    {"pokonyan", "Pokonyan! Balloon (Japan 940322)", CPS1_PLAIN, {512 * K, 2048 * K, 64 * K, 256 * K}, CPSB_21_DEF, 23, {
        {0x196297bf, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* xmqq-12f.bin */
        {0x2d7ee2e9, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* xmqq-12h.bin */
        {0x8f6abf26, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* xmqq-13f.bin */
        {0x3fefe432, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* xmqq-13h.bin */
        {0x933ab76d, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000000, 0, 0, 0},  /* xmqq-4b.bin */
        {0xb098e7a9, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000001, 0, 0, 0},  /* xmqq-4a.bin */
        {0xb66d62d4, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000002, 0, 0, 0},  /* xmqq-9b.bin */
        {0x9c23e40b, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000003, 0, 0, 0},  /* xmqq-9a.bin */
        {0x63d06d6f, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000004, 0, 0, 0},  /* xmqq-5e.bin */
        {0xe2169bb5, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000005, 0, 0, 0},  /* xmqq-5c.bin */
        {0x113121f5, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000006, 0, 0, 0},  /* xmqq-8h.bin */
        {0xbeb00e07, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000007, 0, 0, 0},  /* xmqq-8f.bin */
        {0x05354905, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100000, 0, 0, 0},  /* xmqq-5b.bin */
        {0xbd40215e, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100001, 0, 0, 0},  /* xmqq-5a.bin */
        {0x9fa773ef, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100002, 0, 0, 0},  /* xmqq-10b.bin */
        {0x638d4bc7, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100003, 0, 0, 0},  /* xmqq-10a.bin */
        {0x72c45858, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100004, 0, 0, 0},  /* xmqq-7e.bin */
        {0xd91cda18, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100005, 0, 0, 0},  /* xmqq-7c.bin */
        {0x3cd8594b, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100006, 0, 0, 0},  /* xmqq-9h.bin */
        {0x1ec10bed, 128 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x100007, 0, 0, 0},  /* xmqq-9f.bin */
        {0x4e8b81a8, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* xmqq-13b.bin */
        {0x71ac69ad, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* xmqq-12c.bin */
        {0x71e29699, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 0},  /* xmqq-13c.bin */
    }, MAPPER_POKONYAN, 10, {0xBE, 0xFB, 0xFF}, 0x36, CPS1_NONE, NULL, 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_43},
    /* MAME mpumpkin (cps1_10MHz), CPS_B_21_DEF mapper_SFZ63B */
    {"mpumpkin", "Magical Pumpkin: Puroland de Daibouken (Japan 960712)", CPS1_PLAIN, {512 * K, 6144 * K, 64 * K, 256 * K}, CPSB_21_DEF, 16, {
        {0x38b9883a, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* mpa_23.8f */
        {0x7c8c0c22, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* mpa_01.3a */
        {0x23f95339, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 0},  /* mpa_02.4a */
        {0x107842a6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* mpa_03.5a */
        {0xfce457ae, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* mpa_04.6a */
        {0xba8f3585, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 0},  /* mpa_05.7a */
        {0x037f20cc, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 0},  /* mpa_06.8a */
        {0xba8f3585, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 0},  /* mpa_07.9a */
        {0x037f20cc, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 0},  /* mpa_08.10a */
        {0x870f3a2a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 0},  /* mpa_10.3c */
        {0x8923fc3a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 0},  /* mpa_11.4c */
        {0x87b88629, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 0},  /* mpa_12.5c */
        {0xa09a6acf, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 0},  /* mpa_13.6c */
        {0x0b5b1b72, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* mpa_09.12a */
        {0xcef6d39e, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* mpa_18.11c */
        {0x24947f8e, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 0},  /* mpa_19.12c */
    }, MAPPER_SFZ63B, 10, {0xBE, 0xFB, 0xFF}, CPS1_NONE, CPS1_NONE, NULL, 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, DIPS_43},
    /* MAME pang3 (pang3), CPS_B_21_DEF mapper_CP1B1F */
    {"pang3", "Pang! 3 (Europe 950601)", CPS1_PLAIN, {1024 * K, 4096 * K, 32 * K, 256 * K}, CPSB_21_DEF, 9, {
        {0xa213fa80, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* pa3e_17a.11l */
        {0x7169ea67, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* pa3e_16a.10l */
        {0x068a152c, 2048 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0x100000, 0},  /* pa3-01m.2c */
        {0x068a152c, 2048 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0x100000, 0x100000, 0},  /* pa3-01m.2c */
        {0x3a4a619d, 2048 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0x100000, 0},  /* pa3-07m.2f */
        {0x3a4a619d, 2048 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0x100000, 0x100000, 0},  /* pa3-07m.2f */
        {0xcb1423a2, 128 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0x008000, 0},  /* pa3_11.11f */
        {0x73a10d5d, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* pa3_05.10d */
        {0xaffa4f82, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 0},  /* pa3_06.11d */
    }, MAPPER_CP1B1F, 12, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, NULL, 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_PANG3, 0, 0, NULL},
    /* MAME pang3r1 (pang3), CPS_B_21_DEF mapper_CP1B1F */
    {"pang3r1", "Pang! 3 (Europe 950511)", CPS1_PLAIN, {1024 * K, 4096 * K, 32 * K, 256 * K}, CPSB_21_DEF, 9, {
        {0xd7041d32, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* pa3e_17.11l */
        {0x1be9a483, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* pa3e_16.10l */
        {0x068a152c, 2048 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0x100000, 1},  /* pa3-01m.2c */
        {0x068a152c, 2048 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0x100000, 0x100000, 1},  /* pa3-01m.2c */
        {0x3a4a619d, 2048 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0x100000, 1},  /* pa3-07m.2f */
        {0x3a4a619d, 2048 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0x100000, 0x100000, 1},  /* pa3-07m.2f */
        {0xcb1423a2, 128 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0x008000, 1},  /* pa3_11.11f */
        {0x73a10d5d, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* pa3_05.10d */
        {0xaffa4f82, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* pa3_06.11d */
    }, MAPPER_CP1B1F, 12, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, "pang3", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_PANG3, 0, 0, NULL},
    /* MAME pang3j (pang3), CPS_B_21_DEF mapper_CP1B1F */
    {"pang3j", "Pang! 3: Kaitou Tachi no Karei na Gogo (Japan 950511)", CPS1_PLAIN, {1024 * K, 4096 * K, 32 * K, 256 * K}, CPSB_21_DEF, 9, {
        {0x21f6e51f, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* pa3j_17.11l */
        {0xca1d7897, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* pa3j_16.10l */
        {0x068a152c, 2048 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0x100000, 1},  /* pa3-01m.2c */
        {0x068a152c, 2048 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0x100000, 0x100000, 1},  /* pa3-01m.2c */
        {0x3a4a619d, 2048 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0x100000, 1},  /* pa3-07m.2f */
        {0x3a4a619d, 2048 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0x100000, 0x100000, 1},  /* pa3-07m.2f */
        {0xcb1423a2, 128 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0x008000, 1},  /* pa3_11.11f */
        {0x73a10d5d, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* pa3_05.10d */
        {0xaffa4f82, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* pa3_06.11d */
    }, MAPPER_CP1B1F, 12, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, "pang3", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_PANG3, 0, 0, NULL},
    /* MAME pang3b (pang3), CPS_B_21_DEF mapper_CP1B1F */
    {"pang3b", "Pang! 3 (bootleg, set 1)", CPS1_PLAIN, {1024 * K, 4096 * K, 32 * K, 256 * K}, CPSB_21_DEF, 9, {
        {0x12138234, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* pa3w_17.11l */
        {0xd1ba585c, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* pa3w_16.10l */
        {0x068a152c, 2048 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0x100000, 1},  /* pa3-01m.2c */
        {0x068a152c, 2048 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0x100000, 0x100000, 1},  /* pa3-01m.2c */
        {0x3a4a619d, 2048 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0x100000, 1},  /* pa3-07m.2f */
        {0x3a4a619d, 2048 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0x100000, 0x100000, 1},  /* pa3-07m.2f */
        {0x90a08c46, 32 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* pa3_11.11f */
        {0x73a10d5d, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* pa3_05.10d */
        {0xaffa4f82, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* pa3_06.11d */
    }, MAPPER_CP1B1F, 12, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, "pang3", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_PANG3B, 0, 0, DIPS_35},
    /* MAME pang3b2 (pang3), CPS_B_21_DEF mapper_CP1B1F */
    {"pang3b2", "Pang! 3 (bootleg, set 2)", CPS1_PLAIN, {1024 * K, 4096 * K, 32 * K, 256 * K}, CPSB_21_DEF, 15, {
        {0x8d3fd82c, 256 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* 16.u70 */
        {0x654904c8, 256 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* 14.u72 */
        {0x42774e37, 256 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* 15.u71 */
        {0x531ea745, 256 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* 13.u73 */
        {0x45fc0a81, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000000, 0, 0, 0},  /* 4.u68 */
        {0x27668828, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000001, 0, 0, 0},  /* 2.u66 */
        {0xe051b2e9, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000002, 0, 0, 0},  /* 10.u69 */
        {0x4a68b194, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000003, 0, 0, 0},  /* 8.u63 */
        {0x91c8d782, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000004, 0, 0, 0},  /* 3.u67 */
        {0xfe32af5d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000005, 0, 0, 0},  /* 1.u65 */
        {0xf0bba5c7, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000006, 0, 0, 0},  /* 9.u62 */
        {0xc60c5e75, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000007, 0, 0, 0},  /* 7.u64 */
        {0xcb1423a2, 128 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0x008000, 1},  /* 11.u32 */
        {0x73a10d5d, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* 5.u34 */
        {0xaffa4f82, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* 6.u33 */
    }, MAPPER_CP1B1F, 12, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, "pang3", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_PANG3, 0, 0, NULL},
    /* MAME pang3b3 (pang3), CPS_B_17 mapper_CP1B1F */
    {"pang3b3", "Pang! 3 (bootleg, set 3)", CPS1_PLAIN, {1024 * K, 4096 * K, 32 * K, 256 * K}, CPSB_17, 9, {
        {0xdd3b95c0, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* u11l1_17.bin */
        {0x1be9a483, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* u10l1_16.bin */
        {0x068a152c, 2048 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0x100000, 1},  /* pa3-01m.2c */
        {0x068a152c, 2048 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0x100000, 0x100000, 1},  /* pa3-01m.2c */
        {0x3a4a619d, 2048 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0x100000, 1},  /* pa3-07m.2f */
        {0x3a4a619d, 2048 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0x100000, 0x100000, 1},  /* pa3-07m.2f */
        {0x278d786c, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0x008000, 0},  /* u11f1.bin */
        {0x73a10d5d, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* pa3_05.10d */
        {0xaffa4f82, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* pa3_06.11d */
    }, MAPPER_CP1B1F, 12, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, "pang3", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_PANG3, 0, 0, NULL},
    /* MAME pang3b4 (cps1_12MHz), CPS_B_21_DEF mapper_pang3b4 */
    {"pang3b4", "Pang! 3 (bootleg, set 4)", CPS1_PLAIN, {1024 * K, 4096 * K, 32 * K, 256 * K}, CPSB_21_DEF, 27, {
        {0xbf3ebe68, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x000000, 0, 0, 0},  /* 22.u30 */
        {0xd20db83c, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x000001, 0, 0, 0},  /* 26.u35 */
        {0x94d494c2, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x040000, 0, 0, 0},  /* 23.u31 */
        {0x38e43390, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x040001, 0, 0, 0},  /* 27.u36 */
        {0x8daf3814, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x080000, 0, 0, 0},  /* 20.u28 */
        {0xbb34e444, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x080001, 0, 0, 0},  /* 24.u33 */
        {0x54d0b680, 128 * K, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0x0C0000, 0, 0, 0},  /* 21.u29 */
        {0xd666ec70, 128 * K, CPS1_R_MAIN, CPS1_LOAD_ODD, 0x0C0001, 0, 0, 0},  /* 25.u34 */
        {0xd2b764a9, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000000, 0, 0, 0},  /* 14.u25 */
        {0xfb68be4e, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000001, 0, 0, 0},  /* 06.u15 */
        {0x0c73a1c7, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200000, 0, 0, 0},  /* 13.u24 */
        {0x475a5ef1, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200001, 0, 0, 0},  /* 05.u14 */
        {0x79673708, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000004, 0, 0, 0},  /* 10.u21 */
        {0xf706b466, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000005, 0, 0, 0},  /* 02.u11 */
        {0x6e36e963, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200004, 0, 0, 0},  /* 09.u20 */
        {0x7d15b9d7, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200005, 0, 0, 0},  /* 01.u10 */
        {0x3e293482, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000002, 0, 0, 0},  /* 16.u27 */
        {0x7e0ca927, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000003, 0, 0, 0},  /* 08.u17 */
        {0xa933434f, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200002, 0, 0, 0},  /* 15.u26 */
        {0x83b3fa5e, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200003, 0, 0, 0},  /* 07.u16 */
        {0x3c4dfb4f, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000006, 0, 0, 0},  /* 12.u23 */
        {0x44cd5e95, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x000007, 0, 0, 0},  /* 04.u13 */
        {0x29194b90, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200006, 0, 0, 0},  /* 11.u22 */
        {0x7e28974e, 256 * K, CPS1_R_GFX, CPS1_LOAD_GFX8, 0x200007, 0, 0, 0},  /* 03.u12 */
        {0xcb1423a2, 128 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0x008000, 1},  /* pa3_11.11f */
        {0x73a10d5d, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* pa3_05.10d */
        {0xaffa4f82, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* pa3_06.11d */
    }, MAPPER_PANG3B4, 12, {0xFF, 0xBC, 0xBF}, CPS1_NONE, CPS1_NONE, "pang3", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_PANG3B4, 0, 0, DIPS_45},
    /* MAME pang3b5 (pang3), CPS_B_21_DEF mapper_CP1B1F_boot */
    {"pang3b5", "Pang! 3 (bootleg, set 5)", CPS1_PLAIN, {1024 * K, 4096 * K, 32 * K, 256 * K}, CPSB_21_DEF, 13, {
        {0xd7041d32, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* pa3e_17.11l */
        {0x1be9a483, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* pa3e_16.10l */
        {0x22c934c4, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* 1.2c */
        {0x51031180, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 0},  /* 7.2f */
        {0xac119a46, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* 3.4c */
        {0x2e1d35f2, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* 9.4f */
        {0x07c85e9b, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 0},  /* 2.3c */
        {0x325cc0b7, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 0},  /* 8.3f */
        {0x4ad13297, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 0},  /* 4.5c */
        {0x026d0cd2, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 0},  /* 10.5f */
        {0xcb1423a2, 128 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0x008000, 1},  /* pa3_11.11f */
        {0x73a10d5d, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* pa3_05.10d */
        {0xaffa4f82, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* pa3_06.11d */
    }, MAPPER_CP1B1F_BOOT, 12, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, "pang3", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_PANG3, 0, 0, NULL},
    /* MAME wofch (qsound), CPS_B_21_DEF mapper_TK263B */
    {"wofch", "Tenchi wo Kurau II: Sekiheki no Tatakai (CPS Changer, Japan 921031)", CPS1_QSOUND, {1024 * K, 4096 * K, 128 * K, 2048 * K}, CPSB_21_DEF, 15, {
        {0x4e0b8dee, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* tk2=ch=_23.8f */
        {0xd0937a8d, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* tk2=ch=_22.7f */
        {0x0d9cb9bf, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* tk2-1m.3a */
        {0x45227027, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 0},  /* tk2-3m.5a */
        {0xc5ca2460, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* tk2-2m.4a */
        {0xe349551c, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* tk2-4m.6a */
        {0xe4a44d53, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 0},  /* tk2=ch=_05.7a */
        {0x58066ba8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 0},  /* tk2=ch=_06.8a */
        {0xcc9006c9, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 0},  /* tk2=ch=_07.9a */
        {0xd4a19a02, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 0},  /* tk2=ch=_08.10a */
        {0xc9183a0d, 128 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* tk2_qa.5k */
        {0x611268cf, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* tk2-q1.1k */
        {0x20f55ca9, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x080000, 0, 0, 0},  /* tk2-q2.2k */
        {0xbfcf6f52, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x100000, 0, 0, 0},  /* tk2-q3.3k */
        {0x36642e88, 512 * K, CPS1_R_QSOUND, CPS1_LOAD_PLAIN, 0x180000, 0, 0, 0},  /* tk2-q4.4k */
    }, MAPPER_TK263B, 12, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, NULL, 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_WOF, 0, 0, NULL},
    /* MAME sfzch (cps1_12MHz), CPS_B_21_DEF mapper_SFZ63B */
    {"sfzch", "Street Fighter Zero (CPS Changer, Japan 951020)", CPS1_PLAIN, {2048 * K, 8192 * K, 64 * K, 256 * K}, CPSB_21_DEF, 23, {
        {0x1140743f, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* sfzch23 */
        {0x8d9b2480, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 0},  /* sfza22 */
        {0x5435225d, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 0},  /* sfzch21 */
        {0x806e8f38, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x180000, 0, 0, 0},  /* sfza20 */
        {0x0dd53e62, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 0},  /* sfz_01.3a */
        {0x94c31e3f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 0},  /* sfz_02.4a */
        {0x9584ac85, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 0},  /* sfz_03.5a */
        {0xb983624c, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 0},  /* sfz_04.6a */
        {0x2b47b645, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 0},  /* sfz_05.7a */
        {0x74fd9fb1, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 0},  /* sfz_06.8a */
        {0xbb2c734d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 0},  /* sfz_07.9a */
        {0x454f7868, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 0},  /* sfz_08.10a */
        {0x2a7d675e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 0},  /* sfz_10.3c */
        {0xe35546c8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 0},  /* sfz_11.4c */
        {0xf122693a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 0},  /* sfz_12.5c */
        {0x7cf942c8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 0},  /* sfz_13.6c */
        {0x09038c81, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x600000, 0, 0, 0},  /* sfz_14.7c */
        {0x1aa17391, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x600002, 0, 0, 0},  /* sfz_15.8c */
        {0x19a5abd6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x600004, 0, 0, 0},  /* sfz_16.9c */
        {0x248b3b73, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x600006, 0, 0, 0},  /* sfz_17.10c */
        {0xc772628b, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* sfz_09.12a */
        {0x61022b2d, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 0},  /* sfz_18.11c */
        {0x3b5886d5, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 0},  /* sfz_19.12c */
    }, MAPPER_SFZ63B, 12, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, NULL, 0, 0x000000, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, NULL},
    /* MAME sfach (cps1_12MHz), CPS_B_21_DEF mapper_SFZ63B */
    {"sfach", "Street Fighter Alpha: Warriors' Dreams (CPS Changer, Publicity USA 950727)", CPS1_PLAIN, {2048 * K, 8192 * K, 64 * K, 256 * K}, CPSB_21_DEF, 23, {
        {0x02a1a853, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* sfach23 */
        {0x8d9b2480, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 1},  /* sfza22 */
        {0x5435225d, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 1},  /* sfzch21 */
        {0x806e8f38, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x180000, 0, 0, 1},  /* sfza20 */
        {0x0dd53e62, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* sfz01 */
        {0x94c31e3f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* sfz02 */
        {0x9584ac85, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* sfz03 */
        {0xb983624c, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* sfz04 */
        {0x2b47b645, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* sfz05 */
        {0x74fd9fb1, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* sfz06 */
        {0xbb2c734d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* sfz07 */
        {0x454f7868, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* sfz08 */
        {0x2a7d675e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* sfz10 */
        {0xe35546c8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* sfz11 */
        {0xf122693a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* sfz12 */
        {0x7cf942c8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* sfz13 */
        {0x09038c81, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x600000, 0, 0, 1},  /* sfz14 */
        {0x1aa17391, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x600002, 0, 0, 1},  /* sfz15 */
        {0x19a5abd6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x600004, 0, 0, 1},  /* sfz16 */
        {0x248b3b73, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x600006, 0, 0, 1},  /* sfz17 */
        {0xc772628b, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sfz09 */
        {0x61022b2d, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sfz18 */
        {0x3b5886d5, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* sfz19 */
    }, MAPPER_SFZ63B, 12, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, "sfzch", 0, 0x000000, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, NULL},
    /* MAME sfzbch (cps1_12MHz), CPS_B_21_DEF mapper_SFZ63B */
    {"sfzbch", "Street Fighter Zero (CPS Changer, Brazil 950727)", CPS1_PLAIN, {2048 * K, 8192 * K, 64 * K, 256 * K}, CPSB_21_DEF, 23, {
        {0x53699f68, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x000000, 0, 0, 0},  /* sfzbch23 */
        {0x8d9b2480, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x080000, 0, 0, 1},  /* sfza22 */
        {0x5435225d, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x100000, 0, 0, 1},  /* sfzch21 */
        {0x806e8f38, 512 * K, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 0x180000, 0, 0, 1},  /* sfza20 */
        {0x0dd53e62, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000000, 0, 0, 1},  /* sfz_01.3a */
        {0x94c31e3f, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000002, 0, 0, 1},  /* sfz_02.4a */
        {0x9584ac85, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000004, 0, 0, 1},  /* sfz_03.5a */
        {0xb983624c, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x000006, 0, 0, 1},  /* sfz_04.6a */
        {0x2b47b645, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200000, 0, 0, 1},  /* sfz_05.7a */
        {0x74fd9fb1, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200002, 0, 0, 1},  /* sfz_06.8a */
        {0xbb2c734d, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200004, 0, 0, 1},  /* sfz_07.9a */
        {0x454f7868, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x200006, 0, 0, 1},  /* sfz_08.10a */
        {0x2a7d675e, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400000, 0, 0, 1},  /* sfz_10.3c */
        {0xe35546c8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400002, 0, 0, 1},  /* sfz_11.4c */
        {0xf122693a, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400004, 0, 0, 1},  /* sfz_12.5c */
        {0x7cf942c8, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x400006, 0, 0, 1},  /* sfz_13.6c */
        {0x09038c81, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x600000, 0, 0, 1},  /* sfz_14.7c */
        {0x1aa17391, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x600002, 0, 0, 1},  /* sfz_15.8c */
        {0x19a5abd6, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x600004, 0, 0, 1},  /* sfz_16.9c */
        {0x248b3b73, 512 * K, CPS1_R_GFX, CPS1_LOAD_GFX4, 0x600006, 0, 0, 1},  /* sfz_17.10c */
        {0xc772628b, 64 * K, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sfz_09.12a */
        {0x61022b2d, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x000000, 0, 0, 1},  /* sfz_18.11c */
        {0x3b5886d5, 128 * K, CPS1_R_OKI, CPS1_LOAD_PLAIN, 0x020000, 0, 0, 1},  /* sfz_19.12c */
    }, MAPPER_SFZ63B, 12, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, "sfzch", 0, 0x000000, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, NULL},
};
const int cps1_game_count = (int)(sizeof cps1_games / sizeof cps1_games[0]);
