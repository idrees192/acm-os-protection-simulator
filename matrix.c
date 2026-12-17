/*
 * matrix.c - the access matrix and its two classic implementations.
 *
 * The matrix is sparse: almost every (domain, object) cell is empty, so storing
 * it as a D x O table would waste memory.  We store only the non-empty cells and
 * keep every one of them in TWO linked lists at once:
 *     acl[o]    - the column of object o   (Access Control List)
 *     clist[d]  - the row    of domain d   (Capability List)
 * Every update goes through acl_put()/clist_put() so the two views can never
 * disagree; mx_consistent() checks this and the test-suite fuzzes it.
 */
#include "acm.h"
#include <stdlib.h>
#include <string.h>

/* ---------- small helpers ------------------------------------------------------ */

static void *xmalloc(size_t n)           /* out-of-memory is fatal for this program */
{
    void *p = malloc(n);
    if (!p) { fputs("out of memory\n", stderr); exit(2); }
    return p;
}

/* Insert / update / delete the cell (d,o) in the ACL (column) list.  r == 0 means
 * "cell becomes empty", so the node is unlinked and freed.                         */
static void acl_put(matrix_t *m, int d, int o, rights_t r)
{
    acl_node **pp = &m->acl[o];
    while (*pp && (*pp)->dom != d) pp = &(*pp)->next;
    if (*pp) {
        if (r == 0) { acl_node *t = *pp; *pp = t->next; free(t); }
        else (*pp)->r = r;
    } else if (r) {
        acl_node *n = xmalloc(sizeof *n);
        n->dom = d; n->r = r; n->next = NULL; *pp = n;
    }
}

/* Same operation on the row (capability list) of domain d.                         */
static void clist_put(matrix_t *m, int d, int o, rights_t r)
{
    cap_node **pp = &m->clist[d];
    while (*pp && (*pp)->obj != o) pp = &(*pp)->next;
    if (*pp) {
        if (r == 0) { cap_node *t = *pp; *pp = t->next; free(t); }
        else (*pp)->r = r;
    } else if (r) {
        cap_node *n = xmalloc(sizeof *n);
        n->obj = o; n->r = r; n->next = NULL; *pp = n;
    }
}

static int ok_dom(const matrix_t *m, int d) { return d >= 0 && d < m->ndom; }
static int ok_obj(const matrix_t *m, int o) { return o >= 0 && o < m->nobj; }

/* ---------- construction ------------------------------------------------------- */

void mx_init(matrix_t *m)
{
    memset(m, 0, sizeof *m);
    m->cur_dom = -1;
    for (int i = 0; i < MAX_OBJ; i++) m->obj_dom[i] = -1;
    for (int i = 0; i < MAX_DOM; i++) m->dom_obj[i] = -1;
}

void mx_free(matrix_t *m)
{
    for (int o = 0; o < m->nobj; o++)
        for (acl_node *n = m->acl[o], *t; n; n = t) { t = n->next; free(n); }
    for (int d = 0; d < m->ndom; d++)
        for (cap_node *n = m->clist[d], *t; n; n = t) { t = n->next; free(n); }
    mx_init(m);
}

int mx_find_domain(const matrix_t *m, const char *name)
{
    for (int i = 0; i < m->ndom; i++) if (!strcmp(m->dname[i], name)) return i;
    return -1;
}

int mx_find_object(const matrix_t *m, const char *name)
{
    for (int i = 0; i < m->nobj; i++) if (!strcmp(m->oname[i], name)) return i;
    return -1;
}

int mx_add_object(matrix_t *m, const char *name)
{
    if (!name || !*name) return E_BADARG;
    if (mx_find_object(m, name) >= 0) return E_EXISTS;
    if (m->nobj >= MAX_OBJ) return E_NOSPACE;
    strncpy(m->oname[m->nobj], name, NAME_LEN - 1);
    return m->nobj++;
}

