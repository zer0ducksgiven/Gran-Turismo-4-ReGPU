#pragma once
// The Circuit Experience's hall (docs/RYGAR-EDITION-PLAN.md 6.7): the circuits by licence, three a row, three rows on the screen
// at a time, with the licence's name over its first row and over the first row shown. Only what is shown where, and where the
// cursor is; the page is circuit_page.cpp.
#include <algorithm>
#include <cstring>
#include <vector>

namespace hal::rygar
{
class CircuitHall
{
public:
    static constexpr int kColumns = 3, kRows = 3, kCards = kColumns * kRows, kHeads = 3;
    struct Layout
    {
        int head, card, gap; // how tall a licence's name is, and a card, and the space under it
    };

    void Fill(const std::vector<int>& groups) // each circuit's licence, in order
    {
        rows_.clear();
        groups_ = groups;
        for (int i = 0; i < int(groups.size()); i++)
            if (rows_.empty() || rows_.back().group != groups[size_t(i)] || rows_.back().count == kColumns)
                rows_.push_back({ groups[size_t(i)], i, 1 });
            else
                rows_.back().count++;
        Go(at_);
    }
    int At() const { return at_; }
    void Go(int circuit)
    {
        at_ = std::clamp(circuit, 0, std::max(0, int(groups_.size()) - 1));
        const int row = RowOf(at_);
        top_ = std::clamp(top_, std::max(0, row - kRows + 1), row);
        top_ = std::clamp(top_, 0, std::max(0, int(rows_.size()) - kRows));
    }
    bool Key(const char* key) // up, down, left, right; pageup, pagedown: the licence before, after. False: there is nothing there
    {
        if (rows_.empty())
            return false;
        const int row = RowOf(at_), column = at_ - rows_[size_t(row)].first, was = at_;
        const auto in = [&](int r) { const Row& to = rows_[size_t(r)]; return to.first + std::min(column, to.count - 1); };
        if (!strcmp(key, "up") && row > 0)
            Go(in(row - 1));
        else if (!strcmp(key, "down") && row + 1 < int(rows_.size()))
            Go(in(row + 1));
        else if (!strcmp(key, "left") && column > 0)
            Go(at_ - 1);
        else if (!strcmp(key, "right") && column + 1 < rows_[size_t(row)].count)
            Go(at_ + 1);
        else if (!strcmp(key, "pageup") || !strcmp(key, "pagedown"))
        {
            const int step = key[4] == 'u' ? -1 : 1;
            int r = row;
            while (r >= 0 && r < int(rows_.size()) && rows_[size_t(r)].group == rows_[size_t(row)].group)
                r += step;
            if (r < 0 || r >= int(rows_.size()))
                return false;
            while (r > 0 && rows_[size_t(r) - 1].group == rows_[size_t(r)].group)
                r--;
            top_ = r;
            Go(rows_[size_t(r)].first);
        }
        return at_ != was;
    }
    // The cards on the screen: a row keeps its three as the list scrolls. -1: none
    int Card(int c) const
    {
        const int r = RowIn(c / kColumns);
        return r >= 0 && c % kColumns < rows_[size_t(r)].count ? rows_[size_t(r)].first + c % kColumns : -1;
    }
    int Slot(int circuit) const { return RowOf(circuit) % kRows * kColumns + circuit - rows_[size_t(RowOf(circuit))].first; }
    int CardY(int c, const Layout& l) const { return Y(RowIn(c / kColumns), l); }
    // The licences' names on the screen, from the top; -1: no more
    int Head(int h) const
    {
        const int r = HeadRow(h);
        return r < 0 ? -1 : rows_[size_t(r)].group;
    }
    int HeadY(int h, const Layout& l) const { const int r = HeadRow(h); return r < 0 ? 0 : Y(r, l) - l.head; }
    int Rows() const { return int(rows_.size()); }
    int Top() const { return top_; }

private:
    struct Row
    {
        int group, first, count;
    };
    int RowOf(int circuit) const
    {
        for (size_t r = rows_.size(); r-- > 0;)
            if (rows_[r].first <= circuit)
                return int(r);
        return 0;
    }
    int RowIn(int place) const // the row of the list now in a third of the cards
    {
        for (int r = top_; r < std::min(top_ + kRows, Rows()); r++)
            if (r % kRows == place)
                return r;
        return -1;
    }
    bool Headed(int r) const { return r == top_ || rows_[size_t(r)].group != rows_[size_t(r) - 1].group; }
    int HeadRow(int h) const
    {
        for (int r = top_; r < std::min(top_ + kRows, Rows()); r++)
            if (Headed(r) && h-- == 0)
                return r;
        return -1;
    }
    int Y(int row, const Layout& l) const
    {
        int y = 0;
        for (int r = top_; r <= row; r++)
            y += (Headed(r) ? l.head : 0) + (r < row ? l.card + l.gap : 0);
        return y;
    }

    std::vector<Row> rows_;
    std::vector<int> groups_;
    int top_ = 0, at_ = 0;
};
}
