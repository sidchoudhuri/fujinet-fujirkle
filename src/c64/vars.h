#ifdef __C64__

#ifndef KEYMAP_H
#define KEYMAP_H

// The game's strings and characters are ASCII, as on the other platforms
// (cc65 would otherwise turn them into PETSCII for the C64). The files that
// talk to the drive and the Ultimate (fujinet.c, c64u.c) do not include
// this header, so theirs stay PETSCII.
#include <ascii_charmap.h>

// Keys come back from the keyboard as ASCII too (input.c)
char c64_cgetc(void);  // the same type as conio's cgetc()
#define cgetc c64_cgetc

// The Atari's layout and character set (multicolour text, graphics.c) on 25
// rows, the height the 40 column layout was drawn for: the dice strip and
// prompt sit where the shared code puts them (the Atari moves them a row).

#define WIDTH 40
#define HEIGHT 25

// The shared code's 25 row places for the dice strip and the prompt, here too
// for graphics.c (the dice cursor sits a row above the dice)
#define DICE_Y 18
#define PROMPT_Y 15

// The SID, like POKEY, does not block, so the tumble needs pacing
#define PACE_WITH_VSYNC 1

#define ROLL_SOUND_MOD 1 // How often to play roll sound
#define ROLL_FRAMES 8 // How many roll frames to play
#define SCORE_CURSOR_ALT 0x80 // Alternate score cursor color
#define BOTTOM_HEIGHT 4 // How high the bottom panel is
#define GAMEOVER_PROMPT_Y HEIGHT-3
#define QUERY_SUFFIX "" // 6502 is little endian
#define ROLL_X WIDTH-25
#define TIMER_X 12
#define TIMER_NUM_OFFSET_X 0
#define TIMER_NUM_OFFSET_Y 0

// Key names in the game's prompts
#undef ESCAPE
#undef ESC
#define ESCAPE "RUN/STOP"
#define ESC "STOP"

// Box joins - the tees that weld a divider to a box rule.
#define ICON_TEE_TOP      0x5B
#define ICON_TEE_BOTTOM   0x58

// Icons (the Atari's)
#define ICON_TEXT_CURSOR  0xD9
#define ICON_MARK         0x1D
#define ICON_MARK_ALT     0x1C
#define ICON_PLAYER       0x0A
#define ICON_SPEC         0xDC
#define ICON_CURSOR       0xBE
#define ICON_CURSOR_ALT   0xBF
#define ICON_CURSOR_BLIP  0x3E

/**
 * Platform specific key map for common input (after input.c turns the C64's
 * keys into ASCII: letters, digits and punctuation are ASCII, the other keys
 * keep their PETSCII codes)
 */

#define KEY_LEFT_ARROW      0x9D // cursor left
#define KEY_LEFT_ARROW_2    0x2B // +
#define KEY_LEFT_ARROW_3    0x2C // ,

#define KEY_RIGHT_ARROW     0x1D // cursor right
#define KEY_RIGHT_ARROW_2   0x2A // *
#define KEY_RIGHT_ARROW_3   0x2E // .

#define KEY_UP_ARROW        0x91 // cursor up
#define KEY_UP_ARROW_2      0x2D // -
#define KEY_UP_ARROW_3      0x02 // dummy

#define KEY_DOWN_ARROW      0x11 // cursor down
#define KEY_DOWN_ARROW_2    0x3D // =
#define KEY_DOWN_ARROW_3    0x04 // dummy

#define KEY_RETURN       0x0D
#define KEY_ESCAPE       0x03 // RUN/STOP
#define KEY_ESCAPE_ALT   0x5F // the left arrow key
#define KEY_SPACEBAR     0x20
#define KEY_BACKSPACE    0x14 // INST/DEL

#endif /* KEYMAP_H */

#endif /* __C64__ */
