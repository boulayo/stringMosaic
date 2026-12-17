#!/usr/bin/env python3
# Usage: python3 tests/mut_sets.py [mutation_name ...]
# "Test of the tests" for the functions of the sets, their written order, the composites ('cross', 'sep'), the candidate, the readers and '--list': deliberately breaks, one at
# a time (one-line mutations), the delicate points in a COPY of the module, rebuilds the tool and runs the suites that must notice it (tests/mutlib.py): every mutation must be
# caught (at least one FAIL). If one survives, either the tests have a hole or the mutation is equivalent. Equivalent mutations (or on removed code) are commented out in the
# list, with the reason.
import sys
C, SP = None, 'mosaic_rules.h'                # C: any file of the module (the text is looked for in all of them)
STD = ['t_list', 't_examples']
MUT = [
 # ---- written order: each function is a step on its own
 # ---- a function opens a step of its own (mosaic_header.h: hc_fn); '|' is a mark that closes the current step
 ('function_joins_the_previous_step', 'mosaic_header.h', 'if (!o->last || o->stfn) hc_step_new(o);', 'if (!o->last) hc_step_new(o);', STD),
 # ('bar_does_not_close_the_step' removed: equivalent. Every function opens a step of its own (hc_fn), so the '|' between two functions changes nothing, as the language says)
 # ('begin_case' removed: the internal word 'case' no longer exists (swapcase is a new function, mosaic_functions.h): the branch and all of 'case' were removed)
 # ('bar_closes_step' removed: equivalent: without END_STAGE() on the '|' the FN_BEGIN() of the following function takes care of it (at most one empty step, which sp_class_of skips))
 ('steps_after_the_first_ignored', C, "for (const Step *s = p; s; s = s->next) exp_do_step(sx, c, s, &bb, &bc);", "for (const Step *s = p; s; s = NULL) exp_do_step(sx, c, s, &bb, &bc);", STD),
 ('step_without_remove', C, "    if (s->fns && s->fns->remove > 0) exp_pass_remove(c, s->fns, bb, bc);\n", "", STD),
 ('step_without_replace', C, "    exp_pass_replace(c, s, bb, bc);\n    exp_pass_part(sx, c, s);", "    exp_pass_part(sx, c, s);", STD),
 ('step_without_partition', C, "    exp_pass_replace(c, s, bb, bc);\n    exp_pass_part(sx, c, s);", "    exp_pass_replace(c, s, bb, bc);", STD + ['t_partitions']),
 # ---- [@rules] clauses: they are concatenated after the title, in the order of the file
 # STALE (code moved or rewritten, to be rewritten on the new code): ('clauses_in_reverse_order', SP, "for (int c = 0; c < P->ncl; c++) if ((mask[c >> 6] >> (c & 63)) & 1) {", "for (int c = P->ncl - 1; c >= 0; c--) if ((mask[c >> 6] >> (c & 63)) & 1) {", STD),
 # STALE (code moved or rewritten, to be rewritten on the new code): ('clauses_first_step_only', SP, "for (const Step *s = &P->prof[c]; s; s = s->next) if (!stg_blank(s)) {", "for (const Step *s = &P->prof[c]; s; s = NULL) if (!stg_blank(s)) {", STD),
 # STALE (code moved or rewritten, to be rewritten on the new code): ('title_first_step_only', SP, "for (const Step *s = &P->base; s; s = s->next) if (s == &P->base || !stg_blank(s)) {", "for (const Step *s = &P->base; s; s = NULL) if (s == &P->base || !stg_blank(s)) {", STD),
 # ('min_clause_the_smallest' removed: min/max of length per set and per clause ('min K', 'max K') no longer exist in 4.0 (where(len ...) and [@length]): the code was removed)
 # ('max_clause_the_largest' removed: like the previous one)
 # ('max_clause_ignored_with_empty_title' removed: like the previous one)
 # STALE (code moved or rewritten, to be rewritten on the new code): ('clause_discard_lost', SP, "dr |= P->drop[c];", "", STD),
 # ---- G3: the lines of a block (mosaic_reader.h: body_line): a where line under a list is a condition, a step at the end of the header (L47)
 ('where_line_refused_under_a_list', 'mosaic_reader.h', 'BLK[] = { CL_WHERE, CL_WHERE,', 'BLK[] = { 0, CL_WHERE,', ['t_syntax'] + STD),
 # ('where_line_into_a_function' removed: the where line holds after the functions (L47): joined to the last step or in a step of its own it gives the same strings, only the plan differs)
 ('where_line_before_the_functions', 'mosaic_reader.h', 'if (h) h->next = s; else STEPS[cur] = s;', 's->next = STEPS[cur]; STEPS[cur] = s;', ['t_syntax'] + STD),
 # ---- L11 and S15: the separators and the tails of the candidate (mosaic_reader.h: sc_push; mosaic_compose.h: the cells of 'sep ... at'; mosaic_count.h)
 ('assembly_seps_twice', 'mosaic_pickset.h', "    if (h && pkh_get(h, s) >= 0) { free(s); return; }\n", "", ['t_syntax'] + STD),
 ('assembly_at_rule_of_the_picks_lost', 'mosaic_compose.h', "l >= nl || (!lay[l] && a) || (n > 1 && lay[l] == full && s) || (sx->nosep", "l >= nl || (sx->nosep", ['t_syntax'] + STD),
 ('assembly_empty_sep_joins', 'mosaic_compose.h', " || (sx->nosep && n > 1 && lay[l] != full) ? CM_SKIP", " ? CM_SKIP", ['t_syntax'] + STD),
 ('assembly_at_separator_never', 'mosaic_compose.h', "#define CM_JA(i) ((i) < 64 && ((am >> (i)) & 1))", "#define CM_JA(i) (0)", ['t_syntax'] + STD),
 ('count_cells_of_two_pieces', 'mosaic_count.h', "* CN_V(0, P + j, f) * cn_cells(sx, P + j + f);", "* CN_V(0, P + j, f) * cn_cells(sx, 2);", ['t_syntax'] + STD),
 # ('count_empty_separator_assumed', 'count_empty_tail_assumed' removed: B4b-5, the empty text is a candidate, the count no longer takes it away)
 # ---- B4b-5: the empty text is a candidate, also every piece absent: tried once (mosaic_compose.h: cm_join), counted (mosaic_count.h), left out with its prefix (cm_pruned)
 ('empty_candidate_not_tried', 'mosaic_compose.h', "    if (R->n < 2 && !k->first_cell) return;", "    if (R->n == 0 || (R->n < 2 && !k->first_cell)) return;", ['t_syntax', 't_list'] + STD),
 # ---- L38: n in the where of a cross, the components present: a shape of the cross left out (mosaic_composite.h), the walk of the candidate cut while composing (cm_nok)
 ('n_of_a_cross_ignored', 'mosaic_composite.h', "g->npc && comb_nok(sx, (const XN *)cs->wn, g->npc) ?", "g->npc ?", ['t_syntax']),
 ('n_range_only_the_pieces_so_far', 'mosaic_compose.h', "int lo = n, hi = n + MBK - t + NFLOATING - jo;", "int lo = n, hi = n;", ['t_syntax', 't_count_filters']),
 ('count_the_empty_candidate_lost', 'mosaic_count.h', "multi + one + empty) * (long double)NTAILS;", "multi + one) * (long double)NTAILS;", ['t_syntax', 't_list'] + STD),
 # ---- the signature of a sets file: the written order is part of it
 # ---- H5-u: every function adds its results to the element, only puts them in its place (mosaic_functions.h: fx_pre)
 ('only_ignored', C, "    if (!x->only || s->npops) return;", "    return;", ['t_syntax', 't_functions_random'] + STD),
 ('every_function_replaces', C, "    if (!x->only || s->npops) return;", "    if (s->npops) return;", ['t_syntax', 't_functions_random'] + STD),
 ('only_loses_the_element_as_it_is', C, "sn->pm[i] = fx_resolve(x, c->v[i], &xr) > 0; }", "sn->pm[i] = 0; }", ['t_lenargs'] + STD),
 ('only_swaps_lose_zero_swaps', C, "&& !x->mincnt) for (int i = 0; i < c->n; i++) sn->pm[i] = 1;", "&& !x->mincnt) for (int i = 0; i < c->n; i++) sn->pm[i] = 0;", ['t_functions_random', 't_syntax'] + STD),
 ('signature_without_the_headers', C, 'sb_add(o, "]"); sg_lines(sx, o, 0, i);', 'sb_add(o, "]\\n");', ['t_canon']),   # RL8: the canonical form
 # ---- R5a-a: the canonical form writes a name as the names compare it, an element in quotes that needs none without them, a where(...) that is a line as the line
 ('r5a_set_name_as_written', 'mosaic_header.h', "a->fl |= AF_FOLD; return hc_dup(x, (size_t)k);", "return hc_dup(x, (size_t)k);", ['t_canon']),
 ('r5a_column_as_written', 'mosaic_bind.h', "    n->fl |= AF_FOLD;\n", "", ['t_canon']),
 ('r5a_quotes_kept', 'mosaic_ast.h', "    return k > 0 ? k : 0;\n}", "    return 0;\n}", ['t_canon', 't_ast']),
 ('r5a_header_where_kept', 'mosaic_sig.h', "    while (x && x->kind == AK_WHERE) x = x->next;\n    return !x;", "    return 0;", ['t_canon']),
 # ('r5a_cross_where_kept' removed: L47-b, the where(...) right after a cross is no longer a line; at the end of its header it is, as r5a_header_where_kept tests)
 # ('r5a_candidate_where_as_a_cross' removed: L47-b, a where(...) at the end of the header is a line under every set that is not a pick: the rule of the cross is gone)
 ('l47b_where_at_the_end_of_a_cross_not_a_line', 'mosaic_sig.h', "if (x->kind != AK_WHERE || (set >= 0 && PICK_NAME[set])) return 0;", "if (x->kind != AK_WHERE || (set >= 0 && (PICK_NAME[set] || COMPOSITE[set]))) return 0;", ['t_canon']),
 # L47-b: the where lines of a cross hold after its functions; their conjuncts on the columns are still checked on the pieces (mosaic_combread.h: comb_clauses, comb_apart)
 ('l47b_lines_before_the_functions', 'mosaic_combread.h', "int nb = fn ? cs->nwu - cs->wfront : 0;", "int nb = 0;", ['t_syntax', 't_pickset']),
 ('l47b_columns_after_the_functions_lost', 'mosaic_combread.h', "for (int q = 0; q < nv; q++) st->wx = xn_and(sx, (XN *)st->wx, v[q]);", "", ['t_syntax']),
 # L47-c: a where(...) after a function of the header names the columns as the where lines do (comb_apart), in a cross and in the candidate (filt_chain)
 ('l47c_where_of_the_header_without_columns', 'mosaic_combread.h', "(fn && comb_apart(sx, &STEPS[i], i, cs, st))", "0", ['t_syntax']),
 ('l47c_where_of_the_candidate_without_columns', 'mosaic_reader.h', " || (j == sx->cfn - 1 && filt_chain(sx))", "", ['t_syntax']),
 ('l47c_text_of_the_where_lost', 'mosaic_combread.h', "    if (!w->wx) { *at = (Step *)s->next;", "    if (1) { *at = (Step *)s->next;", ['t_syntax']),
 ('l47c_columns_of_the_candidate_lost', 'mosaic_combread.h', "st->wx = xn_and(sx, (XN *)l.wx, (XN *)st->wx);", "st->wx = l.wx;", ['t_syntax']),
 # E32: the sets that the functions of the candidate name get their elements when the candidate is built (mosaic_build.h: filt_bind)
 ('e32_functions_of_the_candidate_without_their_sets', 'mosaic_build.h', "    if (sx->cfn) fx_resolve_change(sx, sx->cfn - 1);\n", "", ['t_syntax']),
 # E33: --set (only_set) on a component of the candidate written as a cross is that set without the functions of the candidate; --set with its name, the candidates
 ('e33_set_alone_after_the_functions_of_the_candidate', 'mosaic_reader.h', "if (STEPS[c] && !sx->only_set) sx->cfn = c + 1;", "if (STEPS[c]) sx->cfn = c + 1;", ['t_stringmosaic']),
 # E34: the hidden set of the functions of the candidate is named as the candidate (mosaic_sets.h: set_lbl); V3: how= names a set in parentheses as the summary (mosaic_compose.h)
 ('e34_the_functions_of_the_candidate_by_their_text', 'mosaic_sets.h', "if (i < 0 || i == sx->cfn - 1) return", "if (i < 0) return", ['t_syntax']),
 ('v3_how_with_the_internal_name', 'mosaic_compose.h', "return si < 0 ? \"?\" : set_lbl(sx, o >= 0 ? o : si);", "return si < 0 ? \"?\" : SETNAME[o >= 0 ? o : si];", ['t_api']),
 ('e33_the_name_of_the_candidate_no_set', 'mosaic_reader.h', "if (sx->only_set && name_eq(sx->only_set, SETNAME[c])) { free(sx->only_set); sx->only_set = NULL; }", "", ['t_stringmosaic']),
 # ---- L44: the candidate written as a cross, lowered to the plan of the candidate (mosaic_reader.h: lw_lower; mosaic_sig.h: its canonical form)
 ('candidate_optional_component_required', C, 'REQUIRED[j] = r < it->lo;', 'REQUIRED[j] = 1;', ['t_syntax'] + STD),
 ('candidate_tail_ignored', C, 'for (int i = 0; cs && i < cs->nsl + cs->ntl && !rc; i++) {', 'for (int i = 0; cs && i < cs->nsl && !rc; i++) {', ['t_syntax']),
 # L44-g: the functions written after the cross of the candidate (mosaic_compose.h: cm_final); L44 3b: tail and directions both under a cross that is not the candidate
 # (mosaic_composite.h: comb_rec, comb_shape); the columns of the candidate are its components (mosaic_combread.h: filt_colspec)
 ('candidate_functions_ignored', C, 'if (__builtin_expect(k->sx->cfn != 0, 0)) cm_variants(k, s);', 'if (0) cm_variants(k, s);', ['t_syntax', 't_examples']),
 ('nested_tail_not_written', C, 'if (g->tail) { size_t tl = strlen(g->tail);', 'if (0) { size_t tl = strlen(g->tail);', ['t_syntax']),
 ('nested_directions_both_one_order', C, '(long double)(cs->dir == 2 && g->npc - g->nf > 1 ? 2 : 1)', '(long double)1', ['t_syntax']),
 ('candidate_columns_every_set', C, 'if (t && t[0] != \'<\') cs->it[sx->lw_ord[q]].tok = xstrdup(t);', 'if (t && t[0] != \'<\') cs->it[sx->lw_ord[q]].tok = xstrdup(t); for (int i = 0; i < NSETS; i++) if (!cs->it[i].tok && SETNAME[i][0] != \'<\') cs->it[i].tok = xstrdup(SETNAME[i]);', ['t_syntax', 't_filters_pieces']),
 ('candidate_directions_not_in_the_canonical_form', C, 'const CombSpec *cs = i < 0 ? sx->lw_cs : COMPOSITE[i];', 'const CombSpec *cs = i < 0 ? NULL : COMPOSITE[i];', ['t_canon']),
 ('candidate_header_where_not_a_line', C, 'if (STEPS[c] && !STEPS[c]->next) comb_front(sx, c, cs);', '', ['t_syntax', 't_filters_pieces', 't_count_filters']),
 ('candidate_header_where_before_the_functions_a_line', C, 'if (STEPS[c] && !STEPS[c]->next) comb_front(sx, c, cs);', 'comb_front(sx, c, cs);', ['t_syntax']),
 ('unit_prefix_first_slot_first', C, 'for (int t = P->pk[*d] - 1; t >= 0; t--) { int si = P->dir[*d][t], radix', 'for (int t = 0; t < P->pk[*d]; t++) { int si = P->dir[*d][t], radix', ['t_examples', 't_alt_stream']),   # L44-i: the last set varies first
 ('candidate_repeated_component_not_copied', C, 'cp[k] = j < 0 || cs->it[k].hi > 1 ||', 'cp[k] = j < 0 ||', ['t_syntax'] + STD),
 # L44 4b: the conditions of a cross and of the candidate split by column with one rule
 # (mosaic_combread.h: comb_split): a conjunct on two columns is checked on the concatenation, one on a column and on the whole text where the pieces are not at hand is an error
 ('candidate_empty_list_lost', C, "if (it->inl) { c->inl = (char **)xmalloc", "if (c->ninl) { c->inl = (char **)xmalloc", ['t_syntax']),
 ('candidate_empty_piece_without_warning', C, "(SETNAME[i][0] == '<' && !cand)) return;", "SETNAME[i][0] == '<') return;", ['t_syntax']),
 ('columns_two_on_the_first_one', C, "? &wcol : &filt[k];", "? &filt[k] : &filt[k];", ['t_syntax']),
 ('column_and_whole_text_allowed', C, "else if (w && !mix) { *bad = (int)(k - r); free(c); return -1; }", "else if (0) { *bad = (int)(k - r); free(c); return -1; }", ['t_syntax', 't_filters_pieces']),
 # ---- L49: a condition of the candidate on a piece and on the whole text is checked on the finished candidate, with its text (mosaic_compose.h: cm_plate)
 ('l49_mixed_checked_early', 'mosaic_compose.h', "f->late = P->cat != NULL || f->whole;", "f->late = P->cat != NULL;", ['t_filters_pieces', 't_count_filters']),
 ('l49_mixed_without_the_text', 'mosaic_compose.h', "if ((f->late || !k->early) && !cm_peval(k, f, s)) return 0;", "if ((f->late || !k->early) && !cm_peval(k, f, \"\")) return 0;", ['t_filters_pieces']),
 ('l49_mixed_an_error', 'mosaic_combread.h', "comb_split(sx, st, nc, 1, &v, &u, &bad);", "comb_split(sx, st, nc, 0, &v, &u, &bad);", ['t_filters_pieces']),
 # L49-b: under a cross that another set uses it is checked on the concatenation, with its text (mosaic_combread.h: comb_pushdown)
 ('l49b_mixed_an_error', 'mosaic_combread.h', "comb_split(sx, st, cs->nit, 1, &v, &u, &bad)", "comb_split(sx, st, cs->nit, 0, &v, &u, &bad)", ['t_syntax']),
 ('l49b_mixed_pushed_onto_its_column', 'mosaic_combread.h', "XN **to = w || memchr(", "XN **to = memchr(", ['t_syntax']),
 # ---- M3-a: in the where lines of the candidate sep and tail are its separator and its tail (mosaic_bind.h: bd_column; mosaic_compose.h: cm_tails)
 ('m3a_sep_and_tail_swapped', 'mosaic_bind.h', "return cs->nit - 2 + (kw == LXK_TAIL); }", "return cs->nit - 2 + (kw == LXK_SEP); }", ['t_filters_pieces']),
 ('m3a_words_not_the_words', 'mosaic_bind.h', "if (!B->owner1 && (kw == LXK_SEP || kw == LXK_TAIL))", "if (0)", ['t_filters_pieces']),
 ('m3a_one_piece_with_a_separator', 'mosaic_compose.h', "k->cv[NSETS] = np > 1 && k->ex_sep >= 0 ?", "k->cv[NSETS] = k->ex_sep >= 0 ?", ['t_filters_pieces']),
 ('m3a_tail_of_the_first', 'mosaic_compose.h', "k->cv[NSETS + 1] = TAILS[k->ex_tail];", "k->cv[NSETS + 1] = TAILS[0];", ['t_filters_pieces']),
 # ---- B4b-6: a function can give the empty text (mosaic_expand.h: exp_add_x), a length computed to 0 is the empty text (mosaic_steps.h: fx_resolve; mosaic_onefn.h: fn_apply)
 ('b4b6_the_empty_text_dropped', 'mosaic_expand.h', "1 = new, 0 = already present. It no longer has a cap: it grows as long as there is memory (if it runs out, a clear error) */\n", "1 = new, 0 = already present. It no longer has a cap: it grows as long as there is memory (if it runs out, a clear error) */\n    if (!s[0]) return 0;\n", ['t_syntax'] + STD),
 ('b4b6_left_of_zero_nothing', 'mosaic_steps.h', "if (x->lx[LX_SN0].n) { if (LXV(LX_SN0) || v < 0) return -1;", "if (x->lx[LX_SN0].n) { if (LXV(LX_SN0) || v < 1) return -1;", ['t_lenargs', 't_examples']),
 ('b4b6_chain_left_of_zero_as_it_is', 'mosaic_onefn.h', "if (a < 0 || a >= nch) a = nch;", "if (a < 1 || a >= nch) a = nch;", ['t_lenargs', 't_onefn', 't_api']),
 ('b4b6_left_of_the_empty_text_nothing', 'mosaic_functions.h', "hi = x->sn1 > L ? L : x->sn1; len <= hi; len++) {", "hi = L < 1 ? -1 : x->sn1 > L ? L : x->sn1; len <= hi; len++) {", ['t_lenargs', 't_examples', 't_syntax']),
 # D10-b: the number options of the tool and of the program, read by one reader of the module (mosaic_countf.h: mosaic_read_number)
 ('d10b_reader_takes_a_plus', 'mosaic_countf.h', "if ((*d >= '0' && *d <= '9') || (!whole", "if ((*d >= '0' && *d <= '9') || *d == '+' || (!whole", ['t_count_filters']),
 # D10-c: digits, a point and an exponent only, a minus only when the lowest value is below 0
 ('d10c_reader_takes_hex_and_inf', 'mosaic_countf.h', '    if (e && e > d + strspn(d, "0123456789.eE+-")) e = NULL;', '', ['t_count_filters']),
 ('d10c_reader_takes_a_minus_always', 'mosaic_countf.h', "const char *d = v + (*v == '-' && lo < 0);", "const char *d = v + (*v == '-');", ['t_count_filters']),
 ('d10b_mb_without_its_unit', 'mosaic_countf.h', "x *= u == 'k' ? 1.0L / 1024 : u == 'g' ? 1024 : 1;", "x *= 1;", ['t_count_filters']),
 # B6-a: a repeat computed to 0 times is the empty text, in a set (mosaic_steps.h: fx_resolve) and in a chain (mosaic_onefn.h: fn_apply)
 ('b6a_repeat_of_zero_nothing', 'mosaic_steps.h', "if ((o->rep0 || o->rep1) && (!fn_ok_rep(o->rep0)", "if (1 && (!fn_ok_rep(o->rep0)", ['t_lenargs']),
 ('b6a_chain_repeat_of_zero_as_it_is', 'mosaic_onefn.h', "ok = !a || fn_ok_rep(a);", "ok = fn_ok_rep(a);", ['t_api']),
 # L44 4a: the templates of a cross decoded from their number (mosaic_composite.h: comb_tpl), and the element k of a cross generated on the fly (lz_seed: its template kept for the next ones)
 ('floating_first_one_only', C, "while (!g->bfl[q] || g->used[q] || j-- > 0) q++;", "while (!g->bfl[q] || g->used[q]) q++;", ['t_syntax'] + STD),
 ('lazy_template_kept', C, "if (k < z->k0 || k >= z->k1) {", "if (!z->k1) {", ['t_syntax'] + STD),
 # S15: the alternative layouts of the 'sep ... at' lines under a cross and the separators of 'at' (mosaic_composite.h: comb_ix_init, comb_seps)
 ('cross_first_layout_only', C, "ns; l < nl; l++) ix->narr[n] += comb_seps(", "ns; l < nl && l < 1; l++) ix->narr[n] += comb_seps(", ['t_syntax']),
 ('cross_first_at_separator_only', C, "* (lay ? (uint64_t)cs->natsep : 1);", "* 1;", ['t_syntax']),
 # ---- composite sets
 # STALE (code moved or rewritten, to be rewritten on the new code): ('comb_sep_without_empty', C, "    g->sidx = -1; comb_rec(sx, g, 0, 0);\n    if (g->npc > 1)", "    g->sidx = -1;\n    if (g->npc > 1)", STD),
 # STALE (code moved or rewritten, to be rewritten on the new code): ('comb_sep_first_only', C, "if (g->npc > 1) for (int s = 0; s < g->cs->nsep; s++) { g->sidx = s; comb_rec", "if (g->npc > 1) for (int s = 0; s < 1 && s < g->cs->nsep; s++) { g->sidx = s; comb_rec", STD),
 # STALE (code moved or rewritten, to be rewritten on the new code): ('comb_sep_also_in_front', C, "if (pi > 0 && g->sidx >= 0) {", "if (g->sidx >= 0) {", STD),
 ('comb_repeats_without_max', C, "long r = cs->it[k].hi - cs->it[k].lo + 1;", "long r = cs->it[k].hi - cs->it[k].lo + (cs->it[k].hi == cs->it[k].lo);", STD),
 ('comb_repeats_without_zero', C, "for (int c = 0; c < g->cp[k]; c++) {", "for (int c = 0; c < (g->cp[k] ? g->cp[k] : 1); c++) {", STD),
 # STALE (code moved or rewritten, to be rewritten on the new code): ('comb_cycle_not_detected', C, 'if (state[j] == 1) { fprintf(stderr, "sets: line %d: \'%s\': \'%s\' contains', 'if (state[j] == 77) { fprintf(stderr, "sets: line %d: \'%s\': \'%s\' contains', STD),
 ('comb_dependencies_ignored', C, "if (CBSTATE[j] == BUILD_TODO && comb_finish(sx, j)) return -2;", "if (0) return -2;", STD),
 ('comb_components_without_functions', C, "        } else expand_warn(sx, j);", "        } else {}", STD),
 ('comb_composite_without_functions', C, "set_lbl(sx, x), what);\n    expand_warn(sx, x);", "set_lbl(sx, x), what);\n", STD),
 # STALE (code moved or rewritten, to be rewritten on the new code): ('comb_empty_without_warning', C, 'if (NEL[x] == 0 && !REQUIRED[x]) fprintf(stderr, "WARNING: \'%s\' (cross/permute) produced no concatenation', 'if (0) fprintf(stderr, "WARNING: \'%s\' (cross/permute) produced no concatenation', STD),
 ('comb_components_not_off', C, "it->set = j; if (j != i) { OFF[j] = 1; if", "it->set = j; if (j != i) { if", STD),
 ('comb_optional_required', C, "    if (a->kind == AK_OPTQ) { it.lo = 0; a = a->kid; }  ", "    if (a->kind == AK_OPTQ) { it.lo = 1; a = a->kid; }  ", STD),
 # ('comb_inverted_range_ok' removed: name*N and the ranges in the components no longer exist (4.0))
 ('comb_too_many_shapes_ok', C, "if (shapes > 1e6) {", "if (shapes > 1e15) {", ['t_functions_random'] + STD),
 ('comb_too_many_strings_ok', C, "> (double)ram_room(sx)) || tot > 2e9;", "> (double)ram_room(sx)) || tot > 2e15;", ['t_functions_random'] + STD),
 # STALE (code moved or rewritten, to be rewritten on the new code): ('comb_estimate_without_separators', C, "            if (g->npc > 1) p *= (double)(cs->nsep + 1);                                        /* one separator per concatenation", "            /* one separator per concatenation", ['t_functions_random'] + STD),
 ('comb_estimate_without_repeats', C, "for (int c = 0; c < g->cp[k]; c++) {", "for (int c = 0; c < (g->cp[k] > 0); c++) {", STD),
 # ('comb_ambiguous_name_ok' removed: two sets with the same name are an error: an ambiguous name can no longer exist)
 ('comb_text_as_component_ok', C, 'if (IS_STREAMED(j)) { mosaic_msg(sx, "sets: line %d: \'%s\': \'%s\' %s and cannot be a component\\n"', 'if (0) { mosaic_msg(sx, "sets: line %d: \'%s\': \'%s\' %s and cannot be a component\\n"', STD + ['t_syntax']),
 # ---- L30: several 'file' sets (mosaic_reader.h: check_sets, file_to_list; a file used by another set is read into memory when it is used)
 ('l30_first_slot_streamed', 'mosaic_reader.h', "stream_bytes(sx, i, -1, 0, 0); if (z > best) { best = z; win = i; } }", "stream_bytes(sx, i, -1, 0, 0); if (z >= 0 && win < 0) { best = z; win = i; } }", ['t_alt_stream']),
 ('l30_last_of_the_biggest', 'mosaic_reader.h', "stream_bytes(sx, i, -1, 0, 0); if (z > best) { best = z; win = i; } }", "stream_bytes(sx, i, -1, 0, 0); if (z >= best) { best = z; win = i; } }", ['t_alt_stream']),
 ('l30_others_not_into_memory', 'mosaic_reader.h', "if (i != win && stream_bytes(sx, i, -1, 0, 0) >= 0) stream_bytes(sx, i, -1, 1, 0);", "if (0) stream_bytes(sx, i, -1, 1, 0);", ['t_alt_stream']),
 ('l30a_text_not_first', 'mosaic_reader.h', "if (TEXT_SPEC[s]) return LLONG_MAX / 8;", "if (TEXT_SPEC[s]) return 0;", ['t_alt_stream']),
 ('l30b_floating_streamed', 'mosaic_reader.h', "long long z = ISFLOATING[i] ? -1 : stream_bytes(sx, i, -1, 0, 0);", "long long z = stream_bytes(sx, i, -1, 0, 0);", ['t_alt_stream']),
 ('l30_users_not_seen', 'mosaic_reader.h', "    for (int i = 0; i < NSETS; i++) {\n        if (USER_OFF[i] || int_in(in, nin, i)) continue;", "    for (int i = 0; i < 0; i++) {\n        if (USER_OFF[i] || int_in(in, nin, i)) continue;", ['t_alt_stream']),
 ('l30_part_used_elsewhere_streamed', 'mosaic_reader.h', "if ((!cs && !SPATH[s] && !TEXT_SPEC[s]) || set_user(sx, s, &up, up >= 0)) return -1;", "if ((!cs && !SPATH[s] && !TEXT_SPEC[s]) || (up < 0 && set_user(sx, s, &up, up >= 0))) return -1;", ['t_alt_stream']),
 # VP1: a unit cut into pieces of a big slot walks only its piece, and the empty slot comes with the first piece only
 ('vp1_every_piece_from_the_start', 'mosaic_compose.h', "*e0 = (int)c * P->ch[*d]; *e1 =", "*e0 = 0; *e1 =", ['t_list']),
 ('vp1_every_piece_to_the_end', 'mosaic_compose.h', "*e1 = *e0 + P->ch[*d] < n ? *e0 + P->ch[*d] : n;", "*e1 = n;", ['t_list']),
 ('vp1_check_counts_the_whole_slot', 'mosaic_compose.h', "lo = t == k->rt ? k->r0 : 0, hi = t == k->rt ? k->r1 : NEL[si],", "lo = 0, hi = NEL[si],", ['t_count_filters', 't_api']),
 ('left_out_without_the_empty_text', 'mosaic_compose.h', "few = n + np == 0 ? allopt + one_floating", "few = n + np == 0 ? one_floating", ['t_count_filters', 't_api']),
 # L44 step 2: the bounds of the candidate cut a prefix while the candidates are composed (mosaic_compose.h: cm_prune_*; mosaic_pushdown.h: CombPrune, shared with cross ... where)
 ('prune_bound_off_by_one', 'mosaic_pushdown.h', "if (lo > pr->b[k].hi || hi < pr->b[k].lo) return 0;", "if (lo >= pr->b[k].hi || hi < pr->b[k].lo) return 0;", ['t_list']),
 ('prune_optional_slot_required', 'mosaic_pushdown.h', "        if (opt && opt[i]) mn = 0;\n", "", ['t_list']),
 ('prune_tails_least_only', 'mosaic_compose.h', "if (v < *lo) *lo = v; if (v > *hi) *hi = v; }", "if (v < *lo) *lo = v; }", ['t_list']),
 ('prune_like_piece_before_its_separator', 'mosaic_compose.h', "|| !wb_pre_ok(&pr->w, o + sl, s, l) ?", "|| !wb_pre_ok(&pr->w, o, s, l) ?", ['t_list']),
 # ('prune_like_without_separator' left out: equivalent. Without comparing the separator a prefix is cut less often, and the where still runs on every candidate)
 ('prune_at_joints_as_plain', 'mosaic_compose.h', "am ? __builtin_popcountll(am) : 0", "0", ['t_list']),
 # B4e-4: a union is read part after part as the sets cite its parts (t_syntax: the two plans, in memory and with a limit where nothing fits)
 ('b4e4_citations_not_seen', 'mosaic_reader.h', "    if (cite_by(sx, j, in, nin)) return 1;\n", "", ['t_syntax']),
 ('b4e4_the_union_uses_its_parts', 'mosaic_reader.h', "if (USER_OFF[i] || int_in(in, nin, i)) continue;", "if (USER_OFF[i]) continue;", ['t_syntax']),
 ('b4e4_a_set_off_cites', 'mosaic_sets.h', "!int_in(in, nin, by) && (by < 0 || !USER_OFF[by])) return 1;", "!int_in(in, nin, by)) return 1;", ['t_syntax']),
 ('l30_component_not_read', 'mosaic_composite.h', "        if (file_use(sx, j)) return -2;\n", "", ['t_alt_stream']),
 ('l30_list_of_values_not_read', 'mosaic_build.h', "    if (j != owner && file_use(sx, j)) return -2;\n", "", ['t_alt_stream', 't_pickset']),
 ('l30_no_memory_limit', 'mosaic_reader.h', "if (room && by > room) { char b[32];", "if (0) { char b[32];", ['t_alt_stream']),
 ('l30_memory_not_counted', 'mosaic_reader.h', "RAM_USED += by; free(SPATH[j]);", "free(SPATH[j]);", ['t_alt_stream']),
 ('l30_lines_twice_not_copies', 'mosaic_reader.h', "by += strlen(e) + 49; else if (e) set_dup(sx, j);", "by += strlen(e) + 49;", ['t_pickset']),
 # ---- E24: the sample of a file read part after part, spread over all of it (mosaic_stream.h: src_sample, file_lines), and its error in the error of the count
 ('e24_sample_of_the_first_lines', 'mosaic_stream.h', "long long lo = m > 1 ? strat_at(k, S->size, m, 0) : 0;", "long long lo = m > 1 ? k * len : 0;", ['t_count_filters']),
 ('e24_error_of_the_sample_lost', 'mosaic_stream.h', "S->vrel = S->vest && S->gen != SRC_PICKS && v > 0 ? (double)sqrtl(v) : 0;", "S->vrel = 0;", ['t_count_filters']),
 ('e24_long_line_read_to_its_end', 'mosaic_stream.h', "while (c != '\\n' && c != EOF && pos < hi) { c = fgetc(f); pos++; }", "while (c != '\\n' && c != EOF) { c = fgetc(f); pos++; }", ['t_count_filters']),
 # ---- (the old 'filtra' is where(count(...)): its mutations are in mut_picks.py, kind 'cn', and mut_partitions.py)
 # ('filter_all_without_max' removed: equivalent: for 'all' the minimum is already u.n (all the pieces) and the pieces of a class never exceed u.n, so the maximum never discards anything)
 # ---- --list
 # STALE (code moved or rewritten, to be rewritten on the new code): ('list_one_direction', C, "for (int d = 0; d < NDIR && LIST_DONE < LIST_N; d++) {", "for (int d = 0; d < 1 && LIST_DONE < LIST_N; d++) {", ['t_list']),
 # STALE (code moved or rewritten, to be rewritten on the new code): ('list_one_separator', C, "for (int s = 0; s < NSEP && LIST_DONE < LIST_N; s++) { w->first_cell", "for (int s = 0; s < 1 && LIST_DONE < LIST_N; s++) { w->first_cell", ['t_list']),
 # STALE (code moved or rewritten, to be rewritten on the new code): ('list_without_tails', C, "for (int ti = 0; ti < NTRAIL && LIST_DONE < LIST_N; ti++) {      /* the base as it is", "for (int ti = 0; ti < 1 && LIST_DONE < LIST_N; ti++) {      /* the base as it is", ['t_list']),
 # STALE (code moved or rewritten, to be rewritten on the new code): ('list_without_window', C, "if (olen > 0 && !win_reject_str(out, olen)) list_test(w, out, olen);", "if (olen > 0) list_test(w, out, olen);", ['t_list']),
 # STALE (code moved or rewritten, to be rewritten on the new code): ('list_single_piece_always', C, "if (cur->n < 2 && !w->first_cell) return;                     /* like join_and_test", "if (0) return;                     /* like join_and_test", ['t_list']),
 # STALE (code moved or rewritten, to be rewritten on the new code): ('list_first_cell_always', C, "{ w->first_cell = (d == 0 && s == 0); acc->n = 0; list_walk(", "{ w->first_cell = 1; acc->n = 0; list_walk(", ['t_list']),
 # STALE (code moved or rewritten, to be rewritten on the new code): ('list_floating_not_at_the_end', C, "for (int pos = 0; pos <= cur->n && LIST_DONE < LIST_N; pos++) {", "for (int pos = 0; pos < cur->n && LIST_DONE < LIST_N; pos++) {", ['t_list']),
 # STALE (code moved or rewritten, to be rewritten on the new code): ('list_required_floating_skipped', C, "if (!REQUIRED[si]) list_place(w, cur, jo + 1, sep, seplen);", "list_place(w, cur, jo + 1, sep, seplen);", ['t_list']),
 # ---- L52: the rules of replace indexed by their first byte, leet a table of replace (mosaic_header.h: hc_rlist; mosaic_onefn.h: replace_match; mosaic_expand.h: rep_each)
 ('l52_one_rule_per_first_byte', 'mosaic_header.h', "L->nxt[k] = *h; *h = k + 1;", "L->nxt[k] = 0; *h = k + 1;", ['t_syntax', 't_functions_random']),
 ('l52_equal_left_sides_the_first', 'mosaic_onefn.h', "if (l > bl && i + l <= n && !memcmp(s + i, L->from[r], (size_t)l))", "if (l >= bl && i + l <= n && !memcmp(s + i, L->from[r], (size_t)l))", ['t_syntax']),
 ('l52_leet_without_capital_t', 'mosaic_header.h', '"t", "7", "T", "7" };', '"t", "7", "T", "T" };', ['t_syntax'] + STD),
 ('l52_one_byte_copied_wrong', 'mosaic_expand.h', "if (tl == 1) W->out[m] = W->L->to[r][0];", "if (tl == 1) W->out[m] = W->s[i];", ['t_syntax'] + STD),
 # ---- L60: in a pair NAME(x) is the column NAME, also called like a function; E24-c: a mean of 1 measured on a sample is an estimate
 ('l60_the_function_wins_in_a_pair', 'mosaic_bind.h', "bd_nkids(n) == 1 && n->kid->kind == AK_NAME; i++)", "bd_nkids(n) == 1 && n->kid->kind == AK_NAME && !(LX_WORDTAB[kw].flags & LW_AGG); i++)", ['t_syntax']),
 # D10-e: the message of a number option says the highest value too, in its shortest form (mosaic_countf.h: mosaic_read_number)
 ('d10e_the_highest_value_rounded', 'mosaic_countf.h', "while (strtold(h, NULL) != hi && p < 21);", "while (0);", ['t_count_filters']),
 ('d10e_the_exponent_with_its_sign', 'mosaic_countf.h', "if (t) snprintf(t, sizeof h", "if (0) snprintf(t, sizeof h", ['t_count_filters']),
 ('e24c_a_mean_of_one_exact', 'mosaic_stream.h', "if (S->vest || (S->gen == SRC_PICKS", "if ((S->vest && S->varmean != 1.0L) || (S->gen == SRC_PICKS", ['t_count_filters']),
 # RV-a: the estimate of --count with functions of the candidate: the variants that passed per candidate, not per variant
 ('rva_the_share_of_the_variants', 'mosaic_countf.h', "(double)(run.pass + run.skip) - (double)run.run.k->vgain;", "(double)(run.pass + run.skip);", ['t_count_filters']),
]
ARGS = {'t_list': ['1', '80'], 't_partitions': ['3', '60', 'quick']}
import mutlib
mutlib.run([(n, f, o, nw, su, {'PART_TIMEOUT': '30'}) for (n, f, o, nw, su) in MUT], ARGS, sys.argv[1:])
