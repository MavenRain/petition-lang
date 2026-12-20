/* The trace leaf has all 635 field values. PTF1 uses tree IDs
   16 through 24. PTS1 retains IDs 0 through 8. */
#include "forward_internal.h"

void fw_root(FwWork *w) {
  StarkDigest nodes[SP_DOMAIN];
  uint8_t row[32*FW_COLS];
  unsigned i, j;
  for (i = 0; i < SP_DOMAIN; i++) {
    for (j = 0; j < FW_COLS; j++) fp_write(row+32*j,w->col[j][i]);
    sp_leaf(nodes+i,FW_TREE,i,row,sizeof row);
  }
  sp_reduce_tree(w->roots,FW_TREE,nodes,SP_DOMAIN);
}

void fw_batch(FwWork *w, Fq beta) {
  unsigned i, j;
  Fq power = beta;
  memcpy(w->word,w->quotient,sizeof w->word);
  for (j = 0; j < FW_COLS; j++) {
    for (i = 0; i < SP_DOMAIN; i++)
      w->word[i] = fq_add(w->word[i],fq_scale(power,w->col[j][i]));
    power = fq_mul(power,beta);
  }
}
