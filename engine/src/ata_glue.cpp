// Linux implementations of the CAtaSmart device-access members that the
// portable upstream code calls. Windows-only back ends (CSMI, MegaRAID, WMI,
// USB bridge vendor commands, Intel RST...) report "not available".
#include "engine.h"

#include <cstdio>

using namespace cdi;

static std::vector<DiskIoPtr> g_registry;  // index = "physicalDriveId"

namespace cdi {
void setRegistry(const std::vector<DiskIoPtr>& disks) { g_registry = disks; }
DiskIo* registryAt(int id) { return (id >= 0 && id < (int)g_registry.size()) ? g_registry[(size_t)id].get() : nullptr; }
}  // namespace cdi

void CdiDebugPrint(const char* s) {
    static int on = -1;
    if (on < 0) { const char* e = getenv("CDI_DEBUG"); on = (e && *e && *e != '0') ? 1 : 0; }
    if (on) fprintf(stderr, "[cdi] %s\n", s);
}

// ---- construction -----------------------------------------------------------
CAtaSmart::CAtaSmart() {
    m_bAtaPassThrough = TRUE;
    m_bAtaPassThroughSmart = TRUE;
    m_bNVMeStorageQuery = TRUE;
}
CAtaSmart::~CAtaSmart() {}

// ---- ATA (CMD_TYPE_PHYSICAL_DRIVE) -----------------------------------------
static bool readPage(INT id, const char* key, void* dst, size_t n) {
    DiskIo* d = registryAt(id);
    if (!d) return false;
    Bytes b;
    if (!d->page(key, b) || b.size() < n) return false;
    memcpy(dst, b.data(), n);
    return true;
}

BOOL CAtaSmart::DoIdentifyDevicePd(INT physicalDriveId, BYTE, IDENTIFY_DEVICE* data) {
    return readPage(physicalDriveId, "identify", data, sizeof(ATA_IDENTIFY_DEVICE));
}

BOOL CAtaSmart::GetSmartAttributePd(INT physicalDriveId, BYTE, ATA_SMART_INFO* asi) {
    if (!readPage(physicalDriveId, "smart_data", asi->SmartReadData, 512)) return FALSE;
    return FillSmartData(asi);
}

BOOL CAtaSmart::GetSmartThresholdPd(INT physicalDriveId, BYTE, ATA_SMART_INFO* asi) {
    if (!readPage(physicalDriveId, "smart_thresholds", asi->SmartReadThreshold, 512)) return FALSE;
    return FillSmartThreshold(asi);
}

BOOL CAtaSmart::ControlSmartStatusPd(INT physicalDriveId, BYTE, BYTE command) {
    DiskIo* d = registryAt(physicalDriveId);
    if (!d || command != ENABLE_SMART) return FALSE;
    return d->smartEnable();
}

BOOL CAtaSmart::ReadLogExtPd(INT physicalDriveId, BYTE, BYTE logAddress, BYTE logPage, PBYTE data, DWORD dataSize) {
    char key[16];
    snprintf(key, sizeof key, "gpl_%02x_%02x", logAddress, logPage);
    return readPage(physicalDriveId, key, data, dataSize < 512 ? dataSize : 512);
}

BOOL CAtaSmart::SendAtaCommandPd(INT, BYTE, BYTE, BYTE, BYTE, PBYTE, DWORD) { return FALSE; }

// ---- NVMe (CMD_TYPE_NVME_STORAGE_QUERY) ------------------------------------
BOOL CAtaSmart::DoIdentifyDeviceNVMeStorageQuery(INT physicalDriveId, INT, INT, IDENTIFY_DEVICE* data, DWORD* diskSize) {
    DiskIo* d = registryAt(physicalDriveId);
    if (!d) return FALSE;
    Bytes ns;
    if (diskSize) {
        *diskSize = 0;
        if (d->page("nvme_id_ns", ns) && ns.size() >= 4096) {
            ULONG64 totalLBA = B8toB64le_ptr(&ns[0]);
            int fmt = ns[26] & 0x0f;
            int sectorSize = 1 << ns[128 + 4 * fmt + 2];
            *diskSize = (DWORD)(totalLBA * (ULONG64)sectorSize / 1000 / 1000);
        } else if (d->meta.sizeBytes) {
            *diskSize = (DWORD)(d->meta.sizeBytes / 1000 / 1000);
        }
    }
    return readPage(physicalDriveId, "nvme_id_ctrl", data, sizeof(NVME_IDENTIFY_DEVICE));
}

BOOL CAtaSmart::GetNvMeIdentifyControllerData(INT physicalDriveId, BYTE* data) {
    return readPage(physicalDriveId, "nvme_id_ctrl", data, sizeof(NVME_IDENTIFY_DEVICE));
}

BOOL CAtaSmart::GetSmartAttributeNVMeStorageQuery(INT physicalDriveId, INT, INT, ATA_SMART_INFO* asi) {
    if (!readPage(physicalDriveId, "nvme_log_02", asi->SmartReadData, 512)) return FALSE;
    BYTE ctrl[4096] = {};
    if (GetNvMeIdentifyControllerData(physicalDriveId, ctrl)) {
        asi->IsNvmeThresholdSupported = IsNVMeTemperatureThresholdDefined(ctrl);
        asi->IsNvmeThermalManagementSupported = IsNVMeThermalManagementTemperatureDefined(ctrl);
    }
    return TRUE;
}

