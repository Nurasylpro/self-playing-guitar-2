// Songs. A note = which fret (0 = open string) and how long, in beats.
// In its own file so the Arduino IDE knows the Note type before the sketch's functions.
#pragma once
#include <stdint.h>

// beats: written spacing before the next note. gate: ringing fraction (0 = inherit).
// gapBeats: optional additional spacing after this note. Existing two-field songs are unchanged.
struct Note { int8_t fret; float beats; float gate=0; float gapBeats=0; };


// Twinkle Twinkle Little Star. Fret numbers count semitones above the open string,
// so the open string is "do": C D E F G A = frets 0 2 4 5 7 9.
const Note TWINKLE[] = {
  {0, 1}, {0, 1}, {7, 1}, {7, 1}, {9, 1}, {9, 1}, {7, 2},
  {5, 1}, {5, 1}, {4, 1}, {4, 1}, {2, 1}, {2, 1}, {0, 2},
  {7, 1}, {7, 1}, {5, 1}, {5, 1}, {4, 1}, {4, 1}, {2, 2},
  {7, 1}, {7, 1}, {5, 1}, {5, 1}, {4, 1}, {4, 1}, {2, 2},
  {0, 1}, {0, 1}, {7, 1}, {7, 1}, {9, 1}, {9, 1}, {7, 2},
  {5, 1}, {5, 1}, {4, 1}, {4, 1}, {2, 1}, {2, 1}, {0, 2},
};

// Jingle Bells, the chorus twice. The verse starts below the open string, so it cannot be played here.
const Note JINGLE[] = {
  {4, 1}, {4, 1}, {4, 2},
  {4, 1}, {4, 1}, {4, 2},
  {4, 1}, {7, 1}, {0, 1.5f}, {2, 0.5f},
  {4, 4},
  {5, 1}, {5, 1}, {5, 1.5f}, {5, 0.5f},
  {5, 1}, {4, 1}, {4, 1}, {4, 0.5f}, {4, 0.5f},
  {4, 1}, {2, 1}, {2, 1}, {4, 1},
  {2, 2}, {7, 2},
  {4, 1}, {4, 1}, {4, 2},
  {4, 1}, {4, 1}, {4, 2},
  {4, 1}, {7, 1}, {0, 1.5f}, {2, 0.5f},
  {4, 4},
  {5, 1}, {5, 1}, {5, 1.5f}, {5, 0.5f},
  {5, 1}, {4, 1}, {4, 1}, {4, 0.5f}, {4, 0.5f},
  {7, 1}, {7, 1}, {5, 1}, {2, 1},
  {0, 4},
};

// The songs below count frets up from the song's own lowest note, which is the open string. So they sound
// in the key of whatever string is on the guitar. Half and quarter beats are written .5f and .25f.

const Note HOT_CROSS_BUNS[] = {  // E D C
  {4, 1}, {2, 1}, {0, 2},
  {4, 1}, {2, 1}, {0, 2},
  {0, .5f}, {0, .5f}, {0, .5f}, {0, .5f}, {2, .5f}, {2, .5f}, {2, .5f}, {2, .5f},
  {4, 1}, {2, 1}, {0, 2},
};

const Note AU_CLAIR[] = {  // the first tune, twice
  {0, 1}, {0, 1}, {0, 1}, {2, 1}, {4, 2}, {2, 2}, {0, 1}, {4, 1}, {2, 1}, {2, 1}, {0, 4},
  {0, 1}, {0, 1}, {0, 1}, {2, 1}, {4, 2}, {2, 2}, {0, 1}, {4, 1}, {2, 1}, {2, 1}, {0, 4},
};

const Note MARY[] = {  // Mary Had a Little Lamb
  {4, 1}, {2, 1}, {0, 1}, {2, 1}, {4, 1}, {4, 1}, {4, 2},
  {2, 1}, {2, 1}, {2, 2}, {4, 1}, {7, 1}, {7, 2},
  {4, 1}, {2, 1}, {0, 1}, {2, 1}, {4, 1}, {4, 1}, {4, 1}, {4, 1},
  {2, 1}, {2, 1}, {4, 1}, {2, 1}, {0, 4},
};

