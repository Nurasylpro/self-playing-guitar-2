// Songs for the two-string guitar. Each song has one part per string; a board plays only
// the part of its own string (D4 jumper: open = string 1 (E4), to GND = string 2 (B3)).
// A note = which fret (0 = open string) and how long, in beats.
// In its own file so the Arduino IDE knows the Note type before the sketch's functions.
#pragma once
#include <stdint.h>

// beats: written spacing before the next note. gate: ringing fraction (0 = inherit).
// gapBeats: optional additional spacing after this note. Existing two-field songs are unchanged.
struct Note { int8_t fret; float beats; float gate=0; float gapBeats=0; };

// A rest: R(beats). This string plays nothing for that many beats, e.g. R(1) = one beat,
// R(.5f) = half a beat. Write it in a part like a note: {0, 1}, R(1), {5, 1}.
// A fretted note before a rest is released when its own beats end, so it stops sounding.
// An open string cannot be damped: it keeps ringing through the rest.
#define R(beats) Note{-1, (beats)}
inline bool isRest(const Note& n) { return n.fret < 0; }


// Twinkle Twinkle Little Star in E major, two strings taking turns every 2 beats.
// String 1 (open E4): E4=0 F#4=2 G#4=4 A4=5 B4=7 C#5=9.
// String 2 (open B3): E4=5 F#4=7 G#4=9 A4=10 B4=12.
const Note TWINKLE_S1[] = {
  {0, 1}, {0, 1}, R(2), {9, 1}, {9, 1}, R(2), {5, 1}, {5, 1}, R(2), {2, 1}, {2, 1}, R(2), // E E . C# C# . A A . F# F# .
  {7, 1}, {7, 1}, R(2), {4, 1}, {4, 1}, R(2),                                             // B B . G# G# .
  {7, 1}, {7, 1}, R(2), {4, 1}, {4, 1}, R(2),                                             // B B . G# G# .
  {0, 1}, {0, 1}, R(2), {9, 1}, {9, 1}, R(2), {5, 1}, {5, 1}, R(2), {2, 1}, {2, 1}, R(2), // E E . C# C# . A A . F# F# .
};
const Note TWINKLE_S2[] = {
  R(2), {12, 1}, {12, 1}, R(2), {12, 2}, R(2), {9, 1}, {9, 1}, R(2), {5, 2},              // . B B . B- . G# G# . E-
  R(2), {10, 1}, {10, 1}, R(2), {7, 2},                                                   // . A A . F#-
  R(2), {10, 1}, {10, 1}, R(2), {7, 2},                                                   // . A A . F#-
  R(2), {12, 1}, {12, 1}, R(2), {12, 2}, R(2), {9, 1}, {9, 1}, R(2), {5, 2},              // . B B . B- . G# G# . E-
};

