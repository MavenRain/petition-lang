/* Each commitment opens the entire tree. Both the ordinal within
   the protocol and the position within a tree enter the hash. */
#include "stark_internal.h"
#include <string.h>

void sp_leaf(StarkDigest *out, unsigned id, unsigned i, const uint8_t *p, size_t n) {
  uint8_t key[3];
  key[0] = (uint8_t)id;
  key[1] = (uint8_t)(i>>8);
  key[2] = (uint8_t)i;
  sp_hash(out,SP_LEAF,key,sizeof key,p,n);
}

void sp_reduce_tree(StarkDigest *out, unsigned id, StarkDigest *v, unsigned n) {
  uint8_t key[4] = {0}, children[2*STARK_DIGEST];
  unsigned i;
  key[0] = (uint8_t)id;
  while (n > 1) {
    key[1]++;
    n /= 2;
    for (i = 0; i < n; i++) {
      key[2] = (uint8_t)(i>>8);
      key[3] = (uint8_t)i;
      memcpy(children,v[2*i].bytes,STARK_DIGEST);
      memcpy(children+STARK_DIGEST,v[2*i+1].bytes,STARK_DIGEST);
      sp_hash(&v[i],SP_NODE,key,sizeof key,children,sizeof children);
    }
  }
  *out = v[0];
}

void sp_trace_root(StarkDigest *out, const SpTrace *trace) {
  StarkDigest v[SP_DOMAIN];
  uint8_t row[SP_COLS*32];
  unsigned i, j;
  for (i = 0; i < SP_DOMAIN; i++) {
    for (j = 0; j < SP_COLS; j++) fp_write(row+32*j,trace->col[j][i]);
    sp_leaf(&v[i],0,i,row,sizeof row);
  }
  sp_reduce_tree(out,0,v,SP_DOMAIN);
}

void sp_pair_root(StarkDigest *out, unsigned id, const Fq *values, unsigned n) {
  StarkDigest v[SP_DOMAIN];
  uint8_t pair[64];
  unsigned i;
  for (i = 0; i < n; i++) {
    fq_write(pair,values[i]);
    sp_leaf(&v[i],id,i,pair,sizeof pair);
  }
  sp_reduce_tree(out,id,v,n);
}

/* Each coordinate has a separate counter. Keep exactly 252 bits.
   Refuse exhaustion. Never reduce an out-of-range candidate. */
int sp_challenge(Fq *out, const SpStatement *s, const StarkDigest *roots, unsigned used) {
  uint8_t tail[SP_ROOTS*STARK_DIGEST+3];
  unsigned n, i, coordinate, attempt;
  if (!used || used >= SP_ROOTS) return 0;
  for (i = 0; i < used; i++) memcpy(tail+i*STARK_DIGEST,roots[i].bytes,STARK_DIGEST);
  n = used*STARK_DIGEST;
  tail[n] = (uint8_t)used;
  for (coordinate = 0; coordinate < 2; coordinate++) {
    tail[n+1] = (uint8_t)coordinate;
    for (attempt = 0; attempt < 128; attempt++) {
      StarkDigest block;
      tail[n+2] = (uint8_t)attempt;
      sp_hash(&block,SP_COIN,s->header,sizeof s->header,tail,n+3);
      block.bytes[0] &= 15;
      if (fp_read(coordinate ? &out->b : &out->a,block.bytes)) break;
    }
    if (attempt == 128) return 0;
  }
  return 1;
}

void sp_batch(SpWork *w, Fq beta) {
  unsigned i;
  int j;
  for (i = 0; i < SP_DOMAIN; i++) {
    Fq sum = {0};
    for (j = SP_COLS-1; j >= 0; j--) {
      sum.a = fp_add(sum.a,w->trace.col[j][i]);
      sum = fq_mul(sum,beta);
    }
    w->layer[i] = fq_add(w->q[i],sum);
  }
}

/* Split f into f_even(x^2) + x f_odd(x^2). The next oracle is
   f_even + challenge * f_odd on the squared domain. */
Fq sp_fold(Fq a, Fq b, Fq challenge, Fp reciprocal) {
  Fq odd = fq_scale(fq_sub(a,b),reciprocal);
  return fq_scale(fq_add(fq_add(a,b),fq_mul(challenge,odd)),fp_half());
}
