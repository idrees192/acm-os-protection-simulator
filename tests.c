/*
 * tests.c - automated test-suite (run with  ./acm test).
 *
 * Groups:  1 matrix basics   2 copy rule   3 owner rule   4 control rule
 *          5 domain switching (switch right on dom:TARGET)
 *          6 randomised ACL/C-list consistency against a dense reference matrix
 *          7-10 one group per revocation scheme
 */
#include "acm.h"
#include <stdlib.h>
#include <string.h>

static int passed = 0, failed = 0;

#define CHECK(cond, msg) do { if (cond) passed++; else { failed++; \
    printf("  FAIL  %s  (line %d)\n", msg, __LINE__); } } while (0)

static matrix_t M;

/* Textbook-style example: 4 domains, 3 files and a printer.                         */
static void setup(void)
{
    mx_init(&M);
    mx_add_domain(&M, "D1"); mx_add_domain(&M, "D2");
    mx_add_domain(&M, "D3"); mx_add_domain(&M, "D4");
    mx_add_object(&M, "F1"); mx_add_object(&M, "F2");
    mx_add_object(&M, "F3"); mx_add_object(&M, "printer");
}
#define D(n) mx_find_domain(&M, n)
#define O(n) mx_find_object(&M, n)

static void t_basics(void)
{
    puts("[1] matrix basics");
    setup();
    mx_set(&M, D("D1"), O("F1"), R_READ);
    mx_set(&M, D("D4"), O("F1"), R_READ | R_WRITE);
    CHECK(mx_check_acl(&M, D("D1"), O("F1"), R_READ), "D1 may read F1 (ACL)");
    CHECK(mx_check_clist(&M, D("D1"), O("F1"), R_READ), "D1 may read F1 (C-list)");
    CHECK(!mx_check_acl(&M, D("D1"), O("F1"), R_WRITE), "D1 may not write F1");
    CHECK(mx_check_acl(&M, D("D4"), O("F1"), R_READ | R_WRITE), "D4 read+write together");
    CHECK(!mx_check_acl(&M, D("D1"), O("F1"), R_READ | R_WRITE), "read+write needs BOTH");
    CHECK(!mx_check_acl(&M, D("D2"), O("F1"), R_READ), "empty cell denies");
    CHECK(!mx_check_acl(&M, D("D1"), O("F1"), 0), "empty request denied");
    CHECK(!mx_check_acl(&M, 99, O("F1"), R_READ), "bad domain index denied");
    CHECK(!mx_check_clist(&M, D("D1"), 9999, R_READ), "bad object index denied");
    CHECK(mx_set(&M, 99, 0, R_READ) == E_BADARG, "set with bad index -> E_BADARG");
    CHECK(mx_add_domain(&M, "D1") == E_EXISTS, "duplicate domain rejected");
    CHECK(mx_add_object(&M, "F1") == E_EXISTS, "duplicate object rejected");
    mx_set(&M, D("D1"), O("F1"), 0);                      /* delete the cell          */
    CHECK(!mx_check_acl(&M, D("D1"), O("F1"), R_READ), "cell cleared -> denied");
    CHECK(M.acl[O("F1")] && !M.acl[O("F1")]->next, "ACL keeps only D4 after clear");
    CHECK(mx_consistent(&M), "views consistent");
    CHECK(rights_parse("r*w") == (R_READ | STAR(R_READ) | R_WRITE), "parse r*w");
    char b[16];
    CHECK(!strcmp(rights_str(R_READ | STAR(R_READ) | R_OWNER, b), "r*o"), "print r*o");
    CHECK(!strcmp(rights_str(0, b), "-"), "print empty");
    mx_free(&M);
}

