// Scan: run the upstream engine on each device and describe the result in JSON.
// The per-attribute status follows CDiskInfoDlg::UpdateListCtrl (DiskInfoDlgUpdate.cpp),
// the overall status comes straight from CAtaSmart::CheckDiskStatus.
#include "engine.h"

#include <cstdio>

namespace cdi {

EvalSettings EvalSettings::fromJson(const Json& j) {
    EvalSettings s;
    const Json& h = j.get("healthStatus");
    s.threshold05 = (int)h.get("t05").i(s.threshold05);
    s.thresholdC5 = (int)h.get("tC5").i(s.thresholdC5);
    s.thresholdC6 = (int)h.get("tC6").i(s.thresholdC6);
    s.thresholdFF = (int)h.get("tFF").i(s.thresholdFF);
    const Json& t = j.get("thresholds");
    s.alarmTempHdd = (int)t.get("hddTemp").i(s.alarmTempHdd);
    s.alarmTempSsd = (int)t.get("ssdTemp").i(s.alarmTempSsd);
    s.noWake = j.get("monitoring").get("noWake").b(s.noWake);
    auto clamp = [](int& v, int lo, int hi) { if (v < lo) v = lo; if (v > hi) v = hi; };
    clamp(s.threshold05, 0, 65535);
    clamp(s.thresholdC5, 0, 65535);
    clamp(s.thresholdC6, 0, 65535);
    clamp(s.thresholdFF, 0, 100);
    clamp(s.alarmTempHdd, 0, 100);
    clamp(s.alarmTempSsd, 0, 100);
    return s;
}

const char* statusName(DWORD st) {
    switch (st) {
    case CAtaSmart::DISK_STATUS_GOOD: return "good";
    case CAtaSmart::DISK_STATUS_CAUTION: return "caution";
    case CAtaSmart::DISK_STATUS_BAD: return "bad";
    default: return "unknown";
    }
}

std::string driveKey(const std::string& model, const std::string& serial) {
    std::string k;
    for (char c : model + "_" + serial) {
        if (isalnum((unsigned char)c) || c == '-' || c == '_' || c == '.') k += c;
        else if (!k.empty() && k.back() != '_') k += '_';
    }
    return k.empty() ? "unknown" : k;
}

// Same vendor/attribute table as CheckDiskStatus and UpdateListCtrl ("Life").
bool Engine::isLifeAttribute(const ATA_SMART_INFO& d, DWORD j) const {
    BYTE id = d.Attribute[j].Id;
    DWORD v = d.DiskVendorId;
    return (id == 0xA9 && (v == SSD_VENDOR_REALTEK || (v == SSD_VENDOR_KINGSTON && d.HostReadsWritesUnit == HOST_READS_WRITES_32MB) || v == SSD_VENDOR_SILICONMOTION))
        || (id == 0xAD && (v == SSD_VENDOR_TOSHIBA || v == SSD_VENDOR_KIOXIA))
        || (id == 0xB1 && v == SSD_VENDOR_SAMSUNG)
        || (id == 0xBB && v == SSD_VENDOR_MTRON)
        || (id == 0xCA && (v == SSD_VENDOR_MICRON || v == SSD_VENDOR_MICRON_MU03 || v == SSD_VENDOR_INTEL_DC || v == SSD_VENDOR_SILICONMOTION_CVC))
        || (id == 0xD1 && v == SSD_VENDOR_INDILINX)
        || (id == 0xE7 && (v == SSD_VENDOR_SANDFORCE || v == SSD_VENDOR_CORSAIR || v == SSD_VENDOR_KINGSTON || v == SSD_VENDOR_SKHYNIX
                           || v == SSD_VENDOR_REALTEK || v == SSD_VENDOR_SANDISK || v == SSD_VENDOR_SSSTC || v == SSD_VENDOR_APACER
                           || v == SSD_VENDOR_PHISON || v == SSD_VENDOR_JMICRON || v == SSD_VENDOR_SEAGATE || v == SSD_VENDOR_MAXIOTEK
                           || v == SSD_VENDOR_YMTC || v == SSD_VENDOR_SCY || v == SSD_VENDOR_RECADATA || v == SSD_VENDOR_ADATA_INDUSTRIAL))
        || (id == 0xE8 && v == SSD_VENDOR_PLEXTOR)
        || (id == 0xE9 && (v == SSD_VENDOR_INTEL || v == SSD_VENDOR_OCZ || v == SSD_VENDOR_OCZ_VECTOR || v == SSD_VENDOR_SKHYNIX))
        || (id == 0xE9 && v == SSD_VENDOR_SANDISK_LENOVO_HELEN_VENUS)
        || (id == 0xE6 && (v == SSD_VENDOR_SANDISK_LENOVO || v == SSD_VENDOR_SANDISK_DELL))
        || (id == 0xC9 && (v == SSD_VENDOR_SANDISK_HP || v == SSD_VENDOR_SANDISK_HP_VENUS));
}

const char* Engine::attributeStatus(const ATA_SMART_INFO& d, DWORD j) const {
    const SMART_ATTRIBUTE& a = d.Attribute[j];
    const BYTE thr = d.Threshold[j].ThresholdValue;

    if (d.IsNVMe) {
        if (d.Model.Find("Parallels") == 0 || d.Model.Find("VMware") == 0 || d.Model.Find("QEMU") == 0) return "unknown";
        if (a.Id == 0x01 && a.RawValue[0]) return "bad";
        if (a.Id == 0x02) {
            int t = MAKEWORD(d.Attribute[1].RawValue[0], d.Attribute[1].RawValue[1]) - 273;
            if (t >= d.AlarmTemperature) return "bad";
            return "good";
        }
        if (a.Id == 0x03) {
            BYTE spare = d.Attribute[2].RawValue[0], spareThr = d.Attribute[3].RawValue[0];
            if (spareThr > 100) return "good";
            if (spare == 0 && spareThr == 0) return "good";
            if (spare < spareThr) return "bad";
            if (spare == spareThr && spareThr != 100) return "caution";
            return "good";
        }
        if (a.Id == 0x05 && (100 - a.RawValue[0]) <= d.ThresholdFF) return "caution";
        return "good";
    }

    if (!(d.IsSmartCorrect && d.IsThresholdCorrect && !d.IsThresholdBug)) return "unknown";

    if (!d.IsSsd && (a.Id == 0x05 || a.Id == 0xC5 || a.Id == 0xC6)) {
        WORD raw = MAKEWORD(a.RawValue[0], a.RawValue[1]);
        WORD t = a.Id == 0x05 ? d.Threshold05 : a.Id == 0xC5 ? d.ThresholdC5 : d.ThresholdC6;
        if (thr != 0 && a.CurrentValue < thr) return "bad";
        if (t > 0 && raw >= t) return "caution";
        return "good";
    }
    if (a.Id == 0xE8 && d.FlagLifeSanDiskUsbMemory) return "good";
    if (a.Id == 0xC2 || a.Id == 0xB8) return "good";

    if (a.Id == 0xE6 && (d.DiskVendorId == SSD_VENDOR_WDC || d.DiskVendorId == SSD_VENDOR_SANDISK)) {
        if (d.FlagLifeSanDiskUsbMemory) return "good";
        int life;
        if (d.FlagLifeSanDisk0_1) life = 100 - (a.RawValue[1] * 256 + a.RawValue[0]) / 100;
        else if (d.FlagLifeSanDiskLenovo) life = a.CurrentValue;
        else life = 100 - a.RawValue[1];
        if (life <= 0) return "bad";
        if (life <= d.ThresholdFF) return "caution";
        return "good";
    }
    if (isLifeAttribute(d, j)) {
        if (d.FlagLifeRawValue || d.FlagLifeRawValueIncrement) return "good";
        if (a.CurrentValue == 0 || a.CurrentValue < thr) return "bad";
        if (a.CurrentValue <= d.ThresholdFF) return "caution";
        return "good";
    }
    // Read Error Rate bug on SandForce
    if (a.Id == 0x01 && d.DiskVendorId == SSD_VENDOR_SANDFORCE && a.CurrentValue == 0 && a.RawValue[0] == 0 && a.RawValue[1] == 0) return "good";

    bool monitored = d.IsSsd
        ? !d.IsRawValues8
        : ((0x01 <= a.Id && a.Id <= 0x0D) || a.Id == 0x16 || (0xBB <= a.Id && a.Id <= 0xBD) || (0xBF <= a.Id && a.Id <= 0xC1)
           || (0xC3 <= a.Id && a.Id <= 0xD1) || (0xD3 <= a.Id && a.Id <= 0xD4) || (0xDC <= a.Id && a.Id <= 0xE4)
           || (0xE6 <= a.Id && a.Id <= 0xE7) || a.Id == 0xF0 || a.Id == 0xFA || a.Id == 0xFE);
    if (monitored && thr != 0 && a.CurrentValue < thr) return "bad";
    return "good";
}

static std::string sizeText(uint64_t bytes) {
    char b[32];
    double gb = (double)bytes / 1e9;
    if (gb >= 1000) snprintf(b, sizeof b, "%.1f TB", gb / 1000);
    else snprintf(b, sizeof b, "%.0f GB", gb);
    return b;
}

static std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t"), b = s.find_last_not_of(" \t");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}

Json Engine::describe(DWORD i, DiskIo& io, const EvalSettings& s) {
    ATA_SMART_INFO& d = vars[i];

    // Same order as CDiskInfoDlg initialisation: user thresholds, then re-evaluate.
    d.AlarmTemperature = d.IsSsd ? s.alarmTempSsd : s.alarmTempHdd;
    d.Threshold05 = (WORD)s.threshold05;
    d.ThresholdC5 = (WORD)s.thresholdC5;
    d.ThresholdC6 = (WORD)s.thresholdC6;
    d.ThresholdFF = (WORD)s.thresholdFF;
    d.DiskStatus = CheckDiskStatus(i);

    Json o = Json::object();
    const DiskMeta& m = io.meta;
    std::string model = trim(d.Model.str()), serial = trim(d.SerialNumber.str());
    o["id"] = driveKey(model, serial);
    o["dev"] = m.name;
    o["location"] = m.location;
    o["slot"] = m.slot;
    o["bus"] = m.bus;
    o["pool"] = m.pool;
    o["role"] = m.role;
    o["asleep"] = false;
    o["model"] = model;
    o["serial"] = serial;
    o["firmware"] = trim(d.FirmwareRev.str());

    uint64_t bytes = m.sizeBytes;
    if (!bytes) bytes = d.NumberOfSectors ? (uint64_t)d.NumberOfSectors * (d.LogicalSectorSize ? d.LogicalSectorSize : 512) : (uint64_t)d.TotalDiskSize * 1000000ULL;
    o["sizeBytes"] = (unsigned long long)bytes;
    o["sizeText"] = sizeText(bytes);
    char gbs[32];
    snprintf(gbs, sizeof gbs, "%.1f GB", (double)bytes / 1e9);
    o["sizeExact"] = gbs;

    o["isSsd"] = d.IsSsd != 0;
    o["isNvme"] = d.IsNVMe != 0;
    std::string iface = d.Interface.str();
    if (m.bus == "usb" && iface.find("USB") == std::string::npos) iface = "USB (" + iface + ")";
    o["interface"] = iface;
    o["transferMode"] = d.CurrentTransferMode.str() + " | " + d.MaxTransferMode.str();
    std::string std_ = d.MajorVersion.str();
    if (!d.MinorVersion.IsEmpty()) std_ += " | " + d.MinorVersion.str();
    o["standard"] = std_;

    Json feat = Json::array();
    if (d.IsSmartSupported) feat.push("S.M.A.R.T.");
    if (d.IsApmSupported) feat.push("APM");
    if (d.IsAamSupported) feat.push("AAM");
    if (d.IsNcqSupported) feat.push("NCQ");
    if (d.IsTrimSupported) feat.push("TRIM");
    if (d.IsDeviceSleepSupported) feat.push("DevSleep");
    if (d.IsStreamingSupported) feat.push("Streaming");
    if (d.IsGplSupported) feat.push("GPL");
    if (d.IsVolatileWriteCachePresent) feat.push("VolatileWriteCache");
    o["features"] = feat;

    if (d.IsSsd || d.NominalMediaRotationRate == 1) o["rotation"] = "SSD";
    else if (d.NominalMediaRotationRate > 1) o["rotation"] = (int)d.NominalMediaRotationRate;
    else o["rotation"] = Json();
    o["bufferKB"] = d.BufferSize > 0 && d.BufferSize < 0xFFFFFFFF ? Json((unsigned)(d.BufferSize / 1024)) : Json();
    o["formFactor"] = d.DeviceNominalFormFactor.str();

    o["smart"] = d.IsSmartCorrect != 0;
    o["status"] = statusName(d.DiskStatus);
    o["life"] = d.Life >= 0 ? Json(d.Life) : Json();
    o["temperature"] = d.Temperature > -300 ? Json(d.Temperature) : Json();
    o["alarmTemperature"] = d.AlarmTemperature;
    int poh = d.MeasuredPowerOnHours > 0 ? d.MeasuredPowerOnHours : d.DetectedPowerOnHours;
    o["powerOnHours"] = poh >= 0 ? Json(poh) : Json();
    o["powerOnCount"] = d.PowerOnCount > 0 ? Json((unsigned)d.PowerOnCount) : Json();
    o["hostReadsGB"] = d.HostReads >= 0 ? Json(d.HostReads) : Json();
    o["hostWritesGB"] = d.HostWrites >= 0 ? Json(d.HostWrites) : Json();
    o["nandWritesGB"] = d.NandWrites >= 0 ? Json(d.NandWrites) : Json();
    o["smartKey"] = d.SmartKeyName.str();
    o["vendorId"] = (unsigned)d.DiskVendorId;
    o["commandType"] = d.CommandTypeString.str();

    // Attribute rows
    Json attrs = Json::array();
    Json triggers = Json::array();
    for (DWORD j = 0; j < d.AttributeCount && j < (DWORD)MAX_ATTRIBUTE; j++) {
        const SMART_ATTRIBUTE& a = d.Attribute[j];
        if (a.Id == 0x00 || a.Id == 0xFF) continue;
        Json r = Json::object();
        char id[4];
        snprintf(id, sizeof id, "%02X", a.Id);
        r["id"] = id;
        const char* st = attributeStatus(d, j);
        r["status"] = st;
        char raw[32];
        unsigned long long num;
        if (d.IsNVMe) {
            r["cur"] = Json(); r["wor"] = Json(); r["thr"] = Json();
            snprintf(raw, sizeof raw, "%02X%02X%02X%02X%02X%02X%02X", a.Reserved, a.RawValue[5], a.RawValue[4], a.RawValue[3], a.RawValue[2], a.RawValue[1], a.RawValue[0]);
            num = ((unsigned long long)a.Reserved << 48) | B8toB64le(a.RawValue);
        } else if (d.DiskVendorId == SSD_VENDOR_JMICRON && d.IsRawValues8) {
            r["cur"] = (int)a.CurrentValue; r["wor"] = Json(); r["thr"] = Json();
            snprintf(raw, sizeof raw, "%02X%02X%02X%02X%02X%02X%02X%02X", a.Reserved, a.RawValue[5], a.RawValue[4], a.RawValue[3], a.RawValue[2], a.RawValue[1], a.RawValue[0], a.WorstValue);
            num = ((unsigned long long)a.Reserved << 56) | (B8toB64le(a.RawValue) << 8) | a.WorstValue;
        } else if (d.DiskVendorId == SSD_VENDOR_INDILINX) {
            r["cur"] = Json(); r["wor"] = Json(); r["thr"] = Json();
            snprintf(raw, sizeof raw, "%02X%02X%02X%02X%02X%02X%02X%02X", a.RawValue[5], a.RawValue[4], a.RawValue[3], a.RawValue[2], a.RawValue[1], a.RawValue[0], a.WorstValue, a.CurrentValue);
            num = (B8toB64le(a.RawValue) << 16) | ((unsigned)a.WorstValue << 8) | a.CurrentValue;
        } else {
            r["cur"] = (int)a.CurrentValue;
            r["wor"] = (int)a.WorstValue;
            r["thr"] = d.IsThresholdCorrect ? Json((int)d.Threshold[j].ThresholdValue) : Json();
            if (d.DiskVendorId == SSD_VENDOR_SANDFORCE) {
                snprintf(raw, sizeof raw, "%02X%02X%02X%02X%02X%02X%02X", a.Reserved, a.RawValue[5], a.RawValue[4], a.RawValue[3], a.RawValue[2], a.RawValue[1], a.RawValue[0]);
                num = ((unsigned long long)a.Reserved << 48) | B8toB64le(a.RawValue);
            } else {
                snprintf(raw, sizeof raw, "%02X%02X%02X%02X%02X%02X", a.RawValue[5], a.RawValue[4], a.RawValue[3], a.RawValue[2], a.RawValue[1], a.RawValue[0]);
                num = B8toB64le(a.RawValue);
            }
        }
        r["raw"] = raw;
        r["rawNum"] = num;
        attrs.push(r);
        if (!strcmp(st, "caution") || !strcmp(st, "bad")) {
            Json t = Json::object();
            t["id"] = id;
            t["status"] = st;
            t["rawNum"] = (unsigned long long)(d.IsNVMe ? num : MAKEWORD(a.RawValue[0], a.RawValue[1]));
            t["cur"] = (int)a.CurrentValue;
            t["thr"] = (int)d.Threshold[j].ThresholdValue;
            if (!d.IsSsd && (a.Id == 0x05 || a.Id == 0xC5 || a.Id == 0xC6))
                t["cautionAt"] = a.Id == 0x05 ? s.threshold05 : a.Id == 0xC5 ? s.thresholdC5 : s.thresholdC6;
            triggers.push(t);
        }
    }
    o["attributes"] = attrs;
    o["triggers"] = triggers;

    // Values tracked for alerts and history (upstream alarm IDs 602-605).
    Json watch = Json::object();
    if (!d.IsSsd && !d.IsNVMe) {
        for (DWORD j = 0; j < d.AttributeCount; j++) {
            BYTE id = d.Attribute[j].Id;
            if (id == 0x05 || id == 0xC4 || id == 0xC5 || id == 0xC6) {
                char k[4];
                snprintf(k, sizeof k, "%02X", id);
                watch[k] = (unsigned)MAKEWORD(d.Attribute[j].RawValue[0], d.Attribute[j].RawValue[1]);
            }
        }
    }
    o["watch"] = watch;

    Bytes smart(d.SmartReadData, d.SmartReadData + 512);
    o["selfTest"] = parseSelfTest(io, d.IsNVMe ? nullptr : &smart);
    return o;
}

Json Engine::scan(const std::vector<DiskIoPtr>& disks, const EvalSettings& s) {
    setRegistry(disks);
    vars.RemoveAll();
    FlagNoWakeUp = TRUE;
    Json out = Json::array();
    for (size_t n = 0; n < disks.size(); n++) {
        DiskIo& io = *disks[n];
        Json skipped = Json::object();
        skipped["dev"] = io.meta.name;
        skipped["location"] = io.meta.location;
        skipped["slot"] = io.meta.slot;
        skipped["bus"] = io.meta.bus;
        skipped["pool"] = io.meta.pool;
        skipped["role"] = io.meta.role;
        skipped["sizeBytes"] = (unsigned long long)io.meta.sizeBytes;
        skipped["sizeText"] = sizeText(io.meta.sizeBytes);

        int pm = io.powerMode();
        if (!io.meta.nvme && s.noWake && (pm == 0x00 || pm == 0x01)) {
            skipped["asleep"] = true;
            skipped["status"] = "unknown";
            out.push(skipped);
            continue;
        }

        INT_PTR before = vars.GetCount();
        IDENTIFY_DEVICE identify = {};
        BOOL added = FALSE;
        if (io.meta.nvme) {
            DWORD diskSize = 0;
            if (DoIdentifyDeviceNVMeStorageQuery((INT)n, 0, 0, &identify, &diskSize))
                added = AddDiskNVMe((INT)n, 0, 0, 0, 0, CMD_TYPE_NVME_STORAGE_QUERY, &identify, &diskSize);
        } else {
            if (DoIdentifyDevicePd((INT)n, 0xA0, &identify))
                added = AddDisk((INT)n, 0, 0, 0, 0xA0, CMD_TYPE_PHYSICAL_DRIVE, &identify);
        }
        if (!added || vars.GetCount() == before) {
            skipped["asleep"] = false;
            skipped["status"] = "unknown";
            skipped["error"] = io.lastError.empty() ? "device did not answer IDENTIFY" : io.lastError;
            out.push(skipped);
            continue;
        }
        out.push(describe((DWORD)(vars.GetCount() - 1), io, s));
    }
    return out;
}

// ---- self-test state and log -------------------------------------------------
static const char* ataTestResult(int code) {
    switch (code) {
    case 0: return "passed";
    case 1: return "aborted";
    case 2: return "interrupted";
    case 3: return "fatal";
    case 4: return "failed";       // unknown test element
    case 5: return "failed";       // electrical
    case 6: return "failed";       // servo/seek
    case 7: return "failed";       // read
    case 8: return "failed";       // handling damage
    case 15: return "running";
    default: return "unknown";
    }
}

Json parseSelfTest(DiskIo& io, const Bytes* smartData) {
    Json o = Json::object();
    Json log = Json::array();
    o["supported"] = false;
    o["running"] = false;

    if (io.meta.nvme) {
        Bytes ctrl, lg;
        if (io.page("nvme_id_ctrl", ctrl) && ctrl.size() >= 4096) {
            bool sup = (ctrl[256] & 0x10) != 0;  // OACS bit 4: Device Self-test
            o["supported"] = sup;
            o["shortMinutes"] = 2;
            int edstt = ctrl[316] | (ctrl[317] << 8);
            o["extendedMinutes"] = edstt ? Json(edstt) : Json();
        }
        if (io.page("nvme_log_06", lg) && lg.size() >= 564) {
            int cur = lg[0] & 0x0f;
            if (cur) {
                o["running"] = true;
                o["runningType"] = cur == 1 ? "short" : cur == 2 ? "extended" : "vendor";
                o["progress"] = (int)(lg[1] & 0x7f);
            }
            for (int e = 0; e < 20; e++) {
                const uint8_t* p = &lg[4 + e * 28];
                int result = p[0] & 0x0f, type = p[0] >> 4;
                if (result == 0x0f) continue;
                Json r = Json::object();
                r["type"] = type == 1 ? "short" : type == 2 ? "extended" : "vendor";
                r["result"] = result == 0 ? "passed" : result == 1 || result == 2 ? "aborted" : result <= 4 ? "interrupted" : "failed";
                unsigned long long poh = 0;
                for (int k = 7; k >= 0; k--) poh = (poh << 8) | p[4 + k];
                r["powerOnHours"] = poh;
                log.push(r);
            }
        }
        o["log"] = log;
        return o;
    }

    if (smartData && smartData->size() >= 512) {
        const Bytes& s = *smartData;
        bool sup = (s[367] & 0x10) != 0;  // off-line data collection capability: self-test supported
        o["supported"] = sup;
        int st = s[363];
        if ((st >> 4) == 15) {
            o["running"] = true;
            o["progress"] = 100 - (st & 0x0f) * 10;
        }
        o["shortMinutes"] = (int)s[372];
        int ext = s[373];
        if (ext == 0xff) ext = s[375] | (s[376] << 8);
        o["extendedMinutes"] = ext ? Json(ext) : Json();
    }
    Bytes lg;
    if (io.page("smart_log_06", lg) && lg.size() >= 512) {
        int idx = lg[508];  // most recent entry, 1..21
        if (idx >= 1 && idx <= 21) {
            for (int n = 0; n < 21; n++) {
                int e = (idx - 1 - n + 21) % 21;
                const uint8_t* p = &lg[2 + e * 24];
                bool empty = true;
                for (int k = 0; k < 24; k++) if (p[k]) empty = false;
                if (empty) continue;
                int kind = p[0], status = p[1] >> 4;
                Json r = Json::object();
                r["type"] = (kind == 1 || kind == 0x81) ? "short" : (kind == 2 || kind == 0x82) ? "extended"
                          : (kind == 3 || kind == 0x83) ? "conveyance" : (kind == 4 || kind == 0x84) ? "selective" : "offline";
                r["result"] = ataTestResult(status);
                r["remaining"] = (p[1] & 0x0f) * 10;
                r["powerOnHours"] = (unsigned)(p[2] | (p[3] << 8));
                if (status >= 3 && status <= 8) {
                    unsigned lba = p[5] | (p[6] << 8) | (p[7] << 16) | ((unsigned)p[8] << 24);
                    if (lba != 0xffffffffu) r["lba"] = lba;
                }
                log.push(r);
            }
        }
    }
    o["log"] = log;
    return o;
}

}  // namespace cdi
