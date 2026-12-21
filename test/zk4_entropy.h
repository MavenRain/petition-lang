/* Only a successful send counts. A failed entropy provider here writes
   a partial buffer before returning failure. The caller must discard it. */
typedef struct {
  Z4Header header;
  unsigned written, read;
  uint8_t fill;
  size_t bad_size;
  uint8_t bad_byte;
  const uint8_t *record;
  size_t record_size;
} Exchange;

/* Exact z_encode pool counts with zero rejections (byte 42 < Z_P):
   width*64*(64-Z4_ROUNDS) + Z4_LANES*(4*Z_K-1) draws, 4096 per pool. */
typedef char Z4PoolCountCheck[
  ((Z_WIDE*64*(64-Z4_ROUNDS)+Z4_LANES*(4*Z_K-1)+4095)/4096 == 142 &&
   (Z_WIDTH*64*(64-Z4_ROUNDS)+Z4_LANES*(4*Z_K-1)+4095)/4096 == 103) ? 1 : -1];

typedef struct {
  int fd;
  unsigned written, read;
} PipeEnd;

static void reset_entropy(void) {
  fail_size = (size_t)-1;
  fail_on = 0;
  exhaust_size = 0;
  exhaust_byte = 255;
  exhaust_after = 0;
  rejected_pools = 0;
}

static void reset_exchange(Exchange *x, const Z4Header *header, uint8_t fill) {
  memset(x,0,sizeof *x);
  x->header = *header;
  x->fill = fill;
}

static int sent(void *ctx, const uint8_t *p, size_t n) {
  Exchange *x = ctx;
  if (!p || !n) return 0;
  x->written++;
  return 1;
}

static int send_fail(void *ctx, const uint8_t *p, size_t n) {
  (void)ctx;
  (void)p;
  (void)n;
  return 0;
}

static int received(void *ctx, uint8_t *p, size_t n) {
  Exchange *x = ctx;
  x->read++;
  if (n == sizeof x->header) memcpy(p,&x->header,n);
  else if (x->bad_size && n == x->bad_size) memset(p,x->bad_byte,n);
  else if (x->record && n == Z4_GROUP*x->record_size) {
    unsigned i;
    for (i = 0; i < Z4_GROUP; i++) memcpy(p+i*x->record_size,x->record,x->record_size);
  } else memset(p,x->fill,n);
  return 1;
}

static int pipe_send(void *ctx, const uint8_t *p, size_t n) {
  PipeEnd *end = ctx;
  while (n) {
    ssize_t m = write(end->fd,p,n);
    if (m < 0 && errno == EINTR) continue;
    if (m <= 0) return 0;
    p += (size_t)m;
    n -= (size_t)m;
  }
  end->written++;
  return 1;
}

static int pipe_recv(void *ctx, uint8_t *p, size_t n) {
  PipeEnd *end = ctx;
  size_t used = 0;
  while (used < n) {
    ssize_t m = read(end->fd,p+used,n-used);
    if (m < 0 && errno == EINTR) continue;
    if (m <= 0) return 0;
    used += (size_t)m;
  }
  end->read++;
  return 1;
}

static int verify_pass2_fail(const ForwardTarget *target, const Zk4Offer *offer,
                             const Zk4Claim *claim, const Zk4Opening *opening,
                             const Zk4OutputOpening *output, size_t size,
                             unsigned want_written, unsigned want_read) {
  int fd[2], status;
  PipeEnd end = {0};
  Zk4Channel io = {&end,pipe_send,pipe_recv};
  pid_t child, waited;
  ZkError got;
  unsigned rem;
  fflush(stdout);
  if (socketpair(AF_UNIX,SOCK_STREAM,0,fd) != 0) return 0;
  child = fork();
  if (child < 0) {
    close(fd[0]);
    close(fd[1]);
    return 0;
  }
  if (!child) {
    const Zk4OutputOpening *out = claim->mode == ZK4_COMMITTED ? output : NULL;
    close(fd[0]);
    end.fd = fd[1];
    reset_entropy();
    got = zk4_prove(target,offer,claim,opening,out,&io);
    close(end.fd);
    _exit(got == ZK_CHANNEL ? 0 : 1);
  }
  close(fd[1]);
  end.fd = fd[0];
  reset_entropy();
  fail_size = size;
  fail_on = 2;
  got = zk4_verify(target,offer,claim,&io);
  close(end.fd);
  do { waited = waitpid(child,&status,0); } while (waited < 0 && errno == EINTR);
  rem = fail_on;
  reset_entropy();
  if (waited != child || !WIFEXITED(status) || WEXITSTATUS(status) != 0) return 0;
  if (got != ZK_RANDOM || end.written != want_written ||
      end.read != want_read || rem != 0) {
    fprintf(stderr,"PTZ4 verify pass2 size %zu: got %s written %u read %u rem %u\n",
            size,zk_code(got),end.written,end.read,rem);
    return 0;
  }
  return 1;
}

