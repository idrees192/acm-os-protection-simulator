# Topic 17 Presentation Deck & Speaker Script (`Topic17_Slides`)

**Presentation Format:** 12-minute talk (including live demo) + 3-minute Q&A  
**Presenters (Alternating):** Rija Faisal Rao & Muhammad Idress Khan  
**Group Serial No.:** 3 | **Course:** CS-330 Operating Systems (NUST NBC, BS AI 2024)  
**Instructor:** Dr. Sana Nasim | **Lab Engineer:** Mr. Muhammad Ali  

> **Note:** Since `python-pptx` is not installed in the current Windows environment, run `pip install python-pptx && python build_slides.py` (either on Ubuntu/WSL or Windows) to automatically generate `Topic17_Slides.pptx` with all layouts, diagrams, tables, and speaker notes.

---

## Slide 1 — Title Slide
- **Speaker:** Rija Faisal Rao (~0:45)
- **On-Slide Content:**
  - **Title:** Access Matrix, Capabilities and Revocation
  - **Subtitle:** CS-330 Operating Systems — Topic 17 Semester Project
  - **Course & Institution:** NUST Balochistan Campus (NBC) | BS Artificial Intelligence 2024
  - **Group Serial No.:** 3
  - **Team:** Rija Faisal Rao (`509132`) & Muhammad Idress Khan (`511495`)
  - **Supervision:** Instructor: Dr. Sana Nasim | Lab Engineer: Mr. Muhammad Ali
- **Visual Layout:** Clean dark-navy title banner with accent bar, project badge ("User-Space C11 Simulator | Silberschatz Ch. 17"), and presenter metadata footer.
- **Speaker Notes:**
  > Good afternoon Dr. Sana, Mr. Muhammad Ali, and classmates. We are Group 3—Rija Faisal Rao and Muhammad Idress Khan—and today we are presenting Topic 17: *Access Matrix, Capabilities and Revocation*. Over the next 12 minutes, we will cover the OS protection problem, how we implemented the Access Matrix and four capability revocation schemes in C11, run a live demo, and share our test and benchmark results.

---

## Slide 2 — The Problem & Why OS Needs It
- **Speaker:** Muhammad Idress Khan (~1:00)
- **On-Slide Content:**
  - **The Core Challenge:** Multiple processes share files, memory, and devices—how do we stop bugs or compromises from escalating?
  - **Principle of Least Privilege:** Every domain holds only the minimum rights required for its current task.
  - **Protection Domains:** Abstract execution contexts defined as sets of `<object, rights>` pairs; domains themselves can be objects (`dom:NAME`).
  - **Why Static Permissions Fall Short:**
    - Classic `rwx` user/group bits cannot express selective runtime delegation or temporary access.
    - Operating systems need **dynamic, fine-grained** rules to grant, copy, transfer, and revoke rights safely.
- **Visual Layout:** Two-column contrast diagram: Left = "Static Permissions (Coarse, Rigid)" vs. Right = "Dynamic Protection Domains (Least Privilege + Controlled Delegation)".
- **Speaker Notes:**
  > Why does an operating system need an Access Matrix? In a multiprogramming OS, processes share files, memory, and hardware. Under the Principle of Least Privilege, each process runs in a protection domain with only the rights it needs right now. Simple static permissions—like Unix user/group/other bits—cannot easily let one process temporarily delegate read access or revoke it from a single recipient. That requires a formal dynamic protection model.

---

## Slide 3 — Access Matrix & Matrix Operations
- **Speaker:** Rija Faisal Rao (~1:15)
- **On-Slide Content:**
  - **Access Matrix Model (Section 17.5):** Rows = Domains ($D_i$), Columns = Objects ($O_j$, including `dom:D_k`), Cell $M[D_i, O_j]$ = Rights (`r w x`).
  - **Three Dynamic Modification Rules:**
    - **Copy (`*`):** Hold `r*` on `O` to copy `r` in the same column (`limited`: plain `r`; `full`: `r*`; `transfer`: move `r*` and remove from source).
    - **Owner (`o`):** Hold `owner` on `O` to add or remove any right in column `O`.
    - **Control (`c`):** Hold `control` on `dom:D_k` to remove rights from row `D_k`.
