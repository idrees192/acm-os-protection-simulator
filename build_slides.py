#!/usr/bin/env python3
"""
build_slides.py - Generates Topic17_Slides.pptx for CS-330 OS Semester Project.

Usage:
    pip install python-pptx
    python build_slides.py
"""

from pptx import Presentation
from pptx.util import Inches, Pt
from pptx.dml.color import RGBColor
from pptx.enum.text import PP_ALIGN, MSO_ANCHOR
from pptx.enum.shapes import MSO_SHAPE

# Palette
NAVY = RGBColor(0x0F, 0x24, 0x3E)
BLUE = RGBColor(0x1D, 0x5B, 0x9B)
TEAL = RGBColor(0x0E, 0x7C, 0x7B)
AMBER = RGBColor(0xB4, 0x53, 0x09)
RED = RGBColor(0xB9, 0x1C, 0x1C)
GREEN = RGBColor(0x15, 0x80, 0x3D)
LIGHT_BG = RGBColor(0xF4, 0xF7, 0xFA)
CARD_BG = RGBColor(0xFF, 0xFF, 0xFF)
BORDER = RGBColor(0xCB, 0xD5, 0xE1)
DARK_TEXT = RGBColor(0x1E, 0x29, 0x3B)
MUTED = RGBColor(0x64, 0x74, 0x8B)
WHITE = RGBColor(0xFF, 0xFF, 0xFF)


def new_prs():
    prs = Presentation()
    prs.slide_width = Inches(13.333)
    prs.slide_height = Inches(7.5)
    return prs


def add_bg(slide, color=LIGHT_BG):
    bg = slide.background
    fill = bg.fill
    fill.solid()
    fill.fore_color.rgb = color


def add_header(slide, title, subtitle, speaker, slide_num):
    bar = slide.shapes.add_shape(MSO_SHAPE.RECTANGLE, Inches(0), Inches(0), Inches(13.333), Inches(1.05))
    bar.fill.solid()
    bar.fill.fore_color.rgb = NAVY
    bar.line.fill.background()

    accent = slide.shapes.add_shape(MSO_SHAPE.RECTANGLE, Inches(0), Inches(1.05), Inches(13.333), Inches(0.06))
    accent.fill.solid()
    accent.fill.fore_color.rgb = TEAL
    accent.line.fill.background()

    tb = slide.shapes.add_textbox(Inches(0.55), Inches(0.12), Inches(9.5), Inches(0.85))
    tf = tb.text_frame
    tf.word_wrap = True
    p = tf.paragraphs[0]
    p.text = title
    p.font.size = Pt(24)
    p.font.bold = True
    p.font.color.rgb = WHITE

    p2 = tf.add_paragraph()
    p2.text = subtitle
    p2.font.size = Pt(12.5)
    p2.font.color.rgb = RGBColor(0xCB, 0xD5, 0xE1)

    badge = slide.shapes.add_shape(MSO_SHAPE.ROUNDED_RECTANGLE, Inches(10.2), Inches(0.24), Inches(2.65), Inches(0.55))
    badge.fill.solid()
    badge.fill.fore_color.rgb = BLUE
    badge.line.fill.background()
    btf = badge.text_frame
    btf.word_wrap = True
    bp = btf.paragraphs[0]
    bp.alignment = PP_ALIGN.CENTER
    bp.text = f"Speaker: {speaker}"
    bp.font.size = Pt(11.5)
    bp.font.bold = True
    bp.font.color.rgb = WHITE

    ft = slide.shapes.add_textbox(Inches(0.55), Inches(7.12), Inches(12.2), Inches(0.3))
    fp = ft.text_frame.paragraphs[0]
    fp.text = f"CS-330 Operating Systems | Topic 17: Access Matrix, Capabilities & Revocation | Group 3      Slide {slide_num} / 11"
    fp.font.size = Pt(10)
    fp.font.color.rgb = MUTED


