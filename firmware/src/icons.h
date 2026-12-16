// [AI-GENERATED: Claude Code]
/**
 * @file icons.h
 * @brief 8x8 monochrome icons (flash) with one colour each, one per gesture class (C5.1).
 *        Bitmap: 8 bytes, byte 0 = top row, bit 7 = leftmost column.
 */
#ifndef ICONS_H
#define ICONS_H

#include <stdint.h>

#define ICON_LEARN_OK 100 /* pseudo id for the learn-mode check mark */

/**
 * Looks up the 8x8 bitmap of an icon.
 * @param id -1 (unknown), 0..8 gestures, 9..12 learned slots (digit 1..4), ICON_LEARN_OK.
 *           Any other id gives the UNKNOWN bitmap.
 * @return pointer to 8 bitmap bytes in flash (byte 0 = top row, bit 7 = leftmost column);
 *         never NULL.
 */
const uint8_t *icon_bitmap(int8_t id);

/**
 * Looks up the colour of an icon.
 * @param id as icon_bitmap().
 * @param rgb output, 3 bytes R,G,B (raw colour, before the display cap).
 * @return nothing.
 */
void icon_color(int8_t id, uint8_t rgb[3]);

/**
 * Draw a circle icon (CIRCLE_CW / CIRCLE_CCW) turned k x 22.5 degrees clockwise: the ring itself never moves, only
 * the bright head with its full arrowhead, the fade and the gap travel round it. Clears the framebuffer first.
 * @param id GESTURE_CIRCLE_CW or GESTURE_CIRCLE_CCW (any other id draws the clockwise icon in that id's colour)
 * @param k  turn 0..15 (taken modulo 16)
 * @return nothing.
 */
void icon_draw_circle(int8_t id, uint8_t k);

/**
 * Upright direction of an arrow icon.
 * @param id as icon_bitmap().
 * @return 0 (up), 2 (right), 4 (down) or 6 (left) in 45-degree steps clockwise from up; -1 if id is not an arrow
 */
int8_t icon_arrow_dir(int8_t id);

/**
 * The thin arrow bitmap for one of 8 directions (crisp at the diagonals, unlike a turned bitmap).
 * @param dir 0..7 = dir x 45 degrees clockwise from up (taken modulo 8)
 * @return pointer to 8 bitmap bytes in flash, same layout as icon_bitmap()
 */
const uint8_t *icon_arrow8(uint8_t dir);

/**
 * Draws the icon for id onto the framebuffer (display_draw_bitmap with its colour).
 * @param id as icon_bitmap().
 * @return nothing.
 */
void icon_show(int8_t id);

#endif /* ICONS_H */
// [END AI-GENERATED]