- **Visual Layout:** Left: 4×5 Access Matrix diagram showing `D1..D3` rows and `F1, F2, dom:D3` columns with highlighted column arrows (`copy`/`owner`) and row arrow (`control`). Right: Concise bullet summary of the 3 rules.
- **Speaker Notes:**
  > Silberschatz models protection as an Access Matrix: rows are domains, columns are objects, and cells hold rights. Crucially, domains appear as columns too (`dom:D3`), enabling domain-level control. Three rules let the matrix evolve at runtime: the Copy rule uses per-right `*` flags—limited copy stops propagation, full copy propagates `*`, and transfer moves the right; the Owner rule lets an object's owner edit any cell in that object's column; and the Control rule lets a domain strip rights from another domain's row.

---

## Slide 4 — ACLs vs. Capability Lists & Real-World OS Usage
- **Speaker:** Muhammad Idress Khan (~1:00)
- **On-Slide Content:**
  - **Dense Matrix Waste:** Real matrices are mostly empty -> decompose sparsely by column or row (Section 17.6).
  - **Access Control Lists (ACLs — Columns):**
    - Stored per object: `<domain, rights>`. Fast *"Who can access O?"* & trivial revocation.
    - Slow *"What can domain D access?"* (must scan every object).
  - **Capability Lists (C-Lists — Rows):**
    - Stored per domain: unforgeable `<object, rights>` tokens. Fast checks & *"What can D access?"*.
    - Hard revocation (tokens spread across domains).
  - **Real-World OS Usage:**
    - **Linux:** File ACLs (`setfacl`/`acl(5)`) + POSIX thread capabilities (`capabilities(7)`) + file descriptors.
    - **Windows:** Object Discretionary ACLs (DACLs) + Process **Access Tokens**.
- **Visual Layout:** Side-by-side comparison cards (ACL Column View vs. C-List Row View) with a bottom callout strip mapping Linux & Windows mechanisms.
- **Speaker Notes:**
  > Storing a dense matrix wastes memory, so operating systems slice it in two ways. Slicing by columns gives Access Control Lists—great for asking who can access a file and easy to revoke, which is how Linux file ACLs and Windows DACLs work. Slicing by rows gives Capability Lists—unforgeable tokens held by a domain, similar to Linux file descriptors, `capabilities(7)`, and Windows Access Tokens. Capabilities make runtime checks fast, but they make revocation difficult.

---

## Slide 5 — The Revocation Problem & 4 Textbook Schemes
- **Speaker:** Rija Faisal Rao (~1:15)
- **On-Slide Content:**
  - **Why Revocation Is Hard:** Capabilities are distributed across domain C-lists and delegated (`cdelegate`), so the OS cannot edit just one list.
  - **4 Schemes (Section 17.7) Comparison:**

| Scheme | Selective? | Immediate? | Partial? | Reversible? | Revoke Cost |
|---|---|---|---|---|---|
| **Reacquisition** | Yes | No (Delayed) | Yes | No | $O(\text{domains})$ + renew |
| **Back-pointers** | Yes | Yes | Yes | No | $O(\text{caps of obj})$ |
| **Indirection** | No | Yes | No | Yes (`temp`) | $O(1)$ |
| **Keys** | No | Yes | No | No | $O(1)$ |

- **Visual Layout:** Full-width structured comparison table with color-coded trade-offs (green = supported/O(1), amber = delayed/O(N), red = unsupported).
- **Speaker Notes:**
  > Because capabilities can be delegated anywhere, Section 17.7 defines four revocation schemes with distinct trade-offs. Reacquisition sets a lifetime on tokens and re-checks policy on renewal—selective and partial, but delayed. Back-pointers link every capability of an object in a chain—immediate, selective, and partial, at linear cost in the number of capabilities. Indirection routes checks through a shared object entry—O(1) and even temporarily reversible, but all-or-nothing. Keys embed a master key in each token and rotate the object's master key on revoke—also O(1) and all-or-nothing.

---

## Slide 6 — System Architecture & Data Structures
- **Speaker:** Muhammad Idress Khan (~1:00)
- **On-Slide Content:**
  - **`matrix_t` (Dual Synchronized Sparse Matrix):**
    - `acl[MAX_OBJ]` (`acl_node`: `dom, r, next`) + `clist[MAX_DOM]` (`cap_node`: `obj, r, next`).
    - Every update flows through `mx_set()` -> updates both views atomically (`MAX_DOM=512`, `MAX_OBJ=1024`).
  - **`capsys_t` (Protected Token Store):**
    - `cap_t`: `{holder, obj, r, valid, expires, key, ind, bp_next, parent}`.
    - `cs_check()` evaluates token + scheme state **without consulting `policy`** (except on `cs_reacquire`).
