/* Gloves off: the handheld for a grown-up. Every game in one plain list, no limits, and saves of its own. */
#ifndef OFF_H
#define OFF_H
#include <stdbool.h>
/* Starts from what is in fb[], with the glove coming off. Call gloves_take(true) before, and gloves_take(false) after. True: power off. */
bool off_run(void);
#endif