const Note ODE_TO_JOY[] = {  // first two lines
  {4, 1}, {4, 1}, {5, 1}, {7, 1}, {7, 1}, {5, 1}, {4, 1}, {2, 1},
  {0, 1}, {0, 1}, {2, 1}, {4, 1}, {4, 1.5f}, {2, .5f}, {2, 2},
  {4, 1}, {4, 1}, {5, 1}, {7, 1}, {7, 1}, {5, 1}, {4, 1}, {2, 1},
  {0, 1}, {0, 1}, {2, 1}, {4, 1}, {2, 1.5f}, {0, .5f}, {0, 2},
};

const Note LIGHTLY_ROW[] = {
  {7, 1}, {4, 1}, {4, 2}, {5, 1}, {2, 1}, {2, 2},
  {0, 1}, {2, 1}, {4, 1}, {5, 1}, {7, 1}, {7, 1}, {7, 2},
  {7, 1}, {4, 1}, {4, 2}, {5, 1}, {2, 1}, {2, 2},
  {0, 1}, {4, 1}, {7, 1}, {7, 1}, {0, 4},
};

const Note LONDON_BRIDGE[] = {
  {7, 1.5f}, {9, .5f}, {7, 1}, {5, 1}, {4, 1}, {5, 1}, {7, 2},
  {2, 1}, {4, 1}, {5, 2}, {4, 1}, {5, 1}, {7, 2},
  {7, 1.5f}, {9, .5f}, {7, 1}, {5, 1}, {4, 1}, {5, 1}, {7, 2},
  {2, 1}, {7, 1}, {4, 1}, {0, 2},
};

// The open string is "sol", the lowest note: G A B C D E F G = frets 0 2 4 5 7 9 10 12. Needs frets 10 and 12.
const Note HAPPY_BIRTHDAY[] = {
  {0, .75f}, {0, .25f}, {2, 1}, {0, 1}, {5, 1}, {4, 2},
  {0, .75f}, {0, .25f}, {2, 1}, {0, 1}, {7, 1}, {5, 2},
  {0, .75f}, {0, .25f}, {12, 1}, {9, 1}, {5, 1}, {4, 1}, {2, 2},
  {10, .75f}, {10, .25f}, {9, 1}, {5, 1}, {7, 1}, {5, 2},
};

const Note ROW_BOAT[] = {  // the open string is the low C, the high C is fret 12
  {0, 1.5f}, {0, 1.5f}, {0, 1}, {2, .5f}, {4, 1.5f},
  {4, 1}, {2, .5f}, {4, 1}, {5, .5f}, {7, 3},
  {12, .5f}, {12, .5f}, {12, .5f}, {7, .5f}, {7, .5f}, {7, .5f},
  {4, .5f}, {4, .5f}, {4, .5f}, {0, .5f}, {0, .5f}, {0, .5f},
  {7, 1}, {5, .5f}, {4, 1}, {2, .5f}, {0, 3},
};

// The riffs are written from memory and their rhythm is approximate. Seven Nation Army: the open string is
// the low B, so E E G E D C B = frets 5 5 8 5 3 1 0 (needs frets 1, 3, 8).
const Note SEVEN_NATION[] = {
  {5, 1.5f}, {5, .5f}, {8, 1}, {5, 1}, {3, 1}, {1, 1}, {0, 2},
  {5, 1.5f}, {5, .5f}, {8, 1}, {5, 1}, {3, 1}, {1, 1}, {0, 2},
};

// Smoke on the Water: the open string is the low G, so G Bb C Db = frets 0 3 5 6 (needs 3, 5, 6).
const Note SMOKE[] = {
  {0, 1}, {3, 1}, {5, 2},
  {0, 1}, {3, 1}, {6, .5f}, {5, 1.5f},
  {0, 1}, {3, 1}, {5, 2},
  {3, 1}, {0, 3},
};

