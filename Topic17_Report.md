# CS-330 Operating Systems — Semester Project Report

---

<div align="center">

## Topic 17: Access Matrix, Capabilities and Revocation

**Course:** CS-330 Operating Systems  
**Department / Batch:** BS Artificial Intelligence — 2024  
**Campus:** National University of Sciences and Technology (NUST), Balochistan Campus (NBC)  

**Group Serial No.:** 3  

| Role | Name | Registration No. |
|---|---|---|
| Group Member 1 | Rija Faisal Rao | 509132 |
| Group Member 2 | Muhammad Idress Khan | 511495 |

**Course Instructor:** Dr. Sana Nasim  
**Lab Engineer:** Mr. Muhammad Ali  

</div>

---
*(Insert a Page Break here when formatting in Microsoft Word before exporting to `Topic17_Report.pdf`.)*

## 1. Introduction

Modern multi-user and multiprogramming operating systems host hundreds of concurrent processes sharing files, memory segments, sockets, devices, and kernel services. Without a systematic mechanism to govern which execution context may perform which operation on which resource, a single compromised or buggy process could corrupt user data, tamper with system binaries, or escalate privileges across the entire machine. At the core of operating system protection is the **Principle of Least Privilege**: every program and user should operate using only the minimum set of rights necessary to complete its task, and those rights should be dynamically adjustable as execution progresses.

Static permission models—such as coarse-grained owner/group/other bits—cannot easily express fine-grained delegation, temporary sharing, or controlled revocation across arbitrary processes. To address this, Silberschatz, Galvin, and Gagne formalize protection around the **Access Matrix** abstraction and **Capability-Based Systems**. The Access Matrix provides a clean mathematical separation between *policy* (which domain holds which rights) and *mechanism* (how the kernel stores and enforces those rights).

This project implements a complete, self-contained user-space simulation of the Access Matrix and capability protection mechanisms in standard C11 (`acm`). Specifically, our system:
1. Stores a sparse Access Matrix simultaneously in two synchronized views—**Access Control Lists (ACLs)** by column and **Capability Lists (C-lists)** by row—and verifies their equivalence on every operation.
2. Enforces dynamic matrix modification rules from Chapter 17: **Copy** (`*` with limited, full, and transfer variants), **Owner**, and **Control** (treating domains themselves as protected objects `dom:NAME`).
3. Models an unforgeable **Capability System** supporting attenuated delegation and all four textbook revocation strategies: **Reacquisition**, **Back-pointers**, **Indirection**, and **Keys**.
4. Provides an interactive/batch **script interpreter**, a **187-check automated test suite** (including domain switching and a 20,000-operation randomized differential fuzz test), and a **microbenchmark suite** quantifying time and step-count trade-offs across up to 100,000 capabilities.

---

## 2. Background

Our implementation is grounded in *Operating System Concepts* (10th Edition) by Silberschatz, Galvin, and Gagne, Chapter 17 (*Protection*), specifically Sections 17.4 through 17.7 (and Section 17.10 on Capability-Based Systems).

### 2.1 Protection Domains (Section 17.4)

An operating system consists of a collection of **objects**—hardware entities (CPU, memory segments, printers) and software entities (files, programs, semaphores)—each uniquely named and accessible only through well-defined operations. A **protection domain** defines the set of objects and the types of operations that processes executing within that domain may invoke. Formally, a domain is a collection of *access rights*, represented as ordered pairs:

$$\text{Access Right} = \langle \text{object-name}, \text{rights-set} \rangle$$

where $\text{rights-set}$ is a subset of all valid operations on that object (for example, `read`, `write`, `execute`). Domains need not be disjoint; multiple domains may hold overlapping rights to the same object. Furthermore, a process may switch from one domain to another during execution if the current domain holds the appropriate switching right on the target domain—meaning domains themselves are objects in the protection system.

### 2.2 The Access Matrix and Dynamic Rules (Section 17.5)