// Jingle Bells (chorus) in E major, 16 bars of 4 beats, shared between the strings.
// String 1 (open E4): E4=0 F#4=2 G#4=4 A4=5 B4=7.
// String 2 (open B3): E4=5 F#4=7 G#4=9 A4=10 B4=12.
const Note JINGLE_S1[] = {
  {4, 1}, {4, 1}, {4, 2},                          // bar 1  G# G# G#-
  {4, 1}, {4, 1}, {4, 2},                          // bar 2  G# G# G#-
  {4, 1}, R(1), {0, 1}, R(1),                      // bar 3  G# . E .
  {4, 4},                                          // bar 4  G#---
  R(5),                                            // bar 5 + beat 1 of bar 6
  {4, 1}, {4, 1}, {4, 1},                          // bar 6  . G# G# G# (two half beats merged)
  {4, 1}, R(2), {4, 1},                            // bar 7  G# . . G#
  R(2), {7, 2},                                    // bar 8  . B-
  R(9),                                            // bars 9-10 + beat 1 of bar 11
  {7, 1}, R(1), {2, 1},                            // bar 11 . B . F#
  R(4),                                            // bar 12
  {5, 1}, {5, 1}, {5, 1}, {5, 1},                  // bar 13 A A A A
  {5, 1}, R(3),                                    // bar 14 A . . ..
  {7, 1}, {7, 1}, R(1), {2, 1},                    // bar 15 B B . F#
  R(4),                                            // bar 16
};
const Note JINGLE_S2[] = {
  R(9),                                            // bars 1-2 + beat 1 of bar 3
  {12, 1}, R(1), {7, 1},                           // bar 3  . B . F#
  R(4),                                            // bar 4
  {10, 1}, {10, 1}, {10, 1}, {10, 1},              // bar 5  A A A A
  {10, 1}, R(3),                                   // bar 6  A . . ..
  R(1), {7, 1}, {7, 1}, R(1),                      // bar 7  . F# F# .
  {7, 2}, R(2),                                    // bar 8  F#- .
  {9, 1}, {9, 1}, {9, 2},                          // bar 9  G# G# G#-
  {9, 1}, {9, 1}, {9, 2},                          // bar 10 G# G# G#-
  {9, 1}, R(1), {5, 1}, R(1),                      // bar 11 G# . E .
  {9, 4},                                          // bar 12 G#---
  R(5),                                            // bar 13 + beat 1 of bar 14
  {9, 1}, {9, 1}, {9, 1},                          // bar 14 . G# G# G# (two half beats merged)
  R(2), {10, 1}, R(1),                             // bar 15 . . A .
  {5, 4},                                          // bar 16 E---
};
// Jingle Bells (chorus), half notes: same as above but bars 6 and 14 keep the original
// two half-beat G#4s ("ride in a"). The pick then has half a beat per swing, so the top tempo is lower.
const Note JINGLE_HALF_S1[] = {
  {4, 1}, {4, 1}, {4, 2},                          // bar 1  G# G# G#-
  {4, 1}, {4, 1}, {4, 2},                          // bar 2  G# G# G#-
  {4, 1}, R(1), {0, 1}, R(1),                      // bar 3  G# . E .
  {4, 4},                                          // bar 4  G#---
  R(5),                                            // bar 5 + beat 1 of bar 6
  {4, 1}, {4, 1}, {4, .5f}, {4, .5f},              // bar 6  . G# G# G#G#
  {4, 1}, R(2), {4, 1},                            // bar 7  G# . . G#
  R(2), {7, 2},                                    // bar 8  . B-
  R(9),                                            // bars 9-10 + beat 1 of bar 11
  {7, 1}, R(1), {2, 1},                            // bar 11 . B . F#
  R(4),                                            // bar 12
  {5, 1}, {5, 1}, {5, 1}, {5, 1},                  // bar 13 A A A A
  {5, 1}, R(3),                                    // bar 14 A . . ..
  {7, 1}, {7, 1}, R(1), {2, 1},                    // bar 15 B B . F#
  R(4),                                            // bar 16
};
const Note JINGLE_HALF_S2[] = {
  R(9),                                            // bars 1-2 + beat 1 of bar 3
  {12, 1}, R(1), {7, 1},                           // bar 3  . B . F#
  R(4),                                            // bar 4
  {10, 1}, {10, 1}, {10, 1}, {10, 1},              // bar 5  A A A A
  {10, 1}, R(3),                                   // bar 6  A . . ..
  R(1), {7, 1}, {7, 1}, R(1),                      // bar 7  . F# F# .
  {7, 2}, R(2),                                    // bar 8  F#- .
  {9, 1}, {9, 1}, {9, 2},                          // bar 9  G# G# G#-
  {9, 1}, {9, 1}, {9, 2},                          // bar 10 G# G# G#-
  {9, 1}, R(1), {5, 1}, R(1),                      // bar 11 G# . E .
  {9, 4},                                          // bar 12 G#---
  R(5),                                            // bar 13 + beat 1 of bar 14
  {9, 1}, {9, 1}, {9, .5f}, {9, .5f},              // bar 14 . G# G# G#G#
  R(2), {10, 1}, R(1),                             // bar 15 . . A .
  {5, 4},                                          // bar 16 E---
};

