/* Reconstruct the PTZ3 wire using the independent permutation and literal
   format cuts. No production hash, point sampler or layout selects a path. */
static void ref_xof(uint8_t *out, size_t n, unsigned tag,
                    const uint8_t *a, size_t na, const uint8_t *b, size_t nb) {
  uint64_t state[25] = {0};
  size_t end = 13+na+nb, size = end+96-end%96, i;
  uint8_t *message = calloc(size,1);
  if (!message) abort();
  memcpy(message,"PTS\1",4);
  message[4] = (uint8_t)tag;
  ref_size(message+5,na);
  memcpy(message+9,a,na);
  ref_size(message+9+na,nb);
  memcpy(message+13+na,b,nb);
  message[end] = 1;
  message[size-1] |= 128;
  for (i = 0; i < size; i++) {
    state[(i%96)/8] ^= (uint64_t)message[i]<<(8*(i%8));
    if (i%96 == 95) reference_permute(state);
  }
  free(message);
  for (i = 0; i < n; i++) {
    if (i && !(i%96)) reference_permute(state);
    out[i] = (uint8_t)(state[(i%96)/8]>>(8*(i%8)));
  }
}

/* The commitment's second rate block has not yet been permuted. */
static void ref_start(uint8_t *p, unsigned tag, const uint8_t *id) {
  uint8_t msg[192] = {'P','T','S',1};
  uint64_t a[25] = {0};
  unsigned i;
  msg[4] = (uint8_t)tag;
  msg[8] = 96;
  memcpy(msg+9,id,96);
  msg[108] = 67;
  msg[176] = 1;
  msg[191] = 128;
  for (i = 0; i < 96; i++) a[i/8] |= (uint64_t)msg[i]<<(8*(i%8));
  reference_permute(a);
  for (i = 0; i < 200; i++) {
    uint8_t v = (uint8_t)(a[i/8]>>(8*(i%8)));
    p[i^7] = i < 96 ? (uint8_t)(v^msg[96+i]) : v;
  }
}

static void ref_stop(uint8_t *p, const uint8_t *id) {
  unsigned i;
  for (i = 0; i < 96; i++) p[i^7] = id[i];
  p[0] ^= 128;
  p[4] ^= 128;
  p[6] ^= 128;
  p[7] ^= 8;
}

static int ref_predicate_match(const ZkPredicate *p, const LookupOutput *row) {
  const LookupOutput *pat = &p->as.pattern;
  unsigned i, n = row->length;
  switch (p->kind) {
    case ZK_EMPTY: return !n;
    case ZK_NONEMPTY: return n != 0;
    case ZK_LENGTH: return n >= p->as.length.min && n <= p->as.length.max;
    case ZK_PREFIX:
      return n >= pat->length && !memcmp(row->bytes,pat->bytes,pat->length);
    case ZK_SUFFIX:
      return n >= pat->length && !memcmp(row->bytes+n-pat->length,pat->bytes,pat->length);
    case ZK_CONTAINS:
      for (i = 0; i+pat->length <= n; i++)
        if (!memcmp(row->bytes+i,pat->bytes,pat->length)) return 1;
      return 0;
    case ZK_ONE_OF:
      for (i = 0; i < p->as.set.count; i++)
        if (row->length == p->as.set.values[i].length &&
            !memcmp(row->bytes,p->as.set.values[i].bytes,row->length)) return 1;
      return 0;
  }
  return 0;
}

static void ref_policy(uint8_t *out, const ZkPredicate *p) {
  uint8_t kind = (uint8_t)p->kind, bytes[LOOKUP_ROWS*(1+LOOKUP_BOUND)];
  size_t n = 0;
  unsigned i;
  switch (p->kind) {
    case ZK_EMPTY: case ZK_NONEMPTY: break;
    case ZK_LENGTH:
      bytes[n++] = p->as.length.min;
      bytes[n++] = p->as.length.max;
      break;
    case ZK_PREFIX: case ZK_SUFFIX: case ZK_CONTAINS:
      bytes[n++] = p->as.pattern.length;
      memcpy(bytes+n,p->as.pattern.bytes,p->as.pattern.length);
      n += p->as.pattern.length;
      break;
    case ZK_ONE_OF:
      for (i = 0; i < p->as.set.count; i++) {
        bytes[n++] = p->as.set.values[i].length;
        memcpy(bytes+n,p->as.set.values[i].bytes,p->as.set.values[i].length);
        n += p->as.set.values[i].length;
      }
      break;
    default: MUST(0);
  }
  reference_hash(out,43,&kind,1,n ? bytes : NULL,n);
}

