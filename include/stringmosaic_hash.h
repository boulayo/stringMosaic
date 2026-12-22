/* stringmosaic_hash.h - the hash library of StringMosaic, a PUBLIC component of its own: MD5 (RFC 1321), SHA-1, SHA-256 and SHA-512 (FIPS 180-4), the compression of one
 * block into its state and the digest of a whole text with no allocation (the whole blocks are read in place, the padded tail is built in a local buffer). SHA-1 and SHA-256
 * also on the SHA instructions of x86 CPUs, chosen once by mh_cpu. It needs only the C library, nothing else of the module: the module includes it, and so does a host that
 * wants the same hashes. Header only: every function is static, so the compressions are compiled, and can be inlined, where they are called. */
#ifndef STRINGMOSAIC_HASH_H
#define STRINGMOSAIC_HASH_H
#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef void (*MhBlockFn)(void *st, const uint8_t *blk);      /* the compression of one block into the state st */
typedef struct MhCpu { MhBlockFn sha256, sha1; } MhCpu;      /* the compressions in use, chosen once by mh_cpu (the module keeps them in each context) */

/* ---- SHA-256: the portable compression (unrolled rounds) and the one on the SHA instructions of x86 CPUs (Intel from Ice Lake, AMD from Zen) ---- */
static const uint32_t MH_K256[64] = {
    0x428a2f98u,0x71374491u,0xb5c0fbcfu,0xe9b5dba5u,0x3956c25bu,0x59f111f1u,0x923f82a4u,0xab1c5ed5u,0xd807aa98u,0x12835b01u,0x243185beu,0x550c7dc3u,0x72be5d74u,0x80deb1feu,0x9bdc06a7u,0xc19bf174u,
    0xe49b69c1u,0xefbe4786u,0x0fc19dc6u,0x240ca1ccu,0x2de92c6fu,0x4a7484aau,0x5cb0a9dcu,0x76f988dau,0x983e5152u,0xa831c66du,0xb00327c8u,0xbf597fc7u,0xc6e00bf3u,0xd5a79147u,0x06ca6351u,0x14292967u,
    0x27b70a85u,0x2e1b2138u,0x4d2c6dfcu,0x53380d13u,0x650a7354u,0x766a0abbu,0x81c2c92eu,0x92722c85u,0xa2bfe8a1u,0xa81a664bu,0xc24b8b70u,0xc76c51a3u,0xd192e819u,0xd6990624u,0xf40e3585u,0x106aa070u,
    0x19a4c116u,0x1e376c08u,0x2748774cu,0x34b0bcb5u,0x391c0cb3u,0x4ed8aa4au,0x5b9cca4fu,0x682e6ff3u,0x748f82eeu,0x78a5636fu,0x84c87814u,0x8cc70208u,0x90befffau,0xa4506cebu,0xbef9a3f7u,0xc67178f2u };
static const uint32_t MH_H256[8] = { 0x6a09e667u,0xbb67ae85u,0x3c6ef372u,0xa54ff53au,0x510e527fu,0x9b05688cu,0x1f83d9abu,0x5be0cd19u };
#define MH_ROTR(x, n) (((x) >> (n)) | ((x) << (32 - (n))))
#define MH_BS0(x) (MH_ROTR(x, 2) ^ MH_ROTR(x, 13) ^ MH_ROTR(x, 22))
#define MH_BS1(x) (MH_ROTR(x, 6) ^ MH_ROTR(x, 11) ^ MH_ROTR(x, 25))
#define MH_SS0(x) (MH_ROTR(x, 7) ^ MH_ROTR(x, 18) ^ ((x) >> 3))
#define MH_SS1(x) (MH_ROTR(x, 17) ^ MH_ROTR(x, 19) ^ ((x) >> 10))
#define MH_CH(x, y, z) ((z) ^ ((x) & ((y) ^ (z))))
#define MH_MAJ(x, y, z) (((x) & (y)) | ((z) & ((x) | (y))))
#define MH_RND(a, b, c, d, e, f, g, h, i) \
    t1 = h + MH_BS1(e) + MH_CH(e, f, g) + MH_K256[i] + w[i]; t2 = MH_BS0(a) + MH_MAJ(a, b, c); d += t1; h = t1 + t2;
