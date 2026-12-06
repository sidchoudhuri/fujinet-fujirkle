#ifdef __C64__
#ifdef C64U

/*
  C64 Ultimate support: runs the game with no FujiNet.

  - HTTP goes over the Ultimate Command Interface (UCI) network target ($03):
    a plain HTTP/1.0 GET over a TCP socket to the server set at startup (host
    or host:port). That's fujinet-uci-relay, which fetches the URL over HTTPS
    (the Ultimate has no TLS), or a game server that takes plain HTTP. The
    URL goes in the path (/r/https/host/path) for a relay, or in full, as to a
    web proxy, for a game server; the first request finds out which.
  - At startup the Command Interface is checked; if it is off, or the network
    is not up, the player is told what to do and can try again.
  - App keys and the server setting are kept as files on the drive the game
    was loaded from (see fujinet.c).
*/

#include <c64.h>
#include <cbm.h>
#include <conio.h>
#include <string.h>
#include <stdlib.h>
#include <stdint.h>
#include <peekpoke.h>
#include "c64u.h"
#ifdef C64U_DEBUG
#include <stdio.h>
#endif

// UCI registers
#define UCI_CTRL (*(volatile unsigned char *)0xDF1C)
#define UCI_ID   (*(volatile unsigned char *)0xDF1D)
#define UCI_CMD  (*(volatile unsigned char *)0xDF1D)
#define UCI_DATA (*(volatile unsigned char *)0xDF1E)
#define UCI_STAT (*(volatile unsigned char *)0xDF1F)

// Control register (write)
#define C_PUSH   0x01
#define C_ACC    0x02
#define C_ABORT  0x04
#define C_CLRERR 0x08

// Status register (read)
#define S_DATA   0x80
#define S_STAT   0x40
#define S_STATE  0x30
#define S_ERROR  0x08

// Network target
#define NET            0x03
#define NET_IDENTIFY   0x01
#define NET_GET_IPADDR 0x05
#define NET_OPEN_TCP   0x07
#define NET_CLOSE      0x09
#define NET_READ       0x10
#define NET_WRITE      0x11

#define READ_LEN 512      // bytes asked for per socket read (well under the 896-byte response queue)
#define HTTP_TIMEOUT 600  // jiffies (about 10 s) with no data before giving up

#define SERVER_FILE "fk-server"

unsigned char c64u_dev = 8;
static unsigned char started;

static unsigned char cmd[320];
static unsigned int cmdlen;
static unsigned char resp[900];
static unsigned int resplen;
static unsigned char stat[64];
static unsigned char statlen;
static unsigned char ip[4];

static char server[81];  // host, host:port or host[:port]/prefix, as typed

/* ---------------------------------------------------------------------------
   Low level UCI
--------------------------------------------------------------------------- */

static unsigned int jiffies(void)
{
  unsigned int j;
  do {
    j = (PEEK(0xA1) << 8) | PEEK(0xA2);
  } while (j != ((PEEK(0xA1) << 8) | PEEK(0xA2)));
  return j;
}

// Wait for a reply (state data last or data more). Returns 1 on timeout.
static unsigned char uci_wait(unsigned int timeout)
{
  unsigned int start = jiffies();
  while (!(UCI_CTRL & 0x20)) {
    if (jiffies() - start > timeout)
      return 1;
  }
  return 0;
}

// Get the UCI idle: clear an error, accept left-over data, abort a stuck command
static void uci_idle(void)
{
  unsigned int start = jiffies();
  unsigned char st;

  if (UCI_CTRL & S_ERROR)
    UCI_CTRL = C_CLRERR;

  while ((st = (UCI_CTRL & S_STATE)) != 0) {
    if (st >= 0x20)
      UCI_CTRL = C_ACC;
    if (jiffies() - start > 120) {
      UCI_CTRL = C_ABORT;
      return;
    }
  }
}

static void cmd_start(unsigned char target, unsigned char command)
{
  cmd[0] = target;
  cmd[1] = command;
  cmdlen = 2;
}

static void cmd_byte(unsigned char b)
{
  if (cmdlen < sizeof(cmd))
    cmd[cmdlen++] = b;
}

