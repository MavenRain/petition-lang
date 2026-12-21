/* Connect two ordinary langc commands with a local socket. Each process
   receives only the descriptors it needs for the live protocol. */
static void wait_child(pid_t pid, int *status, const char *what) {
  pid_t got;
  do { got = waitpid(pid,status,0); } while (got < 0 && errno == EINTR);
  need(got == pid,what);
}

static pid_t live_child(char **args, int fd, int other, FILE *log) {
  posix_spawn_file_actions_t act;
  pid_t pid;
  need(!posix_spawn_file_actions_init(&act),"live actions");
  need(!posix_spawn_file_actions_adddup2(&act,fd,0) &&
       !posix_spawn_file_actions_adddup2(&act,fd,1) &&
       !(log ? posix_spawn_file_actions_adddup2(&act,fileno(log),2)
             : posix_spawn_file_actions_addopen(&act,2,"/dev/null",O_RDONLY,0)) &&
       !posix_spawn_file_actions_addclose(&act,fd) &&
       (other < 0 || !posix_spawn_file_actions_addclose(&act,other)),"live descriptors");
  need(!posix_spawn(&pid,args[0],&act,NULL,args,environ),"live spawn");
  posix_spawn_file_actions_destroy(&act);
  cases++;
  return pid;
}

static void live_pair(char **prove, char **check, const char *refusal) {
  int sockets[2], p, v;
  pid_t prover, verifier;
  FILE *p_log = tmpfile(), *v_log = tmpfile();
  size_t n, m;
  need(p_log && v_log && !socketpair(AF_UNIX,SOCK_STREAM,0,sockets),"live connection");
  prover = live_child(prove,sockets[0],sockets[1],p_log);
  verifier = live_child(check,sockets[1],sockets[0],v_log);
  close(sockets[0]);
  close(sockets[1]);
  wait_child(prover,&p,"live prover");
  wait_child(verifier,&v,"live verifier");
  need(WIFEXITED(p) && WIFEXITED(v),"live endpoints");
  n = read_all(p_log,out);
  m = read_all(v_log,err);
  if (!refusal)
    verify(!WEXITSTATUS(p) && !WEXITSTATUS(v) && !n && m == 3 && !strcmp(err,"ok\n"),
           prove[2],"live","two exits and verifier acceptance");
  else
    verify(WEXITSTATUS(p) == 2 && WEXITSTATUS(v) == 1 &&
           strstr(out,"ZK_CHANNEL:") && strstr(err,refusal),prove[2],"live",refusal);
}

static void live_verify_bad_stderr(char **prove, char **check) {
  int sockets[2], p, v;
  pid_t prover, verifier;
  FILE *p_log = tmpfile();
  size_t n;
  need(p_log && !socketpair(AF_UNIX,SOCK_STREAM,0,sockets),"bad stderr socket");
  prover = live_child(prove,sockets[0],sockets[1],p_log);
  verifier = live_child(check,sockets[1],sockets[0],NULL);
  close(sockets[0]);
  close(sockets[1]);
  wait_child(prover,&p,"bad stderr prover");
  wait_child(verifier,&v,"bad stderr verifier");
  need(WIFEXITED(p) && WIFEXITED(v),"bad stderr endpoints");
  n = read_all(p_log,out);
  err[0] = 0;
  verify(!WEXITSTATUS(p) && WEXITSTATUS(v) == 2 && !n,
         prove[2],"verify unwritable stderr","prover 0 and verifier 2");
}

/* Capture a valid 752-byte Z4Header from prove, deliver it to reader,
   then close the peer socket before reader finishes sending key_bytes.
   Reader must exit cleanly with status 1 and ZK_CHANNEL, not SIGPIPE. */
static void live_drop_after_header(char **prove, char **reader) {
  int sockets[2], p, v;
  pid_t prover, verifier;
  FILE *p_log = tmpfile(), *v_log = tmpfile();
  uint8_t header[752];
  size_t got = 0, sent = 0;
  void (*prev_pipe)(int);
  need(p_log && v_log && !socketpair(AF_UNIX,SOCK_STREAM,0,sockets),"drop header prover");
  prover = live_child(prove,sockets[0],sockets[1],p_log);
  close(sockets[0]);
  while (got < sizeof header) {
    ssize_t m = read(sockets[1],header+got,sizeof header-got);
    if (m < 0 && errno == EINTR) continue;
    need(m > 0,"capture live header");
    got += (size_t)m;
  }
  close(sockets[1]);
  wait_child(prover,&p,"drop header prover wait");
  need(WIFEXITED(p),"drop header prover exit");
  read_all(p_log,out);
  verify(WEXITSTATUS(p) == 2 && strstr(out,"ZK_CHANNEL:") != NULL,
         prove[2],"drop-header prover","ZK_CHANNEL:");
  need(!socketpair(AF_UNIX,SOCK_STREAM,0,sockets),"drop header verifier");
  prev_pipe = signal(SIGPIPE,SIG_IGN);
  need(prev_pipe != SIG_ERR,"ignore SIGPIPE during header write");
  while (sent < sizeof header) {
    ssize_t m = write(sockets[1],header+sent,sizeof header-sent);
    if (m < 0 && errno == EINTR) continue;
    need(m > 0,"send live header");
    sent += (size_t)m;
  }
  need(signal(SIGPIPE,prev_pipe) != SIG_ERR,"restore SIGPIPE");
  close(sockets[1]);
  verifier = live_child(reader,sockets[0],-1,v_log);
  close(sockets[0]);
  wait_child(verifier,&v,"drop header verifier wait");
  read_all(v_log,err);
  out[0] = 0;
  verify(WIFEXITED(v) && WEXITSTATUS(v) == 1 && !strcmp(err,"ZK_CHANNEL\n"),
         reader[0],"drop-after-header","exit 1 with ZK_CHANNEL");
}

