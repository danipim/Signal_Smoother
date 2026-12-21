/**
 * smoother.c - "Signal Smoother" real-time DSP pipeline.
 *
 * Generates a noisy tone, low-pass filters it with an FIR, and measures
 * the output level. One frame must finish within SM_PERIOD_MS.
 *
 * Inherited code. It works and the numbers are correct. It is also the
 * thing you are being asked to make fast enough. Measure first.
 */
#include "smoother.h"
#include "micros.h"
#include "stm32f4xx.h"
#include "arm_math.h"/*NEW: CMSIS-DSP library*/
#include <math.h>
#include <stdlib.h>
#include <string.h>

#undef PI/*NEW: arm_math.h also defines PI as a float; remove it so this file keeps its own double-precision PI*/
#define PI 3.14159265358979323846
#define SM_TONE_TABLE_LEN 80U/*NEW: 80 samples = exactly 3 cycles of 300 Hz at 8000 Hz*/
#define SM_WINDOW_FRAMES 1000U/*number of frames counted in the min/max/mean/histogram window*/
#define SM_HISTOGRAM_BINS 64U/*number of histogram bins (the last bin also catches every longer frame)*/
#define SM_HISTOGRAM_BIN_US 2500U/*width of one bin in microseconds; change it so g_histogram[63] stays 0*/

/* Working buffers. */
static float in_buf[SM_BLOCK];/*CHANGED: double -> float*/
static float out_buf[SM_BLOCK];/*CHANGED: double -> float*/
static float coeffs[SM_TAPS];/*CHANGED: double -> float*/
static arm_fir_instance_f32 fir_instance;/*NEW: library object that holds the filter's settings*/
static float fir_state[SM_TAPS + SM_BLOCK - 1U];/*NEW: library workspace: previous samples plus the current block*/
static float tone_table[SM_TONE_TABLE_LEN];/*NEW: 0.8*sin() for one 80-sample period of the tone*/
static uint32_t tone_phase;/*NEW: phase accumulator: index of the next table entry (0..79)*/

volatile SmootherStats g_sm;
volatile uint32_t g_deadline_us;/*CHANGED: volatile so -O2 keeps it a real 4-byte variable the Watch window can read*/
volatile float g_level_frame100;/*output check: level of frame 100, compare across steps*/
volatile uint32_t g_window_frames;/*frames counted in the window so far (stops at 1000)*/
volatile uint32_t g_window_us_min;/*shortest frame time in the window, microseconds*/
volatile uint32_t g_window_us_max;/*longest frame time in the window, microseconds*/
volatile uint64_t g_window_us_sum;/*sum of all frame times in the window; mean = sum / frames*/
volatile uint32_t g_histogram[SM_HISTOGRAM_BINS];/*how many window frames fell into each bin*/

/* ------------------------------------------------------------------ */
/* Stage helpers                                                       */
/* ------------------------------------------------------------------ */

/* Design a windowed-sinc low-pass filter into coeffs[]. */
static void design_lowpass(void)
{
    double fc = SM_CUTOFF_HZ / (double)SM_FS_HZ;   /* normalized cutoff  */
    double mid = (double)(SM_TAPS - 1) / 2.0;
    uint32_t k;

    for (k = 0; k < SM_TAPS; k++) {
        double m = (double)k - mid;
        double h;
        if (m == 0.0) {
            h = 2.0 * fc;
        } else {
            h = sin(2.0 * PI * fc * m) / (PI * m);
        }
        /* Hamming window */
        double w = 0.54 - 0.46 * cos(2.0 * PI * (double)k / (double)(SM_TAPS - 1));
        coeffs[SM_TAPS - 1U - k] = (float)(h * w);/*CHANGED: stored in reverse order, as arm_fir_f32() requires*/
    }
}

/*build_tone_table*/
/*Computes the 80 tone samples once at start-up so gen_signal() never calls sin()*/
static void build_tone_table(void)
{
    uint32_t n;/*NEW: table index*/
    for (n = 0; n < SM_TONE_TABLE_LEN; n++) {/*NEW: one entry per sample in the 80-sample period*/
        double t = (double)n / (double)SM_FS_HZ;/*NEW: time of sample n in seconds*/
        tone_table[n] = (float)(0.8 * sin(2.0 * PI * SM_TONE_HZ * t));/*NEW: same tone formula, computed in double, stored as float*/
    }/*NEW: end for*/
}
/* Fill in_buf[] with a clean tone plus uniform noise. */
static void gen_signal(void)
{
    uint32_t i;
    for (i = 0; i < SM_BLOCK; i++) {
        float tone = tone_table[tone_phase];/*CHANGED: table lookup instead of sin()*/
        float noise = ((float)rand() / (float)RAND_MAX - 0.5f) * 0.5f;/*CHANGED: same noise formula in float*/
        in_buf[i] = tone + noise;/*CHANGED: tone from the table plus noise*/
        tone_phase++;/*NEW: step the phase accumulator to the next table entry*/
        if (tone_phase >= SM_TONE_TABLE_LEN) {/*NEW: past the last table entry?*/
            tone_phase = 0U;/*NEW: wrap back to the start of the period*/
        }/*NEW: end if*/
    }
}