// Send cmd, read the whole reply into resp and stat. Returns 1 on timeout.
static unsigned char uci_exec(unsigned int timeout)
{
  unsigned int i;
  unsigned char b;

  uci_idle();
  for (i = 0; i < cmdlen; ++i)
    UCI_CMD = cmd[i];
  UCI_CTRL = C_PUSH;

  resplen = 0;
  statlen = 0;
  stat[0] = 0;

  if (uci_wait(timeout)) {
    UCI_CTRL = C_ABORT;
    return 1;
  }

  for (;;) {
    while (UCI_CTRL & S_DATA) {
      b = UCI_DATA;
      if (resplen < sizeof(resp))
        resp[resplen++] = b;
    }
    while (UCI_CTRL & S_STAT) {
      b = UCI_STAT;
      if (statlen < sizeof(stat) - 1)
        stat[statlen++] = b;
    }
    if ((UCI_CTRL & S_STATE) == 0x30) {
      // More data: accept this block and wait for the next
      UCI_CTRL = C_ACC;
      if (uci_wait(timeout)) {
        UCI_CTRL = C_ABORT;
        return 1;
      }
      continue;
    }
    UCI_CTRL = C_ACC;
    break;
  }

  stat[statlen] = 0;
  return 0;
}

// Status "00,OK"?
static unsigned char status_ok(void)
{
  return statlen >= 2 && stat[0] == '0' && stat[1] == '0';
}

// Status "01,CONNECTION CLOSED BY HOST"?
static unsigned char closed(void)
{
  return statlen >= 2 && stat[0] == '0' && stat[1] == '1';
}

/* ---------------------------------------------------------------------------
   Command Interface check
--------------------------------------------------------------------------- */

#define UCI_OK     0
#define UCI_OFF    1
#define UCI_NO_NET 2
#define UCI_NO_IP  3

static unsigned char uci_check(void)
{
  unsigned char i, id;

  // The identification register reads $C9 ($49 while the UCI IRQ is on).
  // With the Command Interface off nothing answers here, so read it a few times.
  for (i = 0; i < 8; ++i) {
    id = UCI_ID;
    if (id != 0xC9 && id != 0x49)
      return UCI_OFF;
  }

  cmd_start(NET, NET_IDENTIFY);
  if (uci_exec(60) || !status_ok() || resplen == 0)
    return UCI_NO_NET;

  cmd_start(NET, NET_GET_IPADDR);
  cmd_byte(0);
  if (uci_exec(60) || resplen < 4)
    return UCI_NO_NET;
  memcpy(ip, resp, 4);
  if (!(ip[0] | ip[1] | ip[2] | ip[3]))
    return UCI_NO_IP;

  return UCI_OK;
}

/* ---------------------------------------------------------------------------
   HTTP over a TCP socket
--------------------------------------------------------------------------- */

// The C64 side is PETSCII; the network wants ASCII
static unsigned char to_ascii(unsigned char c)
{
  if (c >= 0x41 && c <= 0x5A)
    return c + 0x20;
  if (c >= 0xC1 && c <= 0xDA)
    return c - 0x80;
  return c;
}

static void cmd_ascii(const char *s)
{
  while (*s)
    cmd_byte(to_ascii(*s++));
}

static void cmd_crlf(void)
{
  cmd_byte(0x0D);
  cmd_byte(0x0A);
}

// Split server ("host", "host:port" or "host[:port]/prefix") into host (in
// tempHost), path prefix (in tempPrefix, without a trailing /) and port
static char tempHost[81];
static char tempPrefix[81];
static unsigned int server_port(void)
{
  char *colon, *slash;
  unsigned char n;
  strcpy(tempHost, server);
  tempPrefix[0] = 0;
  slash = strchr(tempHost, '/');
  if (slash) {
    strcpy(tempPrefix, slash);
    *slash = 0;
    n = (unsigned char)strlen(tempPrefix);
    while (n && tempPrefix[n - 1] == '/')
      tempPrefix[--n] = 0;
  }
  colon = strchr(tempHost, ':');
  if (colon) {
    *colon = 0;
    return (unsigned int)atoi(colon + 1);
  }
  return 80;
}

static unsigned char got404;  // the last http_once() got a 400 or 404 (not a relay)

#ifdef C64U_DEBUG
// Debug build (make ... C64U_DEBUG=1): after each request, a line on the
// status bar: form (p path, f full), where it ended (o open, w write,
// r read, c closed, l length, t timeout), HTTP code, body bytes, bytes read
// in how many reads, and the Ultimate's last status text
static char dbgLine[48];
static unsigned char dbgStage, dbgReads;
static unsigned int dbgBytes;
static void dbg_show(const char *prefix, const unsigned char *code, unsigned int bodylen)
{
  unsigned char k;
  sprintf(dbgLine, "%c%c %c%c%c b%u r%u/%u ", prefix ? 'p' : 'f', dbgStage,
          code[0] ? code[0] : '-', code[1] ? code[1] : '-', code[2] ? code[2] : '-',
          bodylen, dbgBytes, dbgReads);
  k = (unsigned char)strlen(dbgLine);
  strncat(dbgLine, (const char *)stat, sizeof(dbgLine) - 1 - k);
  c64u_debug(dbgLine);
}
#define DBG(x) x
#else
#define DBG(x)
#endif

