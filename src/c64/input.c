#ifdef __C64__

#include <peekpoke.h>
#include "../platform-specific/input.h"

// Joystick in port 2
unsigned char readJoystick() {
  return 127-PEEK(0xDC00);
}

// cgetc() as ASCII (vars.h points the game's cgetc() here): an unshifted
// letter is lower case, a shifted one upper case. Other keys keep their
// PETSCII codes (the cursor keys, RETURN, INST/DEL, RUN/STOP).
#undef cgetc
#include <conio.h>

char c64_cgetc(void) {
  static unsigned char c;
  c = cgetc();
  if (c >= 0x41 && c <= 0x5A)
    return c + 0x20;
  if (c >= 0xC1 && c <= 0xDA)
    return c - 0x80;
  return c;
}

#endif /* __C64__ */
