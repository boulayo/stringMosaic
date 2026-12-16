#!/usr/bin/env python3
# Usage: python3 tests/mut_picks.py [number_of_cases] [mutation_name ...]
# "Test of the tests" for the draws: deliberately breaks, one at a time, the bounds with which pruning discards draws (and some other delicate points) in a
# COPY of mosaic_pickengine.h, rebuilds the tool and runs tests/t_picks_random.py: every mutation must be caught (at least one FAIL). If one survives, the test has a hole.
import sys
NC = sys.argv[1] if len(sys.argv) > 1 else '400'
MUT = [
 ('count_hi', "long long lo = placed + ag->Slo[d], hi = placed + ag->Shi[d];\n        if (ag->objonly", "long long lo = placed + ag->Slo[d], hi = placed + ag->Shi[d] - (ag->kind == AG_COUNT);\n        if (ag->objonly"),
 ('sum_lo', "ag->Slo[d] += cmin; ag->Shi[d] += cmax;", "ag->Slo[d] += cmin + 1; ag->Shi[d] += cmax;"),
 ('pair_shi', "ag->Shi[d] = sh; }", "ag->Shi[d] = sh > 0 ? sh - 1 : 0; }"),
 ('pair_j0', "int j0 = ag->rel ? 0 : d - 1; if (j0 < 0) j0 = 0;", "int j0 = ag->rel ? 0 : d - 1; if (j0 < 0) j0 = 0; if (d == 3) j0 = d - 1;"),
 ('scale_budget', "if (miss == 0) done = 1; else if (ok && miss <= budget) feasible = 1;", "if (miss == 0) done = 1; else if (ok && miss < budget) feasible = 1;"),
 ('groups_extra', "if (ag->kind == AG_GROUPS && navail > 0) extra += budget / ag->size;", "if (ag->kind == AG_GROUPS && navail > 0) extra += 0;"),
 ('values_cur', "else if (cv[v] >= ag->size) { cur++; continue; }", "else if (cv[v] > ag->size) { cur++; continue; }"),
 ('availd', "if (!ag->availd[d * PE_MAXV + v]) continue;", "if (!ag->availd[(d + 1) * PE_MAXV + v]) continue;"),
 ('distinct', "return (ns - matched > r) ? iv(0, 0) : iv(0, 1);", "return (ns - matched >= r) ? iv(0, 0) : iv(0, 1);"),
 ('max_lo', "if (have) { lo = cl > 0 ? ll_max(cur, vlo) : cur; hi = ch > 0 ? ll_max(cur, vhi) : cur; }", "if (have) { lo = cl > 0 ? ll_max(cur, vhi) : cur; hi = ch > 0 ? ll_max(cur, vhi) : cur; }"),
 ('max_empty', "else { lo = ll_min(0, vlo); hi = ll_max(0, vhi); }", "else { lo = vlo; hi = vhi; }"),
 # ('ogni' removed: the 'every' function no longer exists (count(...) == n says the same))
 # ('imp' removed: the implication node (=>) no longer exists)
 ('mod', "long long d = b.lo, m = d < 0 ? -d - 1 : d - 1;", "long long d = b.lo, m = d < 0 ? -d - 1 : d - 2;"),          # (L58: the interval of a % d, now in mosaic_pickpool.h)
 ('objonly', "if (same) { ag->objonly = 1;", "if (1) { ag->objonly = 1;"),
 ('satmass', "if (inU[t] && ag->tf[t]) mass += pe_ecop(P, t);", "if (inU[t] && ag->tf[t]) mass += 1;"),
 ('absorb_le', "(op == OP_LE && k == 0)", "(op == OP_LE && k <= 1)"),
 ('fold_and', "if (b->kind == X_NUM) return b->num ? a : pe_num_node(sx, 0); XN *c = pe_clone(sx, n); c->a = a; c->b = b; return c; }\n    case X_OR", "if (b->kind == X_NUM) return a; XN *c = pe_clone(sx, n); c->a = a; c->b = b; return c; }\n    case X_OR"),
 # --- prunings added later: monotone chain, reachable sums, pattern (test t_picks_random.py: pattern(...) is in its hand-written cases)
 ('chain_asc', "if (ch->strict ? k[mid] > prev : k[mid] >= prev) hi = mid;", "if (k[mid] > prev) hi = mid;"),
 ('chain_desc', "if (ch->strict ? k[mid] < prev : k[mid] <= prev) lo = mid + 1;", "if (k[mid] < prev) lo = mid + 1;"),
 ('chain_prev', "prev = ch->key[S->seq[d - 1]]; have = 1; }", "prev = ch->key[S->seq[d - 1]] + (ch->asc ? 1 : -1); have = 1; }"),
 ('reach_edge', "if (ns >= lo && ns < lo + rw) ag->reach[d]", "if (ns > lo && ns < lo + rw) ag->reach[d]"),
 ('reach_top', "if (ns >= lo && ns < lo + rw) ag->reach[d]", "if (ns >= lo && ns < lo + rw - 1) ag->reach[d]"),
 ('reach_ne', "return n->op == OP_EQ ? iv(0, 0) : iv(1, 1);", "return iv(0, 0);"),
 ('shape_skip', "if (SC_HAS(0)) for (int j = 0; j < ag->nit; j++) { if ((sig >> j) & 1) SC_SET(base[j]); if (ag->slo[j] > 0) break; }", "if (SC_HAS(0)) for (int j = 0; j < ag->nit; j++) { if ((sig >> j) & 1) SC_SET(base[j]); if (ag->slo[j] > 1) break; }"),
 ('shape_accept', "for (int c = (ag->slo[k] > 1 ? ag->slo[k] : 1); c <= cap[k]; c++)", "for (int c = 1; c <= cap[k]; c++)"),
 ('shape_sokd', "ag->sokd[d * nds + j] = (unsigned char)ok; }", "ag->sokd[d * nds + j] = (unsigned char)(ok && d != 1); }"),
 ('like_star', "if (star) { p = star + 1; ts += pe_u8len(ts); t = ts; continue; }", "if (0) { p = star + 1; ts += pe_u8len(ts); t = ts; continue; }", 'lk'),
 ('like_tail', "    while (*p == 1) p++;\n    return *p == 0;", "    return *p == 0;", 'lk'),
 ('like_char', "if (*p == 2) { t += pe_u8len(t); p++; continue; }", "if (*p == 2) { t += 1; p++; continue; }", 'lk'),
 ('count_unmatched', "if (l == 1) c += n->key[(unsigned char)*p];", "if (l == 1) c += 0;", 'cn'),
 ('count_longest', "return x < y ? 1 : (x > y ? -1 : strcmp(*(char *const *)a, *(char *const *)b)); }", "return x < y ? -1 : (x > y ? 1 : strcmp(*(char *const *)a, *(char *const *)b)); }", 'cn'),
 # ('count_stray' removed: the guard on a continuation byte was redundant (u8_clen gives 1 and the next line skips it) and is gone from the code
 ('consonants_vowel', "if ((k & SET_PREDEF[p].want) == SET_PREDEF[p].want && !(k & SET_PREDEF[p].no))", "if ((k & SET_PREDEF[p].want) == SET_PREDEF[p].want)", 'cn'),
 ('predef_any_class', "if ((k & SET_PREDEF[p].want) == SET_PREDEF[p].want && !(k & SET_PREDEF[p].no))", "if ((k & SET_PREDEF[p].want) != 0 && !(k & SET_PREDEF[p].no))", 'un'),
 ('like_escape', "else if (*c == '\\\\' && c + 1 < e && (c[1] == '%' || c[1] == '_')) { b[0] = c[1]; c += 2; }", "else if (*c == '\\\\' && c + 1 < e && (c[1] == '%' || c[1] == '_')) { b[0] = c[1] == '%' ? 1 : 2; c += 2; }", 'lk'),
 ('cat_vowels', '{ "vowels", \'a\', \'z\', UC_LOWER | UC_VOWEL, 0 }', '{ "vowels", \'a\', \'z\', UC_LOWER, 0 }', 'un'),          # the predefined sets (G6)
 ('cat_consonants', '{ "consonants", \'a\', \'z\', UC_LOWER, UC_VOWEL }', '{ "consonants", \'a\', \'z\', UC_LOWER, 0 }', 'un'),
 ('cat_symbols', '{ "symbols", \'!\', \'~\', UC_SYMBOL, 0 }', '{ "symbols", \'!\', \'~\', UC_SPACE, 0 }', 'un'),
 ('cat_ext_plane0', '{ "lettersExt", 1, 0x10FFFF, UC_LETTER, UC_UPPER }', '{ "lettersExt", 1, 0xFFFF, UC_LETTER, UC_UPPER }', 'un'),
 # ('inl_all' with  <=  instead of  ==  is EQUIVALENT: in an ordered list of distinct integers L[lo + w] >= a.lo + w = a.hi, so  <=  holds only if  ==)
 # --- hot spots rewritten during tuning (running totals, binary search, sorting by count)
 ('gacc_count', "long long placed = PE_GACC(S, g, d);\n        long long lo", "long long placed = PE_GACC(S, g, d) + (d == 3);\n        long long lo"),
 ('gacc_pair', "case AG_PAIR: { long long placed = PE_GACC(S, g, d);", "case AG_PAIR: { long long placed = PE_GACC(S, g, d) - (d == 3);"),
 ('inl_none', "if (lo == n->nlist || L[lo] > a.hi) return iv(0, 0);", "if (lo == n->nlist || L[lo] >= a.hi) return iv(0, 0);"),
 ('groups_count', "for (int k = 1; k <= ag->size && k <= budget; k++) { long long take", "for (int k = 1; k <= ag->size && k < budget; k++) { long long take"),
]
import mutlib
def conv(m):
    name, old, new, *extra = m
    kind = extra[0] if extra else ''
    return (name, extra[1] if len(extra) > 1 else 'mosaic_pickengine.h', old, new, ['t_unicode' if kind == 'un' else 't_count' if kind == 'cn' else 't_like' if kind == 'lk' else 't_picks_random'],
            {})
mutlib.run([conv(m) for m in MUT], {'t_picks_random': ['3', NC, '8']}, sys.argv[2:])
