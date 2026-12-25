#pragma once
// A player's presses between two looks of the game. It looks once a frame; a controller says what it does up to a thousand
// times a second. A button pressed and let go in between was never pressed for the game: here it is, for one look (and one
// let go and pressed again was let go for one). Two presses between two looks (the game stood still for a while) are two:
// the second follows, with a look let go between them. A look the game never used (a frame it missed: the next report came
// first) is not one: Take with used = false gives what is due again. What is held, or let go, shows at the next look.
// A press nobody looked for in kPressOld (the game was loading) is over: it would come out of nowhere.
// Times are milliseconds of any clock that is the same for all calls (PressClock).
#include <algorithm>
#include <chrono>
#include <cstdint>

constexpr uint32_t kPressOld = 500;
constexpr uint32_t kPressBounce = 10; // let go for less than this: a worn switch, not a second press

inline uint32_t PressClock()
{
    return uint32_t(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
}

// One button
class PressLatch
{
public:
    void Press(uint32_t at)
    {
        if (m_presses < kMost)
            m_at[m_presses++] = at;
    }
    // held: as it is now. used: the game used what the last call gave
    bool Take(bool held, uint32_t now, bool used)
    {
        if (used)
        {
            if (m_shown)
                Drop();
            m_base = m_given;
        }
        while (m_presses && int32_t(now - m_at[0]) > int32_t(kPressOld))
            Drop();
        m_given = m_presses ? !m_base : held;
        m_shown = m_presses && m_given;
        return m_given;
    }

private:
    static constexpr int kMost = 4;
    void Drop() { std::copy(m_at + 1, m_at + kMost, m_at), m_presses--; }

    uint32_t m_at[kMost]{}; // the presses the game has not had yet, the oldest first
    int m_presses = 0;
    bool m_base = false;  // as the game last had it
    bool m_given = false; // the last look...
    bool m_shown = false; // ...which showed the oldest press
};

template <class Bits> class ButtonLatch
{
public:
    void Note(Bits buttons, uint32_t at)
    {
        for (int i = 0; i < kButtons; i++)
        {
            const bool now = buttons >> i & 1;
            if (now == bool(m_now >> i & 1))
                continue;
            if (!now)
                m_letGo[i] = at, m_heard |= Bits(Bits(1) << i);
            else if (!(m_heard >> i & 1) || at - m_letGo[i] >= kPressBounce)
                m_button[i].Press(at);
        }
        m_now = buttons;
    }
    Bits Take(uint32_t now, bool used = true)
    {
        Bits given = 0;
        for (int i = 0; i < kButtons; i++)
            given |= Bits(Bits(m_button[i].Take(m_now >> i & 1, now, used)) << i);
        return given;
    }

private:
    static constexpr int kButtons = sizeof(Bits) * 8;
    PressLatch m_button[kButtons];
    uint32_t m_letGo[kButtons]{};
    Bits m_now = 0, m_heard = 0; // heard: has been let go before
};

// A trigger's travel: one pulled and let go between two looks was pulled as far as it went. rest: up to there it is let go
class TravelLatch
{
public:
    void Note(uint8_t travel, uint32_t at)
    {
        if (travel && travel >= m_peak)
            m_at = at;
        m_now = travel, m_peak = std::max(m_peak, travel);
    }
    uint8_t Take(uint8_t rest, uint32_t now, bool used = true)
    {
        if (used)
            m_base = m_given, m_due = 0;
        m_due = std::max(m_due, m_peak), m_peak = m_now;
        if (int32_t(now - m_at) > int32_t(kPressOld))
            m_due = 0;
        return m_given = m_now <= rest && m_base <= rest ? std::max(m_due, m_now) : m_now;
    }

private:
    uint8_t m_now = 0, m_given = 0, m_base = 0, m_due = 0, m_peak = 0;
    uint32_t m_at = 0; // when it was at its furthest
};

// A key: held says what it is now, Press when the window heard it pressed (the message can come after a look saw it held)
class KeyLatch
{
public:
    void Press(uint32_t at)
    {
        if (!m_seen || int32_t(at - m_heldAt) > 0)
            m_key.Press(at);
    }
    bool Take(bool held, uint32_t now, bool used = true)
    {
        if (held)
            m_heldAt = now, m_seen = true;
        return m_key.Take(held, now, used);
    }

private:
    PressLatch m_key;
    uint32_t m_heldAt = 0;
    bool m_seen = false;
};
