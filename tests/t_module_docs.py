#!/usr/bin/env python3
# Usage: python3 tests/t_module_docs.py
# The documents of the module describe its public interface as it is today (Y12): read from the three public headers, not by eye.
#  - the table of docs/INTEGRATION.md that lists the fields of MosaicOptions has exactly its fields, the paragraph on MosaicView names exactly the fields of
#    the view, and the section on the device names only fields of MosaicDevicePlan;
#  - every name of the interface that a document or a comment of the module writes (mosaic_*, Mosaic*, MOSAIC_*, and Struct.field) exists today;
#  - the guide names the version of stringmosaic.h, which is also the version of the language (Y11);
#  - the documents describe what there is: no other version, nothing that was, changed or is converted.
import glob, os, re, sys
MOD = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ok = bad = 0
def check(name, cond, note=''):
    global ok, bad
    print(('OK   ' if cond else 'FAIL ') + name + (' - ' + str(note)[:700] if (note and not cond) else ''), flush=True); ok += bool(cond); bad += not cond
def nocomments(t): return re.sub(r'/\*.*?\*/|//[^\n]*', ' ', t, flags=re.S)
PUBLIC = [open(os.path.join(MOD, 'include', h), encoding='utf-8').read() for h in ('stringmosaic.h', 'stringmosaic_device.h', 'stringmosaic_testing.h')]
FIELDS = {}                                                     # the public structures: name -> their fields, in order
for t in PUBLIC:
    for m in re.finditer(r'typedef struct \w+ \{(.*?)\} (\w+);', nocomments(t), re.S):
        f = FIELDS.setdefault(m.group(2), [])
        for d in filter(None, (x.strip() for x in m.group(1).split(';'))):
            p = re.match(r'.*\(\*\s*(\w+)\)', d)                # a pointer to a function
            f += [p.group(1)] if p else [re.findall(r'(\w+)\s*(?:\[[^\]]*\])?\s*$', x)[0] for x in d.split(',')]
SOURCES = glob.glob(os.path.join(MOD, 'src', '*.[ch]')) + glob.glob(os.path.join(MOD, 'include', '*.h')) + glob.glob(os.path.join(MOD, 'examples', '*.c'))
CODE = '\n'.join(nocomments(open(f, encoding='utf-8').read()) for f in SOURCES)
NAMES = set(re.findall(r'\b(?:mosaic_|Mosaic|MOSAIC_)\w*', CODE))   # every name of the module that the code (not a comment) has
DOCS = {os.path.relpath(f, MOD): open(f, encoding='utf-8').read() for f in [os.path.join(MOD, 'README.md'), os.path.join(MOD, 'README.it.md'), os.path.join(MOD, 'docs', 'LANGUAGE.md'), os.path.join(MOD, 'docs', 'INTEGRATION.md'), os.path.join(MOD, 'tests', 'README.md')] + SOURCES}
for name, text in DOCS.items():
    miss = sorted(u for u in set(re.findall(r'\b(?:mosaic_|Mosaic|MOSAIC_)\w*\w', text)) if u not in NAMES and not (u.endswith('_') and any(n.startswith(u) for n in NAMES)))
    check('%s: every mosaic_*, Mosaic* and MOSAIC_* name it writes exists (a name that ends with _ is a prefix)' % name, not miss, miss)
    wrong = ['%s.%s' % m for m in re.findall(r'\b(Mosaic\w+)(?:\.|->)(\w+)', text) if m[0] in FIELDS and m[1] not in FIELDS[m[0]]]
    check('%s: every Struct.field it writes is a field of that structure' % name, not wrong, wrong)
def section(text, title):                                       # the text under the heading that names `title`, up to the next heading
    m = re.search(r'^#+ [^\n]*`%s`[^\n]*\n(.*?)(?=^#)' % title, text, re.M | re.S); return m.group(1) if m else ''
for doc in (os.path.join('docs', 'INTEGRATION.md'),):
    rows = [l.split('|')[1] for l in section(DOCS[doc], 'MosaicOptions').split('\n') if l.startswith('| `')]
    got = [x for r in rows for x in re.findall(r'`(\w+)`', r)]
    check('%s: the table of MosaicOptions has exactly its fields, once each' % doc, sorted(got) == sorted(FIELDS['MosaicOptions']),
          'missing %s, not fields %s' % (sorted(set(FIELDS['MosaicOptions']) - set(got)), sorted(set(got) - set(FIELDS['MosaicOptions']))))
    got = set(re.findall(r'`([a-z]\w*)`', section(DOCS[doc], 'MosaicView'))) - {n for n in NAMES}
    check('%s: the paragraph on MosaicView names exactly its fields' % doc, got == set(FIELDS['MosaicView']),
          'missing %s, not fields %s' % (sorted(set(FIELDS['MosaicView']) - got), sorted(got - set(FIELDS['MosaicView']))))
    got = set(re.findall(r'`([a-z]\w*)`', section(DOCS[doc], 'stringmosaic_device.h'))) - NAMES
    check('%s: the words of the section on the device that are not functions are fields of MosaicDevicePlan' % doc, got and got <= set(FIELDS['MosaicDevicePlan']), sorted(got - set(FIELDS['MosaicDevicePlan'])))
# Y11: one version, of the module and of the language: the guide names the version of stringmosaic.h
V = re.search(r'#define STRINGMOSAIC_VERSION "([\d.]+)"', PUBLIC[0]).group(1)
check('stringmosaic.h: MAJOR, MINOR and PATCH are the numbers of STRINGMOSAIC_VERSION', V == '.'.join(re.search(r'#define STRINGMOSAIC_VERSION_%s (\d+)' % k, PUBLIC[0]).group(1) for k in ('MAJOR', 'MINOR', 'PATCH')))
check('docs/LANGUAGE.md names the version of the module, %s' % V, ('as StringMosaic **%s** reads it' % V) in DOCS[os.path.join('docs', 'LANGUAGE.md')])
PAST = re.compile(r'\b0\.\d+\.\d+\b|\b(?:formerly|previously|deprecated|legacy|changelog|convert_sets|used to be|in the past|is gone)\b|\b(?:older|newer|previous|earlier|old|new) (?:version|syntax|form|language|notation)s?\b'
                  r'|\b(?:has|have|was|were) (?:been )?(?:renamed|replaced by|dropped|introduced)\b|\b(?:since|from|until|before|for) version 0|\b(?:versione|sintassi) (?:precedente|vecchia)\b|\bnon (?:c\'è|esiste) più\b', re.I)
for name, text in DOCS.items():
    if not name.endswith('.md'): continue
    past = ['%d: %s' % (text.count('\n', 0, m.start()) + 1, m.group(0)) for m in PAST.finditer(text) if m.group(0) != V]
    check('%s: it describes what there is, not what there was' % name, not past, past)
print('\n=== %d OK, %d FAIL ===' % (ok, bad)); sys.exit(1 if bad else 0)
