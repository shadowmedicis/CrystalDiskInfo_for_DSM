#!/usr/bin/env python3
"""Build synthetic device fixtures (raw IDENTIFY / SMART / NVMe pages).

These are not captures of real drives: pages are assembled from the ATA and NVMe
specifications so that the engine can be tested without hardware. Real captures
made on a NAS with `cdi dump` use the same file format and can be dropped next
to them.

  demo/   the five drives of the UI mock-ups (docs/)
  cases/  edge cases for the health rules
"""
import struct
from pathlib import Path

OUT = Path(__file__).resolve().parent.parent / "engine" / "tests" / "fixtures"


def ata_string(s, n):
    b = s.ljust(n)[:n].encode("ascii")
    return b"".join(bytes([b[i + 1], b[i]]) for i in range(0, n, 2))  # byte-swapped words


def checksum(page):
    page = bytearray(page)
    page[511] = (-sum(page[:511])) & 0xFF
    return bytes(page)


def identify(model, serial, fw, sectors, rpm, ssd=False, minor=0x006D, major=0x07F0, trim=False):
    w = [0] * 256
    w[0] = 0x0040
    w[49] = 0x2F00
    w[53] = 0x0007
    w[60], w[61] = 0xFFFF, 0x0FFF
    w[63] = 0x0007
    w[64] = 0x0003
    w[75] = 0x001F
    w[76] = 0x010E          # SATA Gen1-3, NCQ
    w[77] = 0x0006          # current speed Gen3
    w[80] = major
    w[81] = minor
    w[82] = 0x746B          # SMART, write cache, ...
    w[83] = 0x7D09          # LBA48, APM
    w[84] = 0x6163          # GPL, SMART self-test
    w[85], w[86], w[87] = 0x7469, 0xBC09, 0x6163
    w[88] = 0x407F          # UDMA6 selected
    w[100] = sectors & 0xFFFF
    w[101] = (sectors >> 16) & 0xFFFF
    w[102] = (sectors >> 32) & 0xFFFF
    w[103] = (sectors >> 48) & 0xFFFF
    w[106] = 0x6003         # 4K physical / 512 logical
    w[168] = 0x0003 if ssd else 0x0002
    w[169] = 0x0001 if trim else 0
    w[217] = 1 if ssd else rpm
    page = bytearray(struct.pack("<256H", *w))
    page[20:40] = ata_string(serial.rjust(20), 20)
    page[46:54] = ata_string(fw, 8)
    page[54:94] = ata_string(model, 40)
    page[510] = 0xA5
    return checksum(page)


def smart_data(attrs, selftest_status=0x00, short_min=2, ext_min=480):
    page = bytearray(512)
    page[0:2] = struct.pack("<H", 0x0010)
    for i, (aid, flags, cur, worst, raw) in enumerate(attrs):
        off = 2 + i * 12
        page[off] = aid
        page[off + 1:off + 3] = struct.pack("<H", flags)
        page[off + 3] = cur
        page[off + 4] = worst
        page[off + 5:off + 11] = raw.to_bytes(6, "little")
    page[362] = 0x82
    page[363] = selftest_status
    page[367] = 0x5B        # self-test supported
    page[368:370] = struct.pack("<H", 0x0003)
    page[370] = 0x01
    page[372] = short_min
    if ext_min >= 255:
        page[373] = 0xFF
        page[375:377] = struct.pack("<H", ext_min)
    else:
        page[373] = ext_min
    return checksum(page)


def smart_thresholds(thr):
    page = bytearray(512)
    page[0:2] = struct.pack("<H", 0x0010)
    for i, (aid, t) in enumerate(thr):
        off = 2 + i * 12
        page[off] = aid
        page[off + 1] = t
    return checksum(page)


def selftest_log(entries):
    """entries: newest first, (kind, status_nibble, poh)."""
    page = bytearray(512)
    page[0:2] = struct.pack("<H", 1)
    ordered = list(reversed(entries))
    for i, (kind, status, poh) in enumerate(ordered[:21]):
        off = 2 + i * 24
        page[off] = kind
        page[off + 1] = status << 4
        page[off + 2:off + 4] = struct.pack("<H", poh & 0xFFFF)
        page[off + 5:off + 9] = b"\xff\xff\xff\xff"
    page[508] = len(ordered[:21])
    return checksum(page)


