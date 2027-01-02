# The co-op port opener (src/hal/coop_port.cpp) against pretend routers on this PC: port_test.py PROGRAM
import os, re, socket, struct, subprocess, sys, threading, http.server
from concurrent.futures import ThreadPoolExecutor

HERE = "127.0.0.1"
CONN = "urn:schemas-upnp-org:service:WANIPConnection:1"


class Router:
    def __init__(self, pmp=None, upnp=None):
        self.pmp, self.upnp, self.open, self.log = pmp, upnp, {}, []
        self.p, self.s = [socket.socket(socket.AF_INET, socket.SOCK_DGRAM) for _ in "ab"]
        for k in (self.p, self.s):
            k.bind((HERE, 0))
        if pmp:
            threading.Thread(target=self.serve_pmp, daemon=True).start()
        if upnp:
            me = self

            class Page(http.server.BaseHTTPRequestHandler):
                protocol_version = "HTTP/1.1"

                def log_message(self, *a): pass

                def reply(self, status, body):
                    b = body.encode()
                    self.send_response(status)
                    if upnp.get("chunked"):
                        self.send_header("Transfer-Encoding", "chunked")
                        self.end_headers()
                        for i in range(0, len(b), 37):
                            c = b[i:i + 37]
                            self.wfile.write(b"%x\r\n" % len(c) + c + b"\r\n")
                        self.wfile.write(b"0\r\n\r\n")
                    else:
                        self.send_header("Content-Length", str(len(b)))
                        self.end_headers()
                        self.wfile.write(b)

                def do_GET(self):
                    control = upnp.get("control", "/ctl/ip")
                    self.reply(200, f"<root><device><serviceList><service><serviceType>urn:schemas-upnp-org:service:Layer3Forwarding:1</serviceType>"
                                    f"<controlURL>/wrong</controlURL></service><service>\n <serviceType>{CONN}</serviceType>\n <controlURL>{control}</controlURL></service></serviceList></device></root>")

                def do_POST(self):
                    x = self.rfile.read(int(self.headers["Content-Length"])).decode()
                    action = re.search(r'#(\w+)"', self.headers["SOAPAction"])[1]
                    get = lambda t: re.search(f"<{t}>(.*?)</{t}>", x)[1]
                    me.log.append((self.path, action))
                    if action == "GetExternalIPAddress":
                        return self.reply(200, f"<a><NewExternalIPAddress>{upnp['ip']}</NewExternalIPAddress></a>")
                    port = int(get("NewExternalPort"))
                    if action == "DeletePortMapping":
                        me.open.pop(port, None)
                        return self.reply(200, "<ok/>")
                    lease = int(get("NewLeaseDuration"))
                    error = upnp.get("error") or (725 if upnp.get("forever") and lease else 718 if port == upnp.get("taken") else 0)
                    if error:
                        return self.reply(500, f"<e><errorCode>{error}</errorCode></e>")
                    me.open[port] = (int(get("NewInternalPort")), get("NewInternalClient"), lease, get("NewProtocol"))
                    me.seen = dict(me.open)
                    self.reply(200, "<ok/>")

            self.web = http.server.ThreadingHTTPServer((HERE, 0), Page)
            threading.Thread(target=self.web.serve_forever, daemon=True).start()
            threading.Thread(target=self.serve_ssdp, daemon=True).start()
        self.seen = {}

    def serve_pmp(self):
        while True:
            try: d, a = self.p.recvfrom(64)
            except OSError: continue
            if d == b"\0\0":
                self.p.sendto(struct.pack(">BBHI", 0, 128, 0, 1) + socket.inet_aton(self.pmp["ip"]), a)
            elif len(d) == 12 and d[1] == 1:
                inside, out, lease = struct.unpack(">HHI", d[4:])
                if self.pmp.get("refuse"):
                    self.p.sendto(struct.pack(">BBHIHHI", 0, 129, 2, 1, inside, 0, 0), a)
                    continue
                if lease:
                    self.open[out + 1] = (inside, a[0], lease, "UDP")
                    self.seen = dict(self.open)
                else:
                    self.open = {k: v for k, v in self.open.items() if v[0] != inside}
                self.p.sendto(struct.pack(">BBHIHHI", 0, 129, 0, 1, inside, out + 1 if lease else 0, lease), a)

    def serve_ssdp(self):
        while True:
            try: d, a = self.s.recvfrom(2048)
            except OSError: continue
            if b"ssdp:discover" in d:
                at = self.upnp.get("location", f"http://{HERE}:{self.web.server_port}/root.xml")
                self.s.sendto(f"HTTP/1.1 200 OK\r\nST: x\r\nLocation: {at}\r\n\r\n".encode(), a)


