# Matched slider/spool limits

The earlier profile used untested rope-following overrides of 5600 deg/s and 31500 deg/s2 after the 70% reduction. Those overrides are removed from the new profile. More importantly, existing high overrides stored on the board can no longer raise rope-following above pressSpeed/pressAccel: limitsFor() clamps the following caps to the shaft limits before both quintic and smooth-cruise planning.

For a GT2 belt with 2 mm pitch, the stated 40-tooth slide pulley advances 80 mm/revolution. A 15.8 mm effective rope spool advances pi*15.8 = 49.63716 mm/revolution. At 100% rope following, k = 360/(pi*15.8) = 7.25263 shaft degrees per millimetre of carriage travel.

With the existing 70% margin:

| Axis | Native speed cap | Native acceleration cap |
|---|---:|---:|
| Slider | 700 mm/s | 3998.54 mm/s2 |
| Spool shaft | 604.8 deg/s | 1400 deg/s2 |

Compatible slider speed = min(700,604.8/k) = 83.39044 mm/s.
Compatible slider acceleration = min(3998.54,1400/k) = 193.03342 mm/s2.
The paired spool caps are 604.8 deg/s and 1400 deg/s2. A 100 mm slider move means 1.25 slider revolutions and 725.26303 degrees of spool rotation (direction depends on travel).

The controller retains native per-axis limits, not permanently flattened slide settings. For each actual segment, the planner compares speed/distance and acceleration/distance for both axes and chooses the lower normalized values. Both motors then use the same progress curve. This handles actual step rounding, stored spool geometry, follow percentage and rope-trim segments. If the slide is the slower axis, the spool is reduced instead. Following overrides may make a move slower but cannot make it exceed the configured shaft cap. The existing song scaling still applies; the supplied profile selects 1x.

The Settings page now displays the compatible caps computed from the settings read from the board, plus the required spool angle for a 100 mm move. The summary is for straight 1x travel; trims and short distances can reduce reached speed further. Existing saved geometry is honored. The fresh-install spool default is 15.8 mm; profile Apply does not replace a user's saved geometry, fret positions, press depths or pick endpoints.

Regression: with spoolMm=15.8, followSpeed=5600 and followAccel=31500, the previous controller exceeded the physical press-shaft speed cap in a 100 mm quintic move. The test failed before the fix. The updated test checks analytic quintic peaks and sampled smooth-cruise derivatives against pressSpeed/pressAccel, while retaining high legacy overrides. Model tests also cover synchronized pulse totals, full controller Home/neutral/fret/press/song behaviour, and browser calculations including the slide-limited case, different spool diameters and follow percentages.

The screenshot's encoder stop reported -122.4 degrees between commanded and measured shaft angles. This fix addresses the unsafe assumed following limits; it does not prove the physical cause of every encoder discrepancy. Encoder thresholds and stopping behaviour have not been loosened. A real run is still needed after upload and neutral setup.