static void t_copy(void)
{
    puts("[2] copy rule  (r* = right to copy r)");
    setup();
    int d1 = D("D1"), d2 = D("D2"), d3 = D("D3"), f1 = O("F1");
    mx_set(&M, d1, f1, rights_parse("r*"));
    CHECK(mx_copy(&M, d1, d2, f1, R_READ, COPY_LIMITED) == OK, "limited copy allowed");
    CHECK(mx_get(&M, d2, f1) == R_READ, "D2 got plain r (no star)");
    CHECK(mx_copy(&M, d2, d3, f1, R_READ, COPY_LIMITED) == E_DENIED, "D2 cannot copy further");
    CHECK(mx_copy(&M, d1, d3, f1, R_READ, COPY_FULL) == OK, "full copy allowed");
    CHECK(mx_get(&M, d3, f1) == rights_parse("r*"), "D3 got r*");
    CHECK(mx_copy(&M, d3, d2, f1, R_READ, COPY_FULL) == OK, "D3 can copy r* onward");
    CHECK(mx_get(&M, d2, f1) == rights_parse("r*"), "D2 upgraded to r*");
    CHECK(mx_copy(&M, d1, d2, f1, R_WRITE, COPY_FULL) == E_DENIED, "cannot copy a right never held");
    mx_set(&M, d1, f1, rights_parse("r*"));
    CHECK(mx_copy(&M, d1, d2, O("F2"), R_READ, COPY_FULL) == E_DENIED,
          "copy right is per column (F2 untouched)");
    CHECK(mx_copy(&M, d1, d1, f1, R_READ, COPY_FULL) == E_BADARG, "copy to self rejected");
    CHECK(mx_copy(&M, d1, d2, f1, R_READ | R_WRITE, COPY_FULL) == E_BADARG, "two rights at once rejected");
    CHECK(mx_copy(&M, d1, d2, f1, 0, COPY_FULL) == E_BADARG, "no right rejected");
    CHECK(mx_copy(&M, d1, d2, f1, R_OWNER, COPY_FULL) == E_BADARG, "cannot copy 'owner'");
    /* transfer: the right moves */
    mx_set(&M, d1, f1, rights_parse("w*"));
    mx_set(&M, d2, f1, 0);
    CHECK(mx_copy(&M, d1, d2, f1, R_WRITE, COPY_TRANSFER) == OK, "transfer allowed");
    CHECK(mx_get(&M, d1, f1) == 0, "source lost the right (cell empty)");
    CHECK(mx_get(&M, d2, f1) == rights_parse("w*"), "destination holds w*");
    CHECK(mx_consistent(&M), "views consistent after copies");
    mx_free(&M);
}

static void t_owner(void)
{
    puts("[3] owner rule");
    setup();
    int d1 = D("D1"), d2 = D("D2"), d3 = D("D3"), f2 = O("F2");
    mx_set(&M, d1, f2, R_OWNER);
    CHECK(mx_owner_grant(&M, d1, d2, f2, R_READ | R_WRITE) == OK, "owner grants r,w");
    CHECK(mx_check_acl(&M, d2, f2, R_READ | R_WRITE), "D2 can now read+write F2");
    CHECK(mx_owner_remove(&M, d1, d2, f2, R_WRITE) == OK, "owner removes w");
    CHECK(mx_get(&M, d2, f2) == R_READ, "only r remains");
    CHECK(mx_owner_grant(&M, d2, d3, f2, R_READ) == E_DENIED, "non-owner cannot grant");
    CHECK(mx_owner_remove(&M, d3, d2, f2, R_READ) == E_DENIED, "non-owner cannot remove");
    CHECK(mx_owner_grant(&M, d1, d3, O("F1"), R_READ) == E_DENIED, "ownership is per object");
    CHECK(mx_owner_remove(&M, d1, d1, f2, R_OWNER) == OK && mx_get(&M, d1, f2) == 0,
          "owner may even remove its own ownership");
    CHECK(mx_owner_grant(&M, d1, d3, f2, R_READ) == E_DENIED, "ex-owner is powerless");
    CHECK(mx_consistent(&M), "views consistent");
    mx_free(&M);
}

