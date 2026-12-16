// [AI-GENERATED: Claude Code]
/**
 * @file icons.c
 * @brief Icon bitmaps and colours. See icons.h. All tables are static const (flash).
 */
#include <stdbool.h>

#include "icons.h"
#include "display.h"
#include "gesture_ids.h"

#define N_ICONS 15u /* index 0 = UNKNOWN(-1), 1..13 = ids 0..12, 14 = LEARN_OK */
#define IDX_UNKNOWN 0u
#define IDX_LEARN_OK 14u

static const uint8_t k_bitmap[N_ICONS][8] = {
    /* -1 UNKNOWN: question mark */
    {0x3C, 0x66, 0x06, 0x0C, 0x18, 0x18, 0x00, 0x18},
    /* 0 NONE: blank */
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
    /* 1 SWIPE_RIGHT: arrow right, 2 px shaft on the centre line (2026-12-16) */
    {0x00, 0x04, 0x02, 0xFF, 0xFF, 0x02, 0x04, 0x00},
    /* 2 SWIPE_LEFT: arrow left (mirror of right) */
    {0x00, 0x20, 0x40, 0xFF, 0xFF, 0x40, 0x20, 0x00},
    /* 3 RAISE: arrow up, 2 px shaft on the centre line */
    {0x18, 0x3C, 0x5A, 0x18, 0x18, 0x18, 0x18, 0x18},
    /* 4 PUSH_DOWN: arrow down (mirror of up) */
    {0x18, 0x18, 0x18, 0x18, 0x18, 0x5A, 0x3C, 0x18},
    /* 5 CIRCLE_CW: fixed 16-pixel ring, clockwise arc fading into a full arrowhead (upright view) */
    {0x10, 0x38, 0x50, 0x42, 0x42, 0x42, 0x3C, 0x00},
    /* 6 CIRCLE_CCW: the same, mirrored left-right */
    {0x08, 0x1C, 0x0A, 0x42, 0x42, 0x42, 0x3C, 0x00},
    /* 7 TWIST: small 4x4 hourglass in the centre (was full 8x8 until 2026-12-16) */
    {0x00, 0x00, 0x3C, 0x18, 0x18, 0x3C, 0x00, 0x00},
    /* 8 THRUST: target */
    {0x3C, 0x42, 0x99, 0xA5, 0xA5, 0x99, 0x42, 0x3C},
    /* 9..12 learned slots: digits 1..4 */
    {0x18, 0x38, 0x18, 0x18, 0x18, 0x18, 0x7E, 0x00},
    {0x3C, 0x66, 0x06, 0x0C, 0x18, 0x30, 0x7E, 0x00},
    {0x3C, 0x66, 0x06, 0x1C, 0x06, 0x66, 0x3C, 0x00},
    {0x0C, 0x1C, 0x3C, 0x6C, 0x7E, 0x0C, 0x0C, 0x00},
    /* LEARN_OK: check mark */
    {0x00, 0x01, 0x03, 0x06, 0x8C, 0xD8, 0x70, 0x20}
};

static const uint8_t k_color[N_ICONS][3] = {
    {255, 128, 0},   /* UNKNOWN orange */
    {0, 0, 0},       /* NONE */
    {255, 0, 0},     /* SWIPE_RIGHT red */
    {0, 0, 255},     /* SWIPE_LEFT blue */
    {0, 255, 0},     /* RAISE green */
    {255, 255, 0},   /* PUSH_DOWN yellow */
    {0, 255, 255},   /* CIRCLE_CW cyan */
    {255, 0, 255},   /* CIRCLE_CCW magenta */
    {255, 255, 255}, /* TWIST white */
    {255, 64, 64},   /* THRUST salmon */
    {160, 0, 255},   /* learned 1..4 purple */
    {160, 0, 255},
    {160, 0, 255},
    {160, 0, 255},
    {0, 255, 0}      /* LEARN_OK green */
};

/**
 * The arrow in 8 directions, index d = 0..7 = d x 45 degrees clockwise from up (0 up, 2 right, 4 down, 6 left).
 * Hand-drawn so diagonals stay crisp (a turned bitmap smears them) and every arrow is centred on the matrix: the
 * straight ones have a 2 px shaft on the centre line (cols/rows 3-4), the diagonals a 1 px shaft on the diagonal
 * through the centre. 0 and 1 are drawn; the rest are exact 90-degree turns and mirror images of them.
 */
static const uint8_t k_arrow8[8][8] = {
    {0x18, 0x3C, 0x5A, 0x18, 0x18, 0x18, 0x18, 0x18},   /* up */
    {0x07, 0x03, 0x05, 0x08, 0x10, 0x20, 0x40, 0x80},   /* up-right */
    {0x00, 0x04, 0x02, 0xFF, 0xFF, 0x02, 0x04, 0x00},   /* right */
    {0x80, 0x40, 0x20, 0x10, 0x08, 0x05, 0x03, 0x07},   /* down-right */
    {0x18, 0x18, 0x18, 0x18, 0x18, 0x5A, 0x3C, 0x18},   /* down */
    {0x01, 0x02, 0x04, 0x08, 0x10, 0xA0, 0xC0, 0xE0},   /* down-left */
    {0x00, 0x20, 0x40, 0xFF, 0xFF, 0x40, 0x20, 0x00},   /* left */
    {0xE0, 0xC0, 0xA0, 0x10, 0x08, 0x04, 0x02, 0x01},   /* up-left */
};

/**
 * Circle icons drawn from a FIXED ring so turning them never moves the ring: the 16 ring pixels (a 6x6 rounded square
 * centred on the matrix), listed clockwise from the top; one ring step is one 22.5-degree turn. Packed 0xRC.
 */
