#ifndef N64_RSP_WEB_H
#define N64_RSP_WEB_H

#include "n64.h"

void rsp_web_open(N64 *n);          /* a game was opened: its code is recorded, what is compiled is used */
void rsp_web_field(void);           /* after each field */

#endif
