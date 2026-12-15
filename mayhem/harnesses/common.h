/* Shared helpers for the csound fuzz harnesses (mayhem integration layer).
 *
 * Each input's result depends only on that input:
 *  - every input gets a fresh CSOUND instance (csoundCreate .. csoundDestroy);
 *  - files: a private scratch directory (mkdtemp under $TMPDIR, made once) is set as
 *    SFDIR/SSDIR/SADIR/INCDIR, and as TMPDIR while an input runs, so relative files an
 *    orchestra reads or writes and csound's own temporary files resolve there. The wrapper
 *    around LLVMFuzzerTestOneInput empties it before every input, and the harness then writes
 *    its own input file into it, so nothing an earlier input wrote is there to read back.
 *  - While an input runs, opening a file for writing (fopen/freopen/open/openat/creat),
 *    mkdir/mkdirat/rmdir and unlink/remove/rename outside the scratch directory fail with
 *    EACCES, so absolute paths (fout "/tmp/x", -o /tmp/x, ftsave "/x") can't leave files behind either. libFuzzer's own
 *    crash/timeout/oom artifacts (written from its death callback, while the input is still
 *    marked running) are let through by -artifact_prefix/-exact_artifact_path, and by file name
 *    (crash-*, timeout-*, ...) only for a bare name in the cwd.
 *    The cwd is left alone (libFuzzer's corpus dirs are relative to it).
 * Process-wide state kept on purpose, set once and never changed by an input:
 * csoundInitialize(NO_SIGNAL_HANDLER|NO_ATEXIT) so crashes reach the sanitizer, the global
 * SFDIR/SSDIR/SADIR/INCDIR, and the default message callback (a no-op).
 * The orchestra language can run shell commands (system/system_i, one_file.c, -L "|cmd",
 * csoundRunCommand's fork+execvp). While an input runs, the harness mocks libc system(),
 * popen() and execvp() to fail, so fuzz inputs never reach a shell. Outside an input every
 * mock passes through to libc: libFuzzer's -fork/-jobs/-merge modes (which Mayhem uses) start
 * their worker processes with system(), and refusing that left every Mayhem run at 0 edges. */
#ifndef CSOUND_MAYHEM_COMMON_H
#define CSOUND_MAYHEM_COMMON_H

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <ftw.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "csound.h"

/* Mock the environment: no shell for fuzz inputs, libc for libFuzzer itself. */
static volatile int g_in_input;

int system(const char *cmd) {
  if (g_in_input) return -1;
  int (*real)(const char *) = (int (*)(const char *))dlsym(RTLD_NEXT, "system");
  return real ? real(cmd) : -1;
}
FILE *popen(const char *cmd, const char *mode) {
  if (g_in_input) { errno = EPERM; return NULL; }
  FILE *(*real)(const char *, const char *) =
      (FILE *(*)(const char *, const char *))dlsym(RTLD_NEXT, "popen");
  if (!real) { errno = ENOSYS; return NULL; }
  return real(cmd, mode);
}
int execvp(const char *file, char *const argv[]) {
  if (g_in_input) { errno = EPERM; return -1; }
  int (*real)(const char *, char *const[]) =
      (int (*)(const char *, char *const[]))dlsym(RTLD_NEXT, "execvp");
  if (!real) { errno = ENOSYS; return -1; }
  return real(file, argv);
}

/* ---- Confine an input's file writes to the scratch dir. ---- */
static char g_scratch[4096];
static size_t g_scratch_len;
static const char *g_artifact_prefix, *g_exact_artifact_path;

/* libFuzzer passes its artifact locations as flags (to -fork/-jobs workers too). */
int LLVMFuzzerInitialize(int *argc, char ***argv) {
  for (int i = 1; argc && argv && i < *argc; i++) {
    const char *a = (*argv)[i];
    if (strncmp(a, "-artifact_prefix=", 17) == 0) g_artifact_prefix = a + 17;
    else if (strncmp(a, "-exact_artifact_path=", 21) == 0) g_exact_artifact_path = a + 21;
  }
  return 0;
}

static int harness_is_artifact(const char *path) {
  static const char *const kArtifacts[] = {"crash-", "leak-", "timeout-", "oom-",
                                           "slow-unit-", "mismatch-", "minimized-from-"};
  /* The name match covers libFuzzer's default prefix ("./"), so it applies only to a bare
   * name in the cwd ("crash-x" or "./crash-x"): "/tmp/crash-x" or "d/crash-x" is not let
   * through on its name. */
  const char *base = strncmp(path, "./", 2) == 0 ? path + 2 : path;
  if (!strchr(base, '/'))
    for (size_t i = 0; i < sizeof kArtifacts / sizeof *kArtifacts; i++)
      if (strncmp(base, kArtifacts[i], strlen(kArtifacts[i])) == 0) return 1;
  if (g_exact_artifact_path && strcmp(path, g_exact_artifact_path) == 0) return 1;
  if (g_artifact_prefix && *g_artifact_prefix &&
      strncmp(path, g_artifact_prefix, strlen(g_artifact_prefix)) == 0) return 1;
  return 0;
}

