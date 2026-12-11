// Songs for the two-string guitar. Each song has one part per string; a board plays only
// the part of its own string (D4 jumper: open = string 1 (E4), to GND = string 2 (B3)).
// A note = which fret (0 = open string) and how long, in beats.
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

// The open string is "sol", the lowest note: G A B C D E F G = frets 0 2 4 5 7 9 10 12. Needs frets 10 and 12.
const Note HAPPY_BIRTHDAY[] = {
  {0, .75f}, {0, .25f}, {2, 1}, {0, 1}, {5, 1}, {4, 2},
  {0, .75f}, {0, .25f}, {2, 1}, {0, 1}, {7, 1}, {5, 2},
  {0, .75f}, {0, .25f}, {12, 1}, {9, 1}, {5, 1}, {4, 1}, {2, 2},
  {10, .75f}, {10, .25f}, {9, 1}, {5, 1}, {7, 1}, {5, 2},
};

// Sync test: open strings only, so no fret needs saving. String 1 plucks on beats 0 2 4 6,
// string 2 on beats 1 3 5 7, then both together on beat 8. Checks the sync wire by ear.
const Note SYNC_TEST_1[] = {{0, 2}, {0, 2}, {0, 2}, {0, 2}, {0, 2}};
const Note SYNC_TEST_2[] = {{0, 2}, {0, 2}, {0, 2}, {0, 1}, {0, 2}};

#define ARRAY_LEN(a) ((int)(sizeof(a) / sizeof((a)[0])))

// One string's part, as the player sees it.
struct SongInfo { const char* name; const Note* notes; int len; };
// A song: part for string 1 and string 2. lead = rest in beats before the part's first note,
// so both parts share one timeline. An empty part is {nullptr, 0, 0}.
struct Part { const Note* notes; int len; float lead; };
struct Song { const char* name; Part part[2]; };
#define PART(a) Part{a, ARRAY_LEN(a), 0}
#define PART_AFTER(a, beats) Part{a, ARRAY_LEN(a), beats}
#define NO_PART Part{nullptr, 0, 0}

// PLAY n plays SONGS[n - 1]. Two-string arrangements come later (references pending);
// until then the three melodies play on string 1 only and Dream On is empty.
const Song SONGS[] = {
  {"Happy Birthday", {PART(HAPPY_BIRTHDAY), NO_PART}},
  {"Twinkle Twinkle Little Star", {PART(TWINKLE), NO_PART}},
  {"Dream On (not written yet)", {NO_PART, NO_PART}},
  {"Jingle Bells (chorus)", {PART(JINGLE), NO_PART}},
  {"Sync test (both strings, open)", {PART(SYNC_TEST_1), PART_AFTER(SYNC_TEST_2, 1)}},
};
const int SONG_COUNT = ARRAY_LEN(SONGS);
inline SongInfo partOf(const Song& s, int string) {
  const Part& p = s.part[string == 2 ? 1 : 0];
  return SongInfo{s.name, p.notes, p.len};
}
inline float leadOf(const Song& s, int string) { return s.part[string == 2 ? 1 : 0].lead; }
