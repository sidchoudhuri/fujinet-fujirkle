#ifdef __C64__

#include <peekpoke.h>
#include <stdint.h>
#include <stdlib.h>
#include "../platform-specific/graphics.h"
#include "../platform-specific/util.h"

// The KERNAL's jiffy clock
void resetTimer() {
  POKE(0xA1,0);
  POKE(0xA2,0);
}

uint16_t getTime() {
  return (PEEK(0xA1)*256)+PEEK(0xA2);
}

// Back to BASIC
void quit() {
  resetScreen(false);
  resetGraphics();
  exit(0);
}

void housekeeping() {
}

uint8_t getJiffiesPerSecond() {
  return PEEK(0x2A6) ? 50 : 60;  // PAL or NTSC
}

#endif /* __C64__ */