/* May the running input create/change/remove `path` (relative to dirfd)? Only inside the
 * scratch dir (no ".." components). Outside an input everything is allowed. */
static int harness_may_write(int dirfd, const char *path) {
  if (!g_in_input || !path) return 1;
  if (harness_is_artifact(path) || strcmp(path, "/dev/null") == 0) return 1;
  if (!g_scratch_len) return 0;
  char full[8192], base[4096];
  if (path[0] == '/') {
    snprintf(full, sizeof full, "%s", path);
  } else {
    if (dirfd == AT_FDCWD) {
      if (!getcwd(base, sizeof base)) return 0;
    } else {
      char link[64];
      snprintf(link, sizeof link, "/proc/self/fd/%d", dirfd);
      ssize_t n = readlink(link, base, sizeof base - 1);
      if (n <= 0) return 0;
      base[n] = '\0';
    }
    snprintf(full, sizeof full, "%s/%s", base, path);
  }
  if (strncmp(full, g_scratch, g_scratch_len) != 0 || full[g_scratch_len] != '/') return 0;
  for (const char *c = full; (c = strstr(c, "/..")) != NULL; c += 3)
    if (c[3] == '/' || c[3] == '\0') return 0;
  return 1;
}

static int harness_mode_writes(const char *mode) {
  return mode && strpbrk(mode, "wa+") != NULL;
}
static int harness_flags_write(int flags) {
  return (flags & O_ACCMODE) != O_RDONLY || (flags & (O_CREAT | O_TRUNC | O_APPEND)) != 0;
}

#define HARNESS_REAL(name, type) ((type)dlsym(RTLD_NEXT, name))
#define HARNESS_DENY(ret) do { errno = EACCES; return ret; } while (0)

/* Asm labels pin the exported symbol names regardless of _FILE_OFFSET_BITS redirects in the
 * libc headers. Each mock checks, then hands the call to the real libc function. */
FILE *harness_fopen(const char *, const char *) __asm__("fopen");
FILE *harness_fopen64(const char *, const char *) __asm__("fopen64");
FILE *harness_freopen(const char *, const char *, FILE *) __asm__("freopen");
FILE *harness_freopen64(const char *, const char *, FILE *) __asm__("freopen64");
int harness_open(const char *, int, ...) __asm__("open");
int harness_open64(const char *, int, ...) __asm__("open64");
int harness_openat(int, const char *, int, ...) __asm__("openat");
int harness_openat64(int, const char *, int, ...) __asm__("openat64");
int harness_creat(const char *, mode_t) __asm__("creat");
int harness_creat64(const char *, mode_t) __asm__("creat64");
int harness_unlink(const char *) __asm__("unlink");
int harness_remove(const char *) __asm__("remove");
int harness_rename(const char *, const char *) __asm__("rename");
int harness_mkdir(const char *, mode_t) __asm__("mkdir");
int harness_mkdirat(int, const char *, mode_t) __asm__("mkdirat");
int harness_rmdir(const char *) __asm__("rmdir");

typedef FILE *(*harness_fopen_fn)(const char *, const char *);
typedef FILE *(*harness_freopen_fn)(const char *, const char *, FILE *);
typedef int (*harness_open_fn)(const char *, int, ...);
typedef int (*harness_openat_fn)(int, const char *, int, ...);
typedef int (*harness_creat_fn)(const char *, mode_t);
typedef int (*harness_path_fn)(const char *);
typedef int (*harness_rename_fn)(const char *, const char *);

#define HARNESS_FOPEN(sym)                                                          \
  FILE *harness_##sym(const char *p, const char *m) {                               \
    if (harness_mode_writes(m) && !harness_may_write(AT_FDCWD, p)) HARNESS_DENY(NULL); \
    harness_fopen_fn real = HARNESS_REAL(#sym, harness_fopen_fn);                    \
    if (!real) HARNESS_DENY(NULL);                                                  \
    return real(p, m);                                                              \
  }
HARNESS_FOPEN(fopen)
HARNESS_FOPEN(fopen64)

#define HARNESS_FREOPEN(sym)                                                        \
  FILE *harness_##sym(const char *p, const char *m, FILE *f) {                      \
    if (p && harness_mode_writes(m) && !harness_may_write(AT_FDCWD, p))             \
      HARNESS_DENY(NULL);                                                           \
    harness_freopen_fn real = HARNESS_REAL(#sym, harness_freopen_fn);                \
    if (!real) HARNESS_DENY(NULL);                                                  \
    return real(p, m, f);                                                           \
  }
