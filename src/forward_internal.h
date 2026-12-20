#ifndef PETITION_FORWARD_INTERNAL_H
#define PETITION_FORWARD_INTERNAL_H

#include "forward.h"
#include "rom_internal.h"
#include "stark_internal.h"

/* A row retains the selected address lane, X, C, F and then Y. The
   other lanes are structural zeros under the checked profile. */
enum {
  FW_J, FW_POS, FW_INPUT_WORD, FW_SYMBOL, FW_HALT, FW_CONTEXT,
  FW_X, FW_SUM1 = FW_X+16, FW_D1, FW_N1,
  FW_Q = FW_N1+16, FW_K, FW_V, FW_FIRST_K, FW_FIRST_V,
  FW_SELF, FW_HIGH, FW_BEST, FW_PROJECT, FW_RESIDUAL,
  FW_SUM2 = FW_RESIDUAL+16, FW_D2, FW_N2, FW_UP = FW_N2+16,
  FW_GATE, FW_CLAMP = FW_GATE+64, FW_SILU = FW_CLAMP+64,
  FW_HIDDEN = FW_SILU+64, FW_DOWN = FW_HIDDEN+64,
  FW_SUM3 = FW_DOWN+9, FW_D3, FW_N3, FW_LOGITS = FW_N3+25,
  FW_TOP = FW_LOGITS+257, FW_SECOND, FW_COLS
};

enum {
  FW_TREE = 16, FW_FILES = 7, FW_BIND = 8,
  FW_STRIDE = 2*FW_COLS, FW_ROWS_AT = SP_ROWS_AT,
  FW_ODD_AT = FW_ROWS_AT+SP_N*FW_STRIDE,
  FW_Q_AT = FW_ODD_AT+SP_N*FW_COLS*32,
  FW_ROOT_AT = FW_Q_AT+SP_DOMAIN*64,
  FW_FOLD_AT = FW_ROOT_AT+SP_ROOTS*STARK_DIGEST
};
typedef char ForwardCuts[(FW_FOLD_AT+(SP_DOMAIN-2)*64 == FORWARD_SIZE) ? 1 : -1];

typedef struct {
  SpStatement public;
  RomBlock block;
} FwStatement;

enum {
  FW_LIVE, FW_FIRST, FW_LAST, FW_POSITION, FW_EXPECTED, FW_EMBED,
  FW_PULSE = FW_EMBED+16, FW_FIXED = FW_PULSE+SP_N
};

typedef struct {
  SpDomain domain;
  Fp col[FW_COLS][SP_DOMAIN];
  Fp fixed[FW_FIXED][SP_DOMAIN];
  Fq quotient[SP_DOMAIN], word[SP_DOMAIN];
  StarkDigest roots[SP_ROOTS];
} FwWork;

ForwardError fw_select(StarkTarget *pair, const ForwardTarget *target);
ForwardError fw_checked_route(StarkTarget *pair, const ForwardTarget *target);
ForwardError fw_bind_route(uint8_t *header, const ForwardTarget *target);
ForwardError fw_statement(FwStatement *s, const ForwardTarget *target, const StarkClaim *claim);
ForwardError fw_witness(const RomBlock *block, unsigned token, uint8_t *rows);
int fw_rows(FwWork *w, const FwStatement *s, const uint8_t *rows);
void fw_composition(FwWork *w, const FwStatement *s, Fq alpha, Fq *composition);
void fw_root(FwWork *w);
void fw_batch(FwWork *w, Fq beta);

#endif