- **Visual Layout:** Blueprint diagram showing `mx_set()` branching to `acl[o]` and `clist[d]`, alongside a 4-way box diagram of `capsys_t` fields per scheme (`bp_head`, `obj_ind/ind[]`, `master_key`, `clock/policy`).
- **Speaker Notes:**
  > Let's look under the hood at `acm.h`. Our `matrix_t` keeps both the ACL columns and C-list rows synchronized through a single entry point, `mx_set()`, freeing nodes whenever rights hit zero. On the capability side, `capsys_t` stores unforgeable `cap_t` records referenced by ID. Crucially, `cs_check()` validates a token using only the token and scheme metadata—never querying `policy`—matching real capability hardware and kernel designs.

---

## Slide 7 — Implementation Highlights
- **Speaker:** Rija Faisal Rao (~1:00)
- **On-Slide Content:**
  - **Clean C11 Architecture (~1,400 LOC total, zero warnings):**
    - `matrix.c`: `mx_copy` (per-right `STAR(r)` bitmask), `mx_owner_grant/remove`, `mx_control_remove`, `mx_consistent`.
    - `capsys.c`: `cs_grant`, attenuated `cs_delegate` (value-copy safe across `realloc`), atomic `E_UNSUPPORTED` pre-check in `cs_revoke`, odd-multiplier LCG `fresh_key()`.
    - `main.c`: Script interpreter (`./acm run FILE|-`), test runner (`./acm test`), microbenchmark (`./acm bench`).
- **Visual Layout:** Three vertical module cards (`matrix.c`, `capsys.c`, `main.c`) feeding into the `./acm` CLI pipeline diagram (`run` / `test` / `bench`).
- **Speaker Notes:**
  > The entire project is built in pure C11 with zero external dependencies and compiles cleanly with `-Wall -Wextra -pedantic`. In `matrix.c`, `mx_copy` enforces per-right copy bits rather than a single global flag. In `capsys.c`, `cs_delegate` copies the parent record before array reallocation and prevents privilege amplification, while `cs_revoke` validates `E_UNSUPPORTED` requests before modifying any state. `main.c` ties everything together via an interactive and batch script interpreter.

---

## Slide 8 — Live Demo Plan & Backup Checklist
- **Speaker:** Muhammad Idress Khan (~2:30 including live execution)
- **On-Slide Content:**
  - **Live Commands (Ubuntu / WSL):**
    1. `./acm run examples/02_copy_owner_control.txt` -> Verify `limited` vs `full` vs `transfer` copy, owner & control rules.
    2. `./acm run examples/04_revocation_compare.txt` -> Observe delayed `reacquire` expiry, `indirect` `temp` + `crestore`, and `key` `stale key`.
    3. `./acm run examples/05_domain_switching.txt` -> Confirm Fig. 17.5 domain switching (`D1 -> D2 -> D3 -> D4 -> D1`), asymmetry denial, and control revocation of `s`.
    4. `./acm test` -> Confirm **`187 checks passed, 0 failed`**.
  - **Backup Checklist (if terminal unavailable):** Pre-captured transcripts verified in `sample_output/02_copy_owner_control.out`, `04_revocation_compare.out`, and `test_output.txt`.
- **Visual Layout:** Terminal command panel on left; Expected key output highlights box on right.
- **Speaker Notes:**
  > Now we will run a live demonstration. First, script 02 shows dynamic matrix rules: `limited` copy blocks further copying, `full` propagates `r*`, `transfer` clears the source cell, and owner/control enforce column vs row authority. Second, script 05 demonstrates Fig. 17.5 domain switching and revoking a `switch` right. Third, script 04 compares revocation schemes side-by-side—showing `reacquire` surviving until clock tick 10, `indirect` refusing selective revoke yet supporting `temp` and `crestore`, and `key` immediately reporting `stale key`. Finally, `./acm test` verifies all 187 checks pass. *(If live terminal fails, walk through `sample_output/*.out`.)*

---

