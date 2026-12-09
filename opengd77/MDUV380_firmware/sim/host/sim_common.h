// TA8BMO simulation: the PC test bench's shared pieces - checks and the report, a repeatable random source, WAV files.
#ifndef SIM_COMMON_H
#define SIM_COMMON_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

// Each check prints one line: "[PASS] suite: what" or "[FAIL] suite: what (file:line) detail". run_tests.ps1 collects
// them into sim/out/report.txt; a test program's exit code is the number of failures.
void simBegin(const char *suite);
int simEnd(void);
void simCheck(bool ok, const char *file, int line, const char *what, const char *fmt, ...);
void simNote(const char *fmt, ...);   // "[INFO] suite: ..." - a measured value, not a pass / fail
#define CHECK(cond, what, ...) simCheck((cond) ? true : false, __FILE__, __LINE__, (what), __VA_ARGS__)

// Repeatable noise: the same seed gives the same run every time
void simSeed(uint32_t seed);
uint32_t simRand(void);
float simRandUniform(void);   // [0, 1)
float simRandn(void);         // mean 0, deviation 1

// 16-bit mono PCM WAV. Read: any rate, 8 or 16 bit, mono or stereo (left taken); *n samples, malloc'd.
int16_t *simWavRead(const char *path, uint32_t *n, uint32_t *rate);
bool simWavWrite(const char *path, const int16_t *s, uint32_t n, uint32_t rate);

// Where run_tests.ps1 wants the output files (sim/out), from the SIM_OUT environment variable; "." if unset
const char *simOutPath(const char *name);

#endif
