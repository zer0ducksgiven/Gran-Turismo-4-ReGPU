# Trade-in at the dealers (Z-tune, `trade_in`)

A third button, Trade-in, beside Cancel and Buy in GT4's purchase window, at every new and used car dealer.

- **Value:** what GT4 pays for the car you are in (`getUsedSellPrice`), rounded up to the next 100. It comes off the new car's price.
- **Confirmation:** the purchase window slides down and comes back with its other side: both cars in GT4's studio pictures
  with a chip of their real colour, the price, the trade-in value and the total in the dark bar. A car worth more than the
  new one pays the difference out ("You receive"). Short of money, the total is orange and Trade-in is greyed. Back or
  Cancel returns to the car's specs.
- **Pictures:** `piece/car_pict`, always in the car's catalogue colour. Some 230 cars have none, or a stand-in of another
  car (the same file as `disable.img`): those use the dealers' small picture, enlarged (`carpict:` in `vspec_synth.cpp`).
- **Hidden** with no current car, for cars that are not for sale, and in the garage's Sell window.
- **Full garage:** a trade-in is still possible, Buy is greyed.
- **Your only car:** the new car's page skips "Get in this car now?" and puts you straight in. With other cars left it asks,
  and No leaves you with no current car, as after selling in GT4.
- The diary gets the purchase only, so a trade-in takes one day.

The code is `TradeInLayout`, `TradeSheet` and `TradeIn` in `src/hal/vspec_script.cpp`. `GT4_EVO_OFF=trade_in` turns it off for a run.
