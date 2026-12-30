#!/usr/bin/env python3
"""Show what the PyPortal's GPS is doing: which satellites it hears, how well, and if it has a position.

  python3 pyportal/gps_monitor.py            finds the PyPortal by itself, stop with Ctrl-C
  python3 pyportal/gps_monitor.py <port>

It needs no extra packages. Every reading is also added to gps_monitor.csv in the current folder.
"""
import glob
import os
import re
import select
import sys
import time
import tty

GOOD = 30          # signal, in dB: enough to download the orbit of a satellite
KEEP = 6           # seconds to remember a satellite after its last report
SYSTEMS = {"GP": "GPS", "GL": "GLONASS", "GA": "Galileo", "BD": "BeiDou", "GB": "BeiDou", "GQ": "QZSS"}
SENTENCE = re.compile(rb"\$(G[A-Z]|BD)([A-Z]{3}),([^*$\r\n]*)\*([0-9A-Fa-f]{2})")


class Gps:
    def __init__(self):
        self.satellites = {}   # (system, number) -> (elevation, signal, time)
        self.last = 0          # when the last good sentence arrived
        self.bad = 0
        self.clock = self.position = ""
        self.fix = False
        self.heard = False     # any satellite, since the start
        self.used = 0

    def sentence(self, match, now):
        talker, kind, body, checksum = match.groups()
        value = 0
        for c in match.group(0)[1:match.group(0).rindex(b"*")]:
            value ^= c
        if value != int(checksum, 16):
            self.bad += 1
            return
        self.last = now
        kind, f = kind.decode(), body.decode("ascii", "replace").split(",")
        try:
            if kind == "RMC" and len(f) > 8:
                if f[8][4:6] == "80" and (self.heard or f[0][0:2] > "02"):   # a satellite has told it the time, but not yet the date
                    self.clock = f"{f[0][0:2]}:{f[0][2:4]}:{f[0][4:6]} GMT, date not known yet"
                elif f[8][4:6] == "80":   # its clock starts at 0:00 in 1980 when it has lost all power
                    self.clock = f"not set. The GPS was switched on {int(f[0][0:2]) * 60 + int(f[0][2:4])} min {f[0][4:6]} s ago"
                elif f[0] and f[8]:
                    self.clock = f"20{f[8][4:6]}-{f[8][2:4]}-{f[8][0:2]} {f[0][0:2]}:{f[0][2:4]}:{f[0][4:6]} GMT"
            elif kind == "GGA" and len(f) > 6:
                self.fix = f[5] not in ("", "0")
                self.used = int(f[6] or 0)
                if self.fix:
                    self.position = f"{degrees(f[1], f[2]):.5f}, {degrees(f[3], f[4]):.5f}"
            elif kind == "GSV":
                system = SYSTEMS.get(talker.decode(), talker.decode())
                for i in range(3, len(f) - 3, 4):
                    if f[i]:
                        self.satellites[(system, int(f[i]))] = (f[i + 1], int(f[i + 3] or 0), now)
                        self.heard = self.heard or bool(f[i + 3])
        except ValueError:
            self.bad += 1

    def current(self, now):
        self.satellites = {k: v for k, v in self.satellites.items() if now - v[2] < KEEP}
        return sorted(self.satellites.items(), key=lambda item: -item[1][1])


def degrees(text, side):
    whole = int(float(text) / 100)
    result = whole + (float(text) - whole * 100) / 60
    return -result if side in "SW" else result


def verdict(gps, heard, good, waited):
    if not gps.last or waited > 5:
        return "NOTHING from the GPS. Check its cable, and that Griduino is running."
    if gps.fix:
        return f"It HAS A POSITION, using {gps.used} satellites."
    if heard == 0:
        return "The GPS works, but it hears NO SATELLITES. It needs a better view of the sky."
    if good >= 4:
        return "Good signals. It is probably DOWNLOADING ORBITS. Keep it still, this takes 1 to 5 minutes."
    if heard >= 4:
        return f"It hears {heard}, but only {good} well. WEAK SIGNALS make the download fail and start again."
    return f"It hears {heard} of the 4 satellites it needs. It needs a better view of the sky."


def show(gps, started, best, now):
    satellites = gps.current(now)
    heard = [s for s in satellites if s[1][1] > 0]
    good = [s for s in heard if s[1][1] >= GOOD]
    best[0], best[1] = max(best[0], len(heard)), max(best[1], heard[0][1][1] if heard else 0)
    minutes, seconds = divmod(int(now - started), 60)
    lines = [f"PyPortal GPS monitor      watching for {minutes}:{seconds:02d}      Ctrl-C to stop", "",
             verdict(gps, len(heard), len(good), now - gps.last), "",
             f"Position    {gps.position if gps.fix else 'none'}",
             f"GPS clock   {gps.clock or 'not known yet'}",
             f"Satellites  {len(heard)} heard, {len(good)} with a good signal ({GOOD} dB or more)",
             f"Best so far {best[0]} heard at once, strongest {best[1]} dB", ""]
    for (system, number), (elevation, signal, _) in heard:
        lines.append(f"  {system:8}{number:4}  {signal:3} dB  {'#' * (signal // 2):26}{'good' if signal >= GOOD else 'weak'}"
                     f"{'   ' + elevation.lstrip('0').rjust(1, '0') + ' degrees high' if elevation else ''}")
    silent = [f"{system} {number}" for (system, number), v in satellites if v[1] == 0]
    if silent:
        lines += ["", "Expected, but not heard: " + ", ".join(silent)]
    if gps.bad:
        lines += ["", f"{gps.bad} damaged messages ignored"]
    print(("\033[H\033[J" if sys.stdout.isatty() else "\n") + "\n".join(lines), flush=True)
    new = not os.path.exists("gps_monitor.csv")
    with open("gps_monitor.csv", "a") as log:
        if new:
            log.write("computer time,position,heard,good,signals\n")
        log.write(f"{time.strftime('%Y-%m-%d %H:%M:%S')},{'yes' if gps.fix else 'no'},{len(heard)},{len(good)},"
                  f"{' '.join(f'{k[0]}{k[1]}={v[1]}' for k, v in heard)}\n")


def main():
    gps, best, started, shown, port, data, asked = Gps(), [0, 0], time.time(), 0, None, b"", 0
    try:
        while True:
            now = time.time()
            if port is None:
                names = sys.argv[1:2] or glob.glob("/dev/cu.usbmodem*") + glob.glob("/dev/ttyACM*")
                try:
                    port = os.open(names[0], os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
                    tty.setraw(port)
                    asked = 0
                except (IndexError, OSError):
                    port = None
                    print("Waiting for the PyPortal. Connect it to this computer by USB.", flush=True)
                    time.sleep(2)
                    continue
            try:
                if now - max(gps.last, asked) > 5:   # also after Griduino has restarted
                    os.write(port, b"start nmea\n")
                    asked = now
                if select.select([port], [], [], 0.2)[0]:
                    more = os.read(port, 4096)
                    if not more:
                        raise OSError
                    data += more
            except BlockingIOError:
                pass
            except OSError:
                os.close(port)
                port = None
                continue
            end = 0
            for match in SENTENCE.finditer(data):
                gps.sentence(match, now)
                end = match.end()
            data = data[end:][-2000:]
            if now - shown >= 1 and now - started > 2:
                shown = now
                show(gps, started, best, now)
    except KeyboardInterrupt:
        print("\nStopped. The readings are in gps_monitor.csv")
        if port is not None:
            os.write(port, b"stop nmea\n")


if __name__ == "__main__":
    main()
