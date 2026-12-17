/*
 * main.c - command-line front end for the access-matrix / capability project.
 *
 *   ./acm run FILE     execute a script (use "-" for stdin); see examples/
 *   ./acm test         run the built-in automated test-suite
 *   ./acm bench        print benchmark results as CSV
 *
 * A script is one command per line ('#' starts a comment).  The same domain and
 * object names are used by the matrix commands and the capability commands.
 */
#define _POSIX_C_SOURCE 200809L
#include "acm.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

int run_tests(void);                       /* tests.c */

static matrix_t M;
static capsys_t CS;
static int have_cs = 0;

static const char *err_str(int e)
{
    switch (e) {
    case OK: return "ok";
    case E_DENIED: return "DENIED";
    case E_BADARG: return "bad argument";
    case E_NOSPACE: return "table full";
    case E_UNSUPPORTED: return "UNSUPPORTED by this scheme";
    case E_EXISTS: return "already exists";
    }
    return "error";
}

/* Resolve a name; prints a message and returns -1 if unknown.                       */
static int dom_of(const char *s)
{
    int d = mx_find_domain(&M, s);
    if (d < 0) printf("  error: unknown domain '%s'\n", s);
    return d;
}
static int obj_of(const char *s)
{
    int o = mx_find_object(&M, s);
    if (o < 0) printf("  error: unknown object '%s'\n", s);
    return o;
}

static rights_t parse_rights(const char *s)
{
    return !strcmp(s, "all") ? (R_BASE | STAR(R_BASE)) : rights_parse(s);
}

static void need_cs(void)
{
    if (!have_cs) { cs_init(&CS, S_BACKPTR, 10); have_cs = 1; }
    cs_sync(&CS, M.ndom, M.nobj);
}