def write(path, meta, pages):
    lines = ["# synthetic fixture built by tools/mkfixtures.py"]
    lines += [f"{k}={v}" for k, v in meta.items()]
    lines += [f"{k}={v.hex()}" for k, v in pages.items()]
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text("\n".join(lines) + "\n")


def hdd(path, name, slot, model, serial, fw, size_gb, rpm, attrs, thr, tests, pool="RAID 5 (md2)", power=255, **kw):
    sectors = size_gb * 1000 * 1000 * 1000 // 512
    meta = dict(name=name, kind="ata", location=f"Drive {slot}", slot=slot, bus="sata", pool=pool,
                size_bytes=sectors * 512, power_mode=power)
    pages = dict(identify=identify(model, serial, fw, sectors, rpm, **kw),
                 smart_data=smart_data(attrs), smart_thresholds=smart_thresholds(thr),
                 smart_log_06=selftest_log(tests))
    write(path, meta, pages)


# id, flags, current, worst, raw
def wd_red(temp, poh, realloc=0, pending=0):
    return [(0x01, 0x2F, 200, 200, 0), (0x03, 0x27, 177, 172, 6108), (0x04, 0x32, 100, 100, 38),
            (0x05, 0x33, 200, 200, realloc), (0x07, 0x2E, 200, 200, 0), (0x09, 0x32, 72, 72, poh),
            (0x0A, 0x32, 100, 253, 0), (0x0B, 0x32, 100, 253, 0), (0x0C, 0x32, 100, 100, 38),
            (0xC0, 0x32, 200, 200, 21), (0xC1, 0x32, 200, 200, 1402), (0xC2, 0x22, 116, 104, temp),
            (0xC4, 0x32, 200, 200, realloc), (0xC5, 0x32, 200, 200, pending), (0xC6, 0x30, 100, 253, 0),
            (0xC7, 0x32, 200, 200, 0), (0xC8, 0x08, 100, 253, 0)]


WD_THR = [(0x01, 51), (0x03, 21), (0x04, 0), (0x05, 140), (0x07, 0), (0x09, 0), (0x0A, 0), (0x0B, 0), (0x0C, 0),
          (0xC0, 0), (0xC1, 0), (0xC2, 0), (0xC4, 0), (0xC5, 0), (0xC6, 0), (0xC7, 0), (0xC8, 0)]

SEAGATE = [(0x01, 0x0F, 82, 64, 151234567), (0x03, 0x03, 91, 90, 0), (0x04, 0x32, 100, 100, 41),
           (0x05, 0x33, 100, 100, 0), (0x07, 0x0F, 88, 60, 0x0000277A3B1C), (0x09, 0x32, 93, 93, 6412),
           (0x0A, 0x13, 100, 100, 0), (0x0C, 0x32, 100, 100, 41), (0xBB, 0x32, 100, 100, 0),
           (0xBC, 0x32, 100, 100, 0), (0xBE, 0x22, 63, 55, 0x25001F0025), (0xC0, 0x32, 100, 100, 30),
           (0xC1, 0x32, 100, 100, 1213), (0xC2, 0x22, 37, 45, 0x0015000025), (0xC5, 0x12, 100, 100, 0),
           (0xC6, 0x10, 100, 100, 0), (0xC7, 0x3E, 200, 200, 0), (0xF0, 0x00, 100, 253, 6398),
           (0xF1, 0x00, 100, 253, 31234567890), (0xF2, 0x00, 100, 253, 123456789012)]
SEAGATE_THR = [(0x01, 44), (0x03, 0), (0x04, 20), (0x05, 10), (0x07, 45), (0x09, 0), (0x0A, 97), (0x0C, 20),
               (0xBB, 0), (0xBC, 0), (0xBE, 40), (0xC0, 0), (0xC1, 0), (0xC2, 0), (0xC5, 0), (0xC6, 0), (0xC7, 0),
               (0xF0, 0), (0xF1, 0), (0xF2, 0)]


