// Bridge between the upstream CrystalDiskInfo engine (CAtaSmart) and the rest
// of the package: scan devices, expose the result as JSON.
#pragma once
#include "AtaSmart.h"
#include "diskio.h"
#include "json.h"

namespace cdi {

void setRegistry(const std::vector<DiskIoPtr>& disks);
DiskIo* registryAt(int id);

// User-adjustable evaluation parameters ("Health Status Setting" and thresholds).
struct EvalSettings {
    int threshold05 = 1;   // raw value at which 05 raises Caution (0 = ignore)
    int thresholdC5 = 1;
    int thresholdC6 = 1;
    int thresholdFF = 10;  // SSD remaining life (%) at which Caution is raised
    int alarmTempHdd = 50;
    int alarmTempSsd = 60;
    bool noWake = true;    // do not query drives that are spun down
    static EvalSettings fromJson(const Json& settings);
};

// Gives access to the protected upstream entry points.
class Engine : public CAtaSmart {
public:
    // Scans every registered device. Returns the "drives" array.
    Json scan(const std::vector<DiskIoPtr>& disks, const EvalSettings& s);

private:
    Json describe(DWORD index, DiskIo& io, const EvalSettings& s);
    const char* attributeStatus(const ATA_SMART_INFO& d, DWORD j) const;
    bool isLifeAttribute(const ATA_SMART_INFO& d, DWORD j) const;
};

const char* statusName(DWORD diskStatus);
std::string driveKey(const std::string& model, const std::string& serial);
Json parseSelfTest(DiskIo& io, const Bytes* smartData);

}  // namespace cdi
