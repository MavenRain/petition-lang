#ifndef PETITION_HASH_H
#define PETITION_HASH_H

#include <stddef.h>

void store_digest(const void *bytes, size_t size, unsigned char result[32]);

#endif