static void open_pty(int *master_out, int *slave_out) {
  int master = posix_openpt(O_RDWR|O_NOCTTY);
  int slave;
  char *name;
  struct termios t;
  need(master >= 0 && !grantpt(master) && !unlockpt(master),"open pty master");
  name = ptsname(master);
  need(name != NULL,"pty slave name");
  slave = open(name,O_RDWR|O_NOCTTY);
  need(slave >= 0 && !tcgetattr(slave,&t),"open pty slave");
  t.c_iflag &= ~(tcflag_t)(ICRNL|INLCR|IGNCR|IXON|IXOFF|ISTRIP);
  t.c_oflag &= ~(tcflag_t)OPOST;
  t.c_lflag &= ~(tcflag_t)(ICANON|ECHO|ECHONL|ISIG|IEXTEN);
  t.c_cc[VMIN] = 1;
  t.c_cc[VTIME] = 0;
  need(!tcsetattr(slave,TCSANOW,&t),"raw pty");
  *master_out = master;
  *slave_out = slave;
}

/* Attach a raw PTY to stdin (tty_fd == 0) or stdout (tty_fd == 1) and
   verify live_exchange refuses terminal I/O with exit 2 and ZK_CHANNEL:. */
static void live_tty_refusal(char **args, const char *stdin_path, int tty_fd,
                             const uint8_t *preload, size_t preload_size) {
  int master, slave, status;
  posix_spawn_file_actions_t act;
  pid_t child;
  FILE *e_log = tmpfile(), *o_log = tty_fd == 0 ? tmpfile() : NULL;
  size_t sent = 0;
  open_pty(&master,&slave);
  need(e_log && (tty_fd != 0 || o_log) && !posix_spawn_file_actions_init(&act),"tty actions");
  while (sent < preload_size) {
    ssize_t m = write(master,preload+sent,preload_size-sent);
    if (m < 0 && errno == EINTR) continue;
    need(m > 0,"preload pty");
    sent += (size_t)m;
  }
  if (tty_fd == 0) {
    need(!posix_spawn_file_actions_adddup2(&act,slave,0) &&
         !posix_spawn_file_actions_adddup2(&act,fileno(o_log),1),"tty stdin actions");
  } else {
    need(!posix_spawn_file_actions_addopen(&act,0,stdin_path,O_RDONLY,0) &&
         !posix_spawn_file_actions_adddup2(&act,slave,1),"tty stdout actions");
  }
  need(!posix_spawn_file_actions_adddup2(&act,fileno(e_log),2) &&
       !posix_spawn_file_actions_addclose(&act,master) &&
       (slave == tty_fd || !posix_spawn_file_actions_addclose(&act,slave)),"tty close actions");
  need(!posix_spawn(&child,args[0],&act,NULL,args,environ),"tty spawn");
  posix_spawn_file_actions_destroy(&act);
  close(slave);
  wait_child(child,&status,"tty wait");
  need(WIFEXITED(status),"tty exit");
  if (tty_fd == 0) {
    output_size = read_all(o_log,out);
  } else {
    uint8_t sink[64];
    int flags = fcntl(master,F_GETFL,0);
    ssize_t got;
    need(flags >= 0 && fcntl(master,F_SETFL,flags|O_NONBLOCK) == 0,"pty nonblock");
    do { got = read(master,sink,sizeof sink); } while (got < 0 && errno == EINTR);
    output_size = got > 0 ? (size_t)got : 0;
    out[0] = 0;
  }
  close(master);
  read_all(e_log,err);
  cases++;
  verify(WEXITSTATUS(status) == 2 && !output_size && strstr(err,"ZK_CHANNEL:") != NULL,
         args[2],tty_fd ? "stdout tty" : "stdin tty","ZK_CHANNEL:");
}

/* A FIFO must be rejected before open() so a waiting writer is never unblocked. */
static void live_fifo_no_open(char **commit_fifo, const char *fifo,
                              const char *source, const char *absent) {
  int ready[2], report[2], rfd, wstatus, pr, unblocked = 0;
  pid_t writer;
  struct pollfd pfd;
  char ch = 0;
  ssize_t n;
  need(!mkfifo(fifo,0600),"create fifo");
  need(!pipe(ready) && !pipe(report),"fifo sync pipes");
  fflush(NULL);
  writer = fork();
  need(writer >= 0,"fork fifo writer");
  if (!writer) {
    int fd;
    char r = 'r', mark;
    ssize_t w;
    signal(SIGPIPE,SIG_IGN);
    close(ready[0]);
    close(report[0]);
    w = write(ready[1],&r,1);
    close(ready[1]);
    if (w != 1) _exit(2);
    fd = open(fifo,O_WRONLY);
    mark = fd >= 0 ? '1' : '0';
    if (fd >= 0) {
      char byte = 'x';
      w = write(fd,&byte,1);
      (void)w;
      close(fd);
    }
    w = write(report[1],&mark,1);
    (void)w;
    close(report[1]);
    _exit(0);
  }
  close(ready[1]);
  close(report[1]);
  do { n = read(ready[0],&ch,1); } while (n < 0 && errno == EINTR);
  close(ready[0]);
  need(n == 1 && ch == 'r',"fifo writer ready");
  pfd.fd = report[0];
  pfd.events = POLLIN;
  pfd.revents = 0;
  do { pr = poll(&pfd,1,50); } while (pr < 0 && errno == EINTR);
  private_refusal(commit_fifo,source,1,"ZK_OFFER:");
  verify(access(absent,F_OK) != 0 && errno == ENOENT,fifo,"commit","no output created");
  pfd.revents = 0;
  do { pr = poll(&pfd,1,100); } while (pr < 0 && errno == EINTR);
  if (pr > 0) {
    do { n = read(report[0],&ch,1); } while (n < 0 && errno == EINTR);
    unblocked = 1;
  }
  out[0] = 0;
  err[0] = 0;
  verify(!unblocked,fifo,"commit","fifo writer remains blocked");
  rfd = open(fifo,O_RDONLY|O_NONBLOCK);
  need(rfd >= 0,"open fifo read end for cleanup");
  wait_child(writer,&wstatus,"reap fifo writer");
  need(WIFEXITED(wstatus) && !WEXITSTATUS(wstatus),"fifo writer exit");
  close(rfd);
  close(report[0]);
  need(!unlink(fifo),"remove fifo");
}

