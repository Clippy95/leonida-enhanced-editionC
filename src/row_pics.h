/* The pictures beside rows in Settings (rowpic.h), as the payload has them: rowpics/<row>/<setting>.jpg, in the program once for all versions of the game
   (row_pics.c, mk_row_pics_h.py). */
#ifndef LEONIDA_ROW_PICS_H
#define LEONIDA_ROW_PICS_H
#include <stdint.h>
#define RP_W 512   /* rows of 2048 B: the game keeps the pixels of such a picture without gaps */
#define RP_H 288
/* The picture of a row (in the order of port/tabrows.py PICTURES) at this setting, as RGBA. 0 = there is none, or it could not be read; rgba is then anything */
int row_pic(uint32_t row, uint32_t setting, uint8_t *rgba);
#endif
