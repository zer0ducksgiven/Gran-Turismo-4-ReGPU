# Co-op join codes: stage 3

Written 2026-12-15. Built (branch `coop`), and the service is online since 2026-12-15:
`https://gt4-coop.fm2-reports.workers.dev`. Not tried between two homes. The rest of
co-op is in `COOP-PLAN.md`.

One player opens Co-op in GT Mode and gets a code such as `K7M-4QD`. Up to five others type it in, and the games are linked.
No port forwarding, no accounts, and no address to look up.

**Direct connections only** (decided 2026-12-15): no relay, through our Worker or anybody's. The race costs no Worker usage.
Two players whose routers block a direct connection can't play together, and are told so after a minute.

## How it works

| Part | Job | Where |
|---|---|---|
| Code service | Keeps a room per code and passes each player the other's addresses | Cloudflare Worker, `server/coop` |
| Talking to it | | `src/hal/coop_room.cpp` |
| Direct link | Finding each other, encryption | `src/hal/coop_path.cpp` |
| Opening a port | NAT-PMP or UPnP, on the router | `src/hal/coop_port.cpp` |
| Panel | Select on the world map | `src/hal/coop_panel.cpp` |

1. The host asks the service for a room and shows its code. The game stays connected to the room (a WebSocket).
2. Each game finds its own addresses: home network, internet (from Cloudflare's free STUN service), and IPv6 if there is one.
   It also asks the home router to open a port for the session (NAT-PMP, then UPnP), and tells that address too.
3. The friend types the code. The room compares versions and gives both games each other's addresses and a fresh key.
4. Both games send to every address of the other at the same time, which opens most home routers.
5. The nearest address that answers both ways is used. The room is then needed only for reconnecting.

Published figures for direct connections run from about 70% to over 90% of pairs (arXiv 2510.27500; Tailscale's own).

## Several guests (`/v2`, 16 December 2026)

`/v2/...` gives each guest a seat from 1 to 5. Addresses and the key are passed between the host and one guest at a time,
each pair with a key of its own, so guests do not see each other's addresses. `/v1/...` stays as it was for the two-player
test builds up to 6. Online since 16 December 2026: `many.mjs` and `room.mjs` both pass against it, and six copies linked by a code raced through it.

## Cost

Nothing. A session needs a few requests of the free plan's 100,000 a day, and STUN is free and unlimited. Going over the
free limit makes requests fail; it does not create a bill on the free plan.

## Rules

- **Codes:** six characters without look-alikes. An unused code lasts 30 minutes. 10 tries a minute per address, and a room
  holds six (two on `/v1`).
- **Lost connection:** the same pair reconnects by itself for up to 10 minutes. A race already handed to the computer is not rejoined.
- **Opened port:** given back when the session or the game ends. If the game crashes it ends by itself within an hour, except on
  routers that only know ports without an end.
- **No link:** the log says what kinds of addresses each side had and whether anything came through, never the addresses.
- **Host gone:** a guest is told the host's game doesn't answer, and stops after a minute unless it comes back.
- **Encryption:** every message is encrypted and checked with AES-GCM, with a key per link. Anything else, or repeated, is dropped.
- **Privacy:** each player's PC sees the other's internet address; the panel says so. The service keeps no names or logs of
  addresses, and empties a room when it closes.
- **The friend's car** is checked before the game takes it (`gt4_coop_spec_good` in `src/game/runtime/coop_rules.c`).
- **Card backup:** `memcard/backups/<card> <date> <time> before co-op.zip`, before the first session of each day. The
  launcher's Saves page can restore it.

## Checked (two copies on one PC)

- The service online: all of `room.mjs`, and a whole race linked by a code through it. The rest with a local service.
- `server/coop/test/room.mjs`: every answer of the service. The 30-minute expiry was not waited for.
- Linked in under a second. After a lost connection the link comes back by itself with a new key.
- A whole two-lap race, same places on both.
- The panel, by controller and by typed letters: wrong code, service not answering, waiting, linked, friend left, session
  ended, no direct connection.
- The backup unpacks to the same files. A damaged car, paint or part is refused, and both race alone at once.

Not checked: the Copy button and pasting a code; a real router.

**Test switches:** `GT4_COOP_SERVER`, `GT4_COOP_ROOM=host:file` or `join:file`, `GT4_COOP_PATH=blocked`, `GT4_COOP_PORT=off`, `GT4_COOP_BAD=N`.

## Left

Race between two homes (a second PC on a phone hotspot is a hard test). It needs its own copy of the game disc.
