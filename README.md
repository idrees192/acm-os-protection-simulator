# Access Matrix, Capabilities and Revocation

CS-330 Operating Systems - Semester Project
NUST NBC | BS Artificial Intelligence 2024 | Instructor: Dr. Sana Nasim | Lab Engineer: Mr. Muhammad Ali

| | |
|---|---|
| Topic | Access Matrix, Capabilities and Revocation (Silberschatz et al., *Operating System Concepts*, Chapter 17, Sections 17.4–17.7) |
| Topic Number | 17 |
| Group Serial No. | 3 |
| Member 1 | Rija Faisal Rao — NUST ID 509132 |
| Member 2 | Muhammad Idress Khan — NUST ID 511495 |

## What it does

A user-space simulation of the protection model of Silberschatz, Galvin and Gagne,
*Operating System Concepts*, Chapter 17 (Sections 17.4–17.7, plus capability systems in 17.10).

1. **Access matrix** (`matrix.c`) - domains x objects with rights `r w x`, stored sparsely
   in two synchronised ways: **ACLs** (one list per object = matrix columns) and
   **capability lists** (one list per domain = matrix rows).
2. **Rules that change the matrix & domains** - *copy* (`r*`; limited copy, full copy, transfer),
   *owner*, *control*, and *domain switching* (`s` right on `dom:NAME`, active domain tracking).
3. **Capability system with four revocation schemes** (`capsys.c`) - *reacquisition*,
   *back-pointers*, *indirection* and *keys*, including delegation of capabilities,
   selective / general, partial / total, immediate / delayed and temporary / permanent revocation.
4. **Extensions** - script interpreter, 187-check automated test-suite (with a randomised
   ACL-versus-C-list consistency fuzz test) and a benchmark comparing the schemes.

## Screenshots (Interactive Web UI)

### 1. Access Matrix & Domain Switching (Silberschatz Fig. 17.5)
![Access Matrix & Domain Switching](screenshots/01_access_matrix.png)

### 2. Capability Revocation Lab (4 Textbook Schemes)
![Capability Revocation Lab](screenshots/02_capability_revocation.png)

### 3. Scripted Demonstration Scenarios (`examples/01..05`)
![Scripted Demos](screenshots/03_scripted_demos.png)

### 4. Automated Test Suite (187 Checks) & Live Benchmarks
![Tests and Benchmarks](screenshots/04_tests_benchmarks.png)

## Requirements

Ubuntu (or WSL/Linux), `gcc` (or any C11 compiler) and `make`. No root access (`sudo`), kernel modules, or external libraries are required.

## Build

```bash
make clean && make   # builds ./acm (gcc -std=c11 -O2 -Wall -Wextra -pedantic; 0 warnings)
```
Without `make`:
```bash
gcc -std=c11 -O2 -Wall -Wextra -pedantic -o acm main.c matrix.c capsys.c tests.c
```

## Run

```bash
./acm run examples/01_access_matrix.txt        # run a script (see examples/)
./acm run -                                    # interactive mode: type commands on stdin
./acm test                                     # automated tests (expect: 187 checks passed, 0 failed)
./acm bench                                    # benchmark, CSV on stdout
make test                                      # build & run automated test suite
make demo                                      # run all five example scripts
make bench                                     # run the CSV benchmark
python ui_server.py                            # launch interactive Web UI at http://127.0.0.1:8765
```

## Test inputs (examples/) and sample output (sample_output/)

| Script | Shows |
|---|---|
| `01_access_matrix.txt` | matrix, ACL view, C-list view, allowed / denied checks, "needs both rights" edge case |
| `02_copy_owner_control.txt` | limited / full / transfer copy, owner rule, control rule, denied attempts, copy-to-self |
| `03_revocation_backptr.txt` | delegation, selective, partial and general revocation, revoking twice |
| `04_revocation_compare.txt` | the same scenario under reacquisition, indirection and keys |
| `05_domain_switching.txt` | domain switching (`s` right on `dom:NAME`), active domain access checks, asymmetry, and revoking `s` via `control` |

`sample_output/*.out` holds the output of each script, `test_output.txt` the test run and
`bench.csv` the benchmark (step counts are exact; microsecond columns depend on the machine).

