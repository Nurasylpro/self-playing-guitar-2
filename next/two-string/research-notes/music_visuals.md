# Two-string music, scheduling, and independent visual prototype

## 1. What musical material can two independently controlled strings play?

### Takeaway

Treat the proposed instrument as two independently scheduled, single-pitch resources: each string has one slider, one press mechanism, and one MG996R pick. The user has confirmed E4 and B3 as the current intended configuration, then explicitly allowed changing string 2's gauge/tuning. Default a prototype to **editable E4/B3, user configured**, without claiming measured tuning; compare alternatives against the chosen score. Two target voices permit dyads, counterpoint, melody plus drone or lower accompaniment, and broken-chord patterns; they do not supply three independently sustained chord tones. This is an architectural inference from the assigned mechanism and the independently controlled monochord precedent below.

### Cited Findings

- The original LEMUR GuitarBot consisted of independently controlled monochord modules, with movable bridges, excitation mechanisms, pickups, and a dedicated solenoid damper. Independence and damping were explicit mechanical features rather than consequences of MIDI notes. — [Singer, Larke, Bianciardi, NIME 2003](https://nime.org/proceedings/2003/nime2003_188.pdf).
- StrumBot used six pitch shifters, a picking system, and note-allocation algorithms. Its paper distinguishes brass string contacts for sustaining notes from felt contacts for muting. Its speed, latency, slides, and expressive capabilities belong to that different mechanism and cannot be transferred to this robot. — [Vindriis and Carnegie, NIME 2016](https://nime.org/proceedings/2016/nime2016_paper0030.pdf).
- Equal-tempered guitar frets approximate equal semitone frequency ratios. Plucking creates a mixture of string modes whose high-frequency components decay; a plucked note's acoustic envelope is not an on/off square wave. — [UNSW acoustics FAQ](https://www.phys.unsw.edu.au/jw/musFAQ.html); [UNSW strings and harmonics](https://www.phys.unsw.edu.au/jw/strings.html).
- Current local code computes E4 as `440 * 2 ** (-5/12)` and fret target frequency as `openHz * 2 ** (fret/12)`; `SCALE_MM = 647.7` is an existing model constant. This establishes software assumptions, not measured tuning or a second string's scale. — [fret_test.js, lines 6–9](/C:/Users/nuamy/Desktop/self%20playing%20guitar%202/web/fret_test.js:6).
- Local `Note` currently means `{fret, beats, gate, gapBeats}`. Its songs are fret offsets from an assumed open-string tonic; comments naming C, D, and E are not absolute pitch commitments. Several modern riffs are explicitly described as approximate. A two-string pitch-based score therefore needs a new representation rather than silently interpreting every fret sequence as a concert-pitch score. — [songs.h](/C:/Users/nuamy/Desktop/self%20playing%20guitar%202/firmware/guitar_robot/songs.h:1); [software reference, song section](/C:/Users/nuamy/Desktop/self%20playing%20guitar%202/docs/SOFTWARE_REFERENCE.md:98).
- MusicXML separates rhythmic durations in divisions per quarter note from meter numerator/denominator and performance information. The note element can also carry independent attack/release performance offsets. — [MusicXML MIDI-compatible tutorial](https://www.w3.org/2021/06/musicxml40/tutorial/midi-compatible-part/); [MusicXML note reference](https://www.w3.org/2021/06/musicxml40/musicxml-reference/elements/note/).

### Inferences

**Pitch-range comparison, calculated using the local equal-tempered model, frets 0–12 inclusive.** These scenarios are optional; retuning requires confirming the physical string, gauge, tension, travel, and calibration separately. The arithmetic is not a recommendation to retune the installed E4 string.

| String 2 scenario | String 2 sounding range | Shared pitches with E4–E5 | Combined available pitch range | Arrangement consequence |
| --- | --- | --- | --- | --- |
| Unknown (supported unset state) | Unknown | Unknown | Only E4–E5 is known | Disable automatic assignment to string 2 until configured |
| B3 | B3–B4, about 246.94–493.88 Hz | E4–B4, 8 semitone-grid pitches | B3–E5 | Adjacent-string scenario; substantial overlap for alternate assignment |
| A3 | A3–A4, about 220.00–440.00 Hz | E4–A4, 6 pitches | A3–E5 | More low range than B3, moderately reduced overlap |
| G3 | G3–G4, about 196.00–392.00 Hz | E4–G4, 4 pitches | G3–E5 | Lower accompaniment, fewer melody substitutions |
| E3 | E3–E4, about 164.81–329.63 Hz | E4 only | E3–E5 | Two-octave union; little interchangeable range |
| D3 | D3–D4, about 146.83–293.66 Hz | None | D3–D4 and E4–E5; D♯4 missing | Lower bass; no interchangeable pitches and a chromatic hole |
| E4 | E4–E5, about 329.63–659.26 Hz | All 13 pitches | E4–E5 | Maximum assignment flexibility, no extra pitch span |

- One independently fretted string supplies one deliberately controlled pitched voice at a time. Two strings permit simultaneous two-note attacks and independently timed melodic lines. Residual ringing, harmonics, sympathetic resonance, and accidental open-string sound are not extra controllable voices.
- A two-note interval can imply a chord; arpeggiating three pitches presents them over time. It must not be advertised as a simultaneous triad. Chord-symbol imports need an explicit, reviewable reduction to two selected pitches or a rhythmically specified arpeggio.
- In overlapping ranges, alternating melody notes across strings can let the idle mechanism prepare its next fret while the other holds. It does not help when a drone occupies the other string, when the next pitch is outside that string's range, when the other string is still ringing and must be damped, or when pick recovery/preparation cannot meet the deadline. Unison tuning provides the most alternatives but does not broaden range.
- For current E4/B3, the union is MIDI 59–76 inclusive, **18 distinct chromatic pitches**; the overlap is MIDI 64–71 inclusive, **8 pitches**. B3–D♯4 require string 2; C5–E5 require string 1. A simultaneous B3 + D4 dyad is impossible because both need string 2, and C5 + D5 is impossible because both need string 1, even though each request contains only two notes. E4 + G4 can be assigned to different strings. Show these concrete conflicts in the tuning comparison tool.
- Tuning choice should depend on the score: compare unreachable notes, simultaneous assignment conflicts, overlap alternatives, predicted preparation slack, and movement cost. Same-E4 suits interleaving in its shared octave; E3 favors lower accompaniment and span; B3/A3/G3 offer intermediate compromises. D3 can extend bass range but introduces the absent D♯4. Do not name one universal best tuning or claim a measured speed advantage. A string gauge/tension change is a separate physical design/calibration task.
- Store concert pitch and explicit onset/duration. Derive `fret = pitchMidi - openMidi` only when the result is an integer in `[0,12]`. An out-of-range note stays visibly unplayable; do not octave-fold, transpose, drop, shorten, or revoice without a named, visible arrangement operation.
- Distinguish score duration (rhythmic occupancy), target gate (intended articulation fraction), press hold, actual audible sustain, rest (intended silence), and damping action. Releasing the fretting finger can change the sounding length or produce open-string sound; it is not proof of acoustic silence. Glide, bend, hammer-on, pull-off, and vibrato require separately validated physical actions. A slider motion while released is preparation, not a sounding slide.
- Use explicit `ppq` ticks plus a tempo map and meter map. For a tempo entry with BPM counted in a denominator `d`, one beat is `ppq*4/d` ticks, so `msPerTick = 60000/(bpm*ppq*4/d)`. Integrate across tempo changes. Meter determines bar lines and grouping; changing 4/4 to 3/4 alone must not change seconds per quarter note.

**Original pitch-range fixture for the B3 scenario.** This is new test material composed for this project, not an extracted arrangement. Label it “Original two-string study — B3 simulation scenario.” Quarter-note tempo 60, meter 4/4; each row begins at the listed quarter-note count. Duration/gate are score intentions, not certified mechanical timing or acoustic damping. A 2-beat span with a 0.6 gate yields a 1.2-second target hold and 0.8 seconds before the next onset, which still needs a calibrated preparation check.

| Onset in quarter notes | Duration in quarter notes | String 1 E4: pitch / fret | String 2 B3: pitch / fret | Gate |
| --- | --- | --- | --- | --- |
| 0 | 2 | E4 / 0 | B3 / 0 | 0.6 |
| 2 | 2 | G♯4 / 4 | E4 / 5 | 0.6 |
| 4 | 2 | B4 / 7 | D♯4 / 4 | 0.6 |
| 6 | 2 | A4 / 5 | F♯4 / 7 | 0.6 |
| 8 | 2 | G♯4 / 4 | E4 / 5 | 0.6 |
| 10 | 2 | F♯4 / 2 | D♯4 / 4 | 0.6 |
| 12 | 4 | E4 / 0 | B3 / 0 | 0.6 |

The fixture is pitch-valid on the labeled E4/B3 scenario and deliberately limited to two voices. It remains mechanically **unknown** without calibration. Also provide a single-string E4-only generated fixture that works when string 2 is unknown. Do not bundle modern copyrighted arrangements from the existing firmware into the new demonstration. Any later historical score example requires checking its actual edition/arrangement and source rights, not merely recognizing the title.

### Gaps

- User confirmation establishes the current intended E4/B3 targets, not a measured recording of installed pitch. Second-string gauge, scale length, physical tuning limits, and calibration remain unverified. Alternate targets are design scenarios until the corresponding string and setup are validated.
- There is no measured two-string attack skew, damping performance, interference/crosstalk, attainable tempo, or independent slider/press/pick calibration in the inspected files. No exact song can be certified mechanically playable from pitch range alone.
- No external song score was selected or rights-cleared in this research; the original fixture avoids reliance on a third-party arrangement.

## 2. How should musical intentions become feasible mechanical schedules?

### Takeaway

First find every legal string/fret assignment for each pitch, then choose a timed path through the joint mechanical state. Two-string scheduling should minimize movement and missed preparation opportunities while enforcing hard pitch, resource, gate, and motion constraints. Report infeasibility or explicit tempo/gap changes; do not hide a changed performance behind the requested BPM.

### Cited Findings

- Guitar score-to-fretboard mapping has been modeled as dynamic programming over alternative fingering paths, with costs for transition difficulty and musical quality and rules that reject impractical states. Human fingering costs are not the robot's actuator costs, but the path-search formulation transfers. — [Radisavljevic and Driessen, ICMC 2004](https://www.mistic.ece.uvic.ca/publications/2004_icmc_pdl.pdf).
- StrumBot's allocation work considers whether enough strings remain for a chord and seeks assignments that reduce pitch-shifter movement using a weighted history window. This is a precedent for making allocation explicit, not an algorithmic guarantee for this hardware. — [StrumBot, section 3.3](https://nime.org/proceedings/2016/nime2016_paper0030.pdf).
- The existing song player already models release → travel → press → settle, pick duration, open-string lookahead, minimum hold, and added intervals separately from score spacing. Its strict mode lowers effective tempo; adaptive mode can add gaps. It uses an absolute performance clock rather than adding all action delays to every note. — [song_player.h, lines 1–87](/C:/Users/nuamy/Desktop/self%20playing%20guitar%202/firmware/guitar_robot/song_player.h:1).
- Existing `R` telemetry reports requested/effective BPM, limit, limiting note, preparation, spacing mode, added gaps, duration, and profile. `N` records planned/actual **pluck command** times, lateness, spacing, and hold target; `T` records phase times. This is useful imported evidence, but `N` does not measure the instant a pick crossed a string. — [song_player.h, reportPlan and note emission](/C:/Users/nuamy/Desktop/self%20playing%20guitar%202/firmware/guitar_robot/song_player.h:86); [song_monitor.js parsing](/C:/Users/nuamy/Desktop/self%20playing%20guitar%202/web/song_monitor.js:83).
- Web Audio uses an audio timeline and exposes output-latency information; `getOutputTimestamp()` relates output audio position to `performance.now()` coordinates. These facilities concern browser audio output, not motor completion or calibrated microphone input delay. — [Web Audio standard](https://www.w3.org/TR/webaudio-1.0/).
- Web MIDI output can enqueue messages with high-resolution timestamps; input event timestamps represent system receipt. A timestamp is not acoustic onset verification. The current Web MIDI publication is a working draft, so capability detection remains appropriate. — [Web MIDI API](https://www.w3.org/TR/webmidi/).

### Inferences

**Proposed offline assignment/scheduling algorithm.** This is an engineering design derived from the preceding evidence, not implemented or hardware-validated here.

1. Normalize a score to concert pitches, rational/tick onsets, duration, voice, articulation, explicit rests, and tempo/meter changes. Preserve original notes unchanged alongside any user-approved arrangement.
2. For each note `n`, compute `C(n) = {(s,f) | openMidi[s] != null, f = pitchMidi[n]-openMidi[s], f integer, minFret[s] <= f <= maxFret[s]}`. Empty candidate set is `OUT_OF_RANGE` or `TUNING_UNKNOWN`, with a distinct reason. Never invent string 2's pitch.
3. At onset groups and lookahead boundaries, enumerate legal joint assignments: a string cannot carry two target pitches concurrently or abandon a held voice to prepare another note without an explicit articulation change. Include carriage position, press state, pick endpoint/recovery, previous committed phases, and per-string available time in state. Preserve coupling/resource constraints if later hardware reveals shared limits.
4. For each candidate transition, determine earliest safe preparation from the previous hold/release schedule. An open target does not need a pressed fret, but its carriage may travel only under a validated non-contact condition. Preparation must end before the pick's required command deadline. Subtract a calibrated command-to-string-crossing lead if known; otherwise show that offset as unknown.
5. Use actual calibrated distances and motion profiles with velocity, acceleration, settle, release, press, and pick limits. Slider time is not `frets * constant`: fret spacing is nonuniform, and acceleration changes short-move time. An unknown calibration makes physical feasibility `unknown`, not `feasible`.
6. Dynamic programming over a discretized state graph or short-horizon beam search can optimize total cost. Hard constraints reject pitch/resource collisions, late preparation, violated limits, and unauthorized articulation changes. Soft costs can penalize physical travel time/distance, tiny preparation slack, repeated pick reversals if relevant, voice switching/timbral changes, and added gaps. Do not optimize slider distance while ignoring a held note or pick recovery.
7. For an infeasible strict score, show the offending note/transition and the limiting phase. Offer separately selectable “global slower tempo” or “insert preparation gaps”; expose every changed onset and requested/effective tempo. Neither mode is a silent fallback.
8. A hardware scheduler would eventually own timestamped execution on the board. The browser visualizer should follow timestamps, not generate servo timing via animation frames. The requested prototype has **no hardware transport**.

**Clock and evidence rules for all displays.** Keep `score`, `model plan`, `board command telemetry`, `encoder samples`, and `acoustic estimates` separate. Board pluck lateness is `actualBoardCommandMs - scheduledBoardCommandMs`. Acoustic command-to-onset delay also contains mechanical pick travel, acoustic propagation, ADC/device buffering, and analysis uncertainty. Show clock transform and uncertainty; if alignment is missing, use separate axes and withhold cross-clock deltas. A run-fitted median delay removes a common lag for relative comparisons but is not an independent calibration.

### Gaps

- No measured limits for the second string are available. The user clarified that slider AS5600 feedback is on the back of the motor shaft: this measures shaft rotation, not carriage position independently, so it cannot directly observe belt/rope slip or all downstream backlash. Existing counted slider coordinates also are not independent carriage measurements. Label traces by sensor location and physical quantity rather than “measured slide position.” — [local software reference on existing coordinate/feedback distinction](/C:/Users/nuamy/Desktop/self%20playing%20guitar%202/docs/SOFTWARE_REFERENCE.md:84); user-supplied encoder-location clarification in this task.
- MG996R command rate, nominal datasheet slew, actual loaded pick crossing, recovery, backlash, string contact, and attack timing differ. Do not fill unknown measured values with nominal estimates. Motion/pick estimates require recorded validation before certifying a schedule.
- Fully continuous joint scheduling can have a larger state space than simple fingering DP. A first prototype should compare a bounded lookahead solution against a tiny exhaustive fixture and disclose the search horizon rather than claim global optimality.

## 3. What should the separate visual website and microphone inspector implement?

### Takeaway

Build an isolated offline simulator with falling score notes and two per-string mechanical timelines. It should load local reports as read-only evidence and leave the measured layer empty until real observations are imported. Put microphone inspection in a separate, explicit opt-in view; a live track or monophonic pitch estimate cannot verify both voices of a dyad.

### Cited Findings

- YIN estimates a fundamental frequency from periodic structure; the original paper does not provide per-string source identification or a two-pitch verification procedure. The local custom YIN-style function returns one `hz` estimate, confidence, RMS, and clipping, and does not take expected pitch as its search target. — [de Cheveigné and Kawahara, 2002](https://www.ee.columbia.edu/~dpwe/e6820/papers/deChevK02-yin.pdf); [fret_test.js, detectPitch](/C:/Users/nuamy/Desktop/self%20playing%20guitar%202/web/fret_test.js:35).
- Multiple-fundamental estimation is difficult because harmonics of different simultaneous notes overlap. Do not interpret a single prominent spectral peak or a single periodicity estimate as evidence that both requested fundamentals occurred. — [Genussov and Cohen, 2013, author-hosted paper](https://israelcohen.com/wp-content/uploads/2018/05/DSP_Jan2013.pdf).
- A guitar-analysis project used a hexaphonic piezo pickup to acquire one mono signal per string. That illustrates an optional separate-channel architecture; it does not establish zero crosstalk or compatibility with this guitar. — [Reboursière et al., NIME 2012](https://nime.org/proceedings/2012/nime2012_213.pdf).
- Media Capture distinguishes permission, live/ended track state, enabled state, and muted state. Granted permission does not guarantee successful capture. Audio constraints include echo cancellation, noise suppression, automatic gain control, latency, and channel count; applications should inspect actual settings rather than assume every preference was honored. — [Media Capture and Streams standard](https://www.w3.org/TR/mediacapture-streams/).
- Current microphone code uses actual time-domain samples, deliberately avoids connecting the microphone source to speakers, and estimates pitch from an 8192-sample analysis window; the faster onset path uses 2048-sample windows split into smaller energy blocks. Metadata readiness is not proof of nonzero input or a guitar signal. — [fret_test.js, Microphone](/C:/Users/nuamy/Desktop/self%20playing%20guitar%202/web/fret_test.js:143); [local audio reference](/C:/Users/nuamy/Desktop/self%20playing%20guitar%202/docs/SOFTWARE_REFERENCE.md:141).
- Current onset alignment finds a shared run lag and matches energy onsets to commands in order. It can abstain with no clear onset, but matches remain heuristic and can be affected by motor/noise transients. Report version 2 retains clocks, settings, note/phase events, frame summaries, and truncation flags; it does not save raw audio. — [song_monitor.js, alignOnsets/analyse/start](/C:/Users/nuamy/Desktop/self%20playing%20guitar%202/web/song_monitor.js:9); [software reference, timing limitations](/C:/Users/nuamy/Desktop/self%20playing%20guitar%202/docs/SOFTWARE_REFERENCE.md:171).

### Inferences

**Prototype boundary and visual behavior (proposed implementation contract).**

- Create a new standalone page and its own modules/assets in an isolated `next/two-string` staging tree. Do not import production page startup, `attach`, `Runner`, command senders, board settings writers, Web Serial, or Web MIDI access. Opening/reloading/scrubbing/playing the page must never enumerate/open a hardware port or request microphone access. No production firmware, calibration, or current control-page edits.
- Persistent visible mode label: “Simulation — no hardware connection.” Default second tuning to “B3 — user configured, editable”; provide presets B3, A3, G3, E3, D3, E4, an explicit unknown state, and a validated custom MIDI/note entry. Show both ranges, their intersection, missing chromatic pitches, and score-conditioned assignment conflicts. Alternate presets are tuning scenarios, never measurements or instructions to retune an unsuitable string.
- Falling-note view: horizontal semitone columns labeled by **sounding** pitch, vertical musical time, clear playhead/strike line, note height proportional to score duration, colors/labels for string assignment, overlap shown side by side when two strings share a pitch. Avoid making width imply duration; width identifies pitch/voice. Include zoom and a static/scrubbable reduced-motion view. Keep text labels/legend so color is not the only cue.
- Mechanical view below or beside it: exactly two string rows with fret 0–12 labels, current **simulated** fret/state, and aligned release, travel, press, settle, pick, hold, and optional damp bands. Open-string state is distinct from a fretted press. Tooltips/table show note ID, pitch, chosen string/fret, target onset, planned pick, prep slack, timing assumptions, and reason for any infeasibility.
- Separate layers: hollow/outlined score targets; filled, labeled model plan; discrete board-command markers; encoder trace only for its actual sensor; acoustic onset estimates with uncertainty/error bars. Missing values are em dashes/“unavailable,” never zero. Do not fill the measured layer from the animation or generated score.
- Transport: Play simulation, Pause, Reset, Seek, tempo/zoom, selected scenario, strict/adaptive planning, and local JSON load/export. Pausing freezes simulation time rather than keeping latent elapsed time. Seeking recomputes state deterministically; it does not emit actions. Optional synthesized preview starts only after an explicit Listen button and is visibly “synthesized preview”; it is not recorded guitar evidence.
- The supplied piano-roll screenshot is an interaction reference only. Use original layout, colors, assets, wording, and typography; do not copy branding, YouTube imagery, or a screenshot's artwork into the page.

**Exact proposed JSON interchange, version 1.** All project values are declarative and offline. `null` means unknown. Require finite values, stable IDs, bounded array lengths/file size, supported enum values, and referential integrity. Reject unsupported versions visibly. Text from imported logs must be rendered as text, never HTML.

```ts
type Project = {
  version: 1;
  mode: 'simulation';
  title: string;
  ppq: number; // positive integer; 480 is a useful default
  tempo: { atTick: number; bpm: number; beatUnitDenominator: number }[];
  meter: { atTick: number; numerator: number; denominator: number }[];
  strings: StringSpec[]; // exactly two; IDs are resources, not inferred pitch order
  notes: ScoreNote[];
  rests: { id: string; voiceId: string; onsetTick: number; durationTicks: number }[];
  plans: NotePlan[];
  clocks: ClockMap[];
  observations: Observation[]; // EMPTY by default
  provenance: { kind: 'original-demo'|'user-score'|'imported-log'; label: string };
};
type StringSpec = {
  id: 's1'|'s2'; openMidi: number|null; minFret: 0; maxFret: 12;
  tuningStatus: 'existing-reference'|'user-configured'|'unknown'|'scenario'|'measured';
  calibration: null|{
    scaleMm: number; fretMm: number[]; // 13 finite entries, supplied/calibrated
    sliderMaxMmS: number; sliderMaxMmS2: number;
    pressMs: number; releaseMs: number; settleMs: number;
    pickCommandToCrossingMs: number|null; pickRecoveryMs: number;
    uncertaintyMs: number|null; source: string;
    status: 'illustrative'|'measured';
  };
};
type ScoreNote = {
  id: string; voiceId: string; pitchMidi: number;
  onsetTick: number; durationTicks: number; gateRatio: number; // 0..1
  preferredString: 's1'|'s2'|null;
  articulation: 'pluck'; // reject unsupported slides/bends rather than pretending
};
type NotePlan = {
  noteId: string; stringId: 's1'|'s2'|null; fret: number|null;
  scoreOnsetMs: number; plannedOnsetMs: number; targetHoldEndMs: number;
  pickCommandMs: number|null; prepSlackMs: number|null;
  phases: { kind: 'release'|'travel'|'press'|'settle'|'pick'|'hold'|'damp';
            startMs: number; endMs: number; modeled: true }[];
  feasibility: 'unknown'|'feasible-model'|'infeasible';
  reasonCodes: string[]; assumptions: string[];
};
type ClockMap = {
  id: string; unit: 'ms'; mapsTo: string|null;
  offsetMs: number|null; rate: number|null; // mapped = raw*rate + offset
  uncertaintyMs: number|null; method: string|null;
};
type Observation = {
  id: string;
  kind: 'board-pluck-command'|'board-phase'|'encoder'|
        'acoustic-onset-estimate'|'pitch-estimate';
  origin: 'imported'|'live-mic'; // never 'simulation'
  stringId: 's1'|'s2'|null; noteId: string|null;
  clockId: string; timeMs: number; uncertaintyMs: number|null;
  value: number|null; unit: 'ms'|'deg'|'mm'|'Hz'|null;
  confidence: number|null; method: string; rawRef: string|null;
};
```

`phases` are intervals on a named string's resource timeline. Preparation for a note runs before its pick; its hold runs afterward. Release between notes must be represented once as a real resource reservation, not counted twice by both neighboring notes. Phase/plan consumers must validate same-string conflicts. `plannedOnsetMs` is an intended acoustic target; without calibrated crossing lead it must remain visibly approximate, with `pickCommandMs` unknown or separately labeled as a model choice. An illustrative calibration may animate a timeline but cannot yield “hardware feasible.” Synthetic test traces, if used internally, belong in a separate fixture type and never enter the measured observation layer or verification counts.

**Read-only legacy report adapter.** Accept the existing local JSON report version 2 through a separate parser, not by executing `song_monitor.js`. Preserve `settings`, `frets`, `plan`, `sync`, `notes`, `events`, `encoder`, `frames`, `onsets`, fault details, and truncation flags. Display it as “Imported single-string report”; do not infer string 2. Map `scheduledMs` and `actualMs` to board clock and `onsetHostMs` to host clock. Convert a sound match into `acoustic-onset-estimate`, not “measured pluck.” Legacy onset confidence can remain null. Handle board wrap only using an explicit adapter/reference epoch; no raw-clock subtraction across resets. Keep unknown clock alignment visible. JSON file contents must never trigger motion or microphone capture.

**Separate microphone inspector.**

- Put capture behind an explicit Enable microphone button in its own page/tab/panel; no automatic request when loading a song, playing simulation, choosing a preset, opening a file, or restoring prior UI state. Inspect secure-context/API availability and show permission request, denied, unavailable, suspended, muted, live, and stopped distinctly. Use an actual Disable button that stops tracks, disconnects nodes, closes the context, and clears pitch status.
- Display selected device/actual track label and settings after access, sample rate, channel count, running state, track mute/enabled/ended state, sample/frame count and last-sample age, waveform, RMS/dBFS with a silence floor, and clipping fraction. Labels must say permission/track state where that is all they prove. Samples/levels are computed from real input; no random bars, oscillator-fed fake microphone, or expected-pitch-derived detection.
- Monophonic mode: explicitly ask the user to isolate one string and mute the other. Show estimated Hz, confidence, cents against a separately labeled target, and abstain for silence, clipping, instability, or insufficient evidence. Keep the pitch estimator independent of the target so an incorrect note is not pulled toward its expected answer.
- Two-string mode: show waveform/spectrum/energy onsets, but label pitch agreement “polyphonic/unverified” with a single mixed input. A YIN result can at most be a dominant-period estimate; do not paint two piano keys green, assign a detected note to a string, or certify a dyad. A genuine multipitch estimator would need separate evaluation and uncertainty handling. Optional divided/contact pickups and separate ADC channels are a future pathway, requiring crosstalk tests and confirmed routing.
- E4/B3 illustrates the ambiguity numerically: E4's third harmonic is about 988.88 Hz, while B3's fourth is about 987.77 Hz, only about 1.12 Hz apart in equal temperament. A peak near 988 Hz cannot by itself prove either fundamental or two independent strings. This is arithmetic from the cited equal-tempered pitch model, consistent with the cited overlapping-harmonic limitation.
- Calibration recordings should isolate each string across its frets and sample motor-only, pick-only, silence, muted-string, and simultaneous-string conditions. Motor sounds and transients can create false energy onsets; harmonics/octave errors can resemble another note. Preserve “no clear onset/no clear pitch” instead of forcing the nearest expected event.
- Keep microphone source disconnected from `AudioContext.destination`. Prevent synthesized preview from contaminating a verification session; an explicit monitoring/playback feature would need its own user control and feedback precautions. Browser `baseLatency`/`outputLatency` are not end-to-end input calibration. Store input timing as estimates with window/latency uncertainty.

**Milestones with reviewable exit conditions (proposed).**

1. **Isolated visual simulation:** original fixture, editable current B3 configuration and alternate/unknown scenario selection, falling notes, two mechanical rows, deterministic transport, accessible table and reduced-motion behavior. Exit: zero hardware/capture requests and correct pitch/time rendering.
2. **Offline planner:** candidate sets, resource reservations, bounded lookahead/DP, model parameters, visible infeasibility and explicit tempo/gap alternatives. Exit: tiny exact fixtures agree with exhaustive assignments; every added gap/changed onset is visible.
3. **Evidence import:** validate project schema and legacy report v2, retain provenance/clocks/uncertainty and missing values. Exit: imported board command and acoustic estimate remain distinct, and an empty report produces no measurements.
4. **Opt-in microphone inspector:** real samples and real state, monophonic abstention, no dual-note verification claim. Exit: explicit enable/disable, denial/mute/silence/disconnect behavior, and sample-derived display checks pass. Hardware listening still needs the user's real setup; browser simulations do not establish it.
5. **Later integration decision:** only after real second-string calibration, attack/damping/crosstalk measurements and reviewed per-string execution protocol. The prototype itself does not open serial, upload firmware, move hardware, or overwrite calibration.

**Suggested acceptance tests, independently checkable.**

1. Instrument/stub `navigator.serial`, `requestMIDIAccess`, and `getUserMedia`; opening, simulation transport, seeking, editing and importing must invoke none. Only the inspector's explicit Enable invokes `getUserMedia`; serial/MIDI remain absent.
2. With second tuning null, a B3 score note reports `TUNING_UNKNOWN`/no candidate; with explicit B3 scenario, B3→s2/f0, E4→s1/f0 or s2/f5, B4→s1/f7 or s2/f12, C5→s1/f8 only. E3 has no candidate in E4/B3; no silent octave change.
3. A three-pitch onset is rejected as over capacity. Two simultaneous pitches requiring the same sole string are rejected even if total polyphony is two. Shared unison is handled as two resources, not merged into one assignment accidentally.
4. Two-second score durations render twice the vertical extent of one-second durations at the same zoom. A 60 BPM quarter note lasts 1000 ms; changing only meter changes bar lines; a tempo-map change affects only subsequent mapped time. Explicit quarter vs dotted-quarter beat units convert correctly.
5. Unknown calibration produces `unknown` feasibility. Illustrative limits are labeled. A deliberately too-short transition is infeasible in strict mode; explicit adaptive mode shows added gap and displaced onset, with score targets retained for comparison.
6. Pause/seek/reset are deterministic; paused time does not advance, scrubbing does not collect evidence, and reset does not silently clear imported provenance. Repeat replay yields the same positions/timestamps.
7. Empty observations show “No measurements loaded.” One imported `N` event yields a board-command marker only; an imported acoustic estimate yields a distinct marker with method/uncertainty. Missing sync withholds board-to-host latency. Null is never displayed as zero ms/zero Hz.
8. Import parser rejects malformed/oversized/unsupported JSON, invalid clocks/references, impossible frets, nonfinite/negative durations, and executable HTML without evaluating it. Legacy v2 remains visibly single-string; truncation and reset/wrap ambiguity are reported.
9. Microphone denied/unavailable/suspended/muted/disconnected states never show “verified.” Silence yields a flat/near-zero signal and no pitch, and Disable stops all tracks and analysis. Mocked unit tests can check data flow; only an explicit real-input test can establish capture on the user's machine.
10. A known monophonic test fixture can test estimator tolerance and octave-error abstention **as synthetic test input**, not as live evidence. A two-note mixed fixture must never produce “both strings verified” through the one-Hz estimator. Motor-only noise must not be counted as proof of a string attack.

### Gaps

- No real microphone recording, input-latency calibration, new two-string telemetry, or actual piano-roll reference screenshot was inspected by this subtask. The proposed layout is original and derived from the requested interaction, not a claim to reproduce an image.
- The standalone prototype has not been implemented by this research subtask. The JSON contract, fixtures, milestones, and tests above are actionable recommendations for the implementation agent.
