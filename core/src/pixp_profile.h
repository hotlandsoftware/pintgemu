/*
 * pixp_profile.h - a sampling profile of one thread, for finding where the
 * time goes on the Pi (PiXP's own; no profiler runs there).
 *
 * Another thread stops the profiled one every millisecond and notes where
 * it is.  The report names the functions from "<the exe>.sym" (lines of
 * "RVA name" by address, from tools/make-sym.sh), most samples first.
 */
#pragma once
#include <stdbool.h>
#include <stdio.h>

/* Start sampling the calling thread.  False if it can't. */
bool pixp_profile_start(void);
/* The `top` busiest functions since the start or the last report, to f
 * (and every one of them to `all`, if not NULL); then counting starts over. */
void pixp_profile_report(FILE *f, int top, FILE *all);
void pixp_profile_stop(void);