static int live_failures(ForwardTarget *target) {
  const RomProgram *p = &target->as.packed.program;
  Zk4Offer offer;
  Zk4Opening opening;
  Zk4OutputOpening output;
  Zk4InputId input_id;
  Zk4OutputId committed_id;
  Zk4Claim claim = {0};
  ZStatement s;
  struct Z4Boundary bounds;
  Exchange ctx;
  Zk4Channel io = {&ctx,sent,received};
  const size_t challenges[] = {Z4_KEY_BYTES,Z4_FIRST,Z4_FINAL};
  const size_t masks[] = {4096*sizeof(Zp),Z_N*ZK4_SEED,0};
  unsigned i, m;
  if (signal(SIGPIPE,SIG_IGN) == SIG_ERR) return 0;

  /* F-21: pre-poison output buffers before every failing call. */
  for (i = 1; i <= 2; i++) {
    reset_entropy();
    fail_size = sizeof offer.input;
    fail_on = i;
    memset(&offer,0x5a,sizeof offer);
    if (zk4_offer(p,&offer) != ZK_RANDOM || !blank((uint8_t *)&offer,sizeof offer)) return 0;
  }
  reset_entropy();
  fail_size = ZK4_SEED;
  if (zk4_offer(p,&offer) != ZK_OK) return 0;
  memset(&opening,0x5a,sizeof opening);
  memset(&claim.input,0x5a,sizeof claim.input);
  if (zk4_commit(p,&offer,257,&opening,&claim.input) != ZK_RANDOM ||
      !blank(opening.bytes,sizeof opening.bytes) || !blank(claim.input.bytes,ZK4_ID)) return 0;
  reset_entropy();
  fail_size = Z4_KEY_BYTES;
  if (zk4_commit(p,&offer,257,&opening,&claim.input) != ZK_OK) return 0;
  input_id = claim.input;
  reset_entropy();
  fail_size = ZK4_SEED;
  memset(&output,0x5a,sizeof output);
  memset(&claim.as.commitment,0x5a,sizeof claim.as.commitment);
  if (zk4_commit_output(p,&offer,&opening,&output,&claim.as.commitment) != ZK_RANDOM ||
      !blank(output.bytes,sizeof output.bytes) || !blank(claim.as.commitment.bytes,ZK4_ID)) return 0;
  reset_entropy();
  claim.mode = ZK4_COMMITTED;
  fail_size = Z4_FIRST;
  if (zk4_commit_output(p,&offer,&opening,&output,&claim.as.commitment) != ZK_OK) return 0;
  committed_id = claim.as.commitment;

  /* F-26: Pass 1 verifier and prover entropy failures across all 3 modes,
     including mid-encode pool refills (FRI R-mask and AIR S-mask). */
  for (m = 0; m < 3; m++) {
    const Zk4OutputOpening *out_open = NULL;
    unsigned mid[2];
    memset(&claim,0,sizeof claim);
    claim.input = input_id;
    if (m == 0) {
      claim.mode = ZK4_PUBLIC;
      claim.as.output = p->table->records[0].payload;
      mid[0] = 40;
      mid[1] = 41;
    } else if (m == 1) {
      claim.mode = ZK4_PREDICATE;
      if (zk_parse_predicate("empty",&claim.as.predicate) != ZK_OK) return 0;
      mid[0] = 40;
      mid[1] = 41;
    } else {
      claim.mode = ZK4_COMMITTED;
      claim.as.commitment = committed_id;
      out_open = &output;
      mid[0] = 79;
      mid[1] = 80;
    }
    if (z4_statement(&s,&bounds,target,&offer,&claim) != ZK_OK) return 0;
    for (i = 0; i < 3; i++) {
      reset_exchange(&ctx,&bounds.header,0);
      reset_entropy();
      fail_size = challenges[i];
      if (zk4_verify(target,&offer,&claim,&io) != ZK_RANDOM || ctx.written != i ||
          ctx.read != 1+(i ? Z4_Q : 0)+(i == 2)) return 0;
      reset_exchange(&ctx,&bounds.header,0);
      reset_entropy();
      fail_size = masks[i];
      if (zk4_prove(target,&offer,&claim,&opening,out_open,&io) != ZK_RANDOM ||
          ctx.written != 1 || ctx.read != 1 || (!fail_size && rejected_pools != 512)) return 0;
    }
    for (i = 0; i < 2; i++) {
      reset_exchange(&ctx,&bounds.header,42);
      reset_entropy();
      fail_size = 4096*sizeof(Zp);
      fail_on = mid[i];
      if (zk4_prove(target,&offer,&claim,&opening,out_open,&io) != ZK_RANDOM ||
          ctx.written != 1 || ctx.read != 1 || fail_on != 0) return 0;
    }
  }

  /* F-26: Switch to public mode (Z_WIDTH=156 cols, 103 pools/pass) for Pass 2
     and prover ZK_BUDGET checks to exercise the same code paths faster. */
  memset(&claim,0,sizeof claim);
  claim.input = input_id;
  claim.mode = ZK4_PUBLIC;
  claim.as.output = p->table->records[0].payload;
  if (z4_statement(&s,&bounds,target,&offer,&claim) != ZK_OK) return 0;

  /* F-26: Pass 2 prover entropy failures in public mode (pool 104,
     Pass 2 salt, and Pass 2 512-pool exhaustion after 103 valid pools). */
  reset_exchange(&ctx,&bounds.header,42);
  reset_entropy();
  fail_size = 4096*sizeof(Zp);
  fail_on = 104;
  if (zk4_prove(target,&offer,&claim,&opening,NULL,&io) != ZK_RANDOM ||
      ctx.written != 2+2*Z4_Q || ctx.read != 4 || fail_on != 0) return 0;

  reset_exchange(&ctx,&bounds.header,42);
  reset_entropy();
  fail_size = Z_N*ZK4_SEED;
  fail_on = 2;
  if (zk4_prove(target,&offer,&claim,&opening,NULL,&io) != ZK_RANDOM ||
      ctx.written != 2+2*Z4_Q || ctx.read != 4 || fail_on != 0) return 0;

  reset_exchange(&ctx,&bounds.header,42);
  reset_entropy();
  fail_size = 0;
  exhaust_after = 103;
  if (zk4_prove(target,&offer,&claim,&opening,NULL,&io) != ZK_RANDOM ||
      ctx.written != 2+2*Z4_Q || ctx.read != 4 ||
      exhaust_after != 0 || rejected_pools != 512) return 0;

  /* F-26: Pass 2 verifier entropy failures against a live child prover. */
  for (i = 0; i < 3; i++) {
    unsigned want_read = 2+2*Z4_Q+(i ? Z4_Q : 0)+(i == 2);
    if (!verify_pass2_fail(target,&offer,&claim,&opening,NULL,
                           challenges[i],3+i,want_read)) return 0;
  }

  /* F-26: End-to-end ZK_BUDGET tape exhaustion on prover (key and first coins). */
  reset_exchange(&ctx,&bounds.header,42);
  ctx.bad_size = Z4_KEY_BYTES;
  ctx.bad_byte = 255;
  reset_entropy();
  if (zk4_prove(target,&offer,&claim,&opening,NULL,&io) != ZK_BUDGET ||
      ctx.written != 1 || ctx.read != 1) return 0;

  reset_exchange(&ctx,&bounds.header,42);
  ctx.bad_size = Z4_FIRST;
  ctx.bad_byte = 255;
  reset_entropy();
  if (zk4_prove(target,&offer,&claim,&opening,NULL,&io) != ZK_BUDGET ||
      ctx.written != 1+Z4_Q || ctx.read != 2) return 0;

  reset_exchange(&ctx,&bounds.header,42);
  ctx.bad_size = Z4_FIRST;
  ctx.bad_byte = 0;
  reset_entropy();
  if (zk4_prove(target,&offer,&claim,&opening,NULL,&io) != ZK_BUDGET ||
      ctx.written != 1+Z4_Q || ctx.read != 2) return 0;

  /* F-26: End-to-end ZK_BUDGET tape exhaustion on verifier (Z4_FIRST and Z4_FINAL). */
  {
    Z4Key key;
    ZPoint zero_point;
    uint8_t key_bytes[Z4_KEY_BYTES], zero_seed[ZK4_SEED], rec[Z4_RECORD];
    unsigned cols = s.layout.cols;
    size_t rec_size = (size_t)4*(cols+Z4_CHECKS);
    memset(key_bytes,42,sizeof key_bytes);
    memset(&zero_point,0,sizeof zero_point);
    memset(zero_seed,0,sizeof zero_seed);
    if (!z4_key(&key,key_bytes,cols) ||
        !z4_record(rec,&key,&zero_point,cols,zero_seed)) return 0;

    reset_exchange(&ctx,&bounds.header,0);
    ctx.record = rec;
    ctx.record_size = rec_size;
    reset_entropy();
    exhaust_size = Z4_FIRST;
    exhaust_byte = 255;
    if (zk4_verify(target,&offer,&claim,&io) != ZK_BUDGET ||
        ctx.written != 3 || ctx.read != 2+2*Z4_Q) return 0;

    reset_exchange(&ctx,&bounds.header,0);
    ctx.record = rec;
    ctx.record_size = rec_size;
    reset_entropy();
    exhaust_size = Z4_FIRST;
    exhaust_byte = 0;
    if (zk4_verify(target,&offer,&claim,&io) != ZK_BUDGET ||
        ctx.written != 3 || ctx.read != 2+2*Z4_Q) return 0;

    reset_exchange(&ctx,&bounds.header,0);
    ctx.record = rec;
    ctx.record_size = rec_size;
    reset_entropy();
    exhaust_size = Z4_FINAL;
    exhaust_byte = 255;
    if (zk4_verify(target,&offer,&claim,&io) != ZK_BUDGET ||
        ctx.written != 3 || ctx.read != 2+2*Z4_Q) return 0;
  }

  /* F-15 (RED before Stage 2): verify_pass must validate z4_key before sending. */
  {
    int f15_ok = 1;
    Zk4Channel bad_send = {&ctx,send_fail,received};
    ZkError e;
    reset_exchange(&ctx,&bounds.header,0);
    reset_entropy();
    fail_size = 0;
    exhaust_size = Z4_KEY_BYTES;
    exhaust_byte = 255;
    e = zk4_verify(target,&offer,&claim,&io);
    if (e != ZK_BUDGET || ctx.written != 0 || ctx.read != 1) {
      fprintf(stderr,"PTZ4 F-15 normal channel: got %s written %u read %u\n",
              zk_code(e),ctx.written,ctx.read);
      f15_ok = 0;
    }
    reset_exchange(&ctx,&bounds.header,0);
    e = zk4_verify(target,&offer,&claim,&bad_send);
    if (e != ZK_BUDGET || ctx.written != 0 || ctx.read != 1) {
      fprintf(stderr,"PTZ4 F-15 failing send: got %s written %u read %u\n",
              zk_code(e),ctx.written,ctx.read);
      f15_ok = 0;
    }
    reset_entropy();
    if (!f15_ok) return 0;
  }

  reset_entropy();
  return 1;
}
