# Signal Smoother performance report

us = microseconds. My baseline is in [BASELINE_REPORT.md](BASELINE_REPORT.md), every change I made is in [PERFORMANCE_LOG.md](PERFORMANCE_LOG.md), and the screenshots are in [evidence/](evidence/).

## 1. Did it pass?

Yes. My final run was 7958 frames at 10 ms each, so 79.58 seconds without stopping, built at -O2. Screenshot: [evidence/07-final-60s.png](evidence/07-final-60s.png).

| Requirement | Needed | What I measured | Pass? |
|-------------|--------|-----------------|-------|
| Every frame inside the budget | us_worst <= 10,000 us | us_worst = 2,651 us | Yes |
| Zero missed frames | misses = 0 | 0 misses out of 7958 frames | Yes |
| At least half the CPU (Central Processing Unit) idle | idle >= 50 % | idle = 100 - (2,651.00 / 10,000 x 100) = 73.49 % | Yes |

## 2. Where I started and where I ended up

| Measure | Baseline (commit f6a232e, -O0) | Final (-O2) |
|---------|--------------------------------|-------------|
| us_generate | 12,787 | 137 |
| us_filter | 85,327 | 2,497 |
| us_level | 525 | 16 |
| Frame time min / max / mean (first 1000 frames) | 94,366 / 98,684 / 98,077.45 | 2,651 / 2,651 / 2,651.00 |
| us_worst | 98,684 | 2,651 |
| misses | 1025 of 1025 | 0 of 7958 |
| CPU (Central Processing Unit) idle % | 0 | 73.49 |
| g_level_frame100 (output check) | 0.571505129 | 0.571504951 |

The average frame went from 98,077.45 us to 2,651.00 us. That's 95,426.45 us faster, a 97.30 % drop.

### Histograms

| Baseline, -O0 (2,500 us bins) | Final, -O2 (50 us bins) |
|-------------------------------|-------------------------|
| ![Baseline histogram](evidence/00-histogram-baseline.png) | ![Final histogram](evidence/07-histogram-final.png) |

At the start, every frame took between 92,500 and 99,999 us, about 10 times longer than the 10,000 us budget. At the end, all 1000 frames landed in the same 50 us bin (2,650 to 2,699 us), so every frame takes the same time to within 1 us.

### Did the output change?

No. The handout says not to change what the program computes, so I checked g_level_frame100 after every change. Four of my changes left it exactly the same. Switching to float and using the CMSIS-DSP filter only moved it in the 7th decimal place (0.571505129 to 0.571504951, a difference of 0.00000018), and the LEDs still show the same three bars.

## 3. What I did for each of the six suspects

| Suspect | What I did | Commit | How much faster (average frame) |
|---------|------------|--------|---------------------------------|
| Repeated work | Built the filter coefficients once at start-up instead of every frame (entry 1). Replaced the 512 sin() calls per frame with an 80-entry sine table (entry 5). | 14d7436; fa84ac8 | 4,617.87 us (-4.71 %); 10,262.39 us (-79.48 %) |
| Number types and precision | Switched the per-frame math from double to float, which this chip's FPU (Floating-Point Unit) does in hardware (entry 2). | ff3b032 | 62,676.18 us (-67.06 %) |
| Algorithms and libraries | Replaced my filter loop with the CMSIS-DSP arm_fir_f32() routine (entry 3). | 99bc7a4 | 7,616.48 us (-24.74 %) |
| Build settings | Changed the optimization level from -O0 to -O2 (entry 4). | cf67254 | 10,254.20 us (-44.26 %) |
| Idle time | Replaced the busy-wait loop with osDelayUntil() so the CPU actually rests between frames (entry 6). | ____ | Frame time didn't change; CPU idle went from 0 % to 73.49 % |
| Your own probes | No change needed. The printf is commented out, and my measurement code runs after the timer stops, so it doesn't add time to the frame. | n/a | n/a |