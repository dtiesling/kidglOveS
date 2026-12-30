#include "policy.h"
#include <stdio.h>
static int bad;
#define IS(expr, want) do { long long g = (expr), w = (want); \
    if (g != w) { printf("line %d: %s = %lld, wanted %lld\n", __LINE__, #expr, g, w); bad = 1; } } while (0)
static Now at(int day, int h, int m, bool valid)
{
    return (Now){ day, h * 60 + m, 0, day * 86400LL + h * 3600 + m * 60, valid };
}
int main(void)
{
    StopReason why;
    Usage u = { 20260101, 0, 0, 0 };
    Now noon = at(20260101, 12, 0, true);

    Limits none = { 0, 0, 0 };
    IS(policy_remaining(&none, &u, &noon, &why), UNLIMITED); IS(why, STOP_NONE);

    Limits hour = { 60, 0, 0 };
    u.used_sec = 600;
    IS(policy_remaining(&hour, &u, &noon, &why), 3000); IS(why, STOP_DAILY);
    u.used_sec = 5000;                              /* the limit was lowered after playing */
    IS(policy_remaining(&hour, &u, &noon, &why), 0);
    policy_give_extra(&hour, &u, &noon, 900);       /* must really mean 15 minutes */
    IS(policy_remaining(&hour, &u, &noon, &why), 900);

    Now tomorrow = at(20260102, 9, 0, true), yesterday = at(20251231, 9, 0, true);
    u.used_sec = 3600; u.bonus_sec = 0;
    policy_roll_day(&u, &yesterday);                /* clock went backwards: no fresh day */
    IS(policy_remaining(&hour, &u, &yesterday, &why), 0);
    policy_roll_day(&u, &tomorrow);
    IS(policy_remaining(&hour, &u, &tomorrow, &why), 3600);

    /* bedtime across midnight */
    Limits bed = { 0, 20 * 60, 7 * 60 };
    Now eve = at(20260102, 19, 50, true), night = at(20260102, 23, 0, true), early = at(20260103, 6, 59, true),
        morning = at(20260103, 7, 0, true);
    u.bed_pass_until = 0;
    IS(policy_remaining(&bed, &u, &eve, &why), 600); IS(why, STOP_BEDTIME);
    IS(policy_remaining(&bed, &u, &night, &why), 0); IS(why, STOP_BEDTIME);
    IS(policy_remaining(&bed, &u, &early, &why), 0);
    IS(policy_remaining(&bed, &u, &morning, &why), 13 * 3600);
    policy_give_extra(&bed, &u, &night, 900);
    IS(policy_remaining(&bed, &u, &night, &why), 900);
    policy_give_extra(&bed, &u, &night, 900);       /* pressing twice adds up */
    IS(policy_remaining(&bed, &u, &night, &why), 1800);
    IS(policy_remaining(&bed, &u, &early, &why), 0);
    /* 10 minutes before bed, 15 more minutes: from bedtime or from now, never less than 15 */
    u.bed_pass_until = 0;
    policy_give_extra(&bed, &u, &eve, 900);
    IS(policy_remaining(&bed, &u, &eve, &why) >= 900, 1);
    /* bedtime within one day */
    Limits nap = { 0, 13 * 60, 15 * 60 };
    Now two = at(20260103, 14, 0, true), four = at(20260103, 16, 0, true);
    u.bed_pass_until = 0;
    IS(policy_remaining(&nap, &u, &two, &why), 0);
    IS(policy_remaining(&nap, &u, &four, &why), 21 * 3600);
    /* no clock: bedtime can't be judged, the daily limit still holds */
    Limits both = { 30, 20 * 60, 7 * 60 };
    Now lost = at(20260103, 23, 0, false);
    u.used_sec = 0; u.bonus_sec = 0;
    IS(policy_remaining(&both, &u, &lost, &why), 1800); IS(why, STOP_DAILY);
    /* both ran out: 15 more minutes must beat both */
    u.used_sec = 1800;
    policy_give_extra(&both, &u, &night, 900);
    IS(policy_remaining(&both, &u, &night, &why), 900);
    puts(bad ? "policy: FAILED" : "policy: ok");
    return bad;
}
