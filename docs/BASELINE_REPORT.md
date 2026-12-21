# Signal Smoother baseline report (before any optimization)

Measured at commit f6a232e with optimization -O0. 
Source: docs/evidence/00-baseline-O0.png. us = microseconds.

## 1. Budget table
| Part | Generate | Filter | Level |
|------|----------|--------|-------|
| Given | us_generate = 12,787 us; us_total = 98,642 us | us_filter = 85,327 us; us_total = 98,642 us | us_level = 525 us; us_total = 98,642 us |
| Unknown | share, % | share, % | share, % |
| Equation | share = stage / us_total x 100 | same | same |
| Substitute | 12,787 / 98,642 x 100 | 85,327 / 98,642 x 100 | 525 / 98,642 x 100 |
| Answer | 12.96 % | 86.50 % | 0.53 % |

| Stage | Microseconds (typical) | Share of frame | Inside budget? |
|-------|------------------------|----------------|----------------|
| Generate | 12787 | 12.96 % | |
| Filter | 85327 | 86.50 % | |
| Level | 525 | 0.53 % | |
| Whole frame | 98642 | 100 % | No: 98,642 us > 10,000 us (10 ms) budget |



## 2. Frame time over the first 1000 frames
| Part | Work |
|------|------|
| Given | g_window_us_sum = 98,077,450 us; g_window_frames = 1000 |
| Unknown | mean frame time, us |
| Equation | mean = g_window_us_sum / g_window_frames |
| Substitute | mean = 98,077,450 / 1000 |
| Answer | mean = 98,077.45 us |

- Minimum (g_window_us_min): 94366 us
- Maximum (g_window_us_max): 98684 us
- Mean (g_window_us_sum / g_window_frames): 98077450/1000 = 98077.45 us
- Histogram: docs/evidence/00-histogram-baseline.png (bin width 2500 us, 64 bins, last bin = overflow, g_histogram[63] = 0)

## 3. CPU (Central Processing Unit) idle fraction and misses
| Part | CPU usage | CPU idle |
|------|-----------|----------|
| Given | mean = 98,077.45 us; budget = 10,000 us | usage = 980.77 % |
| Unknown | usage, % | idle, % |
| Equation | usage = mean / 10000 x 100 | idle = 100 - usage (0 if usage >= 100) |
| Substitute | 98,077.45 / 10,000 x 100 | 100 - 980.77 = -880.77, below 0 |
| Answer | 980.77 % | 0 % |

- CPU usage % = mean / 10000 x 100 = 980.77 %
- CPU idle % = 100 - usage = 0%(the thread busy-waits, so true idle time is 0 %)
- misses = 1025 out of 1025 frames (100%); every frame took longer than 10,000 us deadline

## 4. Ranked list: where the time goes and what I suspect

Rank by measured cost, biggest first:

| Rank | Stage or thing | Measured cost (us) | Suspect category | Why I suspect it (looking at the code) |
|------|----------------|--------------------|------------------|----------------------------------------|
| 1 | Filter | 85327 | Repeated work; # types and precision; algorithms and libraries| The filter coefficients get rebuilt every frame with design_lowpass(), but they never change. The filter loop itself runs 65,536 times per frame (512 x 128), uses double, which this chip's FPU (Floating-Point Unit) can't do in hardware, and checks an if statement on every pass.|
| 2 | Generate | 12787 | Repeated work; number types and precision | sin() gets called 512 times every frame, but the 300 Hz tone repeats every 80 samples, so the same values get calculated over and over. It also uses double.|
| 3 | Level | 525 | Number types and precision; algorithms and libraries |It's small, but it still uses double and sqrt() in a hand-written loop. CMSIS-DSP already has an RMS function for this. |
| 4 | Whole program | not timed separately | Build settings; idle time| The project is built with -O0, which is a debug setting with no optimization. After each frame, main.c sits in a while loop waiting, so the CPU never gets to rest.|