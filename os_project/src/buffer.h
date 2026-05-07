#ifndef BUFFER_H
#define BUFFER_H

#include "common/common.h"

int  buffer_init   (Buffer *b, const char *name, int capacity);
void buffer_destroy(Buffer *b);
int  buffer_insert (Buffer *b, int value,      ThreadDesc *td);
int  buffer_remove (Buffer *b, int *out_value, ThreadDesc *td);
int  buffer_count  (Buffer *b);

#endif