static void mh_sha256_block_c(void *vs, const uint8_t *blk) {
    uint32_t *st = (uint32_t *)vs, w[64], a, b, c, d, e, f, g, h, t1, t2;
    int i;
    for (i = 0; i < 16; i++) w[i] = ((uint32_t)blk[4*i] << 24) | ((uint32_t)blk[4*i+1] << 16) | ((uint32_t)blk[4*i+2] << 8) | (uint32_t)blk[4*i+3];
    for (i = 16; i < 64; i++) w[i] = MH_SS1(w[i-2]) + w[i-7] + MH_SS0(w[i-15]) + w[i-16];
    a = st[0]; b = st[1]; c = st[2]; d = st[3]; e = st[4]; f = st[5]; g = st[6]; h = st[7];
    for (i = 0; i < 64; i += 8) {
        MH_RND(a, b, c, d, e, f, g, h, i);     MH_RND(h, a, b, c, d, e, f, g, i + 1);
        MH_RND(g, h, a, b, c, d, e, f, i + 2); MH_RND(f, g, h, a, b, c, d, e, i + 3);
        MH_RND(e, f, g, h, a, b, c, d, i + 4); MH_RND(d, e, f, g, h, a, b, c, i + 5);
        MH_RND(c, d, e, f, g, h, a, b, i + 6); MH_RND(b, c, d, e, f, g, h, a, i + 7);
    }
    st[0] += a; st[1] += b; st[2] += c; st[3] += d; st[4] += e; st[5] += f; st[6] += g; st[7] += h;
}
#if (defined(__x86_64__) || defined(__i386__)) && (defined(__GNUC__) || defined(__clang__))
#define MH_HAVE_SHANI 1
#include <immintrin.h>
#include <cpuid.h>
__attribute__((target("sha,sse4.1,ssse3")))
static void mh_sha256_block_ni(void *vs, const uint8_t *blk) {
    uint32_t *st = (uint32_t *)vs;
    const __m128i MASK = _mm_set_epi64x(0x0c0d0e0f08090a0bULL, 0x0405060700010203ULL);
    __m128i TMP = _mm_loadu_si128((const __m128i *)&st[0]);
    __m128i S1  = _mm_loadu_si128((const __m128i *)&st[4]);
    TMP = _mm_shuffle_epi32(TMP, 0xB1);            /* CDAB */
    S1  = _mm_shuffle_epi32(S1, 0x1B);             /* EFGH reversed */
    __m128i S0 = _mm_alignr_epi8(TMP, S1, 8);      /* ABEF */
    S1 = _mm_blend_epi16(S1, TMP, 0xF0);           /* CDGH */
    const __m128i ABEF = S0, CDGH = S1;
    __m128i W[4], MSG;
    W[0] = _mm_shuffle_epi8(_mm_loadu_si128((const __m128i *)(blk +  0)), MASK);
    W[1] = _mm_shuffle_epi8(_mm_loadu_si128((const __m128i *)(blk + 16)), MASK);
    W[2] = _mm_shuffle_epi8(_mm_loadu_si128((const __m128i *)(blk + 32)), MASK);
    W[3] = _mm_shuffle_epi8(_mm_loadu_si128((const __m128i *)(blk + 48)), MASK);
#pragma GCC unroll 16
    for (int i = 0; i < 16; i++) {
        if (i >= 4) {
            __m128i t = _mm_sha256msg1_epu32(W[i & 3], W[(i + 1) & 3]);
            t = _mm_add_epi32(t, _mm_alignr_epi8(W[(i + 3) & 3], W[(i + 2) & 3], 4));
            W[i & 3] = _mm_sha256msg2_epu32(t, W[(i + 3) & 3]);
        }
        MSG = _mm_add_epi32(W[i & 3], _mm_loadu_si128((const __m128i *)&MH_K256[4 * i]));
        S1 = _mm_sha256rnds2_epu32(S1, S0, MSG);
        MSG = _mm_shuffle_epi32(MSG, 0x0E);
        S0 = _mm_sha256rnds2_epu32(S0, S1, MSG);
    }
    S0 = _mm_add_epi32(S0, ABEF); S1 = _mm_add_epi32(S1, CDGH);
    TMP = _mm_shuffle_epi32(S0, 0x1B);             /* FEBA */
    S1  = _mm_shuffle_epi32(S1, 0xB1);             /* DCHG */
    S0  = _mm_blend_epi16(TMP, S1, 0xF0);          /* DCBA */
    S1  = _mm_alignr_epi8(S1, TMP, 8);             /* HGFE */
    _mm_storeu_si128((__m128i *)&st[0], S0);
    _mm_storeu_si128((__m128i *)&st[4], S1);
}
static int mh_have_shani(void) {      /* CPUID: Clang older than 19 does not know the name "sha" in __builtin_cpu_supports */
    unsigned a = 0, b = 0, c = 0, d = 0;
    if (!__get_cpuid(1, &a, &b, &c, &d) || !((c >> 9) & 1) || !((c >> 19) & 1)) return 0;     /* ssse3, sse4.1 */
    if (__get_cpuid_max(0, 0) < 7) return 0;
    __cpuid_count(7, 0, a, b, c, d); return (int)((b >> 29) & 1);                                  /* sha */
}
#endif
/* SHA-256 of any buffer -> 32 bytes, with the compression chosen in c */
static void mh_sha256(const MhCpu *c, const uint8_t *m, size_t n, uint8_t out[32]) {
    uint32_t st[8]; uint8_t tail[128]; size_t i = 0, r, total; int k;
    memcpy(st, MH_H256, sizeof st);
    for (; i + 64 <= n; i += 64) c->sha256(st, m + i);
    r = n - i; memcpy(tail, m + i, r); tail[r++] = 0x80;
    total = (r <= 56) ? 64 : 128;
    memset(tail + r, 0, total - r);
    { uint64_t bits = (uint64_t)n * 8; for (k = 0; k < 8; k++) tail[total - 1 - k] = (uint8_t)(bits >> (8 * k)); }
    c->sha256(st, tail);
    if (total == 128) c->sha256(st, tail + 64);
    for (k = 0; k < 8; k++) { out[4*k] = (uint8_t)(st[k] >> 24); out[4*k+1] = (uint8_t)(st[k] >> 16); out[4*k+2] = (uint8_t)(st[k] >> 8); out[4*k+3] = (uint8_t)st[k]; }
}