/* Execute one script line.  Output echoes the command so a transcript is readable.   */
static void exec_line(char *line)
{
    char *t[8]; int n = 0;
    char *hash = strchr(line, '#'); if (hash) *hash = 0;
    for (char *p = strtok(line, " \t\r\n"); p && n < 8; p = strtok(NULL, " \t\r\n")) t[n++] = p;
    if (!n) return;

    char buf[16];
    int a, b, o, r;
    printf("> ");
    for (int i = 0; i < n; i++) printf("%s%s", i ? " " : "", t[i]);
    putchar('\n');
    #define ARGS(k) if (n < (k)) { puts("  error: too few arguments"); return; }

    if (!strcmp(t[0], "domain")) {
        ARGS(2); r = mx_add_domain(&M, t[1]);
        if (r < 0) printf("  %s\n", err_str(r)); else printf("  domain %s = #%d\n", t[1], r);
    } else if (!strcmp(t[0], "object")) {
        ARGS(2); r = mx_add_object(&M, t[1]);
        if (r < 0) printf("  %s\n", err_str(r)); else printf("  object %s = #%d\n", t[1], r);
    } else if (!strcmp(t[0], "set")) {                       /* set DOM OBJ RIGHTS */
        ARGS(4); if ((a = dom_of(t[1])) < 0 || (o = obj_of(t[2])) < 0) return;
        mx_set(&M, a, o, parse_rights(t[3]));
        printf("  cell(%s,%s) = %s\n", t[1], t[2], rights_str(mx_get(&M, a, o), buf));
    } else if (!strcmp(t[0], "check")) {                     /* check DOM OBJ RIGHTS */
        ARGS(4); if ((a = dom_of(t[1])) < 0 || (o = obj_of(t[2])) < 0) return;
        rights_t need = rights_parse(t[3]);
        int viaA = mx_check_acl(&M, a, o, need), viaC = mx_check_clist(&M, a, o, need);
        printf("  %s   (ACL says %s, C-list says %s%s)\n", viaA ? "ALLOW" : "DENY",
               viaA ? "yes" : "no", viaC ? "yes" : "no", viaA == viaC ? "" : "  <-- MISMATCH");
    } else if (!strcmp(t[0], "copy")) {                      /* copy SRC DST OBJ RIGHT KIND */
        ARGS(6); if ((a = dom_of(t[1])) < 0 || (b = dom_of(t[2])) < 0 || (o = obj_of(t[3])) < 0) return;
        enum copy_kind k = !strcmp(t[5], "transfer") ? COPY_TRANSFER :
                           !strcmp(t[5], "full") ? COPY_FULL : COPY_LIMITED;
        r = mx_copy(&M, a, b, o, rights_parse(t[4]), k);
        printf("  %s\n", err_str(r));
    } else if (!strcmp(t[0], "ogrant") || !strcmp(t[0], "oremove")) {   /* ACTOR DST OBJ RIGHTS */
        ARGS(5); if ((a = dom_of(t[1])) < 0 || (b = dom_of(t[2])) < 0 || (o = obj_of(t[3])) < 0) return;
        r = t[0][1] == 'g' ? mx_owner_grant(&M, a, b, o, parse_rights(t[4]))
                           : mx_owner_remove(&M, a, b, o, parse_rights(t[4]));
        printf("  %s\n", err_str(r));
    } else if (!strcmp(t[0], "cremove")) {                   /* cremove ACTOR TARGET OBJ RIGHTS */
        ARGS(5); if ((a = dom_of(t[1])) < 0 || (b = dom_of(t[2])) < 0 || (o = obj_of(t[3])) < 0) return;
        printf("  %s\n", err_str(mx_control_remove(&M, a, b, o, parse_rights(t[4]))));
    } else if (!strcmp(t[0], "enter")) {                     /* enter DOM */
        ARGS(2); if ((a = dom_of(t[1])) < 0) return;
        mx_set_domain(&M, a);
        printf("  active domain = %s\n", M.dname[M.cur_dom]);
    } else if (!strcmp(t[0], "switch")) {                    /* switch TARGET */
        ARGS(2); if ((b = dom_of(t[1])) < 0) return;
        if (M.cur_dom < 0) { puts("  error: no active domain (use 'enter DOM' first)"); return; }
        int prev = M.cur_dom;
        r = mx_switch(&M, b);
        if (r == OK) printf("  switched %s -> %s\n", M.dname[prev], M.dname[M.cur_dom]);
        else printf("  %s  (%s lacks switch right on dom:%s)\n", err_str(r), M.dname[prev], M.dname[b]);
    } else if (!strcmp(t[0], "whoami")) {
        if (M.cur_dom < 0) puts("  active domain = (none)");
        else printf("  active domain = %s\n", M.dname[M.cur_dom]);
    } else if (!strcmp(t[0], "access")) {                    /* access OBJ RIGHTS (as cur_dom) */
        ARGS(3); if ((o = obj_of(t[1])) < 0) return;
        if (M.cur_dom < 0) { puts("  error: no active domain (use 'enter DOM' first)"); return; }
        rights_t need = rights_parse(t[2]);
        int viaA = mx_check_acl(&M, M.cur_dom, o, need), viaC = mx_check_clist(&M, M.cur_dom, o, need);
        printf("  [%s] %s   (ACL says %s, C-list says %s%s)\n", M.dname[M.cur_dom],
               viaA ? "ALLOW" : "DENY", viaA ? "yes" : "no", viaC ? "yes" : "no",
               viaA == viaC ? "" : "  <-- MISMATCH");
    } else if (!strcmp(t[0], "show")) {
        mx_print(&M, stdout);
        printf("  (both views consistent: %s)\n", mx_consistent(&M) ? "yes" : "NO");
    } else if (!strcmp(t[0], "acl")) {
        ARGS(2); if ((o = obj_of(t[1])) >= 0) mx_print_acl(&M, o, stdout);
    } else if (!strcmp(t[0], "clist")) {
        ARGS(2); if ((a = dom_of(t[1])) >= 0) mx_print_clist(&M, a, stdout);

    /* ---- capability commands ---- */
    } else if (!strcmp(t[0], "scheme")) {                    /* scheme NAME [lifetime] */
        ARGS(2);
        scheme_t s = !strcmp(t[1], "reacquire") ? S_REACQUIRE : !strcmp(t[1], "backptr") ? S_BACKPTR :
                     !strcmp(t[1], "indirect") ? S_INDIRECT : S_KEY;
        if (strcmp(t[1], "reacquire") && strcmp(t[1], "backptr") && strcmp(t[1], "indirect") && strcmp(t[1], "key"))
            { puts("  error: scheme must be reacquire|backptr|indirect|key"); return; }
        if (have_cs) cs_free(&CS);
        cs_init(&CS, s, n > 2 ? atol(t[2]) : 10); have_cs = 1;
        printf("  capability system reset, scheme = %s\n", cs_scheme_name(s));
    } else if (!strcmp(t[0], "cgrant")) {                    /* cgrant DOM OBJ RIGHTS */
        ARGS(4); if ((a = dom_of(t[1])) < 0 || (o = obj_of(t[2])) < 0) return;
        need_cs(); r = cs_grant(&CS, a, o, rights_parse(t[3]));
        if (r < 0) printf("  %s\n", err_str(r)); else printf("  cap#%d\n", r);
    } else if (!strcmp(t[0], "cdelegate")) {                 /* cdelegate CAP FROM TO RIGHTS */
        ARGS(5); if ((a = dom_of(t[2])) < 0 || (b = dom_of(t[3])) < 0) return;
        need_cs(); r = cs_delegate(&CS, atoi(t[1]), a, b, rights_parse(t[4]));
        if (r < 0) printf("  %s\n", err_str(r)); else printf("  cap#%d (copy)\n", r);
    } else if (!strcmp(t[0], "ccheck")) {                    /* ccheck CAP DOM RIGHTS */
        ARGS(4); if ((a = dom_of(t[2])) < 0) return;
        need_cs(); const char *why;
        r = cs_check(&CS, atoi(t[1]), a, rights_parse(t[3]), &why);
        printf("  %s  (%s)\n", r ? "ALLOW" : "DENY", why);
    } else if (!strcmp(t[0], "crevoke")) {                   /* crevoke OBJ HOLDER|* [rights|all] [temp] */
        ARGS(3); if ((o = obj_of(t[1])) < 0) return;
        a = -1; if (strcmp(t[2], "*") && (a = dom_of(t[2])) < 0) return;
        rights_t rm = R_BASE; int perm = 1;           /* defaults: all rights, permanent */
        for (int i = 3; i < n; i++) {
            if (!strcmp(t[i], "temp")) perm = 0;
            else if (strcmp(t[i], "all")) rm = rights_parse(t[i]) & R_BASE;
        }
        need_cs(); r = cs_revoke(&CS, o, a, rm, perm);
        if (r < 0) printf("  %s\n", err_str(r));
        else printf("  revoked: %d record(s) changed, %lu touched%s\n", r, CS.steps,
                    CS.scheme == S_REACQUIRE ? "  (holders keep tokens until they expire!)" : "");
    } else if (!strcmp(t[0], "crestore")) {
        ARGS(2); if ((o = obj_of(t[1])) < 0) return;
        need_cs(); printf("  %s\n", err_str(cs_restore(&CS, o)));
    } else if (!strcmp(t[0], "creacquire")) {                /* creacquire CAP DOM */
        ARGS(3); if ((a = dom_of(t[2])) < 0) return;
        need_cs(); printf("  %s\n", err_str(cs_reacquire(&CS, atoi(t[1]), a)));
    } else if (!strcmp(t[0], "ctick")) {
        ARGS(2); need_cs(); cs_tick(&CS, atol(t[1])); printf("  clock = %ld\n", CS.clock);
    } else if (!strcmp(t[0], "ccaps")) {
        need_cs(); cs_print(&CS, &M, stdout);
    } else {
        printf("  error: unknown command '%s'\n", t[0]);
    }
    #undef ARGS
}

