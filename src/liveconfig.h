#ifndef LIVECONFIG_H
#define LIVECONFIG_H

#include "types.h"

#define LC_MAX_PARAMS 24

typedef struct {
    char name[24];
    char label[24];
    char type[12];      /* int float bool enum string readonly */
    char value[40];
    char unit[12];
    char options[80];   /* enum: comma-joined for display */
    u8   readonly;
} lc_param_t;

void lc_reset(void);
void lc_set_passthrough(void (*fn)(char));   /* bytes outside frames */
void lc_set_onupdate(void (*fn)(void));      /* called after CFG/VAL applied */
void lc_feed(u8 byte);                        /* feed each incoming byte */

int          lc_count(void);
lc_param_t  *lc_get(int i);

/* build "SET <name> <value>\r" into out */
void lc_build_set(int i, const char *newval, char *out, int outsz);

#endif
