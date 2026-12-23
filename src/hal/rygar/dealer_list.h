#pragma once
// The used car dealer's list (docs/RYGAR-EDITION-PLAN.md 5.7): the three lots' cars, filtered, sorted and shown six at a
// time, two a row. Only what there is to choose from and where the cursor is; the page and the game's side are dealer.cpp.
#include <algorithm>
#include <cstdint>
#include <set>
#include <string>
#include <vector>

namespace hal::rygar
{
class DealerList
{
public:
    struct Car
    {
        std::string id, label; // GT4's number for it this week (lot * 80 + place), and the car
        int price = 0, power = 0, weight = 0, year = 0;
        std::string train, country, maker;
        bool sold = false, fits = true, owned = false, rare = false, tuned = false; // (the last two: Z-tune's random lots)
        std::string powerNow, torqueNow; // a tuned car's with its parts, as its card has them; "": the model's, from GT4
    };
    static constexpr int kCards = 6, kRows = kCards / 2, kFilters = 3;
    enum Filter { kCountry, kMaker, kTrain };
    enum Bound { kLeast, kMost }; // the prices
    enum Sort { kCheap, kDear, kPowerful, kWeak, kNewest, kOldest, kSorts };

    void Clear() { cars_.clear(), shown_.clear(), best_ = -1; }
    void Add(Car c) { cars_.push_back(std::move(c)); }
    void Reset() // as the dealer is when entered
    {
        for (std::string& c : chosen_)
            c.clear();
        price_[kLeast] = price_[kMost] = 0;
        sort_ = kCheap, top_ = at_ = 0, selected_.clear();
    }
    // the cars as filtered and sorted now; the cursor stays on its car, or near its place when that one is gone
    void Refresh()
    {
        const bool any = std::any_of(cars_.begin(), cars_.end(), [&](const Car& c) { return c.fits && Affordable(c); }); // (prices no car has: the choices wait)
        for (int i = 1; any && i <= kFilters; i++) // a choice no car is left for goes, the newest one last
        {
            const int f = (newest_ + i) % kFilters;
            if (!chosen_[f].empty() && std::none_of(cars_.begin(), cars_.end(), [&](const Car& c) { return Passes(c, -1); }))
                chosen_[f].clear();
        }
        shown_.clear();
        for (size_t i = 0; i < cars_.size(); i++)
            if (Passes(cars_[i], -1))
                shown_.push_back(int(i));
        const auto key = [&](int i) -> int64_t {
            const Car& c = cars_[size_t(i)];
            switch (sort_)
            {
            case kDear: return -int64_t(c.price);
            case kPowerful: return -int64_t(c.power);
            case kWeak: return c.power;
            case kNewest: return -int64_t(c.year);
            case kOldest: return c.year;
            default: return c.price;
            }
        };
        std::stable_sort(shown_.begin(), shown_.end(), [&](int a, int b) { return key(a) != key(b) ? key(a) < key(b) : cars_[size_t(a)].price < cars_[size_t(b)].price; });
        best_ = -1;
        double least = 0;
        for (int i : shown_) // the least money for its power to weight, of those that can be bought
        {
            const Car& c = cars_[size_t(i)];
            const double worth = c.power > 0 && c.weight > 0 && c.price > 0 ? double(c.weight) / c.power * c.price : 0;
            if (!c.sold && worth > 0 && (best_ < 0 || worth < least))
                best_ = i, least = worth;
        }
        for (size_t i = 0; i < shown_.size(); i++)
            if (cars_[size_t(shown_[i])].id == selected_)
                at_ = int(i);
        Place();
    }
    // what a filter offers: values of the cars the other filters let through, and its own choice, sorted
    std::vector<std::string> Options(Filter f) const
    {
        std::set<std::string> all;
        for (const Car& c : cars_)
            if (Passes(c, f))
                all.insert(Of(c, f));
        if (!chosen_[f].empty())
            all.insert(chosen_[f]);
        return { all.begin(), all.end() };
    }
    const std::string& Chosen(Filter f) const { return chosen_[f]; } // "": all
    void Choose(Filter f, const std::string& value) { chosen_[f] = value, newest_ = f, top_ = at_ = 0, selected_.clear(); }
    int Price(Bound b) const { return price_[b]; } // 0: any
    // The one set now stays: the other one goes when no price is left between them
    void SetPrice(Bound b, int price)
    {
        price_[b] = std::max(price, 0), top_ = at_ = 0, selected_.clear();
        if (price_[kLeast] && price_[kMost] && price_[kLeast] > price_[kMost])
            price_[b == kLeast ? kMost : kLeast] = 0;
    }
    Sort Sorting() const { return sort_; }
    void SortBy(int s) { sort_ = Sort(std::clamp(s, 0, kSorts - 1)), top_ = at_ = 0, selected_.clear(); }

