"""The one list of functions that give one string (the same in the sets with `only` and in [@renders]), the words they are tried on and a Python model of each
one for the ASCII words (tests/t_onefn.py; a host compares its renders with them)."""
import hashlib, re
WORDS = ['abc', 'Hello', 'a1B2c3', 'x', 'Ab', 'élan', 'ñandú-Çé', 'ßa', '日本語']
ASCII = [x for x in WORDS if x.isascii()]
FUNCS = ['uppercase', 'lowercase', 'capitalize', 'swapcase', 'reverse', 'deaccent', 'trim', 'mirror', 'double', 'rotate(2)', 'rotate(-1)', 'rotate(5)', 'pad(6, "0")', 'pad(-6, "x")',
         'interleave(2, "-")', 'repeat(2)', 'repeat(3)', 'replace({"a" => "4", "ab" => "<>", "é" => ""})', 'md5', 'sha1', 'sha256', 'sha512']
def py(f, s):                                                          # the Python model (for the ASCII words)
    if f == 'uppercase': return s.upper()
    if f == 'lowercase': return s.lower()
    if f == 'capitalize': return s[:1].upper() + s[1:].lower()
    if f == 'swapcase': return s.swapcase()
    if f == 'reverse': return s[::-1]
    if f == 'deaccent': return s
    if f == 'trim': return re.sub(' +', ' ', s).strip(' ')
    if f == 'mirror': return s + s[::-1]
    if f == 'double': return ''.join(c * 2 for c in s)
    if f.startswith('rotate('):
        k = int(f[7:-1]); n = len(s)
        return s if n < 2 else s[k % n:] + s[:k % n]
    if f.startswith('pad('):
        n = int(f[4:f.index(',')]); c = f[f.index(',') + 1:-1].strip().strip('"'); fill = max(abs(n) - len(s), 0)
        return s + c * fill if n > 0 else c * fill + s
    if f.startswith('repeat('): return s * int(f[7:-1])
    if f.startswith('interleave('):
        k = int(f[11:f.index(',')]); return '-'.join(s[i:i + k] for i in range(0, len(s), k))
    if f.startswith('replace('):                                           # one pass, the longest left side wins (of the same one, the last rule)
        rules = dict(re.findall(r'"([^"]*)" => "([^"]*)"', f)); out = ''; i = 0
        while i < len(s):
            m = max((k for k in rules if s.startswith(k, i)), key=len, default=None)
            if m is None: out += s[i]; i += 1
            else: out += rules[m]; i += len(m)
        return out
    return hashlib.new(f, s.encode()).hexdigest()
