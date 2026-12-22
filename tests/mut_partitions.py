#!/usr/bin/env python3
# Usage: python3 tests/mut_partitions.py [number_of_cases] [mutation_name ...]
# "Test of the tests" for the PARTITIONS (classes(...) as subsets of the pieces, units("-"), extract, drop, substring over the pieces, count(in CLASS)): deliberately breaks, one at a time, the delicate points
# (membership of the classes, positions and len, ranges, strings as pieces, the separator, the counts open / reduced to the element, the search pruning, the identical adjacent pieces, the order of
# the operations) in a COPY of the module, rebuilds the tool and runs tests/t_classes.py (the random cases against a Python model) and tests/t_partitions.py (the classes written as a partition, each class excluding the previous ones) in quick mode:
# every mutation must be detected (at least one FAIL). If one survives, the tests have a hole. The mutations are one line long.
# Mutations that change only the SPEED (the pruning of the search, the skipping of identical pieces) are detected by the speed tests (timeout) of t_partitions.py, not by the results.
import sys
NC = sys.argv[1] if len(sys.argv) > 1 else '250'
# EQUIVALENT mutations found and left out (they change no result, only the work done): 'end_without_minimum' (the check of the minimum at the end of the search is a safety net: the pruning of 'can_skip' already
# guarantees that the minimum is reachable) and 'skip_without_the_row' (without the "- rr" the search enters a few more dead ends that the same safety net rejects).
C = None                                      # any file of the module (the text is looked for in all of them)
MUT = [
 # ---- the conditions on a piece (mosaic_pickcond.h: the sets, and, or, not, the comparisons; mosaic_pieceexpr.h: the pieces, their place and their number)
 ('set_prefix_matches', C, 'int d = *t != *u ? (unsigned char)*t - (unsigned char)*u : strcmp(t, u);', 'int d = *t != *u ? (unsigned char)*t - (unsigned char)*u : strncmp(t, u, strlen(u));'),
 ('set_ascii_bit', C, 'return (int)(x->asc[a >> 6] >> (a & 63) & 1);', 'return (int)(x->asc[a >> 6] >> (a & 31) & 1);'),
 ('set_ascii_fill', C, "if (c < 128) x->asc[c >> 6] |= 1ull << (c & 63);", "if (c < 64) x->asc[c >> 6] |= 1ull << (c & 63);"),
 ('set_char_halves', C, 'if (v[m] < x) lo = m + 1; else hi = m - 1; } return 0; }', 'if (v[m] < x) lo = m + 2; else hi = m - 1; } return 0; }'),
 ('set_char_unsorted', C, ' qsort(x->list, (size_t)x->nlist, sizeof(long long), pe_cmp_ll);', ''),
 ('range_end_excluded', C, "for (long long cp = g->c0; cp <= g->c1; cp += g->step)", "for (long long cp = g->c0; cp < g->c1; cp += g->step)"),        # in range(a, d): the list of its characters (mosaic_header.h)
 ('range_start_excluded', C, "for (long long cp = g->c0; cp <= g->c1; cp += g->step)", "for (long long cp = g->c0 + 1; cp <= g->c1; cp += g->step)"),
 ('several_characters_as_one', C, 'return l && !p[l] && (l > 1 || *p < 0x80)', 'return l && (l > 1 || *p < 0x80)'),
 ('position_from_zero', C, '{ z.pos = k + 1; e.str = ps[k]; if (pe_xobj(d->cx[c], &e))', '{ z.pos = k; e.str = ps[k]; if (pe_xobj(d->cx[c], &e))'),
 ('len_one_less', C, 'memset(z, 0, sizeof *z); z->n = un;', 'memset(z, 0, sizeof *z); z->n = un - 1;'),
 ('and_as_or', C, 'case X_AND: return pe_xobj(n->a, e) && pe_xobj(n->b, e);', 'case X_AND: return pe_xobj(n->a, e) || pe_xobj(n->b, e);'),
 ('or_as_and', C, 'case X_OR: return pe_xobj(n->a, e) || pe_xobj(n->b, e);', 'case X_OR: return pe_xobj(n->a, e) && pe_xobj(n->b, e);'),
 ('not_ignored', C, 'case X_NOT: return !pe_xobj(n->a, e);', 'case X_NOT: return pe_xobj(n->a, e) != 0;'),
 ('le_as_lt', C, 'case OP_LE: return x <= y;', 'case OP_LE: return x < y;'),
 ('ge_as_gt', C, 'case OP_GE: return x >= y;', 'case OP_GE: return x > y;'),
 ('in_class_last_piece', C, 'if (v < 1 || v > e->cc->n) return 0;', 'if (v < 1 || v >= e->cc->n) return 0;'),
 ('in_class_wrong_piece', C, 'e2.str = e->cols[v - 1];', 'e2.str = e->cols[v > 1 ? v - 2 : 0];'),
 ('len_not_dynamic', C, 'return x && (x->kind == X_CTX || x->kind == X_AT ||', 'return x && ((x->kind == X_CTX && x->num == CV_POS) || x->kind == X_AT ||'),
 ('dynamic_left_operand_ignored', C, '|| px_dynamic(x->a) || px_dynamic(x->b) || px_dynamic(x->c)); }', '|| px_dynamic(x->b) || px_dynamic(x->c)); }'),
 ('separator_one_char', C, "i = (int)(f - s) + seplen; }", "i = (int)(f - s) + 1; }"),
 ('last_unit_lost', C, "bs[n] = i; be[n] = f ? (int)(f - s) : slen; n++; if (!f) break;", "bs[n] = i; be[n] = f ? (int)(f - s) : slen; if (!f) break; n++;"),
 ('piece_not_the_longest', C, "for (int k = n - 1; k >= 0; k--) { int *h = &ix[(unsigned char)tok[k][0]];", "for (int k = 0; k < n; k++) { int *h = &ix[(unsigned char)tok[k][0]];"),
 ('piece_one_byte', C, "if (px_match(s + i, tok, ix, &len) < 0) len = u8_clen((const unsigned char *)s + i, slen - i);", "if (px_match(s + i, tok, ix, &len) < 0) len = 1;"),
 ('count_len_one_less', C, 'px_objects(text, bs, be, un, pc, ps, &z, &e);', 'px_objects(text, bs, be, un, pc, ps, &z, &e); z.n--;'),
 # ('count_continuation_bytes' removed: equivalent. A continuation byte (0x80..0xBF) has u8_clen 1, so the next line already skips it: the guard it mutated was redundant and is gone from the code)
 ('numbers_of_a_list_one_side', C, "bd_count(op, cls, AO_LE, L->v[L->n - 1], NULL);", ""),
 ('conditions_on_a_piece_only_the_first', C, "int cls = np ? bd_pclass(B, cj, np, \"\", d) : 0;", "int cls = np ? bd_pclass(B, cj, 1, \"\", d) : 0;"),
 ('conditions_on_a_piece_ignored', C, "if (np && cls >= 0) bd_count(op, cls, AO_IN, 0, NULL);", ""),
 ('classes_of_extract_for_the_whole_set', C, "op->def = (PartDef *)xcalloc(1, sizeof *d);\n        if (d) {", "op->def = (PartDef *)xcalloc(1, sizeof *d);\n        if (0) {"),
 ('class_defined_twice', C, "for (int i = 0; i < d->ncls; i++) if (name_eq(d->name[i], w)) return bd_fail(B, k->pos, \"class defined twice: %s\", w);", ""),
 # ---- the application (mosaic_expand.h)
 ('first_class_only', C, 'if (pe_xobj(d->cx[c], &e)) u->mem[k] |= (uint64_t)1 << c; }', 'if (pe_xobj(d->cx[c], &e) && !u->mem[k]) u->mem[k] |= (uint64_t)1 << c; }'),
 ('last_class_only', C, 'if (pe_xobj(d->cx[c], &e)) u->mem[k] |= (uint64_t)1 << c; }', 'if (pe_xobj(d->cx[c], &e)) u->mem[k] = (uint64_t)1 << c; }'),
 ('same_piece_other_class', C, "int same = k + 1 < u->n && u->mem[k] == u->mem[k + 1] &&", "int same = k + 1 < u->n &&"),
 ('same_piece_other_text', C, "&& !memcmp(s + u->bs[k], s + u->bs[k + 1], (size_t)(u->be[k] - u->bs[k]));", "&& 1;"),
 ('same_piece_other_length', C, "u->be[k] - u->bs[k] == u->be[k + 1] - u->bs[k + 1] &&", ""),
 ('closing_too_early', C, "if (D->nfull == D->n1) {", "if (D->nfull >= D->n1 - 1) {"),
 ('closing_no_kept_pieces', C, "if (D->s3[i]) for (int j = i; j < u->n; j++) if (D->kind == PK_DROP", "if (0) for (int j = i; j < u->n; j++) if (D->kind == PK_DROP"),
 ('closing_no_separator', C, "if (D->d->seplen && nk > 0) { memcpy(D->out + m, D->d->sep, (size_t)D->d->seplen); m += (size_t)D->d->seplen; }", ""),
 ('separator_lost', C, "if (D->d->seplen && nk > 0) { memcpy(D->out + m2, D->d->sep, (size_t)D->d->seplen); m2 += (size_t)D->d->seplen; }", ""),
 ('separator_before_first', C, "if (D->d->seplen && nk > 0) { memcpy(D->out + m2, D->d->sep, (size_t)D->d->seplen); m2 += (size_t)D->d->seplen; }", "if (D->d->seplen) { memcpy(D->out + m2, D->d->sep, (size_t)D->d->seplen); m2 += (size_t)D->d->seplen; }"),
 ('extract_keeps_unnamed', C, "if (!mk) { can_keep = D->kind == PK_DROP; can_skip = !can_keep; }", "if (!mk) { can_keep = 1; can_skip = 0; }"),
 ('drop_loses_unnamed', C, "if (!mk) { can_keep = D->kind == PK_DROP; can_skip = !can_keep; }", "if (!mk) { can_keep = 0; can_skip = 1; }"),
 ('keep_one_more', C, "if (D->cnt[c] >= D->khi[c]) can_keep = 0;", "if (D->cnt[c] > D->khi[c]) can_keep = 0;"),
 ('skip_everything', C, "D->cnt[c] + D->suf[(size_t)(i + 1) * D->nc + c] - rr < D->klo[c]) can_skip = 0;", "0) can_skip = 0;"),
 ('equal_pieces_all_choices', C, "can_keep = !ps; can_skip = 1;", "can_keep = 1; can_skip = 1;"),
 ('full_count_not_undone', C, "if (D->cnt[c] == D->khi[c]) D->nfull--; D->cnt[c]--; }", "D->cnt[c]--; }"),
 ('full_never_counted', C, "D->cnt[c]++; if (D->cnt[c] == D->khi[c]) D->nfull++; }", "D->cnt[c]++; }"),
 ('class_count_lowest_only', C, "for (int k = 0; k < u.n; k++) for (uint64_t b = u.mem[k]; b; b &= b - 1) cn[__builtin_ctzll(b)]++;", "for (int k = 0; k < u.n; k++) for (uint64_t b = u.mem[k] & -u.mem[k]; b; b &= b - 1) cn[__builtin_ctzll(b)]++;"),
 ('suffix_counts_zero', C, "suf[(size_t)(k + 1) * nc + c] + (int)((u.mem[k] >> c) & 1); }", "suf[(size_t)(k + 1) * nc + c]; }"),
 ('named_only_the_first', C, "khi[c] = cn[c]; named |= (uint64_t)1 << c; }", "khi[c] = cn[c]; if (!named) named |= (uint64_t)1 << c; }"),
 ('every_is_not_every', C, "if (o == AO_IN) L = H;", ""),
 ('more_than_as_at_least', C, "L = v + (o == AO_GT);", "L = v;"),
 ('less_than_as_at_most', C, "H = v - (o == AO_LT);", "H = v;"),
 ('open_count_is_zero', C, "L = 0, H = cn[c];", "L = 0, H = 0;"),
 ('drop_as_extract', C, "if (op->kind == PK_DROP) { v = cn[c] - L; L = cn[c] - H; H = v; }", ""),
 ('second_limit_replaces_the_first', C, "if (L > klo[c]) klo[c] = (int)L; if (H < khi[c]) khi[c] = (int)H;", "klo[c] = (int)L; khi[c] = (int)H;"),
 ('number_of_the_string_ignored', C, "v = C->x ? nx_eval(C->x, s) : C->v,", "v = C->v,"),
 ('sets_of_the_counts_not_filled', C, "if (op->con[q].x) fx_srefs(sx, op->con[q].x->n, i, 0);", ";"),
 ('sets_of_extract_not_filled', C, "const PartOp *op = s->pops[k]; fx_srefs_parts(sx, op->def, i);", "const PartOp *op = s->pops[k];"),
 ('always_keep_count', C, "s3[k] = s3[k + 1] + (op->kind == PK_DROP && !(u.mem[k] & named));", "s3[k] = s3[k + 1];"),
 ('operation_loses_the_original', 'mosaic_expand.h', 'if (p->fns->only) { if (!c->arena)', 'if (1) { if (!c->arena)'),
 ('operation_with_only_adds', C, "        if (p->fns->only) { if (!c->arena)", "        if (0) { if (!c->arena)"),                               # H5-u: with only the results take the place of the variants
 ('operation_without_only_replaces', C, "        if (p->fns->only) { if (!c->arena)", "        if (1) { if (!c->arena)"),                            # H5-u: without only the element stays (t_classes: the random cases without only)
 ('first_step_ignored', C, "for (const Step *s = p; s; s = s->next) exp_do_step(", "for (const Step *s = p ? p->next : NULL; s; s = s->next) exp_do_step("),     # a partition as the first step (B4: the first step is a step like the others)
 # ---- the reader (mosaic_reader.h) and substring (mosaic_functions.h)
 ('pieces_of_the_classes_ignored', C, "for (int c = 0; c < d->ncls; c++) px_elems(d->cx[c], el, &n);", "for (int c = 0; c < 0; c++) px_elems(d->cx[c], el, &n);"),
 ('substring_cuts_characters', C, "if (d && (d->seplen || d->ntok)) L = px_units(", "if (0) L = px_units("),
 ('substring_not_in_the_steps', C, "for (Step *st = STEPS[cur]; st; st = (Step *)st->next) if (st->fns) ((StepFns *)st->fns)->part_def = d;", ""),
 ('separator_not_read', C, "free(d->sep); d->sep = sep; d->seplen = (int)strlen(sep);", "free(sep);"),
 ('operation_stage_lost', C, "for (int q = 0; q < b->stage; q++) s = (Step *)s->next;", "for (int q = 0; q < 0; q++) s = (Step *)s->next;"),
 ('class_signature_ignored', 'mosaic_ast.h', 'ast_print_node(o, g->kind == AK_GROUP ? g->kid : g, 1); if (g != a)', 'if (g != a)', ['t_canon']),
]
import mutlib
mutlib.run([(n, f, o, nw, ['t_classes', 't_partitions'] + (more[0] if more else []), {'PART_TIMEOUT': '30'}) for (n, f, o, nw, *more) in MUT], {'t_partitions': ['3', NC, 'quick'], 't_classes': ['3', NC]}, sys.argv[2:])
