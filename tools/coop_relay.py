"""A STUN and TURN server for tests on one PC (co-op, src/hal/coop_path.cpp): what Cloudflare's does online.

    py -3 -I tools/coop_relay.py [seconds] [port]        user "user", password "pass"

It checks every request's signature, lets only bound peers through, gives a stale nonce once, and prints its counts.
"""
import hashlib, hmac, os, select, socket, struct, sys, time

SECONDS = float(sys.argv[1]) if len(sys.argv) > 1 else 600
PORT = int(sys.argv[2]) if len(sys.argv) > 2 else 34780
COOKIE = b"\x21\x12\xa4\x42"
REALM = b"test.relay"
KEY = hashlib.md5(b"user:" + REALM + b":pass").digest()

main = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
main.bind(("127.0.0.1", PORT))
games = {}  # address -> {"sock", "peers": {channel: address}, "nonce", "stale"}
count = {"binding": 0, "allocate": 0, "refresh": 0, "bind": 0, "to peer": 0, "to game": 0, "refused": 0, "not bound": 0}


def attr(t, v):
    return struct.pack(">HH", t, len(v)) + v + b"\0" * (-len(v) % 4)


def xaddr(t, a):
    ip = bytes(x ^ y for x, y in zip(socket.inet_aton(a[0]), COOKIE))
    return attr(t, b"\0\1" + struct.pack(">H", a[1] ^ 0x2112) + ip)


def message(t, tid, body):
    return struct.pack(">HH", t, len(body)) + COOKIE + tid + body


def signed(d, attrs, at):
    mac = attrs.get(0x0008)
    if mac is None or attrs.get(0x0006) != b"user" or attrs.get(0x0014) != REALM:
        return False
    head = d[:2] + struct.pack(">H", at - 20 + 24) + d[4:at]
    return hmac.compare_digest(hmac.new(KEY, head, hashlib.sha1).digest(), mac)


def handle(d, a):
    if d[0] >= 0x40:
        n, size = struct.unpack(">HH", d[:4])
        g = games.get(a)
        if g and n in g["peers"]:
            count["to peer"] += 1
            g["sock"].sendto(d[4:4 + size], g["peers"][n])
        else:
            count["not bound"] += 1
        return
    t, size = struct.unpack(">HH", d[:4])
    tid, attrs, at, mac_at = d[8:20], {}, 20, 0
    while at + 4 <= 20 + size:
        k, n = struct.unpack(">HH", d[at:at + 4])
        if k == 8:
            mac_at = at
        attrs[k] = d[at + 4:at + 4 + n]
        at += 4 + n + (-n % 4)
    if t == 1:
        count["binding"] += 1
        return main.sendto(message(0x101, tid, xaddr(0x20, a)), a)
    name = {3: "allocate", 4: "refresh", 9: "bind"}.get(t)
    if not name:
        return
    g = games.setdefault(a, {"sock": None, "peers": {}, "nonce": os.urandom(8).hex().encode(), "stale": False})

    def refuse(code, why):
        count["refused"] += 1
        body = attr(9, b"\0\0" + bytes([code // 100, code % 100]) + why) + attr(0x14, REALM) + attr(0x15, g["nonce"])
        main.sendto(message(t | 0x110, tid, body), a)

    if 8 not in attrs or not signed(d, attrs, mac_at):
        return refuse(401, b"Unauthorized")
    if t == 9 and not g["stale"]:  # (once for each game)
        g["stale"], g["nonce"] = True, os.urandom(8).hex().encode()
    if attrs.get(0x15) != g["nonce"]:
        return refuse(438, b"Stale Nonce")
    count[name] += 1
    if t == 3:
        if not g["sock"]:
            g["sock"] = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
            g["sock"].bind(("127.0.0.1", 0))
        return main.sendto(message(0x103, tid, xaddr(0x16, g["sock"].getsockname()) + attr(0x0D, struct.pack(">I", 600))), a)
    if not g["sock"]:
        return refuse(437, b"Allocation Mismatch")
    if t == 4:
        if struct.unpack(">I", attrs[0x0D])[0] == 0:
            print(f"{time.strftime('%H:%M:%S')} a game gave its relay back", flush=True)
            g["sock"].close()
            del games[a]
    else:
        v = attrs[0x12]
        peer = (socket.inet_ntoa(bytes(x ^ y for x, y in zip(v[4:8], COOKIE))), struct.unpack(">H", v[2:4])[0] ^ 0x2112)
        g["peers"][struct.unpack(">H", attrs[0x0C][:2])[0]] = peer
    main.sendto(message(t | 0x100, tid, b""), a)


end = time.time() + SECONDS
print("relay on", PORT, flush=True)
told = time.time()
while time.time() < end:
    socks = {g["sock"]: (a, g) for a, g in games.items() if g["sock"]}
    for s in select.select([main, *socks], [], [], 0.5)[0]:
        try:
            d, a = s.recvfrom(2048)
        except OSError:
            continue
        if s is main:
            if len(d) >= 4:
                handle(d, a)
        else:
            game, g = socks[s]
            channel = next((c for c, p in g["peers"].items() if p == a), None)
            if channel is None:
                count["not bound"] += 1
            else:
                count["to game"] += 1
                main.sendto(struct.pack(">HH", channel, len(d)) + d, game)
    if time.time() - told > 10:
        told = time.time()
        print(time.strftime("%H:%M:%S"), count, flush=True)
print(count, flush=True)
