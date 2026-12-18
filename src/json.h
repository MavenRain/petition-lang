/* The JSON target. The tcc-json kit only (not shared with tcc-wasm).

   `langc build` checks the program, evaluates each instance and gives one
   JSON document: {"LANG":1,"instances":[{"name","type","value"}]}. An
   instance is a PROGRAM definition whose type is data: not a function type,
   not a universe (types and families) and not an equality (proofs). Values
   carry no types, so the printer walks the type and the value together. */
#ifndef LANG_JSON_H
#define LANG_JSON_H

#include <stddef.h>

#include "front/core.h"

#define JSON_DEPTH_LIMIT 256u
#define DOCUMENT_BYTES 262144u

/* Only these kit definitions contribute a binding name to the output. */
int kit_instance(const DefInfo *d);

/* Return the checked document. A refused program has no document. */
int json_document(Machine *m, const char **text, size_t *len);

#endif
