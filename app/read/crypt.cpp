// Only what is needed to open PDFs that are locked against editing but not against reading.
#include "crypt.h"

#include <cmath>
#include <cstring>

namespace aoc::crypt {

typedef unsigned char u8;

string md5(string_view s) {
    static const int r[64] = { 7,12,17,22,7,12,17,22,7,12,17,22,7,12,17,22,5,9,14,20,5,9,14,20,5,9,14,20,5,9,14,20,4,11,16,23,4,11,16,23,4,11,16,23,4,11,16,23,6,10,15,21,6,10,15,21,6,10,15,21,6,10,15,21 };
    static uint32_t k[64];
    if (!k[0]) for (int i = 0; i < 64; i++) k[i] = (uint32_t)(int64_t)std::floor(std::fabs(std::sin(i + 1.0)) * 4294967296.0);
    uint32_t h[4] = { 0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476 };
    string m(s);
    m += '\x80';
    while (m.size() % 64 != 56) m += '\0';
    uint64_t bits = (uint64_t)s.size() * 8;
    for (int i = 0; i < 8; i++) m += (char)(bits >> 8 * i);
    for (size_t at = 0; at < m.size(); at += 64) {
        uint32_t w[16];
        for (int i = 0; i < 16; i++) w[i] = (u8)m[at + i * 4] | (u8)m[at + i * 4 + 1] << 8 | (u8)m[at + i * 4 + 2] << 16 | (uint32_t)(u8)m[at + i * 4 + 3] << 24;
        uint32_t a = h[0], b = h[1], c = h[2], d = h[3];
        for (int i = 0; i < 64; i++) {
            uint32_t f; int g;
            if (i < 16) { f = (b & c) | (~b & d); g = i; }
            else if (i < 32) { f = (d & b) | (~d & c); g = (5 * i + 1) % 16; }
            else if (i < 48) { f = b ^ c ^ d; g = (3 * i + 5) % 16; }
            else { f = c ^ (b | ~d); g = 7 * i % 16; }
            uint32_t t = d;
            d = c; c = b;
            uint32_t x = a + f + k[i] + w[g];
            b += x << r[i] | x >> (32 - r[i]);
            a = t;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d;
    }
    string out;
    for (uint32_t x : h) for (int i = 0; i < 4; i++) out += (char)(x >> 8 * i);
    return out;
}

// The constants of SHA-2 are the first bits of cube roots and square roots of primes.
static const uint64_t K512[80] = {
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

string sha256(string_view s) {
    uint32_t h[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
    string m(s);
    m += '\x80';
    while (m.size() % 64 != 56) m += '\0';
    uint64_t bits = (uint64_t)s.size() * 8;
    for (int i = 7; i >= 0; i--) m += (char)(bits >> 8 * i);
    auto ror = [](uint32_t x, int n) { return x >> n | x << (32 - n); };
    for (size_t at = 0; at < m.size(); at += 64) {
        uint32_t w[64], v[8];
        for (int i = 0; i < 16; i++) w[i] = (uint32_t)(u8)m[at + i * 4] << 24 | (u8)m[at + i * 4 + 1] << 16 | (u8)m[at + i * 4 + 2] << 8 | (u8)m[at + i * 4 + 3];
        for (int i = 16; i < 64; i++) w[i] = w[i - 16] + (ror(w[i - 15], 7) ^ ror(w[i - 15], 18) ^ w[i - 15] >> 3) + w[i - 7] + (ror(w[i - 2], 17) ^ ror(w[i - 2], 19) ^ w[i - 2] >> 10);
        memcpy(v, h, sizeof v);
        for (int i = 0; i < 64; i++) {
            uint32_t t1 = v[7] + (ror(v[4], 6) ^ ror(v[4], 11) ^ ror(v[4], 25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + (uint32_t)(K512[i] >> 32) + w[i];
            uint32_t t2 = (ror(v[0], 2) ^ ror(v[0], 13) ^ ror(v[0], 22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
            for (int j = 7; j > 0; j--) v[j] = v[j - 1];
            v[4] += t1;
            v[0] = t1 + t2;
        }
        for (int i = 0; i < 8; i++) h[i] += v[i];
    }
    string out;
    for (uint32_t x : h) for (int i = 3; i >= 0; i--) out += (char)(x >> 8 * i);
    return out;
}

string sha512(string_view s, bool only384) {
    uint64_t h[8] = { 0x6a09e667f3bcc908ULL, 0xbb67ae8584caa73bULL, 0x3c6ef372fe94f82bULL, 0xa54ff53a5f1d36f1ULL, 0x510e527fade682d1ULL, 0x9b05688c2b3e6c1fULL, 0x1f83d9abfb41bd6bULL, 0x5be0cd19137e2179ULL };
    static const uint64_t h384[8] = { 0xcbbb9d5dc1059ed8ULL, 0x629a292a367cd507ULL, 0x9159015a3070dd17ULL, 0x152fecd8f70e5939ULL, 0x67332667ffc00b31ULL, 0x8eb44a8768581511ULL, 0xdb0c2e0d64f98fa7ULL, 0x47b5481dbefa4fa4ULL };
    if (only384) memcpy(h, h384, sizeof h);
    string m(s);
    m += '\x80';
    while (m.size() % 128 != 120) m += '\0';
    uint64_t bits = (uint64_t)s.size() * 8;
    for (int i = 7; i >= 0; i--) m += (char)(bits >> 8 * i);
    auto ror = [](uint64_t x, int n) { return x >> n | x << (64 - n); };
    for (size_t at = 0; at < m.size(); at += 128) {
        uint64_t w[80], v[8];
        for (int i = 0; i < 16; i++) { w[i] = 0; for (int j = 0; j < 8; j++) w[i] = w[i] << 8 | (u8)m[at + i * 8 + j]; }
        for (int i = 16; i < 80; i++) w[i] = w[i - 16] + (ror(w[i - 15], 1) ^ ror(w[i - 15], 8) ^ w[i - 15] >> 7) + w[i - 7] + (ror(w[i - 2], 19) ^ ror(w[i - 2], 61) ^ w[i - 2] >> 6);
        memcpy(v, h, sizeof v);
        for (int i = 0; i < 80; i++) {
            uint64_t t1 = v[7] + (ror(v[4], 14) ^ ror(v[4], 18) ^ ror(v[4], 41)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + K512[i] + w[i];
            uint64_t t2 = (ror(v[0], 28) ^ ror(v[0], 34) ^ ror(v[0], 39)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
            for (int j = 7; j > 0; j--) v[j] = v[j - 1];
            v[4] += t1;
            v[0] = t1 + t2;
        }
        for (int i = 0; i < 8; i++) h[i] += v[i];
    }
    string out;
    for (int k = 0; k < (only384 ? 6 : 8); k++) for (int i = 7; i >= 0; i--) out += (char)(h[k] >> 8 * i);
    return out;
}

string rc4(string_view key, string_view data) {
    u8 s[256];
    for (int i = 0; i < 256; i++) s[i] = (u8)i;
    for (int i = 0, j = 0; i < 256; i++) { j = (j + s[i] + (u8)key[i % key.size()]) & 255; std::swap(s[i], s[j]); }
    string out(data);
    int a = 0, b = 0;
    for (char& c : out) { a = (a + 1) & 255; b = (b + s[a]) & 255; std::swap(s[a], s[b]); c ^= s[(s[a] + s[b]) & 255]; }
    return out;
}

struct Aes {
    u8 box[256], inv[256], round[240];
    int rounds;

    static u8 twice(u8 x) { return (u8)(x << 1 ^ (x & 0x80 ? 0x1b : 0)); }
    static u8 mul(u8 a, u8 b) { u8 r = 0; for (; b; b >>= 1, a = twice(a)) if (b & 1) r ^= a; return r; }

    explicit Aes(string_view key) {
        u8 p = 1, q = 1;
        do {
            p = (u8)(p ^ twice(p));
            q ^= (u8)(q << 1); q ^= (u8)(q << 2); q ^= (u8)(q << 4);
            if (q & 0x80) q ^= 0x09;
            auto rol = [](u8 x, int n) { return (u8)(x << n | x >> (8 - n)); };
            box[p] = (u8)(q ^ rol(q, 1) ^ rol(q, 2) ^ rol(q, 3) ^ rol(q, 4) ^ 0x63);
        } while (p != 1);
        box[0] = 0x63;
        for (int i = 0; i < 256; i++) inv[box[i]] = (u8)i;
        int n = (int)key.size() / 4;
        rounds = n + 6;
        memcpy(round, key.data(), key.size());
        u8 rc = 1;
        for (int i = n; i < 4 * (rounds + 1); i++) {
            u8 t[4];
            memcpy(t, round + 4 * (i - 1), 4);
            if (i % n == 0) { u8 f = t[0]; t[0] = (u8)(box[t[1]] ^ rc); t[1] = box[t[2]]; t[2] = box[t[3]]; t[3] = box[f]; rc = twice(rc); }
            else if (n > 6 && i % n == 4) for (u8& x : t) x = box[x];
            for (int j = 0; j < 4; j++) round[4 * i + j] = round[4 * (i - n) + j] ^ t[j];
        }
    }

    void add(u8* s, int r) const { for (int i = 0; i < 16; i++) s[i] ^= round[16 * r + i]; }

    void decrypt(u8* s) const {
        add(s, rounds);
        for (int r = rounds - 1; r >= 0; r--) {
            u8 t[16];
            for (int c = 0; c < 4; c++) for (int i = 0; i < 4; i++) t[4 * ((c + i) & 3) + i] = inv[s[4 * c + i]];
            memcpy(s, t, 16);
            add(s, r);
            if (r) for (int c = 0; c < 4; c++) {
                u8* x = s + 4 * c; u8 a = x[0], b = x[1], d = x[2], e = x[3];
                x[0] = mul(a, 14) ^ mul(b, 11) ^ mul(d, 13) ^ mul(e, 9);
                x[1] = mul(a, 9) ^ mul(b, 14) ^ mul(d, 11) ^ mul(e, 13);
                x[2] = mul(a, 13) ^ mul(b, 9) ^ mul(d, 14) ^ mul(e, 11);
                x[3] = mul(a, 11) ^ mul(b, 13) ^ mul(d, 9) ^ mul(e, 14);
            }
        }
    }

    void encrypt(u8* s) const {
        add(s, 0);
        for (int r = 1; r <= rounds; r++) {
            u8 t[16];
            for (int c = 0; c < 4; c++) for (int i = 0; i < 4; i++) t[4 * c + i] = box[s[4 * ((c + i) & 3) + i]];
            memcpy(s, t, 16);
            if (r < rounds) for (int c = 0; c < 4; c++) {
                u8* x = s + 4 * c; u8 a = x[0], all = x[0] ^ x[1] ^ x[2] ^ x[3];
                x[0] ^= all ^ twice(x[0] ^ x[1]); x[1] ^= all ^ twice(x[1] ^ x[2]); x[2] ^= all ^ twice(x[2] ^ x[3]); x[3] ^= all ^ twice(x[3] ^ a);
            }
            add(s, r);
        }
    }
};

string aesDecrypt(string_view key, string_view iv, string_view data, bool unpad) {
    Aes aes(key);
    string out(data.substr(0, data.size() & ~size_t(15)));
    u8 last[16], now[16];
    memcpy(last, iv.data(), 16);
    for (size_t i = 0; i < out.size(); i += 16) {
        memcpy(now, &out[i], 16);
        aes.decrypt((u8*)&out[i]);
        for (int j = 0; j < 16; j++) out[i + j] ^= last[j];
        memcpy(last, now, 16);
    }
    if (unpad && !out.empty() && (u8)out.back() >= 1 && (u8)out.back() <= 16) out.resize(out.size() - (u8)out.back());
    return out;
}

string aesEncrypt(string_view key, string_view iv, string_view data) {
    Aes aes(key);
    string out(data);
    u8 last[16];
    memcpy(last, iv.data(), 16);
    for (size_t i = 0; i + 16 <= out.size(); i += 16) {
        for (int j = 0; j < 16; j++) out[i + j] ^= last[j];
        aes.encrypt((u8*)&out[i]);
        memcpy(last, &out[i], 16);
    }
    return out;
}

} // namespace aoc::crypt
