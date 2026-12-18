#ifndef PETITION_STORE_H
#define PETITION_STORE_H

#include <stdio.h>
#include <sqlite3.h>

/* Keep the connection open. Return with no pending transaction. */
int store_run(sqlite3 *db, int count, char **args, FILE *out, FILE *err);
int store_main(const char *path, int count, char **args);
void store_digest(const void *bytes, size_t size, unsigned char result[32]);

#endif
