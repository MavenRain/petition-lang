/* Private helpers for the zk4 subcommands of main.c. Only the two live
   endpoints use stdin and stdout as a binary duplex connection. */
#ifndef PETITION_ZK4_CLI_H
#define PETITION_ZK4_CLI_H

static int parse_live(int argc, char **argv, Options *opt, Diag *diag) {
  int start, count, prove;
  const char *action;
  if (argc < 7) return diag_fail(diag,"USAGE",NULL,"supply a table, zk4 action and arguments");
  opt->entry = argv[3];
  opt->args = argv+4;
  opt->arg_count = argc-4;
  action = argv[4];
  if (!strcmp(action,"offer") || !strcmp(action,"commit") || !strcmp(action,"result")) {
    if (argc != (!strcmp(action,"offer") ? 7 : 8) || strcmp(argv[argc-2],"-o"))
      return diag_fail(diag,"USAGE",NULL,"supply the expected offer and -o NEW");
    opt->out_path = argv[argc-1];
    return 1;
  }
  if (!strcmp(action,"open"))
    return argc == 7 || diag_fail(diag,"USAGE",NULL,"supply the offer and result ID");
  prove = !strcmp(action,"prove");
  if (!prove && strcmp(action,"verify"))
    return diag_fail(diag,"USAGE",NULL,"use offer, commit, result, open, prove or verify");
  start = 7+prove;
  if (argc < start+4) return diag_fail(diag,"USAGE",NULL,"supply the complete live claim and target");
  if (!strcmp(argv[start],"--public")) opt->disclosure = PUBLIC_OUTPUT;
  else if (!strcmp(argv[start],"--committed")) opt->disclosure = COMMITTED_OUTPUT;
  else if (!strcmp(argv[start],"--predicate")) opt->disclosure = PREDICATE_ONLY;
  else return diag_fail(diag,"USAGE",NULL,"use --public, --committed or --predicate");
  opt->disclosure_arg = argv[start+1];
  start += 2+(prove && opt->disclosure == COMMITTED_OUTPUT);
  count = argc-start;
  if (count < 2 || (!strcmp(argv[start],"--gguf") ?
      count < 7 || count > 3+4*(int)GGUF_ROUTES || (count-3)%4 : count != 2))
    return diag_fail(diag,"USAGE",NULL,"supply the exact live openings and target");
  opt->target_offset = start-4;
  return 1;
}

static int live_read_status(int fd, uint8_t *p, size_t n) {
  while (n) {
    ssize_t m = read(fd,p,n);
    if (m < 0) {
      if (errno == EINTR) continue;
      return -1;
    }
    if (m == 0) return 0;
    p += m;
    n -= (size_t)m;
  }
  return 1;
}

static int live_file(const char *path, void *bytes, size_t n) {
  struct stat st;
  uint8_t tail = 0;
  ssize_t m;
  int fd, status;
  if (lstat(path,&st) != 0) return -1;
  if (!S_ISREG(st.st_mode)) return 0;
  fd = open(path,O_RDONLY|O_NONBLOCK|O_NOFOLLOW|O_NOCTTY);
  if (fd < 0) return errno == ELOOP ? 0 : -1;
  if (fstat(fd,&st) != 0) {
    close(fd);
    return -1;
  }
  if (!S_ISREG(st.st_mode) || st.st_size != (off_t)n) {
    close(fd);
    return 0;
  }
  status = live_read_status(fd,(uint8_t *)bytes,n);
  if (status == 1) {
    do { m = read(fd,&tail,1); } while (m < 0 && errno == EINTR);
    zk_forget(&tail,sizeof tail);
    status = m == 0 ? 1 : m > 0 ? 0 : -1;
  }
  if (close(fd) != 0 && status == 1) status = -1;
  if (status != 1) zk_forget(bytes,n);
  return status;
}

static int live_id(const char *s, uint8_t *id) {
  return strlen(s) == 2*ZK4_ID && lookup_hex((const uint8_t *)s,2*ZK4_ID,id,ZK4_ID);
}

static int live_receive(void *context, uint8_t *p, size_t n) {
  (void)context;
  return live_read_status(STDIN_FILENO,p,n) == 1;
}

static int live_send(void *context, const uint8_t *p, size_t n) {
  (void)context;
  while (n) {
    ssize_t m = write(STDOUT_FILENO,p,n);
    if (m < 0 && errno == EINTR) continue;
    if (m <= 0) return 0;
    p += m;
    n -= (size_t)m;
  }
  return 1;
}