## Script commands

```
domain NAME | object NAME | set DOM OBJ RIGHTS | show | acl OBJ | clist DOM
check DOM OBJ RIGHTS
copy SRC DST OBJ RIGHT limited|full|transfer
ogrant ACTOR DST OBJ RIGHTS | oremove ACTOR DST OBJ RIGHTS     (owner rule)
cremove ACTOR TARGET OBJ RIGHTS                                (control rule)
enter DOM | switch TARGET | whoami | access OBJ RIGHTS         (domain switching)
scheme reacquire [lifetime] | backptr | indirect | key         (resets the capability system)
cgrant DOM OBJ RIGHTS | cdelegate CAP FROM TO RIGHTS | ccheck CAP DOM RIGHTS
crevoke OBJ HOLDER|* [RIGHTS|all] [temp] | crestore OBJ | creacquire CAP DOM | ctick N | ccaps
```
Rights: `r w x`, a `*` after a letter adds the right to copy it (`r*`), `o` = owner,
`c` = control, `s` = switch (on the object `dom:NAME`).

## Files

```
acm.h               data structures and public interfaces
matrix.c            access matrix, ACL / C-list, copy / owner / control / domain-switching rules
capsys.c            capabilities + 4 revocation schemes
main.c              script interpreter and benchmark
tests.c             automated test suite (10 groups, 187 checks)
Makefile            build, test, demo, and benchmark targets
ui_server.py        zero-dependency local Web UI talking directly to ./acm
examples/           5 demonstration scripts (01..05)
sample_output/      recorded script outputs, test_output.txt, and bench.csv
screenshots/        Web UI screenshots embedded in this README
```

## Design decisions worth knowing

* Every matrix update goes through one function that edits the ACL node *and* the C-list node,
  so the two views cannot drift apart (`mx_consistent()` and the fuzz test verify this).
* `r*` is a separate bit per right (as in the textbook), not one global "copy" flag.
* Capability validity is decided from the token and scheme state alone, never by asking the
  object manager - that is what makes capabilities fast and revocation hard.
* Indirection and key schemes refuse per-holder and partial revocation *before changing any
  state*, and report `UNSUPPORTED`.

## Who wrote what

| Component / Deliverable | Primary Owner | Details |
|---|---|---|
| Access Matrix & Rules (`acm.h` matrix API, `matrix.c`) | Rija Faisal Rao | Dual-linked-list ACL/C-list representation, `mx_copy` / `mx_owner_*` / `mx_control_remove`, `mx_consistent` |
| Capability System & Revocation (`acm.h` cap API, `capsys.c`) | Muhammad Idress Khan | Capability tokens, `cs_delegate`, and 4 revocation schemes (`reacquire`, `backptr`, `indirect`, `key`) |
| CLI Interpreter, Benchmark & Build (`main.c`, `Makefile`) | Muhammad Idress Khan | Script parser, interactive stdin mode, revocation & ACL/C-list benchmarks, build targets |
| Automated Tests & Demos (`tests.c`, `examples/`, `sample_output/`) | Rija Faisal Rao & Muhammad Idress Khan | Matrix + 20k-op fuzz tests & scripts 01–02 (Rija); revocation tests, scripts 03–04 & `sample_output/` (Idress) |
| Report & Presentation (`Topic17_Report.md`, `Topic17_Slides.md`, `build_slides.py`) | Rija Faisal Rao & Muhammad Idress Khan | Theory, test analysis, & odd slides (Rija); architecture blueprints, benchmarks, slide generator & even slides (Idress) |

## References

1. A. Silberschatz, P. B. Galvin, G. Gagne, *Operating System Concepts*, 10th ed., Wiley, 2018 -
   Ch. 17 "Protection": 17.5 Access Matrix, 17.6 Implementation of the Access Matrix,
   17.7 Revocation of Access Rights, 17.10 Capability-Based Systems.
2. `capabilities(7)` Linux man page; `setfacl(1)` / `acl(5)` man pages.
3. H. M. Levy, *Capability-Based Computer Systems*, Digital Press, 1984.
