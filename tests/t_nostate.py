#!/usr/bin/env python3
# Usage: python3 tests/t_nostate.py          (needs cc, make and objdump)
# The module must have NO global state: compiled alone (stringmosaic.c), its object file must have no WRITABLE data (.data, .bss, .tdata, .tbss sections
# empty): the only file-level variables are read-only tables. So several contexts (MosaicCtx) in the same process, even in different threads, do not step on each other's toes.
# If the check fails, it lists the writable symbols to move into the context (mosaic_ctx.h). It also checks that the only exported symbols have the mosaic_ prefix, that the
# module reads no variable of the environment, that stringmosaic_hash.h compiles alone, and that the module builds ALONE: its folder copied into an empty one, under another name.
import os, re, shutil, subprocess, sys, tempfile
if not sys.platform.startswith('linux'): print('SKIP: the object file is read as ELF, the module built and its examples run as on Linux'); sys.exit(0)
HERE = os.path.dirname(os.path.abspath(__file__)); SRC = os.path.dirname(HERE)
ALLOW = {'mosaic_tls_cur'}      # the context in use by a thread (mosaic_internal.h): read only when the memory runs out, to send the message through that context
d = tempfile.mkdtemp(prefix='nostato_'); o = os.path.join(d, 'stringmosaic.o')
for opt in ('-O0', '-O2'):
    c = subprocess.run(['cc', opt, '-std=gnu11', '-c', '-o', o, os.path.join(SRC, 'src', 'stringmosaic.c'), '-I' + os.path.join(SRC, 'include')], capture_output=True, text=True)
    if c.returncode: print('build failed:', c.stderr[-400:]); sys.exit(2)
    syms = subprocess.run(['objdump', '-t', o], capture_output=True, text=True).stdout
    bad = []
    for l in syms.split('\n'):
        m = re.match(r'^[0-9a-f]+\s+\S+\s+(?:O\s+)?(\S+)\s+([0-9a-f]+)\s+(\S+)$', l)        # data symbols: section, size, name (thread-local ones have no O flag)
        if m and re.match(r'\.(data|bss|tdata|tbss)(\.|$)', m.group(1)) and not m.group(1).startswith('.data.rel.ro') and m.group(3) not in ALLOW: bad.append((m.group(3), m.group(1)))
    if bad:
        print('FAIL (%s): writable data in the module (it belongs in the context, src/mosaic_ctx.h):' % opt, bad); sys.exit(1)
    print('OK   %s: no writable data' % opt)
# the only symbols the module exports are the public ones, all with the mosaic_ prefix (the rest is static)
nm = subprocess.run(['nm', '-g', '--defined-only', o], capture_output=True, text=True).stdout
extra = [l.split()[-1] for l in nm.strip().split('\n') if l.strip() and not l.split()[-1].startswith('mosaic_')]
if extra: print('FAIL: exported symbols without the mosaic_ prefix (make them static):', extra); sys.exit(1)
print('OK   every exported symbol has the mosaic_ prefix')
# Y13: the module reads no variable of the environment: what a host wants of it goes through the options (MosaicOptions, MosaicTestOptions)
if {'getenv', 'secure_getenv'} & set(subprocess.run(['nm', '-u', o], capture_output=True, text=True).stdout.split()): print('FAIL: the module reads the environment (getenv)'); sys.exit(1)
print('OK   the module reads no variable of the environment')
# Y10: the hash library compiles alone, with the C library only
c = subprocess.run(['cc', '-std=gnu11', '-Wall', '-Wextra', '-Wno-unused-function', '-fsyntax-only', '-x', 'c', os.path.join(SRC, 'include', 'stringmosaic', 'stringmosaic_hash.h')], capture_output=True, text=True)
if c.returncode or c.stderr: print('FAIL: stringmosaic_hash.h does not compile alone:', c.stderr[-400:]); sys.exit(1)
print('OK   stringmosaic_hash.h compiles alone')
# the module alone: a copy of its folder in an empty place, under another name (StringMosaic-main, as the zip of GitHub unpacks it: Y4), must build the library and the tool
# stringmosaic with its Makefile (no header of the program is needed, and nothing depends on the name of the folder)
alone = os.path.join(d, 'alone'); MOD = os.path.join(alone, 'StringMosaic-main'); shutil.copytree(SRC, MOD, ignore=shutil.ignore_patterns('build*'))
ENV = {k: v for k, v in os.environ.items() if k not in ('MAKEFLAGS', 'MFLAGS', 'MAKELEVEL', 'SAN', 'BUILD')}   # (not those of a make that runs this test: make SAN=asan test)
c = subprocess.run(['make', '-s', '-C', MOD], capture_output=True, text=True, env=ENV)
if c.returncode or not all(os.path.exists(os.path.join(MOD, 'build', f)) for f in ('stringmosaic', 'libstringmosaic.a')):
    print('FAIL: the module does not build alone (it still needs something outside its folder):', c.stderr[-600:]); sys.exit(1)