static void make_upper(char *dst_id, const char *src_id) {
  size_t i, n = strlen(src_id);
  int changed = 0;
  memcpy(dst_id,src_id,n+1);
  for (i = 0; i < n; i++) {
    if (dst_id[i] >= 'a' && dst_id[i] <= 'f') {
      dst_id[i] = (char)(dst_id[i]-32);
      changed = 1;
      break;
    }
  }
  if (!changed && n) dst_id[0] = 'A';
}

static void live_id_file(char **args, char *input, char *id, char *path, off_t bytes) {
  struct stat st;
  need(!run_input(args,input) && !*err && output_size == 449 &&
       out[448] == '\n' && strspn(out,"0123456789abcdef") == 448,"live ID");
  memcpy(id,out,448);
  id[448] = 0;
  need(!stat(path,&st) && ((unsigned)st.st_mode&0777u) == 0600u && st.st_size == bytes,
       "live opening");
}

static void zk4_usage_cases(char *file, char *table, char *offer, char *id,
                            char *input, char *hidden, char *result, char *base,
                            char *image, char *cert, char *absent) {
  char *short_cmd[] = {CLI,"zk4",file,table,"offer","-o",NULL};
  char *offer_extra[] = {CLI,"zk4",file,table,"offer",offer,"-o",absent,NULL};
  char *offer_flag[] = {CLI,"zk4",file,table,"offer","-x",absent,NULL};
  char *offer_misplaced[] = {CLI,"zk4",file,table,"offer","-o",absent,"extra",NULL};
  char *commit_no_flag[] = {CLI,"zk4",file,table,"commit",offer,absent,NULL};
  char *commit_bad_flag[] = {CLI,"zk4",file,table,"commit",offer,"-x",absent,NULL};
  char *commit_misplaced[] = {CLI,"zk4",file,table,"commit","-o",absent,offer,NULL};
  char *result_no_flag[] = {CLI,"zk4",file,table,"result",offer,absent,NULL};
  char *result_bad_flag[] = {CLI,"zk4",file,table,"result",offer,"-x",absent,NULL};
  char *open_extra[] = {CLI,"zk4",file,table,"open",offer,hidden,result,NULL};
  char *bad_action[] = {CLI,"zk4",file,table,"bogus",offer,id,NULL};
  char *prove_short[] = {CLI,"zk4",file,table,"prove",offer,id,input,"--public","00ff",src,NULL};
  char *verify_short[] = {CLI,"zk4",file,table,"verify",offer,id,"--public","00ff",src,NULL};
  char *prove_no_res[] = {CLI,"zk4",file,table,"prove",offer,id,input,"--committed",hidden,
                          src,cert,NULL};
  char *verify_extra_res[] = {CLI,"zk4",file,table,"verify",offer,id,"--committed",hidden,
                              result,src,cert,NULL};
  char *prove_extra[] = {CLI,"zk4",file,table,"prove",offer,id,input,"--public","00ff",
                         src,cert,"extra",NULL};
  char *verify_extra[] = {CLI,"zk4",file,table,"verify",offer,id,"--public","00ff",
                          src,cert,"extra",NULL};
  char *gguf_short[] = {CLI,"zk4",file,table,"verify",offer,id,"--predicate","nonempty",
                        "--gguf",base,image,"255",table,src,NULL};
  char *gguf_mod[] = {CLI,"zk4",file,table,"verify",offer,id,"--predicate","nonempty",
                      "--gguf",base,image,"255",table,src,cert,"extra",NULL};
  char *gguf_many[] = {CLI,"zk4",file,table,"verify",offer,id,"--predicate","nonempty",
                       "--gguf",base,image,"1",table,src,cert,"2",table,src,cert,
                       "3",table,src,cert,"4",table,src,cert,"5",table,src,cert,NULL};
  private_refusal(short_cmd,NULL,2,"USAGE:");
  private_refusal(offer_extra,NULL,2,"USAGE:");
  private_refusal(offer_flag,NULL,2,"USAGE:");
  private_refusal(offer_misplaced,NULL,2,"USAGE:");
  private_refusal(commit_no_flag,NULL,2,"USAGE:");
  private_refusal(commit_bad_flag,NULL,2,"USAGE:");
  private_refusal(commit_misplaced,NULL,2,"USAGE:");
  private_refusal(result_no_flag,NULL,2,"USAGE:");
  private_refusal(result_bad_flag,NULL,2,"USAGE:");
  private_refusal(open_extra,NULL,2,"USAGE:");
  private_refusal(bad_action,NULL,2,"USAGE:");
  private_refusal(prove_short,NULL,2,"USAGE:");
  private_refusal(verify_short,NULL,2,"USAGE:");
  private_refusal(prove_no_res,NULL,2,"USAGE:");
  private_refusal(verify_extra_res,NULL,2,"USAGE:");
  private_refusal(prove_extra,NULL,2,"USAGE:");
  private_refusal(verify_extra,NULL,2,"USAGE:");
  private_refusal(gguf_short,NULL,2,"USAGE:");
  private_refusal(gguf_mod,NULL,2,"USAGE:");
  private_refusal(gguf_many,NULL,2,"USAGE:");
  verify(access(absent,F_OK) != 0 && errno == ENOENT,file,"usage","no output created");
}