static void t_control(void)
{
    puts("[4] control rule");
    setup();
    int d1 = D("D1"), d2 = D("D2"), d3 = D("D3"), f1 = O("F1");
    mx_set(&M, d1, M.dom_obj[d2], R_CONTROL);              /* D1 controls D2          */
    mx_set(&M, d2, f1, R_READ | R_WRITE);
    CHECK(mx_control_remove(&M, d1, d2, f1, R_WRITE) == OK, "controller strips w from D2's row");
    CHECK(mx_get(&M, d2, f1) == R_READ, "D2 keeps r");
    CHECK(mx_control_remove(&M, d3, d2, f1, R_READ) == E_DENIED, "no control right -> denied");
    CHECK(mx_control_remove(&M, d2, d1, f1, R_READ) == E_DENIED, "control is not symmetric");
    CHECK(mx_control_remove(&M, d1, 77, f1, R_READ) == E_BADARG, "bad target domain");
    CHECK(mx_consistent(&M), "views consistent");
    mx_free(&M);
}

static void t_switch(void)
{
    puts("[5] domain switching  (switch right 's' on dom:TARGET)");
    setup();
    int d1 = D("D1"), d2 = D("D2"), d3 = D("D3"), d4 = D("D4");
    int f1 = O("F1"), f2 = O("F2"), pr = O("printer");
    char b[16];
    CHECK(rights_parse("s") == R_SWITCH, "parse 's' -> R_SWITCH");
    CHECK(!strcmp(rights_str(R_CONTROL | R_SWITCH, b), "cs"), "print 'cs'");
    CHECK(M.cur_dom == -1, "no active domain initially");
    CHECK(mx_switch(&M, d1) == E_BADARG, "switch without active domain -> E_BADARG");
    CHECK(mx_set_domain(&M, 99) == E_BADARG, "enter bad domain -> E_BADARG");

    /* Textbook Fig. 17.5: D1->D2, D2->D3, D2->D4, D3->D4, D4->D1 */
    mx_set(&M, d1, f1, R_READ);
    mx_set(&M, d2, pr, R_WRITE);
    mx_set(&M, d3, f2, R_READ);
    mx_set(&M, d4, f1, R_READ | R_WRITE);
    mx_set(&M, d1, M.dom_obj[d2], R_SWITCH);
    mx_set(&M, d2, M.dom_obj[d3], R_SWITCH);
    mx_set(&M, d2, M.dom_obj[d4], R_SWITCH);
    mx_set(&M, d3, M.dom_obj[d4], R_SWITCH);
    mx_set(&M, d4, M.dom_obj[d1], R_SWITCH);

    CHECK(mx_set_domain(&M, d1) == OK && M.cur_dom == d1, "enter D1");
    CHECK(mx_check_acl(&M, M.cur_dom, f1, R_READ) && !mx_check_acl(&M, M.cur_dom, pr, R_WRITE),
          "in D1: can read F1, cannot write printer");
    CHECK(mx_switch(&M, d3) == E_DENIED && M.cur_dom == d1, "D1 -> D3 denied (no switch right)");
    CHECK(mx_switch(&M, d2) == OK && M.cur_dom == d2, "D1 -> D2 allowed");
    CHECK(mx_check_acl(&M, M.cur_dom, pr, R_WRITE) && !mx_check_acl(&M, M.cur_dom, f1, R_READ),
          "in D2: gained printer write, lost F1 read");
    CHECK(mx_switch(&M, d1) == E_DENIED && M.cur_dom == d2, "switch is not symmetric (D2 -> D1 denied)");
    CHECK(mx_switch(&M, d2) == OK && M.cur_dom == d2, "switch to current domain is a no-op");
    CHECK(mx_switch(&M, d3) == OK && M.cur_dom == d3, "D2 -> D3 allowed");
    CHECK(mx_check_clist(&M, M.cur_dom, f2, R_READ), "in D3: can read F2");
    CHECK(mx_switch(&M, d4) == OK && M.cur_dom == d4, "D3 -> D4 allowed");
    CHECK(mx_switch(&M, d1) == OK && M.cur_dom == d1, "D4 -> D1 cycle completes");
    CHECK(mx_switch(&M, 77) == E_BADARG && M.cur_dom == d1, "bad target domain rejected");

    /* Revoking the switch right via control immediately prevents switching */
    mx_set(&M, d4, M.dom_obj[d1], R_SWITCH | R_CONTROL);
    CHECK(mx_control_remove(&M, d4, d1, M.dom_obj[d2], R_SWITCH) == OK,
          "controller strips switch right from D1");
    CHECK(mx_switch(&M, d2) == E_DENIED && M.cur_dom == d1, "D1 -> D2 now denied after revocation");
    CHECK(mx_consistent(&M), "views consistent after domain switching");
    mx_free(&M);
}