static void ref_relation(uint8_t *out, const uint8_t *wire, const ZClaim *c) {
  unsigned i;
  memset(out,0,6888);
  ref_start(out,32,wire+8);
  ref_stop(out+200,wire+200);
  if (c->mode == Z_COMMITTED) ref_stop(out+296,wire+304);
  else if (c->mode == Z_PREDICATE) {
    uint8_t policy[96];
    ref_policy(policy,&c->as.predicate);
    MUST(!memcmp(policy,wire+304,96));
  }
  for (i = 0; i < table.n; i++) {
    const LookupOutput *row = &table.records[i].payload;
    uint8_t *r = out+392+203*i;
    r[0] = (uint8_t)(table.records[i].token>>8);
    r[1] = (uint8_t)table.records[i].token;
    switch (c->mode) {
      case Z_PUBLIC:
        r[2] = row->length == wire[304] && !memcmp(row->bytes,wire+305,row->length);
        break;
      case Z_COMMITTED: {
        uint8_t value[96], payload[64] = {0};
        r[2] = 1;
        payload[0] = row->length;
        memcpy(payload+1,row->bytes,row->length);
        reference_hash(value,40,wire+8,96,payload,64);
        ref_start(r+3,41,value);
        break;
      }
      case Z_PREDICATE:
        r[2] = (uint8_t)ref_predicate_match(&c->as.predicate,row);
        break;
      default: MUST(0);
    }
  }
}

static void ref_paths(const uint8_t *wire, const uint8_t *draws, unsigned leaf,
                      const unsigned *index) {
  unsigned tree;
  const uint8_t *record = wire+2679184;
  for (tree = 0; tree < 512; tree++) {
    uint8_t seen[64] = {0};
    unsigned i, n = 0;
    for (i = 0; i < 128 && n < 5; i++) {
      unsigned k = draws[128*tree+i]%64, level, at = 64*tree+k;
      uint8_t pos[4], digest[112];
      if (seen[k]) continue;
      seen[k] = 1;
      MUST(index[5*tree+n] == at);
      ref_size(pos,at);
      ref_xof(digest,112,48,pos,4,record,leaf);
      record += leaf;
      for (level = 0; level < 6; level++) {
        if ((k>>level)&1) ref_xof(digest,112,49,record,112,digest,112);
        else ref_xof(digest,112,49,digest,112,record,112);
        record += 112;
      }
      MUST(!memcmp(digest,wire+400+112*tree,112));
      n++;
    }
    MUST(n == 5);
  }
}

/* Decode one strip independently. Check the row coefficients back on H
   so that the extension cannot hide a shift in the order of draws. */
static int ref_weights(ZCircuit *a, const uint8_t *p, int result) {
  uint32_t field[3072];
  unsigned width = result ? 155 : 156, i, n = 0, j = 2*width;
  for (i = 0; i < 12288; i += 4) {
    uint32_t x = ((uint32_t)p[i]*256+p[i+1])*256+p[i+2];
    x = x*128+p[i+3]/2;
    if (x < UINT32_C(2013265921)) field[n++] = x;
  }
  if (n < j+62+1536) return 0;
  memset(field+j+25+2,0,8*sizeof *field);
  if (memcmp(field,a->mix,width*sizeof *field) ||
      memcmp(field+width,a->gate,width*sizeof *field) ||
      memcmp(field+j,a->binary,sizeof a->binary) ||
      memcmp(field+j+25,a->initial,sizeof a->initial) ||
      memcmp(field+j+50,a->final,sizeof a->final)) return 0;
  j += 62;
  if (!result) {
    if (field[j++] != a->count || field[j++] != a->valid) return 0;
    while (j < n && !field[j]) j++;
    if (j == n || field[j++] != a->scale) return 0;
  } else if (a->gate[155] || a->mix[155] || a->count || a->valid || a->scale) return 0;
  if (n < j+1536) return 0;
  unshift(a->row);
  for (i = 0; i < 4096; i++)
    if (a->row[8*i] != (i%64 < 24 ? field[j++] : 0)) return 0;
  return 1;
}

static void put_word(uint8_t *p, uint32_t w) {
  p[0] = (uint8_t)(w>>24);
  p[1] = (uint8_t)(w>>16);
  p[2] = (uint8_t)(w>>8);
  p[3] = (uint8_t)w;
}

