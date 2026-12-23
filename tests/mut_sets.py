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
 ('step_without_partition', 'mosaic_pipeline.h', 'if (s->npops) exp_pass_part(sx, c, s); else if', 'if (s->npops) ; else if', STD + ['t_partitions']),
 # ---- [@rules] clauses: they are concatenated after the title, in the order of the file
 # STALE (code moved or rewritten, to be rewritten on the new code): ('clauses_in_reverse_order', SP, "for (int c = 0; c < P->ncl; c++) if ((mask[c >> 6] >> (c & 63)) & 1) {", "for (int c = P->ncl - 1; c >= 0; c--) if ((mask[c >> 6] >> (c & 63)) & 1) {", STD),
 # STALE (code moved or rewritten, to be rewritten on the new code): ('clauses_first_step_only', SP, "for (const Step *s = &P->prof[c]; s; s = s->next) if (!stg_blank(s)) {", "for (const Step *s = &P->prof[c]; s; s = NULL) if (!stg_blank(s)) {", STD),
 # STALE (code moved or rewritten, to be rewritten on the new code): ('title_first_step_only', SP, "for (const Step *s = &P->base; s; s = s->next) if (s == &P->base || !stg_blank(s)) {", "for (const Step *s = &P->base; s; s = NULL) if (s == &P->base || !stg_blank(s)) {", STD),
 # ('min_clause_the_smallest' removed: min/max of length per set and per clause ('min K', 'max K') no longer exist in 4.0 (where(len ...) and [@length]): the code was removed)
 # ('max_clause_the_largest' removed: like the previous one)
 # ('max_clause_ignored_with_empty_title' removed: like the previous one)
 # STALE (code moved or rewritten, to be rewritten on the new code): ('clause_discard_lost', SP, "dr |= P->drop[c];", "", STD),
 # ---- G3: the lines of a block (mosaic_reader.h: body_line): a where line under a list is a condition, a step at the end of the header (L47)
 # ('where_line_into_a_function' removed: the where line holds after the functions (L47): joined to the last step or in a step of its own it gives the same strings, only the plan differs)
 ('where_in_the_step_before', 'mosaic_header.h', 'o->pf == 2 ? hc_cur(o) : hc_fn(o)', 'hc_cur(o)', ['t_syntax'] + STD),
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
 ('n_of_a_cross_ignored', 'mosaic_composite.h', 'comb_nok(sx, (const XN *)cs->wn, g->npc) ?', '1 ?', ['t_syntax']),
 ('n_range_only_the_pieces_so_far', 'mosaic_compose.h', "int lo = n, hi = n + MBK - t + NFLOATING - jo;", "int lo = n, hi = n;", ['t_syntax', 't_count_filters']),
 ('count_the_empty_candidate_lost', 'mosaic_count.h', "multi + one + empty) * (long double)NTAILS;", "multi + one) * (long double)NTAILS;", ['t_syntax', 't_list'] + STD),
 # ---- the signature of a sets file: the written order is part of it
 # ---- H5-u: every function adds its results to the element, only puts them in its place (mosaic_functions.h: fx_pre)
 ('only_ignored', C, "    if (!x->only || s->npops) return;", "    return;", ['t_syntax', 't_functions_random'] + STD),
 ('every_function_replaces', C, "    if (!x->only || s->npops) return;", "    if (s->npops) return;", ['t_syntax', 't_functions_random'] + STD),
 ('only_loses_the_element_as_it_is', 'mosaic_functions.h', 'c->tn0 = c->n; c->track = 1;', 'c->tn0 = c->n;', ['t_lenargs'] + STD),
 ('only_swaps_lose_zero_swaps', 'mosaic_functions.h', '        for (int k = 0; k < snap && c->track; k++) exp_add(c, c->v[k]);\n', '', ['t_functions_random', 't_syntax'] + STD),
 # ---- the signatures of a file (mosaic_sig.h) and the grammar (mosaic_ast.h)
 ('signature_without_the_text', 'mosaic_sig.h', 't = t->next) SGS(t->src);', 't = t->next) (void)0;', ['t_canon']),
 ('signature_without_the_renders', 'mosaic_sig.h', 'SGS(sx->rnd[r].name); SG(0x102u);', '', ['t_canon']),
 ('grammar_minus_from_the_right', 'mosaic_ast.h', 'prec == PR_TEST ? PR_ADD : prec + 1); if (!r)', 'prec == PR_TEST ? PR_ADD : prec); if (!r)', ['t_expr']),
 ('grammar_and_as_or', 'mosaic_ast.h', '{ *prec = PR_AND; return AO_AND; }', '{ *prec = PR_OR; return AO_AND; }', ['t_expr']),
 ('grammar_power_as_a_product', 'mosaic_ast.h', '*prec = PR_POW; return AO_POW;', '*prec = PR_MUL; return AO_POW;', ['t_expr']),
 ('grammar_minus_on_a_sum', 'mosaic_ast.h', 'AstNode *a = ap_prefix(P, PR_UNARY); return a ? ap_one(P, AK_NEG', 'AstNode *a = ap_expr(P, PR_ADD); return a ? ap_one(P, AK_NEG', ['t_expr']),
 ('grammar_not_on_an_and', 'mosaic_ast.h', 'AstNode *a = ap_expr(P, PR_NOT); return a', 'AstNode *a = ap_expr(P, PR_AND); return a', ['t_expr']),
 # L47-b: the where lines of a cross hold after its functions; their conjuncts on the columns are still checked on the pieces (mosaic_combread.h: comb_clauses, comb_apart)
 ('l47b_columns_after_the_functions_lost', 'mosaic_combread.h', 'if (!on && (b & 6)) w->wcol = 1;', '', ['t_syntax']),
 # L47-c: a where(...) after a function of the header names the columns as the where lines do (comb_apart), in a cross and in the candidate (filt_chain)
 ('l47c_where_after_a_function_without_columns', 'mosaic_combread.h', 'if (comb_apart(sx, &STEPS[i], i, cs, cs->wstep)) return -2;', '', ['t_syntax']),
 ('l47c_where_of_the_candidate_without_columns', 'mosaic_reader.h', " || (j == sx->cfn - 1 && filt_chain(sx))", "", ['t_syntax']),
 ('l47c_text_of_the_where_lost', 'mosaic_combread.h', 'w->wx = rest; if (!rest) {', 'w->wx = rest; if (1) {', ['t_syntax']),
 ('l47c_columns_of_the_candidate_lost', 'mosaic_combread.h', 'st->wx = xn_and((XN *)st->wx, h); comb_nsplit(', 'comb_nsplit(', ['t_syntax']),
 # E32: the sets that the functions of the candidate name get their elements when the candidate is built (mosaic_build.h: filt_bind)
 ('e32_functions_of_the_candidate_without_their_sets', 'mosaic_build.h', "    if (sx->cfn) fx_resolve_change(sx, sx->cfn - 1);\n", "", ['t_syntax']),
 # E33: --set (only_set) on a component of the candidate written as a cross is that set without the functions of the candidate; --set with its name, the candidates
 ('e33_the_set_alone_ignored', 'mosaic_reader.h', 'if (sx->only_set) {   ', 'if (0) {   ', ['t_stringmosaic']),
 # E34: the hidden set of the functions of the candidate is named as the candidate (mosaic_sets.h: set_lbl); V3: how= names a set in parentheses as the summary (mosaic_compose.h)
 ('e34_the_functions_of_the_candidate_by_their_text', 'mosaic_sets.h', "if (i < 0 || i == sx->cfn - 1) return", "if (i < 0) return", ['t_syntax']),
 ('v3_how_with_the_internal_name', 'mosaic_compose.h', "return si < 0 ? \"?\" : set_lbl(sx, o >= 0 ? o : si);", "return si < 0 ? \"?\" : SETNAME[o >= 0 ? o : si];", ['t_api']),
 ('e33_the_set_alone_stays_off', 'mosaic_reader.h', '        USER_OFF[c] = 0;\n', '', ['t_stringmosaic']),
 # ---- L44: the candidate written as a cross, lowered to the plan of the candidate (mosaic_reader.h: lw_lower; mosaic_sig.h)
 ('candidate_optional_component_required', C, 'REQUIRED[j] = r < it->lo;', 'REQUIRED[j] = 1;', ['t_syntax'] + STD),
 ('candidate_tail_ignored', C, 'for (int i = 0; cs && i < cs->nsl + cs->ntl && !rc; i++) {', 'for (int i = 0; cs && i < cs->nsl && !rc; i++) {', ['t_syntax']),
 # L44-g: the functions written after the cross of the candidate (mosaic_compose.h: cm_final); L44 3b: tail and directions both under a cross that is not the candidate
 # (mosaic_composite.h: comb_rec, comb_shape); the columns of the candidate are its components (mosaic_combread.h: filt_colspec)
 ('candidate_functions_ignored', C, 'if (__builtin_expect(k->sx->cfn != 0, 0)) cm_variants(k, s);', 'if (0) cm_variants(k, s);', ['t_syntax', 't_examples']),
 ('nested_tail_not_written', 'mosaic_composite.h', 'g->tail ? g->tail : ""; size_t', '""; size_t', ['t_syntax']),
 ('nested_directions_both_one_order', C, '(long double)(cs->dir == 2 && g->npc - g->nf > 1 ? 2 : 1)', '(long double)1', ['t_syntax']),
 ('candidate_columns_every_set', 'mosaic_combread.h', "if (t && t[0] != '<') cs->it[2 + sx->lw_ord[q]].tok = xstrdup(t);", "if (t && t[0] != '<') cs->it[2 + sx->lw_ord[q]].tok = xstrdup(t); for (int i = 0; i < NSETS; i++) if (!cs->it[2 + i].tok && SETNAME[i][0] != '<') cs->it[2 + i].tok = xstrdup(SETNAME[i]);", ['t_syntax', 't_filters_pieces']),
 ('unit_prefix_first_slot_first', C, 'for (int t = pk - 1; MBK && t >= 0; t--) { int radix', 'for (int t = 0; MBK && t < pk; t++) { int radix', ['t_examples', 't_alt_stream']),   # L44-i: the last set varies first
 ('candidate_repeated_component_not_copied', C, 'cp[k] = j < 0 || cs->it[k].hi > 1 ||', 'cp[k] = j < 0 ||', ['t_syntax'] + STD),
 # L44 4b: the conditions of a cross and of the candidate split by column with one rule
 # (mosaic_combread.h: comb_split): a conjunct on two columns is checked on the concatenation, one on a column and on the whole text where the pieces are not at hand is an error
 ('candidate_empty_list_lost', C, "if (it->inl) { c->inl = (char **)xmalloc", "if (c->ninl) { c->inl = (char **)xmalloc", ['t_syntax']),
 ('candidate_empty_piece_without_warning', C, "(SETNAME[i][0] == '<' && !cand)) return;", "SETNAME[i][0] == '<') return;", ['t_syntax']),
 ('columns_two_on_the_last_one', 'mosaic_combread.h', 'm == 1 && k < cs->nit', 'm >= 1 && k < cs->nit', ['t_syntax']),
 # ---- L49: a condition of the candidate on a piece and on the whole text is checked on the finished candidate, with its text (mosaic_compose.h: cm_plate)
 ('l49_mixed_checked_early', 'mosaic_compose.h', "f->late = P->cat != NULL || f->whole;", "f->late = P->cat != NULL;", ['t_filters_pieces', 't_count_filters']),
 ('l49_mixed_without_the_text', 'mosaic_compose.h', 'if ((f->late || !k->early) && !cm_peval(k, f, s, np)) return 0;', 'if ((f->late || !k->early) && !cm_peval(k, f, "", np)) return 0;', ['t_filters_pieces']),
 # L49-b: under a cross that another set uses it is checked on the concatenation, with its text (mosaic_combread.h: comb_pushdown)
 ('l49b_mixed_pushed_onto_its_column', 'mosaic_combread.h', 'else if (!(b & 3) && m == 1', 'else if (m == 1', ['t_syntax']),
 # ---- M3-a: in the where lines of the candidate sep and tail are its separator and its tail (mosaic_bind.h: bd_column; mosaic_compose.h: cm_tails)
 ('m3a_sep_and_tail_swapped', 'mosaic_bind.h', 'return cs->colsep - 1 + (kw == LXK_TAIL);', 'return cs->colsep - 1 + (kw == LXK_SEP);', ['t_filters_pieces']),
 ('m3a_words_not_the_words', 'mosaic_bind.h', 'if (cs->colsep && (kw == LXK_SEP || kw == LXK_TAIL))', 'if (0)', ['t_filters_pieces']),
 ('m3a_one_piece_with_a_separator', 'mosaic_compose.h', 'k->cv[0] = np > 1 && k->ex_sep >= 0 &&', 'k->cv[0] = k->ex_sep >= 0 &&', ['t_filters_pieces']),
 ('m3a_tail_of_the_first', 'mosaic_compose.h', 'k->cv[1] = TAILS[k->ex_tail];', 'k->cv[1] = TAILS[0];', ['t_filters_pieces']),
 # ---- B4b-6: a function can give the empty text (mosaic_expand.h: exp_add_x), a length computed to 0 is the empty text (mosaic_steps.h: fx_resolve; mosaic_onefn.h: fn_apply)
 ('b4b6_the_empty_text_dropped', 'mosaic_expand.h', "1 = new, 0 = already present. It grows as long as there is memory (if it runs out, a clear error) */\n", "1 = new, 0 = already present. It grows as long as there is memory (if it runs out, a clear error) */\n    if (!s[0]) return 0;\n", ['t_syntax'] + STD),
 ('b4b6_left_of_zero_as_it_is', 'mosaic_onefn.h', 'if (a < 0) a += n;', 'if (a <= 0) a += n;', ['t_lenargs', 't_examples']),
 ('b4b6_left_of_the_empty_text_nothing', 'mosaic_functions.h', 'hi = fn_len(x->mx, L); ', 'hi = L < 1 ? -1 : fn_len(x->mx, L); ', ['t_lenargs', 't_examples', 't_syntax']),
 # D10-b: the number options of the tool and of the program, read by one reader of the module (mosaic_countf.h: mosaic_read_number)
 ('d10b_reader_takes_a_plus', 'mosaic_countf.h', "if ((*d >= '0' && *d <= '9') || (!whole", "if ((*d >= '0' && *d <= '9') || *d == '+' || (!whole", ['t_count_filters']),
 # D10-c: digits, a point and an exponent only, a minus only when the lowest value is below 0
 ('d10c_reader_takes_hex_and_inf', 'mosaic_countf.h', '    if (e && e > d + strspn(d, "0123456789.eE+-")) e = NULL;', '', ['t_count_filters']),
 ('d10c_reader_takes_a_minus_always', 'mosaic_countf.h', "const char *d = v + (*v == '-' && lo < 0);", "const char *d = v + (*v == '-');", ['t_count_filters']),
 ('d10b_mb_without_its_unit', 'mosaic_countf.h', "x *= u == 'k' ? 1.0L / 1024 : u == 'g' ? 1024 : 1;", "x *= 1;", ['t_count_filters']),
 # B6-a: a repeat computed to 0 times is the empty text, in a set (mosaic_steps.h: fx_resolve) and in a chain (mosaic_onefn.h: fn_apply)
 ('b6a_repeat_beyond_the_limit_nothing', 'mosaic_steps.h', 'if (x->mn > FN_MAXREP) x->mn = FN_MAXREP;', '', ['t_lenargs']),
 ('b6a_chain_repeat_of_zero_as_it_is', 'mosaic_onefn.h', 'case MOSAIC_RS_REPEAT: for (long q = 0; q < a; q++)', 'case MOSAIC_RS_REPEAT: if (!a) a = 1; for (long q = 0; q < a; q++)', ['t_api']),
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
 ('comb_repeats_without_max', C, "long r = cs->it[k].hi - cs->it[k].lo + 1;", "long r = cs->it[k].hi - cs->it[k].lo + (cs->it[k].hi == cs->it[k].lo);", ['fuzz_cross']),
 ('comb_repeats_without_zero', C, "for (int c = 0; c < g->cp[k]; c++) {", "for (int c = 0; c < (g->cp[k] ? g->cp[k] : 1); c++) {", ['fuzz_cross']),
 # STALE (code moved or rewritten, to be rewritten on the new code): ('comb_cycle_not_detected', C, 'if (state[j] == 1) { fprintf(stderr, "sets: line %d: \'%s\': \'%s\' contains', 'if (state[j] == 77) { fprintf(stderr, "sets: line %d: \'%s\': \'%s\' contains', STD),
 ('comb_dependencies_ignored', C, "if (CBSTATE[j] == BUILD_TODO && comb_finish(sx, j)) return -2;", "if (0) return -2;", STD),
 ('comb_components_without_functions', C, "        } else expand_warn(sx, j);", "        } else {}", STD),
 ('comb_composite_without_functions', C, "set_lbl(sx, x), what);\n    expand_warn(sx, x);", "set_lbl(sx, x), what);\n", ['t_functions_random']),
 # STALE (code moved or rewritten, to be rewritten on the new code): ('comb_empty_without_warning', C, 'if (NEL[x] == 0 && !REQUIRED[x]) fprintf(stderr, "WARNING: \'%s\' (cross/permute) produced no concatenation', 'if (0) fprintf(stderr, "WARNING: \'%s\' (cross/permute) produced no concatenation', STD),
 ('comb_components_not_off', C, "it->set = j; if (j != i) { OFF[j] = 1; if", "it->set = j; if (j != i) { if", ['t_stringmosaic']),
 ('comb_optional_required', C, "    if (a->kind == AK_OPTQ) { it.lo = 0; a = a->kid; }  ", "    if (a->kind == AK_OPTQ) { it.lo = 1; a = a->kid; }  ", STD),
 # ('comb_inverted_range_ok' removed: name*N and the ranges in the components no longer exist (4.0))
 ('comb_too_many_shapes_ok', C, "if (shapes > 1e6) {", "if (shapes > 1e15) {", ['t_functions_random'] + STD),
 ('comb_too_many_strings_ok', 'mosaic_composite.h', '|| tot > 2e9, forced', '|| tot > 2e15, forced', ['t_functions_random'] + STD),
 # STALE (code moved or rewritten, to be rewritten on the new code): ('comb_estimate_without_separators', C, "            if (g->npc > 1) p *= (double)(cs->nsep + 1);                                        /* one separator per concatenation", "            /* one separator per concatenation", ['t_functions_random'] + STD),
 ('comb_estimate_without_repeats', C, "for (int c = 0; c < g->cp[k]; c++) {", "for (int c = 0; c < (g->cp[k] > 0); c++) {", ['fuzz_cross']),
 # ('comb_ambiguous_name_ok' removed: two sets with the same name are an error: an ambiguous name can no longer exist)
 ('comb_text_as_component_ok', C, 'if (IS_STREAMED(j)) { mosaic_msg(sx, "sets: line %d: \'%s\': \'%s\' %s and cannot be a component\\n"', 'if (0) { mosaic_msg(sx, "sets: line %d: \'%s\': \'%s\' %s and cannot be a component\\n"', STD + ['t_syntax']),
 # ---- L30: several 'file' sets (mosaic_reader.h: check_sets, file_to_list; a file used by another set is read into memory when it is used)
 ('l30_first_slot_streamed', 'mosaic_reader.h', "stream_bytes(sx, i, 0, 0); if (z > best) { best = z; win = i; } }", "stream_bytes(sx, i, 0, 0); if (z >= 0 && win < 0) { best = z; win = i; } }", ['t_alt_stream']),
 ('l30_last_of_the_biggest', 'mosaic_reader.h', "stream_bytes(sx, i, 0, 0); if (z > best) { best = z; win = i; } }", "stream_bytes(sx, i, 0, 0); if (z >= best) { best = z; win = i; } }", ['t_alt_stream']),
 ('l30_others_not_into_memory', 'mosaic_reader.h', "if (i != win && stream_bytes(sx, i, 0, 0) >= 0) stream_bytes(sx, i, 1, 0);", "if (0) stream_bytes(sx, i, 1, 0);", ['t_alt_stream']),
 ('l30a_text_not_first', 'mosaic_reader.h', "if (TEXT_SPEC[s]) return LLONG_MAX / 8;", "if (TEXT_SPEC[s]) return 0;", ['t_alt_stream']),
 ('l30b_floating_streamed', 'mosaic_reader.h', "long long z = ISFLOATING[i] ? -1 : stream_bytes(sx, i, 0, 0);", "long long z = stream_bytes(sx, i, 0, 0);", ['t_alt_stream']),
 ('l30_users_not_seen', 'mosaic_reader.h', "    for (int i = 0; i < NSETS; i++) {\n        if (USER_OFF[i] || int_in(in, nin, i)) continue;", "    for (int i = 0; i < 0; i++) {\n        if (USER_OFF[i] || int_in(in, nin, i)) continue;", ['t_alt_stream']),
 # VP1: a unit cut into pieces of a big slot walks only its piece, and the empty slot comes with the first piece only
 ('vp1_every_piece_from_the_start', 'mosaic_compose.h', "*e0 = (int)c * P->ch[*d]; *e1 =", "*e0 = 0; *e1 =", ['t_list']),
 ('vp1_every_piece_to_the_end', 'mosaic_compose.h', "*e1 = *e0 + P->ch[*d] < n ? *e0 + P->ch[*d] : n;", "*e1 = n;", ['t_list']),
 ('vp1_check_counts_the_whole_slot', 'mosaic_compose.h', "lo = t == k->rt ? k->r0 : 0, hi = t == k->rt ? k->r1 : NEL[si],", "lo = 0, hi = NEL[si],", ['t_count_filters', 't_api']),
 ('left_out_without_the_empty_text', 'mosaic_compose.h', "few = n + np == 0 ? allopt + one_floating", "few = n + np == 0 ? one_floating", ['t_count_filters', 't_api']),
 # EF11: the units of a candidate with no backbone (mosaic_compose.h: cm_placed, cm_unit, mosaic_compose_unit), their pieces in the walk and in what a check leaves out
 ('units_floating_position_lost', 'mosaic_compose.h', 'at = e % (n + 1); e /= n + 1;', 'at = 0; e /= n + 1;', ['t_list']),
 ('units_floating_absent_lost', 'mosaic_compose.h', 'int si = FLOATING[j]; return (REQUIRED[si] ? 0 :', 'int si = FLOATING[j]; return (1 ? 0 :', ['t_list']),
 ('units_floating_piece_ignored', 'mosaic_compose.h', 'cut = k->rt == MBK + jo, e0 = cut ? k->r0 : 0', 'cut = k->rt == MBK + jo, e0 = 0', ['t_list']),
 ('units_floating_piece_left_out_whole', 'mosaic_compose.h', 'if (cut) all = ', 'if (0) all = ', ['t_api']),
 ('units_floating_never_cut', 'mosaic_compose.h', 'm = MBK ? MBK : NFLOATING;', 'm = MBK;', ['t_api']),
 ('floating_walk_never_stops', 'mosaic_compose.h', 'for (int e = e0; e < e1 && !STOP && !k->stop; e++) {\n        const char *el', 'for (int e = e0; e < e1; e++) {\n        const char *el', ['t_api']),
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
 ('l30_component_not_read', 'mosaic_composite.h', "        if (file_use(sx, j)) return -2;\n", "", ['t_alt_stream']),
 ('l30_list_of_values_not_read', 'mosaic_build.h', "    if (j != owner && file_use(sx, j)) return -2;\n", "", ['t_alt_stream', 't_pickset']),
 ('l30_no_memory_limit', 'mosaic_reader.h', "if (room && by > room) { char b[32];", "if (0) { char b[32];", ['t_alt_stream']),
 ('l30_memory_not_counted', 'mosaic_reader.h', "RAM_USED += by; free(SPATH[j]);", "free(SPATH[j]);", ['t_alt_stream']),
 ('l30_lines_twice_not_copies', 'mosaic_reader.h', "ExpCtx *t = set_table(); skip_bom(f);", "ExpCtx *t = set_table(); t->count = 0; skip_bom(f);", ['t_pickset']),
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
 ('rva_the_share_of_the_variants', 'mosaic_countf.h', "(double)(run.pass + run.skip) - (double)run.k->vgain;", "(double)(run.pass + run.skip);", ['t_count_filters']),
 # the streamed pieces walked CM_LINES at a time (mosaic_compose.h: cm_piece, cm_prune_cell, cm_pruned)
 ('lines_the_last_block_lost', 'mosaic_compose.h', "if (!k->stop) cm_flush(k); k->sn = 0; k->sbn = 0; }", "k->sn = 0; k->sbn = 0; }", ['t_list_stream']),
 ('lines_the_buffer_not_checked', 'mosaic_compose.h', "if (k->sn == CM_LINES || k->sbn + l > k->sbcap) {", "if (k->sn == CM_LINES) {", ['t_list_stream']),
 ('lines_the_empty_slot_with_the_lines', 'mosaic_compose.h', "int none = str ? !k->sn : ", "int none = str ? !REQUIRED[si] : ", ['t_list_stream']),
 ('lines_bounds_of_the_first_only', 'mosaic_compose.h', "if (v < lo[q]) lo[q] = v; if (v > hi[q]) hi[q] = v; }\n    }\n    comb_prune_arr", "if (!e) lo[q] = hi[q] = v; }\n    }\n    comb_prune_arr", ['t_list_stream', 't_filters_pieces']),
 ('lines_left_out_as_one', 'mosaic_compose.h', "continue; sz = k->sn; req = 1; }", "continue; sz = 1; req = 1; }", ['t_list_stream']),
 ('lines_measures_of_the_first', 'mosaic_compose.h', "(str ? k->smv[e * WB_MAX + q] :", "(str ? k->smv[q] :", ['t_list_stream', 't_filters_pieces']),
 # ---- the conditions on the pieces are checked early also when the candidate has functions (mosaic_compose.h: mosaic_composer_new)
 ('pieces_late_with_functions', 'mosaic_compose.h', "k->early = !(flags & MOSAIC_C_LATEPIECES) && !sx->cplan.cat;", "k->early = !(flags & MOSAIC_C_LATEPIECES) && !sx->cplan.cat && !sx->cfn;", ['t_filters_pieces']),
 # ---- a union with a file whose parts another set uses too is built in memory (mosaic_reader.h: stream_bytes)
 ('union_with_a_shared_part_streamed', 'mosaic_reader.h', "if (j >= 0 && set_user(sx, j, &s, 1)) return -1;", "if (0) return -1;", ['t_alt_stream']),
 # ---- the warnings of the empty sets (mosaic_pickset.h: sep_take; mosaic_build.h: empty_warn)
 ('sep_at_empty_warned', 'mosaic_pickset.h', "f[1] &= !*n && !s->cond.n;", "f[1] &= !*n;", ['t_syntax']),
 ('empty_component_as_the_set', 'mosaic_build.h', 'cand && sx->nlw > 1 ? "a component of" : "set"', '"set"', ['t_syntax']),
 # ---- matches as a table (mosaic_regex.h: rx_table, rx_search)
 ('table_the_end_ignored', 'mosaic_regex.h', "if (!q || !*c) return !q || g->fin[q];", "if (!q || !*c) return !q;", ['t_regex']),
 ('table_the_start_ignored', 'mosaic_regex.h', "unsigned q = g->q0;", "unsigned q = 1;", ['t_regex']),
 ('table_no_new_start', 'mosaic_regex.h', "            rx_add(g, l, &nl, mark, gen, 0, 0, -1, stk);\n", "", ['t_regex']),
 ('table_of_too_many_states_used', 'mosaic_regex.h', "if (ns == RX_STATES) { free(g->tab); g->tab = NULL; }", "", ['t_regex']),
 # ---- the escapes of a pattern are those of a text (mosaic_regex.h: rx_escape_char)
 ('pattern_wrong_escape_read', 'mosaic_regex.h', 'rx_fail(q, m); return 0; }', 'q->p++; return q->p[-1]; }', ['t_regex']),
 ('pattern_sign_by_its_first_byte', 'mosaic_regex.h', "sign = k && o[0] == (char)*q->p;", "sign = 0;", ['t_regex']),
 # ---- the texts of case (mosaic_bind.h: bd_casetext)
 ('case_text_in_any_case', 'mosaic_bind.h', 'if (!strcmp(sx->lab[i], w)) return', 'if (name_eq(sx->lab[i], w)) return', ['t_pickset']),
 ('case_text_never_a_number', 'mosaic_bind.h', 'long long v = pe_num(w); if (v != LLONG_MIN) return v;', '', ['t_pickset']),
 ('case_text_with_an_order', 'mosaic_bind.h', 'if (op != OP_EQ && op != OP_NE) return bd_fail(B, opos, "the texts', 'if (0) return bd_fail(B, opos, "the texts', ['t_pickset', 't_bind']),
 # ---- pieces is a reserved word, and a component may have the name of a position
 ('pieces_a_component_wins', 'mosaic_bind.h', "B->lvl == LVL_PIECE || (LX_WORDTAB[kw].flags & LW_RES)) return -1;", "B->lvl == LVL_PIECE) return -1;", ['t_syntax']),
 ('pieces_in_capitals_a_name', 'mosaic_bind.h', "if (!up || (LX_WORDTAB[k].flags & LW_RES)) return k;", "if (!up) return k;", ['t_syntax']),
 ('position_as_a_key', 'mosaic_bind.h', "at = bd_ctxvar(kw) >= 0 || sp >= 0 ? -1 : pe_find_attr(B->D, w);", "at = pe_find_attr(B->D, w);", ['t_syntax']),
 ('brackets_in_a_pair_a_word', 'mosaic_bind.h', "n->kind == AK_QNAME || n->kind == AK_QCALL ? 0 : bd_kw", "n->kind == AK_QNAME ? 0 : bd_kw", ['t_syntax']),
 # ---- pad and interleave with a set, one string for each of its elements (mosaic_build.h: fx_set, mosaic_functions.h: fx_apply)
 ('pad_set_the_first_only', 'mosaic_functions.h', "for (int e = 0; e < NEL[j]; e++) { f.text", "for (int e = 0; e < 1; e++) { f.text", ['t_syntax']),
 ('pad_set_of_any_length', 'mosaic_build.h', "e < NEL[j] && op != MOSAIC_RS_INTERLEAVE; e++", "e < NEL[j] && !op; e++", ['t_syntax']),
 ('interleave_set_of_characters', 'mosaic_build.h', "e < NEL[j] && op != MOSAIC_RS_INTERLEAVE; e++", "e < NEL[j]; e++", ['t_syntax']),
 ('case_text_summed', 'mosaic_bind.h', 'else if (a->bf & BF_CASETEXT) rc', 'else if (0) rc', ['t_pickset', 't_bind']),
 # ---- the tasks of a device (mosaic_device.h: dv_walk, dv_slot; mosaic_device.cl: mosaic_dev_build)
 ('task_run_from_the_first_element', 'mosaic_device.h', "w->ids[np] = id + (uint32_t)e0; w->run = np;", "w->ids[np] = id; w->run = np;", ['t_api']),
 ('task_run_kept_on_an_empty_slot', 'mosaic_device.h', "if (t == w->big) { w->run = 0; w->m = 1; }", "", ['t_api']),
 ('task_never_run', 'mosaic_device.h', "if (e1 - e0 > most)", "if (e1 - e0 > most && t < 0)", ['t_api']),
 ('task_part_from_the_start', 'mosaic_device.h', "*id = id0 + a; stop", "*id = id0; stop", ['t_api']),
 # ---- what has no list of elements, and what runs outside a context
 ('union_in_parts_with_a_list', 'mosaic_build.h', "STREAMSET = g; SET[g] = NULL; NEL[g] = 1;", "STREAMSET = g; NEL[g] = 1;", ['t_stringmosaic']),
 ('print_text_from_a_context', 'mosaic_api.h', "(char *)mem_host(4 * n);", "(char *)malloc(4 * n);", ['t_api']),
 ('trace_piece_by_piece_always', 'mosaic_compose.h', "(k->st->exp && k->st->exp->tr_in)) { mosaic_compose_piece", "sx->trace) { mosaic_compose_piece", ['t_api']),
 ('plan_of_any_file', 'mosaic_plan.h', "return h ? h : 1;\n}", "return 1;\n}", ['t_api']),
 ('plan_of_the_bytes', 'mosaic_plan.h', "if (t->root->kind == AK_FILE && t->src) h = sg_hash(h, t->src, strlen(t->src));", "if (t->root->kind == AK_FILE) h = sg_hash(h, sx->sets_text ? sx->sets_text : \"\", strlen(sx->sets_text ? sx->sets_text : \"\"));", ['t_api']),
]
ARGS = {'t_list': ['1', '80'], 't_partitions': ['3', '60', 'quick']}
import mutlib
mutlib.run([(n, f, o, nw, su, {'PART_TIMEOUT': '30'}) for (n, f, o, nw, su) in MUT], ARGS, sys.argv[1:])