/* Random sequence of set()s checked against a dense D x O array.  This is the test
 * that would catch an ACL / C-list synchronisation bug.                             */
static void t_fuzz(void)
{
    puts("[6] randomised consistency (20000 random updates vs dense reference)");
    enum { ND = 30, NO = 40 };
    static rights_t ref[ND][NO];
    matrix_t m; mx_init(&m); char nm[16];
    for (int i = 0; i < ND; i++) { snprintf(nm, sizeof nm, "d%d", i); mx_add_domain(&m, nm); }
    for (int i = 0; i < NO; i++) { snprintf(nm, sizeof nm, "o%d", i); mx_add_object(&m, nm); }
    unsigned s = 7; int bad = 0;
    for (int i = 0; i < 20000; i++) {
        s = s * 1103515245u + 12345u;
        int d = (s >> 8) % ND, o = ND + (s >> 14) % NO;
        rights_t r = (s >> 20) % 5 == 0 ? 0 : (s >> 4) & 0x3F;     /* 20% deletions   */
        mx_set(&m, d, o, r); ref[d][o - ND] = r;
    }
    for (int d = 0; d < ND; d++)
        for (int o = 0; o < NO; o++)
            if (mx_get(&m, d, ND + o) != ref[d][o] || mx_get_clist(&m, d, ND + o) != ref[d][o]) bad++;
    CHECK(bad == 0, "every cell equals the reference through BOTH views");
    CHECK(mx_consistent(&m), "mx_consistent() agrees");
    long nz = 0;
    for (int d = 0; d < ND; d++) for (int o = 0; o < NO; o++) nz += ref[d][o] != 0;
    CHECK(nz == mx_node_count(&m), "no leaked / duplicate list nodes");
    int out[MAX_OBJ + MAX_DOM];
    int a = mx_who_acl(&m, ND + 3, out), c = mx_who_clist(&m, ND + 3, out);
    CHECK(a == c, "who-can-access: ACL and C-list give the same count");
    a = mx_what_acl(&m, 5, out); c = mx_what_clist(&m, 5, out);
    CHECK(a == c, "what-can-access: ACL and C-list give the same count");
    mx_free(&m);
}

/* ---- capability schemes --------------------------------------------------------- */
enum { ALICE, BOB, CAROL };                    /* capability-test domains 0..2    */
#define FILE_A 0
#define FILE_B 1

static void cs_new(capsys_t *cs, scheme_t s, long life)
{
    cs_init(cs, s, life); cs_sync(cs, 3, 2);
}