static void zk4_file_cases(char *file, char *table, char *source, char *offer,
                           char *id, char *input, char *hidden, char *result,
                           char *cert, char *absent, const char *saved_offer,
                           const uint8_t *saved_input) {
  char missing[128], unreadable[128], fifo[128], offer_link[128], result_link[128];
  char *commit_cmd[] = {CLI,"zk4",file,table,"commit",missing,"-o",absent,NULL};
  char *result_cmd[] = {CLI,"zk4",file,table,"result",missing,"-o",absent,NULL};
  char *open_cmd[] = {CLI,"zk4",file,table,"open",missing,hidden,NULL};
  char *prove_cmd[] = {CLI,"zk4",file,table,"prove",offer,id,input,"--public","00ff",
                       src,cert,NULL};
  char *verify_cmd[] = {CLI,"zk4",file,table,"verify",offer,id,"--public","00ff",
                        src,cert,NULL};
  char *prove_id_cmd[] = {CLI,"zk4",file,table,"prove",offer,id,input,"--committed",
                          hidden,result,src,cert,NULL};
  snprintf(missing,sizeof missing,"%s/missing",tmp);
  snprintf(unreadable,sizeof unreadable,"%s/unreadable",tmp);
  snprintf(fifo,sizeof fifo,"%s/offer.fifo",tmp);
  snprintf(offer_link,sizeof offer_link,"%s/offer-link",tmp);
  snprintf(result_link,sizeof result_link,"%s/result-link",tmp);

  /* Missing files (ENOENT) must exit 2 with IO: and create no output. */
  private_refusal(commit_cmd,source,2,"IO:");
  verify(access(absent,F_OK) != 0 && errno == ENOENT,missing,"commit","no output created");
  private_refusal(result_cmd,input,2,"IO:");
  verify(access(absent,F_OK) != 0 && errno == ENOENT,missing,"result","no output created");
  private_refusal(open_cmd,result,2,"IO:");
  prove_cmd[5] = missing;
  private_refusal(prove_cmd,source,2,"IO:");
  prove_cmd[5] = offer;
  verify_cmd[5] = missing;
  private_refusal(verify_cmd,source,2,"IO:");
  verify_cmd[5] = offer;
  prove_cmd[7] = missing;
  private_refusal(prove_cmd,source,2,"IO:");
  prove_cmd[7] = input;
  prove_id_cmd[10] = missing;
  private_refusal(prove_id_cmd,source,2,"IO:");
  prove_id_cmd[10] = result;

  /* Unreadable files (EACCES) must exit 2 with IO: when not running as root. */
  if (geteuid() != 0) {
    binary_file(unreadable,saved_offer,14440);
    need(!chmod(unreadable,0),"chmod offer unreadable");
    commit_cmd[5] = unreadable;
    private_refusal(commit_cmd,source,2,"IO:");
    verify(access(absent,F_OK) != 0 && errno == ENOENT,unreadable,"commit","no output created");
    verify_cmd[5] = unreadable;
    private_refusal(verify_cmd,source,2,"IO:");
    verify_cmd[5] = offer;
    need(!chmod(unreadable,0600) && !unlink(unreadable),"remove unreadable offer");
    binary_file(unreadable,saved_input,82);
    need(!chmod(unreadable,0),"chmod input unreadable");
    prove_cmd[7] = unreadable;
    private_refusal(prove_cmd,source,2,"IO:");
    prove_cmd[7] = input;
    need(!chmod(unreadable,0600) && !unlink(unreadable),"remove unreadable input");
  }

  /* Non-regular paths: FIFO must be rejected before open(); devices and dirs exit 1. */
  commit_cmd[5] = fifo;
  live_fifo_no_open(commit_cmd,fifo,source,absent);
  prove_cmd[7] = "/dev/null";
  private_refusal(prove_cmd,source,1,"ZK_INPUT:");
  prove_cmd[7] = tmp;
  private_refusal(prove_cmd,source,1,"ZK_INPUT:");
  prove_cmd[7] = input;

  /* Symlinked OFFER and PRIVATE_RESULT, plus bad regular OFFER in live_private. */
  need(!symlink("offer",offer_link) && !symlink("result",result_link),"offer/result symlinks");
  commit_cmd[5] = offer_link;
  private_refusal(commit_cmd,source,1,"ZK_OFFER:");
  verify(access(absent,F_OK) != 0 && errno == ENOENT,offer_link,"commit","no output created");
  result_cmd[5] = offer_link;
  private_refusal(result_cmd,input,1,"ZK_OFFER:");
  verify(access(absent,F_OK) != 0 && errno == ENOENT,offer_link,"result","no output created");
  open_cmd[5] = offer_link;
  private_refusal(open_cmd,result,1,"ZK_OFFER:");
  prove_cmd[5] = offer_link;
  private_refusal(prove_cmd,source,1,"ZK_OFFER:");
  prove_cmd[5] = offer;
  verify_cmd[5] = offer_link;
  private_refusal(verify_cmd,source,1,"ZK_OFFER:");
  verify_cmd[5] = offer;
  prove_id_cmd[10] = result_link;
  private_refusal(prove_id_cmd,source,1,"ZK_OPENING:");
  prove_id_cmd[10] = result;
  commit_cmd[5] = source;
  private_refusal(commit_cmd,source,1,"ZK_OFFER:");
  result_cmd[5] = source;
  private_refusal(result_cmd,input,1,"ZK_OFFER:");
  open_cmd[5] = source;
  private_refusal(open_cmd,result,1,"ZK_OFFER:");
  need(!unlink(offer_link) && !unlink(result_link),"remove offer/result symlinks");
}