## Slide 9 — Verification & Fuzz Testing Results
- **Speaker:** Rija Faisal Rao (~1:00)
- **On-Slide Content:**
  - **10 Automated Test Suites in `tests.c` -> `187 checks passed, 0 failed`:**
    - Groups `[1]–[4]`: Matrix basics, copy (`limited`/`full`/`transfer`), owner, and control edge cases.
    - Group `[5]` (**Differential Fuzz Test**): **20,000 random updates** (including 20% deletions) on 30 domains × 40 objects verified cell-for-cell against a dense reference matrix, confirming `mx_consistent()` and zero leaked nodes (`mx_node_count()`).
    - Groups `[6]–[9]`: All 4 revocation schemes, including delegation chains and a **5,000+ capability stress test** in `backptr`.
- **Visual Layout:** Big KPI callout (`187 / 187 Passed | 0 Failed | 20,000 Fuzz Ops`) above a 3-card summary of Matrix & Switch Tests, Fuzz Consistency, and Revocation Tests.
- **Speaker Notes:**
  > Beyond demo scripts, we validated correctness with 187 automated checks across 10 test groups in `tests.c`. Groups 1 to 5 verify all access matrix corner cases—including copy/owner/control rules and Fig. 17.5 domain switching. Group 6 runs 20,000 randomized updates and deletions against a dense ground-truth matrix to prove our ACL and C-list views never drift or leak memory. Groups 7 to 10 validate every revocation scheme, including a 5,000-capability stress test for back-pointers.

---

## Slide 10 — Benchmark Analysis (`bench.csv`)
- **Speaker:** Muhammad Idress Khan (~1:15)
- **On-Slide Content:**
  - **Part A — Revocation Scaling (100 domains, $n = 100 \rightarrow 100,000$ caps):**
    - `indirect` & `key`: constant **1 step** (`0.52–0.76 µs`).
    - `reacquire`: constant **100 steps** (`0.63–0.73 µs`, cost = #domains).
    - `backptr`: linear **100 → 100,000 steps** (`1.10 → 358.03 µs`).
    - Check latency: **2.5–3.5 ns** across all schemes (`backptr` fastest, `indirect` +1 lookup).
  - **Part B — ACL vs. C-List Queries (400×400 matrix, $K=2, 8, 32$):**
    - Native axis (`who` via ACL, `what` via C-list): **1.9 – 30.5 steps** ($O(K)$).
    - Orthogonal axis: **1,196.2 – 12,620.5 steps** (**400×–798× slower**).
- **Visual Layout:** Left: Revocation scaling summary table/chart (`n_caps` vs `us` & `steps`). Right: ACL vs. C-list query step comparison (`K=2, 8, 32`).
- **Speaker Notes:**
  > Our benchmark in `bench.csv` quantifies the textbook trade-offs. At 100,000 capabilities, `indirect` and `key` revoke in 1 step and under a microsecond, whereas `backptr` scales linearly to 100,000 steps and 358 microseconds. Checking a capability takes just 2.5 to 3.5 nanoseconds across all schemes. In Part B on a 400-by-400 matrix, native-axis queries take 2 to 30 steps, while orthogonal queries take up to 12,620 steps—proving why ACLs and C-lists optimize opposite workloads.

---

## Slide 11 — Limitations, Future Improvements & References
- **Speaker:** Rija Faisal Rao (~1:00, then open for 3-min Q&A)
- **On-Slide Content:**
  - **Current Limitations:**
    - Fixed array limits (`MAX_DOM = 512`, `MAX_OBJ = 1024`) and single-process user-space trust (unlike hardware/kernel capabilities in **seL4**, **Capsicum**, **CHERI**).
    - Delayed-revocation delegation window: in `reacquire`, an unexpired revoked token can still delegate before `expires`.
  - **Future Improvements:** Dynamic hash/resizeable domain tables, per-holder sub-keys for selective key revocation, and persistent state snapshots.
  - **References:**
    - Silberschatz, Galvin & Gagne, *Operating System Concepts* (10th Ed.), Ch. 17 (§17.4–17.7, 17.10).
    - Linux `capabilities(7)`, `acl(5)`, `setfacl(1)`, POSIX `clock_gettime(3)`, Windows Access Tokens/DACLs.
- **Visual Layout:** Top split: Limitations vs. Future Work; Bottom box: References + "Thank You — Questions?" footer.
- **Speaker Notes:**
  > To conclude, our simulation has a few intentional scope limits: static domain/object bounds, user-space memory instead of kernel isolation like seL4 or CHERI, and an interesting edge case where delayed reacquisition allows delegation until expiry. Future extensions could add dynamic domain scaling and selective sub-keys. Thank you for listening—we are happy to take your questions.
