#!/usr/bin/env python3
"""Collect the CORE5 serial log of a Tab5 over USB, then summarise it.

Plug the Tab5 in with a USB-C data cable and run:

    python3 tools/core5_log.py            # restarts the Tab5, records 2 minutes
    python3 tools/core5_log.py -s 300     # 5 minutes
    python3 tools/core5_log.py --no-reset # keeps the Tab5 running, records from now
    python3 tools/core5_log.py --sd       # the logs written on the microSD (0.9.22):
                                          # then touch Options › Diagnostic › SEND OVER USB;
                                          # files already received are not saved again
                                          # (~/core5-logs/received.txt), then ERASE THE
                                          # SENT LOGS on the Tab5 clears them (0.9.24)

Ctrl+C stops the recording early. The log is printed live and saved under
~/core5-logs/ (one file per run, named after the firmware version and the
time); a summary follows: firmware, why the chip started (a crash shows
there), screen, memory, the performance lines, the busiest tasks, every
warning and error, and any crash report. The microSD stays in the Tab5.

Needs pyserial: sudo pacman -S python-pyserial (or pip install pyserial).
"""
import argparse
import base64
import binascii
import hashlib
import datetime
import glob
import os
import re
import sys
import time

try:
    import serial
except ImportError:
    serial = None  # said by open_port(); --selftest runs without it

ANSI = re.compile(r"\x1b\[[0-9;]*m")
LINE = re.compile(r"^([EWID]) \((\d+)\) ([^:]+): (.*)$")
# Crash reports; a plain restart (the ROM's "rst:" banner) is not one: the
# firmware's "start:" line says why it started.
CRASH = ("Guru Meditation", "abort()", "Backtrace:", "panic'ed", "assert failed", "Stack canary", "LoadProhibited",
         "StoreProhibited", "IllegalInstruction", "Task watchdog", "Interrupt wdt", "Brownout")


def find_port():
    """The Tab5's port on Linux, macOS and Windows: the Espressif USB device
    (vendor 0x303A) first, then the usual names."""
    if serial is not None:
        try:
            from serial.tools import list_ports
            found = sorted(list_ports.comports(), key=lambda p: p.device)
            esp = [p.device for p in found if p.vid == 0x303A]
            if len(esp) > 1:
                # 0.9.43: a C6L (or another ESP32) on the PC too: the same
                # Espressif ids, so the first one may not be the Tab5.
                print("Several Espressif devices: " + ", ".join(esp) + ". Taken: " + esp[0] +
                      ". If it is not the Tab5 (lines without \"core5:\"), give its port with -p, "
                      "or unplug the other one from the PC.", flush=True)
            if esp:
                return esp[0]
        except Exception:  # an old pyserial: the names below
            pass
    ports = (sorted(glob.glob("/dev/ttyACM*")) + sorted(glob.glob("/dev/cu.usbmodem*")) +
             sorted(glob.glob("/dev/ttyUSB*")))
    if not ports:
        sys.exit("No Tab5 found: plug it in with a USB-C data cable, or give its port with -p "
                 "(COM3 on Windows, /dev/cu.usbmodem… on macOS, /dev/ttyACM0 on Linux).")
    return ports[0]


def open_port(port, wait=5.0):
    """Opens the port, waiting for it to come back after a restart."""
    if serial is None:
        sys.exit("pyserial is missing: sudo pacman -S python-pyserial")
    end = time.monotonic() + wait
    while True:
        try:
            # 0.9.51: both control lines set low BEFORE the port opens. Opened
            # plainly, the system raises DTR and RTS, and lowering DTR next
            # while RTS was still up restarted the Tab5 (seen on 20/12: the
            # log of a cold start began with a USB restart, --no-reset or not).
            s = serial.Serial()
            s.port = port
            s.baudrate = 115200
            s.timeout = 0.2
            # 1.0.4: on Linux and macOS, the system raises both lines when the
            # port opens, then pyserial lowers DTR before RTS: for a moment
            # DTR is low with RTS still high, the Tab5's reset (31/12: a
            # 4-hour run on battery restarted by a --no-reset capture). So
            # there, DTR is left alone at opening (dsrdtr), RTS lowered
            # first, DTR after.
            posix = os.name == "posix"
            try:
                s.dtr = False  # never hold the boot strap: a restart must run the firmware
                s.rts = False  # never pull the reset line on opening
                if posix:
                    s.dsrdtr = True  # pyserial leaves DTR as it is when it opens
            except (serial.SerialException, OSError, ValueError):
                pass  # not a USB serial port (a test): no control lines
            s.open()
            if posix:
                try:
                    s.rts = False  # RTS low first...
                    s.dsrdtr = False
                    s.dtr = False  # ...then DTR: never DTR low with RTS high
                except (serial.SerialException, OSError, ValueError):
                    pass
            return s
        except (serial.SerialException, OSError) as e:
            if time.monotonic() > end:
                sys.exit(f"Cannot open {port}: {e}\n(Another program, such as picocom, may hold it.)")
            time.sleep(0.2)