/* feeds fn with the blocks of the message: the whole ones in place, then the padded tail (0x80, zeros, the bit length in lenbytes bytes, big or little endian) */
static void mh_blocks(const uint8_t *msg, size_t len, size_t bs, int lenbytes, int big, MhBlockFn fn, void *st) {
    size_t full = len / bs; for (size_t i = 0; i < full; i++) fn(st, msg + i * bs);
    uint8_t t[256]; size_t rest = len - full * bs, nt = (rest + 1 + (size_t)lenbytes > bs) ? 2 * bs : bs;
    memset(t, 0, nt); memcpy(t, msg + full * bs, rest); t[rest] = 0x80;
    uint64_t bits = (uint64_t)len * 8;
    for (int i = 0; i < 8; i++) { if (big) t[nt - 1 - (size_t)i] = (uint8_t)(bits >> (8 * i)); else t[nt - (size_t)lenbytes + (size_t)i] = (uint8_t)(bits >> (8 * i)); }
    for (size_t o = 0; o < nt; o += bs) fn(st, t + o);
}

static const uint32_t MH_MD5K[64] = {
    0xd76aa478,0xe8c7b756,0x242070db,0xc1bdceee,0xf57c0faf,0x4787c62a,0xa8304613,0xfd469501,0x698098d8,0x8b44f7af,0xffff5bb1,0x895cd7be,0x6b901122,0xfd987193,0xa679438e,0x49b40821,
    0xf61e2562,0xc040b340,0x265e5a51,0xe9b6c7aa,0xd62f105d,0x02441453,0xd8a1e681,0xe7d3fbc8,0x21e1cde6,0xc33707d6,0xf4d50d87,0x455a14ed,0xa9e3e905,0xfcefa3f8,0x676f02d9,0x8d2a4c8a,
    0xfffa3942,0x8771f681,0x6d9d6122,0xfde5380c,0xa4beea44,0x4bdecfa9,0xf6bb4b60,0xbebfbc70,0x289b7ec6,0xeaa127fa,0xd4ef3085,0x04881d05,0xd9d4d039,0xe6db99e5,0x1fa27cf8,0xc4ac5665,
    0xf4292244,0x432aff97,0xab9423a7,0xfc93a039,0x655b59c3,0x8f0ccc92,0xffeff47d,0x85845dd1,0x6fa87e4f,0xfe2ce6e0,0xa3014314,0x4e0811a1,0xf7537e82,0xbd3af235,0x2ad7d2bb,0xeb86d391 };
