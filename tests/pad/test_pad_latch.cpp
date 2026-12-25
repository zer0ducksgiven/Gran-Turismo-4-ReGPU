// A player's presses between two looks of the game (src/host/pad_latch.h)
#include "host/pad_latch.h"

#include <cstdio>
#include <cstdlib>
#include <random>

static int g_checks = 0;
#define CHECK(x) (g_checks++, (x) ? void() : (std::printf("%s:%d: %s\n", __FILE__, __LINE__, #x), std::exit(1)))

static uint32_t t = 1000; // the time: looks are 17 ms apart, a tap is 5 ms long and 40 from the next

template <class Latch> static void Tap(Latch& b, uint16_t button, uint16_t others = 0)
{
    b.Note(uint16_t(others | button), t += 40), b.Note(others, t += 5);
}

static void Buttons()
{
    ButtonLatch<uint16_t> b;
    const auto look = [&b](bool used = true) { return b.Take(t += 17, used); };
    CHECK(look() == 0);
    b.Note(1, t), CHECK(look() == 1), CHECK(look() == 1); // held: at once, for as long
    b.Note(0, t), CHECK(look() == 0);                     // let go: at once
    Tap(b, 4);                                            // pressed and let go before the game looked
    CHECK(look() == 4), CHECK(look() == 0), CHECK(look() == 0);
    Tap(b, 4), Tap(b, 4); // twice, the game standing still meanwhile: two presses
    CHECK(look() == 4), CHECK(look() == 0), CHECK(look() == 4), CHECK(look() == 0), CHECK(look() == 0);
    b.Note(2, t += 20), CHECK(look() == 2);
    b.Note(0, t), b.Note(2, t += 20); // let go and pressed again: a second press
    CHECK(look() == 0), CHECK(look() == 2), CHECK(look() == 2);
    Tap(b, 1, 2), CHECK(look() == 3), CHECK(look() == 2); // one tapped while another is held
    b.Note(0, t), CHECK(look() == 0);
    b.Note(8, t += 20), b.Note(0, t += 2), b.Note(8, t += 2), CHECK(look() == 8), CHECK(look() == 8); // a worn switch: one press
    b.Note(0, t), b.Note(8, t += 2), b.Note(0, t += 2), CHECK(look() == 0), CHECK(look() == 0);
}

// The game missed a frame: the report with the tap was never read
static void Missed()
{
    ButtonLatch<uint16_t> b;
    Tap(b, 8);
    CHECK(b.Take(t, true) == 8), CHECK(b.Take(t, false) == 8), CHECK(b.Take(t, false) == 8), CHECK(b.Take(t, true) == 0);
    b.Note(8, t += 40), CHECK(b.Take(t, true) == 8); // the same with the press in one report, its end in the next
    b.Note(0, t += 5), CHECK(b.Take(t, false) == 8), CHECK(b.Take(t, true) == 0);
    TravelLatch l;
    l.Note(200, t), l.Note(0, t);
    CHECK(l.Take(8, t, true) == 200), CHECK(l.Take(8, t, false) == 200), CHECK(l.Take(8, t, true) == 0);
}

// Nobody looked for a long time (loading): what was pressed then is over, what is held is held
static void Old()
{
    ButtonLatch<uint16_t> b;
    Tap(b, 1), CHECK(b.Take(t += 400) == 1), CHECK(b.Take(t += 17) == 0);
    Tap(b, 1), Tap(b, 1), CHECK(b.Take(t += 600) == 0), CHECK(b.Take(t += 17) == 0);
    Tap(b, 1), CHECK(b.Take(t, true) == 1), CHECK(b.Take(t += 600, false) == 0), CHECK(b.Take(t += 17, true) == 0); // given, never read
    b.Note(1, t += 40), CHECK(b.Take(t += 600) == 1), CHECK(b.Take(t += 17) == 1);
    TravelLatch l;
    l.Note(200, t), l.Note(0, t), CHECK(l.Take(8, t += 600) == 0);
    KeyLatch k;
    k.Press(t), CHECK(!k.Take(false, t += 600));
}

// Whatever is pressed, however the looks fall (up to 160 ms apart, some never used): the game has as many presses as were made, and what is
// held, or let go, shows at the next look
static void Random()
{
    std::mt19937 r(4);
    for (int run = 0; run < 2000; run++)
    {
        ButtonLatch<uint16_t> b;
        int now = 0, had = 0, given = 0, made = 0, seen = 0;
        const auto look = [&](bool used) {
            if (used)
                seen += given && !had, had = given;
            given = b.Take(t += 17, used);
            if (now != had)
                CHECK(given == now);
        };
        for (int n = 0; n < 40; n++)
        {
            for (int k = int(r() % 4); k > 0; k--)
                now ^= 1, made += now, b.Note(uint16_t(now), t += 15 + r() % 40);
            look(r() % 4), look(r() % 4), look(true);
            for (int k = int(r() % 5); k > 0; k--)
                look(true);
        }
        for (int n = 0; n < 12; n++)
            look(true);
        CHECK(given == now), CHECK(seen == made);
    }
}

static void Travel()
{
    TravelLatch l;
    CHECK(l.Take(8, t) == 0);
    l.Note(120, t), CHECK(l.Take(8, t) == 120);
    l.Note(255, t), l.Note(90, t), CHECK(l.Take(8, t) == 90); // held: where it is now, not where it was
    l.Note(3, t), CHECK(l.Take(8, t) == 3);
    l.Note(180, t), l.Note(60, t), l.Note(0, t), CHECK(l.Take(8, t) == 180), CHECK(l.Take(8, t) == 0);
}

static void Keys()
{
    KeyLatch k;
    CHECK(!k.Take(false, 1000));
    k.Press(1005), CHECK(k.Take(false, 1016)), CHECK(!k.Take(false, 1033)); // a tap no look saw
    k.Press(1040), CHECK(k.Take(true, 1050)), CHECK(!k.Take(false, 1066));  // held: over as it is let go
    CHECK(k.Take(true, 1083)), k.Press(1080), CHECK(!k.Take(false, 1100));  // seen held, the message after it: not pressed again
    k.Press(1110), CHECK(k.Take(false, 1116)), CHECK(k.Take(false, 1133, false)), CHECK(!k.Take(false, 1150)); // never read
    k.Press(1160), k.Press(1240), CHECK(k.Take(false, 1300)), CHECK(!k.Take(false, 1316)), CHECK(k.Take(false, 1333)), CHECK(!k.Take(false, 1350)); // twice
    KeyLatch wrap; // (the clock starts again after 49 days)
    CHECK(wrap.Take(true, 0xFFFFFFF0u)), CHECK(!wrap.Take(false, 0xFFFFFFF8u)), wrap.Press(5), CHECK(wrap.Take(false, 16));
    KeyLatch late; // a computer on for a month, a key's first press
    late.Press(0x90000000u), CHECK(late.Take(false, 0x90000010u));
}

int main()
{
    Buttons(), Missed(), Old(), Random(), Travel(), Keys();
    std::printf("pad latch: %d checks passed\n", g_checks);
}
