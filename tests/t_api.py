#!/usr/bin/env python3
# Usage: python3 tests/t_api.py          (needs a C compiler: $CC, or cc, gcc, clang; Linux only: fork, and setrlimit to make the memory run out)
# The public interface from a program: tests/api_check.c, built with the sources of this folder, checks the messages, the saved plan, the memory that runs out, and every
# function of the public headers that the tool does not call, with what the header and docs/INTEGRATION.md say it gives (the units, the explanation, the renders, the parallel
# composition, the signatures, the stream, the device, the hash library). Then tests/alloc_check.c: no function asks for memory at every word or candidate.
import os, shutil, subprocess, sys, tempfile
if not sys.platform.startswith('linux'): print('SKIP: tests/api_check.c runs on Linux (fork, and setrlimit to make the memory run out)'); sys.exit(0)
HERE = os.path.dirname(os.path.abspath(__file__)); MOD = os.path.dirname(HERE)
CC = os.environ.get('CC') or next((c for c in ('cc', 'gcc', 'clang') if shutil.which(c)), None)
if not CC: print('SKIP: no C compiler'); sys.exit(0)
d = tempfile.mkdtemp(prefix='api_'); exe = os.path.join(d, 'api_check')
c = subprocess.run([CC, '-O1', '-std=gnu11', '-Wall', '-Wextra', '-I', os.path.join(MOD, 'include'), '-o', exe, os.path.join(MOD, 'src', 'stringmosaic.c'), os.path.join(HERE, 'api_check.c'), '-lm', '-lpthread'], capture_output=True, text=True)
if c.returncode or 'warning' in c.stderr: print('FAIL: tests/api_check.c does not build without warnings:', c.stderr[-800:]); sys.exit(1)
r = subprocess.run([exe, d], capture_output=True, text=True, errors='replace', timeout=600)
print(r.stdout, end='')
a = subprocess.run([CC, '-O1', '-std=gnu11', '-w', '-I', os.path.join(MOD, 'include'), '-o', exe, os.path.join(HERE, 'alloc_check.c'), '-lm', '-lpthread'], capture_output=True, text=True)
if a.returncode: print('FAIL: tests/alloc_check.c does not build:', a.stderr[-800:]); sys.exit(1)
a = subprocess.run([exe, d], capture_output=True, text=True, errors='replace', timeout=600); print(a.stdout, end='')
shutil.rmtree(d, ignore_errors=True)
if a.returncode or 'OK   ' not in a.stdout: print('FAIL: tests/alloc_check.c (exit code %d)' % a.returncode); sys.exit(1)
if r.returncode or 'FAIL' in r.stdout: print('FAIL: tests/api_check.c (exit code %d): %s' % (r.returncode, '; '.join(l[5:] for l in r.stdout.split('\n') if l.startswith('FAIL')) or r.stderr[-400:])); sys.exit(1)
print('\n=== ok: %d checks ===' % (r.stdout + a.stdout).count('OK   '))
