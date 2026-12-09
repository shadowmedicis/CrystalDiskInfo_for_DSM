// Raw access to Linux block devices: ATA pass-through over SG_IO and NVMe admin
// commands. Replaces the Windows DeviceIoControl paths of CrystalDiskInfo.
// Also knows the Synology DSM device naming (sataN, nvmeXn1, usbN, sasN).
#include "diskio.h"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <fstream>
#include <sstream>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <unistd.h>

#ifdef __linux__
#include <linux/types.h>
#include <scsi/sg.h>
#endif

namespace cdi {

static std::string readFile(const std::string& p) {
    std::ifstream f(p);
    if (!f) return "";
    std::stringstream ss;
    ss << f.rdbuf();
    std::string s = ss.str();
    while (!s.empty() && (s.back() == '\n' || s.back() == ' ' || s.back() == '\r')) s.pop_back();
    return s;
}

static bool startsWith(const std::string& s, const char* p) { return s.compare(0, strlen(p), p) == 0; }

static int trailingNumber(const std::string& s) {
    size_t i = s.size();
    while (i > 0 && isdigit((unsigned char)s[i - 1])) i--;
    return i < s.size() ? atoi(s.c_str() + i) : 0;
}

#ifdef __linux__

// Not every toolchain ships linux/nvme_ioctl.h; the layout is ABI-stable.
struct NvmeAdminCmd {
    uint8_t opcode, flags;
    uint16_t rsvd1;
    uint32_t nsid, cdw2, cdw3;
    uint64_t metadata, addr;
    uint32_t metadata_len, data_len;
    uint32_t cdw10, cdw11, cdw12, cdw13, cdw14, cdw15;
    uint32_t timeout_ms, result;
};
#define CDI_NVME_IOCTL_ADMIN_CMD _IOWR('N', 0x41, struct NvmeAdminCmd)

struct AtaRegs {
    uint8_t command = 0, feature = 0, count = 0, lbaLow = 0, lbaMid = 0, lbaHigh = 0, device = 0xA0;
    bool ext = false;  // 48-bit command
};

class LinuxDisk : public DiskIo {
public:
    ~LinuxDisk() override { if (fd_ >= 0) close(fd_); }

    bool open() {
        if (fd_ >= 0) return true;
        fd_ = ::open(meta.path.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd_ < 0) { lastError = meta.path + ": " + strerror(errno); return false; }
        return true;
    }

    // dataLen 0: non-data command, output registers returned through sense data.
    bool ata(const AtaRegs& r, uint8_t* data, size_t dataLen, uint8_t* outCount = nullptr, int timeoutMs = 15000) {
        if (!open()) return false;
        uint8_t cdb[16] = {0};
        uint8_t sense[32] = {0};
        cdb[0] = 0x85;  // ATA PASS-THROUGH (16)
        if (dataLen) {
            cdb[1] = (4 << 1) | (r.ext ? 1 : 0);  // PIO data-in
            cdb[2] = 0x0e;                         // T_DIR=in, BYT_BLOK=1, T_LENGTH=sector count
        } else {
            cdb[1] = (3 << 1) | (r.ext ? 1 : 0);  // non-data
            cdb[2] = 0x20;                         // CK_COND: return registers
        }
        cdb[4] = r.feature;
        cdb[6] = dataLen ? (uint8_t)(dataLen / 512) : r.count;
        cdb[8] = r.lbaLow;
        cdb[10] = r.lbaMid;
        cdb[12] = r.lbaHigh;
        cdb[13] = r.device;
        cdb[14] = r.command;

        sg_io_hdr_t io;
        memset(&io, 0, sizeof io);
        io.interface_id = 'S';
        io.cmd_len = sizeof cdb;
        io.cmdp = cdb;
        io.mx_sb_len = sizeof sense;
        io.sbp = sense;
        io.dxfer_direction = dataLen ? SG_DXFER_FROM_DEV : SG_DXFER_NONE;
        io.dxfer_len = (unsigned)dataLen;
        io.dxferp = data;
        io.timeout = (unsigned)timeoutMs;
        if (ioctl(fd_, SG_IO, &io) < 0) { lastError = std::string("SG_IO: ") + strerror(errno); return false; }
        if (io.host_status || io.driver_status & ~0x08) {
            char b[64];
            snprintf(b, sizeof b, "SG_IO host=%#x driver=%#x", io.host_status, io.driver_status);
            lastError = b;
            return false;
        }
        // ATA status return descriptor (descriptor format sense, code 0x09)
        const uint8_t* d = nullptr;
        if ((sense[0] & 0x7f) == 0x72 && sense[7] >= 14 && sense[8] == 0x09) d = sense + 8;
        if (d) {
            uint8_t status = d[13], error = d[3];
            if (outCount) *outCount = d[5];
            if (status & 0x01) {  // ERR
                char b[64];
                snprintf(b, sizeof b, "ATA error status=%#x error=%#x", status, error);
                lastError = b;
                return false;
            }
        } else if (io.status && io.status != 0x02) {
            lastError = "SCSI status " + std::to_string(io.status);
            return false;
        } else if (!dataLen && outCount) {
            lastError = "no ATA registers returned";
            return false;
        } else if (io.status == 0x02 && (sense[0] & 0x7f) == 0x70 && (sense[2] & 0x0f) == 0x05) {
            lastError = "ATA pass-through rejected (illegal request)";
            return false;
        }
        return true;
    }