/* Every domain is also an object (textbook Fig. 17.5: domains can be the target of
 * the "switch" / "control" rights), so adding a domain adds a column "dom:NAME". */
int mx_add_domain(matrix_t *m, const char *name)
{
    if (!name || !*name) return E_BADARG;
    if (mx_find_domain(m, name) >= 0) return E_EXISTS;
    if (m->ndom >= MAX_DOM || m->nobj >= MAX_OBJ) return E_NOSPACE;
    int d = m->ndom++;
    strncpy(m->dname[d], name, NAME_LEN - 1);
    int o = m->nobj++;
    snprintf(m->oname[o], NAME_LEN, "dom:%.26s", name);
    m->obj_dom[o] = d;
    m->dom_obj[d] = o;
    return d;
}

/* ---------- cells -------------------------------------------------------------- */

/* Read through the column list: cost = length of the object's ACL.                */
rights_t mx_get(matrix_t *m, int d, int o)
{
    if (!ok_dom(m, d) || !ok_obj(m, o)) return 0;
    for (acl_node *n = m->acl[o]; n; n = n->next) {
        m->steps++;
        if (n->dom == d) return n->r;
    }
    return 0;
}

/* Read through the row list: cost = length of the domain's capability list.       */
rights_t mx_get_clist(matrix_t *m, int d, int o)
{
    if (!ok_dom(m, d) || !ok_obj(m, o)) return 0;
    for (cap_node *n = m->clist[d]; n; n = n->next) {
        m->steps++;
        if (n->obj == o) return n->r;
    }
    return 0;
}

/* Administrative replace of one cell (used to build the initial matrix).          */
int mx_set(matrix_t *m, int d, int o, rights_t r)
{
    if (!ok_dom(m, d) || !ok_obj(m, o)) return E_BADARG;
    r &= R_ALL;
    acl_put(m, d, o, r);
    clist_put(m, d, o, r);
    return OK;
}

/* "Can domain d perform operation(s) `need` on object o?"  A request for several
 * rights at once succeeds only if ALL of them are held; an empty request is a
 * caller bug and is denied.                                                        */
int mx_check_acl(matrix_t *m, int d, int o, rights_t need)
{
    return need && (mx_get(m, d, o) & need) == need;
}
int mx_check_clist(matrix_t *m, int d, int o, rights_t need)
{
    return need && (mx_get_clist(m, d, o) & need) == need;
}

/* The two lists must describe exactly the same set of cells.                       */
int mx_consistent(matrix_t *m)
{
    for (int o = 0; o < m->nobj; o++)
        for (acl_node *n = m->acl[o]; n; n = n->next)
            if (mx_get_clist(m, n->dom, o) != n->r) return 0;
    for (int d = 0; d < m->ndom; d++)
        for (cap_node *n = m->clist[d]; n; n = n->next)
            if (mx_get(m, d, n->obj) != n->r) return 0;
    return 1;
}

long mx_node_count(const matrix_t *m)
{
    long c = 0;
    for (int o = 0; o < m->nobj; o++) for (acl_node *n = m->acl[o]; n; n = n->next) c++;
    return c;
}

/* ---------- the three rules for changing the matrix (Section 17.5) -------------- */

/* COPY rule.  Domain `src` holds  right*  on `obj`; it may place `right` in the
 * cell (dst,obj) of the same column.  Three flavours from the textbook:
 *   COPY_LIMITED  dst gets plain `right`   (cannot copy it further)
 *   COPY_FULL     dst gets `right*`        (copy right propagates)
 *   COPY_TRANSFER dst gets `right*`, src loses both (the right MOVES).           */