static void zk4_input_cases(char *file, char *table, char *source, char *offer,
                            char *id, char *input, char *hidden, char *result,
                            char *cert, char *absent, const uint8_t *saved_input,
                            const uint8_t *saved_result) {
  static const uint8_t dummy_hdr[752] = {0};
  char scratch[128], dummy[128], empty_in[128], empty_res[128];
  char upper_id[449], upper_hidden[449], long_id[451], over_hex[129];
  char empty_id[449], empty_hidden[449];
  uint8_t flipped[144];
  char *seal_absent[] = {CLI,"zk4",file,table,"result",offer,"-o",absent,NULL};
  char *open_cmd[] = {CLI,"zk4",file,table,"open",offer,hidden,NULL};
  char *empty_commit[] = {CLI,"zk4",file,table,"commit",offer,"-o",empty_in,NULL};
  char *empty_seal[] = {CLI,"zk4",file,table,"result",offer,"-o",empty_res,NULL};
  char *open_empty[] = {CLI,"zk4",file,table,"open",offer,empty_hidden,NULL};
  char *prove_cmd[] = {CLI,"zk4",file,table,"prove",offer,id,input,"--public","00ff",
                       src,cert,NULL};
  char *verify_cmd[] = {CLI,"zk4",file,table,"verify",offer,id,"--public","00ff",
                        src,cert,NULL};
  char *prove_id_cmd[] = {CLI,"zk4",file,table,"prove",offer,id,input,"--committed",
                          hidden,result,src,cert,NULL};
  char *verify_id_cmd[] = {CLI,"zk4",file,table,"verify",offer,id,"--committed",
                           hidden,src,cert,NULL};
  char *prove_pred[] = {CLI,"zk4",file,table,"prove",offer,id,input,"--predicate",
                        "nonempty",src,cert,NULL};
  char *verify_pred[] = {CLI,"zk4",file,table,"verify",offer,id,"--predicate",
                         "nonempty",src,cert,NULL};
  snprintf(scratch,sizeof scratch,"%s/scratch",tmp);
  snprintf(dummy,sizeof dummy,"%s/dummy",tmp);
  snprintf(empty_in,sizeof empty_in,"%s/empty-in",tmp);
  snprintf(empty_res,sizeof empty_res,"%s/empty-res",tmp);
  make_upper(upper_id,id);
  make_upper(upper_hidden,hidden);
  memset(long_id,'0',450);
  long_id[450] = 0;
  memset(over_hex,'0',128);
  over_hex[128] = 0;

  /* Wrong-size openings on result must exit 1 ZK_INPUT: and create no file. */
  binary_file(scratch,saved_input,81);
  private_refusal(seal_absent,scratch,1,"ZK_INPUT:");
  binary_file(scratch,saved_input,83);
  private_refusal(seal_absent,scratch,1,"ZK_INPUT:");
  verify(access(absent,F_OK) != 0 && errno == ENOENT,file,"result size","no file created");

  /* open negative cases and broken stdout refusal. */
  sealed_refusal(open_cmd,result,2,"IO: -: cannot write stdout");
  open_cmd[6] = id;
  private_refusal(open_cmd,result,1,"ZK_OPENING:");
  open_cmd[6] = "00";
  private_refusal(open_cmd,result,1,"ZK_OPENING:");
  open_cmd[6] = long_id;
  private_refusal(open_cmd,result,1,"ZK_OPENING:");
  open_cmd[6] = upper_hidden;
  private_refusal(open_cmd,result,1,"ZK_OPENING:");
  open_cmd[6] = hidden;
  binary_file(scratch,saved_result,143);
  private_refusal(open_cmd,scratch,1,"ZK_OPENING:");
  binary_file(scratch,saved_result,145);
  private_refusal(open_cmd,scratch,1,"ZK_OPENING:");
  memcpy(flipped,saved_result,144);
  flipped[100] ^= 1;
  binary_file(scratch,flipped,144);
  private_refusal(open_cmd,scratch,1,"ZK_OPENING:");

  /* Empty-result row 513 in examples/private.lang. */
  binary_file(scratch,"513\n",4);
  live_id_file(empty_commit,scratch,empty_id,empty_in,82);
  live_id_file(empty_seal,empty_in,empty_hidden,empty_res,144);
  verify(!run_input(open_empty,empty_res) && !*err && output_size == 1 && !strcmp(out,"\n"),
         file,"live open empty","empty output");
  need(!unlink(empty_in) && !unlink(empty_res) && !unlink(scratch),"remove empty row files");

  /* live_exchange ID, hex, and predicate parse refusals on prove and verify. */
  prove_cmd[6] = upper_id;
  private_refusal(prove_cmd,source,1,"ZK_INPUT:");
  prove_cmd[6] = "00";
  private_refusal(prove_cmd,source,1,"ZK_INPUT:");
  prove_cmd[6] = long_id;
  private_refusal(prove_cmd,source,1,"ZK_INPUT:");
  prove_cmd[6] = id;
  verify_cmd[6] = upper_id;
  private_refusal(verify_cmd,source,1,"ZK_INPUT:");
  verify_cmd[6] = "00";
  private_refusal(verify_cmd,source,1,"ZK_INPUT:");
  verify_cmd[6] = long_id;
  private_refusal(verify_cmd,source,1,"ZK_INPUT:");
  verify_cmd[6] = id;

  prove_cmd[9] = "00FF";
  private_refusal(prove_cmd,source,1,"ZK_OUTPUT:");
  prove_cmd[9] = "00f";
  private_refusal(prove_cmd,source,1,"ZK_OUTPUT:");
  prove_cmd[9] = over_hex;
  private_refusal(prove_cmd,source,1,"ZK_OUTPUT:");
  prove_cmd[9] = "00ff";
  verify_cmd[8] = "00FF";
  private_refusal(verify_cmd,source,1,"ZK_OUTPUT:");
  verify_cmd[8] = "00f";
  private_refusal(verify_cmd,source,1,"ZK_OUTPUT:");
  verify_cmd[8] = over_hex;
  private_refusal(verify_cmd,source,1,"ZK_OUTPUT:");
  verify_cmd[8] = "00ff";

  prove_id_cmd[9] = upper_hidden;
  private_refusal(prove_id_cmd,source,1,"ZK_OPENING:");
  prove_id_cmd[9] = "00";
  private_refusal(prove_id_cmd,source,1,"ZK_OPENING:");
  prove_id_cmd[9] = long_id;
  private_refusal(prove_id_cmd,source,1,"ZK_OPENING:");
  prove_id_cmd[9] = hidden;
  verify_id_cmd[8] = upper_hidden;
  private_refusal(verify_id_cmd,source,1,"ZK_OPENING:");
  verify_id_cmd[8] = "00";
  private_refusal(verify_id_cmd,source,1,"ZK_OPENING:");
  verify_id_cmd[8] = long_id;
  private_refusal(verify_id_cmd,source,1,"ZK_OPENING:");
  verify_id_cmd[8] = hidden;

  prove_pred[9] = "contains=";
  private_refusal(prove_pred,source,1,"ZK_PREDICATE:");
  prove_pred[9] = "bogus";
  private_refusal(prove_pred,source,1,"ZK_PREDICATE:");
  prove_pred[9] = "nonempty";
  verify_pred[8] = "contains=";
  private_refusal(verify_pred,source,1,"ZK_PREDICATE:");
  verify_pred[8] = "bogus";
  private_refusal(verify_pred,source,1,"ZK_PREDICATE:");
  verify_pred[8] = "nonempty";

  /* PTY isatty(STDIN_FILENO) and isatty(STDOUT_FILENO) guards on prove and verify. */
  binary_file(dummy,dummy_hdr,sizeof dummy_hdr);
  prove_cmd[7] = source;
  live_tty_refusal(prove_cmd,NULL,0,NULL,0);
  live_tty_refusal(prove_cmd,source,1,NULL,0);
  prove_cmd[7] = input;
  live_tty_refusal(verify_cmd,NULL,0,dummy_hdr,sizeof dummy_hdr);
  live_tty_refusal(verify_cmd,dummy,1,NULL,0);
  need(!unlink(dummy),"remove pty dummy");
}

