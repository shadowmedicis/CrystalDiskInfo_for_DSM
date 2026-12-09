// Device access abstraction. The CrystalDiskInfo engine asks for raw pages
// (IDENTIFY, SMART data, logs); these come either from a real Linux block
// device or from a recorded fixture file, so the engine is testable anywhere.
#pragma once
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace cdi {

typedef std::vector<uint8_t> Bytes;

// Named raw pages. The same names are used in fixture files and by `cdi dump`.
//   identify            ATA IDENTIFY DEVICE (512)
//   smart_data          SMART READ DATA (512)
//   smart_thresholds    SMART READ THRESHOLDS (512)
//   smart_log_06        SMART self-test log (512)
//   gpl_AA_PP           READ LOG EXT, log address AA page PP (512)
//   nvme_id_ctrl        NVMe Identify Controller (4096)
//   nvme_id_ns          NVMe Identify Namespace 1 (4096)
//   nvme_log_02         NVMe SMART / Health log (512)
//   nvme_log_06         NVMe Device Self-test log (564)
struct DiskMeta {
    std::string name;      // kernel name: sata1, sdb, nvme0n1
    std::string path;      // /dev/sata1
    bool nvme = false;
    std::string location;  // "Drive 1", "M.2 Drive 1", "USB Disk 1"
    int slot = 0;          // bay / slot number, 0 if unknown
    std::string bus;       // sata | nvme | usb | sas
    std::string pool;      // "Storage Pool 1 › Volume 1 (SHR)" when known
    std::string role;      // "" | cache | hot spare | unused
    uint64_t sizeBytes = 0;
    std::string pcieLink;  // "PCIe 3.0 x4 | PCIe 3.0 x4" (current | max), NVMe only
    std::string usbId;     // vid:pid for USB bridges
};

class DiskIo {
public:
    virtual ~DiskIo() {}
    DiskMeta meta;

    // Returns false when the page cannot be read.
    virtual bool page(const std::string& key, Bytes& out) = 0;

    // 0x00 standby, 0x80 idle, 0xFF active/idle, -1 unknown. Must not spin the drive up.
    virtual int powerMode() { return -1; }
    virtual bool smartEnable() { return false; }
    // kind: "short" | "extended" | "abort"
    virtual bool selfTest(const std::string& kind, std::string& err) { (void)kind; err = "not supported"; return false; }
    // Last error for diagnostics.
    std::string lastError;
};

typedef std::shared_ptr<DiskIo> DiskIoPtr;

// Real devices (linux_disk.cpp)
std::vector<DiskIoPtr> enumerateLinuxDisks();
DiskIoPtr openLinuxDisk(const std::string& nameOrPath);

// Recorded devices (fixture.cpp)
DiskIoPtr loadFixture(const std::string& file, std::string* err = nullptr);
std::vector<DiskIoPtr> loadFixtureDir(const std::string& dir);
std::string dumpFixture(DiskIo& d);  // serialise every readable page

std::string toHex(const uint8_t* p, size_t n);
bool fromHex(const std::string& s, Bytes& out);

}  // namespace cdi