    bool nvmeAdmin(uint8_t opcode, uint32_t nsid, uint32_t cdw10, uint8_t* data, size_t len, int timeoutMs = 15000) {
        if (!open()) return false;
        NvmeAdminCmd c;
        memset(&c, 0, sizeof c);
        c.opcode = opcode;
        c.nsid = nsid;
        c.addr = (uint64_t)(uintptr_t)data;
        c.data_len = (uint32_t)len;
        c.cdw10 = cdw10;
        c.timeout_ms = (uint32_t)timeoutMs;
        int rc = ioctl(fd_, CDI_NVME_IOCTL_ADMIN_CMD, &c);
        if (rc < 0) { lastError = std::string("NVMe ioctl: ") + strerror(errno); return false; }
        if (rc > 0) { lastError = "NVMe status " + std::to_string(rc); return false; }
        return true;
    }

    bool page(const std::string& key, Bytes& out) override {
        if (meta.nvme) {
            if (key == "nvme_id_ctrl") { out.assign(4096, 0); return nvmeAdmin(0x06, 0, 1, out.data(), 4096); }
            if (key == "nvme_id_ns") { out.assign(4096, 0); return nvmeAdmin(0x06, 1, 0, out.data(), 4096); }
            if (key == "nvme_log_02") {
                out.assign(512, 0);
                if (nvmeAdmin(0x02, 0xffffffffu, 0x02 | ((512 / 4 - 1) << 16), out.data(), 512)) return true;
                return nvmeAdmin(0x02, 1, 0x02 | ((512 / 4 - 1) << 16), out.data(), 512);
            }
            if (key == "nvme_log_06") {
                out.assign(564, 0);
                return nvmeAdmin(0x02, 0xffffffffu, 0x06 | ((564 / 4 - 1) << 16), out.data(), 564);
            }
            return false;
        }
        AtaRegs r;
        out.assign(512, 0);
        if (key == "identify") {
            r.command = 0xEC;
            return ata(r, out.data(), 512);
        }
        if (key == "smart_data" || key == "smart_thresholds" || key == "smart_log_06") {
            r.command = 0xB0;
            r.feature = key == "smart_data" ? 0xD0 : key == "smart_thresholds" ? 0xD1 : 0xD5;
            r.lbaLow = key == "smart_log_06" ? 0x06 : 0x01;
            r.lbaMid = 0x4F;
            r.lbaHigh = 0xC2;
            return ata(r, out.data(), 512);
        }
        if (key.compare(0, 4, "gpl_") == 0 && key.size() == 9) {
            r.command = 0x2F;  // READ LOG EXT
            r.ext = true;
            r.lbaLow = (uint8_t)strtoul(key.substr(4, 2).c_str(), nullptr, 16);
            r.lbaMid = (uint8_t)strtoul(key.substr(7, 2).c_str(), nullptr, 16);
            return ata(r, out.data(), 512);
        }
        return false;
    }

    int powerMode() override {
        if (meta.nvme) return 0xFF;
        AtaRegs r;
        r.command = 0xE5;  // CHECK POWER MODE: never spins the drive up
        uint8_t count = 0;
        if (!ata(r, nullptr, 0, &count)) return -1;
        return count;
    }

    bool smartEnable() override {
        if (meta.nvme) return true;
        AtaRegs r;
        r.command = 0xB0;
        r.feature = 0xD8;
        r.lbaLow = 1;
        r.lbaMid = 0x4F;
        r.lbaHigh = 0xC2;
        return ata(r, nullptr, 0);
    }

