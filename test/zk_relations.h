/* Check the equations before hashing. Transfer just the PUBLIC weights
   back to H. A single changed wire then has a local effect on the sum. */
static ZDomain domain;
static ZPoint trace[Z_K];
static ZChallenge challenge;

static void unshift(Zp *v) {
  unsigned i;
  z_interpolate(&domain,v,Z_N);
  for (i = 1; i < Z_N; i++) v[i] = zp_mul(v[i],domain.root[2*Z_N-i]);
  z_evaluate(&domain,v,Z_N);
}

static void unshift_circuit(ZCircuit *a) {
  unshift(a->row);
  unshift(a->first);
  unshift(a->last);
  unshift(a->iota);
  unshift(a->select);
}

static void prepare_weights(const ZStatement *s) {
  static const ZFirst seed = {{{13,1}}};
  MUST(z_challenge(&challenge,&domain,s,&seed,0));
  unshift_circuit(&challenge.input);
  if (s->layout.width == Z_WIDE) unshift_circuit(&challenge.output);
}

static Zp term(unsigned slot) {
  return z_residual(&challenge,trace+slot,slot*(Z_N/Z_K),0);
}

static Zp total(void) {
  Zp sum = 0;
  unsigned j;
  for (j = 0; j < Z_K; j++) sum = zp_add(sum,term(j));
  return sum;
}

static void equations(void) {
  ZStatement s;
  ZClaim c = {0};
  LookupAddress address;
  unsigned i, j;
  MUST(z_domain(&domain));
  MUST(z_claim(&s,&target,&other,&address,&c,NULL) == ZK_OK);
  MUST(address.token == 65535 && address.row == 1);
  MUST(s.allowed[0] && s.allowed[1] && !s.allowed[2] && !s.allowed[3]);
  MUST(z_witness(trace,&s,&other,address,NULL));
  prepare_weights(&s);
  MUST(total() == 0);
  for (i = 0; i < Z_WIDTH; i++) {
    unsigned at = i == Z_SELECT ? 64 : 64*(i%64)+(i%24);
    Zp original = term(at);
    trace[at].v[i] ^= 1;
    MUST(term(at) != original);
    trace[at].v[i] ^= 1;
  }
  for (j = 0; j < 64; j++) {
    Zp original = term(64*j);
    trace[64*j].v[Z_A+2] = 2;
    MUST(term(64*j) != original);
    trace[64*j].v[Z_A+2] = (Zp)(z_bit(s.start[2],j)^
      ((other.bytes[2+j/8]>>(j%8))&1));
    MUST(term(64*j) == original);
  }
  trace[64].v[Z_SELECT] = 0;
  MUST(total() != 0); /* No selection. */
  trace[0].v[Z_SELECT] = 1;
  MUST(total() != 0); /* Same payload, wrong committed token. */
  trace[64].v[Z_SELECT] = 1;
  MUST(total() != 0); /* Two selections. */
  trace[0].v[Z_SELECT] = 0;
  trace[24].v[Z_V] = 123; /* A free mask slot. */
  MUST(total() == 0);
  s.allowed[1] = 0;
  prepare_weights(&s);
  MUST(total() != 0);
  s.allowed[1] = 1;
  s.stop[11] ^= UINT64_C(1)<<63;
  prepare_weights(&s);
  MUST(total() != 0);
  MUST(!z_witness(trace,&s,&other,address,NULL));
}

/* Construct two different selector columns with identical openings
   at a full query set. Their difference vanishes at all queries and
   at all constrained slots except the two possible selections. */
static Zp evaluate(const Zp *poly, unsigned degree, Zp x) {
  uint64_t y = poly[degree];
  while (degree) y = (y*x+poly[--degree])%Z_P;
  return (Zp)y;
}

static Zp inverse(Zp x) {
  Zp y = 1;
  unsigned n;
  MUST(x != 0);
  for (n = Z_P-2; n; n >>= 1) {
    if (n&1) y = zp_mul(y,x);
    x = zp_mul(x,x);
  }
  return y;
}

static void root_at(Zp *v, unsigned degree, Zp x) {
  unsigned i;
  for (i = degree+1; i; i--) v[i] = zp_sub(v[i-1],zp_mul(v[i],x));
  v[0] = zp_sub(0,zp_mul(v[0],x));
}

static void mask_points(const unsigned *index, ZLayout shape) {
  static Zp left[Z_N], right[Z_N];
  Zp difference[Z_K] = {1};
  unsigned i, degree = 0;
  Zp x1 = domain.root[64*(2*Z_N/Z_K)], y0, y1, slope;
  for (i = 0; i < shape.queries; i++) {
    MUST(index[i]/shape.block == i/shape.picks);
    root_at(difference,degree++,domain.root[1+2*index[i]]);
  }
  for (i = 0; i < Z_K; i++)
    if (i%64 < 24 && i != 0 && i != 64)
      root_at(difference,degree++,domain.root[i*(2*Z_N/Z_K)]);
  MUST(degree+1 < Z_K);
  /* Fit the two remaining differences, -1 at slot 0 and +1 at 64. */
  y0 = zp_sub(0,inverse(evaluate(difference,degree,1)));
  y1 = inverse(evaluate(difference,degree,x1));
  slope = zp_mul(zp_sub(y1,y0),inverse(zp_sub(x1,1)));
  for (i = 0; i < Z_K; i++) {
    Zp x = domain.root[i*(2*Z_N/Z_K)];
    Zp factor = zp_add(y0,zp_mul(slope,zp_sub(x,1)));
    left[i] = i%64 >= 24 ? i+1 : (Zp)(i == 0);
    right[i] = zp_add(left[i],zp_mul(factor,evaluate(difference,degree,x)));
    if (i%64 < 24) MUST(right[i] == (Zp)(i == 64));
  }
  z_extend(&domain,left);
  z_extend(&domain,right);
  for (i = 0; i < shape.queries; i++) MUST(left[index[i]] == right[index[i]]);
  MUST(memcmp(left,right,sizeof left) != 0);
}

static void masking(void) {
  static const ZFinal seed = {{{13,2}}};
  ZLayout shape = z_layout(Z_PUBLIC,Z_LEGACY);
  unsigned index[Z_Q];
  MUST(z_queries(index,&seed,&shape));
  mask_points(index,shape);
}