static int run_file(const char *path)
{
    FILE *f = !strcmp(path, "-") ? stdin : fopen(path, "r");
    if (!f) { perror(path); return 1; }
    char line[512];
    mx_init(&M);
    while (fgets(line, sizeof line, f)) exec_line(line);
    if (f != stdin) fclose(f);
    mx_free(&M);
    if (have_cs) { cs_free(&CS); have_cs = 0; }
    return 0;
}

/* ------------------------------ benchmark --------------------------------------- */

static double now_us(void)
{
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1e6 + ts.tv_nsec / 1e3;
}

static unsigned rng_state = 1;
static unsigned rnd(void) { rng_state = rng_state * 1103515245u + 12345u; return (rng_state >> 8) & 0xFFFFFF; }

/* Part A: cost of revoking every capability of one object, per scheme.               */
static void bench_revocation(void)
{
    puts("# A: revocation cost per scheme (100 holder domains, n capabilities on ONE object)");
    puts("scheme,n_caps,revoke_all_steps,revoke_all_us,revoke_one_steps,check_ns");
    int sizes[] = { 100, 1000, 10000, 100000 };
    for (int s = 0; s < 4; s++)
        for (int k = 0; k < 4; k++) {
            int n = sizes[k]; capsys_t cs;
            long one_steps = -1;
            for (int pass = 0; pass < 2; pass++) {       /* pass 0: one holder, pass 1: all */
                cs_init(&cs, (scheme_t)s, 1000000000L);
                cs_sync(&cs, 100, 1);
                for (int i = 0; i < n; i++) cs_grant(&cs, i % 100, 0, R_READ);
                if (pass == 0) {
                    int r = cs_revoke(&cs, 0, 7, R_BASE, 1);
                    one_steps = r < 0 ? -1 : (long)cs.steps;
                } else {
                    double t0 = now_us();
                    int r = cs_revoke(&cs, 0, -1, R_BASE, 1);
                    double dt = now_us() - t0;
                    (void)r;
                    /* check cost: cap 5 is held by domain 5 (re-granted so it is live) */
                    int id = cs_grant(&cs, 5, 0, R_READ);
                    const int reps = 1000000; volatile int sink = 0;
                    t0 = now_us();
                    for (int i = 0; i < reps; i++) sink += cs_check(&cs, id, 5, R_READ, NULL);
                    double ck = (now_us() - t0) * 1000.0 / reps;
                    printf("%s,%d,%lu,%.2f,%ld,%.1f\n", cs_scheme_name((scheme_t)s), n,
                           cs.steps, dt, one_steps, ck);
                }
                cs_free(&cs);
            }
        }
}

