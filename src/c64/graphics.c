#ifdef __C64__

/*
  Graphics functionality

  The Atari client's graphics on the C64: the Atari draws the game in ANTIC
  mode 4, whose 4 colour characters are the C64's multicolour characters,
  pixel for pixel, so this is the Atari's graphics.c with its character set
  (support/atari/charset.fnt) in multicolour text mode. Pixel colours, the
  Atari's:
    00 background (blue), 01 $D022 (black: the shadows),
    10 $D023 (orange: the highlights), 11 colour RAM (white, or green for
    the characters from $80 on, the Atari's inverse characters).
  25 rows, the height the 40 column layout was drawn for (the Atari has 26).

  VIC bank 3: screen $C000, character set $C800 (the game ends below $C000:
  see the Makefile).
*/

#include <c64.h>
#include <peekpoke.h>
#include <string.h>
#include <stdlib.h>

#include "../platform-specific/graphics.h"

#ifdef C64U
#include "c64u.h"
#endif

extern unsigned char charset[];

#define SCREEN_LOC ((uint8_t*)0xC000)
#define CHARSET_LOC ((uint8_t*)0xC800)
#define COLOR_OFFSET 0x1800 // colour RAM less screen

#define xypos(x,y) (SCREEN_LOC + (x) + (y)*WIDTH)

#define COL_BACKGROUND COLOR_BLUE
#define COL_SHADOW COLOR_BLACK
#define COL_HIGHLIGHT COLOR_ORANGE
#define COL_TEXT (8 + COLOR_WHITE)     // 8: a multicolour character
#define COL_TEXT_ALT (8 + COLOR_GREEN)

unsigned char colorMode=0;
static unsigned char screenBackup[WIDTH*HEIGHT];

const unsigned char diceChars[] = {
  // Normal dice
  0x41, 0x40, 0x42, 0x40, 0x45, 0x40, 0x43, 0x40, 0x44, // 1
  0x41, 0x40, 0x47, 0x40, 0x40, 0x40, 0x48, 0x40, 0x44, // 2
  0x41, 0x40, 0x47, 0x40, 0x45, 0x40, 0x48, 0x40, 0x44, // 3
  0x46, 0x40, 0x47, 0x40, 0x40, 0x40, 0x48, 0x40, 0x49, // 4
  0x46, 0x40, 0x47, 0x40, 0x45, 0x40, 0x48, 0x40, 0x49, // 5
  0x46, 0x40, 0x47, 0x4A, 0x40, 0x4B, 0x48, 0x40, 0x49, // 6

  // Kept dice
  0x21, 0x4C, 0x22, 0x20, 0x25, 0x20, 0x23, 0x4D, 0x24, // 1
  0x21, 0x4C, 0x27, 0x20, 0x20, 0x20, 0x28, 0x4D, 0x24, // 2
  0x21, 0x4C, 0x27, 0x20, 0x25, 0x20, 0x28, 0x4D, 0x24, // 3
  0x26, 0x4C, 0x27, 0x20, 0x20, 0x20, 0x28, 0x4D, 0x29, // 4
  0x26, 0x4C, 0x27, 0x20, 0x25, 0x20, 0x28, 0x4D, 0x29, // 5
  0x26, 0x4C, 0x27, 0x2A, 0x20, 0x2B, 0x28, 0x4D, 0x29, // 6

  // Buttons; lit is the same tile inverted, +0x80 per byte
  0x41, 0x40, 0x42, 0x2C, 0x2D, 0x2E, 0x43, 0x40, 0x44, // roll
  0xC1, 0xC0, 0xC2, 0xAC, 0xAD, 0xAE, 0xC3, 0xC0, 0xC4, // roll lit
  0x41, 0x40, 0x42, 0x7D, 0x7E, 0x7F, 0x43, 0x40, 0x44, // bank
  0xC1, 0xC0, 0xC2, 0xFD, 0xFE, 0xFF, 0xC3, 0xC0, 0xC4  // bank lit
};

// Zero based indices into the table above
#define TILE_ROLL      12
#define TILE_ROLL_LIT  13
#define TILE_BANK      14
#define TILE_BANK_LIT  15

