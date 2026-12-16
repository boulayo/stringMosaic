#!/usr/bin/env python3
# Usage: python3 tests/t_guide.py [FILE ...]
# The structure of the guide of the module (docs/LANGUAGE.md), read as text (tests/t_examples.py runs its examples):
#   - its sections are numbered in order: ## 1., ## 2. ..., then the appendix ## A., and under each the ### N.1, N.2 ...;
#   - every '§ N' or '§ N.M' it cites is one of its sections (not those of another README.md: "`README.md` § 4"), and so is every one that the other files of the
#     module, and the FILEs given, cite right after the name of the guide (LANGUAGE.md § 7.2, guide § 8; a host may call its copy of the guide SETS_GUIDE.md § 2.4);
#   - every link of a document of the module to a section of the guide (LANGUAGE.md#ANCHOR, docs/TOUR.md) finds its heading, by the anchors that GitHub makes;
#   - every rule of the grammar (the ```ebnf blocks of the appendix) has an example, written after 'e.g.' at the end of its comment, and the example is written as it is in
#     a checked block (a ```sets block with '#>' lines, which t_examples.py runs): a rule without an example, or with one that is no longer there, fails.
import os, re, sys, glob
MOD = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); DOC = os.path.join(MOD, 'docs', 'LANGUAGE.md')
text = open(DOC, encoding='utf-8').read()
ok = bad = 0
def check(name, cond, note=''):
    global ok, bad
    print(('OK   ' if cond else 'FAIL ') + name + (' - ' + str(note)[:900] if note and not cond else ''), flush=True); ok += bool(cond); bad += not cond
REF = r'§ (\d+(?:\.\d+)?|[A-Z](?:\.\d+)?)(?!\w)'
prose = re.sub(r'^```.*?^```', '', text, flags=re.M | re.S)                     # (a heading inside a code block is a comment of an example)
heads = re.findall(r'^(##|###) (\d+|[A-Z])(?:\.(\d+))?\.? ', prose, re.M)
tops = [a for level, a, _ in heads if level == '##']
n = sum(a.isdigit() for a in tops)
subs = [(a, b) for level, a, b in heads if level == '###']
want = [(t, str(i)) for t in tops for i in range(1, 1 + sum(a == t for a, _ in subs))]
check('the sections are numbered in order (%d headings)' % len(heads), heads and tops == [str(i) for i in range(1, n + 1)] + [chr(65 + i) for i in range(len(tops) - n)]
      and subs == want and all(not b for level, a, b in heads if level == '##'), (tops, [s for s, w in zip(subs, want) if s != w][:5]))
sections = set(tops) | {'%s.%s' % s for s in subs}
cited = [m.group(1) for m in re.finditer(REF, text) if not re.search(r'README\.md`? *$', text[:m.start()])]
check('every § cited by the guide exists (%d citations)' % len(cited), cited and all(c in sections for c in cited), sorted({c for c in cited if c not in sections}))
outside = []
for f in [f for x in ('*.md', '*.[ch]', '*.py', '*.txt') for f in glob.glob(os.path.join(MOD, '**', x), recursive=True) if f != DOC] + sys.argv[1:]:
    for m in re.finditer(r'(?:SETS_GUIDE(?:\.md)?|LANGUAGE\.md|guid[ea])`?\)? ' + REF, open(f, encoding='utf-8', errors='replace').read()):
        outside.append((os.path.relpath(f, MOD), m.group(1)))
check('every § of the guide cited by the other files exists (%d citations)' % len(outside), outside and all(c in sections for _, c in outside), [x for x in outside if x[1] not in sections])
anchors = {re.sub(r'[^\w\- ]', '', h.strip().lower()).replace(' ', '-') for h in re.findall(r'^#+ (.+)$', prose, re.M)}     # (GitHub: lowercase, no punctuation, a hyphen for a space)
links = [(os.path.relpath(f, MOD), a) for f in glob.glob(os.path.join(MOD, '**', '*.md'), recursive=True) for a in re.findall(r'LANGUAGE\.md#([\w\-]+)', open(f, encoding='utf-8').read())]
check('every link to a section of the guide finds its heading (%d links)' % len(links), links and all(a in anchors for _, a in links), [x for x in links if x[1] not in anchors])
checked = [m.group(1) for m in re.finditer(r'^```sets[^\n]*\n(.*?)^```', text, re.M | re.S) if '#>' in m.group(1)]
rules = []                                                                                  # [name, [examples]]: a rule starts with 'name =' and goes on in the lines after it
for block in re.findall(r'^```ebnf\n(.*?)^```', text, re.M | re.S):
    for l in block.split('\n'):
        m = re.match(r'(\w+)\s*=', l)
        if m: rules.append([m.group(1), []])
        c = re.search(r'\(\* (.*) \*\)\s*$', l)                                            # the comment at the end of the line
        e = c and re.search(r'e\.g\. (.*)$', c.group(1))
        if e and rules: rules[-1][1].append(e.group(1))
check('every rule of the grammar has an example (%d rules)' % len(rules), rules and all(ex for _, ex in rules), [r for r, ex in rules if not ex])
missing = [(r, e) for r, ex in rules for e in ex if not any(e in b for b in checked)]
check('the example of every rule is written in a checked block (%d examples)' % sum(len(ex) for _, ex in rules), not missing, missing)
print('\n=== %d OK, %d FAIL ===' % (ok, bad)); sys.exit(1 if bad else 0)
