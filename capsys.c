/*
 * capsys.c - capability-based protection and the four revocation schemes of
 *            Section 17.7 "Revocation of Access Rights".
 *
 * A capability is an unforgeable token <object, rights> held by a domain.  In a
 * real OS the tokens live in kernel memory; here the array `caps` plays the role of
 * that protected memory and a "domain" can only name a capability by its index.
 *
 * The hard part is revoking: capabilities are spread over many domains (and may be
 * copied / delegated), so the OS cannot simply look in one place, as it can with
 * an ACL.  The four schemes make different trade-offs:
 *
 *   scheme       selective?  immediate?  partial?   revoke cost
 *   reacquire      yes         no (delay)  yes        O(#domains) + holders re-ask
 *   back-pointer   yes         yes         yes        O(#caps of the object)
 *   indirection    no*         yes         no         O(1)   (*per shared entry)
 *   key            no*         yes         no         O(1)   (*single master key)
 *
 * `policy[d][o]` is the object manager's own record of who is *entitled* to what.
 * Capabilities are checked without consulting it (that is their whole point), but
 * the reacquisition scheme asks it when a holder renews an expiring capability.
 */
#include "acm.h"
#include <stdlib.h>
#include <string.h>

#define POL(cs, d, o) ((cs)->policy[(size_t)(d) * MAX_OBJ + (o)])

static void *xrealloc(void *p, size_t n)
{
    p = realloc(p, n);
    if (!p) { fputs("out of memory\n", stderr); exit(2); }
    return p;
}

const char *cs_scheme_name(scheme_t s)
{
    switch (s) {
    case S_REACQUIRE: return "reacquire";
    case S_BACKPTR:   return "backptr";
    case S_INDIRECT:  return "indirect";
    default:          return "key";
    }
}

void cs_init(capsys_t *cs, scheme_t s, long lifetime)
{
    memset(cs, 0, sizeof *cs);
    cs->scheme   = s;
    cs->lifetime = lifetime > 0 ? lifetime : 10;
    cs->policy   = calloc((size_t)MAX_DOM * MAX_OBJ, sizeof(rights_t));
    if (!cs->policy) { fputs("out of memory\n", stderr); exit(2); }
    for (int i = 0; i < MAX_OBJ; i++) { cs->bp_head[i] = -1; cs->obj_ind[i] = -1; }
    cs->next_key = 12345u;
}

void cs_free(capsys_t *cs)
{
    free(cs->policy); free(cs->caps); free(cs->ind);
    memset(cs, 0, sizeof *cs);
}

void cs_sync(capsys_t *cs, int ndom, int nobj) { cs->ndom = ndom; cs->nobj = nobj; }

/* Fresh key values; the multiplier is odd so consecutive keys always differ, which
 * guarantees a rotated master key never equals the one it replaces.                */
static unsigned fresh_key(capsys_t *cs)
{
    do cs->next_key = cs->next_key * 1664525u + 1013904223u;
    while (cs->next_key == 0);
    return cs->next_key;
}

static int bad(const capsys_t *cs, int d, int o)
{
    (void)cs;
    return d < 0 || d >= MAX_DOM || o < 0 || o >= MAX_OBJ;
}

/* Append a new capability record; the arrays grow by doubling.                      */
static int new_cap(capsys_t *cs)
{
    if (cs->ncaps == cs->capcap) {
        cs->capcap = cs->capcap ? cs->capcap * 2 : 64;
        cs->caps = xrealloc(cs->caps, (size_t)cs->capcap * sizeof(cap_t));
    }
    cap_t *c = &cs->caps[cs->ncaps];
    memset(c, 0, sizeof *c);
    c->valid = 1; c->ind = -1; c->bp_next = -1; c->parent = -1;
    return cs->ncaps++;
}

/* The indirection entry shared by all capabilities of an object.  A new entry is
 * made when none exists yet, or when the old one was deleted permanently.           */
static int ind_entry(capsys_t *cs, int obj)
{
    int e = cs->obj_ind[obj];
    if (e >= 0 && !cs->ind[e].deleted) return e;
    if (cs->nind == cs->indcap) {
        cs->indcap = cs->indcap ? cs->indcap * 2 : 16;
        cs->ind = xrealloc(cs->ind, (size_t)cs->indcap * sizeof(ind_t));
    }
    cs->ind[cs->nind] = (ind_t){ obj, 1, 0 };
    return cs->obj_ind[obj] = cs->nind++;
}

