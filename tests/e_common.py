"""What the tests of the apps with -E in their name share: they run in voice_app_host.py's made-up radio (its text is run before this one, in the
same names), which here also keeps an app's bytes as the radio does (one save in 5 s, the last two kept) and takes the page's lines."""
STUB = STUB.replace('EXPORT uint8_t kept[256];', 'EXPORT uint8_t kept[4076];')
STUB = STUB.replace('st = { sizeof st, 1, st_load, st_save, 0 }', 'st = { sizeof st, 2, st_load, st_save, st_cap }')
STUB = STUB.replace('const void *SYS_Feature', 'static uint32_t st_cap(void) { return 4076; }\nconst void *SYS_Feature')
STUB = STUB.replace('kept_key = key; kept_n = n;', 'if (gAppsUptimeMs - last_save < 5000u && kept_saves) return 0; last_save = gAppsUptimeMs; memcpy(old, kept, sizeof old); old_n = kept_n; kept_key = key; kept_n = n;')
STUB = STUB.replace('EXPORT uint32_t kept_key', 'static uint32_t last_save;\nEXPORT uint8_t old[4076]; EXPORT uint32_t old_n;   /* the copy before */\nEXPORT uint32_t kept_key')
STUB = STUB.replace('void MON_Line(const char *s) { (void)s; }', '''EXPORT char said[4096], events[4096];
void MON_Line(const char *s) { strcat(strcat(said, s), "\\n"); }
void MON_Event(const char *k, const char *s) { (void)k; strcat(strcat(events, s), "\\n"); }
bool gTextActive;''')
STUB = '#define REMOTE_ENABLE 1\n' + STUB + '''
EXPORT int sim_cmd(const char *s) { said[0] = 0; return gMonApp && gMonApp(s); }
EXPORT int sim_exit(void) { return key(KEY_ACT_EXIT); }
EXPORT int sim_tick(uint32_t ms_) { int r = 0; while (ms_--) { r = tick(false); pass(1); if (r) return r; } return r; }
EXPORT int sim_star(void) { return KEY_STAR; } EXPORT int sim_hash(void) { return KEY_HASH; } EXPORT int sim_up(void) { return KEY_UP; } EXPORT int sim_down(void) { return KEY_DOWN; }
EXPORT int sim_seal(void) { return s_seal; } EXPORT int sim_nkeys(void) { return s_kp ? s_ks.n : -1; } EXPORT int sim_ui(void) { return s_ku; }
'''


BITS = lambda y: [v >> (7 - i) & 1 for v in y for i in range(8)]
PACK = lambda v: bytes(int(''.join(map(str, (list(v) + [0] * 7)[i:i + 8])), 2) for i in range(0, len(v), 8))
count = lambda plain, f: sum(p in set(f) for p in plain)


def cmd(s):
    ok = L.sim_cmd(s.encode())
    return ctypes.string_at(L.said).decode().split('\n')[:-1] if ok else None



def lines(L):
    L.said, L.events = ctypes.addressof(ctypes.c_char.in_dll(L, 'said')), ctypes.addressof(ctypes.c_char.in_dll(L, 'events'))

def fresh():
    ctypes.c_uint32.in_dll(L, 'kept_n').value = ctypes.c_uint32.in_dll(L, 'kept_saves').value = 0


def golay23w(d):
    r = d << 11
    for i in range(22, 10, -1):
        if r >> i & 1:
            r ^= 0xC75 << (i - 11)
    return d << 11 | r


def ambe(u):
    """an AMBE+2 frame of these 49 bits as sent, 72 bits (dmr_host.py's voice_frame with the bits given)"""
    v = lambda a, z: int(''.join(map(str, u[a:z])), 2)
    c0, c1 = golay23w(v(0, 12)), golay23w(v(12, 24))
    c, mix, p, out = [c0 << 1 | bin(c0).count('1') & 1, c1, v(24, 35), v(35, 49)], 0, 16 * (c0 >> 11), []
    for j in range(22, -1, -1):
        p = (173 * p + 13849) & 0xFFFF
        mix |= (p >> 15) << j
    for i in range(36):
        for w, b_ in ((AW_[i], AX_[i]), (AY_[i], AZ_[i])):
            out.append((c[w] ^ (mix if w == 1 else 0)) >> b_ & 1)
    return out


AW_ = [0, 1] * 11 + [0, 2] * 7
AX_ = [23, 10, 22, 9, 21, 8, 20, 7, 19, 6, 18, 5, 17, 4, 16, 3, 15, 2, 14, 1, 13, 0, 12, 10, 11, 9, 10, 8, 9, 7, 8, 6, 7, 5, 6, 4]
AY_ = [0, 2] * 4 + [0, 3] * 2 + [1, 3] * 12
AZ_ = [5, 3, 4, 2, 3, 1, 2, 0, 1, 13, 0, 12, 22, 11, 21, 10, 20, 9, 19, 8, 18, 7, 17, 6, 16, 5, 15, 4, 14, 3, 13, 2, 12, 1, 11, 0]


def speech(rng, n, seen=[0]):
    """n frames of 49 bits with a pitch of 44 or 45, which the voice's repair holds on to (amend.c), the rest at random, none twice"""
    out = []
    for _ in range(n):
        u = [int(x) for x in rng.integers(0, 2, 49)]
        u[0:4], u[37], u[38] = [0, 1, 0, 1], 1, 0
        out.append(u)
    return out


