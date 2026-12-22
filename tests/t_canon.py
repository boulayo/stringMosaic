#!/usr/bin/env python3
# Usage: python3 tests/t_canon.py <stringmosaic>
# RL8: the signature of the configuration (what a host keeps to resume a walk, mosaic_sig.h) is computed on the canonical form of the file, not on its text: what changes only the form
# (the spaces, the case of the words of the language, the comments, the parentheses that change nothing, the order of the where lines of a block,
# the case of 'directions both') gives the same signature, and what changes the candidates or their order gives another one. The signatures are the ones
# --parse-dump prints (the configuration and the content: a resume needs both).
import os, sys, re, subprocess, tempfile, shutil
PROG = os.path.abspath(sys.argv[1]); WORK = tempfile.mkdtemp(prefix='t_canon_'); fails = []; n = 0
def sigs(text):
    p = os.path.join(WORK, 'c.sets'); open(p, 'w', encoding='utf-8').write(text)
    d = subprocess.run([PROG, '--parse-dump', p], capture_output=True, text=True, errors='replace', cwd=WORK, timeout=60).stdout
    a, b = re.search(r'^signature: (\w+)', d, re.M), re.search(r'^content signature: (\w+)', d, re.M)
    return (a.group(1), b.group(1)) if a and b else None
def same(what, a, b):
    global n; n += 1; x, y = sigs(a), sigs(b)
    if not x or x != y: fails.append('%s: the signatures should be the same, they are %s and %s' % (what, x, y))
def other(what, a, b):
    global n; n += 1; x, y = sigs(a), sigs(b)
    if not x or not y or x == y: fails.append('%s: the signatures should differ, they are %s and %s' % (what, x, y))

W = '[w] {abc, abcd, ab, "x y"}\n'
# ---- only the form: the same signature
same('the spaces and the case of the words (where len>3, WHERE len > 3)', W + '  where len>3\n', W + 'WHERE len > 3\n')
same('the case of the functions and their spaces', '[w] {abc, de} left(2) uppercase\n', '[w] {abc,de}  LEFT( 2 )   UpperCase\n')
same('the comments', W + '  where len > 3\n', '# the words\n' + W.rstrip('\n') + '   # four\n  where len > 3   # the long ones\n# end\n')
same('the parentheses that change nothing', W + '  where len > 3 and not (len > 5)\n', W + '  where ((len > 3) and (not (len > 5)))\n')
same('a calculation of numbers in a header is its number (A2)', '[w] {abc, de} left(5) rotate(-1)\n', '[w] {abc, de} left(2 + 3) rotate(1 - 2)\n')
same('the parentheses of where(...) in a header', '[w] {abc, abcd} where(len > 3) reverse\n', '[w] {abc, abcd} where((len > 3)) reverse\n')
same('the order of the where lines of a block (all of them must hold)', W + '  where len > 1\n  where len < 4\n', W + '  where len < 4\n  where len > 1\n')
same('directions both, the case of its words', W + '[v] {1, 2}\n[candidate] cross(w, v)\n  directions both\n', W + '[v] {1, 2}\n[candidate] cross(w, v)\n  DIRECTIONS Both\n')
same('the name of the candidate', W + '[v] {1, 2}\n[candidate] cross(w, v?)\n  sep {-}\n', W + '[v] {1, 2}\n[k] cross(w, v?)\n  sep {-}\n')
same('the where lines among the other lines of the candidate', W + '[v] {1, 2}\n[candidate] cross(w, v)\n  sep {-}\n  where len > 2\n',
     W + '[v] {1, 2}\n[candidate] cross(w, v)\n  sep {-}\n  where len > 2\n')
same('a where line of a cross, the spaces of its components', '[a] {x, y}\n[b] {1, 2}\n[c] cross(a, b)\n  where a != "x"\n', '[a] {x, y}\n[b] {1, 2}\n[c] CROSS( a ,b )\n  WHERE a != "x"\n')
same('a pick: the case of its words', '[p] {A, B, C}\n[h] pick 2 from p\n  where count(in {A}) <= 1\n', '[p] {A, B, C}\n[h] PICK 2 FROM p\n  WHERE COUNT(IN {A}) <= 1\n')
same('a pick: its where lines in another order, a rule with per', '[v] {1, 2}\n[s] {a, b}\n[h] pick 2 from cross(v, s)\n  where count(*) in {0, 2} per v\n  where count(s = "a") >= 1\n',
     '[v] {1, 2}\n[s] {a, b}\n[h] pick 2 from cross(v, s)\n  where count(s = "a") >= 1\n  where count(*)   in {0,2}   PER v\n')
same('[@renders]: the case and the spaces', W + '[candidate] cross(w)\n[@renders]\nraw\nsha1 left(len / 2)\n', W + '[candidate] cross(w)\n[@renders]\nRAW\nSHA1   LEFT( len/2 )\n')
# R5a-a: a name in another case, a text in quotes that needs none, a where(...) of the header that is a where line under it
same('R5a-a: the case of a name, where it is declared and where it is used', '[Name] {a, b}\n[x] {1}\n[c] cross(Name, x)\n  where NAME != "a"\n',
     '[name] {a, b}\n[x] {1}\n[c] cross(name, x)\n  where name != "a"\n')