static const uint8_t MH_MD5S[64] = { 7,12,17,22,7,12,17,22,7,12,17,22,7,12,17,22, 5,9,14,20,5,9,14,20,5,9,14,20,5,9,14,20, 4,11,16,23,4,11,16,23,4,11,16,23,4,11,16,23, 6,10,15,21,6,10,15,21,6,10,15,21,6,10,15,21 };
static void mh_md5_block(void *vs, const uint8_t *p) {
    uint32_t *h = (uint32_t *)vs, M[16];
    for (int i = 0; i < 16; i++) M[i] = (uint32_t)p[4*i] | ((uint32_t)p[4*i+1] << 8) | ((uint32_t)p[4*i+2] << 16) | ((uint32_t)p[4*i+3] << 24);
    uint32_t A = h[0], B = h[1], C = h[2], D = h[3];
    for (int i = 0; i < 64; i++) {
        uint32_t F; int g;
        if (i < 16)      { F = (B & C) | (~B & D); g = i; }
        else if (i < 32) { F = (D & B) | (~D & C); g = (5*i + 1) & 15; }
        else if (i < 48) { F = B ^ C ^ D;          g = (3*i + 5) & 15; }
        else             { F = C ^ (B | ~D);       g = (7*i) & 15; }
        F = F + A + MH_MD5K[i] + M[g]; A = D; D = C; C = B; B = B + ((F << MH_MD5S[i]) | (F >> (32 - MH_MD5S[i])));
    }
    h[0] += A; h[1] += B; h[2] += C; h[3] += D;
}
static const uint32_t MH_HMD5[4] = { 0x67452301u, 0xefcdab89u, 0x98badcfeu, 0x10325476u };
static void mh_md5(const uint8_t *msg, size_t len, uint8_t out[16]) {
    uint32_t h[4]; memcpy(h, MH_HMD5, sizeof h);
    mh_blocks(msg, len, 64, 8, 0, mh_md5_block, h);
    for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) out[4*i + j] = (uint8_t)(h[i] >> (8 * j));
}