/* Verifier-only build/zk4-reader coverage: peer-disconnect SIGPIPE guard,
   negative claims/targets, and --committed, --predicate, --gguf, --open modes. */
static void zk4_reader_cases(char *file, char *table, char *offer, char *id,
                             char *other, char *input, char *hidden, char *result,
                             char *base, char *image, char *cert,
                             const char *saved_offer) {
  char bad_offer[128], bad_cert[128];
  char *prove[] = {CLI,"zk4",file,table,"prove",offer,id,input,"--public","00ff",
                   src,cert,NULL};
  char *prove_id[] = {CLI,"zk4",file,table,"prove",offer,id,input,"--committed",
                      hidden,result,src,cert,NULL};
  char *prove_pred[] = {CLI,"zk4",file,table,"prove",offer,id,input,"--predicate",
                        "nonempty",src,cert,NULL};
  char *route[] = {CLI,"zk4",file,table,"prove",offer,id,input,"--predicate","nonempty",
                   "--gguf",base,image,"255",table,src,cert,NULL};
  char *reader[] = {"build/zk4-reader",src,cert,offer,id,NULL};
  char *reader_id[] = {"build/zk4-reader",src,cert,offer,id,"--committed",hidden,NULL};
  char *reader_pred[] = {"build/zk4-reader",src,cert,offer,id,"--predicate","nonempty",NULL};
  char *reader_route[] = {"build/zk4-reader",src,cert,offer,id,"--predicate","nonempty",
                          "--gguf",base,image,"255",NULL};
  char *reader_open[] = {"build/zk4-reader",src,cert,offer,id,"--open",hidden,result,NULL};
  snprintf(bad_offer,sizeof bad_offer,"%s/bad-offer",tmp);
  snprintf(bad_cert,sizeof bad_cert,"%s/bad-cert",tmp);

  live_drop_after_header(prove,reader);

  reader[4] = other;
  live_pair(prove,reader,"ZK_HEADER");
  reader[4] = id;

  memcpy(buf,saved_offer,14440);
  buf[0] ^= 1;
  binary_file(bad_offer,buf,14440);
  reader[3] = bad_offer;
  live_pair(prove,reader,"ZK_OFFER");
  reader[3] = offer;
  need(!unlink(bad_offer),"remove bad offer");

  need(read_all(fopen(cert,"rb"),buf) == 236,"read cert for reader negative");
  buf[235] ^= 1;
  binary_file(bad_cert,buf,236);
  reader[2] = bad_cert;
  live_pair(prove,reader,"ZK_TARGET");
  reader[2] = cert;
  need(!unlink(bad_cert),"remove bad cert");

  live_pair(prove,reader_pred,"ZK_HEADER");
  live_pair(prove_id,reader_id,NULL);
  live_pair(prove_pred,reader_pred,NULL);
  live_pair(route,reader_route,NULL);
  verify(!run(reader_open) && !output_size && !strcmp(err,"ok\n"),
         file,"reader --open","ok");
}

