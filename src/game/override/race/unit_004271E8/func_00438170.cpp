/* compiler: ee-gcc2.96-no-strict-aliasing */
struct E { char p[8]; unsigned char used; unsigned char act; signed char id; char q[5]; };
struct P { unsigned int count; unsigned short cur; char p6; unsigned char flag; char q[8]; E e[1]; };
extern "C" void func_00437E50(void *) throw();
extern "C" void func_00437E98(void *, signed char);
extern "C" void gt4_dbg(const char *, ...);

/* The next song of a play list. GT4 port: the search below never ends where the order has a gap before the next song, or
 * where every song from there on has been played, and a race never starts. The game itself leaves neither, but a list whose
 * unplayed songs have gone from the mp3 folder (gt4_mp3_list) does. Such a round is begun again, with the same songs. */
static void mend(P *p, unsigned int cnt) {
    unsigned int s, i;
    for (s = p->cur; s < cnt; s++) {
        for (i = 0; i < p->count && p->e[i].id != (int)s; i++) {}
        if (i == p->count) break;
        if (p->e[i].used == 0) return;
    }
    gt4_dbg("bgm: the play list has no song at %u of %u, begun again", s, cnt);
    func_00437E98(p, p->p6);
}

extern "C" E *func_00438170(P *p) {
    unsigned int i = 0;
    int cnt = 0;
    E *found = 0;
    unsigned int n = p->count;
    if (n != 0) {
        unsigned char *q = (unsigned char *)p + 0x19;
        do {
            unsigned char a = *q;
            q += 16;
            i++;
            if (a) cnt++;
        } while (i < n);
    }
    if (cnt != 0) {
        p->flag = 0;
        p->cur = p->cur % cnt;
        mend(p, cnt);
    } else {
        p->flag = 1;
    }
    int s0 = p->cur;
    for (;;) {
        if (p->flag != 0) return 0;
        unsigned int m = p->count;
        i = 0;
        if (m != 0) {
            do {
                E *e = &p->e[i];
                if (s0 == e->id) {
                    if (e->used == 0) {
                        e->used = 1;
                        found = e;
                    } else {
                        i = 0;
                        s0++;
                        continue;
                    }
                    s0++;
                    s0 %= cnt;
                    if (s0 == 0) func_00437E50(p);
                    break;
                }
            } while (++i < m);
        }
        if (found != 0) {
            p->cur = s0;
            return found;
        }
    }
}
