#pragma once
// A player's presses between two looks of the game. It looks once a frame; a controller says what it does up to a thousand
// times a second. A button pressed and let go in between was never pressed for the game: here it is, for one look (and one
// let go and pressed again was let go for one). A look the game never used (a frame it missed: the next report came first) is
// not one: Take(false) gives what is due again. What is held is what is held: nothing here comes later than it did.
#include <algorithm>
#include <cstdint>

template <class Bits> class ButtonLatch
{
public:
    void Note(Bits buttons) { m_moved |= Bits(m_now ^ buttons), m_now = buttons; }
    // used: the game used what the last call gave
    Bits Take(bool used = true)
    {
        if (used)
            m_base = m_given, m_due = 0;
        m_due |= m_moved, m_moved = 0;
        // moved, and yet as the game last had it: there and back again
        return m_given = Bits(m_now ^ (m_due & Bits(~(m_now ^ m_base))));
    }

private:
    Bits m_now = 0, m_given = 0;
    Bits m_base = 0;             // as the game last had it
    Bits m_due = 0, m_moved = 0; // what moved since then: until the last look, after it
};

// A trigger's travel: one pulled and let go between two looks was pulled as far as it went. rest: up to there it is let go
class TravelLatch
{
public:
    void Note(uint8_t travel) { m_now = travel, m_peak = std::max(m_peak, travel); }
    uint8_t Take(uint8_t rest, bool used = true)
    {
        if (used)
            m_base = m_given, m_due = 0;
        m_due = std::max(m_due, m_peak), m_peak = m_now;
        return m_given = m_now <= rest && m_base <= rest ? m_due : m_now;
    }

private:
    uint8_t m_now = 0, m_given = 0, m_base = 0, m_due = 0, m_peak = 0;
};

// A key: held says what it is now, pressedAt when the window heard it pressed (milliseconds, 0: not since the last look)
class KeyLatch
{
public:
    bool Take(bool held, uint32_t pressedAt, uint32_t now, bool used = true)
    {
        if (used)
            m_tapped = false;
        // (a press a look saw held had its turn: the message can come after it)
        m_tapped |= pressedAt && (!m_heldAt || int32_t(pressedAt - m_heldAt) > 0);
        if (held)
            m_heldAt = now ? now : 1;
        return held || m_tapped;
    }

private:
    uint32_t m_heldAt = 0;
    bool m_tapped = false;
};