static void common_checks(scheme_t s)
{
    capsys_t cs; cs_new(&cs, s, 10);
    const char *why;
    int c = cs_grant(&cs, ALICE, FILE_A, R_READ | R_WRITE);
    CHECK(c >= 0, "grant works");
    CHECK(cs_check(&cs, c, ALICE, R_READ, &why), "holder may read");
    CHECK(cs_check(&cs, c, ALICE, R_READ | R_WRITE, &why), "holder may read+write");
    CHECK(!cs_check(&cs, c, BOB, R_READ, &why), "other domain cannot use the token");
    CHECK(!cs_check(&cs, c, ALICE, R_EXEC, &why) && !strcmp(why, "insufficient rights"), "no x right");
    CHECK(!cs_check(&cs, 999, ALICE, R_READ, &why), "forged capability id rejected");
    CHECK(!cs_check(&cs, c, ALICE, 0, &why), "empty request rejected");
    CHECK(cs_grant(&cs, ALICE, FILE_A, 0) == E_BADARG, "grant of no rights rejected");
    CHECK(cs_grant(&cs, -1, FILE_A, R_READ) == E_BADARG, "grant to bad domain rejected");
    int d = cs_delegate(&cs, c, ALICE, BOB, R_READ);
    CHECK(d >= 0 && cs_check(&cs, d, BOB, R_READ, &why), "delegated copy works");
    CHECK(!cs_check(&cs, d, BOB, R_WRITE, &why), "delegation cannot amplify rights");
    CHECK(cs_delegate(&cs, c, ALICE, BOB, R_EXEC) == E_DENIED, "cannot delegate right not held");
    CHECK(cs_delegate(&cs, c, CAROL, BOB, R_READ) == E_DENIED, "cannot delegate someone else's cap");
    CHECK(cs_revoke(&cs, FILE_B, -1, R_BASE, 1) >= 0 || s == S_INDIRECT || s == S_KEY,
          "revoking an object nobody holds is harmless");
    CHECK(cs_revoke(&cs, FILE_A, -1, 0, 1) == E_BADARG, "revoking no rights rejected");
    CHECK(cs_revoke(&cs, 99999, -1, R_BASE, 1) == E_BADARG, "bad object rejected");
    cs_free(&cs);
}

static void t_reacquire(void)
{
    puts("[7] scheme: reacquisition (lifetime 10)");
    common_checks(S_REACQUIRE);
    capsys_t cs; cs_new(&cs, S_REACQUIRE, 10); const char *why;
    int a = cs_grant(&cs, ALICE, FILE_A, R_READ | R_WRITE);
    int b = cs_grant(&cs, BOB, FILE_A, R_READ);
    cs_revoke(&cs, FILE_A, ALICE, R_BASE, 1);
    CHECK(cs_check(&cs, a, ALICE, R_READ, &why), "DELAYED: revoked cap still works before expiry");
    cs_tick(&cs, 9);
    CHECK(cs_check(&cs, a, ALICE, R_READ, &why), "...still works at t=9");
    CHECK(cs_reacquire(&cs, a, ALICE) == E_DENIED, "renewal refused: entitlement gone");
    cs_tick(&cs, 1);
    CHECK(!cs_check(&cs, a, ALICE, R_READ, &why) && !strcmp(why, "expired"), "dead at t=10");
    CHECK(cs_reacquire(&cs, b, BOB) == OK, "SELECTIVE: Bob's renewal succeeds");
    cs_tick(&cs, 9);
    CHECK(cs_check(&cs, b, BOB, R_READ, &why), "Bob's renewed cap lives on");
    cs_tick(&cs, 1);
    CHECK(!cs_check(&cs, b, BOB, R_READ, &why), "...until the next expiry");
    /* partial revocation: shrink rights on renewal */
    int c = cs_grant(&cs, CAROL, FILE_B, R_READ | R_WRITE);
    cs_revoke(&cs, FILE_B, CAROL, R_WRITE, 1);
    CHECK(cs_reacquire(&cs, c, CAROL) == OK, "partial: renewal granted");
    CHECK(cs_check(&cs, c, CAROL, R_READ, &why) && !cs_check(&cs, c, CAROL, R_WRITE, &why),
          "partial: renewed cap lost only write");
    CHECK(cs_reacquire(&cs, c, BOB) == E_BADARG, "only the holder may renew");
    cs_free(&cs);
}

