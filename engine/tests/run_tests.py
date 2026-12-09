#!/usr/bin/env python3
"""Engine tests: health evaluation on fixtures, daemon alert rules, web API.

usage: run_tests.py path/to/cdi          (a build made with DEV=1)
"""
import json
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

CDI = os.path.abspath(sys.argv[1])
FIX = Path(__file__).resolve().parent / "fixtures"
failures = []


def check(name, cond, detail=""):
    print(("  ok   " if cond else "  FAIL ") + name + (f"  [{detail}]" if detail and not cond else ""))
    if not cond:
        failures.append(name)


def scan(directory, settings=None):
    cmd = [CDI, "scan", "--fixtures", str(directory)]
    tmp = None
    if settings is not None:
        tmp = tempfile.NamedTemporaryFile("w", suffix=".json", delete=False)
        json.dump(settings, tmp)
        tmp.close()
        cmd += ["--settings", tmp.name]
    out = subprocess.run(cmd, capture_output=True, text=True, check=True).stdout
    if tmp:
        os.unlink(tmp.name)
    return {d["dev"]: d for d in json.loads(out)["drives"]}


def cgi(env, method="GET", query="", body=None):
    e = dict(os.environ, REQUEST_METHOD=method, QUERY_STRING=query, **env)
    data = b""
    if body is not None:
        data = json.dumps(body).encode()
        e["CONTENT_LENGTH"] = str(len(data))
    out = subprocess.run([CDI, "cgi"], input=data, capture_output=True, env=e).stdout.decode()
    head, _, payload = out.partition("\r\n\r\n")
    return int(head.split()[1]), json.loads(payload)


print("health rules — mock-up drives")
d = scan(FIX / "demo")
check("five drives found", len(d) == 5, str(list(d)))
check("WD Red drives are Good", d["sata1"]["status"] == "good" and d["sata2"]["status"] == "good")
check("Seagate IronWolf is Good", d["sata3"]["status"] == "good", d["sata3"]["status"])
t = d["sata4"]
check("Toshiba with 05 raw 8 is Caution", t["status"] == "caution", t["status"])
check("  trigger is attribute 05, raw 8, caution at 1", t["triggers"] == [{"id": "05", "status": "caution", "rawNum": 8, "cur": 100, "thr": 50, "cautionAt": 1}], str(t["triggers"]))
a05 = next(a for a in t["attributes"] if a["id"] == "05")
check("  05 row as in the mock-up", (a05["cur"], a05["wor"], a05["thr"], a05["raw"]) == (100, 100, 50, "000000000008"), str(a05))
check("  18 attribute rows", len(t["attributes"]) == 18, str(len(t["attributes"])))
check("  temperature 38 °C, 33,740 h, 110 power cycles", (t["temperature"], t["powerOnHours"], t["powerOnCount"]) == (38, 33740, 110), str((t["temperature"], t["powerOnHours"], t["powerOnCount"])))
check("  identity decoded", (t["model"], t["firmware"], t["serial"], t["rotation"]) == ("TOSHIBA HDWG480", "0601", "71Q0A0K7PB", 7200), str((t["model"], t["firmware"], t["serial"], t["rotation"])))
check("  interface and standard", t["interface"] == "Serial ATA" and t["transferMode"] == "SATA/600 | SATA/600" and t["standard"].startswith("ACS-3"), t["standard"])
check("  self-test log read", t["selfTest"]["supported"] and t["selfTest"]["log"][0]["result"] == "passed" and t["selfTest"]["log"][0]["type"] == "short", str(t["selfTest"])[:200])
n = d["nvme0n1"]
check("NVMe is Good with 96 % life", n["status"] == "good" and n["life"] == 96, f'{n["status"]} {n["life"]}')
check("  NVMe temperature, link, size", (n["temperature"], n["transferMode"], n["sizeText"]) == (44, "PCIe 3.0 x4 | PCIe 3.0 x4", "500 GB"), str((n["temperature"], n["transferMode"], n["sizeText"])))
check("  NVMe self-test supported", n["selfTest"]["supported"] and n["selfTest"]["log"][0]["result"] == "passed", str(n["selfTest"]))
check("  NVMe host writes in GB", n["hostWritesGB"] is not None and 16000 < n["hostWritesGB"] < 20000, str(n["hostWritesGB"]))

