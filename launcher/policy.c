#include "policy.h"

void policy_roll_day(Usage *u, const Now *n)
{
    /* Only ever forwards: a clock that jumps back must not hand out a new day. */
    if (n->day > u->day) {
        u->day = n->day;
        u->used_sec = 0;
        u->bonus_sec = 0;
    }
}

static int until_bedtime(const Limits *l, const Now *n)
{
    if (!n->valid || l->bed_start == l->bed_end) return UNLIMITED;
    int now = n->minute * 60 + n->second;
    int start = l->bed_start * 60, end = l->bed_end * 60;
    bool in = start < end ? (now >= start && now < end) : (now >= start || now < end);
    if (in) return 0;
    int left = start - now;
    return left < 0 ? left + 86400 : left;
}

int policy_remaining(const Limits *l, const Usage *u, const Now *n, StopReason *why)
{
    int daily = UNLIMITED;
    if (l->daily_min > 0) {
        daily = l->daily_min * 60 + u->bonus_sec - u->used_sec;
        if (daily < 0) daily = 0;
    }
    int bed = until_bedtime(l, n);
    if (n->valid && n->epoch < u->bed_pass_until) {
        int pass = (int)(u->bed_pass_until - n->epoch);
        if (pass > bed) bed = pass;
    }
    int left = daily < bed ? daily : bed;
    if (why) *why = left == UNLIMITED ? STOP_NONE : (bed <= daily ? STOP_BEDTIME : STOP_DAILY);
    return left;
}

void policy_give_extra(const Limits *l, Usage *u, const Now *n, int sec)
{
    /* "Extra 15 minutes" means 15 minutes from now, whatever had run out. */
    if (l->daily_min > 0) {
        int over = u->used_sec - (l->daily_min * 60 + u->bonus_sec);
        if (over > 0) u->bonus_sec += over;
        u->bonus_sec += sec;
    }
    if (n->valid && l->bed_start != l->bed_end) {
        int bed = until_bedtime(l, n);
        long long from = u->bed_pass_until > n->epoch ? u->bed_pass_until : n->epoch;
        if (bed < sec) u->bed_pass_until = from + sec;
    }
}