int mx_copy(matrix_t *m, int src, int dst, int obj, rights_t right, enum copy_kind k)
{
    if (!ok_dom(m, src) || !ok_dom(m, dst) || !ok_obj(m, obj) || src == dst)
        return E_BADARG;
    if (right == 0 || (right & (right - 1)) || (right & ~R_BASE))
        return E_BADARG;                       /* exactly one of r, w, x             */
    rights_t have = mx_get(m, src, obj);
    if (!(have & STAR(right))) return E_DENIED;/* no copy right on this right        */
    rights_t dst_old = mx_get(m, dst, obj), add = right;
    if (k != COPY_LIMITED) add |= STAR(right);
    mx_set(m, dst, obj, dst_old | add);
    if (k == COPY_TRANSFER) mx_set(m, src, obj, have & ~(right | STAR(right)));
    return OK;
}

/* OWNER rule.  The owner of an object may add any right to / remove any right from
 * any cell in that object's column.                                                */
int mx_owner_grant(matrix_t *m, int actor, int dst, int obj, rights_t rights)
{
    if (!ok_dom(m, actor) || !ok_dom(m, dst) || !ok_obj(m, obj)) return E_BADARG;
    if (!(mx_get(m, actor, obj) & R_OWNER)) return E_DENIED;
    return mx_set(m, dst, obj, mx_get(m, dst, obj) | (rights & R_ALL));
}

int mx_owner_remove(matrix_t *m, int actor, int dst, int obj, rights_t rights)
{
    if (!ok_dom(m, actor) || !ok_dom(m, dst) || !ok_obj(m, obj)) return E_BADARG;
    if (!(mx_get(m, actor, obj) & R_OWNER)) return E_DENIED;
    return mx_set(m, dst, obj, mx_get(m, dst, obj) & ~rights);
}

/* CONTROL rule.  Only for objects that are domains.  If `actor` holds `control` on
 * the column dom:TARGET, it may delete rights from the ROW of TARGET.              */
int mx_control_remove(matrix_t *m, int actor, int target_dom, int obj, rights_t rights)
{
    if (!ok_dom(m, actor) || !ok_dom(m, target_dom) || !ok_obj(m, obj)) return E_BADARG;
    if (!(mx_get(m, actor, m->dom_obj[target_dom]) & R_CONTROL)) return E_DENIED;
    return mx_set(m, target_dom, obj, mx_get(m, target_dom, obj) & ~rights);
}

/* DOMAIN SWITCHING (Section 17.5, Fig. 17.5).  `mx_set_domain` places the simulated
 * process in an initial domain; `mx_switch` moves it from `cur_dom` to `target_dom`
 * iff `cur_dom` holds the `switch` right (`s`) on the object `dom:TARGET`.         */
int mx_set_domain(matrix_t *m, int dom)
{
    if (!ok_dom(m, dom)) return E_BADARG;
    m->cur_dom = dom;
    return OK;
}

int mx_switch(matrix_t *m, int target_dom)
{
    if (!ok_dom(m, m->cur_dom) || !ok_dom(m, target_dom)) return E_BADARG;
    if (m->cur_dom == target_dom) return OK;
    if (!mx_check_acl(m, m->cur_dom, m->dom_obj[target_dom], R_SWITCH)) return E_DENIED;
    m->cur_dom = target_dom;
    return OK;
}

/* ---------- queries used by the benchmark --------------------------------------- */

int mx_who_acl(matrix_t *m, int obj, int *out)      /* ACL: just walk one column   */
{
    int c = 0;
    for (acl_node *n = m->acl[obj]; n; n = n->next) { m->steps++; out[c++] = n->dom; }
    return c;
}

int mx_who_clist(matrix_t *m, int obj, int *out)    /* C-list: must visit every row */
{
    int c = 0;
    for (int d = 0; d < m->ndom; d++) {
        m->steps++;                                  /* look at the row head        */
        for (cap_node *n = m->clist[d]; n; n = n->next) {
            m->steps++;
            if (n->obj == obj) { out[c++] = d; break; }
        }
    }
    return c;
}