/* Fill in the scheme-specific fields of a freshly created capability.               */
static void attach(capsys_t *cs, int id)
{
    cap_t *c = &cs->caps[id];
    switch (cs->scheme) {
    case S_REACQUIRE: c->expires = cs->clock + cs->lifetime; break;
    case S_BACKPTR:   c->bp_next = cs->bp_head[c->obj]; cs->bp_head[c->obj] = id; break;
    case S_INDIRECT:  c->ind = ind_entry(cs, c->obj); break;
    case S_KEY:
        if (!cs->master_key[c->obj]) cs->master_key[c->obj] = fresh_key(cs);
        c->key = cs->master_key[c->obj];
        break;
    }
}

/* ---------- creating capabilities ---------------------------------------------- */

/* The system gives `dom` a capability for `obj` (also records the entitlement).     */
int cs_grant(capsys_t *cs, int dom, int obj, rights_t r)
{
    if (bad(cs, dom, obj) || !(r &= R_BASE)) return E_BADARG;
    POL(cs, dom, obj) |= r;
    int id = new_cap(cs);
    cs->caps[id].holder = dom; cs->caps[id].obj = obj; cs->caps[id].r = r;
    attach(cs, id);
    return id;
}

/* A holder hands a (possibly weaker) copy of its capability to another domain.  This
 * is exactly what makes revocation hard: the copy lives somewhere the original
 * holder - and the OS - may not be looking.                                         */
int cs_delegate(capsys_t *cs, int capid, int from, int to, rights_t r)
{
    const char *why;
    if (bad(cs, to, 0) || !(r &= R_BASE)) return E_BADARG;
    if (!cs_check(cs, capid, from, r, &why)) return E_DENIED;   /* must hold >= r   */
    cap_t p = cs->caps[capid];                                  /* copy: array moves */
    POL(cs, to, p.obj) |= r;
    int id = new_cap(cs);
    cap_t *c = &cs->caps[id];
    c->holder = to; c->obj = p.obj; c->r = r; c->parent = capid;
    c->expires = p.expires; c->key = p.key; c->ind = p.ind;     /* same validity    */
    if (cs->scheme == S_BACKPTR) {                              /* join object list */
        c->bp_next = cs->bp_head[p.obj]; cs->bp_head[p.obj] = id;
    }
    return id;
}

/* ---------- using capabilities -------------------------------------------------- */

/* Would `dom` be allowed to perform `need` using capability `capid`?  *why explains
 * a refusal.  Note that the object manager's policy is NOT consulted - validity is
 * decided entirely by the token and the scheme-specific state.                      */
int cs_check(capsys_t *cs, int capid, int dom, rights_t need, const char **why)
{
    static const char *dummy;
    if (!why) why = &dummy;
    *why = "ok";
    if (capid < 0 || capid >= cs->ncaps) { *why = "no such capability"; return 0; }
    cap_t *c = &cs->caps[capid];
    if (c->holder != dom)  { *why = "not the holder"; return 0; }
    if (!need)             { *why = "empty request"; return 0; }
    switch (cs->scheme) {
    case S_REACQUIRE:
        if (!c->valid || cs->clock >= c->expires) { *why = "expired"; return 0; }
        break;
    case S_BACKPTR:
        if (!c->valid) { *why = "revoked (invalidated through back-pointer)"; return 0; }
        break;
    case S_INDIRECT:
        if (c->ind < 0 || cs->ind[c->ind].deleted) { *why = "indirection entry deleted"; return 0; }
        if (!cs->ind[c->ind].enabled) { *why = "indirection entry disabled"; return 0; }
        break;
    case S_KEY:
        if (c->key != cs->master_key[c->obj]) { *why = "stale key"; return 0; }
        break;
    }
    if ((c->r & need) != need) { *why = "insufficient rights"; return 0; }
    return 1;
}

void cs_tick(capsys_t *cs, long n) { if (n > 0) cs->clock += n; }

/* Reacquisition: the holder returns to the object manager before expiry.  The manager
 * consults its policy: the renewed capability carries only what is still permitted. */
int cs_reacquire(capsys_t *cs, int capid, int dom)
{
    if (cs->scheme != S_REACQUIRE) return E_UNSUPPORTED;
    if (capid < 0 || capid >= cs->ncaps || cs->caps[capid].holder != dom) return E_BADARG;
    cap_t *c = &cs->caps[capid];
    rights_t allowed = c->r & POL(cs, dom, c->obj);
    if (!allowed) { c->valid = 0; return E_DENIED; }            /* entitlement gone  */
    c->r = allowed;
    c->expires = cs->clock + cs->lifetime;
    return OK;
}