def add_card(slide, left, top, width, height, title, bullets, header_color=BLUE):
    card = slide.shapes.add_shape(MSO_SHAPE.ROUNDED_RECTANGLE, Inches(left), Inches(top), Inches(width), Inches(height))
    card.fill.solid()
    card.fill.fore_color.rgb = CARD_BG
    card.line.color.rgb = BORDER
    card.line.width = Pt(1.2)

    hdr = slide.shapes.add_shape(MSO_SHAPE.RECTANGLE, Inches(left), Inches(top), Inches(width), Inches(0.45))
    hdr.fill.solid()
    hdr.fill.fore_color.rgb = header_color
    hdr.line.fill.background()
    htf = hdr.text_frame
    hp = htf.paragraphs[0]
    hp.text = "  " + title
    hp.font.size = Pt(14)
    hp.font.bold = True
    hp.font.color.rgb = WHITE

    tb = slide.shapes.add_textbox(Inches(left + 0.18), Inches(top + 0.55), Inches(width - 0.36), Inches(height - 0.65))
    tf = tb.text_frame
    tf.word_wrap = True
    for i, b in enumerate(bullets):
        p = tf.paragraphs[0] if i == 0 else tf.add_paragraph()
        p.text = f"• {b}"
        p.font.size = Pt(13)
        p.font.color.rgb = DARK_TEXT
        p.space_after = Pt(6)
    return card


def set_notes(slide, text):
    notes = slide.notes_slide
    notes.notes_text_frame.text = text.strip()


def add_table(slide, left, top, width, height, headers, rows, col_widths=None):
    shape = slide.shapes.add_table(len(rows) + 1, len(headers), Inches(left), Inches(top), Inches(width), Inches(height))
    tbl = shape.table
    if col_widths:
        for i, w in enumerate(col_widths):
            tbl.columns[i].width = Inches(w)

    for j, h in enumerate(headers):
        cell = tbl.cell(0, j)
        cell.fill.solid()
        cell.fill.fore_color.rgb = NAVY
        cell.vertical_anchor = MSO_ANCHOR.MIDDLE
        p = cell.text_frame.paragraphs[0]
        p.text = h
        p.font.size = Pt(12)
        p.font.bold = True
        p.font.color.rgb = WHITE

    for i, row in enumerate(rows):
        bg = CARD_BG if i % 2 == 0 else RGBColor(0xEE, 0xF2, 0xF7)
        for j, val in enumerate(row):
            cell = tbl.cell(i + 1, j)
            cell.fill.solid()
            cell.fill.fore_color.rgb = bg
            cell.vertical_anchor = MSO_ANCHOR.MIDDLE
            p = cell.text_frame.paragraphs[0]
            p.text = str(val)
            p.font.size = Pt(11.5)
            p.font.color.rgb = DARK_TEXT
    return tbl