// Imperial March, first phrase twice: the open string is the low Eb, so G = fret 4 and Bb = fret 7.
const Note IMPERIAL[] = {
  {4, 1}, {4, 1}, {4, 1}, {0, .75f}, {7, .25f}, {4, 1}, {0, .75f}, {7, .25f}, {4, 2},
  {4, 1}, {4, 1}, {4, 1}, {0, .75f}, {7, .25f}, {4, 1}, {0, .75f}, {7, .25f}, {4, 2},
};

// Slow, singing songs for the demo (play them at 60-70 bpm with smoothPct 70-80).
// Amazing Grace, 3/4. The open string is the low "sol": sol la do re mi sol' = frets 0 2 5 7 9 12.
const Note AMAZING_GRACE[] = {
  {0, 1}, {5, 2}, {9, .5f}, {5, .5f}, {9, 2}, {7, 1}, {5, 2}, {2, 1}, {0, 2},
  {0, 1}, {5, 2}, {9, .5f}, {5, .5f}, {9, 2}, {7, 1}, {12, 3},
  {9, 1}, {12, 2}, {9, .5f}, {12, .5f}, {9, 2}, {5, 1}, {0, 2}, {2, .5f}, {5, .5f}, {2, 2},
  {0, 1}, {5, 2}, {9, .5f}, {5, .5f}, {9, 2}, {7, 1}, {5, 3},
};

// Brahms' Lullaby, 3/4. The open string is "re": re mi fa sol la ti do' = frets 0 2 3 5 7 9 10.
const Note LULLABY[] = {
  {2, .5f}, {2, .5f}, {5, 2},
  {2, .5f}, {2, .5f}, {5, 2},
  {2, .5f}, {5, .5f}, {10, 1}, {9, 1.5f}, {7, .5f}, {7, 1}, {5, 2},
  {0, .5f}, {2, .5f}, {3, 1}, {0, 1}, {0, .5f}, {2, .5f}, {3, 2},
  {0, .5f}, {3, .5f}, {9, .5f}, {7, .5f}, {5, 1}, {9, 1}, {10, 3},
};

#define ARRAY_LEN(a) ((int)(sizeof(a) / sizeof((a)[0])))

// PLAY n plays SONGS[n - 1]. Keep Twinkle and Jingle Bells first, the page and notes refer to them.
struct SongInfo { const char* name; const Note* notes; int len; };
const SongInfo SONGS[] = {
  {"Twinkle Twinkle Little Star", TWINKLE, ARRAY_LEN(TWINKLE)},
  {"Jingle Bells (chorus)", JINGLE, ARRAY_LEN(JINGLE)},
  {"Hot Cross Buns", HOT_CROSS_BUNS, ARRAY_LEN(HOT_CROSS_BUNS)},
  {"Au Clair de la Lune", AU_CLAIR, ARRAY_LEN(AU_CLAIR)},
  {"Mary Had a Little Lamb", MARY, ARRAY_LEN(MARY)},
  {"Ode to Joy", ODE_TO_JOY, ARRAY_LEN(ODE_TO_JOY)},
  {"Lightly Row", LIGHTLY_ROW, ARRAY_LEN(LIGHTLY_ROW)},
  {"London Bridge", LONDON_BRIDGE, ARRAY_LEN(LONDON_BRIDGE)},
  {"Happy Birthday", HAPPY_BIRTHDAY, ARRAY_LEN(HAPPY_BIRTHDAY)},
  {"Row, Row, Row Your Boat", ROW_BOAT, ARRAY_LEN(ROW_BOAT)},
  {"Seven Nation Army (riff)", SEVEN_NATION, ARRAY_LEN(SEVEN_NATION)},
  {"Smoke on the Water (riff)", SMOKE, ARRAY_LEN(SMOKE)},
  {"Imperial March (opening)", IMPERIAL, ARRAY_LEN(IMPERIAL)},
  {"Amazing Grace", AMAZING_GRACE, ARRAY_LEN(AMAZING_GRACE)},
  {"Brahms Lullaby", LULLABY, ARRAY_LEN(LULLABY)},
};
const int SONG_COUNT = ARRAY_LEN(SONGS);