// "content-length:" in ASCII (literals in this file are PETSCII)
static const unsigned char clHeader[15] = {
  0x63, 0x6F, 0x6E, 0x74, 0x65, 0x6E, 0x74, 0x2D, 0x6C, 0x65, 0x6E, 0x67, 0x74, 0x68, 0x3A
};

// One HTTP GET of url from the server. With prefix (path form), the request
// line is prefix/scheme/host/path and Host is the server: every relay takes
// it, and so does one on a host that routes by Host, such as Heroku. Without
// it (full-URL form), the request line is the full URL, as to a web proxy, and
// Host is the URL's own host: a relay takes it too, and a game server reached
// directly uses only the path. A URL without a scheme goes as it is.
// Returns the body length for a 200, otherwise 0.
static uint16_t http_once(const char *url, unsigned char *buffer, uint16_t max_len, const char *prefix)
{
  static const char *path, *p;
  static char urlHost[64];
  static unsigned int port, count, i, bodylen, start, total, clen;
  static unsigned char handle, match, hpos, ok200, inbody, b, hasLen, complete, hlen, j;
  static unsigned char code[3];
  static unsigned char hline[24];  // the start of the header line being read

  got404 = 0;
  code[0] = code[1] = code[2] = 0;
  DBG(dbgStage = 'o'; dbgReads = 0; dbgBytes = 0;)
  path = url;
  urlHost[0] = 0;
  p = strstr(url, "://");
  if (p) {
    p += 3;
    for (i = 0; p[i] && p[i] != '/' && p[i] != '?' && i < sizeof(urlHost) - 1; ++i)
      urlHost[i] = p[i];
    urlHost[i] = 0;
  }

  port = server_port();

  // Open
  cmd_start(NET, NET_OPEN_TCP);
  cmd_byte(port & 0xFF);
  cmd_byte(port >> 8);
  cmd_ascii(tempHost);
  cmd_byte(0);
  if (uci_exec(HTTP_TIMEOUT) || !status_ok() || resplen < 1) {
    DBG(dbg_show(prefix, code, 0);)
    return 0;
  }
  handle = resp[0];
  DBG(dbgStage = 'w';)

  // Request
  cmd_start(NET, NET_WRITE);
  cmd_byte(handle);
  cmd_ascii("GET ");
  if (prefix && p) {
    cmd_ascii(prefix);
    cmd_byte('/');
    for (i = 0; url + i < p - 3; ++i)  // the scheme
      cmd_byte(to_ascii(url[i]));
    cmd_byte('/');
    cmd_ascii(p);                      // host/path?query
  } else {
    cmd_ascii(path);
  }
  cmd_ascii(" HTTP/1.0");
  cmd_crlf();
  cmd_ascii("Host: ");
  cmd_ascii((urlHost[0] && !(prefix && p)) ? urlHost : tempHost);
  cmd_crlf();
  cmd_ascii("Connection: close");
  cmd_crlf();
  cmd_crlf();

  bodylen = 0;
  ok200 = 0;

  if (uci_exec(HTTP_TIMEOUT) || !status_ok())
    goto done;
  DBG(dbgStage = 'r';)

  // Response: headers, then the body into buffer. The response ends when the
  // server closes the connection, or once Content-Length bytes of body are in
  // (some hosts, Heroku's router for one, keep the connection open)
  match = 0;
  hpos = 0;
  inbody = 0;
  total = 0;
  clen = 0;
  hasLen = 0;
  complete = 0;
  hlen = 0;
  start = jiffies();

  for (;;) {
    cmd_start(NET, NET_READ);
    cmd_byte(handle);
    cmd_byte(READ_LEN & 0xFF);
    cmd_byte(READ_LEN >> 8);
    if (uci_exec(HTTP_TIMEOUT))
      goto done;

    count = 0;
    if (resplen >= 2) {
      count = resp[0] | (resp[1] << 8);
      if (count > resplen - 2)
        count = resplen - 2;
    }
    DBG(++dbgReads; dbgBytes += count;)

    if (count == 0) {
      // "01,CONNECTION CLOSED BY HOST" ends the response (other statuses
      // can come while no data has arrived yet: keep reading until the timeout)
      if (closed()) {
        DBG(dbgStage = 'c';)
        break;
      }
      if (jiffies() - start > HTTP_TIMEOUT) {
        DBG(dbgStage = 't';)
        ok200 = 0;
        goto done;
      }
      continue;
    }
    start = jiffies();

    for (i = 2; i < count + 2; ++i) {
      b = resp[i];
      if (inbody) {
        if (bodylen < max_len)
          buffer[bodylen++] = b;
        if (hasLen && ++total >= clen) {
          DBG(dbgStage = 'l';)
          complete = 1;
          break;
        }
        continue;
      }
      // Header lines: look for Content-Length
      if (b == 0x0D || b == 0x0A) {
        if (hlen > sizeof(clHeader)) {
          for (j = 0; j < sizeof(clHeader) && (hline[j] | 0x20) == clHeader[j]; ++j)
            ;
          if (j == sizeof(clHeader)) {
            hasLen = 1;
            clen = 0;
            for (j = sizeof(clHeader); j < hlen; ++j)
              if (hline[j] >= '0' && hline[j] <= '9')
                clen = clen * 10 + (hline[j] - '0');
          }
        }
        hlen = 0;
      } else if (hlen < sizeof(hline)) {
        hline[hlen++] = b;
      }
      // Status line: "HTTP/1.x 200 ..."
      if (hpos >= 9 && hpos <= 11)
        code[hpos - 9] = b;
      if (hpos < 255)
        ++hpos;
      if (hpos == 12) {
        ok200 = (code[0] == '2' && code[1] == '0' && code[2] == '0');
        got404 = (code[0] == '4' && code[1] == '0' && (code[2] == '4' || code[2] == '0'));
      }
      // End of headers: CR LF CR LF
      if (b == ((match & 1) ? 0x0A : 0x0D)) {
        if (++match == 4) {
          inbody = 1;
          if (hasLen && clen == 0) {
            complete = 1;
            break;
          }
        }
      } else {
        match = (b == 0x0D) ? 1 : 0;
      }
    }
    if (complete)
      break;
    // The last data can come with "01,CONNECTION CLOSED BY HOST"
    if (closed()) {
      DBG(dbgStage = 'c';)
      break;
    }
  }

done:
  DBG(dbg_show(prefix, code, bodylen);)
  cmd_start(NET, NET_CLOSE);
  cmd_byte(handle);
  uci_exec(60);

  return ok200 ? bodylen : 0;
}