print('OK   the module builds alone with make -C (the tool stringmosaic and the library, in its folder build/)')
# M2b3-d: the Makefile takes the sources from its folder and writes a relative BUILD where make runs (not under the module)
shutil.rmtree(os.path.join(MOD, 'build'))
c = subprocess.run(['make', '-s', '-f', os.path.join('StringMosaic-main', 'Makefile'), 'BUILD=out'], capture_output=True, text=True, cwd=alone, env=ENV)
if c.returncode or not os.path.exists(os.path.join(alone, 'out', 'stringmosaic')) or os.path.exists(os.path.join(MOD, 'out')): print('FAIL: a relative BUILD is not relative to where make runs:', c.stderr[-400:], os.listdir(MOD)); sys.exit(1)
print('OK   with make -f, a relative BUILD is relative to the folder make runs in')
# examples/minimal.c builds with the library alone and prints the candidates
ex = os.path.join(alone, 'minimal'); sets = os.path.join(d, 'm.txt'); open(sets, 'w').write('[a] {x}\n[b] {y}\n[s] {-}\n\n[candidate] cross(a?, b)\n  sep {""}\n  sep [s]\n')
c = subprocess.run(['cc', '-std=gnu11', '-I' + os.path.join(MOD, 'include'), '-o', ex, os.path.join(MOD, 'examples', 'minimal.c'), os.path.join(alone, 'out', 'libstringmosaic.a'), '-lm', '-lpthread'], capture_output=True, text=True)
r = subprocess.run([ex, sets], capture_output=True, text=True) if c.returncode == 0 else None
if not r or r.returncode or sorted(r.stdout.split()) != ['x-y', 'xy', 'y']: print('FAIL: examples/minimal.c', c.stderr[-400:], r and (r.returncode, r.stdout, r.stderr)); sys.exit(1)
print('OK   examples/minimal.c builds with the library alone and lists the candidates')
# Y6: every function of the public headers, the hash library included, is called by the tool or by tests/api_check.c
def code(f): return re.sub(r'/\*.*?\*/|//[^\n]*', ' ', open(os.path.join(SRC, f), encoding='utf-8').read(), flags=re.S)
names = sorted(set(re.findall(r'\b((?:mosaic|mh)_\w+)\s*\(', ''.join(code(os.path.join('include', 'stringmosaic', h)) for h in ('stringmosaic.h', 'stringmosaic_device.h', 'stringmosaic_testing.h', 'stringmosaic_hash.h')))))
calls = code(os.path.join('src', 'stringmosaic_cli.c')) + code(os.path.join('tests', 'api_check.c')); missing = [n for n in names if not re.search(r'\b%s\b' % n, calls)]   # (a compression is called through mh_blocks, mh_agree)
if missing or len(names) < 70: print('FAIL: functions of the public headers that no test calls (the tool, tests/api_check.c):', missing, len(names)); sys.exit(1)
print('OK   the tool and tests/api_check.c call every function of the public headers (%d)' % len(names))
# the generated files of the module are up to date
for g in ('gen_unicode.py', 'gen_device_cl.py'):
    c = subprocess.run([sys.executable, os.path.join(SRC, 'tools', g), '--check'], capture_output=True, text=True)
    if c.returncode: print('FAIL: tools/%s --check:' % g, c.stdout + c.stderr); sys.exit(1)
    if c.stdout.startswith('SKIP'): print(c.stdout.strip())
print('OK   mosaic_unicode.h and mosaic_device_cl.h match their generators')
shutil.rmtree(d, ignore_errors=True)
print('\n=== ok ===')