static int live_private(const Options *opt, Arena *arena, const DeclList *ds,
                        const Machine *m, Diag *diag) {
  const char *action = opt->args[0];
  Zk4Offer offer;
  Zk4Opening input;
  Zk4OutputOpening result;
  Zk4InputId in_id;
  Zk4OutputId out_id;
  StarkTarget pair;
  ZkError e;
  int rc, status = source_stark(arena,ds,m,opt->entry,NULL,&pair,diag);
  if (status) return status;
  if (!strcmp(action,"offer")) {
    e = zk4_offer(&pair.program,&offer);
    if (e != ZK_OK) return zk_error(opt,diag,e);
    return publish(opt->out_path,(const uint8_t *)&offer,sizeof offer,diag) ? 0 : 2;
  }
  rc = live_file(opt->args[1],&offer,sizeof offer);
  if (rc < 0) {
    diag_fail(diag,"IO",opt->entry,"cannot read the offer file");
    return 2;
  }
  if (!rc) return zk_error(opt,diag,ZK_OFFER);
  signal(SIGPIPE,SIG_IGN);
  if (!strcmp(action,"open")) {
    LookupOutput value;
    e = ZK_OPENING;
    if (live_id(opt->args[2],out_id.bytes) && private_bytes(result.bytes,sizeof result.bytes))
      e = zk4_open_output(&pair.program,&offer,&out_id,&result,&value);
    zk_forget(&result,sizeof result);
    if (e != ZK_OK) return zk_error(opt,diag,e);
    setvbuf(stdout,NULL,_IONBF,0);
    status = hex_output(value.bytes,value.length,diag);
    zk_forget(&value,sizeof value);
    return status;
  }
  e = ZK_INPUT;
  if (!strcmp(action,"commit")) {
    char text[7];
    unsigned token;
    size_t n;
    setvbuf(stdin,NULL,_IONBF,0);
    n = fread(text,1,sizeof text,stdin);
    if (!ferror(stdin) && n < sizeof text && !memchr(text,0,n)) {
      if (n && text[n-1] == '\n') n--;
      text[n] = 0;
      if (decimal_token(text,&token)) e = zk4_commit(&pair.program,&offer,token,&input,&in_id);
    }
    zk_forget(text,sizeof text);
    zk_forget(&token,sizeof token);
    status = e == ZK_OK && publish(opt->out_path,input.bytes,sizeof input.bytes,diag);
  } else {
    if (private_bytes(input.bytes,sizeof input.bytes))
      e = zk4_commit_output(&pair.program,&offer,&input,&result,&out_id);
    status = e == ZK_OK && publish(opt->out_path,result.bytes,sizeof result.bytes,diag);
  }
  zk_forget(&input,sizeof input);
  zk_forget(&result,sizeof result);
  if (e != ZK_OK) return zk_error(opt,diag,e);
  if (!status) return 2;
  status = hex_output(!strcmp(action,"commit") ? in_id.bytes : out_id.bytes,ZK4_ID,diag);
  if (status) unlink(opt->out_path);
  return status;
}

static int live_exchange(const Options *opt, const ForwardTarget *target, Diag *diag) {
  Zk4Channel c = {NULL,live_send,live_receive};
  Zk4Offer offer;
  Zk4Claim claim = {0};
  ZkError e;
  const char *arg = opt->disclosure_arg;
  int rc, prove = !strcmp(opt->args[0],"prove");
  rc = live_file(opt->args[1],&offer,sizeof offer);
  if (rc < 0) {
    diag_fail(diag,"IO",opt->entry,"cannot read the offer file");
    return 2;
  }
  if (!rc) return zk_error(opt,diag,ZK_OFFER);
  if (!live_id(opt->args[2],claim.input.bytes)) return zk_error(opt,diag,ZK_INPUT);
  switch (opt->disclosure) {
    case PUBLIC_OUTPUT: {
      size_t n = strlen(arg);
      claim.mode = ZK4_PUBLIC;
      if (!lookup_hex((const uint8_t *)arg,n,claim.as.output.bytes,LOOKUP_BOUND))
        return zk_error(opt,diag,ZK_OUTPUT);
      claim.as.output.length = (uint8_t)(n/2);
      break;
    }
    case COMMITTED_OUTPUT:
      claim.mode = ZK4_COMMITTED;
      if (!live_id(arg,claim.as.commitment.bytes)) return zk_error(opt,diag,ZK_OPENING);
      break;
    case PREDICATE_ONLY:
      claim.mode = ZK4_PREDICATE;
      e = zk_parse_predicate(arg,&claim.as.predicate);
      if (e != ZK_OK) return zk_error(opt,diag,e);
      break;
  }
  if (isatty(STDIN_FILENO) || isatty(STDOUT_FILENO)) return zk_error(opt,diag,ZK_CHANNEL);
  signal(SIGPIPE,SIG_IGN);
  if (prove) {
    Zk4Opening input;
    Zk4OutputOpening result;
    int hidden = claim.mode == ZK4_COMMITTED;
    int in_rc = live_file(opt->args[3],&input,sizeof input);
    int res_rc = 1;
    if (in_rc == 1 && hidden) res_rc = live_file(opt->args[6],&result,sizeof result);
    if (in_rc != 1 || res_rc != 1) {
      zk_forget(&input,sizeof input);
      zk_forget(&result,sizeof result);
      if (in_rc < 0) {
        diag_fail(diag,"IO",opt->entry,"cannot read the private input opening");
        return 2;
      }
      if (!in_rc) return zk_error(opt,diag,ZK_INPUT);
      if (res_rc < 0) {
        diag_fail(diag,"IO",opt->entry,"cannot read the private result opening");
        return 2;
      }
      return zk_error(opt,diag,ZK_OPENING);
    }
    e = zk4_prove(target,&offer,&claim,&input,hidden ? &result : NULL,&c);
    zk_forget(&input,sizeof input);
    zk_forget(&result,sizeof result);
  } else {
    e = zk4_verify(target,&offer,&claim,&c);
    if (e == ZK_OK && fprintf(stderr,"ok\n") < 0) e = ZK_CHANNEL;
  }
  return e == ZK_OK ? 0 : zk_error(opt,diag,e);
}
#endif