def build():
    prs = new_prs()
    blank = prs.slide_layouts[6]

    # ---------------- Slide 1: Title ----------------
    s1 = prs.slides.add_slide(blank)
    add_bg(s1, NAVY)
    band = s1.shapes.add_shape(MSO_SHAPE.RECTANGLE, Inches(0), Inches(5.35), Inches(13.333), Inches(0.08))
    band.fill.solid()
    band.fill.fore_color.rgb = TEAL
    band.line.fill.background()

    tb = s1.shapes.add_textbox(Inches(0.9), Inches(1.1), Inches(11.5), Inches(4.0))
    tf = tb.text_frame
    tf.word_wrap = True
    p = tf.paragraphs[0]
    p.text = "CS-330 OPERATING SYSTEMS — SEMESTER PROJECT"
    p.font.size = Pt(15)
    p.font.bold = True
    p.font.color.rgb = RGBColor(0x5E, 0xEA, 0xD4)
    p.space_after = Pt(12)

    p2 = tf.add_paragraph()
    p2.text = "Topic 17: Access Matrix, Capabilities and Revocation"
    p2.font.size = Pt(38)
    p2.font.bold = True
    p2.font.color.rgb = WHITE
    p2.space_after = Pt(14)

    p3 = tf.add_paragraph()
    p3.text = "User-Space C11 Simulation & Empirical Benchmark (Silberschatz et al., Ch. 17, §17.4–17.7)"
    p3.font.size = Pt(18)
    p3.font.color.rgb = RGBColor(0xCB, 0xD5, 0xE1)

    meta = s1.shapes.add_textbox(Inches(0.9), Inches(5.65), Inches(11.5), Inches(1.4))
    mtf = meta.text_frame
    mtf.word_wrap = True
    mp1 = mtf.paragraphs[0]
    mp1.text = "Group Serial No.: 3   |   Rija Faisal Rao (509132)   &   Muhammad Idress Khan (511495)"
    mp1.font.size = Pt(15)
    mp1.font.bold = True
    mp1.font.color.rgb = WHITE
    mp1.space_after = Pt(6)
    mp2 = mtf.add_paragraph()
    mp2.text = "NUST Balochistan Campus (NBC) — BS Artificial Intelligence 2024   |   Instructor: Dr. Sana Nasim   |   Lab Engineer: Mr. Muhammad Ali"
    mp2.font.size = Pt(13)
    mp2.font.color.rgb = RGBColor(0xCB, 0xD5, 0xE1)
    set_notes(s1, "Good afternoon Dr. Sana, Mr. Muhammad Ali, and classmates. We are Group 3—Rija Faisal Rao and Muhammad Idress Khan—presenting Topic 17: Access Matrix, Capabilities and Revocation.")

    # ---------------- Slide 2: Problem & Why OS Needs It ----------------
    s2 = prs.slides.add_slide(blank)
    add_bg(s2)
    add_header(s2, "The Problem & Why OS Needs It", "From coarse static permissions to dynamic least-privilege protection", "Muhammad Idress Khan", 2)
    add_card(s2, 0.55, 1.35, 5.9, 5.5, "Why Static Permissions Fall Short", [
        "Multiprogramming OSes share files, memory, IPC, and hardware across untrusted processes.",
        "Traditional owner/group/other bits (rwx) are too coarse for per-process delegation.",
        "No clean mechanism to grant temporary rights, block re-sharing, or revoke one holder.",
        "Compromise of a broad-privilege process cascades across unrelated user data."
    ], header_color=RED)
    add_card(s2, 6.85, 1.35, 5.9, 5.5, "Protection Domains & Least Privilege", [
        "Principle of Least Privilege: each domain holds only minimum rights needed for its current task.",
        "Protection Domain (§17.4): collection of <object, rights-set> pairs.",
        "Domains themselves are objects (dom:NAME), enabling controlled domain switching & control.",
        "Access Matrix cleanly separates protection policy from kernel enforcement mechanism."
    ], header_color=TEAL)
    set_notes(s2, "Why does an OS need an Access Matrix? Under Least Privilege, each process executes inside a domain with minimal rights. Static Unix bits cannot express temporary delegation or selective revocation, requiring a dynamic protection model.")

    # ---------------- Slide 3: Access Matrix & Operations ----------------
    s3 = prs.slides.add_slide(blank)
    add_bg(s3)
    add_header(s3, "Access Matrix & Dynamic Matrix Operations", "Textbook Section 17.5: Rows (Domains), Columns (Objects), Copy / Owner / Control", "Rija Faisal Rao", 3)
    add_table(s3, 0.55, 1.35, 6.3, 3.0,
              ["Domain \\ Obj", "F1", "F2", "dom:D3", "printer"],
              [
                  ["D1", "r*", "o", "c", "."],
                  ["D2", "r", "w*", ".", "w"],
                  ["D3", "rw", ".", ".", "."],
              ],
              col_widths=[1.4, 1.1, 1.1, 1.35, 1.35])
    add_card(s3, 0.55, 4.55, 6.3, 2.3, "Matrix Representation in Topic 17", [
        "Every domain D automatically creates column dom:D.",
        "Per-right copy bits: r*, w*, x* stored independently.",
        "Multi-right check (rw) succeeds only if ALL requested bits exist."
    ], header_color=NAVY)
    add_card(s3, 7.15, 1.35, 5.6, 5.5, "Three Rules Changing the Matrix", [
        "Copy Rule (r*): Copy right within the SAME column (F1).",
        "  • Limited: dst gets plain r (cannot propagate).",
        "  • Full: dst gets r* (copy right propagates).",
        "  • Transfer: dst gets r*, src loses r and r*.",
        "Owner Rule (o): Owner of O may add/remove ANY right in column O.",
        "Control Rule (c): Holder of c on dom:D3 may remove rights from row D3."
    ], header_color=BLUE)
    set_notes(s3, "In the Access Matrix, rows are domains and columns are objects—including dom:D3. Copy operates down a column in limited, full, or transfer modes; Owner edits any cell in an object's column; Control strips rights across a target domain's row.")

    # ---------------- Slide 4: ACLs vs C-Lists & Real-World OS ----------------
    s4 = prs.slides.add_slide(blank)
    add_bg(s4)
    add_header(s4, "ACLs vs. Capability Lists & Real-World OS Usage", "Sparse decomposition along columns vs. rows (Section 17.6)", "Muhammad Idress Khan", 4)
    add_card(s4, 0.55, 1.35, 5.95, 3.55, "Access Control Lists (ACLs — Column View)", [
        "Each object stores list of <domain, rights>.",
        "Fast: 'Who can access object O?' (1 column walk).",
        "Easy revocation: modify one list on the object.",
        "Slow: 'What can domain D access?' (scans ALL objects)."
    ], header_color=BLUE)
    add_card(s4, 6.8, 1.35, 5.95, 3.55, "Capability Lists (C-Lists — Row View)", [
        "Each domain holds unforgeable <object, rights> tokens.",
        "Fast: 'What can domain D access?' & O(1) token check.",
        "Principle of Least Privilege natural via token passing.",
        "Hard revocation: tokens dispersed & delegated across rows."
    ], header_color=TEAL)
    add_card(s4, 0.55, 5.1, 12.2, 1.8, "Real-World Operating System Usage", [
        "Linux: File ACLs (setfacl / acl(5)) implement column ACLs; file descriptors & POSIX thread capabilities (capabilities(7)) act like domain capability tokens.",
        "Windows: Objects attach Discretionary ACLs (DACLs); processes carry Security Access Tokens evaluated at open time."
    ], header_color=NAVY)
    set_notes(s4, "Because dense matrices waste space, OSes slice by columns (ACLs) or rows (C-Lists). Linux file ACLs and Windows DACLs use column ACLs; Linux file descriptors, capabilities(7), and Windows Access Tokens behave like capability lists.")

    # ---------------- Slide 5: Revocation Problem & 4 Schemes ----------------
    s5 = prs.slides.add_slide(blank)
    add_bg(s5)
    add_header(s5, "The Revocation Problem & 4 Textbook Schemes", "Trade-offs across selectivity, immediacy, granularity, and cost (§17.7)", "Rija Faisal Rao", 5)
    add_table(s5, 0.55, 1.4, 12.2, 3.4,
              ["Scheme", "Selective?", "Immediate?", "Partial Rights?", "Reversible?", "Revoke Complexity & Mechanism"],
              [
                  ["Reacquisition", "Yes", "No (Delayed)", "Yes", "No (re-grant)", "O(#domains) policy update; fails at expiry"],
                  ["Back-pointers", "Yes", "Yes", "Yes", "No", "O(#caps of obj); walks object cap chain"],
                  ["Indirection", "No (per entry)", "Yes", "No", "Yes (temp)", "O(1); disable or delete global table entry"],
                  ["Keys", "No (per object)", "Yes", "No", "No", "O(1); rotate object's master key"],
              ],
              col_widths=[1.8, 1.4, 1.5, 1.5, 1.4, 4.6])
    add_card(s5, 0.55, 5.05, 12.2, 1.8, "Core Architectural Insight", [
        "No single scheme wins all dimensions: O(1) revocation (Indirection, Keys) sacrifices per-holder selectivity and partial right removal.",
        "Capability checks never query the object manager's ACL/policy—validity comes strictly from the token and scheme metadata."
    ], header_color=AMBER)
    set_notes(s5, "Capability revocation is hard because tokens are delegated across domains. Reacquisition is delayed; back-pointers are immediate, selective, and partial at O(n) cost; indirection and keys achieve O(1) revocation by trading away selectivity and partial granularity.")

    # ---------------- Slide 6: System Architecture & Data Structures ----------------
    s6 = prs.slides.add_slide(blank)
    add_bg(s6)
    add_header(s6, "System Architecture & Data Structures", "Dual-synchronized matrix_t and protected capsys_t store (acm.h)", "Muhammad Idress Khan", 6)
    add_card(s6, 0.55, 1.35, 5.95, 5.5, "matrix_t (Synchronized Dual Linked Lists)", [
        "MAX_DOM = 512, MAX_OBJ = 1024, NAME_LEN = 32.",
        "acl[o] -> linked list of <dom, r> (column view).",
        "clist[d] -> linked list of <obj, r> (row view).",
        "Single update path: mx_set() invokes acl_put() AND clist_put().",
        "Deleting a cell (r = 0) frees nodes in both lists.",
        "mx_consistent() verifies exact isomorphism of both views."
    ], header_color=BLUE)
    add_card(s6, 6.8, 1.35, 5.95, 5.5, "capsys_t (Kernel-Style Protected Token Array)", [
        "cap_t: {holder, obj, r, valid, expires, key, ind, bp_next, parent}.",
        "Domains refer to tokens by integer capid (unforgeable).",
        "S_REACQUIRE: clock, lifetime, policy[MAX_DOM][MAX_OBJ].",
        "S_BACKPTR: bp_head[obj] intrusive list via bp_next.",
        "S_INDIRECT: obj_ind[obj] -> ind_t {obj, enabled, deleted}.",
        "S_KEY: master_key[obj] matched against cap.key."
    ], header_color=TEAL)
    set_notes(s6, "In acm.h, matrix_t stores both ACL columns and C-list rows simultaneously, routed exclusively through mx_set() so they cannot drift. capsys_t holds protected cap_t entries and scheme state for all four revocation engines.")

    # ---------------- Slide 7: Implementation Highlights ----------------
    s7 = prs.slides.add_slide(blank)
    add_bg(s7)
    add_header(s7, "Implementation Highlights", "Pure C11 modules compiled with -Wall -Wextra -pedantic (0 warnings)", "Rija Faisal Rao", 7)
    add_card(s7, 0.55, 1.35, 3.85, 5.5, "matrix.c", [
        "STAR(r) shifts R_BASE bits by 3 for independent r*, w*, x*.",
        "mx_copy validates single base right and src != dst.",
        "mx_owner_grant / remove check R_OWNER on column.",
        "mx_control_remove checks R_CONTROL on dom:TARGET."
    ], header_color=BLUE)
    add_card(s7, 4.7, 1.35, 3.9, 5.5, "capsys.c", [
        "cs_delegate checks parent first, attenuates rights, copies parent value before realloc.",
        "cs_revoke rejects unsupported requests (E_UNSUPPORTED) BEFORE editing state.",
        "fresh_key() uses odd LCG multiplier so rotated key always differs."
    ], header_color=TEAL)
    add_card(s7, 8.9, 1.35, 3.85, 5.5, "main.c & Makefile", [
        "CLI interpreter: ./acm run FILE|-",
        "Built-in verifier: ./acm test",
        "CSV benchmark: ./acm bench (clock_gettime).",
        "Zero root access, zero external libs."
    ], header_color=NAVY)
    set_notes(s7, "Our C11 code compiles cleanly with strict warnings. Key engineering safeguards include value-copying parent caps before array reallocation in cs_delegate, atomic pre-validation of unsupported revocations, and guaranteed distinct key rotation in fresh_key.")

    # ---------------- Slide 8: Live Demo Plan & Backup ----------------
    s8 = prs.slides.add_slide(blank)
    add_bg(s8)
    add_header(s8, "Live Demo Plan & Backup Checklist", "Demonstrating matrix rules, 4 revocation schemes, and automated verification", "Muhammad Idress Khan", 8)
    add_card(s8, 0.55, 1.35, 6.1, 5.5, "Live Terminal Commands", [
        "1. Build cleanly:\n   make clean && make",
        "2. Matrix Rules & Domain Switching:\n   ./acm run examples/02_copy_owner_control.txt\n   ./acm run examples/05_domain_switching.txt",
        "3. Revocation Scheme Comparison:\n   ./acm run examples/04_revocation_compare.txt",
        "4. Full Automated Test Suite:\n   ./acm test"
    ], header_color=NAVY)
    add_card(s8, 6.95, 1.35, 5.8, 5.5, "Expected Key Observations & Backup", [
        "Scripts 02 & 05: copy/owner/control rules + Fig. 17.5 domain switching (D1->D2->D3->D4->D1) & revoking switch.",
        "Script 04: reacquire lives until clock=10; indirect rejects per-holder revoke, toggles temp/crestore; key reports 'stale key'.",
        "Test run: 187 checks passed, 0 failed.",
        "Backup: Verified outputs stored in sample_output/*.out & test_output.txt."
    ], header_color=GREEN)
    set_notes(s8, "We will now run the live demo: first build with make, then run script 02 for copy/owner/control rules, script 05 for domain switching, script 04 comparing reacquire, indirect, and key revocation, and finally ./acm test showing 187/187 passing checks.")

    # ---------------- Slide 9: Verification & Fuzz Testing ----------------
    s9 = prs.slides.add_slide(blank)
    add_bg(s9)
    add_header(s9, "Verification & Fuzz Testing Results", "10 test suites in tests.c + 20,000-operation differential fuzzing", "Rija Faisal Rao", 9)
    add_card(s9, 0.55, 1.35, 3.85, 2.3, "Overall Suite Result", [
        "187 checks passed, 0 failed.",
        "Zero memory leaks verified via node count.",
        "0 compiler warnings (-Wall -Wextra)."
    ], header_color=GREEN)
    add_card(s9, 4.7, 1.35, 3.9, 2.3, "Differential Fuzz Test [6]", [
        "20,000 random updates + 20% deletions.",
        "30 domains x 40 objects vs dense ref[30][40].",
        "ACL & C-list match ref on every cell."
    ], header_color=BLUE)
    add_card(s9, 8.9, 1.35, 3.85, 2.3, "Stress & Edge Tests [7–10]", [
        "5,000+ backptr caps revoked in 1 call.",
        "Forged capid, empty needs, self-copy denied.",
        "Idempotent double-revoke verified."
    ], header_color=TEAL)
    add_table(s9, 0.55, 3.95, 12.2, 2.9,
              ["Groups", "Coverage Scope", "Verified Invariants"],
              [
                  ["[1] – [5]", "Matrix basics, Copy, Owner, Control, Domain Switching", "Multi-right AND checks, column/row authority, Fig. 17.5 switching"],
                  ["[6]", "Randomized Consistency Fuzzing (20,000 operations)", "ACL == C-list == dense reference, mx_node_count() exact"],
                  ["[7] – [10]", "Reacquisition, Back-pointers, Indirection, Keys", "Delayed expiry, delegation attenuation, O(1) steps, stale keys"],
              ],
              col_widths=[1.5, 5.2, 5.5])
    set_notes(s9, "Our test suite passes 187 out of 187 checks across 10 groups, including domain switching, a 20,000-operation differential fuzz test verifying zero drift between ACLs and C-lists, plus a 5,000-capability stress test on back-pointers.")

    # ---------------- Slide 10: Benchmark Analysis ----------------
    s10 = prs.slides.add_slide(blank)
    add_bg(s10)
    add_header(s10, "Benchmark Analysis (bench.csv)", "Empirical revocation scaling (n = 100..100k) and 400x400 ACL vs. C-List queries", "Muhammad Idress Khan", 10)
    add_table(s10, 0.55, 1.35, 12.2, 2.5,
              ["Scheme", "100 caps (steps / us)", "1,000 caps", "10,000 caps", "100,000 caps", "1-Holder Steps", "Check (ns)"],
              [
                  ["reacquire", "100 / 0.65", "100 / 0.63", "100 / 0.67", "100 / 0.73", "1", "3.0 – 3.2"],
                  ["backptr", "100 / 1.10", "1,000 / 4.15", "10,000 / 35.08", "100,000 / 358.03", "100 – 100,000", "2.5 – 2.6"],
                  ["indirect", "1 / 0.52", "1 / 0.65", "1 / 0.72", "1 / 0.66", "UNSUPPORTED", "3.3 – 3.5"],
                  ["key", "1 / 0.75", "1 / 0.67", "1 / 0.52", "1 / 0.76", "UNSUPPORTED", "3.2 – 3.3"],
              ],
              col_widths=[1.4, 1.85, 1.8, 1.8, 2.0, 1.85, 1.5])
    add_table(s10, 0.55, 4.15, 12.2, 2.5,
              ["K / Domain", "Total Cells", "who (ACL steps)", "who (C-List steps)", "what (C-List steps)", "what (ACL steps)", "Orthogonal Penalty"],
              [
                  ["2", "797", "1.9", "1,196.2", "2.0", "1,595.0", "630x – 798x"],
                  ["8", "3,164", "7.7", "3,536.7", "8.0", "3,934.0", "459x – 492x"],
                  ["32", "12,304", "30.4", "12,254.0", "30.5", "12,620.5", "403x – 414x"],
              ],
              col_widths=[1.3, 1.4, 1.75, 1.85, 1.95, 1.85, 2.1])
    set_notes(s10, "Our benchmark confirms O(1) vs O(n) revocation scaling: at 100,000 capabilities, indirect and key finish in 1 step (~0.7 us) while back-pointers scale to 100,000 steps (358 us). On a 400x400 matrix, querying along the wrong axis costs 400x to 798x more steps.")

    # ---------------- Slide 11: Limitations, Future Work & References ----------------
    s11 = prs.slides.add_slide(blank)
    add_bg(s11)
    add_header(s11, "Limitations, Future Improvements & References", "Scope boundaries, real-world capability systems, and citations", "Rija Faisal Rao", 11)
    add_card(s11, 0.55, 1.35, 5.95, 3.0, "Current Limitations", [
        "Compile-time limits (MAX_DOM=512, MAX_OBJ=1024).",
        "User-space simulation vs. kernel/hardware isolation (seL4 CSpaces, FreeBSD Capsicum, CHERI fat pointers).",
        "Reacquire delegation window: unexpired revoked caps can still delegate until timer expiry."
    ], header_color=AMBER)
    add_card(s11, 6.8, 1.35, 5.95, 3.0, "Future Improvements", [
        "Dynamic hash tables for unbounded domains & objects.",
        "Per-holder sub-keys / key trees for selective O(1) revocation.",
        "Persistent JSON/binary snapshots across CLI sessions."
    ], header_color=TEAL)
    add_card(s11, 0.55, 4.55, 12.2, 2.35, "References & Q&A", [
        "Silberschatz, Galvin & Gagne, Operating System Concepts (10th Ed.), Ch. 17 (§17.4–17.7, §17.10).",
        "Linux man pages: capabilities(7), acl(5), setfacl(1), clock_gettime(3)  |  Windows Access Tokens & DACLs  |  H. M. Levy (1984).",
        "Thank you! Group 3 (Rija Faisal Rao & Muhammad Idress Khan) — Open for Questions."
    ], header_color=NAVY)
    set_notes(s11, "To wrap up: our simulator has fixed compile-time bounds, runs in user space rather than kernel hardware like seL4 or CHERI, and highlights the delayed-revocation delegation window. Thank you—we welcome your questions.")

    prs.save("Topic17_Slides.pptx")
    print("Generated Topic17_Slides.pptx successfully (11 slides).")


if __name__ == "__main__":
    build()