uint8_t cursorUpper[] = {177,182,182,182,178,0,0,0,0,0};
uint8_t cursorLower[] = {179,182,182,182,180,0,0,0,0,0};

// A character and its colour
static void put(uint8_t *pos, uint8_t c) {
  *pos = c;
  pos[COLOR_OFFSET] = (c & 0x80) ? COL_TEXT_ALT : COL_TEXT;
}

static void fill(uint8_t *pos, uint8_t c, uint8_t w) {
  memset(pos, c, w);
  memset(pos + COLOR_OFFSET, (c & 0x80) ? COL_TEXT_ALT : COL_TEXT, w);
}

static void putn(uint8_t *pos, const uint8_t *src, uint8_t n) {
  while (n--)
    put(pos++, *src++);
}

// The colour RAM to match the whole screen (after a restore)
static void recolor(void) {
  static unsigned int n;
  static uint8_t *pos;
  pos = SCREEN_LOC;
  for (n = 0; n < WIDTH*HEIGHT; ++n, ++pos)
    pos[COLOR_OFFSET] = (*pos & 0x80) ? COL_TEXT_ALT : COL_TEXT;
}

unsigned char cycleNextColor() {
  return 0;
}

void setColorMode(unsigned char mode) {
  colorMode = mode;
}

void initGraphics() {
#ifdef C64U
  // The Command Interface and server screen, in the normal text screen
  c64u_startup();
#endif

  waitvsync();
  VIC.ctrl1 &= ~0x10;  // blank while setting up

  memcpy(CHARSET_LOC, charset, 1024);
  memcpy(CHARSET_LOC + 1024, charset, 1024);  // $80-$FF: the same, in the alternate colour
  resetScreen(false);

  CIA2.pra = (CIA2.pra & ~3);  // VIC bank 3 ($C000)
  VIC.addr = 0x02;             // screen $C000, characters $C800
  VIC.spr_ena = 0;
  VIC.bordercolor = COL_BACKGROUND;
  VIC.bgcolor0 = COL_BACKGROUND;
  VIC.bgcolor1 = COL_SHADOW;
  VIC.bgcolor2 = COL_HIGHLIGHT;
  VIC.ctrl2 |= 0x10;           // multicolour
  VIC.ctrl1 = (VIC.ctrl1 | 0x10) & 0x7F; // bit 7 is the raster compare's 9th bit
}

bool saveScreenBuffer() {
  memcpy(screenBackup, SCREEN_LOC, WIDTH*HEIGHT);
  return true;
}

void restoreScreenBuffer() {
  waitvsync();
  memcpy(SCREEN_LOC, screenBackup, WIDTH*HEIGHT);
  recolor();
}

void drawText(unsigned char x, unsigned char y, char* s) {
  static unsigned char c;
  static unsigned char* pos;

  pos = xypos(x,y);

  while(c=*s++) {
    if (c<65 && c>=32) c-=32;
    put(pos++, c);
  }
}

void drawChar(unsigned char x, unsigned char y, char c, unsigned char alt) {
  if (c<65 && c>=32) c-=32;
  if (alt) {
    if (c<65 || c> 90)
      c+=128;
    else
      c+=32;
  }
  put(xypos(x,y), c);
}

void drawTextAlt(unsigned char x, unsigned char y, char* s) {
  static unsigned char c;
  static unsigned char* pos;

  pos = xypos(x,y);

  while(c=*s++) {
    if (c<65 && c>=32) c-=32;
    if (c<65 || c> 90)
      c+=128;
    else
      c+=32;

    put(pos++, c);
  }
}

void resetScreen(bool forBorderScreen) {
  static uint8_t i;
  waitvsync();
  setColorMode(colorMode);
  // Clear screen memory
  if (!forBorderScreen) {
    fill(SCREEN_LOC, 0, 250);
    fill(SCREEN_LOC + 250, 0, 250);
    fill(SCREEN_LOC + 500, 0, 250);
    fill(SCREEN_LOC + 750, 0, 250);
  } else {
    // Keep the dice in the four corners
    for (i = 3; i < HEIGHT-3; ++i)
      fill(xypos(0,i), 0, WIDTH);
    for(i=0;i<3;i++) {
      fill(xypos(3,i),0,WIDTH-6);
      fill(xypos(3,HEIGHT-1-i),0,WIDTH-6);
    }
  }
}