HARNESS_FREOPEN(freopen)
HARNESS_FREOPEN(freopen64)

#define HARNESS_OPEN_MODE(flags, mode)                                              \
  mode_t mode = 0;                                                                  \
  if ((flags) & (O_CREAT | O_TMPFILE)) {                                            \
    va_list ap;                                                                     \
    va_start(ap, flags);                                                            \
    mode = (mode_t)va_arg(ap, int);                                                 \
    va_end(ap);                                                                     \
  }
#define HARNESS_OPEN(sym)                                                           \
  int harness_##sym(const char *p, int flags, ...) {                                \
    HARNESS_OPEN_MODE(flags, mode)                                                  \
    if (harness_flags_write(flags) && !harness_may_write(AT_FDCWD, p)) HARNESS_DENY(-1); \
    harness_open_fn real = HARNESS_REAL(#sym, harness_open_fn);                      \
    if (!real) HARNESS_DENY(-1);                                                    \
    return real(p, flags, mode);                                                    \
  }
HARNESS_OPEN(open)
HARNESS_OPEN(open64)

#define HARNESS_OPENAT(sym)                                                         \
  int harness_##sym(int d, const char *p, int flags, ...) {                         \
    HARNESS_OPEN_MODE(flags, mode)                                                  \
    if (harness_flags_write(flags) && !harness_may_write(d, p)) HARNESS_DENY(-1);   \
    harness_openat_fn real = HARNESS_REAL(#sym, harness_openat_fn);                  \
    if (!real) HARNESS_DENY(-1);                                                    \
    return real(d, p, flags, mode);                                                 \
  }
HARNESS_OPENAT(openat)
HARNESS_OPENAT(openat64)

#define HARNESS_CREAT(sym)                                                          \
  int harness_##sym(const char *p, mode_t mode) {                                   \
    if (!harness_may_write(AT_FDCWD, p)) HARNESS_DENY(-1);                          \
    harness_creat_fn real = HARNESS_REAL(#sym, harness_creat_fn);                    \
    if (!real) HARNESS_DENY(-1);                                                    \
    return real(p, mode);                                                           \
  }
HARNESS_CREAT(creat)
HARNESS_CREAT(creat64)

#define HARNESS_PATHOP(sym)                                                         \
  int harness_##sym(const char *p) {                                                \
    if (!harness_may_write(AT_FDCWD, p)) HARNESS_DENY(-1);                          \
    harness_path_fn real = HARNESS_REAL(#sym, harness_path_fn);                      \
    if (!real) HARNESS_DENY(-1);                                                    \
    return real(p);                                                                 \
  }
HARNESS_PATHOP(unlink)
HARNESS_PATHOP(remove)

int harness_rename(const char *a, const char *b) {
  if (!harness_may_write(AT_FDCWD, a) || !harness_may_write(AT_FDCWD, b)) HARNESS_DENY(-1);
  harness_rename_fn real = HARNESS_REAL("rename", harness_rename_fn);
  if (!real) HARNESS_DENY(-1);
  return real(a, b);
}

int harness_mkdir(const char *p, mode_t mode) {
  if (!harness_may_write(AT_FDCWD, p)) HARNESS_DENY(-1);
  harness_creat_fn real = HARNESS_REAL("mkdir", harness_creat_fn);
  if (!real) HARNESS_DENY(-1);
  return real(p, mode);
}
int harness_mkdirat(int d, const char *p, mode_t mode) {
  if (!harness_may_write(d, p)) HARNESS_DENY(-1);
  int (*real)(int, const char *, mode_t) = HARNESS_REAL("mkdirat", int (*)(int, const char *, mode_t));
  if (!real) HARNESS_DENY(-1);
  return real(d, p, mode);
}
HARNESS_PATHOP(rmdir)

static void quiet_cb(CSOUND *cs, int32_t attr, const char *fmt, va_list args) {
  (void)cs; (void)attr; (void)fmt; (void)args;
}

static char *g_tmpdir_orig;  /* the process's own TMPDIR (NULL if unset), restored after inputs */
static void harness_remove_scratch(void);

