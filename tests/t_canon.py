#!/usr/bin/env python3
# Usage: python3 tests/t_canon.py <stringmosaic>
# The two signatures of a file (what a host keeps to resume a walk, mosaic_sig.h), as --explain prints them. What gives the same candidates in the same order with the same words gives
# the same signatures: the comments, the empty lines, the spaces at the ends of the lines, where the lines are broken, the folder the file is read from. What can change the candidates,
# their order or the units gives others. Other words that mean the same (len>3 and len > 3, a name in capitals) give other signatures too: the walk starts again.
import os, sys, re, subprocess, tempfile, shutil
PROG = os.path.abspath(sys.argv[1]); WORK = tempfile.mkdtemp(prefix='t_canon_'); fails = []; n = 0
def sigs_of(path, cwd, *a):                                          # (of the configuration, of the content), None if the file has an error
    d = subprocess.run([PROG, '--explain', '--list', '1', path] + list(a), capture_output=True, text=True, errors='replace', cwd=cwd, timeout=60).stderr
    m = re.search(r'^signatures: configuration (\w+), content (\w+)$', d, re.M); return m.groups() if m else None
def sigs(text):
    open(os.path.join(WORK, 'c.sets'), 'w', encoding='utf-8').write(text); return sigs_of('c.sets', WORK)
def same(what, a, b):
    global n; n += 1; x, y = sigs(a), sigs(b)
    if not x or x != y: fails.append('%s: the signatures should be the same, they are %s and %s' % (what, x, y))
def other(what, a, b):
    global n; n += 1; x, y = sigs(a), sigs(b)
    if not x or not y or x == y: fails.append('%s: the signatures should differ, they are %s and %s' % (what, x, y))

W = '[w] {abc, abcd, ab, "x y"}\n'
# ---- the same words: the same signatures
C2 = '[v] {1, 2}\n[candidate] cross(w, v)\n  sep {-}\n'
same('the comments, the empty lines and the spaces at the ends of the lines', W + '  where len > 3\n', '# the words\n\n' + W.rstrip('\n') + '   # four\n\n\t  where len > 3   # the long ones\n# end\n')
same('where the lines are broken', W + C2 + '  where len > 2\n', W + '[v]\n{1,\n  2}\n[candidate]\ncross(w,\nv) sep\n{-} where len >\n 2')
same('the ends of the lines of Windows, the BOM of Notepad', W + C2, '\ufeff' + (W + C2).replace('\n', '\r\n'))
same('the spaces inside a line of [@renders]', W + '[@renders]\nraw\nsha1 left(len / 2)\n', W + '[@renders] # the forms\n  raw\n\n  sha1 left(len / 2)   # half\n')
# ---- other candidates, or another order: another signature
other('a space in an element of a condition', '[w] {a-b, "a - b"}\n  where in {a-b}\n', '[w] {a-b, "a - b"}\n  where in {a - b}\n')
other('two spaces in an element of a condition', '[w] {"a b", "a  b"}\n  where in {a b}\n', '[w] {"a b", "a  b"}\n  where in {a  b}\n')
other('two spaces in a text in quotes', '[w] {"a b", "a  b"}\n  where in {"a b"}\n', '[w] {"a b", "a  b"}\n  where in {"a  b"}\n')
other('a line of [@renders] with two functions, or two lines', W + '[@renders]\nuppercase\nreverse\n', W + '[@renders]\nuppercase reverse\n')
other('a set switched off', W + '[v] {1, 2}\n[c] cross(w, w)\n', W + '[v] {1, 2}\n[c]! cross(w, w)\n')
other('a character of pad is not a name', '[w] {x} pad(3, "Y")\n', '[w] {x} pad(3, "y")\n')
other('the letters of range are not names', '[w] {range(A, C)}\n', '[w] {range(a, c)}\n')
other('an element with a space keeps its quotes (its own form)', '[w] {"a b"}\n', '[w] {"a  b"}\n')
other('where(...) before the functions of the candidate is not a line (that holds after them)', '[a] {ab, x}\n[b] {c}\n[c] cross(a, b) where(like "a%") uppercase\n',
      '[a] {ab, x}\n[b] {c}\n[c] cross(a, b) uppercase\n  where like "a%"\n')
other('where(...) before the functions of a cross is not a line (that holds after them)', '[a] {ab, x}\n[b] {c}\n[c] cross(a, b) where(like "a%") uppercase\n[d] cross(c, {!})\n',
      '[a] {ab, x}\n[b] {c}\n[c] cross(a, b) uppercase\n  where like "a%"\n[d] cross(c, {!})\n')
