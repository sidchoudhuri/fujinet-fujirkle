#ifdef __C64__
#ifdef C64U

/*
  The game's FujiNet calls (CUSTOM_FUJINET_CALLS) on the C64 Ultimate: the
  network through the Ultimate (c64u.c), and app keys as files on the drive
  the game was loaded from.

  This file does not include the game's headers, so its strings are PETSCII
  (the drive's file names and commands); the game's are ASCII.
*/

#include <cbm.h>
#include <string.h>
#include <stdlib.h>
#include <stdint.h>
#include "c64u.h"

#define LFN 15

// The game's (ASCII) URL as PETSCII for c64u_http_get, without the "n:"
static char petsciiUrl[160];

static unsigned char from_ascii(unsigned char c)
{
  if (c >= 0x61 && c <= 0x7A)
    return c - 0x20;
  if (c >= 0x41 && c <= 0x5A)
    return c + 0x80;
  return c;
}

int16_t custom_network_call(char *url, uint8_t *buffer, uint16_t max_len)
{
  static unsigned char i;

  if ((url[0] == 'n' || url[0] == 'N' || url[0] == 0x6E) && url[1] == ':')
    url += 2;
  for (i = 0; url[i] && i < sizeof(petsciiUrl) - 1; ++i)
    petsciiUrl[i] = from_ascii(url[i]);
  petsciiUrl[i] = 0;

  return (int16_t)c64u_http_get(petsciiUrl, buffer, max_len);
}

// App key file name: "ak-<creator>-<app>-<key>", in hex
static char name[24];
static void key_name(const char *prefix, uint16_t creator_id, uint8_t app_id, uint8_t key_id)
{
  strcpy(name, prefix);
  strcat(name, "ak-");
  utoa(creator_id, name + strlen(name), 16);
  strcat(name, "-");
  utoa(app_id, name + strlen(name), 16);
  strcat(name, "-");
  utoa(key_id, name + strlen(name), 16);
}

uint16_t custom_read_appkey(uint16_t creator_id, uint8_t app_id, uint8_t key_id, char *destination)
{
  static int n;

  c64u_startup();
  key_name("", creator_id, app_id, key_id);
  strcat(name, ",s,r");
  n = 0;
  if (cbm_open(LFN, c64u_dev, 2, name) == 0) {
    n = cbm_read(LFN, destination, 64);
    if (n < 0)
      n = 0;
  }
  cbm_close(LFN);
  return (uint16_t)n;
}

void custom_write_appkey(uint16_t creator_id, uint8_t app_id, uint8_t key_id, uint16_t count, char *data)
{
  c64u_startup();

  // Scratch the old one
  key_name("s0:", creator_id, app_id, key_id);
  cbm_open(LFN, c64u_dev, 15, name);
  cbm_close(LFN);

  if (!count)
    return;
  key_name("", creator_id, app_id, key_id);
  strcat(name, ",s,w");
  if (cbm_open(LFN, c64u_dev, 2, name) == 0)
    cbm_write(LFN, data, count > 64 ? 64 : count);
  cbm_close(LFN);
}

#ifdef C64U_DEBUG
// The debug line on the bottom row, in the game's (ASCII) characters
void drawText(unsigned char x, unsigned char y, char *s);
void waitvsync(void);
static char asciiLine[41];
void c64u_debug(const char *line)
{
  static unsigned char i, c;
  for (i = 0; line[i] && i < 40; ++i) {
    c = line[i];
    if (c >= 0x41 && c <= 0x5A)
      c += 0x20;
    else if (c >= 0xC1 && c <= 0xDA)
      c -= 0x80;
    asciiLine[i] = c;
  }
  for (; i < 40; ++i)
    asciiLine[i] = ' ';
  asciiLine[40] = 0;
  drawText(0, 24, asciiLine);
  for (i = 0; i < 100; ++i)
    waitvsync();
}
#endif

#endif /* C64U */
#endif /* __C64__ */
