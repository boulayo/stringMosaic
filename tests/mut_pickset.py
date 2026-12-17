#!/usr/bin/env python3
# Usage: python3 tests/mut_pickset.py [number_of_cases] [mutation_name ...]
# "Test of the tests" for the SQL-like picks (pick N from POOL, the pool as a set, copies, where / sep / sep at / ascending, cross pools and 'per', the look-ahead of the counts, the error of the estimate): deliberately breaks, one at a time, the delicate
# points in a COPY of the module, rebuilds the tool and runs tests/t_pickset.py (the random cases against a Python model) and, for the estimate, tests/t_estimate.py: every mutation must be detected (at least one FAIL).
# The look-ahead of the counts only makes the search shorter: a mutation that WEAKENS it (it prunes less) changes no list, only the quality of the estimate, and is found by t_estimate.py.
import sys
NC = sys.argv[1] if len(sys.argv) > 1 else '120'
C = None                                      # any file of the module (the text is looked for in all of them)
MUT = [
 # ---- the pool as a set: copies
 ('dup_not_recorded', C, "if (!strcmp(SET[i][x->t[h] - 1], s)) { sx->si_dup = x->t[h]; if (own) free((char *)s); return 0; }", "if (!strcmp(SET[i][x->t[h] - 1], s)) { if (own) free((char *)s); return 0; }"),
 ('dup_not_counted', C, "if (COPIES[i][k] < 1000000) COPIES[i][k]++;", "if (COPIES[i][k] < 0) COPIES[i][k]++;"),
 # ('dup_line_forgotten' removed: the element lines are gone (L57), the elements of a list in braces are dup_header_forgotten)
 ('dup_header_forgotten', C, "if (!si_add(sx, &ix, cur, H->inl[k], 1)) set_dup(sx, cur);", "si_add(sx, &ix, cur, H->inl[k], 1);"),
 ('copies_written_once', C, "rc = pe_pool_item(sx, D, SET[pj][e], 1 + (COPIES[pj] && e < NCOPIES[pj] ? COPIES[pj][e] : 0), HEADER_LINE[pj]);", "rc = pe_pool_item(sx, D, SET[pj][e], 1, HEADER_LINE[pj]);"),
 ('copies_not_merged', C, "else { c += D->emul[t]; free(D->ext[e].name); }", "else { free(D->ext[e].name); }"),
 ('copies_not_in_the_type', C, "D->emul[t] = (unsigned char)(c > 127 ? 127 : c);", "D->emul[t] = 1;"),
 # ('copies_of_the_pool_lost' removed: the copies of a whole pool were always 1 and are gone from the code)
 ('union_item_of_the_cross_not_a_copy', C, "int t = pkh_get(&h, D->ext[e].name), c = D->ext[e].mul;", "int t = pkh_get(&h, D->ext[e].name), c = D->ext[e].mul; if (t >= 0 && D->av[t][0] >= 0) t = -1;"),
 ('capacity_one_each', C, "if (ts_has(&D->all, t)) cap += D->emul[t];", "if (ts_has(&D->all, t)) cap += 1;"),
 ('limit_not_per_type', C, "P->emul = (!E->repl && D->hasmul) ? D->emul : NULL;", "P->emul = NULL;"),
 ('saturation_one_each', C, "if (inU[t] && ag->tf[t]) mass += pe_ecop(P, t);", "if (inU[t] && ag->tf[t]) mass += P->ecop;"),
 # ('different_attributes_ignored' removed: an item written one by one has no attributes, so two copies cannot differ: the check is gone from the code)
 ('cross_same_name_accepted', C, "if (pkh_get(&h, D->name0[t]) >= 0) { char dup[64];", "if (0) { char dup[64];"),
 # ---- the header: list in braces, multiple lines, the phrase
 ('header_list_one_line', C, "if (d <= 0 || !(t = lx_src_line(s))) return;", "if (d <= 0 || !clause || !(t = lx_src_line(s))) return;"),
 ('header_list_comment_kept', C, "const char *a = t, *c = lx_comment(t);", "const char *a = t, *c = first ? lx_comment(t) : t + strlen(t);"),
 ('phrase_replacement_ignored', C, "o->pk_repl = (P->fl & AF_REPL) != 0;", "o->pk_repl = 0;"),
 ('phrase_with_without_replacement', C, "        ap_next(P); n->fl |= AF_REPL;", "        ap_next(P);"),
 ('line_goes_on_never', C, "if (d <= 0 || !(t = lx_src_line(s))) return;", "return;"),
 # ('line_goes_on_with_backslash' removed: the internal text of the picks no longer exists; the line numbers are passed to the engine)
 ('clause_line_number', C, "AST_PICKWHERE, p, l0, NULL)).t) return -2;", "AST_PICKWHERE, p, S->lineno, NULL)).t) return -2;"),   # G8: the line of a where line of a pick is the one its tree is read with
 # ---- the translation
 ('pool_is_a_candidate', C, "rc = pk_pool(sx, pj, fresh, D, &at, &nat, k->line); OFF[pj] = 1;", "rc = pk_pool(sx, pj, fresh, D, &at, &nat, k->line); OFF[pj] = 0;"),
 ('cross_attributes_in_order', C, "for (int a = nat - 1; a >= 0; a--) if (pe_pool_attr(sx, D, at[a].name, at[a].val, at[a].nv, line)) return -2;", "for (int a = 0; a < nat; a++) if (pe_pool_attr(sx, D, at[a].name, at[a].val, at[a].nv, line)) return -2;"),
 ('cross_fixed_text_lost', C, "pk_puts(tpl, lit); continue;", "continue;"),
 ('where_not_joined', C, "return nr && pe_pick_rule(sx, E, all, B->t->line) ? -2 : 0;", "return 0;"),
 ('per_values_or', C, "all = all ? pe_bin(sx, X_AND, T_B, all, one) : one;", "all = all ? pe_bin(sx, X_OR, T_B, all, one) : one;"),
 ('per_count_unrestricted', C, "ag->flt = bd_restrict(B, c->narg ? bd_lower(B, c->arg[0]) : NULL);", "ag->flt = c->narg ? bd_lower(B, c->arg[0]) : NULL;"),
 ('per_sum_unrestricted', C, "if (f->kw == LXK_SUM) ag->flt = bd_restrict(B, ag->flt);", ""),
 # ('per_value_quoted_never' removed: the value of 'per' is no longer written as a text and read again (the reader of the conditions restricts by the index of the value))
 ('where_and_not_split', C, "if (n->kind == AK_BIN && n->op == AO_AND && !(n->fl & AF_PAREN)) { n0 = bd_conj(", "if (0) { n0 = bd_conj("),
 ('where_text_not_checked_at_the_leaf', C, "if (E->tset >= 0 && !sx->pe_notext && !pk_text_ok(sx, E->tset, buf)) continue;", ""),
 # ('where_of_the_union_not_on_a_nested_union' removed: the where lines under a union are a step of its functions (L47), applied to the objects of a nested union too: the code is gone)
 ('count_distinct_of_the_position', C, "else if (v->bf & (BF_POS | BF_N)) rc = bd_fail(", "else if (0) rc = bd_fail("),
 ('sep_simple_lost', C, "pe_pick_seps(E, v, n, u->n != NULL);", "if (u->n) pe_pick_seps(E, v, n, 1);"),
 ('sep_list_only_the_first', C, "if (!(E->seen & seen)) { for (int k = 0; k < *nd; k++) free((*dst)[k]); *nd = 0; E->seen |= seen; }", "{ for (int k = 0; k < *nd; k++) free((*dst)[k]); *nd = 0; E->seen |= seen; }"),
 # ('sep_at_set_is_not_pos' removed: after 'at' a set alone is no longer a condition (G5), the fingerprint is the condition as written)
 ('sep_at_different_texts', C, "    else if (!same) { hc_items_free(*v, *n);", "    else if (0) { hc_items_free(*v, *n);"),
 # ---- S15: the layouts of the 'sep ... at' lines, the same rule under a cross (mosaic_pickplan.h: sep_layouts; under a cross: tests/mut_sets.py)
 ('layouts_line_that_cuts_nowhere_kept', C, "        if (!mk) continue;\n        int dup = 0;", "        int dup = 0;"),
 ('order_desc_swapped', C, "int asc = f->kw == LXK_ASCENDING, strict", "int asc = f->kw != LXK_ASCENDING, strict"),          # H2: the order of the objects is where ascending / descending (order by is gone)
 ('order_segments_lost', C, "if (kw == LXK_SEGMENT) { k->bk = BK_SKIP; c->opts |= BO_SEGMENT; continue; }", "if (kw == LXK_SEGMENT) { k->bk = BK_SKIP; continue; }"),
 ('order_idx_is_not_a_key', C, "if (bd_ctxvar(kw) == CV_IDX) { k->bk = BK_CTX; k->bt = T_N; k->bv = CV_IDX; }", "if (0) { k->bk = BK_CTX; k->bt = T_N; k->bv = CV_IDX; }"),
 ('replacement_flag', C, "E->pool = pool; E->repl = repl;", "E->pool = pool; E->repl = 0;"),
 ('pool_in_written_order', C, "if (fresh) for (int e = 0; e < NEL[pj] && !rc; e++) rc = pe_pool_item(sx, D, SET[pj][e],", "if (fresh) for (int e = NEL[pj] - 1; e >= 0 && !rc; e--) rc = pe_pool_item(sx, D, SET[pj][e],"),
 # ('quote_backslash' removed: the text of pk_quote is no longer read again (the separators of the sep lines were quoted and read back; they are read from the tree since R4c):
 #  it is only in the fingerprint of a rule with 'per', where a backslash not escaped gives another fingerprint, the same at every run: no list and no resume changes)
 # ('pool_section_line' removed: the internal text of the picks no longer exists; the line numbers are passed to the engine)
 # ('marker_ignored' removed: the internal text of the picks no longer exists; the line numbers are passed to the engine)
 # ---- the look-ahead of the counts (the estimate)
 ('lookahead_need_not_summed', C, "need += nj;\n            if (need > room) return V_F;", "if (nj > need) need = nj;\n            if (need > room) return V_F;"),
 ('lookahead_not_ordered', C, "if (P->jrank && nj > 0) {", "if (0) {"),
 ('lookahead_disjoint_ignored', C, "for (int j = 0; j < P->njc && disjoint; j++) for (int t = 0; t < D->nt; t++) if (ag->tf[t] && P->jag[j]->tf[t]) { disjoint = 0; break; }", ""),
 ('lookahead_strict_always', C, "P->jstrict = ch->strict ? 1 : 0;", "P->jstrict = 1;"),
 ('lookahead_direction', C, "P->jrank[t] = ch->asc ? lo : nu - 1 - lo; }", "P->jrank[t] = ch->asc ? nu - 1 - lo : lo; }"),
 ('lookahead_ge_bound', C, "case OP_GE: al = k <= 0 ? all : (k < 128 ? all << k : 0); break;", "case OP_GE: al = k <= 0 ? all : (k < 128 ? all << (k + 1) : 0); break;"),
 ('lookahead_le_bound', C, "case OP_LE: al = k < 0 ? 0 : (k < 127 ? ~(all << (k + 1)) : all); break;", "case OP_LE: al = k < 0 ? 0 : (k < 127 ? ~(all << k) : all); break;"),
 ('lookahead_in_list', C, "for (int k = 0; k < c->nlist; k++) if (c->list[k] >= 0 && c->list[k] < 128) al |= (unsigned __int128)1 << c->list[k]; }", "for (int k = 0; k < c->nlist && k < 1; k++) if (c->list[k] >= 0 && c->list[k] < 128) al |= (unsigned __int128)1 << c->list[k]; }"),
 # ---- RV-b: the error that the estimate declares (t_estimate recomputes it from the rounds; the probes of a long pick whose rule cuts only at the end: declared unreliable)
 ('rvb_rounds_not_compared', C, "if (nr > 1 && chi > nr - 1) vp *= chi / (nr - 1);", ""),
 ('rvb_first_round_not_compared', C, "for (int k = 0; k < nr; k++) { double d = (double)rmean[k] - pm;", "for (int k = first; k < nr; k++) { double d = (double)rmean[k] - pm;"),
 ('rvb_no_lognormal', C, "if (!dead && (double)(mean * mean) * expm1(lv) > v) v = (double)(mean * mean) * expm1(lv);", ""),
 ('rvb_tail_ignored', C, "*relerr = pe_tail_index(X.w, nu * per) < 2 ? 1e9 : (double)(sqrtl(var) / sum);", "*relerr = (double)(sqrtl(var) / sum);"),
 # ---- E23: the workers that build a set from a pick end when every unit is taken (as before E23: they waited on the units taken past the end, and slept for ever)
 ('par_worker_waits_past_the_end', C, "< X->nu; )\n        if (X->stop || n - __atomic_load_n(&X->merged, __ATOMIC_ACQUIRE) <= X->window) pe_par_one(X);",
  ">= 0; )\n        if (X->stop || n - __atomic_load_n(&X->merged, __ATOMIC_ACQUIRE) <= X->window) { if (!pe_par_one(X)) return NULL; }"),
]
import mutlib
mutlib.run([(n, f, o, nw, ['t_pickset', 't_estimate'], None) for (n, f, o, nw) in MUT], {'t_pickset': ['3', NC]}, sys.argv[2:])