def restart(s):
    """Restarts the chip through the USB serial lines, as esptool does."""
    try:
        s.dtr = False
        s.rts = True
        time.sleep(0.1)
        s.rts = False
        return True
    except (serial.SerialException, OSError):
        return False


def record(port, seconds, do_reset, out):
    s = open_port(port)
    if do_reset and restart(s):
        print(f"Tab5 restarted on {port}; recording for {seconds} s (Ctrl+C to stop).", flush=True)
    elif do_reset:
        print(f"Could not restart the Tab5 from {port}: press its RESET button now.", flush=True)
    else:
        print(f"Recording {port} for {seconds} s (Ctrl+C to stop).", flush=True)
    lines, partial = [], b""
    end = time.monotonic() + seconds
    try:
        while time.monotonic() < end:
            try:
                data = s.read(4096)
            except (serial.SerialException, OSError):
                s.close()  # the USB port went away during the restart: reopen it
                s = open_port(port)
                continue
            if not data:
                continue
            partial += data
            *complete, partial = partial.split(b"\n")
            for raw in complete:
                text = ANSI.sub("", raw.decode("utf-8", "replace")).rstrip("\r")
                lines.append(text)
                out.write(text + "\n")
                if not text.startswith("CORE5-FILE"):
                    print(text, flush=True)
                elif text.startswith("CORE5-FILE-BEGIN "):
                    print("  (microSD file arriving: " + text.split(" ", 2)[1] + ")", flush=True)
    except KeyboardInterrupt:
        print("\nStopped.", flush=True)
    finally:
        s.close()
    if partial:
        lines.append(ANSI.sub("", partial.decode("utf-8", "replace")))
    return lines


def endurance(lines):
    """0.9.43: for a long recording, how long the last start ran and how its
    memory went (first, last and lowest internal RAM, PSRAM): a leak shows as
    a free memory that keeps going down."""
    stamps = [int(m.group(2)) for l in lines for m in [LINE.match(l)] if m and m.group(2).isdigit()]
    mem = [(int(m.group(1)), int(m.group(2)), int(m.group(3)))
           for l in lines if "core5: memory:" in l
           for m in [re.search(r"internal (\d+) KB free \(lowest (\d+) KB.*PSRAM (\d+) KB", l)] if m]
    if not stamps or len(mem) < 2:
        return []
    up = max(stamps) // 1000
    out = [f"Duration  {up // 3600} h {up % 3600 // 60:02d} min since the last start ({len(mem)} memory readings)"]
    first, last = mem[0], mem[-1]
    lowest = min(m[1] for m in mem)
    out.append(f"  internal RAM free: {first[0]} KB at first, {last[0]} KB at the end; lowest ever {lowest} KB")
    out.append(f"  PSRAM free: {first[2]} KB at first, {last[2]} KB at the end")
    if up >= 1800 and len(mem) >= 6:
        third = len(mem) // 3
        early = sum(m[0] for m in mem[third:2 * third]) / max(1, third)
        late = sum(m[0] for m in mem[2 * third:]) / max(1, len(mem) - 2 * third)
        trend = "steady" if late >= early - 4 else f"down by about {early - late:.0f} KB (watch it)"
        out.append(f"  trend over the run: {trend}")
    return out


