# A STUN server for co-op tests on one PC (server/coop/README.md): tells each game the address it sends from.
#   py -3 tools/coop_stun.py [port] [seconds]
import socket, struct, sys, time

port = int(sys.argv[1]) if len(sys.argv) > 1 else 34780
end = time.time() + (float(sys.argv[2]) if len(sys.argv) > 2 else 3600)
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
s.bind(("127.0.0.1", port))
s.settimeout(1)
while time.time() < end:
    try:
        d, a = s.recvfrom(2048)
    except (socket.timeout, ConnectionResetError):
        continue
    if len(d) >= 20 and d[:2] == b"\0\1" and d[4:8] == b"\x21\x12\xa4\x42":
        ip = bytes(x ^ y for x, y in zip(socket.inet_aton(a[0]), d[4:8]))
        s.sendto(b"\1\1\0\x0c" + d[4:20] + struct.pack(">HHBBH", 0x20, 8, 0, 1, a[1] ^ 0x2112) + ip, a)