print("health rules — user thresholds")
d2 = scan(FIX / "demo", {"healthStatus": {"t05": 0}})
check("05 threshold 0 ignores the attribute", d2["sata4"]["status"] == "good", d2["sata4"]["status"])
d2 = scan(FIX / "demo", {"healthStatus": {"t05": 9}})
check("05 threshold 9 > raw 8 is Good", d2["sata4"]["status"] == "good", d2["sata4"]["status"])
d2 = scan(FIX / "demo", {"healthStatus": {"tFF": 97}})
check("life threshold 97 % puts the 96 % NVMe in Caution", d2["nvme0n1"]["status"] == "caution", d2["nvme0n1"]["status"])

print("health rules — edge cases")
c = scan(FIX / "cases")
check("Current below vendor Threshold is Bad", c["sata1"]["status"] == "bad", c["sata1"]["status"])
check("  failed extended self-test reported", c["sata1"]["selfTest"]["log"][0]["result"] == "failed", str(c["sata1"]["selfTest"]["log"]))
check("pending sectors (C5) give Caution", c["sata2"]["status"] == "caution" and c["sata2"]["triggers"][0]["id"] == "C5", str(c["sata2"]["triggers"]))
check("drive in standby is not queried", c["sata3"].get("asleep") is True and "model" not in c["sata3"], str(c["sata3"])[:120])
c2 = scan(FIX / "cases", {"monitoring": {"noWake": False}})
check("  ... unless waking is allowed", c2["sata3"].get("asleep") is False and c2["sata3"]["status"] == "good")
s = c["sata4"]
check("Samsung SATA SSD detected", s["isSsd"] and s["smartKey"] == "SmartSamsung", s["smartKey"])
check("  life 9 % from B1 gives Caution", s["life"] == 9 and s["status"] == "caution", f'{s["life"]} {s["status"]}')
check("NVMe critical warning is Bad", c["nvme0n1"]["status"] == "bad", c["nvme0n1"]["status"])
check("NVMe at 95 % used is Caution (life 5 %)", c["nvme1n1"]["status"] == "caution" and c["nvme1n1"]["life"] == 5, f'{c["nvme1n1"]["status"]} {c["nvme1n1"]["life"]}')

print("daemon — alerts and history")
work = Path(tempfile.mkdtemp(prefix="cdi-test-"))
var, run, fx, notes = work / "var", work / "run", work / "fx", work / "notify.log"
var.mkdir(); shutil.copytree(FIX / "demo", fx)
hook = work / "hook.sh"
hook.write_text(f'#!/bin/sh\necho "$@" >> {notes}\n'); hook.chmod(0o755)
env = dict(os.environ, CDI_RUN=str(run), CDI_NOTIFY_CMD=str(hook))


def daemon_once():
    subprocess.run([CDI, "daemon", "--var", str(var), "--fixtures", str(fx), "--once"], env=env, check=True)
    return json.loads((run / "state.json").read_text())