// ---- PCIe link speed ---------------------------------------------------------
static SlotSpeed parseLink(const std::string& s) {  // "PCIe 3.0 x4"
    SlotSpeed v = {};
    int gen = 0, minor = 0, width = 0;
    if (sscanf(s.c_str(), " PCIe %d.%d x%d", &gen, &minor, &width) == 3) {
        v.SpecVersion = (PCIeSpecification)gen;
        v.LinkWidth = (PCIeDataWidth)width;
    }
    return v;
}

SlotMaxCurrSpeed GetPCIeSlotSpeed(const INT physicalDriveId, const BOOL) {
    SlotMaxCurrSpeed r = {};
    DiskIo* d = registryAt(physicalDriveId);
    if (!d) return r;
    size_t bar = d->meta.pcieLink.find('|');
    if (bar == std::string::npos) return r;
    r.Current = parseLink(d->meta.pcieLink.substr(0, bar));
    r.Maximum = parseLink(d->meta.pcieLink.substr(bar + 1));
    return r;
}

CString SlotSpeedToString(SlotSpeed speedtoconv) {
    CString result;
    if (speedtoconv.SpecVersion == 0 || speedtoconv.LinkWidth == 0) result.Format("----");
    else result.Format("PCIe %d.0 x%d", speedtoconv.SpecVersion, speedtoconv.LinkWidth);
    return result;
}

// ---- back ends that do not exist on Linux ------------------------------------
BOOL CAtaSmart::GetSmartAttributeSi(INT, ATA_SMART_INFO*) { return FALSE; }
BOOL CAtaSmart::GetSmartAttributeWmi(ATA_SMART_INFO*) { return FALSE; }
BOOL CAtaSmart::GetSmartThresholdWmi(ATA_SMART_INFO*) { return FALSE; }
BOOL CAtaSmart::GetSmartAttributeSat(INT, BYTE, ATA_SMART_INFO*) { return FALSE; }
BOOL CAtaSmart::GetSmartThresholdSat(INT, BYTE, ATA_SMART_INFO*) { return FALSE; }
BOOL CAtaSmart::ControlSmartStatusSat(INT, BYTE, BYTE, COMMAND_TYPE) { return FALSE; }
BOOL CAtaSmart::GetSmartAttributeScsi(INT, INT, ATA_SMART_INFO*) { return FALSE; }
BOOL CAtaSmart::GetSmartThresholdScsi(INT, INT, ATA_SMART_INFO*) { return FALSE; }
BOOL CAtaSmart::ControlSmartStatusScsi(INT, INT, BYTE) { return FALSE; }
BOOL CAtaSmart::GetSmartAttributeCsmi(INT, PCSMI_SAS_PHY_ENTITY, ATA_SMART_INFO*) { return FALSE; }
BOOL CAtaSmart::GetSmartThresholdCsmi(INT, PCSMI_SAS_PHY_ENTITY, ATA_SMART_INFO*) { return FALSE; }
BOOL CAtaSmart::ControlSmartStatusCsmi(INT, PCSMI_SAS_PHY_ENTITY, BYTE) { return FALSE; }
BOOL CAtaSmart::GetSmartAttributeMegaRAID(INT, INT, ATA_SMART_INFO*) { return FALSE; }
BOOL CAtaSmart::GetSmartThresholdMegaRAID(INT, INT, ATA_SMART_INFO*) { return FALSE; }
BOOL CAtaSmart::ControlSmartStatusMegaRAID(INT, INT, BYTE) { return FALSE; }
BOOL CAtaSmart::GetSmartDataAMD_RC2(INT, ATA_SMART_INFO*) { return FALSE; }
BOOL CAtaSmart::GetSmartThresholdAMD_RC2(INT, ATA_SMART_INFO*) { return FALSE; }
BOOL CAtaSmart::GetSmartAttributeNVMeIntel(INT, INT, INT, ATA_SMART_INFO*) { return FALSE; }
BOOL CAtaSmart::GetSmartAttributeNVMeASMedia(INT, INT, INT, ATA_SMART_INFO*) { return FALSE; }
BOOL CAtaSmart::GetSmartAttributeNVMeJMicron(INT, INT, INT, ATA_SMART_INFO*) { return FALSE; }
BOOL CAtaSmart::GetSmartAttributeNVMeRealtek(INT, INT, INT, ATA_SMART_INFO*) { return FALSE; }
BOOL CAtaSmart::GetSmartAttributeNVMeRealtek9220DP(INT, INT, INT, ATA_SMART_INFO*) { return FALSE; }
BOOL CAtaSmart::GetSmartAttributeNVMeSamsung(INT, INT, INT, ATA_SMART_INFO*) { return FALSE; }
BOOL CAtaSmart::GetSmartAttributeNVMeSamsung951(INT, INT, INT, ATA_SMART_INFO*) { return FALSE; }
BOOL CAtaSmart::GetSmartAttributeNVMeIntelRst(INT, INT, INT, ATA_SMART_INFO*) { return FALSE; }
BOOL CAtaSmart::GetSmartAttributeNVMeIntelVroc(INT, INT, INT, ATA_SMART_INFO*) { return FALSE; }
