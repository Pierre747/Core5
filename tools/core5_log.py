#!/usr/bin/env python3
"""Collect the CORE5 serial log of a Tab5 over USB, then summarise it.

Plug the Tab5 in with a USB-C data cable and run:

    python3 tools/core5_log.py            # restarts the Tab5, records 2 minutes
    python3 tools/core5_log.py -s 300     # 5 minutes
    python3 tools/core5_log.py --no-reset # keeps the Tab5 running, records from now
    python3 tools/core5_log.py --sd       # the logs written on the microSD (0.9.22):
                                          # then touch Options › Diagnostic › SEND OVER USB

Ctrl+C stops the recording early. The log is printed live and saved under
~/core5-logs/ (one file per run, named after the firmware version and the
time); a summary follows: firmware, why the chip started (a crash shows
there), screen, memory, the performance lines, the busiest tasks, every
warning and error, and any crash report. The microSD stays in the Tab5.

Needs pyserial: sudo pacman -S python-pyserial (or pip install pyserial).
"""
import argparse
import datetime
import glob
import os
import re
import sys
import time

try:
    import serial
except ImportError:
    sys.exit("pyserial is missing: sudo pacman -S python-pyserial")

ANSI = re.compile(r"\x1b\[[0-9;]*m")
LINE = re.compile(r"^([EWID]) \((\d+)\) ([^:]+): (.*)$")
# Crash reports; a plain restart (the ROM's "rst:" banner) is not one: the
# firmware's "start:" line says why it started.
CRASH = ("Guru Meditation", "abort()", "Backtrace:", "panic'ed", "assert failed", "Stack canary", "LoadProhibited",
         "StoreProhibited", "IllegalInstruction", "Task watchdog", "Interrupt wdt", "Brownout")


def find_port():
    ports = sorted(glob.glob("/dev/ttyACM*")) + sorted(glob.glob("/dev/ttyUSB*"))
    if not ports:
        sys.exit("No Tab5 found: plug it in with a USB-C data cable (no /dev/ttyACM*).")
    return ports[0]


def open_port(port, wait=5.0):
    """Opens the port, waiting for it to come back after a restart."""
    end = time.monotonic() + wait
    while True:
        try:
            s = serial.Serial(port, 115200, timeout=0.2)
            try:
                s.dtr = False  # never hold the boot strap: a restart must run the firmware
            except (serial.SerialException, OSError):
                pass  # not a USB serial port (a test): no control lines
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
                print(text, flush=True)
    except KeyboardInterrupt:
        print("\nStopped.", flush=True)
    finally:
        s.close()
    if partial:
        lines.append(ANSI.sub("", partial.decode("utf-8", "replace")))
    return lines


def summary(lines):
    out = []
    first = {}
    for key, pattern in (("Firmware", r"core5: CORE5 "), ("Start", r"core5: start: "), ("Screen", r"tab5: screen"),
                         ("Rotation", r"rotation: "), ("Display", r"LVGL \d+x\d+"), ("Memory", r"memory left"),
                         ("GPS", r"tab5-gps: ")):
        for l in lines:
            if re.search(pattern, l):
                m = LINE.match(l)
                text = m.group(4) if m else l
                first[key] = text[len("start: "):] if key == "Start" and text.startswith("start: ") else text
                break
    for key in ("Firmware", "Start", "Screen", "Display", "Rotation", "Memory", "GPS"):
        out.append(f"{key:9} {first.get(key, '(not in the log: it starts at a restart)')}")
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
    c6l = [l.split("c6l: ", 1)[1] for l in lines if "c6l: " in l]
    if c6l:
        out.append(f"C6L       {len(c6l)} lines, the first ones:")
        out += ["  " + l for l in c6l[:6]]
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
    crash = [i for i, l in enumerate(lines) if any(c in l for c in CRASH) and "core5: start:" not in l]
    start = first.get("Start", "")
    if "CRASH" in start or "BROWN-OUT" in start:
        out.append(f"Warning   the previous run ended badly: {start}")
    if crash:
        out.append("Crash     a crash report or a restart is in the log:")
        start = max(0, crash[0] - 3)
        out += ["  " + l for l in lines[start:start + 40]]
    return out


def fetch_sd(port, out_root, wait_s=180):
    """Waits for the files the Tab5 sends (Options › Diagnostic › SEND OVER
    USB, 0.9.22) and saves them; the Tab5 keeps running."""
    stamp = datetime.datetime.now().strftime("%Y-%m-%d_%H-%M-%S")
    folder = os.path.join(out_root, f"sd_{stamp}")
    s = open_port(port)
    print("Listening. On the Tab5: Options › Diagnostic › SEND OVER USB (ENVOYER PAR USB).")
    print("Sur la Tab5 : Options › Diagnostic › ENVOYER PAR USB.\n")
    buf, current, lines, saved = b"", None, [], []
    end = time.monotonic() + wait_s
    try:
        while time.monotonic() < end:
            buf += s.read(4096)
            while b"\n" in buf:
                raw, buf = buf.split(b"\n", 1)
                line = ANSI.sub("", raw.decode("utf-8", "replace").rstrip("\r"))
                if line.startswith("CORE5-FILE-BEGIN "):
                    name = os.path.basename(line.split(" ")[1])
                    current, lines = name, []
                    end = time.monotonic() + 60  # sending: give it time
                elif line.startswith("CORE5-FILE|") and current:
                    lines.append(line[len("CORE5-FILE|"):])
                elif line.startswith("CORE5-FILE-END ") and current:
                    os.makedirs(folder, exist_ok=True)
                    with open(os.path.join(folder, current), "w", encoding="utf-8") as f:
                        f.write("\n".join(lines) + "\n")
                    saved.append(current)
                    print(f"  {current}: {len(lines)} lines")
                    current = None
                elif line.startswith("CORE5-FILES-DONE"):
                    if not saved:
                        print("The Tab5 has no log on its microSD: touch WRITE THE LOGS first.")
                    else:
                        print(f"\nSaved in {folder}\nSend me these files.")
                    return
    except KeyboardInterrupt:
        pass
    finally:
        s.close()
    print("Nothing came: is CORE5 0.9.22 or later running, and was SEND OVER USB touched?" if not saved else
          f"\nStopped early; saved in {folder}")


def main():
    p = argparse.ArgumentParser(description="Collect and summarise the CORE5 serial log of a Tab5 over USB.")
    p.add_argument("-p", "--port", help="serial port (default: the first /dev/ttyACM*)")
    p.add_argument("-s", "--seconds", type=int, default=120, help="how long to record (default 120)")
    p.add_argument("--no-reset", action="store_true", help="do not restart the Tab5 first")
    p.add_argument("-o", "--out", default=os.path.expanduser("~/core5-logs"), help="folder for the logs")
    p.add_argument("--sd", action="store_true", help="fetch the logs written on the microSD (SEND OVER USB on the Tab5)")
    a = p.parse_args()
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
    version = next((m.group(1) for l in lines for m in [re.search(r"CORE5 (\d+\.\d+\.\d+)", l)] if m), None)
    if version:
        named = os.path.join(a.out, f"core5-{version}_{stamp}.log")
        os.replace(path, named)
        path = named
    print("\n==== Summary ====")
    print("\n".join(report))
    print(f"\nSaved: {path}\nSend me this file.")


if __name__ == "__main__":
    main()