    bool selfTest(const std::string& kind, std::string& err) override {
        bool ok;
        if (meta.nvme) {
            uint32_t code = kind == "short" ? 1 : kind == "extended" ? 2 : kind == "abort" ? 0xF : 0;
            if (!code) { err = "unknown test"; return false; }
            ok = nvmeAdmin(0x14, 0xffffffffu, code, nullptr, 0);
        } else {
            AtaRegs r;
            r.command = 0xB0;
            r.feature = 0xD4;  // SMART EXECUTE OFF-LINE IMMEDIATE
            r.lbaLow = kind == "short" ? 0x01 : kind == "extended" ? 0x02 : kind == "abort" ? 0x7F : 0;
            if (!r.lbaLow) { err = "unknown test"; return false; }
            r.lbaMid = 0x4F;
            r.lbaHigh = 0xC2;
            ok = ata(r, nullptr, 0);
        }
        if (!ok) err = lastError;
        return ok;
    }

private:
    int fd_ = -1;
};

static std::string pcieGen(const std::string& speed) {
    double gts = atof(speed.c_str());
    if (gts >= 60) return "6.0";
    if (gts >= 30) return "5.0";
    if (gts >= 15) return "4.0";
    if (gts >= 7.5) return "3.0";
    if (gts >= 4.5) return "2.0";
    if (gts > 0) return "1.0";
    return "";
}

static std::string pcieLink(const std::string& sysBlock) {
    std::string dev = sysBlock + "/device/device/";  // nvme0n1 -> nvme0 -> PCI function
    std::string cs = readFile(dev + "current_link_speed"), cw = readFile(dev + "current_link_width");
    std::string ms = readFile(dev + "max_link_speed"), mw = readFile(dev + "max_link_width");
    if (cs.empty() || ms.empty()) return "";
    return "PCIe " + pcieGen(cs) + " x" + cw + " | PCIe " + pcieGen(ms) + " x" + mw;
}

struct MdArray { std::string name, level, activity; std::vector<std::string> members; };

static std::vector<MdArray> readMdstat() {
    std::vector<MdArray> arrays;
    std::ifstream f("/proc/mdstat");
    std::string line;
    while (std::getline(f, line)) {
        if (startsWith(line, "md")) {
            MdArray a;
            std::istringstream is(line);
            std::string tok;
            int n = 0;
            while (is >> tok) {
                if (n == 0) a.name = tok;
                else if (n >= 3) {
                    if (n == 3 && tok.find('[') == std::string::npos) a.level = tok;
                    else {
                        size_t b = tok.find('[');
                        std::string part = tok.substr(0, b);
                        a.members.push_back(part);
                    }
                }
                n++;
            }
            arrays.push_back(a);
        } else if (!arrays.empty()) {
            for (const char* w : {"resync", "recovery", "check", "reshape"})
                if (line.find(std::string(w) + " =") != std::string::npos || line.find(std::string(w) + "=") != std::string::npos)
                    arrays.back().activity = w;
        }
    }
    return arrays;
}

static bool partitionOf(const std::string& part, const std::string& disk) {
    if (!startsWith(part, disk.c_str())) return false;
    std::string rest = part.substr(disk.size());
    if (rest.empty()) return true;
    if (rest[0] == 'p') rest = rest.substr(1);
    return !rest.empty() && std::all_of(rest.begin(), rest.end(), [](char c) { return isdigit((unsigned char)c); });
}

static std::string levelLabel(const std::string& l) {
    if (l == "raid1") return "RAID 1";
    if (l == "raid0") return "RAID 0";
    if (l == "raid5") return "RAID 5";
    if (l == "raid6") return "RAID 6";
    if (l == "raid10") return "RAID 10";
    if (l == "linear") return "JBOD";
    return l;
}

static void fillMeta(DiskMeta& m, const std::vector<MdArray>& arrays) {
    std::string sys = "/sys/block/" + m.name;
    m.sizeBytes = strtoull(readFile(sys + "/size").c_str(), nullptr, 10) * 512ULL;
    std::string link = sys + "/device";
    char real[4096];
    std::string devPath;
    if (realpath(link.c_str(), real)) devPath = real;
    bool usb = devPath.find("/usb") != std::string::npos;

    if (startsWith(m.name, "nvme")) {
        m.nvme = true;
        m.bus = "nvme";
        m.slot = atoi(m.name.c_str() + 4) + 1;
        m.location = "M.2 Drive " + std::to_string(m.slot);
        m.pcieLink = pcieLink(sys);
    } else if (startsWith(m.name, "usb") || usb) {
        m.bus = "usb";
        m.slot = startsWith(m.name, "usb") ? trailingNumber(m.name) : 0;
        m.location = "USB Disk" + (m.slot ? " " + std::to_string(m.slot) : std::string());
        // walk up to the USB device for vid:pid
        std::string p = devPath;
        for (int i = 0; i < 8 && !p.empty(); i++) {
            std::string vid = readFile(p + "/idVendor"), pid = readFile(p + "/idProduct");
            if (!vid.empty() && !pid.empty()) { m.usbId = vid + ":" + pid; break; }
            size_t s = p.rfind('/');
            if (s == std::string::npos) break;
            p.erase(s);
        }
    } else if (startsWith(m.name, "sata")) {
        m.bus = "sata";
        m.slot = trailingNumber(m.name);
        m.location = "Drive " + std::to_string(m.slot);
    } else if (startsWith(m.name, "sas")) {
        m.bus = "sas";
        m.slot = trailingNumber(m.name);
        m.location = "Drive " + std::to_string(m.slot);
    } else {  // sdX: older DSM naming, or a generic Linux host
        m.bus = "sata";
        if (m.name.size() == 3) m.slot = m.name[2] - 'a' + 1;
        m.location = m.slot ? "Drive " + std::to_string(m.slot) : m.name;
    }

    // Data arrays this disk belongs to (md0 = DSM system, md1 = swap on Synology).
    std::string pools, activity;
    bool inSystem = false;
    for (auto& a : arrays) {
        bool member = false;
        for (auto& p : a.members) if (partitionOf(p, m.name)) member = true;
        if (!member) continue;
        if (a.name == "md0" || a.name == "md1") { inSystem = true; continue; }
        if (!pools.empty()) pools += ", ";
        pools += levelLabel(a.level) + " (" + a.name + ")";
        if (!a.activity.empty()) activity = a.activity;
    }
    m.pool = pools;
    if (pools.empty() && m.bus != "usb") m.role = inSystem ? "not in a storage pool" : "unused";
    if (!activity.empty()) m.role = activity;
}

std::vector<DiskIoPtr> enumerateLinuxDisks() {
    std::vector<DiskIoPtr> out;
    std::vector<std::string> names;
    if (DIR* d = opendir("/sys/block")) {
        while (dirent* e = readdir(d)) {
            std::string n = e->d_name;
            bool ok = false;
            if (startsWith(n, "sata") || startsWith(n, "sas") || startsWith(n, "usb")) ok = isdigit((unsigned char)n.back());
            else if (startsWith(n, "sd")) ok = n.size() >= 3 && isalpha((unsigned char)n[2]);
            else if (startsWith(n, "nvme")) ok = n.find('n', 4) != std::string::npos && n.find('p', 4) == std::string::npos;
            if (!ok) continue;
            if (readFile("/sys/block/" + n + "/size") == "0") continue;  // empty card reader slot
            names.push_back(n);
        }
        closedir(d);
    }
    auto rank = [](const std::string& n) {
        int cls = startsWith(n, "sata") || startsWith(n, "sas") || startsWith(n, "sd") ? 0 : startsWith(n, "nvme") ? 1 : 2;
        return std::make_pair(cls, std::make_pair(startsWith(n, "nvme") ? atoi(n.c_str() + 4) : trailingNumber(n), n));
    };
    std::sort(names.begin(), names.end(), [&](const std::string& a, const std::string& b) { return rank(a) < rank(b); });
    auto arrays = readMdstat();
    for (auto& n : names) {
        auto d = std::make_shared<LinuxDisk>();
        d->meta.name = n;
        d->meta.path = "/dev/" + n;
        fillMeta(d->meta, arrays);
        out.push_back(d);
    }
    return out;
}

DiskIoPtr openLinuxDisk(const std::string& nameOrPath) {
    std::string name = nameOrPath;
    size_t s = name.rfind('/');
    if (s != std::string::npos) name = name.substr(s + 1);
    auto d = std::make_shared<LinuxDisk>();
    d->meta.name = name;
    d->meta.path = "/dev/" + name;
    fillMeta(d->meta, readMdstat());
    return d;
}

#else  // not Linux: fixtures only (lets the unit tests build on a developer machine)

std::vector<DiskIoPtr> enumerateLinuxDisks() { return {}; }
DiskIoPtr openLinuxDisk(const std::string&) { return nullptr; }

#endif

}  // namespace cdi
