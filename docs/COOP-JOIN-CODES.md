# Co-op join codes: stage 3

Written 2026-12-15. Steps 3a to 3e are built and tested on one PC (branch `coop`, results below). Nothing is online yet: 3f and 3g are left. The rest of co-op is in `COOP-PLAN.md`.

**Goal:** one player opens Co-op in GT Mode and gets a code such as `K7M-4QD`. The other types it in, and the two games
are linked. No port forwarding, no accounts, and no address to look up.

## How it works

| Part | Job | Where |
|---|---|---|
| Code service | Keeps a room per code and passes each player the other's addresses | New Cloudflare Worker, `server/coop` |
| Direct link | The two games talk PC to PC | `src/hal/coop_net.cpp`, as today |
| Relay | Passes the messages on when no direct link is possible | Cloudflare's TURN service |

1. The host asks the service for a room and shows its code. The game stays connected to the room (a WebSocket).
2. Each game finds its own addresses: home network, internet (from Cloudflare's free STUN service), and IPv6 if there is one.
3. The friend types the code. The room compares versions and gives both games each other's addresses and a fresh key.
4. Both games send to every address of the other at the same time, which opens most home routers.
5. The first address that answers both ways is used, home network first.
6. With no answer after about 4 seconds, the room hands out relay access that expires, and both games use the relay.
7. From then on the race data never touches our service. The room stays only for reconnecting.

## Cost

Traffic calculated from today's message sizes at 60 sends a second: about 24 KB/s from the starter and 8 KB/s from the
joiner, or 118 MB an hour for both. Allow 130 MB for the wrapping this plan adds.

| Service | Free | What that means |
|---|---|---|
| Rooms (Durable Objects) | 100,000 requests a day | A session needs a few dozen at most |
| STUN | Unlimited | Finding addresses costs nothing |
| TURN relay | 1,000 GB a month, then $0.05 per GB | About 7,500 hours of relayed play a month, then under 1 cent an hour |

- Only pairs that need the relay use that allowance. Published direct-link rates run from about 70% to over 90%, so
  expect one to three pairs in ten to be relayed.
- A cap of our own: the Worker counts the relay time it hands out and stops at 900 GB worth a month. Direct links go on
  working; a pair that needs the relay is told that it is full this month. This cap is an estimate, so a billing alert in
  Cloudflare goes with it.
- Going over the free room limit makes requests fail; it does not create a bill on the free plan.
- **To check in the dashboard:** whether TURN asks for a payment card before the free allowance works. The documents
  don't say.

Sources, read 2026-12-15: Cloudflare's TURN FAQ and credentials pages, Durable Objects pricing; arXiv 2510.27500 (70%)
and Tailscale's NAT article (over 90%, their own figure).

### Why not the alternatives
- **Relay through our own Worker:** WebSockets run over TCP, so one lost packet holds up every car behind it.
- **A rented server:** a monthly bill, one location, and a machine to keep patched.
- **Steam or Epic networking:** needs their SDK, an app registration and accounts.

## What players see

- **Opening it:** Select on the world map opens the Co-op panel (an invitation waiting to be answered comes first).
- **Host:** "Your code: K7M-4QD", a Copy button, and "Waiting for your friend".
- **Join:** type or paste the code, or pick letters with the controller.
- **Linked:** the friend's name, the delay in ms, "direct" or "relayed", and Leave.
- **Messages:** no such code; code in use; different version of the game; service unreachable; relay full; friend left.
- **Codes:** six characters without look-alikes (no 0/O, 1/I/L). An unused code lasts 30 minutes.
- **Lost connection:** the same pair reconnects by itself for up to 10 minutes. A race already handed to the computer is not rejoined.
- **Name:** typed once and kept in `gt4.ini`.

## Safety

Today's link trusts whoever answers, which is fine on one PC and not on the internet.

- **Key per room:** every message is encrypted and checked with AES-GCM (Windows' own library), about 28 bytes extra.
  Anything without the key, or repeated, is dropped. The relay sees only encrypted data.
- **Checking what the friend sends:** car states are checked already. The 0x178-byte car set-up is copied into the game as
  it is, so its car, parts and colours must be checked before it loads.
- **Guessing codes:** about 890 million codes, 10 tries a minute per address, and a room closes to others once two are in.
- **Relay abuse:** access is given only to a room with two players whose direct link failed. It is ended when the session ends, and after 12 hours at the latest. The month's
  allowance is counted in steps of 2 hours.
- **Privacy:** a direct link shows each player's internet address to the other. The panel says so, with a "Relay only"
  switch. The service stores no names or logs of addresses, and empties a room when it closes.
- **Secrets:** the relay key lives only in the Worker's secrets, never in the game or the repository.

## Build order

| Step | What | Done when | Online? |
|---|---|---|---|
| 3a | Code service in `server/coop`, run locally | Create, join, full, expired, wrong version and too many tries all answer correctly | No |
| 3b | Link started and stopped from the game rather than at boot; key and encryption; address search | Two copies on this PC link by code, leave, and link again; the stage 5 and 6 tests still pass | No |
| 3c | Relay client (TURN: allocate, permit, channel, refresh) | Two copies play a whole race through a local test relay, with direct links switched off | No |
| 3d | Co-op panel in GT Mode, keyboard and controller | Host, join and every message work from the panel | No |
| 3e | Backup of the memory card before the first session; check of the friend's car set-up | The backup restores; damaged set-ups are refused without a crash | No |
| 3f | Service put online | The same tests pass against the real service | **Yes** |
| 3g | Two homes | A full Sunday Cup race, once direct and once relayed (a phone hotspot is a good test) | **Yes** |

3b carries the most risk: the link now starts once at boot with fixed roles, and has to become something that can start, stop and
change sides while the game runs.

Two things can't be proved on one PC: how often real routers allow a direct link, and how the relay feels. 3g answers both.

## Results of 3a to 3e (2026-12-15)

Code: `server/coop` (the service), `src/hal/coop_room.cpp` (talking to it), `src/hal/coop_path.cpp` (addresses, encryption,
relay), `src/hal/coop_panel.cpp` (the panel), `src/host/card_backup.cpp`, and `gt4_coop_spec_good` in
`src/game/runtime/coop_rules.c` (the car check). All tests: two copies on one PC, a local service, and a stand-in relay
(`tools/coop_relay.py`).

| Step | Checked |
|---|---|
| 3a | `server/coop/test/room.mjs`: all 17 answers right. The 30-minute expiry was not waited for |
| 3b | Linked in under a second. After a lost connection the link comes back by itself with a new key |
| 3c | Direct blocked: on the relay after about 4 seconds. Relay only: a whole two-lap race, same places on both |
| 3d | Every page, by controller and by typed letters: wrong code, service not answering, waiting, linked, friend left, session ended |
| 3e | The zip unpacks to the same files. A damaged car, paint or part from either player is refused, and both race alone at once |

Found on the way, and fixed:
- The game fixed its number of cars at boot, so a session begun later had no seventh seat and the guest crashed as the
  race loaded. The number is now set as each menu or event begins.
- Ending a session closed the connection before its goodbye was sent off, and closing the game sent none: the friend waited
  for a reconnection. Both now tell the friend at once.
- A player whose game crashed was refused when joining again with the same code.

- **Card backup:** `memcard/backups/<card> <date> <time> before co-op.zip`, at the first session of each day. The launcher's
  Saves page can restore it.
- **Test switches:** `GT4_COOP_SERVER`, `GT4_COOP_ROOM=host:file` or `join:file`, `GT4_COOP_PATH=relay` or `blocked`, `GT4_COOP_BAD=N`.

Not checked: the Copy button and pasting a code; a real router; Cloudflare's own STUN and TURN.

## What needs Scott

**For 3f, in the Cloudflare account that runs the reports service** (commands in `server/coop/README.md`):
1. Create a TURN key in the dashboard.
2. Run the two `wrangler secret put` commands and paste its values.
3. Run `wrangler deploy` for `server/coop`, and set a billing alert.

**For 3g:** a friend, or a second PC on a phone hotspot. It needs its own copy of the game disc.

## Decisions, with my pick

| Question | Pick | Other choice |
|---|---|---|
| Where the panel opens | Select on the world map | A row in the game's Options screen |
| If the relay allowance runs out | Stop relaying until next month | Let it bill at $0.05 per GB |
| Encryption | From the first version | Later (a version change for everyone) |