static void t_backptr(void)
{
    puts("[8] scheme: back-pointers");
    common_checks(S_BACKPTR);
    capsys_t cs; cs_new(&cs, S_BACKPTR, 10); const char *why;
    int a = cs_grant(&cs, ALICE, FILE_A, R_READ | R_WRITE);
    int b = cs_grant(&cs, BOB, FILE_A, R_READ);
    int bc = cs_delegate(&cs, b, BOB, CAROL, R_READ);       /* Bob -> Carol copy       */
    int a2 = cs_grant(&cs, ALICE, FILE_B, R_READ);
    int n = cs_revoke(&cs, FILE_A, ALICE, R_BASE, 1);
    CHECK(n == 1, "selective revoke touches exactly Alice's cap");
    CHECK(!cs_check(&cs, a, ALICE, R_READ, &why), "IMMEDIATE: Alice cut off at once");
    CHECK(cs_check(&cs, b, BOB, R_READ, &why), "Bob unaffected");
    CHECK(cs_check(&cs, bc, CAROL, R_READ, &why), "Carol's delegated copy unaffected");
    CHECK(cs_check(&cs, a2, ALICE, R_READ, &why), "Alice's cap on ANOTHER object unaffected");
    cs_revoke(&cs, FILE_A, -1, R_WRITE, 1);
    CHECK(cs_check(&cs, b, BOB, R_READ, &why), "partial (w) revoke leaves r intact");
    cs_revoke(&cs, FILE_A, -1, R_READ, 1);
    CHECK(!cs_check(&cs, b, BOB, R_READ, &why) && !cs_check(&cs, bc, CAROL, R_READ, &why),
          "general revoke kills Bob's cap AND the delegated copy");
    CHECK(cs_revoke(&cs, FILE_A, -1, R_BASE, 1) == 0, "revoking twice is idempotent (0 changes)");
    int a3 = cs_grant(&cs, ALICE, FILE_A, R_READ);
    CHECK(cs_check(&cs, a3, ALICE, R_READ, &why), "fresh grant after revocation is fine");
    /* partial revoke strips only some rights */
    int e = cs_grant(&cs, BOB, FILE_B, R_READ | R_WRITE);
    cs_revoke(&cs, FILE_B, BOB, R_WRITE, 1);
    CHECK(cs_check(&cs, e, BOB, R_READ, &why) && !cs_check(&cs, e, BOB, R_WRITE, &why),
          "partial revoke keeps read, removes write");
    /* growth beyond the initial array */
    for (int i = 0; i < 5000; i++) cs_grant(&cs, i % 3, FILE_B, R_READ);
    CHECK(cs_revoke(&cs, FILE_B, -1, R_BASE, 1) > 5000, "5000+ capabilities revoked in one call");
    cs_free(&cs);
}