st = daemon_once()
check("state published", len(st["drives"]) == 5 and st["engine"])
log = notes.read_text() if notes.exists() else ""
check("first scan notifies the Caution drive", "status_caution Drive 4 (TOSHIBA HDWG480) 05=8" in log, log)
check("  and only that one", log.count("\n") == 1, log)
events = json.loads((var / "events.json").read_text())
check("event 601 recorded", [e["code"] for e in events] == [601], str(events))
st = daemon_once()
check("second scan: no repeated alert", notes.read_text().count("\n") == 1)
# degrade: Drive 4 gets more reallocated sectors, Drive 1 starts failing
import importlib.util
spec = importlib.util.spec_from_file_location("mk", Path(__file__).resolve().parents[2] / "tools" / "mkfixtures.py")
mk = importlib.util.module_from_spec(spec); spec.loader.exec_module(mk)
mk.hdd(fx / "4-sata4.cdi", "sata4", 4, "TOSHIBA HDWG480", "71Q0A0K7PB", "0601", 8001, 7200, mk.toshiba(realloc=24), mk.TOSHIBA_THR, [])
mk.hdd(fx / "1-sata1.cdi", "sata1", 1, "WDC WD40EFZX-68AWUN0", "WD-WX12D80A1K7L", "81.00B81", 4000, 5400, mk.wd_red(55, 21100), mk.WD_THR, [])
st = daemon_once()
log = notes.read_text()
check("05 raw value increase notified (8 -> 24)", "attribute Drive 4 (TOSHIBA HDWG480) 05 8 24" in log, log)
check("C4 increase notified", "attribute Drive 4 (TOSHIBA HDWG480) C4 8 24" in log, log)
check("temperature alert at 55 °C (limit 50)", "temperature Drive 1 (WDC WD40EFZX-68AWUN0) 55 50" in log, log)
rows = (var / "history" / f'{st["drives"][3]["id"]}.csv').read_text().strip().split("\n")
check("history has one row per scan", len(rows) == 3 and rows[-1].split(",")[4] == "24", str(rows))

print("web API")
cenv = dict(CDI_VAR=str(var), CDI_RUN=str(run), CDI_DEV_NOAUTH="1")
code, j = cgi(cenv, query="m=state")
check("state", code == 200 and j["ok"] and len(j["state"]["drives"]) == 5 and j["settings"]["monitoring"]["intervalMinutes"] == 10, str(j)[:200])
check("  service reported as not running", j["serviceRunning"] is False)
code, j = cgi(cenv, query=f'm=history&id={st["drives"][3]["id"]}&series=05&days=1')
check("history series", code == 200 and [p[1] for p in j["points"]] == [8, 8, 24], str(j))
code, j = cgi(cenv, query="m=history&id=../../etc/passwd")
check("path traversal in id refused", code == 400, str(code))
code, j = cgi(cenv, query="m=settings")
check("GET on a changing call refused", code == 405, str(code))
code, j = cgi(cenv, "POST", "m=settings", {"thresholds": {"hddTemp": 999, "evil": 1}, "monitoring": {"intervalMinutes": 7}, "junk": True})
saved = json.loads((var / "settings.json").read_text())
check("settings saved, clamped and stripped", code == 200 and saved["thresholds"] == {"hddTemp": 90, "ssdTemp": 60} and saved["monitoring"]["intervalMinutes"] == 10 and "junk" not in saved, str(saved))
code, j = cgi(cenv, "POST", "m=refresh")
check("refresh without service says so", j == {"ok": False, "error": "service_not_running"}, str(j))
code, j = cgi(cenv, "POST", "m=selftest", {"id": "all", "kind": "format"})
check("unknown self-test kind refused", code == 400, str(code))
code, j = cgi(dict(CDI_VAR=str(var), CDI_RUN=str(run)), query="m=state")
check("no DSM session: 401", code == 401, str(code))

print("daemon — live requests")
p = subprocess.Popen([CDI, "daemon", "--var", str(var), "--fixtures", str(fx)], env=env)
import time
for _ in range(50):
    if (run / "daemon.pid").exists():
        break
    time.sleep(0.1)
time.sleep(0.5)
code, j = cgi(cenv, "POST", "m=refresh")
check("refresh through the running service", code == 200 and j.get("ok") is True, str(j))
code, j = cgi(cenv, "POST", "m=selftest", {"id": st["drives"][0]["id"], "kind": "short"})
check("self-test started on one drive", code == 200 and j.get("ok") is True, str(j))
code, j = cgi(cenv, query="m=state")
check("  event 801 visible", any(e["code"] == 801 for e in j["state"]["events"]) and j["serviceRunning"] is True, str(j["state"]["events"])[-200:])
p.terminate(); p.wait(timeout=10)
check("service stops cleanly", p.returncode == 0 and not (run / "daemon.pid").exists(), str(p.returncode))
shutil.rmtree(work)

print()
if failures:
    print(f"{len(failures)} FAILED: " + "; ".join(failures))
    sys.exit(1)
print("all tests passed")