/* Convolve in_buf[] with coeffs[] into out_buf[], carrying history across
 * frames so the filter output is continuous. */
static void fir_filter(void)
{
    arm_fir_f32(&fir_instance, in_buf, out_buf, SM_BLOCK);/*CHANGED: library filter; it keeps the previous samples in fir_state itself*/
}

/* Root-mean-square level of out_buf[]. */
static float compute_level(void)/*CHANGED: returns float*/
{
    float acc = 0.0f;/*CHANGED: sum of squares in float*/
    uint32_t i;
    for (i = 0; i < SM_BLOCK; i++) {
        acc += out_buf[i] * out_buf[i];
    }
    return sqrtf(acc / (float)SM_BLOCK);/*CHANGED: float square root*/
}

/* ------------------------------------------------------------------ */
/* Public interface                                                    */
/* ------------------------------------------------------------------ */
void Smoother_Init(void)
{
    memset((void *)&g_sm, 0, sizeof(g_sm));
    memset(fir_state, 0, sizeof(fir_state));/*CHANGED: library workspace starts at zero*/
    tone_phase = 0U;/*CHANGED: tone starts at table entry 0*/
    srand(1);
	  design_lowpass();/*CHANGED: FIR coeffs. built once here, not every frame*/
	  build_tone_table();/*NEW: tone table built once here*/
	  arm_fir_init_f32(&fir_instance, (uint16_t)SM_TAPS, coeffs, fir_state, (uint32_t)SM_BLOCK);/*NEW: set up the library filter: 128 taps, these coefficients, this workspace, 512 samples per call*/
    g_deadline_us = SM_PERIOD_MS * 1000U;   /* 10 ms -> 10000 us */
	  g_window_frames = 0U;/*window is empty*/
    g_window_us_min = 0xFFFFFFFFU;/*start at the largest value so the first frame becomes the minimum*/
    g_window_us_max = 0U;/*start at zero so the first frame becomes the maximum*/
    g_window_us_sum = 0U;/*no frame times added yet*/
    memset((void *)g_histogram, 0, sizeof(g_histogram));/*every bin starts at zero*/
}

void Smoother_RunFrame(void)
{
    uint32_t t0 = Micros_Now();
    uint32_t t;

    /* Stage 1: generate */
    t = Micros_Now();
    gen_signal();
    g_sm.us_generate = Micros_Since(t);

    /* Stage 2: filter */
    t = Micros_Now();
    //design_lowpass(); Moved to Smoother_Init()
    fir_filter();
    g_sm.us_filter = Micros_Since(t);

    /* Stage 3: level */
    t = Micros_Now();
    g_sm.level = (float)compute_level();
    g_sm.us_level = Micros_Since(t);

    /* Bookkeeping */
    g_sm.us_total = Micros_Since(t0);
    if (g_sm.us_total > g_sm.us_worst) {
        g_sm.us_worst = g_sm.us_total;
    }
    g_sm.frames++;
		if (g_sm.frames == 100U) {/*output check: is this frame 100?*/
        g_level_frame100 = g_sm.level;/*save its level for before/after comparison*/
    }
    if (g_window_frames < SM_WINDOW_FRAMES) {/*still inside the first 1000 frames?*/
        uint32_t frame_us = g_sm.us_total;/*this frame's time in microseconds*/
        uint32_t bin = frame_us / SM_HISTOGRAM_BIN_US;/*which histogram bin this frame time belongs to*/
        if (bin >= SM_HISTOGRAM_BINS) {/*longer than the last bin starts?*/
            bin = SM_HISTOGRAM_BINS - 1U;/*count it in the last (overflow) bin*/
        }
        g_histogram[bin]++;/*one more frame in that bin*/
        if (frame_us < g_window_us_min) {/*shortest so far?*/
            g_window_us_min = frame_us;/*remember it*/
        }
        if (frame_us > g_window_us_max) {/*longest so far?*/
            g_window_us_max = frame_us;/*remember it*/
        }
        g_window_us_sum += frame_us;/*add to the running total for the mean*/
        g_window_frames++;/*one more frame counted*/
    }
    if (g_sm.us_total > g_deadline_us) {
        g_sm.misses++;
    }
}