void drawDie(unsigned char x, unsigned char y, unsigned char s, bool isSelected, bool isHighlighted) {
  static const unsigned char *source;
  static unsigned char *dest;
  static unsigned char idx;

  if (s>=1 && s<=6) {
    idx = s-1;
    if (isSelected)
      idx += 6;          // kept
  } else if (s==DIE_ROLL) {
    idx = isHighlighted ? TILE_ROLL_LIT : TILE_ROLL;
  } else if (s==DIE_BANK) {
    idx = isHighlighted ? TILE_BANK_LIT : TILE_BANK;
  } else {
    return;
  }

  source = diceChars + idx*9;

  // Draw the dice to the screen
  dest = xypos(x,y);
  putn(dest, source, 3);
  putn(dest+40, source+3, 3);
  putn(dest+80, source+6, 3);
}

void drawIcon(unsigned char x, unsigned char y, unsigned char icon) {
  put(xypos(x,y),icon);
}

void drawBlank(unsigned char x, unsigned char y) {
  put(xypos(x,y),0);
}

void drawSpace(unsigned char x, unsigned char y, unsigned char w) {
  fill(xypos(x,y),0,w);
}

void drawConnectionIcon(unsigned char x, unsigned char y) {
  put(xypos(x,y), 0x03);
  put(xypos(x,y)+1, 0x04);
}

void drawLine(unsigned char x, unsigned char y, unsigned char w) {
  fill(xypos(x,y),82,w);
}

// Blank the 3x3 cell a die occupies, leaving the strip box around it alone.
void drawDieSpace(unsigned char x, unsigned char y) {
  static unsigned char* pos;

  pos = xypos(x,y);
  fill(pos,0,3);
  fill(pos+40,0,3);
  fill(pos+80,0,3);
}

// Verticals are the same 124 the box sides use; the tees weld it to the rules.
void drawBoxDivider(unsigned char x, unsigned char y, unsigned char h) {
  static unsigned char i;
  static unsigned char* pos;

  pos = xypos(x,y);
  put(pos, ICON_TEE_TOP);

  for(i=0;i<h;i++) {
    pos+=40;
    put(pos, 124);
  }

  put(pos+40, ICON_TEE_BOTTOM);
}

// 40 columns spaces the tiles far enough apart to need no extra weight
void drawBoxDividerWide(unsigned char x, unsigned char y, unsigned char h) {
  drawBoxDivider(x,y,h);
}


void drawBox(unsigned char x, unsigned char y, unsigned char w, unsigned char h) {
  static unsigned char i;
  static unsigned char* pos;

  pos = xypos(x,y);

  // Top row
  put(pos,81);
  fill(pos+1,82,w);
  put(pos+w+1,85);

  // Sides
  for(i=0;i<h;i++) {
    pos+=40;
    put(pos,124);
    put(pos+w+1,124);
  }

  // Bottom row
  put(pos+=40,87);
  fill(pos+1,82,w);
  put(pos+w+1,90);
}

// The frame sits one row above the die and spans the three it occupies.
#define DICE_CURSOR_Y (DICE_Y - 1)

void drawDiceCursorInternal(unsigned char x, unsigned char offset) {
  static unsigned char i;
  static unsigned char* pos;

  pos = xypos(x-1,DICE_CURSOR_Y);

  // Top
  putn(pos, cursorUpper+offset, 5);

  // Sides
  for(i=0;i<3;i++) {
    pos+=40;
    put(pos, offset? 0 :181);
    put(pos+4, offset? 0 :181);
  }

  // Bottom
  putn(pos+40, cursorLower+offset, 5);
}

void drawDiceCursor(unsigned char x) {
  drawDiceCursorInternal(x,0);
}

void hideDiceCursor(unsigned char x) {
  drawDiceCursorInternal(x,5);
}

void resetGraphics() {
  waitvsync();
  VIC.ctrl2 &= ~0x10;
  CIA2.pra = (CIA2.pra & ~3) | 3;  // VIC bank 0
  VIC.addr = 0x15;
  VIC.bordercolor = COLOR_LIGHTBLUE;
  VIC.bgcolor0 = COLOR_BLUE;
}

#endif /* __C64__ */