PORT = 50123
CASES = {  # name: (router, address told, what the router held, a line of the log)
    "nat-pmp": (dict(pmp=dict(ip="8.8.4.4")), "8.8.4.4:50124", {50124: (PORT, HERE, 3600, "UDP")}, "opened a port (NAT-PMP)"),
    "upnp": (dict(upnp=dict(ip="8.8.4.4")), "8.8.4.4:50123", {50123: (PORT, HERE, 3600, "UDP")}, "opened a port (UPnP)"),
    "nat-pmp refused, then upnp": (dict(pmp=dict(ip="8.8.4.4", refuse=1), upnp=dict(ip="8.8.4.4")), "8.8.4.4:50123", {50123: (PORT, HERE, 3600, "UDP")}, "(UPnP)"),
    "upnp in chunks": (dict(upnp=dict(ip="8.8.4.4", chunked=1)), "8.8.4.4:50123", {50123: (PORT, HERE, 3600, "UDP")}, "(UPnP)"),
    "only ports without an end": (dict(upnp=dict(ip="8.8.4.4", forever=1)), "8.8.4.4:50123", {50123: (PORT, HERE, 0, "UDP")}, "(UPnP)"),
    "port in use": (dict(upnp=dict(ip="8.8.4.4", taken=PORT)), r"8.8.4.4:(?!50123)\d+", None, "(UPnP)"),
    "router behind a router": (dict(upnp=dict(ip="192.168.1.5")), "", None, "behind another router"),
    "provider's shared address": (dict(pmp=dict(ip="100.70.1.2")), "", None, "behind another router"),
    "refused": (dict(upnp=dict(ip="8.8.4.4", error=606)), "", {}, "error 606"),
    "page elsewhere": (dict(upnp=dict(ip="8.8.4.4", location="http://10.9.9.9/root.xml")), "", {}, "opens no ports"),
    "control elsewhere": (dict(upnp=dict(ip="8.8.4.4", control="http://10.9.9.9/ctl")), "", {}, "opens no ports"),
    "nothing there": (dict(), "", {}, "opens no ports"),
}


def check(name):
    how, address, held, line = CASES[name]
    r = Router(**how)
    env = dict(os.environ, GT4_COOP_PORT=f"{HERE}:{r.p.getsockname()[1]}:{r.s.getsockname()[1]}")
    out = subprocess.run([sys.argv[1], str(PORT), "8"], env=env, capture_output=True, text=True, timeout=40).stdout
    told = re.search(r"address \[(.*)\]", out)[1]
    wrong = []
    if not re.fullmatch(address if "\\d" in address else re.escape(address), told): wrong.append(f"address {told!r}")
    if held is not None and r.seen != held: wrong.append(f"held {r.seen}")
    if r.open: wrong.append(f"not given back {r.open}")
    if line not in out: wrong.append("log")
    if int(re.search(r"quit in (\d+)", out)[1]) > 1600: wrong.append("slow quit")
    print("FAIL" if wrong else "PASS", name, *wrong, *([out] if wrong else []))
    return not wrong


with ThreadPoolExecutor(6) as pool:
    good = list(pool.map(check, CASES))
print(f"{sum(good)} of {len(good)}")
sys.exit(not all(good))