# Exactly the attribute table of docs/…2 - Drive Health.pdf
def toshiba(realloc=8, cur05=100):
    return [(0x01, 0x0B, 100, 100, 0), (0x02, 0x05, 100, 100, 0), (0x03, 0x27, 100, 100, 0x20F5),
            (0x04, 0x32, 100, 100, 0x4B4), (0x05, 0x33, cur05, cur05, realloc), (0x07, 0x0B, 100, 100, 0),
            (0x08, 0x05, 100, 100, 0), (0x09, 0x32, 16, 16, 0x83CC), (0x0A, 0x33, 100, 100, 0),
            (0x0C, 0x32, 100, 100, 0x6E), (0xBF, 0x32, 100, 100, 0), (0xC0, 0x32, 100, 100, 0x41),
            (0xC1, 0x32, 100, 100, 0x5B4), (0xC2, 0x22, 100, 100, 0x003100160026), (0xC4, 0x32, 100, 100, realloc),
            (0xC5, 0x32, 100, 100, 0), (0xC6, 0x30, 100, 100, 0), (0xC7, 0x32, 200, 200, 0)]


TOSHIBA_THR = [(0x01, 50), (0x02, 50), (0x03, 1), (0x04, 0), (0x05, 50), (0x07, 50), (0x08, 50), (0x09, 0),
               (0x0A, 30), (0x0C, 0), (0xBF, 0), (0xC0, 0), (0xC1, 0), (0xC2, 0), (0xC4, 0), (0xC5, 0), (0xC6, 0),
               (0xC7, 0)]


def nvme(path, name, slot, model, serial, fw, size_gb, temp_c, pct_used, spare=100, spare_thr=10, crit=0,
         written_units=35_500_000, poh=18200, role="cache"):
    ctrl = bytearray(4096)
    ctrl[0:2] = struct.pack("<H", 0x144D)
    ctrl[2:4] = struct.pack("<H", 0x144D)
    ctrl[4:24] = serial.ljust(20).encode()
    ctrl[24:64] = model.ljust(40).encode()
    ctrl[64:72] = fw.ljust(8).encode()
    ctrl[80:84] = bytes([0x00, 0x03, 0x01, 0x00])     # NVMe 1.3
    ctrl[256:258] = struct.pack("<H", 0x0017)          # OACS: self-test supported
    ctrl[266:268] = struct.pack("<H", 273 + 81)        # WCTEMP
    ctrl[268:270] = struct.pack("<H", 273 + 85)        # CCTEMP
    ctrl[316:318] = struct.pack("<H", 35)              # EDSTT minutes
    ns = bytearray(4096)
    lbas = size_gb * 1000 * 1000 * 1000 // 512
    ns[0:8] = struct.pack("<Q", lbas)
    ns[8:16] = struct.pack("<Q", lbas)
    ns[130] = 9
    log = bytearray(512)
    log[0] = crit
    log[1:3] = struct.pack("<H", 273 + temp_c)
    log[3], log[4], log[5] = spare, spare_thr, pct_used
    log[32:48] = (written_units * 2).to_bytes(16, "little")
    log[48:64] = written_units.to_bytes(16, "little")
    log[64:80] = (912_345_678).to_bytes(16, "little")
    log[80:96] = (1_234_567_890).to_bytes(16, "little")
    log[96:112] = (4321).to_bytes(16, "little")
    log[112:128] = (57).to_bytes(16, "little")
    log[128:144] = poh.to_bytes(16, "little")
    log[144:160] = (12).to_bytes(16, "little")
    log[200:202] = struct.pack("<H", 273 + temp_c)
    log[202:204] = struct.pack("<H", 273 + temp_c + 9)
    st = bytearray(564)
    for i in range(20):
        st[4 + i * 28] = 0x0F
    st[4] = 0x10                                        # short, completed without error
    st[8:16] = struct.pack("<Q", poh - 48)
    meta = dict(name=name, kind="nvme", location=f"M.2 Drive {slot}", slot=slot, bus="nvme", role=role,
                size_bytes=lbas * 512, pcie_link="PCIe 3.0 x4 | PCIe 3.0 x4", power_mode=255)
    write(path, meta, dict(nvme_id_ctrl=bytes(ctrl), nvme_id_ns=bytes(ns), nvme_log_02=bytes(log), nvme_log_06=bytes(st)))