def summary(lines):
    out = []
    first = {}
    begins = [i for i, l in enumerate(lines) if re.search(r"core5: CORE5 ", l)]
    last_start = lines[begins[-1]:] if begins else lines
    for key, pattern in (("Firmware", r"core5: CORE5 "), ("Start", r"core5: start: "), ("Screen", r"tab5: screen"),
                         ("Rotation", r"rotation: "), ("Display", r"LVGL \d+x\d+"), ("Memory", r"memory left"),
                         ("GPS", r"tab5-gps: ")):
        # 0.9.35: the last start of the file (an update or RESTART during the
        # recording starts a new one, often on another version).
        for l in last_start:
            if re.search(pattern, l):
                m = LINE.match(l)
                text = m.group(4) if m else l
                first[key] = text[len("start: "):] if key == "Start" and text.startswith("start: ") else text
                break
    for key in ("Firmware", "Start", "Screen", "Display", "Rotation", "Memory", "GPS"):
        out.append(f"{key:9} {first.get(key, '(not in the log: it starts at a restart)')}")
    starts = sum(1 for l in lines if re.search(r"core5: CORE5 ", l))
    if starts > 1:
        out.append(f"Starts    {starts} in this log; the lines above are those of the last one")
    perf = [l for l in lines if "core5: perf:" in l]
    if perf:
        out.append(f"Perf      {len(perf)} measurements, the last ones:")
        out += ["  " + l.split("perf: ", 1)[1] for l in perf[-3:]]
        busy = [int(m.group(1)) for l in perf for m in [re.search(r"busy (\d+) %", l)] if m]
        if busy:
            out.append(f"  LVGL busy: average {sum(busy) // len(busy)} %, max {max(busy)} %")
    tasks = [l for l in lines if "core5: tasks:" in l]
    if tasks:
        out.append("Tasks     " + tasks[-1].split("tasks: ", 1)[1])
    battery = [l for l in lines if "core5: battery:" in l]
    if battery:
        out.append("Battery   " + battery[-1].split("battery: ", 1)[1])
    # The radio: the Grove port (c6l:, radio: since 0.9.41), the USB-A port
    # (0.9.26) and Bluetooth (ble-radio:, 0.9.36).
    tags = ("c6l: ", "radio: ", "usb-radio: ", "ble-radio: ")
    radio = []
    for l in lines:
        for t in tags:
            if t in l and not (t == "radio: " and ("usb-radio: " in l or "ble-radio: " in l)):
                radio.append(l.split(t, 1)[-1])
                break
    if radio:
        out.append(f"Radio     {len(radio)} lines, the first ones:")
        out += ["  " + l for l in radio[:6]]
    problems = {}
    for l in lines:
        m = LINE.match(l)
        if m and m.group(1) in "EW":
            key = f"{m.group(1)} {m.group(3)}: {re.sub(r'[0-9]+', '#', m.group(4))}"
            problems.setdefault(key, [0, l])[0] += 1
        elif l.startswith("[Warn]") or l.startswith("[Error]"):
            key = l[:120]
            problems.setdefault(key, [0, l])[0] += 1
    if problems:
        out.append(f"Problems  {sum(v[0] for v in problems.values())} warnings or errors, {len(problems)} kinds:")
        for key, (count, example) in sorted(problems.items(), key=lambda kv: -kv[1][0])[:20]:
            out.append(f"  {count:4} x {example}")
    else:
        out.append("Problems  none")
    out += endurance(last_start)
    crash = [i for i, l in enumerate(lines) if any(c in l for c in CRASH) and "core5: start:" not in l]
    start = first.get("Start", "")
    if "CRASH" in start or "BROWN-OUT" in start:
        out.append(f"Warning   the previous run ended badly: {start}")
    if crash:
        out.append("Crash     a crash report or a restart is in the log:")
        start = max(0, crash[0] - 3)
        out += ["  " + l for l in lines[start:start + 40]]
    return out


class SdFiles:
    """The files of SEND OVER USB, from the prefixed lines: text logs line by
    line (CORE5-FILE|), other files in base64 (CORE5-FILE64|, 0.9.24)."""

    def __init__(self):
        self.files, self.done, self._name, self._text, self._b64, self._size = [], False, None, [], [], -1

    def feed(self, line):
        """True once the Tab5 said it sent everything."""
        if line.startswith("CORE5-FILE-BEGIN "):
            parts = line.split(" ")
            self._name = os.path.basename(parts[1]) if len(parts) > 1 else None
            self._size = int(parts[2]) if len(parts) > 2 and parts[2].lstrip("-").isdigit() else -1
            self._text, self._b64 = [], []
        elif line.startswith("CORE5-FILE|") and self._name:
            self._text.append(line[len("CORE5-FILE|"):])
        elif line.startswith("CORE5-FILE64|") and self._name:
            self._b64.append(line[len("CORE5-FILE64|"):].strip())
        elif line.startswith("CORE5-FILE-END ") and self._name:
            if self._b64:
                try:
                    data = base64.b64decode("".join(self._b64), validate=True)
                except (ValueError, binascii.Error):
                    data = None
                ok = data is not None and (self._size < 0 or len(data) == self._size)
            else:
                data, ok = ("\n".join(self._text) + "\n").encode("utf-8"), True
            self.files.append((self._name, data if ok else None))
            self._name = None
        elif line.startswith("CORE5-FILES-DONE"):
            self.done = True
        return self.done


