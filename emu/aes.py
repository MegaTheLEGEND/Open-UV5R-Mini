"""AES-128, one block (FIPS-197), for the model of the AC695N's AES block (src/driver/aes.c) and the tests."""


def _sbox():
    p = q = 1
    s = [0] * 256
    while True:
        p = p ^ (p << 1) & 255 ^ (0x1B if p & 128 else 0)
        q ^= q << 1
        q ^= q << 2
        q ^= q << 4
        q &= 255
        if q & 128:
            q ^= 9
        x = q
        for k in range(1, 5):
            x ^= (q << k | q >> (8 - k)) & 255
        s[p] = x ^ 0x63
        if p == 1:
            break
    s[0] = 0x63
    return s


S = _sbox()


def _x(a):
    return (a << 1) & 255 ^ (0x1B if a & 128 else 0)


def encrypt(key, block):
    w = [list(key[i:i + 4]) for i in range(0, 16, 4)]
    r = 1
    for i in range(4, 44):
        t = w[i - 1]
        if i % 4 == 0:
            t = [S[b] for b in t[1:] + t[:1]]
            t[0] ^= r
            r = _x(r)
        w.append([a ^ b for a, b in zip(w[i - 4], t)])
    k = [sum(w[i:i + 4], []) for i in range(0, 44, 4)]
    s = [a ^ b for a, b in zip(block, k[0])]
    for n in range(1, 11):
        s = [S[s[(i + 4 * (i % 4)) % 16]] for i in range(16)]
        if n < 10:
            m = []
            for c in range(0, 16, 4):
                a = s[c:c + 4]
                t = a[0] ^ a[1] ^ a[2] ^ a[3]
                m += [a[i] ^ t ^ _x(a[i] ^ a[(i + 1) % 4]) for i in range(4)]
            s = m
        s = [a ^ b for a, b in zip(s, k[n])]
    return bytes(s)


if __name__ == '__main__':
    assert encrypt(bytes(range(16)), bytes(i * 17 for i in range(16))).hex() == '69c4e0d86a7b0430d8cdb78070b4c55a'
    assert encrypt(bytes.fromhex('4C68384139F574D836BCF34E9DFB01BF'), bytes.fromhex('0213243546576879acbdcedfe0f10213')).hex() \
        == '99ad1b5226a37e3e058e3b8e27c2c666'
    print('ok')