static const uint8_t k_ring[16] = {0x14, 0x15, 0x26, 0x36, 0x46, 0x56, 0x65, 0x64, 0x63, 0x62, 0x51, 0x41, 0x31, 0x21, 0x12, 0x13};
/**
 * Arrowhead pixels when the head is ring pixel h (packed 0xRC, 0xFF = unused): a full chevron pointing along the
 * ring's direction of travel at h. Straight runs get a ">" (two barbs one step back); the diagonal corners get an
 * "L" with two-pixel arms. It may reach outside the ring (bulkier, but reads as an arrow at every angle).
 */
static const uint8_t k_ring_head[16][4] = {
    {0x23, 0x03, 0xFF, 0xFF},
    {0x24, 0x04, 0xFF, 0xFF},
    {0x16, 0x06, 0x25, 0x24},
    {0x27, 0x25, 0xFF, 0xFF},
    {0x37, 0x35, 0xFF, 0xFF},
    {0x47, 0x45, 0xFF, 0xFF},
    {0x55, 0x45, 0x66, 0x67},
    {0x75, 0x55, 0xFF, 0xFF},
    {0x74, 0x54, 0xFF, 0xFF},
    {0x73, 0x53, 0xFF, 0xFF},
    {0x61, 0x71, 0x52, 0x53},
    {0x52, 0x50, 0xFF, 0xFF},
    {0x42, 0x40, 0xFF, 0xFF},
    {0x32, 0x30, 0xFF, 0xFF},
    {0x22, 0x32, 0x11, 0x10},
    {0x22, 0x02, 0xFF, 0xFF}
};
/** Ring index of the head for the upright clockwise icon. */
#define RING_HEAD0 0u
/** Arc length in ring pixels (the other 2 form the gap, so head and tail never touch). */
#define RING_ARC 14u
/**
 * Arc brightness from the head (index 0) back to the tail: even steps in PERCEIVED lightness (CIE 1976 L*, linear
 * from L* = 21 to 100, back to LED duty with Y = ((L* + 16) / 116)^3), because the eye sees LED duty roughly as its
 * cube root and a linear fade looks flat. The tail is 8/255, the dimmest value DISPLAY_CAP 32 still shows.
 */
static const uint8_t k_ring_fade[RING_ARC] = {255, 217, 183, 152, 125, 102, 82, 64, 49, 37, 27, 19, 13, 8};

/**
 * Maps a gesture or pseudo id to an index into k_bitmap / k_color.
 * @param id -1 (unknown), 0..12 gesture and learned-slot ids, ICON_LEARN_OK (100); any other
 *           value is unsupported.
 * @return table index: id + 1 for 0..12, IDX_LEARN_OK for ICON_LEARN_OK, otherwise IDX_UNKNOWN.
 */
static uint8_t icon_index(int8_t id)
{
    if (id == (int8_t)ICON_LEARN_OK) {
        return (uint8_t)IDX_LEARN_OK;
    }
    if (id >= 0 && id <= (int8_t)(GESTURE_LEARNED_BASE + GESTURE_MAX_LEARNED - 1)) {
        return (uint8_t)((uint8_t)id + 1u);
    }
    return (uint8_t)IDX_UNKNOWN;
}

const uint8_t *icon_bitmap(int8_t id)
{
    return k_bitmap[icon_index(id)];
}

int8_t icon_arrow_dir(int8_t id)
{
    switch (id) {
    case GESTURE_RAISE:
        return 0;
    case GESTURE_SWIPE_RIGHT:
        return 2;
    case GESTURE_PUSH_DOWN:
        return 4;
    case GESTURE_SWIPE_LEFT:
        return 6;
    default:
        return -1;
    }
}

const uint8_t *icon_arrow8(uint8_t dir)
{
    return k_arrow8[dir & 7u];
}

void icon_draw_circle(int8_t id, uint8_t k)
{
    uint8_t rgb[3];
    uint8_t h;
    uint8_t j;
    bool mirror = (id == (int8_t)GESTURE_CIRCLE_CCW);   /* CCW = CW mirrored left-right, turned the other way */
    icon_color(id, rgb);
    display_clear();
    h = (uint8_t)((mirror ? (uint8_t)(RING_HEAD0 + 16u - (k & 15u)) : (uint8_t)(RING_HEAD0 + (k & 15u))) & 15u);
    for (j = 0u; j < (uint8_t)(RING_ARC + 4u); j++) {
        uint8_t rc;
        uint16_t v;
        uint8_t col;
        if (j < RING_ARC) {
            rc = k_ring[(uint8_t)(h + 16u - j) & 15u];
            v = k_ring_fade[j];
        } else {
            rc = k_ring_head[h][j - RING_ARC];
            v = 255u;
            if (rc == 0xFFu) {
                continue;              /* unused head slot */
            }
        }
        col = (uint8_t)(rc & 0x0Fu);
        if (mirror) {
            col = (uint8_t)(7u - col);
        }
        display_set((uint8_t)(rc >> 4), col, (uint8_t)((rgb[0] * v) / 255u), (uint8_t)((rgb[1] * v) / 255u),
                    (uint8_t)((rgb[2] * v) / 255u));
    }
}

void icon_color(int8_t id, uint8_t rgb[3])
{
    uint8_t i = icon_index(id);
    rgb[0] = k_color[i][0];
    rgb[1] = k_color[i][1];
    rgb[2] = k_color[i][2];
}

void icon_show(int8_t id)
{
    uint8_t i = icon_index(id);
    display_draw_bitmap(k_bitmap[i], k_color[i][0], k_color[i][1], k_color[i][2]);
}
// [END AI-GENERATED]