def received_index(out_root):
    path = os.path.join(out_root, "received.txt")
    seen = set()
    try:
        with open(path, encoding="utf-8") as f:
            seen = {l.split(" ", 1)[0] for l in f if l.strip()}
    except OSError:
        pass
    return path, seen


def save_sd(files, out_root, folder):
    """Saves the files never received before (same content: same SHA-256);
    returns (new names, names already received, damaged names)."""
    index, seen = received_index(out_root)
    new, again, broken = [], [], []
    for name, data in files:
        if data is None:
            broken.append(name)
            continue
        digest = hashlib.sha256(data).hexdigest()
        if digest in seen:
            again.append(name)
            continue
        os.makedirs(folder, exist_ok=True)
        with open(os.path.join(folder, name), "wb") as f:
            f.write(data)
        with open(index, "a", encoding="utf-8") as f:
            f.write(f"{digest} {name}\n")
        seen.add(digest)
        new.append(name)
    return new, again, broken


def fetch_sd(port, out_root, wait_s=180):
    """Waits for the files the Tab5 sends (Options › Diagnostic › SEND OVER
    USB, 0.9.22) and saves the new ones; the Tab5 keeps running."""
    stamp = datetime.datetime.now().strftime("%Y-%m-%d_%H-%M-%S")
    folder = os.path.join(out_root, f"sd_{stamp}")
    s = open_port(port)
    print("Listening. On the Tab5: Options › Diagnostic › SEND OVER USB (ENVOYER PAR USB).")
    print("Sur la Tab5 : Options › Diagnostic › ENVOYER PAR USB.\n")
    buf, sd = b"", SdFiles()
    end = time.monotonic() + wait_s
    try:
        while time.monotonic() < end and not sd.done:
            buf += s.read(4096)
            while b"\n" in buf and not sd.done:
                raw, buf = buf.split(b"\n", 1)
                line = ANSI.sub("", raw.decode("utf-8", "replace").rstrip("\r"))
                if line.startswith("CORE5-FILE-BEGIN "):
                    end = time.monotonic() + 60  # sending: give it time
                n = len(sd.files)
                sd.feed(line)
                if len(sd.files) > n:
                    name, data = sd.files[-1]
                    print(f"  {name}: " + (f"{len(data)} bytes" if data is not None else "damaged on the way"))
    except KeyboardInterrupt:
        pass
    finally:
        s.close()
    if not sd.files:
        print("The Tab5 has no log on its microSD: touch WRITE THE LOGS first." if sd.done else
              "Nothing came: is CORE5 0.9.22 or later running, and was SEND OVER USB touched?")
        return
    new, again, broken = save_sd(sd.files, out_root, folder)
    if new:
        print(f"\n{len(new)} new file(s) saved in {folder}\nSend me these files.")
    if again:
        print(f"{len(again)} file(s) already received before, not saved again: " + ", ".join(again))
    if broken:
        print(f"{len(broken)} file(s) damaged on the way, send again: " + ", ".join(broken))
    if not broken:
        print("\nOn the Tab5 you can now touch ERASE THE SENT LOGS, then CONFIRM (CORE5 0.9.24 or later).")
        print("Sur la Tab5, tu peux maintenant toucher EFFACER LES JOURNAUX ENVOYÉS, puis CONFIRMER.")
    if not sd.done:
        print("Stopped before the end: some files may be missing.")