    int Shown() const { return int(shown_.size()); }
    int All() const { return int(cars_.size()); }
    bool Filtered() const { return price_[kLeast] || price_[kMost] || std::any_of(chosen_, chosen_ + kFilters, [](const std::string& c) { return !c.empty(); }); }
    // The cards are a ring of rows: a row scrolled away becomes the one that comes in, the others keep their cars.
    int CarOf(int card) const // the car (its place in Add's order) a card has; -1: none
    {
        const int i = (top_ + PlaceOf(card)) * 2 + card % 2;
        return card >= 0 && card < kCards && i < Shown() ? shown_[size_t(i)] : -1;
    }
    int PlaceOf(int card) const { return ((card / 2 - top_) % kRows + kRows) % kRows; } // its row on the screen
    int CardAt() const { return shown_.empty() ? -1 : (at_ / 2 % kRows) * 2 + at_ % 2; } // the one the cursor is on
    const Car* At(int car) const { return car >= 0 && car < All() ? &cars_[size_t(car)] : nullptr; }
    bool Best(int car) const { return car >= 0 && car == best_; }

    void Focus(int card) // the cursor went to a card by itself (up from below, down from the filters)
    {
        if (CarOf(card) >= 0)
            at_ = (top_ + PlaceOf(card)) * 2 + card % 2, Keep();
    }
    void Select(const std::string& id) { selected_ = id; } // for the next Refresh
    enum Key { kUp, kDown, kLeft, kRight, kPageUp, kPageDown };
    enum Move { kStay, kMoved, kToFilters };
    Move Press(Key k)
    {
        const int was = at_, last = Shown() - 1;
        if (last < 0)
            return kToFilters;
        switch (k)
        {
        case kUp:
            if (at_ < 2)
                return kToFilters;
            at_ -= 2;
            break;
        case kDown: at_ = at_ / 2 < last / 2 ? std::min(at_ + 2, last) : at_; break;
        case kLeft: at_ -= at_ % 2; break;
        case kRight: at_ = at_ % 2 ? at_ : std::min(at_ + 1, last); break;
        case kPageUp: at_ = std::max(at_ - kCards, at_ % 2), top_ = std::max(top_ - kRows, 0); break;
        case kPageDown: at_ = std::min(at_ + kCards, last), top_ += kRows; break;
        }
        Place();
        return at_ == was ? kStay : kMoved;
    }
    int Top() const { return top_; }
    int Rows() const { return (Shown() + 1) / 2; }

private:
    static const std::string& Of(const Car& c, int f) { return f == kCountry ? c.country : f == kMaker ? c.maker : c.train; }
    bool Affordable(const Car& c) const { return c.price >= price_[kLeast] && (!price_[kMost] || c.price <= price_[kMost]); }
    bool Passes(const Car& c, int but) const
    {
        for (int f = 0; f < kFilters; f++)
            if (f != but && !chosen_[f].empty() && Of(c, f) != chosen_[f])
                return false;
        return c.fits && Affordable(c);
    }
    void Place() // the rows shown have the cursor's in them
    {
        at_ = std::clamp(at_, 0, std::max(Shown() - 1, 0));
        top_ = std::clamp(top_, std::max(at_ / 2 - kRows + 1, 0), at_ / 2);
        top_ = std::clamp(top_, 0, std::max(Rows() - kRows, 0));
        Keep();
    }
    void Keep() { selected_ = shown_.empty() ? std::string() : cars_[size_t(shown_[size_t(at_)])].id; }

    std::vector<Car> cars_;
    std::vector<int> shown_;
    std::string chosen_[kFilters], selected_;
    Sort sort_ = kCheap;
    int newest_ = 0, price_[2] = {}, top_ = 0, at_ = 0, best_ = -1;
};
}
