# Co-op code service

A room for each join code: it passes two copies of the game each other's addresses and a fresh key, and relay access when
they have no direct link. Race data never goes through it. Plan and test results: `docs/COOP-JOIN-CODES.md`.

## Run it on this PC

```
npx wrangler dev --port 8799 --var TEST_RELAY:user,pass --var RELAY_GB:0.3
node test/room.mjs ws://127.0.0.1:8799
```

The game uses another service than its own with `GT4_COOP_SERVER=http://127.0.0.1:8799`. `tools/coop_relay.py` stands in
for Cloudflare's STUN and TURN: start it, and add `--var STUN:127.0.0.1:34780 --var TURN:127.0.0.1:34780`.

`TEST_RELAY` (the stand-in relay's user and password) and `TEST_CODE` (the same code for every room) are for tests only.
Never set them on the real service.

## Put it online

1. In the Cloudflare dashboard, under Realtime, create a TURN key.
2. In this folder, paste its two values when asked:
   `npx wrangler secret put TURN_KEY_ID` and `npx wrangler secret put TURN_KEY_API_TOKEN`
3. `npx wrangler deploy`
4. The address it prints must be the one in `src/hal/coop_room.cpp`.
5. Set a billing alert in the dashboard. `RELAY_GB` in `wrangler.toml` stops new relays at an estimated 900 GB a month.

Without the two secrets everything works except the relay.