The system-wide protection state is modeled conceptually as an **Access Matrix** $M$:
- **Rows** represent protection domains ($D_1, D_2, \dots, D_m$).
- **Columns** represent objects ($O_1, O_2, \dots, O_n$), including domain objects (`dom:D_i`).
- **Entry** $M[D_i, O_j]$ holds the set of access rights domain $D_i$ possesses on object $O_j$.

Because protection needs evolve at runtime, the Access Matrix must support controlled updates. Three textbook rules allow domains to alter entries in the matrix without arbitrary privilege escalation:

1. **Copy Right (`*`)**: A domain holding a right marked with a copy flag (e.g., `r*`) in cell $M[D_i, O_j]$ may copy `r` into another cell $M[D_k, O_j]$ in the *same column*. Three standard variants exist:
   - *Limited copy*: Copies `r` without the `*` flag, preventing $D_k$ from propagating it further.
   - *Full copy*: Copies `r*`, allowing $D_k$ to propagate the right onward.
   - *Transfer*: Moves `r*` to $D_k$ and removes both `r` and `r*` from $D_i$.
2. **Owner Right (`o`)**: If $M[D_i, O_j]$ contains `owner`, domain $D_i$ may add any new right or remove any existing right in *any* cell of column $O_j$. Ownership is per-object rather than system-wide.
3. **Control Right (`c`)**: Because domains appear as columns in the matrix, if $M[D_i, \text{dom:}D_k]$ contains `control`, then $D_i$ can remove any access right from any cell in *row* $D_k$.

### 2.3 Implementation of the Access Matrix: ACLs vs. C-Lists (Section 17.6)

Storing the Access Matrix directly as a dense $m \times n$ two-dimensional array is memory-prohibitive in real operating systems because almost all cells are empty (sparse matrix). Instead, operating systems decompose the matrix along one of two orthogonal axes:

- **Access Control Lists (ACLs) — Column Decomposition:** Each object maintains a list of $\langle \text{domain}, \text{rights-set} \rangle$ pairs for domains with non-empty access. ACLs excel at answering *"Who can access object $O$?"* and make object-level revocation trivial (edit one list on $O$). However, checking *"What objects can domain $D$ access?"* requires scanning every object's ACL. Real-world examples include POSIX file ACLs (`setfacl(1)`/`acl(5)`) and Windows Discretionary Access Control Lists (DACLs).
- **Capability Lists (C-Lists) — Row Decomposition:** Each domain holds a list of **capabilities**—unforgeable $\langle \text{object}, \text{rights-set} \rangle$ tokens managed in kernel space or tagged hardware. Presenting a valid capability grants immediate access without searching a global table or object list, and answering *"What can domain $D$ access?"* only traverses $D$'s C-list. Real-world examples include Linux file descriptors, Linux POSIX capabilities (`capabilities(7)`), Windows Access Tokens, and microkernel capability spaces (e.g., seL4).

### 2.4 Revocation of Access Rights (Section 17.7)

While ACLs centralize an object's permissions in one location, capabilities disperse across domain C-lists and may be copied or delegated between domains. Consequently, **revocation**—withdrawing previously granted rights—is the primary architectural challenge of capability systems. Revocation schemes are evaluated along four axes:
- **Immediate vs. Delayed:** Does access stop at once, or only when a periodic lease expires?
- **Selective vs. General:** Can rights be revoked from a single domain, or must all holders of an object lose access?
- **Partial vs. Total:** Can a subset of rights (e.g., `w` only) be stripped while preserving others (`r`), or is the entire capability invalidated?
- **Temporary vs. Permanent:** Can a revoked capability be re-enabled later, or is it permanently voided?

Silberschatz et al. present four canonical capability revocation schemes, summarized below:

| Scheme | Selective? | Immediate? | Partial? | Reversible? | Revocation Mechanism & Cost |
|---|---|---|---|---|---|
| **Reacquisition** | Yes | No (Delayed) | Yes | No (must re-grant) | Capabilities expire periodically; renewal checks object policy. $O(\text{domains})$ policy update + renewal check. |
| **Back-pointers** | Yes | Yes | Yes | No | Object tracks pointers to all its capabilities; walks list on revoke. $O(\text{caps of object})$. |
| **Indirection** | No (per entry) | Yes | No | Yes (if disabled, not deleted) | Capabilities point to a shared global table entry; disable/delete entry. $O(1)$. |
| **Keys** | No (per master key) | Yes | No | No | Capability carries a key compared against object's master key; rotate master key. $O(1)$. |