def main():
    demo, cases = OUT / "demo", OUT / "cases"
    short_ok = lambda poh: [(1, 0, poh - 48), (2, 0, poh - 216), (1, 0, poh - 220)]
    hdd(demo / "1-sata1.cdi", "sata1", 1, "WDC WD40EFZX-68AWUN0", "WD-WX12D80A1K7L", "81.00B81", 4000, 5400,
        wd_red(34, 21090), WD_THR, short_ok(21090))
    hdd(demo / "2-sata2.cdi", "sata2", 2, "WDC WD40EFZX-68AWUN0", "WD-WX12D80A2M3R", "81.00B81", 4000, 5400,
        wd_red(35, 21088), WD_THR, short_ok(21088))
    hdd(demo / "3-sata3.cdi", "sata3", 3, "ST8000VN004-3CP101", "WWZ1A2B3", "SC60", 8000, 7200,
        SEAGATE, SEAGATE_THR, [(2, 0, 6412 - 216), (1, 0, 6412 - 380)])
    hdd(demo / "4-sata4.cdi", "sata4", 4, "TOSHIBA HDWG480", "71Q0A0K7PB", "0601", 8001, 7200,
        toshiba(), TOSHIBA_THR, short_ok(33740), minor=0x006D)
    nvme(demo / "5-nvme0n1.cdi", "nvme0n1", 1, "Samsung SSD 970 EVO Plus 500GB", "S4EVNX0M123456A", "2B2QEXM7", 500, 44, 4)

    # Bad: Current of 05 fell below the vendor threshold
    hdd(cases / "hdd-bad.cdi", "sata1", 1, "TOSHIBA HDWG480", "71Q0A0BAD1", "0601", 8001, 7200,
        toshiba(realloc=4200, cur05=40), TOSHIBA_THR, [(2, 7, 30000)])
    # Caution through C5 only
    hdd(cases / "hdd-pending.cdi", "sata2", 2, "WDC WD40EFZX-68AWUN0", "WD-WXPENDING01", "81.00B81", 4000, 5400,
        wd_red(41, 30000, pending=3), WD_THR, [])
    # Drive in standby: must not be queried
    hdd(cases / "hdd-standby.cdi", "sata3", 3, "WDC WD40EFZX-68AWUN0", "WD-WXSTANDBY01", "81.00B81", 4000, 5400,
        wd_red(30, 100), WD_THR, [], power=0)
    # SATA SSD (Samsung): life from B1 Wear Leveling Count
    samsung = [(0x05, 0x33, 100, 100, 0), (0x09, 0x32, 95, 95, 21000), (0x0C, 0x32, 99, 99, 310),
               (0xB1, 0x13, 9, 9, 1790), (0xB3, 0x13, 100, 100, 0), (0xB5, 0x32, 100, 100, 0),
               (0xB6, 0x32, 100, 100, 0), (0xB7, 0x13, 100, 100, 0), (0xBB, 0x32, 100, 100, 0),
               (0xBE, 0x32, 67, 52, 33), (0xC3, 0x1A, 200, 200, 0), (0xC7, 0x3E, 100, 100, 0),
               (0xEB, 0x12, 99, 99, 40), (0xF1, 0x32, 99, 99, 250_000_000_000)]
    hdd(cases / "ssd-samsung-worn.cdi", "sata4", 4, "Samsung SSD 860 EVO 1TB", "S3Z9NB0K123456X", "RVT04B6Q", 1000, 0,
        samsung, [(a[0], 10 if a[0] in (0x05, 0xB3, 0xB5, 0xB6, 0xB7) else 0) for a in samsung], [(1, 0, 20990)],
        ssd=True, trim=True, pool="RAID 1 (md3)")
    # NVMe with a critical warning bit set, and one at its spare threshold
    nvme(cases / "nvme-critical.cdi", "nvme0n1", 1, "Samsung SSD 970 EVO Plus 500GB", "S4EVNXCRIT00001", "2B2QEXM7", 500, 52, 30, crit=0x04)
    nvme(cases / "nvme-worn.cdi", "nvme1n1", 2, "WD Red SN700 500GB", "22012A800001", "111150WD", 500, 47, 95)
    print("fixtures written to", OUT)


if __name__ == "__main__":
    main()