// Which form the server takes, found on the first request: path form first
// (any relay); a 404 or 400 means a game server reached directly (or a relay
// older than the path form), so the full URL.
#define FORM_UNKNOWN 0
#define FORM_PATH    1
#define FORM_FULL    2
static unsigned char form;
static char formServer[81];  // the server the form was found for

uint16_t c64u_http_get(const char *url, unsigned char *buffer, uint16_t max_len)
{
  static uint16_t n;

  c64u_startup();
  if (!server[0]) {
    DBG(c64u_debug("no server set");)
    return 0;
  }

  // A path typed after the host (host/r) is always the path form
  server_port();
  if (tempPrefix[0])
    return http_once(url, buffer, max_len, tempPrefix);

  if (strcmp(formServer, server)) {
    form = FORM_UNKNOWN;
    strcpy(formServer, server);
  }
  if (form == FORM_FULL)
    return http_once(url, buffer, max_len, 0);

  n = http_once(url, buffer, max_len, "/r");
  if (n) {
    form = FORM_PATH;
  } else if (got404 && form == FORM_UNKNOWN) {
    form = FORM_FULL;
    n = http_once(url, buffer, max_len, 0);
  }
  return n;
}

/* ---------------------------------------------------------------------------
   Server setting, kept in a file on the drive the game was loaded from
--------------------------------------------------------------------------- */

// Drive status "00, OK"? Reads the error channel (15 must be open).
static unsigned char drive_ok(void)
{
  char st[4];
  if (cbm_read(15, st, 2) < 2)
    return 0;
  return st[0] == '0' && st[1] == '0';
}

static void load_server(void)
{
  int n = 0;
  unsigned char i, ok;

  server[0] = 0;
  if (cbm_open(15, c64u_dev, 15, ""))
    return;
  if (cbm_open(2, c64u_dev, 2, SERVER_FILE ",s,r") == 0) {
    ok = drive_ok();
    if (ok)
      n = cbm_read(2, server, sizeof(server) - 1);
    cbm_close(2);
  }
  cbm_close(15);
  if (n <= 0) {
    server[0] = 0;
    return;
  }
  server[n] = 0;
  // Stop at the first control character (a trailing RETURN, say)
  for (i = 0; server[i]; ++i) {
    if ((unsigned char)server[i] < 32) {
      server[i] = 0;
      break;
    }
  }
}