---

## 3. Design

### 3.1 Module Structure (`acm.h`)

The codebase is cleanly partitioned into three core modules behind a single header [acm.h](file:///c:/Users/khanm/Downloads/Topic07_Code/acm.h):
- `matrix.c`: Sparse Access Matrix engine, dual ACL/C-list synchronization, Section 17.5 rules, and view queries.
- `capsys.c`: Protected capability store (`capsys_t`), delegation, and all four Section 17.7 revocation schemes.
- `main.c` & `tests.c`: Command-line script interpreter, 187-check test suite, and benchmark harness.

Access rights are encoded in an unsigned bitmask (`rights_t`):
- Bits `0..2`: `R_READ` (`0x01`), `R_WRITE` (`0x02`), `R_EXEC` (`0x04`), grouped as `R_BASE` (`0x07`).
- Bits `3..5`: Per-right copy flags computed via `STAR(r) = ((r & R_BASE) << 3)`, enabling independent `r*`, `w*`, and `x*` tracking rather than a single coarse copy bit.
- Bits `6..7`: `R_OWNER` (`0x40`) and `R_CONTROL` (`0x80`).

### 3.2 Synchronized Dual-View Matrix (`matrix_t`)

To demonstrate and verify Section 17.6 empirically without drift between views, `matrix_t` maintains **both** an object-indexed ACL array and a domain-indexed C-list array simultaneously, bounded by `MAX_DOM = 512` and `MAX_OBJ = 1024`. Whenever a domain `NAME` is added via `mx_add_domain()`, the matrix automatically creates an object `dom:NAME` and links `obj_dom[o] = d` and `dom_obj[d] = o`, allowing the Control rule to treat domains as columns.

```
                        matrix_t (Dual Sparse Representation)
  ================================================================================

  Columns (ACLs per object)                     Rows (C-lists per domain)
  -------------------------                     -------------------------
  acl[F1] ---> [dom:D1, r*] ---> [dom:D4, rw]   clist[D1] ---> [obj:F1, r*] ---> [obj:F3, r]
  acl[F2] ---> [dom:D3, r ]                     clist[D2] ---> [obj:printer, w]
  acl[F3] ---> [dom:D1, r ] ---> [dom:D3, x ]   clist[D3] ---> [obj:F2, r ] ---> [obj:F3, x]
                                                clist[D4] ---> [obj:F1, rw] ---> [obj:F3, rw]

  Invariant: Every cell update flows exclusively through mx_set(m, d, o, r):
             mx_set() ---> acl_put(m, d, o, r)   (column list node)
                      ---> clist_put(m, d, o, r) (row list node)
             If r == 0, both nodes are unlinked and freed (zero memory leak).
```

### 3.3 Capability System & Revocation Blueprints (`capsys_t`)

In `capsys.c`, `capsys_t` models kernel-protected capability storage. User-space domains cannot forge tokens; they only reference capabilities by integer index `capid` in the dynamically resized `caps` array (`cap_t`). Crucially, `cs_check()` validates a capability using **only the token and scheme-specific metadata**—never consulting `policy[dom][obj]` during normal access checks.

```
  cap_t fields: { holder, obj, r, valid, expires, key, ind, bp_next, parent }

  +-------------------+-------------------------------------------------------------+
  | Scheme            | Internal State & Revocation Blueprint                       |
  +-------------------+-------------------------------------------------------------+
  | 1. S_REACQUIRE    | Global `clock` + `lifetime`; each cap stores `expires`.     |
  |                   | `policy[dom][obj]` stores object manager entitlements.      |
  |                   | Revoke updates `policy`; check fails once `clock >= expires`|
  |                   | Renewal (`cs_reacquire`) intersects `cap.r & policy`.       |
  +-------------------+-------------------------------------------------------------+
  | 2. S_BACKPTR      | `bp_head[obj]` -> linked chain via `cap.bp_next`.           |
  |                   | Revoke walks `bp_head[obj]` list: clears `rmask` bits       |
  |                   | (selective by `holder` or `*`); sets `valid=0` if `r==0`.   |
  +-------------------+-------------------------------------------------------------+
  | 3. S_INDIRECT     | `obj_ind[obj]` -> index `e` in `ind[]` (`{obj, enabled,     |
  |                   | deleted}`). All caps for `obj` share `c->ind = e`.          |
  |                   | Temp revoke sets `enabled=0` (`cs_restore` re-enables);     |
  |                   | Perm revoke sets `deleted=1` (new grants allocate new `e`). |
  +-------------------+-------------------------------------------------------------+
  | 4. S_KEY          | `master_key[obj]` holds active nonzero 32-bit key.          |
  |                   | Each cap snapshots `c->key = master_key[obj]` on grant.     |
  |                   | Revoke rotates `master_key[obj] = fresh_key()`; old caps    |
  |                   | immediately fail `c->key == master_key[c->obj]`.            |
  +-------------------+-------------------------------------------------------------+
```

### 3.4 Program Execution Workflow

```
  CLI Entry (main.c)
     |
     +-- "./acm test"  ---> tests.c:run_tests() ---> 10 groups (187 checks) ---> Exit 0/1
     |
     +-- "./acm bench" ---> bench_revocation() (4 schemes x 100..100k caps) ---> CSV stdout
     |                  \-> bench_views()      (400x400 ACL vs C-list)      ---> CSV stdout
     |
     +-- "./acm run FILE|-" ---> line loop ---> exec_line()
                                                  |-- Matrix cmds: domain, object, set, check,
                                                  |   copy, ogrant, oremove, cremove, show, acl, clist
                                                  \-- Cap cmds: scheme, cgrant, cdelegate, ccheck,
                                                      crevoke, crestore, creacquire, ctick, ccaps
```

---

## 4. Implementation

### 4.1 Compilation and Execution

The project adheres strictly to ISO C11 (`-std=c11 -O2 -Wall -Wextra -pedantic`) with no third-party dependencies and compiles with zero warnings via `Makefile`:

```bash
make clean && make     # compiles main.c, matrix.c, capsys.c, tests.c -> ./acm
./acm test             # runs all 10 test suites (187 checks)
./acm run examples/01_access_matrix.txt
./acm bench            # outputs CSV benchmark data to stdout
make demo              # executes all 4 example scripts sequentially
```

### 4.2 Walkthrough of Core Functions

1. **Synchronized Cell Updates (`mx_set` in [matrix.c](file:///c:/Users/khanm/Downloads/Topic07_Code/matrix.c#L137-L144)):**  
   Masks `r` with `R_ALL` and delegates to both `acl_put(m, d, o, r)` and `clist_put(m, d, o, r)`. When `r == 0`, both helper functions unlink and `free()` the corresponding node, maintaining sparse memory usage without orphaned entries.
2. **Copy Rule (`mx_copy` in [matrix.c](file:///c:/Users/khanm/Downloads/Topic07_Code/matrix.c#L184-L197)):**  
   Validates `src != dst` and enforces via bitwise check `(right & (right - 1))` that `right` is a single base right (`r`, `w`, or `x`). It verifies `have & STAR(right)`, adds `right` (and `STAR(right)` unless `COPY_LIMITED`) to the destination cell, and strips `right | STAR(right)` from `src` when `k == COPY_TRANSFER`.
3. **Owner & Control Rules (`mx_owner_grant`, `mx_owner_remove`, `mx_control_remove` in [matrix.c](file:///c:/Users/khanm/Downloads/Topic07_Code/matrix.c#L201-L222)):**  
   `mx_owner_grant` and `mx_owner_remove` verify `R_OWNER` in `mx_get(m, actor, obj)` before modifying any domain's rights in column `obj`. `mx_control_remove` checks `R_CONTROL` on `(actor, m->dom_obj[target_dom])` and strips `rights` from `target_dom`'s row.
4. **Capability Creation & Delegation (`cs_grant`, `cs_delegate` in [capsys.c](file:///c:/Users/khanm/Downloads/Topic07_Code/capsys.c#L125-L153)):**  
   `cs_grant` records the entitlement `POL(cs, dom, obj) |= r`, allocates a new `cap_t` in the doubling array `cs->caps`, and invokes `attach()` to set expiry, prepend to `bp_head[obj]`, bind `ind_entry()`, or stamp `master_key[obj]`. `cs_delegate` enforces attenuation: it calls `cs_check(cs, capid, from, r, &why)` so a holder can never delegate rights it lacks or capabilities belonging to another domain. The child capability inherits its parent's scheme token (`expires`, `key`, `ind`) and records `parent = capid`.
5. **Revocation, Renewal & Restoration (`cs_revoke`, `cs_reacquire`, `cs_restore` in [capsys.c](file:///c:/Users/khanm/Downloads/Topic07_Code/capsys.c#L192-L279)):**  
   - `cs_revoke` returns `E_UNSUPPORTED` upfront for `S_INDIRECT` or `S_KEY` whenever `holder >= 0` (selective) or `rmask != R_BASE` (partial), guaranteeing failed calls mutate no state.
   - For `S_REACQUIRE`, it clears bits in `POL(cs, d, obj)` across matching domains (`steps` incremented per domain scanned) while leaving active tokens untouched until `cs->clock >= c->expires`. Subsequent `cs_reacquire()` intersects `c->r` with `POL(cs, dom, c->obj)`, returning `E_DENIED` if no rights remain or refreshing `expires = clock + lifetime` otherwise.
   - For `S_BACKPTR`, it traverses `bp_head[obj]`, increments `cs->steps` per capability inspected, removes `rmask` on matching holders, and invalidates (`valid = 0`) empty capabilities.
   - For `S_INDIRECT`, it flips `ind[e].enabled = 0` (and `deleted = 1` if permanent) in `O(1)` (`steps = 1`). `cs_restore()` reverses temporary revocations if `!deleted`.
   - For `S_KEY`, it rotates `cs->master_key[obj] = fresh_key(cs)` in `O(1)` (`steps = 1`).

### 4.3 Engineering Challenges Solved

- **Pointer Invalidation During Array Reallocation:** In `cs_delegate()`, calling `new_cap(cs)` may trigger `realloc()` on `cs->caps`, invalidating any direct pointer `cap_t *parent` obtained beforehand. We resolved this by copying `cap_t p = cs->caps[capid]` by value onto the stack before invoking `new_cap()`.
- **Guaranteed Non-Repeating Key Rotation:** If a PRNG produced the same key twice in a row (or `0`, our sentinel for uninitialized `master_key`), `S_KEY` revocation could silently fail to invalidate old capabilities. `fresh_key()` uses a full-period linear congruential step (`next_key * 1664525u + 1013904223u`) with an odd multiplier and skips `0`, guaranteeing consecutive rotations always yield distinct keys.
- **View Consistency Across Mutations:** Maintaining two independent linked structures risks subtle drift after removals or overwrites. Routing every write through `mx_set()` and enforcing an automated 20,000-operation differential fuzz test ensures `acl[]` and `clist[]` remain isomorphic.
- **Delayed-Revocation Delegation Subtlety:** Under `S_REACQUIRE`, because `cs_check()` intentionally ignores `policy` until expiration, a domain whose rights were revoked in `policy` can still delegate its unexpired token via `cs_delegate()` before the clock advances, which also adds the delegated right to `POL(cs, to, p.obj)`. Identifying this edge case highlights why delayed revocation provides a weaker security window than immediate schemes.

---

## 5. Results & Analysis

### 5.1 Automated Test Suite Verification (`tests.c`)

Running `./acm test` executes 10 structured test groups totaling **187 checks**, all passing with **0 failures** (recorded in [sample_output/test_output.txt](file:///c:/Users/khanm/Downloads/Topic07_Code/sample_output/test_output.txt)):

| Group | Test Focus | Key Edge Cases Verified |
|---|---|---|
| `[1]` | Matrix basics | Multi-right checks (`r+w` requires both), empty request denial, out-of-bounds indices, duplicate names, cell deletion cleanup (`r=0`), string parsing/formatting |
| `[2]` | Copy rule (`r*`) | Limited vs. full vs. transfer copy, denying further copy after limited, per-column isolation, rejecting self-copy / multi-right copy / copying `owner` |
| `[3]` | Owner rule | Granting/removing rights, non-owner denial, per-object ownership scope, owner removing own `R_OWNER` right |
| `[4]` | Control rule | Stripping rights from target domain row via `dom:NAME`, asymmetry of control, bad target domain |
| `[5]` | Domain switching (`s`) | `enter` / `switch` right (`R_SWITCH` on `dom:NAME`), Fig. 17.5 chained switching (`D1->D2->D3->D4->D1`), active-domain access change, asymmetry, revoking `s` via `control` |
| `[6]` | Randomized fuzz test | 20,000 random updates (80% writes, 20% deletions) on 30 domains × 40 objects compared cell-by-cell against a dense `ref[30][40]` matrix; verifies zero node leaks via `mx_node_count()` and equal `who`/`what` counts across ACL and C-list |
| `[7]` | Reacquisition | Delayed enforcement before `t=10`, refusal of `cs_reacquire` after policy revoke, selective survival of Bob's cap, partial shrinking on renewal |
| `[8]` | Back-pointers | Immediate selective revocation of Alice, preservation of Bob & delegated Carol copy, partial `w` revoke preserving `r`, general revoke killing delegated copies, idempotency, **5,000+ capability growth stress test** |
| `[9]` | Indirection | Refusal (`E_UNSUPPORTED`) without side effects on per-holder/partial revoke, O(1) temporary disable (`steps == 1`), `cs_restore`, permanent delete & fresh entry allocation |
| `[10]` | Keys | Refusal (`E_UNSUPPORTED`) preserving `master_key`, O(1) key rotation (`steps == 1`), immediate `"stale key"` denial including delegated copies, repeated rotations |

### 5.2 Example Script Walkthroughs (`examples/` & `sample_output/`)

1. **[01_access_matrix.txt](file:///c:/Users/khanm/Downloads/Topic07_Code/examples/01_access_matrix.txt) -> [01_access_matrix.out](file:///c:/Users/khanm/Downloads/Topic07_Code/sample_output/01_access_matrix.out):** Builds the textbook 4-domain, 4-object matrix (`D1..D4`, `F1..F3`, `printer`), prints the synchronized table (`both views consistent: yes`), inspects `ACL(F1)` and `C-list(D4)`, and confirms `check D1 F1 rw` returns `DENY` when only `r` is held.
2. **[02_copy_owner_control.txt](file:///c:/Users/khanm/Downloads/Topic07_Code/examples/02_copy_owner_control.txt) -> [02_copy_owner_control.out](file:///c:/Users/khanm/Downloads/Topic07_Code/sample_output/02_copy_owner_control.out):** Demonstrates `r*` propagation rules (`copy D2 D3 F1 r limited` is `DENIED` after limited copy, allowed after `full` copy from `D3`), `copy D2 D3 F2 w transfer` clearing `D2`'s cell, owner grants/removals on `F2`, and control removal of `w` from `D3`'s row by `D1`.
3. **[03_revocation_backptr.txt](file:///c:/Users/khanm/Downloads/Topic07_Code/examples/03_revocation_backptr.txt) -> [03_revocation_backptr.out](file:///c:/Users/khanm/Downloads/Topic07_Code/sample_output/03_revocation_backptr.out):** Demonstrates Bob delegating `report` read rights to Carol (`cap#2`), Alice's selective revocation (`1 record(s) changed, 3 touched`), partial revocation of `w` (`Bob` retains `r`), general revocation wiping all 3 `report` capabilities while leaving `Alice`'s `log` capability (`cap#3`) live, and idempotent second revocation (`0 record(s) changed`).
4. **[04_revocation_compare.txt](file:///c:/Users/khanm/Downloads/Topic07_Code/examples/04_revocation_compare.txt) -> [04_revocation_compare.out](file:///c:/Users/khanm/Downloads/Topic07_Code/sample_output/04_revocation_compare.out):** Runs the same scenario across `reacquire`, `indirect`, and `key`, illustrating delayed denial after `ctick` reaches `10`, `UNSUPPORTED by this scheme` on selective revocations in `indirect`/`key`, reversible `temp` + `crestore` in `indirect`, and `stale key` detection after master-key rotation.
5. **[05_domain_switching.txt](file:///c:/Users/khanm/Downloads/Topic07_Code/examples/05_domain_switching.txt) -> [05_domain_switching.out](file:///c:/Users/khanm/Downloads/Topic07_Code/sample_output/05_domain_switching.out):** Demonstrates textbook Fig. 17.5 domain switching: entering `D1`, verifying `access` changes after switching `D1 -> D2 -> D3 -> D4 -> D1`, confirming asymmetry (`D2 -> D1` denied), and revoking `D1`'s `s` right on `dom:D2` via `control`.

### 5.3 Quantitative Benchmark Analysis (`sample_output/bench.csv`)

#### Part A: Revocation Cost per Scheme (100 Holder Domains, $n$ Capabilities on 1 Object)

| Scheme | $n = 100$ (Steps / µs) | $n = 1,000$ (Steps / µs) | $n = 10,000$ (Steps / µs) | $n = 100,000$ (Steps / µs) | Single-Holder Revoke Steps | Check Latency (ns) |
|---|---|---|---|---|---|---|
| `reacquire` | 100 / 0.65 | 100 / 0.63 | 100 / 0.67 | 100 / 0.73 | 1 | 3.0 – 3.2 |
| `backptr` | 100 / 1.10 | 1,000 / 4.15 | 10,000 / 35.08 | 100,000 / 358.03 | $n$ (100 – 100,000) | 2.5 – 2.6 |
| `indirect` | 1 / 0.52 | 1 / 0.65 | 1 / 0.72 | 1 / 0.66 | `-1` (Unsupported) | 3.3 – 3.5 |
| `key` | 1 / 0.75 | 1 / 0.67 | 1 / 0.52 | 1 / 0.76 | `-1` (Unsupported) | 3.2 – 3.3 |

**Observations & Graph Blueprint (Figure 1 — Log-Log Plot of Revocation Time & Steps vs. $n$):**
- **O(1) vs. O($n$) Scaling:** `indirect` and `key` remain flat at **1 step** and **0.52–0.76 µs** even at 100,000 capabilities. By contrast, `backptr` scales linearly—growing **325×** in runtime (`1.10 µs` to `358.03 µs`) and **1,000×** in steps (`100` to `100,000`)—and even single-holder revocation in `backptr` must walk all $n$ capabilities on that object's chain.
- **Reacquisition Cost Shift:** `reacquire` revocation steps stay constant at `100` (the number of domains in `policy`, independent of $n$) and finish in under `0.75 µs`, offloading the remaining work to periodic holder renewals.
- **Check Overhead:** All four schemes verify capabilities in **2.5–3.5 ns**. `backptr` is fastest (`2.5–2.6 ns`) because validity is a local flag on `cap_t`, whereas `indirect` (`3.3–3.5 ns`) pays one extra memory indirection into `cs->ind[]`.

#### Part B: ACL vs. C-List Query Performance (400 Domains × 400 Objects, Avg. of 100 Queries)

| Entries / Domain ($K$) | Total Non-Empty Cells | `who_can_access` via ACL (steps) | `who_can_access` via C-List (steps) | `what_can_dom_access` via C-List (steps) | `what_can_dom_access` via ACL (steps) |
|---|---|---|---|---|---|
| 2 | 797 | 1.9 | 1,196.2 | 2.0 | 1,595.0 |
| 8 | 3,164 | 7.7 | 3,536.7 | 8.0 | 3,934.0 |
| 32 | 12,304 | 30.4 | 12,254.0 | 30.5 | 12,620.5 |

**Observations & Graph Blueprint (Figure 2 — Grouped Bar Chart comparing ACL vs. C-List Steps):**
- **Orthogonal Symmetry:** Querying along a structure's native axis (`who` via ACL, `what` via C-list) takes $\approx K$ steps (`1.9–30.5`), regardless of total domains or objects. Querying along the orthogonal axis forces a full scan of every row/column head plus all non-empty cells ($400 + \text{cells}$ for `who` via C-list; $800 + \text{cells}$ for `what` via ACL due to the 400 `dom:` objects), resulting in **400× to 798× higher traversal cost** (`1,196.2–12,620.5` steps).

---

## 6. Limitations & Conclusion

### 6.1 Limitations
1. **Static Compile-Time Capacity:** `matrix_t` uses fixed upper bounds (`MAX_DOM = 512`, `MAX_OBJ = 1024`, `NAME_LEN = 32`), and the CLI parser accepts up to 8 tokens and 511 characters per line. While large enough for simulations and benchmarks, production systems allocate domain/object tables dynamically.
2. **User-Space Simulation vs. Kernel Enforcement:** Because all state resides inside a single C process, capability "unforgeability" relies on API discipline (`capid` lookup) rather than hardware memory protection or kernel isolation. Real systems enforce capability integrity via kernel-managed descriptor tables (e.g., **seL4** CSpaces, **FreeBSD Capsicum** capability-mode file descriptors) or hardware capability tags (e.g., **ARM/CHERI** fat pointers).
3. **Delayed-Revocation Delegation Window:** Under `S_REACQUIRE`, an un-expired token whose `policy` entitlement was revoked can still pass `cs_check()` and be delegated to another domain until the timer expires.
4. **Coarse Granularity of O(1) Schemes:** As modeled, `S_INDIRECT` and `S_KEY` attach one indirection entry or master key per object, preventing selective per-holder or partial-right revocation without adding per-holder sub-keys or capability trees.
5. **No Persistent Storage:** Matrix and capability states exist only in memory during a script run and are not serialized to disk between executions.

### 6.2 Conclusion

This project bridges operating system protection theory and empirical systems engineering. By maintaining synchronized sparse ACL and C-list views, our simulator confirms the fundamental duality between object-centric and domain-centric protection: each view offers $O(K)$ lookups along its primary axis while incurring $O(|D| + |\text{cells}|)$ or $O(|O| + |\text{cells}|)$ scans along the opposite axis. Similarly, implementing and benchmarking all four capability revocation schemes side-by-side demonstrates that no single scheme dominates across all dimensions—**indirection** and **keys** achieve constant-time $O(1)$ revocation at the cost of selectivity and partial granularity, **back-pointers** provide immediate, selective, partial control at $O(n)$ revocation cost, and **reacquisition** keeps revocation fast at the expense of delayed enforcement.

---

## 7. References

1. A. Silberschatz, P. B. Galvin, and G. Gagne, *Operating System Concepts*, 10th Edition, John Wiley & Sons, 2018 — Chapter 17 (*Protection*): Sections 17.4 (Domain of Protection), 17.5 (Access Matrix), 17.6 (Implementation of the Access Matrix), 17.7 (Revocation of Access Rights), and 17.10 (Capability-Based Systems).
2. Linux Programmer's Manual, `capabilities(7)` — Overview of Linux thread capability sets, and `acl(5)` / `setfacl(1)` — POSIX Access Control Lists.
3. IEEE Std 1003.1 (POSIX.1-2008), `clock_gettime(3)` — High-resolution monotonic clock interface used in `main.c`.
4. Microsoft Learn, *Access Control Model: Access Tokens and Discretionary Access Control Lists (DACLs)*, Windows Security Architecture Documentation.
5. H. M. Levy, *Capability-Based Computer Systems*, Digital Press, 1984.
6. R. N. M. Watson et al., *Capsicum: Practical Capabilities for UNIX*, USENIX Security Symposium, 2010; and G. Klein et al., *seL4: Formal Verification of an OS Kernel*, ACM SOSP, 2009.
