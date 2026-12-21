\# Signal Smoother performance log



One entry per change, added at the bottom in the order you make the changes.

Before = the After numbers of the previous entry (for entry 1, the numbers in docs/BASELINE\_REPORT.md). After = this change.

us = microseconds. Frame time min / max / mean are over the first 1000 frames.

\### Template
\### Entry N: (suspect category), (what changed)



\- Commit: \_\_\_\_

\- Suspect category: \_\_\_\_

\- What I changed: \_\_\_\_

\- Optimization level: \_\_\_\_

\- Screenshot: docs/evidence/\_\_\_\_.png



| Measure | Before | After |

|---------|--------|-------|

| us\_generate | | |

| us\_filter | | |

| us\_level | | |

| Frame time min / max / mean | | |

| us\_worst | | |

| misses | | |

| CPU (Central Processing Unit) idle % | | |

| g\_level\_frame100 (output check) | | |



\- Gain: \_\_\_\_ us of mean frame time

\- Cause (which work no longer happens, or happens faster, and where in the code): \_\_\_\_

\- Why it worked, in my own words: \_\_\_\_



\## Categories with no code change



\- Code added to measure or debug: \_\_\_\_

### Entry 1: Repeated work, filter coefficients designed once

- Commit: 14d7436
- Suspect category: Repeated work
- What I changed: moved design_lowpass() from Smoother_RunFrame() into Smoother_Init(), so the 128 filter coefficients are built once at start-up instead of every frame.
- Optimization level: -O0
- Screenshot: docs/evidence/01-coeffs-once-O0.png

| Measure | Before | After |
|---------|--------|-------|
| us_generate | 12787 | 12799 |
| us_filter | 85327 | 80657 |
| us_level | 525 | 524 |
| Frame time min / max / mean | 94366 / 98684 / 98077.45 | 89743 / 94066 / 93459.58 |
| us_worst | 98684 | 94077 |
| misses | 1025 of 1025 | 1446 of 1446 |
| CPU (Central Processing Unit) idle % | 0 | 0 |
| g_level_frame100 (output check) | 0.571505129 | 0.571505129 |

- Gain: 4617.87 us of mean frame time (4.71 %)
- Cause: the filter stage no longer calls design_lowpass() every frame, which was running sin() and cos() 128 times each to rebuild coefficients that never change. The whole gain shows up in us_filter; generate and level didn't move.
- Why it worked, in my own words: the coefficients only depend on the filter settings, which never change while the program runs. Computing them once at start-up gives the same numbers without paying for 256 math calls every 10 ms frame. g_level_frame100 matches the baseline exactly, so the output didn't change.