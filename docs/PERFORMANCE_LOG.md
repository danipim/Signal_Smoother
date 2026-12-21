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
- Why it worked: the coefficients only depend on the filter settings, which never change while the program runs. Computing them once at start-up gives the same numbers without paying for 256 math calls every 10 ms frame. g_level_frame100 matches the baseline exactly, so the output didn't change.

### Entry 2: Number types and precision, double to float

- Commit: ff3b032
- Suspect category: Number types and precision
- What I changed: switched the per-frame buffers, filter sum, level sum and square root from double to float; the tone stays double because its time value keeps growing and float would lose precision.
- Optimization level: -O0
- Screenshot: docs/evidence/02-float-O0.png

| Measure | Before | After |
|---------|--------|-------|
| us_generate | 12799 | 11156 |
| us_filter | 80657 | 20053 |
| us_level | 524 | 92 |
| Frame time min / max / mean | 89743 / 94066 / 93459.58 | 29587 / 31374 / 30783.40 |
| us_worst | 94077 | 31375 |
| misses | 1446 of 1446 | 3061 of 3061 |
| CPU (Central Processing Unit) idle % | 0 | 0 |
| g_level_frame100 (output check) | 0.571505129 | 0.57150501 |

- Gain: 62676.18 us of mean frame time (67.06 %)
- Cause: the STM32F407's FPU (Floating-Point Unit) does float math in hardware but not double, so every double add, multiply and square root was running as a slow software routine. The filter's 65,536 multiply-adds per frame are now hardware float operations (us_filter -75.14 %), and the level's sum and sqrtf() too (us_level -82.44 %). Generate only dropped 12.84 % because the tone still uses double and sin().
- Why it worked: the signal doesn't need 16 digits of precision, so float's 7 digits are enough, and float is what this chip's hardware is built to do quickly. 

### Entry 3: Algorithms and libraries, CMSIS-DSP filter

- Commit: 99bc7a4
- Suspect category: Algorithms and libraries
- What I changed: replaced the  filter loop in fir_filter() with the CMSIS-DSP routine arm_fir_f32(), set up once in Smoother_Init() with arm_fir_init_f32(). The library keeps the previous samples itself, so the history buffer is gone, and the coefficients are stored in reverse order as the library requires.
- Optimization level: -O0 (library built from source, so also -O0)
- Screenshot: docs/evidence/03-cmsis-fir-O0.png

| Measure | Before | After |
|---------|--------|-------|
| us_generate | 11156 | 11311 |
| us_filter | 20053 | 12288 |
| us_level | 92 | 93 |
| Frame time min / max / mean | 29587 / 31374 / 30783.40 | 21966 / 23734 / 23166.93 |
| us_worst | 31375 | 23737 |
| misses | 3061 of 3061 | 3152 of 3152 |
| CPU (Central Processing Unit) idle % | 0 | 0 |
| g_level_frame100 (output check) | 0.57150501 | 0.571504951 |

- Gain: 7616.48 us of mean frame time (24.74 %)
- Cause: the filter stage now uses Arm's tuned library routine instead of filter loop. us_filter dropped 38.72 %; generate and level didn't change.
- Why it worked: the library's filter is written for Cortex-M chips. It works on several samples per pass and doesn't check an if statement inside the loop like my version did, so it does the same math with less overhead. The output only changed in the 7th decimal place, because the library adds the products in a different order and float rounding depends on the order.