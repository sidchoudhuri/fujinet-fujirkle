#ifdef __C64__
/*
  Platform specific sound functions: the Atari client's sounds on the SID.
  _sound() takes the Atari's POKEY values (voice, frequency divider,
  distortion, volume 0-15), so the effects below are the Atari's own.
*/

#include <c64.h>
#include <string.h>
#include <peekpoke.h>
#include <stdlib.h>

#include "../misc.h"
#include "../platform-specific/sound.h"

static unsigned char lastVolume[3];

// A POKEY channel on a SID voice. The POKEY's frequency is 63921 / (2 * (n + 1))
// Hz; the SID's register is the frequency * 17 (PAL). Distortion 10 is a pure
// tone (here a square wave), 8 noise. The volume is the voice's sustain level:
// a louder note starts the voice again, a quieter one lets it fall to it.
static void _sound(unsigned char voice, unsigned char frequency, unsigned char distortion, unsigned char volume) {
  static struct __sid_voice *v;
  static unsigned char wave;

  if (voice > 2)
    voice = 2;
  v = voice == 0 ? &SID.v1 : (voice == 1 ? &SID.v2 : &SID.v3);

  if (!volume) {
    v->sr = 0;
    v->ctrl &= 0xFE;
    lastVolume[voice] = 0;
    return;
  }

  wave = distortion == 10 ? 0x40 : 0x80;
  v->freq = (unsigned int)(544287UL / (frequency + 1));
  v->ad = 0x00;
  v->sr = (volume > 15 ? 0xF0 : volume << 4);
  if (volume > lastVolume[voice])
    v->ctrl = wave;  // gate off, then on again
  v->ctrl = wave | 1;
  lastVolume[voice] = volume;
}

void initSound() {
  static unsigned char i, j;
  memset((void*)&SID, 0, 25);

  // Ramp up the volume to avoid a pop
  for (i = 0; i < 15; ++i) {
    SID.amp++;
    for (j = 100; j; --j)
      ;
  }

  SID.v1.pw = SID.v2.pw = SID.v3.pw = 0x800;
  disableKeySounds();
}

void sound(unsigned char voice, unsigned char frequency, unsigned char distortion, unsigned char volume) {
  if (prefs.disableSound)
    return;
  _sound(voice, frequency, distortion, volume);
}


void note(uint8_t n, uint8_t n2, uint8_t n3, uint8_t d, uint8_t f, uint8_t p) {
  static uint8_t i;
  if (prefs.disableSound)
    return;

  sound(0,n,10,8);
  if (n2)
    sound(1,n2,10,6);
  if (n3)
    sound(2,n3,10,4);


  pause(d);

  for (i=7;i<255;i--) { 
    sound(0,n,10,i);
    if (n2 && i>1)
    sound(1,n2,10,i-2);
    if (n3 && i>3)
    sound(2,n3,10,i-4);
    pause(f);
  }
  pause(p);
}


void soundJoinGame() {
  static uint8_t j;
  for(j=0;j<2;j++) {
    note(81,0,0,0,1,0);
    if (j==0)
      note(96,0,0,0,1,0);
  }
}

/* POKEY divisors for the CoCo 3 pitches, which are the reference for every
   platform: n = 63920 / (2 * Hz) - 1. Single voice, as the CoCo has. */
void soundHotDice() {
  note(93,0,0,5,0,0);    /* 341 Hz */
  note(67,0,0,5,0,0);    /* 467 */
  note(53,0,0,5,0,0);    /* 591 */
  note(45,0,0,5,1,2);    /* 691 */
  note(53,0,0,5,0,0);    /* 591 */
  note(45,0,0,6,2,0);    /* 691 */
}

/* Four notes falling away, the opposite shape to soundHotDice climbing. */
void soundNoScore() {
  note(49,0,0,5,1,0);    /* 633 Hz */
  note(60,0,0,5,1,0);    /* 521 */
  note(71,0,0,6,1,0);    /* 443 */
  note(82,0,0,13,2,0);   /* 386 */
}

void soundMyTurn() {
  static uint8_t i,j;
   for (j=0;j<1;j++) {
    sound(0,81,10,5);
    pause(2);
    for (i=7;i<255;i--) {
      sound(0,81,10,i);
      waitvsync();
    }
    waitvsync();
  }
 }


/* CoCo pitches, single voice as the CoCo has. note() costs d + 8*f frames, so
   f=1 floors a note near the CoCo's shortest at 130ms. */
void soundGameDone() {
  note(93,0,0,0,1,2);    /* 341 Hz, 130ms */
  note(67,0,0,4,1,8);    /* 467, 195ms, long gap */
  note(60,0,0,4,1,2);    /* 521, 195ms */
  note(53,0,0,12,1,0);   /* 591, 325ms */
}

// Distortion 8 is POKEY's noise generator, so this rattles rather than rings.
// sound() leaves the channel running, hence the stop.
void soundRollDice() {
  sound(0, 150+ (rand() % 20)*5,8,8);
  pause(1);
  soundStop();
}

void soundRollButton() {
  sound(0,96,10,5);
   pause(2);
   sound(0,81,10,4);
   pause(2);
   soundStop();

}

void soundCursor() {
   sound(0,102,10,7);
   pause(1);
   soundStop();
}

void soundScoreCursor() {
  sound(0,91,10,7);
  pause(1);
  soundStop();
}

void soundKeep() {
  static uint8_t i,j;
  j=0;
  for(i=200;i>150;i-=10) {
    sound(0,i,10,3+j++);
    waitvsync();
  }
  soundStop();
}

void soundRelease() {
  static uint8_t i;
 for(i=6;i<255;i--) {
    sound(0,255-i*5,10,i);
    waitvsync();
  }
}

void soundTick() {
  sound(0, 200,8,7);
  waitvsync();
  soundStop();
}

void soundStop() {
  sound(0,0,0,0);
}

// The C64 has no key click
void disableKeySounds() {
}

void enableKeySounds() {
}

void soundScore() {
  static uint8_t i,j;
  j=0;
  for(i=80;i>50;i-=10) {
    sound(0,i,10,4+j++);
    waitvsync();
  }
  soundStop();
}

#endif /* __C64__ */