same('R5a-a: the case of the name of a pool and of a column', '[Suit] {h, d}\n[v] {A, K}\n[h] pick 2 from cross(v, Suit)\n  where count(SUIT = "h") = 1\n',
     '[suit] {h, d}\n[v] {A, K}\n[h] pick 2 from cross(v, suit)\n  where count(suit = "h") = 1\n')
same('R5a-a: an element in quotes that needs none', '[w] {a, "b-1", "c.d", "é"}\n', '[w] {"a", b-1, c.d, é}\n')
same('R5a-a: where(...) at the end of the header of a list and a where line', '[w] {a, bb, ccc} uppercase where(len > 1)\n', '[w] {a, bb, ccc} uppercase\n  where len > 1\n')
same('R5a-a: the same, with another where line', '[w] {a, bb, ccc} where(len > 1)\n  where len < 3\n', '[w] {a, bb, ccc}\n  where len < 3\n  where len > 1\n')
same('L47-b: where(...) at the end of the header of a cross and a where line', '[a] {ab, x}\n[b] {c}\n[c] cross(a, b) uppercase where(like "A%")\n[d] cross(c, {!})\n',
     '[a] {ab, x}\n[b] {c}\n[c] cross(a, b) uppercase\n  where like "A%"\n[d] cross(c, {!})\n')
same('R5a-a: where(...) right after a cross without functions and a where line', '[a] {ab, x}\n[b] {c}\n[c] cross(a, b) where(like "a%")\n[d] cross(c, {!})\n',
     '[a] {ab, x}\n[b] {c}\n[c] cross(a, b)\n  where like "a%"\n[d] cross(c, {!})\n')
same('R5a-a: where(...) at the end of the header of the candidate and a where line', '[a] {ab, x}\n[b] {c}\n[c] cross(a, b) uppercase where(like "A%")\n',
     '[a] {ab, x}\n[b] {c}\n[c] cross(a, b) uppercase\n  where like "A%"\n')
# ---- other candidates, or another order: another signature
other('R5a-a: a character of pad is not a name', '[w] {x} pad(3, Y)\n', '[w] {x} pad(3, y)\n')
other('R5a-a: the letters of range are not names', '[w] {range(A, C)}\n', '[w] {range(a, c)}\n')
other('R5a-a: an element with a space keeps its quotes (its own form)', '[w] {"a b"}\n', '[w] {"a  b"}\n')
other('R5a-a: where(...) before the functions of the candidate is not a line (that holds after them)', '[a] {ab, x}\n[b] {c}\n[c] cross(a, b) where(like "a%") uppercase\n',
      '[a] {ab, x}\n[b] {c}\n[c] cross(a, b) uppercase\n  where like "a%"\n')
other('L47-b: where(...) before the functions of a cross is not a line (that holds after them)', '[a] {ab, x}\n[b] {c}\n[c] cross(a, b) where(like "a%") uppercase\n[d] cross(c, {!})\n',
      '[a] {ab, x}\n[b] {c}\n[c] cross(a, b) uppercase\n  where like "a%"\n[d] cross(c, {!})\n')
other('R5a-a: where(...) before a function of a list is not a line', '[w] {a, bb} where(like "b%") uppercase\n', '[w] {a, bb} uppercase\n  where like "b%"\n')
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
# ---- the candidate written as a cross is in the signature as it is written (L44-j)
C = '[a] {alpha, beta}\n[b] {gamma, delta}\n[candidate] cross(%s)\n  sep {"", " "}\n'
other('the order of the components of the candidate', C % 'a, b', C % 'b, a')
other('a component of the candidate optional', C % 'a, b', C % 'a?, b')
other('a component of the candidate floating', C % 'a, b', C % 'a, floating(b)')
other('directions both under the candidate', C % 'a, b', C % 'a, b' + '  directions both\n')
# ---- D9: the path of a streamed file is signed as written, so the same file launched from its folder or from another one resumes the same run
D = os.path.join(WORK, 'd9'); os.makedirs(D, exist_ok=True)
open(os.path.join(D, 'words.txt'), 'w').write('alpha\nbeta\n'); open(os.path.join(D, 's.sets'), 'w').write('[w] file(words.txt)\n[n] {1, 2}\n[c] cross(w, n)\n')
def dsig(sets, cwd):
    d = subprocess.run([PROG, '--parse-dump', sets], capture_output=True, text=True, errors='replace', cwd=cwd, timeout=60).stdout
    m = re.search(r'^signature: (\w+)', d, re.M); return m.group(1) if m else None
n += 1; x, y, z = dsig('s.sets', D), dsig(os.path.join('d9', 's.sets'), WORK), dsig(os.path.join(D, 's.sets'), '/')
if not x or not (x == y == z): fails.append('D9: a streamed file signed from its folder, from the folder above and with an absolute path: %s, %s, %s' % (x, y, z))

shutil.rmtree(WORK, ignore_errors=True)
for f in fails: print('FAIL ' + f)
print('t_canon: %d pairs of files, %s' % (n, 'ok' if not fails else '%d failures' % len(fails)))
sys.exit(1 if fails else 0)