def keys_test(rng, big, mid, typed_at, small, idmax=0xFFFF, own_id=0x1A2B, F=45000000, noid=False):
    """the list of keys by the page and by the keypad. big, mid: (cipher, bytes of a key) for the page; small: (cipher, its key in hex as the page
    sends it, as typed, the typed one's bytes), typed_at: its place in the keypad's list"""
    own_id = min(own_id, idmax)
    seven = min(7, idmax)
    X, A = '%02X' % big[0], rng.bytes(big[1])
    short, page, keyed, bytes_ = '%02X' % small[0], small[1], small[2], bytes.fromhex(small[3])
    fresh()
    L.sim_new(1, 9, 0)
    signal(L, F, np.zeros(24000, np.int16))
    L.sim_open(F, -1)
    ok = cmd('k') == ['@keys 0 16 saved'] and cmd('k+ %s %X %s home' % (X, seven, A.hex())) == ['@kept'] and cmd('k+ %s %X %s' % (short, own_id, page)) == ['@kept']
    ok &= cmd('k') == ['@key 0 %s %04X HOME' % (X, seven), '@key 1 %s %04X ' % (short, own_id), '@keys 2 16 saving']
    check(ok, 'keys put in by the page and listed, never shown: %s' % cmd('k'))
    h, n = A.hex(), 2 * big[1]
    refused = ['k+ %s 7 %s' % (X, h[:-1]), 'k+ %s 7 %s0' % (X, h), 'k+ %s 7 %s' % (X, '0' * n), 'k+ 9F 7 0011223344556677', 'k+ %s %X %s' % (X, idmax + 1, h), 'k+ ' + X, 'k+', 'k-',
               'k- %s 8' % X, 'k!', 'k! al', 'k+ %s 7 %s' % (X, 'G' * n), 'kx', 'k+ 1%s 7 %s' % (X, h)]
    took = [r for r in refused if cmd(r) is not None]
    check(not took and L.sim_nkeys() == 2, 'refused: too short, too long, all zeros, a cipher it has not, an ID too high, not hex %s' % (took or ''))
    kept = lambda n='kept': bytes((ctypes.c_uint8 * 4076).in_dll(L, n))
    L.sim_tick(12000)
    check(A in kept() and cmd('k')[-1] == '@keys 2 16 saved' and 'saved' in ctypes.string_at(L.events).decode(), 'kept, and the page told')
    check(cmd('k- %s %X' % (X, seven)) == ['@gone'], 'one taken out')
    L.sim_tick(12000)
    check(A not in kept() and A not in kept('old') and bytes.fromhex(page) in kept(), 'gone from both copies the radio keeps')
    Y, one = '%02X' % mid[0], b'\x11' * mid[1]
    for i in range(20 if idmax else 0):
        cmd('k+ %s %X %s' % (Y, i, (rng.bytes(mid[1] - 1) + b'\1').hex()))
    if not idmax:
        check(cmd('k+ %s 0 %s' % (Y, one.hex())) == ['@kept'] and L.sim_nkeys() == 2, 'another cipher\'s beside it')
    check(not idmax or L.sim_nkeys() == 16 and cmd('k+ %s 3F %s' % (Y, one.hex())) == ['@full'] and cmd('k+ %s 0 %s' % (Y, one.hex())) == ['@kept'], 'sixteen at most; one of the same ID is replaced')
    r = L.sim_exit()
    left = L.sim_tick(12000)
    check(r == 0 and left != 0 and one in kept(), 'EXIT waits for the keys to be saved, then leaves')
    L.sim_end()
    L.sim_open(F, -1)
    check(L.sim_nkeys() == (16 if idmax else 2) and cmd('k! all') == ['@gone'] and L.sim_nkeys() == 0, 'there again when opened again; all taken out')
    L.sim_tick(12000)
    check(ctypes.c_uint32.in_dll(L, 'kept_n').value == 4 and ctypes.c_uint32.in_dll(L, 'old_n').value == 4, 'gone from both copies')
    # ---- the keypad: 0, MENU, the cipher, the ID, the key
    P = L.sim_press
    M, D, S, H, U = L.sim_menu(), L.sim_down(), L.sim_star(), L.sim_hash(), L.sim_up()

    def typed(t):
        shift = False
        for c in t:
            v = int(c, 16)
            if (v > 9) != shift:
                P(H)
                shift = not shift
            P(L.sim_key(v - 9 if v > 9 else v))
        if shift:
            P(H)
    P(L.sim_key(0)), P(M)
    for _ in range(typed_at):
        P(D)
    P(M)
    if idmax and not noid:
        typed('%04x' % own_id), P(M)
    typed(keyed[:-2]), P(M)                                  # too short: stays
    stay = L.sim_ui() == 4
    typed(keyed[-2] + ('9' if keyed[-1] != '9' else '8')), P(U), P(D), P(S), typed(keyed[-1]), P(M)   # the last one wrong, up and down, taken off, right
    check(stay and L.sim_nkeys() == 1 and L.sim_ui() == 1 and cmd('k')[0] == '@key 0 %s %04X ' % (short, own_id), 'a key typed on the keypad: %s' % cmd('k')[0])
    L.sim_tick(12000)
    check(bytes_ in kept(), 'and it is the one that was typed')
    P(S)
    n1 = L.sim_nkeys()
    P(D), P(S), P(S)
    check(n1 == 1 and L.sim_nkeys() == 0, '* twice in a row deletes it, once does not')
    L.sim_exit()
    check(L.sim_ui() == 0, 'EXIT back to the app')
    L.sim_end()
