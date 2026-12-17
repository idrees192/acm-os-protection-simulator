/*
 * acm.h - Access Matrix, Capabilities and Revocation (CS-330 OS semester project)
 *
 * Public interface of the two modules:
 *   matrix.c  - the access matrix, stored two ways (ACL = columns, C-list = rows),
 *               plus the copy / owner / control rules of Silberschatz et al.
 *   capsys.c  - capability-based protection with four revocation schemes
 *               (reacquisition, back-pointers, indirection, keys).
 *
 * Textbook: Silberschatz, Galvin, Gagne, "Operating System Concepts" (10th ed.),
 *           Chapter 17 "Protection": 17.5 Access Matrix, 17.6 Implementation of
 *           the Access Matrix, 17.7 Revocation of Access Rights, 17.10 Capability-
 *           Based Systems.
 */
#ifndef ACM_H
#define ACM_H

#include <stdio.h>

#define MAX_DOM  512
#define MAX_OBJ  1024
#define NAME_LEN 32

/* ---------- access rights ----------------------------------------------------
 * A right set is a bit mask.  For every base right (read/write/execute) there is
 * a second "starred" bit meaning "the holder may COPY this right to other
 * domains" - the  a*  notation of the textbook.  OWNER and CONTROL are the two
 * special rights used by the owner and control rules (Section 17.5).           */
typedef unsigned rights_t;
#define R_READ     0x01u
#define R_WRITE    0x02u
#define R_EXEC     0x04u
#define R_BASE     0x07u
#define STAR(r)    (((r) & R_BASE) << 3)   /* r -> r*  (copy right for r)        */
#define R_OWNER    0x40u
#define R_CONTROL  0x80u
#define R_SWITCH   0x100u                  /* domain-switch right on dom:TARGET  */
#define R_ALL      0x1FFu

/* ---------- return codes ----------------------------------------------------- */
enum { OK = 0, E_DENIED = -1, E_BADARG = -2, E_NOSPACE = -3,
       E_UNSUPPORTED = -4, E_EXISTS = -5 };

enum copy_kind { COPY_LIMITED, COPY_FULL, COPY_TRANSFER };

/* ============================ access matrix ================================== */

/* One non-empty matrix cell, seen from the object side (ACL) ...                */
typedef struct acl_node { int dom; rights_t r; struct acl_node *next; } acl_node;
/* ... and the same cell seen from the domain side (capability list).            */
typedef struct cap_node { int obj; rights_t r; struct cap_node *next; } cap_node;

typedef struct {
    int  ndom, nobj;
    int  cur_dom;              /* active domain of the simulated process (-1 = none)  */
    char dname[MAX_DOM][NAME_LEN];
    char oname[MAX_OBJ][NAME_LEN];
    int  obj_dom[MAX_OBJ];     /* if object o stands for a domain: its index, else -1 */
    int  dom_obj[MAX_DOM];     /* object index that represents domain d               */
    acl_node *acl[MAX_OBJ];    /* column view: one list per object                    */
    cap_node *clist[MAX_DOM];  /* row view:    one list per domain                    */
    unsigned long steps;       /* list nodes visited (used by the benchmark)          */
} matrix_t;

void     mx_init(matrix_t *m);
void     mx_free(matrix_t *m);
int      mx_add_domain(matrix_t *m, const char *name);   /* also creates "dom:NAME" */
int      mx_add_object(matrix_t *m, const char *name);
int      mx_find_domain(const matrix_t *m, const char *name);
int      mx_find_object(const matrix_t *m, const char *name);

rights_t mx_get(matrix_t *m, int d, int o);        /* read cell through the ACL     */
rights_t mx_get_clist(matrix_t *m, int d, int o);  /* read cell through the C-list  */
int      mx_set(matrix_t *m, int d, int o, rights_t r);  /* administrative: replace cell */
int      mx_check_acl(matrix_t *m, int d, int o, rights_t need);
int      mx_check_clist(matrix_t *m, int d, int o, rights_t need);
int      mx_consistent(matrix_t *m);               /* both views describe same matrix */