other('where(...) before a function of a list is not a line', '[w] {a, bb} where(like "b%") uppercase\n', '[w] {a, bb} uppercase\n  where like "b%"\n')
other('another number', '[w] {abc, de} left(2)\n', '[w] {abc, de} left(3)\n')
other('the order of the functions', '[w] {abc, de} uppercase reverse\n', '[w] {abc, de} reverse uppercase\n')
other('another condition', W + '  where len > 3\n', W + '  where len >= 3\n')
other('directions both', W + '[v] {1, 2}\n', W + '[v] {1, 2}\n[candidate] cross(w, v)\n  directions both\n')
other('the order of the sets', W + '[v] {1, 2}\n', '[v] {1, 2}\n' + W)
other('the order of the sep lines (the separators in their order)', W + '[v] {1, 2}\n[candidate] cross(w, v)\n  sep {-}\n  sep {+}\n', W + '[v] {1, 2}\n[candidate] cross(w, v)\n  sep {+}\n  sep {-}\n')
other('an element', W, W.replace('abcd', 'abce'))
other('the order of the elements', '[w] {ab, cd}\n', '[w] {cd, ab}\n')
other('a component optional', W + '[v] {1, 2}\n[c] cross(w, v)\n', W + '[v] {1, 2}\n[c] cross(w, v?)\n')
other('the size of a pick', '[p] {A, B, C}\n[h] pick 2 from p\n', '[p] {A, B, C}\n[h] pick 3 from p\n')
other('a rule of a pick', '[p] {A, B, C}\n[h] pick 2 from p\n  where count(in {A}) <= 1\n', '[p] {A, B, C}\n[h] pick 2 from p\n  where count(in {B}) <= 1\n')
other('the objects of a pool: a copy more', '[p] {A, B}\n[h] pick 2 from p\n', '[p] {A, B, B}\n[h] pick 2 from p\n')
other('a render', W + '[@renders]\nraw\n', W + '[@renders]\nraw\nuppercase\n')
other('an object of a pool written like a word of the language keeps its case', '[p] {LEN, len, x}\n[h] pick 2 from p\n  where count(in LEN) = 1\n',
      '[p] {LEN, len, x}\n[h] pick 2 from p\n  where count(in len) = 1\n')
# ---- the candidate written as a cross is in the signature as it is written
C = '[a] {alpha, beta}\n[b] {gamma, delta}\n[candidate] cross(%s)\n  sep {"", " "}\n'
other('the order of the components of the candidate', C % 'a, b', C % 'b, a')
other('a component of the candidate optional', C % 'a, b', C % 'a?, b')
other('a component of the candidate floating', C % 'a, b', C % 'a, floating(b)')
other('directions both under the candidate', C % 'a, b', C % 'a, b' + '  directions both\n')
# ---- D9: the path of a streamed file is signed as written, so the same file launched from its folder or from another one resumes the same run
D = os.path.join(WORK, 'd9'); os.makedirs(D, exist_ok=True)
open(os.path.join(D, 'words.txt'), 'w').write('alpha\nbeta\n'); open(os.path.join(D, 's.sets'), 'w').write('[w] file(words.txt)\n[n] {1, 2}\n[c] cross(w, n)\n')
n += 1; x, y, z = sigs_of('s.sets', D), sigs_of(os.path.join('d9', 's.sets'), WORK), sigs_of(os.path.join(D, 's.sets'), '/')
if not x or not (x == y == z): fails.append('D9: a streamed file signed from its folder, from the folder above and with an absolute path: %s, %s, %s' % (x, y, z))
# one set asked alone (--set, MosaicOptions.only_set)
open(os.path.join(D, 'o.sets'), 'w').write('[a] {x, y}\n[b] {x, y}\n[c] cross(a, b)\n'); n += 1; x = [sigs_of('o.sets', D)] + [sigs_of('o.sets', D, '--set', k) for k in 'ab']
if None in x or len(set(x)) != 3: fails.append('a set asked alone, another one and the whole file: %s' % x)

shutil.rmtree(WORK, ignore_errors=True)
for f in fails: print('FAIL ' + f)
print('t_canon: %d pairs of files, %s' % (n, 'ok' if not fails else '%d failures' % len(fails)))
sys.exit(1 if fails else 0)
