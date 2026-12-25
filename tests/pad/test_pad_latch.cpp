// A player's presses between two looks of the game (src/host/pad_latch.h)
#include "host/pad_latch.h"

#include <cstdio>
#include <cstdlib>
#include <random>

static int g_checks = 0;
#define CHECK(x) (g_checks++, (x) ? void() : (std::printf("%s:%d: %s\n", __FILE__, __LINE__, #x), std::exit(1)))

static void Buttons()
{
    ButtonLatch<uint16_t> b;
    CHECK(b.Take() == 0);
    b.Note(1), CHECK(b.Take() == 1), CHECK(b.Take() == 1); // held: at once, for as long
    b.Note(0), CHECK(b.Take() == 0);                       // let go: at once
    b.Note(4), b.Note(0);                                  // pressed and let go before the game looked
    CHECK(b.Take() == 4), CHECK(b.Take() == 0), CHECK(b.Take() == 0);
    b.Note(4), b.Note(0), b.Note(4), b.Note(0), CHECK(b.Take() == 4), CHECK(b.Take() == 0);
    b.Note(2), CHECK(b.Take() == 2);
    b.Note(0), b.Note(2); // let go and pressed again: a second press
    CHECK(b.Take() == 0), CHECK(b.Take() == 2), CHECK(b.Take() == 2);
    b.Note(3), b.Note(2), CHECK(b.Take() == 3), CHECK(b.Take() == 2); // one tapped while another is held
}

// The game missed a frame: the report with the tap was never read
static void Missed()
{
    ButtonLatch<uint16_t> b;
    b.Note(8), b.Note(0);
    CHECK(b.Take(true) == 8), CHECK(b.Take(false) == 8), CHECK(b.Take(false) == 8), CHECK(b.Take(true) == 0);
    b.Note(8), CHECK(b.Take(true) == 8); // the same with the press in one report, its end in the next
    b.Note(0), CHECK(b.Take(false) == 8), CHECK(b.Take(true) == 0);
    TravelLatch t;
    t.Note(200), t.Note(0);
    CHECK(t.Take(8, true) == 200), CHECK(t.Take(8, false) == 200), CHECK(t.Take(8, true) == 0);
}

// Whatever is pressed, however the looks fall: no press of a button is lost, none is made up, and what is held shows at once
static void Random()
{
    std::mt19937 r(4);
    for (int run = 0; run < 2000; run++)
    {
        ButtonLatch<uint16_t> b;
        int now = 0, had = 0, given = 0;
        for (int look = 0; look < 40; look++)
        {
            for (int k = int(r() % 4); k > 0; k--)
                now ^= 1, b.Note(uint16_t(now));
            const bool used = look == 0 || r() % 4;
            if (used)
                had = given;
            given = b.Take(used);
            if (now != had)
                CHECK(given == now);
            if (given != now) // only for a there and back again
                CHECK(given != had);
        }
        CHECK(b.Take(true) == now || b.Take(true) == now);
    }
}

static void Travel()
{
    TravelLatch t;
    CHECK(t.Take(8) == 0);
    t.Note(120), CHECK(t.Take(8) == 120);
    t.Note(255), t.Note(90), CHECK(t.Take(8) == 90); // held: where it is now, not where it was
    t.Note(3), CHECK(t.Take(8) == 3);
    t.Note(180), t.Note(60), t.Note(0), CHECK(t.Take(8) == 180), CHECK(t.Take(8) == 0);
}

static void Keys()
{
    KeyLatch k;
    CHECK(!k.Take(false, 0, 1000));
    CHECK(k.Take(false, 1005, 1016)), CHECK(!k.Take(false, 0, 1033)); // a tap no look saw
    CHECK(k.Take(true, 1040, 1050)), CHECK(!k.Take(false, 0, 1066));  // held: over as it is let go
    CHECK(k.Take(true, 0, 1083)), CHECK(!k.Take(false, 1080, 1100));  // seen held, the message after it: not pressed again
    CHECK(k.Take(false, 1110, 1116)), CHECK(k.Take(false, 0, 1133, false)), CHECK(!k.Take(false, 0, 1150)); // never read
    KeyLatch wrap; // (the clock starts again after 49 days)
    CHECK(wrap.Take(true, 0, 0xFFFFFFF0u)), CHECK(!wrap.Take(false, 0, 0xFFFFFFF8u)), CHECK(wrap.Take(false, 5, 16));
    KeyLatch late; // a computer on for a month, a key's first press
    CHECK(late.Take(false, 0x90000000u, 0x90000010u));
}

int main()
{
    Buttons(), Missed(), Random(), Travel(), Keys();
    std::printf("pad latch: %d checks passed\n", g_checks);
}