// The open string is "sol", the lowest note: G A B C D E F G = frets 0 2 4 5 7 9 10 12. Needs frets 10 and 12.
const Note HAPPY_BIRTHDAY[] = {
  {0, .75f}, {0, .25f}, {2, 1}, {0, 1}, {5, 1}, {4, 2},
  {0, .75f}, {0, .25f}, {2, 1}, {0, 1}, {7, 1}, {5, 2},
  {0, .75f}, {0, .25f}, {12, 1}, {9, 1}, {5, 1}, {4, 1}, {2, 2},
  {10, .75f}, {10, .25f}, {9, 1}, {5, 1}, {7, 1}, {5, 2},
};

// Dream On (intro). The strings alternate every beat: string 1 on even beats, string 2 on odd.
// Ending: beat 27 string 2 alone (C4), beat 28 both strings together (B4 + C4).
// String 1 (open E4): F#4=2 G4=3 A4=5 B4=7. String 2 (open B3): C4=1.
const Note DREAM_ON_S1[] = {
  {3, 1}, R(1), {3, 1}, R(1), {2, 1}, R(1), {2, 1}, R(1),   // G G F# F#
  {3, 1}, R(1), {3, 1}, R(1), {2, 1}, R(1), {2, 1}, R(1),   // G G F# F#
  {3, 1}, R(1), {3, 1}, R(1), {5, 1}, R(1), {5, 1}, R(1),   // G G A A
  {7, 1}, R(1), {7, 1}, R(1),                               // B B (beats 24 26), beat 27: string 2 alone
  {7, 1},                                                   // beat 28: B4 together with string 2's C4
};
const Note DREAM_ON_S2[] = {
  R(1), {1, 1}, R(1), {1, 1}, R(1), {1, 1}, R(1), {1, 1},   // C C C C (beats 1 3 5 7)
  R(1), {1, 1}, R(1), {1, 1}, R(1), {1, 1}, R(1), {1, 1},   // C C C C
  R(1), {1, 1}, R(1), {1, 1}, R(1), {1, 1}, R(1), {1, 1},   // C C C C
  R(1), {1, 1}, R(1), {1, 1}, {1, 1},                       // C C C (beats 25 27 28)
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
  {"Twinkle Twinkle Little Star", {PART(TWINKLE_S1), PART(TWINKLE_S2)}},
  {"Dream On (intro)", {PART(DREAM_ON_S1), PART(DREAM_ON_S2)}},
  {"Jingle Bells (chorus)", {PART(JINGLE_S1), PART(JINGLE_S2)}},
  {"Jingle Bells (chorus) (half notes)", {PART(JINGLE_HALF_S1), PART(JINGLE_HALF_S2)}},
  {"Sync test (both strings, open)", {PART(SYNC_TEST_1), PART_AFTER(SYNC_TEST_2, 1)}},
};
const int SONG_COUNT = ARRAY_LEN(SONGS);
inline SongInfo partOf(const Song& s, int string) {
  const Part& p = s.part[string == 2 ? 1 : 0];
  return SongInfo{s.name, p.notes, p.len};
}
inline float leadOf(const Song& s, int string) { return s.part[string == 2 ? 1 : 0].lead; }

// The part the player actually runs: rests are folded into the timing and removed.
// A rest before the first note lengthens the part's lead; a rest after a note becomes
// extra spacing after that note (gapBeats). Returns the number of notes written to out,
// or -1 if they do not fit in cap. lead receives the total rest before the first note.
inline int compilePart(const Song& s, int string, Note* out, int cap, float& lead) {
  const Part& p = s.part[string == 2 ? 1 : 0];
  lead = p.lead;
  int n = 0;
  for (int i = 0; i < p.len; ++i) {
    const Note& x = p.notes[i];
    if (isRest(x)) {
      if (n) out[n - 1].gapBeats += x.beats; else lead += x.beats;
      continue;
    }
    if (n >= cap) return -1;
    out[n++] = x;
  }
  return n;
}
// Number of real notes (not rests) in a string's part.
inline int noteCount(const Song& s, int string) {
  const Part& p = s.part[string == 2 ? 1 : 0];
  int n = 0;
  for (int i = 0; i < p.len; ++i) n += !isRest(p.notes[i]);
  return n;
}