/* ---------- revoking ------------------------------------------------------------ */

/* Revoke rights `rmask` on object `obj` held by `holder` (-1 = every holder).
 * Return value: number of records changed (caps, table entries or policy cells),
 * or a negative error.  `permanent` only matters to the indirection scheme.        */
int cs_revoke(capsys_t *cs, int obj, int holder, rights_t rmask, int permanent)
{
    if (bad(cs, holder < 0 ? 0 : holder, obj)) return E_BADARG;
    rmask &= R_BASE;
    if (!rmask) return E_BADARG;
    int n = 0;
    cs->steps = 0;

    /* Refuse BEFORE touching any state, so an unsupported request has no effect.    */
    if ((cs->scheme == S_INDIRECT || cs->scheme == S_KEY) && (holder >= 0 || rmask != R_BASE))
        return E_UNSUPPORTED;

    /* The manager's entitlement record is always updated first.                     */
    for (int d = 0; d < cs->ndom; d++) {
        if (holder >= 0 && d != holder) continue;
        if (POL(cs, d, obj) & rmask) { POL(cs, d, obj) &= ~rmask; if (cs->scheme == S_REACQUIRE) n++; }
        cs->steps += (cs->scheme == S_REACQUIRE);               /* scan is the cost  */
    }

    switch (cs->scheme) {
    case S_REACQUIRE:
        /* Nothing is pushed to the holders: their tokens simply die at expiry and the
         * renewal request will be refused (or shrunk).  Hence revocation is DELAYED.  */
        return n;

    case S_BACKPTR:
        /* Follow the object's back-pointer list and edit every capability on it.     */
        for (int id = cs->bp_head[obj]; id >= 0; id = cs->caps[id].bp_next) {
            cap_t *c = &cs->caps[id];
            cs->steps++;
            if (!c->valid || (holder >= 0 && c->holder != holder)) continue;
            if (!(c->r & rmask)) continue;
            c->r &= ~rmask;
            if (!c->r) c->valid = 0;
            n++;
        }
        return n;

    case S_INDIRECT: {
        /* All capabilities of an object share one table entry, so we can only cut
         * them all at once and cannot remove a subset of the rights.                 */
        if (holder >= 0 || rmask != R_BASE) return E_UNSUPPORTED;
        int e = cs->obj_ind[obj];
        if (e < 0 || cs->ind[e].deleted) return 0;
        cs->ind[e].enabled = 0;
        if (permanent) cs->ind[e].deleted = 1;
        cs->steps = 1;
        return 1;
    }

    default: /* S_KEY */
        /* Changing the object's master key makes every outstanding key stale at once.*/
        if (holder >= 0 || rmask != R_BASE) return E_UNSUPPORTED;
        if (!cs->master_key[obj]) return 0;
        cs->master_key[obj] = fresh_key(cs);
        cs->steps = 1;
        return 1;
    }
}

/* Temporary revocation can be undone only if the revoked state is still reversible:
 * a disabled (not deleted) indirection entry can simply be switched on again.        */
int cs_restore(capsys_t *cs, int obj)
{
    if (bad(cs, 0, obj)) return E_BADARG;
    if (cs->scheme != S_INDIRECT) return E_UNSUPPORTED;
    int e = cs->obj_ind[obj];
    if (e < 0 || cs->ind[e].deleted) return E_DENIED;
    cs->ind[e].enabled = 1;
    return OK;
}

void cs_print(capsys_t *cs, const matrix_t *m, FILE *f)
{
    char buf[16];
    fprintf(f, "capability system [scheme=%s, clock=%ld]\n", cs_scheme_name(cs->scheme), cs->clock);
    for (int i = 0; i < cs->ncaps; i++) {
        const cap_t *c = &cs->caps[i];
        const char *state = "live";
        const char *why;
        if (!cs_check(cs, i, c->holder, c->r ? c->r : R_READ, &why)) state = why;
        fprintf(f, "  cap#%-3d holder=%-8s obj=%-8s rights=%-5s parent=%-3d %s\n", i,
                m->dname[c->holder], m->oname[c->obj], rights_str(c->r, buf), c->parent, state);
    }
}