static void harness_init(void) {
  if (g_scratch[0]) return;
  const char *tmp = getenv("TMPDIR");
  if (tmp && *tmp) g_tmpdir_orig = strdup(tmp);
  else tmp = "/tmp";
  char made[4096];
  snprintf(made, sizeof made, "%s/csound-fuzz-XXXXXX", tmp);
  if (!mkdtemp(made)) { perror("mkdtemp"); abort(); }
  /* Canonical absolute path, so harness_may_write's prefix test matches what csound opens. */
  if (!realpath(made, g_scratch)) { perror("realpath"); abort(); }
  g_scratch_len = strlen(g_scratch);
  atexit(harness_remove_scratch);
  /* No chdir(): libFuzzer/Mayhem pass corpus and artifact dirs relative to the cwd.
   * Relative file names an orchestra opens or writes resolve through these search paths
   * (csoundFindInputFile/csoundFindOutputFile), so they land in the scratch dir. */
  csoundSetGlobalEnv("SFDIR", g_scratch);
  csoundSetGlobalEnv("SSDIR", g_scratch);
  csoundSetGlobalEnv("SADIR", g_scratch);
  csoundSetGlobalEnv("INCDIR", g_scratch);
  csoundInitialize(CSOUNDINIT_NO_SIGNAL_HANDLER | CSOUNDINIT_NO_ATEXIT);
  csoundSetDefaultMessageCallback(quiet_cb);
}

static int harness_rm_entry(const char *p, const struct stat *st, int type, struct FTW *ftw) {
  (void)st;
  if (ftw->level == 0) return 0;  /* keep the scratch dir itself */
  if (type == FTW_DP) rmdir(p);
  else unlink(p);
  return 0;
}

/* Empty the scratch dir, so nothing an earlier input wrote is left to read back. */
static void harness_clear_scratch(void) {
  if (g_scratch[0]) nftw(g_scratch, harness_rm_entry, 16, FTW_DEPTH | FTW_PHYS);
}

/* At a normal exit, remove the scratch dir itself (each -fork/-jobs worker makes its own). */
static void harness_remove_scratch(void) {
  g_in_input = 0;
  harness_clear_scratch();
  if (g_scratch[0]) rmdir(g_scratch);
}

/* Each harness defines LLVMFuzzerTestOneInput as usual; the macro renames it to
 * harness_one_input. This wrapper empties the scratch dir (the harness then writes its own
 * input file into it), points TMPDIR at it for csound's own temporary files (one_file.c
 * tmp_file_name), and marks the time the input runs so the mocks above engage. */
int harness_one_input(const uint8_t *data, size_t size);
int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  harness_init();
  harness_clear_scratch();
  setenv("TMPDIR", g_scratch, 1);
  g_in_input = 1;
  int r = harness_one_input(data, size);
  g_in_input = 0;
  if (g_tmpdir_orig) setenv("TMPDIR", g_tmpdir_orig, 1);
  else unsetenv("TMPDIR");
  return r;
}
#define LLVMFuzzerTestOneInput harness_one_input

static CSOUND *harness_create(void) {
  harness_init();
  CSOUND *cs = csoundCreate(NULL, NULL);
  if (!cs) abort();
  csoundSetMessageCallback(cs, quiet_cb);
  csoundSetOption(cs, "-n -d -m0");
  return cs;
}

/* NUL-terminated copy of the fuzz input (the compile APIs take C strings). */
static char *harness_cstr(const uint8_t *data, size_t size) {
  char *s = (char *)malloc(size + 1);
  if (!s) abort();
  memcpy(s, data, size);
  s[size] = '\0';
  return s;
}

/* Write the input to <scratch>/<name>; returns the absolute path (static buffer). */
static const char *harness_write_file(const char *name, const uint8_t *data, size_t size) {
  static char path[4200];
  harness_init();
  snprintf(path, sizeof path, "%s/%s", g_scratch, name);
  FILE *f = fopen(path, "wb");
  if (!f) { perror("fopen"); abort(); }
  if (size && fwrite(data, 1, size, f) != size) { perror("fwrite"); abort(); }
  fclose(f);
  return path;
}

/* Start and run a bounded number of control periods (score lengths can be hours). */
static void harness_perform(CSOUND *cs, int max_ksmps) {
  if (csoundStart(cs) != 0) return;
  for (int i = 0; i < max_ksmps; i++)
    if (csoundPerformKsmps(cs) != 0) break;
}

/* Write the input to <scratch>/<name>, substitute its absolute path for every "@F@" in
 * orc_tmpl, compile that orchestra, queue `score`, and run a bounded performance. */
static void harness_run_file_orc(const char *name, const uint8_t *data, size_t size,
                                 const char *orc_tmpl, const char *score, int max_ksmps) {
  const char *path = harness_write_file(name, data, size);
  size_t plen = strlen(path), cap = strlen(orc_tmpl) * (plen + 1) + 1;
  char *orc = (char *)malloc(cap), *o = orc;
  if (!orc) abort();
  for (const char *t = orc_tmpl; *t;) {
    if (strncmp(t, "@F@", 3) == 0) { memcpy(o, path, plen); o += plen; t += 3; }
    else *o++ = *t++;
  }
  *o = '\0';
  CSOUND *cs = harness_create();
  if (csoundCompileOrc(cs, orc, 0) == 0) {
    csoundEventString(cs, score, 0);
    harness_perform(cs, max_ksmps);
  }
  csoundDestroy(cs);
  free(orc);
}

#endif