/* The four rules that let rights / domains change at run time (Section 17.5).     */
int mx_copy(matrix_t *m, int src, int dst, int obj, rights_t right, enum copy_kind k);
int mx_owner_grant(matrix_t *m, int actor, int dst, int obj, rights_t rights);
int mx_owner_remove(matrix_t *m, int actor, int dst, int obj, rights_t rights);
int mx_control_remove(matrix_t *m, int actor, int target_dom, int obj, rights_t rights);
int mx_set_domain(matrix_t *m, int dom);              /* administrative: enter dom  */
int mx_switch(matrix_t *m, int target_dom);           /* switch right on dom:TARGET */

/* Queries used to compare the two implementations.                               */
int mx_who_acl(matrix_t *m, int obj, int *out);     /* domains that can touch obj    */
int mx_who_clist(matrix_t *m, int obj, int *out);
int mx_what_clist(matrix_t *m, int dom, int *out);  /* objects a domain can touch    */
int mx_what_acl(matrix_t *m, int dom, int *out);
long mx_node_count(const matrix_t *m);              /* non-empty cells               */

void mx_print(matrix_t *m, FILE *f);
void mx_print_acl(matrix_t *m, int obj, FILE *f);
void mx_print_clist(matrix_t *m, int dom, FILE *f);
char *rights_str(rights_t r, char *buf);            /* buf >= 16 bytes               */
rights_t rights_parse(const char *s);               /* "r*w x o c"  ->  mask         */

/* ====================== capability system + revocation ======================== */

typedef enum { S_REACQUIRE, S_BACKPTR, S_INDIRECT, S_KEY } scheme_t;

typedef struct {
    int      holder, obj;
    rights_t r;
    int      valid;      /* back-pointer scheme clears this flag                    */
    long     expires;    /* reacquisition scheme                                    */
    unsigned key;        /* key scheme                                              */
    int      ind;        /* indirection scheme: index in the global table           */
    int      bp_next;    /* back-pointer scheme: next cap of the same object        */
    int      parent;     /* cap this one was delegated from (-1 = granted by system)*/
} cap_t;

typedef struct { int obj, enabled, deleted; } ind_t;

typedef struct {
    scheme_t  scheme;
    int       ndom, nobj;          /* sizes currently in use (set by cs_sync)       */
    rights_t *policy;              /* the object managers' own record: [dom][obj]   */
    cap_t    *caps;  int ncaps, capcap;
    int       bp_head[MAX_OBJ];    /* back-pointer list heads                        */
    unsigned  master_key[MAX_OBJ]; /* key scheme                                     */
    ind_t    *ind;   int nind, indcap;
    int       obj_ind[MAX_OBJ];    /* shared indirection entry of each object        */
    long      clock, lifetime;     /* reacquisition scheme                           */
    unsigned  next_key;
    unsigned long steps;           /* capabilities / table entries touched           */
} capsys_t;

void cs_init(capsys_t *cs, scheme_t s, long lifetime);
void cs_free(capsys_t *cs);
void cs_sync(capsys_t *cs, int ndom, int nobj);
const char *cs_scheme_name(scheme_t s);
int  cs_grant(capsys_t *cs, int dom, int obj, rights_t r);              /* -> cap id */
int  cs_delegate(capsys_t *cs, int capid, int from, int to, rights_t r);/* -> cap id */
int  cs_check(capsys_t *cs, int capid, int dom, rights_t need, const char **why);
int  cs_revoke(capsys_t *cs, int obj, int holder, rights_t rmask, int permanent);
int  cs_restore(capsys_t *cs, int obj);
int  cs_reacquire(capsys_t *cs, int capid, int dom);
void cs_tick(capsys_t *cs, long n);
void cs_print(capsys_t *cs, const matrix_t *m, FILE *f);

#endif