/* Part B: ACL (column) versus capability list (row) for the two natural queries.     */
static void bench_views(void)
{
    puts("# B: ACL vs C-list (400 domains, 400 objects, K entries per domain; averages of 100 queries)");
    puts("K,cells,who_can_access_obj_ACL,who_can_access_obj_Clist,what_can_dom_access_Clist,what_can_dom_access_ACL");
    int Ks[] = { 2, 8, 32 };
    for (int ki = 0; ki < 3; ki++) {
        matrix_t m; mx_init(&m); char nm[32];
        for (int i = 0; i < 400; i++) { snprintf(nm, sizeof nm, "d%d", i); mx_add_domain(&m, nm); }
        for (int i = 0; i < 400; i++) { snprintf(nm, sizeof nm, "f%d", i); mx_add_object(&m, nm); }
        rng_state = 42;
        for (int d = 0; d < 400; d++)
            for (int j = 0; j < Ks[ki]; j++) mx_set(&m, d, 400 + (int)(rnd() % 400), R_READ);
        int out[MAX_OBJ + MAX_DOM]; unsigned long s[4] = {0, 0, 0, 0};
        for (int q = 0; q < 100; q++) {
            int o = 400 + (int)(rnd() % 400), d = (int)(rnd() % 400);
            unsigned long b;
            b = m.steps; mx_who_acl(&m, o, out);    s[0] += m.steps - b;
            b = m.steps; mx_who_clist(&m, o, out);  s[1] += m.steps - b;
            b = m.steps; mx_what_clist(&m, d, out); s[2] += m.steps - b;
            b = m.steps; mx_what_acl(&m, d, out);   s[3] += m.steps - b;
        }
        printf("%d,%ld,%.1f,%.1f,%.1f,%.1f\n", Ks[ki], mx_node_count(&m),
               s[0] / 100.0, s[1] / 100.0, s[2] / 100.0, s[3] / 100.0);
        mx_free(&m);
    }
}

int main(int argc, char **argv)
{
    if (argc >= 3 && !strcmp(argv[1], "run")) return run_file(argv[2]);
    if (argc >= 2 && !strcmp(argv[1], "test")) return run_tests();
    if (argc >= 2 && !strcmp(argv[1], "bench")) { bench_revocation(); bench_views(); return 0; }
    fprintf(stderr, "usage: %s run FILE | test | bench\n", argv[0]);
    return 1;
}