static void save_server(void)
{
  cbm_open(15, c64u_dev, 15, "s0:" SERVER_FILE);
  cbm_close(15);
  if (cbm_open(2, c64u_dev, 2, SERVER_FILE ",s,w") == 0) {
    cbm_write(2, server, strlen(server));
    cbm_close(2);
  }
}

/* ---------------------------------------------------------------------------
   Startup screen
--------------------------------------------------------------------------- */

static void title(void)
{
  clrscr();
  textcolor(COLOR_WHITE);
  cputs("Fujirkle for the C64 Ultimate\r\n\r\n");
  textcolor(COLOR_GRAY3);
}

static void input_line(char *buf, unsigned char max)
{
  unsigned char len, c, sx, sy;

  sx = wherex();  // the field may run over more than one line
  sy = wherey();
  len = (unsigned char)strlen(buf);
  cputs(buf);
  cursor(1);
  for (;;) {
    c = cgetc();
    if (c == CH_ENTER)
      break;
    if (c == CH_DEL) {
      if (len) {
        --len;
        gotoxy((sx + len) % 40, sy + (sx + len) / 40);
        cputc(' ');
        gotoxy((sx + len) % 40, sy + (sx + len) / 40);
      }
      continue;
    }
    if (len < max && ((c >= 32 && c < 128) || (c >= 0xC1 && c <= 0xDA))) {
      buf[len++] = c;
      cputc(c);
    }
  }
  buf[len] = 0;
  cursor(0);
}

static void ask_server(void)
{
  cputs("\r\nServer or relay (host or host:port):\r\n");
  textcolor(COLOR_WHITE);
  input_line(server, sizeof(server) - 1);
  textcolor(COLOR_GRAY3);
  save_server();
}

void c64u_startup(void)
{
  unsigned char r, c;

  if (started)
    return;
  started = 1;

  c64u_dev = PEEK(0xBA);  // the last device used: the one the game was loaded from
  if (c64u_dev < 8)
    c64u_dev = 8;

  bordercolor(COLOR_BLACK);
  bgcolor(COLOR_BLACK);

  load_server();

  for (;;) {
    title();
    cputs("Checking the Command Interface...\r\n\r\n");
    r = uci_check();
    if (r == UCI_OK)
      break;

    textcolor(COLOR_LIGHTRED);
    switch (r) {
      case UCI_OFF:
        cputs("The Command Interface is off.\r\n\r\n");
        textcolor(COLOR_GRAY3);
        cputs("Open the Ultimate menu and set\r\n");
        cputs("Command Interface to Enabled:\r\n\r\n");
        textcolor(COLOR_WHITE);
        cputs("C64 Ultimate:\r\n");
        textcolor(COLOR_GRAY3);
        cputs("  Memory & ROMs >\r\n");
        cputs("  Command Interface\r\n\r\n");
        textcolor(COLOR_WHITE);
        cputs("Ultimate 64 / Ultimate-II+:\r\n");
        textcolor(COLOR_GRAY3);
        cputs("  F2 > C64 and Cartridge Settings >\r\n");
        cputs("  Command Interface\r\n\r\n");
        cputs("Then return here.\r\n");
        break;
      case UCI_NO_NET:
        cputs("The network does not answer.\r\n\r\n");
        textcolor(COLOR_GRAY3);
        cputs("The Command Interface is on, but its\r\n");
        cputs("network target did not reply.\r\n");
        break;
      default:
        cputs("No network connection.\r\n\r\n");
        textcolor(COLOR_GRAY3);
        cputs("Check the network cable or Wi-Fi\r\n");
        cputs("in the Ultimate menu.\r\n");
        break;
    }
    textcolor(COLOR_WHITE);
    cputs("\r\nPress any key to try again");
    cgetc();
  }

  for (;;) {
    title();
    textcolor(COLOR_LIGHTGREEN);
    cputs("Command Interface: on\r\n");
    textcolor(COLOR_GRAY3);
    cprintf("IP address: %u.%u.%u.%u\r\n", ip[0], ip[1], ip[2], ip[3]);
    cprintf("Server: %s\r\n", server[0] ? server : "(not set)");

    if (!server[0]) {
      ask_server();
      continue;
    }

    textcolor(COLOR_WHITE);
    cputs("\r\nS: change server   RETURN: play");
    do {
      c = cgetc();
    } while (c != CH_ENTER && c != 's' && c != 'S');

    if (c == CH_ENTER)
      break;
    title();
    ask_server();
  }

  clrscr();
}

#endif /* C64U */
#endif /* __C64__ */