int mx_what_clist(matrix_t *m, int dom, int *out)   /* C-list: just walk one row    */
{
    int c = 0;
    for (cap_node *n = m->clist[dom]; n; n = n->next) { m->steps++; out[c++] = n->obj; }
    return c;
}

int mx_what_acl(matrix_t *m, int dom, int *out)     /* ACL: must visit every column */
{
    int c = 0;
    for (int o = 0; o < m->nobj; o++) {
        m->steps++;
        for (acl_node *n = m->acl[o]; n; n = n->next) {
            m->steps++;
            if (n->dom == dom) { out[c++] = o; break; }
        }
    }
    return c;
}

/* ---------- printing ------------------------------------------------------------ */

char *rights_str(rights_t r, char *buf)
{
    char *p = buf;
    static const struct { rights_t b; char c; } t[] =
        { {R_READ,'r'}, {R_WRITE,'w'}, {R_EXEC,'x'} };
    for (int i = 0; i < 3; i++) {
        if (r & t[i].b) { *p++ = t[i].c; if (r & STAR(t[i].b)) *p++ = '*'; }
    }
    if (r & R_OWNER)   *p++ = 'o';
    if (r & R_CONTROL) *p++ = 'c';
    if (r & R_SWITCH)  *p++ = 's';
    if (p == buf) *p++ = '-';
    *p = 0;
    return buf;
}

/* "r*w x" -> bits.  A '*' right after r/w/x sets the base right AND its copy bit. */
rights_t rights_parse(const char *s)
{
    rights_t r = 0;
    for (; *s; s++) {
        rights_t b = 0;
        switch (*s) {
        case 'r': b = R_READ;  break;
        case 'w': b = R_WRITE; break;
        case 'x': b = R_EXEC;  break;
        case 'o': r |= R_OWNER;   continue;
        case 'c': r |= R_CONTROL; continue;
        case 's': r |= R_SWITCH;  continue;
        default:  continue;                     /* spaces, commas, '-' are ignored */
        }
        r |= b;
        if (s[1] == '*') { r |= STAR(b); s++; }
    }
    return r;
}

/* Print the matrix as a table.  Empty "dom:" columns are skipped to stay narrow.  */
void mx_print(matrix_t *m, FILE *f)
{
    char buf[16];
    int cols[MAX_OBJ], nc = 0;
    for (int o = 0; o < m->nobj; o++)
        if (m->obj_dom[o] < 0 || m->acl[o]) cols[nc++] = o;
    fprintf(f, "%-10s", "");
    for (int i = 0; i < nc; i++) fprintf(f, "%-10s", m->oname[cols[i]]);
    fputc('\n', f);
    for (int d = 0; d < m->ndom; d++) {
        fprintf(f, "%-10s", m->dname[d]);
        for (int i = 0; i < nc; i++) {
            rights_t r = mx_get(m, d, cols[i]);
            fprintf(f, "%-10s", r ? rights_str(r, buf) : ".");
        }
        fputc('\n', f);
    }
}

void mx_print_acl(matrix_t *m, int o, FILE *f)
{
    char buf[16];
    if (!ok_obj(m, o)) return;
    fprintf(f, "ACL(%s):", m->oname[o]);
    for (acl_node *n = m->acl[o]; n; n = n->next)
        fprintf(f, " <%s, %s>", m->dname[n->dom], rights_str(n->r, buf));
    if (!m->acl[o]) fputs(" (empty)", f);
    fputc('\n', f);
}

void mx_print_clist(matrix_t *m, int d, FILE *f)
{
    char buf[16];
    if (!ok_dom(m, d)) return;
    fprintf(f, "C-list(%s):", m->dname[d]);
    for (cap_node *n = m->clist[d]; n; n = n->next)
        fprintf(f, " <%s, %s>", m->oname[n->obj], rights_str(n->r, buf));
    if (!m->clist[d]) fputs(" (empty)", f);
    fputc('\n', f);
}