static void t_indirect(void)
{
    puts("[9] scheme: indirection (global table)");
    common_checks(S_INDIRECT);
    capsys_t cs; cs_new(&cs, S_INDIRECT, 10); const char *why;
    int a = cs_grant(&cs, ALICE, FILE_A, R_READ);
    int b = cs_grant(&cs, BOB, FILE_A, R_READ);
    int bc = cs_delegate(&cs, b, BOB, CAROL, R_READ);
    int o2 = cs_grant(&cs, ALICE, FILE_B, R_READ);
    CHECK(cs_revoke(&cs, FILE_A, ALICE, R_BASE, 1) == E_UNSUPPORTED, "NOT selective: per-holder revoke refused");
    CHECK(cs_check(&cs, a, ALICE, R_READ, &why), "refused revoke changed nothing");
    CHECK(cs_revoke(&cs, FILE_A, -1, R_WRITE, 1) == E_UNSUPPORTED, "NOT partial: rights subset refused");
    CHECK(cs_revoke(&cs, FILE_A, -1, R_BASE, 0) == 1, "temporary revoke: ONE table entry changed");
    CHECK(!cs_check(&cs, a, ALICE, R_READ, &why) && !cs_check(&cs, b, BOB, R_READ, &why) &&
          !cs_check(&cs, bc, CAROL, R_READ, &why), "IMMEDIATE: all holders + copies dead");
    CHECK(cs_check(&cs, o2, ALICE, R_READ, &why), "other object unaffected");
    CHECK(cs.steps == 1, "cost is O(1): one entry touched");
    CHECK(cs_restore(&cs, FILE_A) == OK, "temporary revocation can be undone");
    CHECK(cs_check(&cs, a, ALICE, R_READ, &why) && cs_check(&cs, bc, CAROL, R_READ, &why),
          "after restore the SAME old capabilities work again");
    CHECK(cs_revoke(&cs, FILE_A, -1, R_BASE, 1) == 1, "permanent revoke");
    CHECK(cs_restore(&cs, FILE_A) == E_DENIED, "permanent revoke cannot be undone");
    CHECK(!cs_check(&cs, a, ALICE, R_READ, &why) && !strcmp(why, "indirection entry deleted"), "reason reported");
    int a2 = cs_grant(&cs, ALICE, FILE_A, R_READ);
    CHECK(cs_check(&cs, a2, ALICE, R_READ, &why) && !cs_check(&cs, a, ALICE, R_READ, &why),
          "new grant uses a NEW entry; old caps stay dead");
    CHECK(cs_reacquire(&cs, a, ALICE) == E_UNSUPPORTED, "reacquire not meaningful here");
    cs_free(&cs);
}

static void t_key(void)
{
    puts("[10] scheme: keys (master key per object)");
    common_checks(S_KEY);
    capsys_t cs; cs_new(&cs, S_KEY, 10); const char *why;
    int a = cs_grant(&cs, ALICE, FILE_A, R_READ);
    int b = cs_grant(&cs, BOB, FILE_A, R_READ);
    int bc = cs_delegate(&cs, b, BOB, CAROL, R_READ);
    int o2 = cs_grant(&cs, ALICE, FILE_B, R_READ);
    unsigned old = cs.master_key[FILE_A];
    CHECK(cs_revoke(&cs, FILE_A, BOB, R_BASE, 1) == E_UNSUPPORTED, "NOT selective");
    CHECK(cs.master_key[FILE_A] == old, "refused revoke did not change the key");
    CHECK(cs_revoke(&cs, FILE_A, -1, R_READ, 1) == E_UNSUPPORTED, "NOT partial");
    CHECK(cs_revoke(&cs, FILE_A, -1, R_BASE, 1) == 1, "rotate the master key");
    CHECK(cs.master_key[FILE_A] != old, "new key differs from old");
    CHECK(!cs_check(&cs, a, ALICE, R_READ, &why) && !strcmp(why, "stale key"), "IMMEDIATE: stale key");
    CHECK(!cs_check(&cs, b, BOB, R_READ, &why) && !cs_check(&cs, bc, CAROL, R_READ, &why),
          "delegated copy dies too");
    CHECK(cs_check(&cs, o2, ALICE, R_READ, &why), "other object unaffected");
    CHECK(cs.steps == 1, "cost is O(1)");
    CHECK(cs_restore(&cs, FILE_A) == E_UNSUPPORTED, "old key is gone: not reversible");
    int a2 = cs_grant(&cs, ALICE, FILE_A, R_READ);
    CHECK(cs_check(&cs, a2, ALICE, R_READ, &why), "re-grant carries the new key");
    CHECK(cs_revoke(&cs, FILE_B, -1, R_BASE, 1) == 1 && cs_revoke(&cs, FILE_B, -1, R_BASE, 1) == 1,
          "repeated rotation keeps working");
    cs_free(&cs);
}

int run_tests(void)
{
    t_basics(); t_copy(); t_owner(); t_control(); t_switch(); t_fuzz();
    t_reacquire(); t_backptr(); t_indirect(); t_key();
    printf("\n%d checks passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}