def selftest():
    import tempfile
    pic = bytes(range(256)) * 3 + b"\xff\xd8"
    b64 = base64.b64encode(pic).decode()
    lines = ["I (1) core5: noise", "CORE5-FILE-BEGIN core5-log-001.txt 12", "CORE5-FILE|first", "W (2) x: in between",
             "CORE5-FILE|second", "CORE5-FILE-END core5-log-001.txt", f"CORE5-FILE-BEGIN qr_vue.bmp {len(pic)}"]
    lines += ["CORE5-FILE64|" + b64[i:i + 76] for i in range(0, len(b64), 76)]
    lines += ["CORE5-FILE-END qr_vue.bmp", "CORE5-FILE-BEGIN bad.bmp 10", "CORE5-FILE64|AAAA", "CORE5-FILE-END bad.bmp",
              "CORE5-FILES-DONE 3"]
    sd = SdFiles()
    for l in lines:
        sd.feed(l)
    assert sd.done and [n for n, _ in sd.files] == ["core5-log-001.txt", "qr_vue.bmp", "bad.bmp"]
    assert sd.files[0][1] == b"first\nsecond\n" and sd.files[1][1] == pic and sd.files[2][1] is None
    with tempfile.TemporaryDirectory() as root:
        new, again, broken = save_sd(sd.files, root, os.path.join(root, "sd_1"))
        assert new == ["core5-log-001.txt", "qr_vue.bmp"] and again == [] and broken == ["bad.bmp"]
        with open(os.path.join(root, "sd_1", "qr_vue.bmp"), "rb") as f:
            assert f.read() == pic
        new, again, broken = save_sd(sd.files, root, os.path.join(root, "sd_2"))
        assert new == [] and again == ["core5-log-001.txt", "qr_vue.bmp"] and not os.path.exists(os.path.join(root, "sd_2"))
    print("core5_log.py: SEND OVER USB files, base64 pictures, already received skipped: passed")


def main():
    p = argparse.ArgumentParser(description="Collect and summarise the CORE5 serial log of a Tab5 over USB.")
    p.add_argument("-p", "--port", help="serial port (default: the Tab5 found by itself; COM3, /dev/cu.usbmodem…, /dev/ttyACM0)")
    p.add_argument("-s", "--seconds", type=int, default=120, help="how long to record (default 120)")
    p.add_argument("--no-reset", action="store_true", help="do not restart the Tab5 first")
    p.add_argument("-o", "--out", default=os.path.expanduser("~/core5-logs"), help="folder for the logs")
    p.add_argument("--sd", action="store_true", help="fetch the logs written on the microSD (SEND OVER USB on the Tab5)")
    p.add_argument("--selftest", action="store_true", help=argparse.SUPPRESS)
    a = p.parse_args()
    if a.selftest:
        selftest()
        return
    port = a.port or find_port()
    os.makedirs(a.out, exist_ok=True)
    if a.sd:
        fetch_sd(port, a.out)
        return
    stamp = datetime.datetime.now().strftime("%Y-%m-%d_%H-%M-%S")
    path = os.path.join(a.out, f"core5_{stamp}.log")
    with open(path, "w", encoding="utf-8") as f:
        lines = record(port, max(1, a.seconds), not a.no_reset, f)
        report = summary(lines)
        f.write("\n==== Summary ====\n" + "\n".join(report) + "\n")
    version = next((m.group(1) for l in reversed(lines) for m in [re.search(r"CORE5 (\d+\.\d+\.\d+)", l)] if m),
                   None)  # 0.9.35: the version of the last start
    if version:
        named = os.path.join(a.out, f"core5-{version}_{stamp}.log")
        os.replace(path, named)
        path = named
    print("\n==== Summary ====")
    print("\n".join(report))
    print(f"\nSaved: {path}\nSend me this file.")
    # 0.9.27 (14/12): SEND OVER USB touched while this recording ran: the
    # files came here instead of to --sd. They are kept the same way.
    sd = SdFiles()
    for line in lines:
        sd.feed(line)
    if sd.files:
        stamp_sd = datetime.datetime.now().strftime("%Y-%m-%d_%H-%M-%S")
        folder = os.path.join(a.out, f"sd_{stamp_sd}")
        new, again, broken = save_sd(sd.files, a.out, folder)
        if new:
            print(f"\nSEND OVER USB during the recording: {len(new)} new microSD file(s) saved in {folder}")
        if again:
            print(f"{len(again)} microSD file(s) already received before, not saved again: " + ", ".join(again))
        if broken:
            print(f"{len(broken)} microSD file(s) damaged on the way, send again: " + ", ".join(broken))


if __name__ == "__main__":
    main()