static void ref_lanes(const ZStatement *s, ZFirst *actual, const uint8_t *first) {
  unsigned lane, i;
  uint8_t *strip0 = actual->bytes+112;
  uint8_t *strip1 = strip0+12288;
  for (lane = 0; lane < 32; lane++) {
    const uint8_t *p = first+112+2*lane*12288;
    MUST(z_challenge(&challenge,&domain,s,actual,lane));
    MUST(ref_weights(&challenge.input,p,0));
    MUST(ref_weights(&challenge.output,p+12288,1));
  }
  /* Exact 4-byte boundary on strip 0 with one zero scale skipped, then no spill. */
  for (i = 0; i < 376; i++) put_word(strip0+4*i,2);
  put_word(strip0+4*376,0);
  put_word(strip0+4*377,6);
  for (i = 0; i < 1535; i++) put_word(strip0+4*(378+i),4);
  memset(strip0+4*1913,255,12284-4*1913);
  put_word(strip0+12284,8);
  MUST(z_challenge(&challenge,&domain,s,actual,0));
  MUST(challenge.input.scale == 3 && ref_weights(&challenge.input,strip0,0));
  memset(strip0+12284,255,4);
  put_word(strip1,8);
  MUST(!z_challenge(&challenge,&domain,s,actual,0));
  /* All-zero strip 0 cannot draw a nonzero scale. */
  memset(strip0,0,12288);
  memcpy(strip1,first+112+12288,12288);
  MUST(!z_challenge(&challenge,&domain,s,actual,0));
  /* Exact 4-byte boundary on strip 1 (1,908 output weights), then no spill. */
  memcpy(strip0,first+112,12288);
  for (i = 0; i < 1907; i++) put_word(strip1+4*i,2);
  memset(strip1+4*1907,255,12284-4*1907);
  put_word(strip1+12284,8);
  MUST(z_challenge(&challenge,&domain,s,actual,0));
  MUST(ref_weights(&challenge.output,strip1,1));
  memset(strip1+12284,255,4);
  put_word(strip1+12288,8);
  MUST(!z_challenge(&challenge,&domain,s,actual,0));
  memcpy(strip0,first+112,3*12288);
}

static void ref_transcript(const uint8_t *wire, const ZClaim *c) {
  static uint8_t first[786544], final[77824];
  static ZFirst actual_first;
  static ZFinal actual_final;
  uint8_t relation[6888];
  unsigned index[2560];
  ZStatement s;
  int joint = c->mode == Z_COMMITTED;
  MUST(z_statement(&s,&target,c) == ZK_OK);
  MUST(s.layout.roots == 400 && s.layout.reply == 57744 && s.layout.open == 2679184);
  MUST(sizeof actual_first.bytes == sizeof first && sizeof actual_final.bytes == sizeof final);
  ref_relation(relation,wire,c);
  ref_xof(first,sizeof first,50,wire,57744,relation,sizeof relation);
  ref_xof(final,sizeof final,51,first,112,wire+57744,2621440);
  z_seed(&actual_first,wire,&s);
  z_response(&actual_final,&actual_first,wire,&s.layout);
  MUST(!memcmp(first,actual_first.bytes,sizeof first));
  MUST(!memcmp(final,actual_final.bytes,sizeof final));
  MUST(z_queries(index,&actual_final,&s.layout));
  ref_paths(wire,final,joint ? 1612 : 992,index);
  if (joint) ref_lanes(&s,&actual_first,first);
  else {
    memset(actual_first.bytes+112+12288,255,12288);
    MUST(z_challenge(&challenge,&domain,&s,&actual_first,0));
    MUST(ref_weights(&challenge.input,first+112,0));
    if (c->mode == Z_PUBLIC) mask_points(index,s.layout);
  }
}

static void fixed_streams(void) {
  static ZFinal final;
  ZLayout s = z_layout(Z_PUBLIC,Z_PTZ3);
  unsigned index[2560], b;
  uint8_t fields[28] = {
    255,255,255,255, 0,0,0,1, 0,0,0,6,
    0xf0,0,0,2, 0xf0,0,0,3, 0xf0,0,0,0, 0xf0,0,0,1
  };
  Zp values[4];
  ZCoins coins;
  memset(&coins,0x5a,sizeof coins);
  z_stream(&coins,NULL,0);
  MUST(!z_sample(&coins,values,1));
  memset(&coins,0x5a,sizeof coins);
  z_stream(&coins,NULL,8);
  MUST(!z_sample(&coins,values,1));
  z_stream(&coins,fields,sizeof fields);
  MUST(z_sample(&coins,values,4) && !values[0] && values[1] == 3 &&
       values[2] == Z_P-1 && values[3] == Z_P-1);
  MUST(!z_sample(&coins,values,1));
  z_stream(&coins,fields,3);
  MUST(!z_sample(&coins,values,1));
  for (b = 0; b < 512; b++) {
    uint8_t *p = final.bytes+128*b;
    p[0] = 255;
    p[1] = 63;
    p[125] = 64+2;
    p[126] = 128+1;
    p[127] = 62;
  }
  MUST(z_queries(index,&final,&s));
  for (b = 0; b < 512; b++) {
    unsigned *p = index+5*b, base = b*64;
    MUST(p[0] == base+63 && p[1] == base && p[2] == base+2 &&
         p[3] == base+1 && p[4] == base+62);
  }
  final.bytes[65535] = 0;
  final.bytes[65536] = 62;
  MUST(!z_queries(index,&final,&s));
}