/* ---- SHA-1: the portable compression and the one on the SHA instructions (sha1rnds4 does four rounds, sha1nexte the next e, sha1msg1/sha1msg2 the message schedule) ---- */
static const uint32_t MH_H1[5] = { 0x67452301u, 0xEFCDAB89u, 0x98BADCFEu, 0x10325476u, 0xC3D2E1F0u };
static void mh_sha1_block_c(void *vs, const uint8_t *p) {
    uint32_t *h = (uint32_t *)vs, w[80], a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
    for (int i = 0; i < 16; i++) w[i] = ((uint32_t)p[4*i] << 24) | ((uint32_t)p[4*i+1] << 16) | ((uint32_t)p[4*i+2] << 8) | p[4*i+3];
    for (int i = 16; i < 80; i++) { uint32_t x = w[i-3] ^ w[i-8] ^ w[i-14] ^ w[i-16]; w[i] = (x << 1) | (x >> 31); }
    for (int i = 0; i < 80; i++) {
        uint32_t f, k;
        if (i < 20)      { f = (b & c) | (~b & d);          k = 0x5A827999u; }
        else if (i < 40) { f = b ^ c ^ d;                   k = 0x6ED9EBA1u; }
        else if (i < 60) { f = (b & c) | (b & d) | (c & d); k = 0x8F1BBCDCu; }
        else             { f = b ^ c ^ d;                   k = 0xCA62C1D6u; }
        uint32_t t = ((a << 5) | (a >> 27)) + f + e + k + w[i]; e = d; d = c; c = (b << 30) | (b >> 2); b = a; a = t;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e;
}
#ifdef MH_HAVE_SHANI
__attribute__((target("sha,sse4.1,ssse3")))
static void mh_sha1_block_ni(void *vs, const uint8_t *p) {
    uint32_t *h = (uint32_t *)vs;
    const __m128i MASK = _mm_set_epi64x(0x0001020304050607ULL, 0x08090a0b0c0d0e0fULL);        /* big-endian words, the first one in the top lane */
    const __m128i ABCD0 = _mm_shuffle_epi32(_mm_loadu_si128((const __m128i *)h), 0x1B), E0 = _mm_set_epi32((int)h[4], 0, 0, 0);
    __m128i ABCD = ABCD0, E = E0, prev = ABCD0, W[4];
#pragma GCC unroll 20
    for (int i = 0; i < 20; i++) {                    /* rounds 4i..4i+3; the words 4i..4i+3 of the schedule come from the 16 before them */
        if (i < 4) W[i] = _mm_shuffle_epi8(_mm_loadu_si128((const __m128i *)(p + 16 * i)), MASK);
        else W[i & 3] = _mm_sha1msg2_epu32(_mm_xor_si128(_mm_sha1msg1_epu32(W[i & 3], W[(i + 1) & 3]), W[(i + 2) & 3]), W[(i + 3) & 3]);
        E = i ? _mm_sha1nexte_epu32(prev, W[i & 3]) : _mm_add_epi32(E, W[0]);
        prev = ABCD;
        switch (i / 5) {                              /* the function and the constant of the round: an immediate */
        case 0:  ABCD = _mm_sha1rnds4_epu32(ABCD, E, 0); break;
        case 1:  ABCD = _mm_sha1rnds4_epu32(ABCD, E, 1); break;
        case 2:  ABCD = _mm_sha1rnds4_epu32(ABCD, E, 2); break;
        default: ABCD = _mm_sha1rnds4_epu32(ABCD, E, 3); break;
        }
    }
    E = _mm_sha1nexte_epu32(prev, E0); ABCD = _mm_add_epi32(ABCD, ABCD0);
    _mm_storeu_si128((__m128i *)h, _mm_shuffle_epi32(ABCD, 0x1B)); h[4] = (uint32_t)_mm_extract_epi32(E, 3);
}
#endif
static void mh_sha1(const MhCpu *c, const uint8_t *msg, size_t len, uint8_t out[20]) {
    uint32_t h[5]; memcpy(h, MH_H1, sizeof h);
    mh_blocks(msg, len, 64, 8, 1, c->sha1, h);
    for (int i = 0; i < 5; i++) for (int j = 0; j < 4; j++) out[4*i + j] = (uint8_t)(h[i] >> (24 - 8 * j));
}

static const uint64_t MH_K512[80] = {
    0x428a2f98d728ae22ULL,0x7137449123ef65cdULL,0xb5c0fbcfec4d3b2fULL,0xe9b5dba58189dbbcULL,0x3956c25bf348b538ULL,0x59f111f1b605d019ULL,0x923f82a4af194f9bULL,0xab1c5ed5da6d8118ULL,
    0xd807aa98a3030242ULL,0x12835b0145706fbeULL,0x243185be4ee4b28cULL,0x550c7dc3d5ffb4e2ULL,0x72be5d74f27b896fULL,0x80deb1fe3b1696b1ULL,0x9bdc06a725c71235ULL,0xc19bf174cf692694ULL,
    0xe49b69c19ef14ad2ULL,0xefbe4786384f25e3ULL,0x0fc19dc68b8cd5b5ULL,0x240ca1cc77ac9c65ULL,0x2de92c6f592b0275ULL,0x4a7484aa6ea6e483ULL,0x5cb0a9dcbd41fbd4ULL,0x76f988da831153b5ULL,
    0x983e5152ee66dfabULL,0xa831c66d2db43210ULL,0xb00327c898fb213fULL,0xbf597fc7beef0ee4ULL,0xc6e00bf33da88fc2ULL,0xd5a79147930aa725ULL,0x06ca6351e003826fULL,0x142929670a0e6e70ULL,
    0x27b70a8546d22ffcULL,0x2e1b21385c26c926ULL,0x4d2c6dfc5ac42aedULL,0x53380d139d95b3dfULL,0x650a73548baf63deULL,0x766a0abb3c77b2a8ULL,0x81c2c92e47edaee6ULL,0x92722c851482353bULL,
    0xa2bfe8a14cf10364ULL,0xa81a664bbc423001ULL,0xc24b8b70d0f89791ULL,0xc76c51a30654be30ULL,0xd192e819d6ef5218ULL,0xd69906245565a910ULL,0xf40e35855771202aULL,0x106aa07032bbd1b8ULL,
    0x19a4c116b8d2d0c8ULL,0x1e376c085141ab53ULL,0x2748774cdf8eeb99ULL,0x34b0bcb5e19b48a8ULL,0x391c0cb3c5c95a63ULL,0x4ed8aa4ae3418acbULL,0x5b9cca4f7763e373ULL,0x682e6ff3d6b2b8a3ULL,
    0x748f82ee5defb2fcULL,0x78a5636f43172f60ULL,0x84c87814a1f0ab72ULL,0x8cc702081a6439ecULL,0x90befffa23631e28ULL,0xa4506cebde82bde9ULL,0xbef9a3f7b2c67915ULL,0xc67178f2e372532bULL,
    0xca273eceea26619cULL,0xd186b8c721c0c207ULL,0xeada7dd6cde0eb1eULL,0xf57d4f7fee6ed178ULL,0x06f067aa72176fbaULL,0x0a637dc5a2c898a6ULL,0x113f9804bef90daeULL,0x1b710b35131c471bULL,
    0x28db77f523047d84ULL,0x32caab7b40c72493ULL,0x3c9ebe0a15c9bebcULL,0x431d67c49c100d4cULL,0x4cc5d4becb3e42b6ULL,0x597f299cfc657e2aULL,0x5fcb6fab3ad6faecULL,0x6c44198c4a475817ULL };
#define MH_R64(x, n) (((x) >> (n)) | ((x) << (64 - (n))))
static void mh_sha512_block(void *vs, const uint8_t *p) {
    uint64_t *h = (uint64_t *)vs, w[80], a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
    for (int i = 0; i < 16; i++) { uint64_t v = 0; for (int j = 0; j < 8; j++) v = (v << 8) | p[8*i + j]; w[i] = v; }
    for (int i = 16; i < 80; i++) {
        uint64_t s0 = MH_R64(w[i-15], 1) ^ MH_R64(w[i-15], 8) ^ (w[i-15] >> 7), s1 = MH_R64(w[i-2], 19) ^ MH_R64(w[i-2], 61) ^ (w[i-2] >> 6);
        w[i] = w[i-16] + s0 + w[i-7] + s1;
    }
    for (int i = 0; i < 80; i++) {
        uint64_t S1 = MH_R64(e, 14) ^ MH_R64(e, 18) ^ MH_R64(e, 41), ch = (e & f) ^ (~e & g), t1 = hh + S1 + ch + MH_K512[i] + w[i];
        uint64_t S0 = MH_R64(a, 28) ^ MH_R64(a, 34) ^ MH_R64(a, 39), mj = (a & b) ^ (a & c) ^ (b & c), t2 = S0 + mj;
        hh = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
}
static const uint64_t MH_H512[8] = { 0x6a09e667f3bcc908ULL,0xbb67ae8584caa73bULL,0x3c6ef372fe94f82bULL,0xa54ff53a5f1d36f1ULL,0x510e527fade682d1ULL,0x9b05688c2b3e6c1fULL,0x1f83d9abfb41bd6bULL,0x5be0cd19137e2179ULL };
static void mh_sha512(const uint8_t *msg, size_t len, uint8_t out[64]) {
    uint64_t h[8]; memcpy(h, MH_H512, sizeof h);
    mh_blocks(msg, len, 128, 16, 1, mh_sha512_block, h);
    for (int i = 0; i < 8; i++) for (int j = 0; j < 8; j++) out[8*i + j] = (uint8_t)(h[i] >> (56 - 8 * j));
}

/* ---- the choice, once: the SHA instructions when the CPU has them and they give the same states as the portable code; the portable code with portable = 1 (for a CPU or
 * a virtual machine that stops with "illegal instruction") and on other CPUs and compilers ---- */
#ifdef MH_HAVE_SHANI
static int mh_agree(MhBlockFn fast, MhBlockFn ref, const uint32_t *init, size_t bytes) {     /* the self-test: the same state after two blocks of varied bytes */
    uint32_t a[8], b[8]; uint8_t blk[64];
    for (int i = 0; i < 64; i++) blk[i] = (uint8_t)(i * 37 + 11);
    memcpy(a, init, bytes); memcpy(b, init, bytes); fast(a, blk); ref(b, blk); fast(a, blk); ref(b, blk);
    return memcmp(a, b, bytes) == 0;
}
#endif
static MhCpu mh_cpu(int portable) {
    MhCpu c = { mh_sha256_block_c, mh_sha1_block_c };
    if (portable) return c;
#ifdef MH_HAVE_SHANI
    if (mh_have_shani()) {
        if (mh_agree(mh_sha256_block_ni, mh_sha256_block_c, MH_H256, 32)) c.sha256 = mh_sha256_block_ni;
        if (mh_agree(mh_sha1_block_ni, mh_sha1_block_c, MH_H1, 20)) c.sha1 = mh_sha1_block_ni;
    }
#endif
    return c;
}

/* the lowercase hexadecimal of the dl bytes d into hx, NUL-terminated; returns its length */
static int mh_hex(const uint8_t *d, int dl, char *hx) {
    static const char *const dg = "0123456789abcdef";
    for (int i = 0; i < dl; i++) { hx[2*i] = dg[d[i] >> 4]; hx[2*i + 1] = dg[d[i] & 15]; }
    hx[2 * dl] = 0; return 2 * dl;
}
/* the lowercase hexadecimal digest of s with the hash kind (1 sha256, 2 md5, 3 sha1, 4 sha512: MOSAIC_HASH_* of stringmosaic.h) into hx (at least 129 bytes), with the compressions of c; returns the length */
static inline int mosaic_hash_hex(const MhCpu *c, int kind, const char *s, size_t n, char *hx) {
    uint8_t d[64]; int dl;
    switch (kind) {
    case 2:  mh_md5((const uint8_t *)s, n, d); dl = 16; break;
    case 3:  mh_sha1(c, (const uint8_t *)s, n, d); dl = 20; break;
    case 4:  mh_sha512((const uint8_t *)s, n, d); dl = 64; break;
    default: mh_sha256(c, (const uint8_t *)s, n, d); dl = 32; break;
    }
    return mh_hex(d, dl, hx);
}
#endif
