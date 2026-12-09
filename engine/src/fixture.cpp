// Recorded devices: a text file of "key=value" lines, raw pages in hex.
// Written by `cdi dump` on a real machine, read back by tests and `--fixtures`.
#include "diskio.h"

#include <algorithm>
#include <dirent.h>
#include <fstream>
#include <sstream>

namespace cdi {

std::string toHex(const uint8_t* p, size_t n) {
    static const char* d = "0123456789abcdef";
    std::string s;
    s.reserve(n * 2);
    for (size_t i = 0; i < n; i++) { s += d[p[i] >> 4]; s += d[p[i] & 15]; }
    return s;
}

bool fromHex(const std::string& s, Bytes& out) {
    auto v = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    out.clear();
    if (s.size() % 2) return false;
    for (size_t i = 0; i < s.size(); i += 2) {
        int a = v(s[i]), b = v(s[i + 1]);
        if (a < 0 || b < 0) return false;
        out.push_back((uint8_t)(a << 4 | b));
    }
    return true;
}

namespace {

class FixtureDisk : public DiskIo {
public:
    std::map<std::string, Bytes> pages;
    int power = 0xFF;
    std::vector<std::string> selfTests;  // commands received, for tests

    bool page(const std::string& key, Bytes& out) override {
        auto it = pages.find(key);
        if (it == pages.end()) { lastError = "no page " + key; return false; }
        out = it->second;
        return true;
    }
    int powerMode() override { return power; }
    bool smartEnable() override { return true; }
    bool selfTest(const std::string& kind, std::string&) override { selfTests.push_back(kind); return true; }
};

}  // namespace

DiskIoPtr loadFixture(const std::string& file, std::string* err) {
    std::ifstream f(file);
    if (!f) { if (err) *err = "cannot open " + file; return nullptr; }
    auto d = std::make_shared<FixtureDisk>();
    std::string line;
    while (std::getline(f, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string k = line.substr(0, eq), v = line.substr(eq + 1);
        DiskMeta& m = d->meta;
        if (k == "name") m.name = v;
        else if (k == "path") m.path = v;
        else if (k == "kind") m.nvme = v == "nvme";
        else if (k == "location") m.location = v;
        else if (k == "slot") m.slot = atoi(v.c_str());
        else if (k == "bus") m.bus = v;
        else if (k == "pool") m.pool = v;
        else if (k == "role") m.role = v;
        else if (k == "size_bytes") m.sizeBytes = strtoull(v.c_str(), nullptr, 10);
        else if (k == "pcie_link") m.pcieLink = v;
        else if (k == "usb_id") m.usbId = v;
        else if (k == "power_mode") d->power = (int)strtol(v.c_str(), nullptr, 0);
        else {
            Bytes b;
            if (!fromHex(v, b)) { if (err) *err = file + ": bad hex in " + k; return nullptr; }
            d->pages[k] = b;
        }
    }
    if (d->meta.name.empty()) {
        size_t s = file.rfind('/');
        d->meta.name = file.substr(s == std::string::npos ? 0 : s + 1);
        size_t dot = d->meta.name.rfind('.');
        if (dot != std::string::npos) d->meta.name.erase(dot);
    }
    if (d->meta.path.empty()) d->meta.path = "/dev/" + d->meta.name;
    if (d->meta.bus.empty()) d->meta.bus = d->meta.nvme ? "nvme" : "sata";
    return d;
}

std::vector<DiskIoPtr> loadFixtureDir(const std::string& dir) {
    std::vector<std::string> files;
    if (DIR* dp = opendir(dir.c_str())) {
        while (dirent* e = readdir(dp)) {
            std::string n = e->d_name;
            if (n.size() > 4 && n.substr(n.size() - 4) == ".cdi") files.push_back(dir + "/" + n);
        }
        closedir(dp);
    }
    std::sort(files.begin(), files.end());
    std::vector<DiskIoPtr> out;
    for (auto& f : files)
        if (auto d = loadFixture(f)) out.push_back(d);
    return out;
}

std::string dumpFixture(DiskIo& d) {
    std::ostringstream o;
    const DiskMeta& m = d.meta;
    o << "# CrystalDiskInfo for DSM device dump (raw pages, hex)\n";
    o << "name=" << m.name << "\n";
    o << "kind=" << (m.nvme ? "nvme" : "ata") << "\n";
    o << "location=" << m.location << "\n";
    o << "slot=" << m.slot << "\n";
    o << "bus=" << m.bus << "\n";
    if (!m.pool.empty()) o << "pool=" << m.pool << "\n";
    if (!m.role.empty()) o << "role=" << m.role << "\n";
    o << "size_bytes=" << m.sizeBytes << "\n";
    if (!m.pcieLink.empty()) o << "pcie_link=" << m.pcieLink << "\n";
    if (!m.usbId.empty()) o << "usb_id=" << m.usbId << "\n";
    int pm = d.powerMode();
    o << "power_mode=" << pm << "\n";
    if (!m.nvme && (pm == 0x00 || pm == 0x01)) {
        o << "# drive is in standby: pages not read to avoid waking it\n";
        return o.str();
    }
    std::vector<std::string> keys;
    if (m.nvme) keys = {"nvme_id_ctrl", "nvme_id_ns", "nvme_log_02", "nvme_log_06"};
    else keys = {"identify", "smart_data", "smart_thresholds", "smart_log_06", "gpl_00_00", "gpl_04_00", "gpl_04_01", "gpl_04_07", "gpl_30_02"};
    for (auto& k : keys) {
        Bytes b;
        if (d.page(k, b)) o << k << "=" << toHex(b.data(), b.size()) << "\n";
        else o << "# " << k << ": " << d.lastError << "\n";
    }
    return o.str();
}

}  // namespace cdi