static void zk4_cli(void) {
  static char saved_offer[14440];
  char *file = "examples/private.lang", *table = "choices";
  char source[128], offer[128], offer2[128], input[128], result[128], cert[128], alias[128];
  char base[128], image[128], absent[128], id[449], other[449], hidden[449], other_hidden[449];
  uint8_t saved_input[83] = {0}, saved_result[145] = {0};
  char *weights[] = {CLI,"weights",file,table,"-o",src,NULL};
  char *certificate[] = {CLI,"certificate",file,table,src,"-o",cert,NULL};
  char *issue[] = {CLI,"zk4",file,table,"offer","-o",offer,NULL};
  char *issue2[] = {CLI,"zk4",file,table,"offer","-o",offer2,NULL};
  char *commit[] = {CLI,"zk4",file,table,"commit",offer,"-o",input,NULL};
  char *seal[] = {CLI,"zk4",file,table,"result",offer,"-o",result,NULL};
  char *open_id[] = {CLI,"zk4",file,table,"open",offer,hidden,NULL};
  char *prove[] = {CLI,"zk4",file,table,"prove",offer,id,input,"--public","00ff",src,cert,NULL};
  char *check[] = {CLI,"zk4",file,table,"verify",offer,id,"--public","00ff",src,cert,NULL};
  char *reader[] = {"build/zk4-reader",src,cert,offer,id,NULL};
  char *prove_id[] = {CLI,"zk4",file,table,"prove",offer,id,input,"--committed",hidden,result,
                      src,cert,NULL};
  char *check_id[] = {CLI,"zk4",file,table,"verify",offer,id,"--committed",hidden,src,cert,NULL};
  char *prove_pred[] = {CLI,"zk4",file,table,"prove",offer,id,input,"--predicate","nonempty",
                        src,cert,NULL};
  char *check_prefix[] = {CLI,"zk4",file,table,"verify",offer,id,"--predicate","prefix=00",
                          src,cert,NULL};
  char *insert[] = {CLI,"gguf",file,base,"-o",image,"255",table,src,cert,NULL};
  char *route[] = {CLI,"zk4",file,table,"prove",offer,id,input,"--predicate","nonempty",
                   "--gguf",base,image,"255",table,src,cert,NULL};
  char *verify_route[] = {CLI,"zk4",file,table,"verify",offer,id,"--predicate","nonempty",
                          "--gguf",base,image,"255",table,src,cert,NULL};
  struct stat st;
  static uint8_t bytes[8192];
  Fixture f = fixture(bytes,32);
  mode_t old_mask = umask(0);
  unsigned start = cases, bad = failures;
  snprintf(source,sizeof source,"%s/token",tmp);
  snprintf(offer,sizeof offer,"%s/offer",tmp);
  snprintf(offer2,sizeof offer2,"%s/offer2",tmp);
  snprintf(input,sizeof input,"%s/private",tmp);
  snprintf(result,sizeof result,"%s/result",tmp);
  snprintf(cert,sizeof cert,"%s/weights.ptc",tmp);
  snprintf(alias,sizeof alias,"%s/alias",tmp);
  snprintf(base,sizeof base,"%s/base",tmp);
  snprintf(image,sizeof image,"%s/image",tmp);
  snprintf(absent,sizeof absent,"%s/absent",tmp);

  need(!run(weights) && !run(certificate),"live weights and certificate");
  need(!run(issue) && !output_size && !*err && !stat(offer,&st) &&
       st.st_size == 14440 && ((unsigned)st.st_mode&0777u) == 0600u,"live offer");
  need(read_all(fopen(offer,"rb"),buf) == 14440,"save live offer");
  memcpy(saved_offer,buf,14440);
  private_refusal(issue,NULL,2,"IO:");
  verify(read_all(fopen(offer,"rb"),buf) == 14440 && !memcmp(buf,saved_offer,14440),
         offer,"offer","unchanged after IO refusal");

  /* Malformed commit tokens must exit 1 ZK_INPUT: and create no opening. */
  binary_file(source,"0257\n",5);
  private_refusal(commit,source,1,"ZK_INPUT:");
  binary_file(source,"257\0\n",5);
  private_refusal(commit,source,1,"ZK_INPUT:");
  binary_file(source,"259\n",4);
  private_refusal(commit,source,1,"ZK_INPUT:");
  binary_file(source,"65536\n",6);
  private_refusal(commit,source,1,"ZK_INPUT:");
  binary_file(source,"1234567",7);
  private_refusal(commit,source,1,"ZK_INPUT:");
  binary_file(source,"123456\n",7);
  private_refusal(commit,source,1,"ZK_INPUT:");
  need(access(input,F_OK) != 0 && errno == ENOENT,"malformed commit published no opening");

  binary_file(source,"257\n",4);
  sealed_refusal(commit,source,2,"IO: -: cannot write stdout");
  need(access(input,F_OK) != 0,"no unreported opening");
  live_id_file(commit,source,id,input,82);
  need(read_all(fopen(input,"rb"),buf) == 82,"save live input");
  memcpy(saved_input,buf,82);
  private_refusal(commit,source,2,"IO:");
  verify(read_all(fopen(input,"rb"),buf) == 82 && !memcmp(buf,saved_input,82),
         input,"commit","unchanged after IO refusal");
  commit[7] = offer;
  private_refusal(commit,source,2,"IO:");
  verify(read_all(fopen(offer,"rb"),buf) == 14440 && !memcmp(buf,saved_offer,14440),
         offer,"commit -o offer","unchanged after collision");
  commit[7] = input;

  sealed_refusal(seal,input,2,"IO: -: cannot write stdout");
  need(access(result,F_OK) != 0,"no unreported result");
  live_id_file(seal,input,hidden,result,144);
  need(read_all(fopen(result,"rb"),buf) == 144,"save live result");
  memcpy(saved_result,buf,144);
  verify(!run_input(open_id,result) && !*err && !strcmp(out,"00ff\n"),file,"live open","00ff");
  private_refusal(open_id,input,1,"ZK_OPENING:");
  private_refusal(seal,input,2,"IO:");
  verify(read_all(fopen(result,"rb"),buf) == 144 && !memcmp(buf,saved_result,144),
         result,"result","unchanged after IO refusal");
  seal[7] = offer;
  private_refusal(seal,input,2,"IO:");
  verify(read_all(fopen(offer,"rb"),buf) == 14440 && !memcmp(buf,saved_offer,14440),
         offer,"result -o offer","unchanged after collision");
  seal[7] = input;
  private_refusal(seal,input,2,"IO:");
  verify(read_all(fopen(input,"rb"),buf) == 82 && !memcmp(buf,saved_input,82),
         input,"result -o input","unchanged after collision");
  seal[7] = result;

  need(!symlink("private",alias),"private alias");
  prove[7] = alias;
  private_refusal(prove,source,1,"ZK_INPUT:");
  prove[7] = result;
  private_refusal(prove,source,1,"ZK_INPUT:");
  prove[7] = input;
  memcpy(other,id,sizeof id);
  other[447] = id[447] == '0' ? '1' : '0';
  prove[6] = other;
  private_refusal(prove,source,1,"ZK_INPUT:");
  prove[6] = id;
  prove_id[10] = input;
  private_refusal(prove_id,source,1,"ZK_OPENING:");
  prove_id[10] = result;
  prove[9] = "";
  private_refusal(prove,source,1,"ZK_OUTPUT:");
  prove[9] = "00ff";
  check[7] = "--ptz3";
  private_refusal(check,source,2,"USAGE:");
  check[7] = "--public";
  private_refusal(check,source,2,"ZK_CHANNEL:");
  check[5] = source;
  private_refusal(check,source,1,"ZK_OFFER:");
  check[5] = offer;

  zk4_usage_cases(file,table,offer,id,input,hidden,result,base,image,cert,absent);
  zk4_file_cases(file,table,source,offer,id,input,hidden,result,cert,absent,
                 saved_offer,saved_input);
  zk4_input_cases(file,table,source,offer,id,input,hidden,result,cert,absent,
                  saved_input,saved_result);

  check[6] = other;
  live_pair(prove,check,"ZK_HEADER:");
  check[6] = id;

  /* Fast header-mismatch sessions: offer, RESULT_ID, predicate, and public output. */
  need(!run(issue2) && !output_size && !*err && !stat(offer2,&st) &&
       st.st_size == 14440 && ((unsigned)st.st_mode&0777u) == 0600u,"second live offer");
  check[5] = offer2;
  live_pair(prove,check,"ZK_HEADER:");
  check[5] = offer;
  need(!unlink(offer2),"remove second live offer");
  memcpy(other_hidden,hidden,sizeof hidden);
  other_hidden[447] = hidden[447] == '0' ? '1' : '0';
  check_id[8] = other_hidden;
  live_pair(prove_id,check_id,"ZK_HEADER:");
  check_id[8] = hidden;
  live_pair(prove_pred,check_prefix,"ZK_HEADER:");
  check[8] = "00";
  live_pair(prove,check,"ZK_HEADER:");
  check[8] = "00ff";

  live_pair(prove,check,NULL);
  live_verify_bad_stderr(prove,check);
  live_pair(prove,reader,NULL);
  live_pair(prove_id,check_id,NULL);
  binary_file(base,bytes,f.size);
  need(!run(insert) && !output_size && !*err,"insert live route");
  verify_route[12] = "254";
  private_refusal(verify_route,source,1,"ZK_ROUTE:");
  verify_route[12] = "255";
  check[7] = "--predicate";
  check[8] = "nonempty";
  live_pair(route,check,"ZK_HEADER:");
  live_pair(route,verify_route,NULL);

  zk4_reader_cases(file,table,offer,id,other,input,hidden,result,base,image,cert,saved_offer);

  need(!unlink(src) && !unlink(cert) && !unlink(base) && !unlink(image),"live target cleanup");
  need(!unlink(alias) && !unlink(input) && !unlink(result) && !unlink(offer) &&
       !unlink(source),"live private cleanup");
  umask(old_mask);
  printf("PTZ4 CLI %u commands, %u failures\n",cases-start,failures-bad);
}
