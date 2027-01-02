# Co-op code service

A room for each join code: it passes two copies of the game each other's addresses and a fresh key. The race goes directly
from PC to PC and never through here; there is no relay. Design and test results: `docs/COOP-JOIN-CODES.md`.

## Run it on this PC

```
npx wrangler dev --port 8799
node test/room.mjs ws://127.0.0.1:8799
```

The game uses another service than its own with `GT4_COOP_SERVER=http://127.0.0.1:8799`. `tools/coop_stun.py` stands in
for Cloudflare's STUN server: start it, and add `--var STUN:127.0.0.1:34780`. `TEST_CODE` (the same code for every room) is
for tests only: never set it on the real service.

## Put it online

`npx wrangler deploy`. The address it prints must be the one in `src/hal/coop_room.cpp`.
