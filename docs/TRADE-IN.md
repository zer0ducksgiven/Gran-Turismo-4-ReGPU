# Trade-in at the dealers (Z-tune, `trade_in`)

A third button, Trade-in, beside Cancel and Buy in GT4's purchase window, at every new and used car dealer.

- **Value:** what GT4 pays for the car you are in (`getUsedSellPrice`), rounded up to the next 100. It comes off the new car's price.
- **Confirmation:** the price, the trade-in and what is left to pay. A car worth more than the new one pays the difference
  out ("You receive"). Short of money, the same figures with "Not enough credits".
- **Hidden** with no current car, for cars that are not for sale, and in the garage's Sell window.
- **Full garage:** a trade-in is still possible, Buy is greyed.
- **Your only car:** the new car's page skips "Get in this car now?" and puts you straight in. With other cars left it asks,
  and No leaves you with no current car, as after selling in GT4.
- The diary gets the purchase only, so a trade-in takes one day.

The code is `TradeInLayout` and `TradeIn` in `src/hal/vspec_script.cpp`. `GT4_EVO_OFF=trade_in` turns it off for a run.
