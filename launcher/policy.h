/* Play-time rules. Pure functions: no clocks, no files, so they can be tested. */
#ifndef POLICY_H
#define POLICY_H
#include <stdbool.h>

typedef struct {
    int daily_min;            /* minutes per day, 0 = no limit */
    int bed_start, bed_end;   /* minutes after midnight; equal = no bedtime */
} Limits;

typedef struct {
    int day;                  /* yyyymmdd that used_sec belongs to */
    int used_sec;
    int bonus_sec;            /* extra time given today */
    long long bed_pass_until; /* bedtime is ignored before this time */
} Usage;

typedef struct { int day, minute, second; long long epoch; bool valid; } Now;

typedef enum { STOP_NONE, STOP_DAILY, STOP_BEDTIME } StopReason;

#define UNLIMITED (1 << 30)

void policy_roll_day(Usage *u, const Now *n);
/* Seconds of play left right now. *why says which rule runs out first. */
int policy_remaining(const Limits *l, const Usage *u, const Now *n, StopReason *why);
void policy_give_extra(const Limits *l, Usage *u, const Now *n, int sec);
#endif
