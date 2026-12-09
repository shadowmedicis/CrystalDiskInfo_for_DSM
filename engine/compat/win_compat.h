// Minimal Windows/MFC compatibility layer so that the unmodified CrystalDiskInfo
// engine sources (engine/gen, generated from engine/upstream) compile on Linux.
// Only what the portable part of AtaSmart.cpp uses is provided.
#pragma once

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <string>
#include <vector>
#include <unistd.h>

// ---- scalar types (Windows sizes, not Linux ones) -------------------------
typedef uint8_t BYTE, UCHAR, *PBYTE, *PUCHAR, *LPBYTE;
typedef uint16_t WORD, USHORT, *PWORD;
typedef uint32_t DWORD, ULONG, UINT, *PDWORD, *PULONG, UINT32;
typedef int32_t LONG, INT, INT32;
typedef uint64_t ULONGLONG, UINT64, DWORD64, ULONG64, DWORDLONG, QWORD;
typedef int64_t LONGLONG, INT64, __int64_t_compat;
typedef uintptr_t ULONG_PTR, DWORD_PTR, UINT_PTR;
typedef intptr_t LONG_PTR, INT_PTR;
typedef int BOOL, *PBOOL;
typedef char CHAR, *PCHAR, TCHAR, *LPSTR, *LPTSTR;
typedef const char *LPCSTR, *LPCTSTR, *PCTSTR;
typedef wchar_t WCHAR;
typedef const wchar_t *LPCWSTR;
typedef void VOID, *PVOID, *LPVOID;
typedef void *HANDLE, *HMODULE;
typedef size_t SIZE_T;
#define __int64 long long
#define CONST const
#define __cdecl
#define TRUE 1
#define FALSE 0
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
#define MAX_PATH 260

#define _T(x) x
#define TEXT(x) x
#define MAKEWORD(a, b) ((WORD)(((BYTE)((a) & 0xff)) | ((WORD)((BYTE)((b) & 0xff))) << 8))
#define MAKELONG(a, b) ((LONG)(((WORD)((a) & 0xffff)) | ((DWORD)((WORD)((b) & 0xffff))) << 16))
#define LOWORD(l) ((WORD)((l) & 0xffff))
#define HIWORD(l) ((WORD)(((l) >> 16) & 0xffff))
#define LOBYTE(w) ((BYTE)((w) & 0xff))
#define HIBYTE(w) ((BYTE)(((w) >> 8) & 0xff))
#define ZeroMemory(p, n) memset((p), 0, (n))
#define CopyMemory(d, s, n) memcpy((d), (s), (n))
#define _tcslen strlen
#define _tcscmp strcmp
#define _tcsicmp strcasecmp
#define _ttoi atoi
#define _tstoi atoi
#define _tcstol strtol
#define _tcstoul strtoul
#define _stprintf_s snprintf
#define wsprintf sprintf
#define _wtoi atoi
#define _tstof atof
#define UNREFERENCED_PARAMETER(x) (void)(x)
typedef int16_t SHORT;

inline void memcpy_s(void* d, size_t dn, const void* s, size_t n) { memcpy(d, s, n < dn ? n : dn); }
inline void strncpy_s(char* d, size_t dn, const char* s, size_t n) {
    if (!dn) return;
    size_t m = n < dn - 1 ? n : dn - 1, i = 0;
    for (; i < m && s[i]; i++) d[i] = s[i];
    d[i] = 0;
}

// Byte helpers, same semantics as upstream Priscilla/UtilityFx.cpp.
inline ULONG64 B8toB64(BYTE b0, BYTE b1 = 0, BYTE b2 = 0, BYTE b3 = 0, BYTE b4 = 0, BYTE b5 = 0, BYTE b6 = 0, BYTE b7 = 0) {
    return ((ULONG64)b7 << 56) + ((ULONG64)b6 << 48) + ((ULONG64)b5 << 40) + ((ULONG64)b4 << 32) +
           ((ULONG64)b3 << 24) + ((ULONG64)b2 << 16) + ((ULONG64)b1 << 8) + (ULONG64)b0;
}
inline DWORD B8toB32(BYTE b0, BYTE b1 = 0, BYTE b2 = 0, BYTE b3 = 0) {
    return ((DWORD)b3 << 24) + ((DWORD)b2 << 16) + ((DWORD)b1 << 8) + (DWORD)b0;
}
inline ULONG64 B8toB64le_ptr(const BYTE* v) { ULONG64 u; memcpy(&u, v, sizeof(u)); return u; }
inline DWORD B8toB32le_ptr(const BYTE* v) { return (DWORD)v[0] | ((DWORD)v[1] << 8) | ((DWORD)v[2] << 16) | ((DWORD)v[3] << 24); }
inline INT B8toINTle_ptr(const BYTE* v) { return (INT)B8toB32le_ptr(v); }
inline USHORT B8toB16le_ptr(const BYTE* v) { return (USHORT)(v[0] | (v[1] << 8)); }
inline SHORT B8toSHORTle_ptr(const BYTE* v) { return (SHORT)B8toB16le_ptr(v); }
inline ULONG64 B8toB64le(const BYTE (&v)[6]) {
    return (ULONG64)v[0] | ((ULONG64)v[1] << 8) | ((ULONG64)v[2] << 16) | ((ULONG64)v[3] << 24) |
           ((ULONG64)v[4] << 32) | ((ULONG64)v[5] << 40);
}
inline DWORD B8toB32le(const BYTE (&v)[6]) { return B8toB32le_ptr(v); }
inline INT B8toINTle(const BYTE (&v)[6]) { return (INT)B8toB32le_ptr(v); }
inline USHORT B8toB16le(const BYTE (&v)[6]) { return B8toB16le_ptr(v); }

inline void Sleep(DWORD ms) { usleep(ms * 1000); }
inline ULONGLONG GetTickCount64() { return 0; }
inline void CloseHandle(HANDLE) {}

// Debug trace: enabled with CDI_DEBUG=1 in the environment.
void CdiDebugPrint(const char* s);
#define DebugPrint(x) CdiDebugPrint(CString(x))

// ---- CString (narrow, UTF-8/ASCII) ----------------------------------------
class CString {
public:
    CString() {}
    CString(const char* s) : s_(s ? s : "") {}
    CString(const char* s, int n) : s_(s ? std::string(s, (size_t)n) : std::string()) {}
    CString(const std::string& s) : s_(s) {}
    CString(const wchar_t* w) { assignWide(w); }
    CString(const unsigned char* s) : s_(s ? (const char*)s : "") {}
    CString(char c, int n = 1) : s_((size_t)n, c) {}

    CString& operator=(const char* s) { s_ = s ? s : ""; return *this; }
    CString& operator=(const wchar_t* w) { assignWide(w); return *this; }
    CString& operator=(char c) { s_.assign(1, c); return *this; }
    CString& operator=(const unsigned char* s) { s_ = s ? (const char*)s : ""; return *this; }

    operator const char*() const { return s_.c_str(); }
    const char* GetString() const { return s_.c_str(); }
    const std::string& str() const { return s_; }

    int GetLength() const { return (int)s_.size(); }
    bool IsEmpty() const { return s_.empty(); }
    void Empty() { s_.clear(); }
    char GetAt(int i) const { return (i >= 0 && i < (int)s_.size()) ? s_[(size_t)i] : 0; }
    char operator[](int i) const { return GetAt(i); }
    void SetAt(int i, char c) { if (i >= 0 && i < (int)s_.size()) s_[(size_t)i] = c; }

    int Find(const char* sub, int start = 0) const {
        if (start < 0) start = 0;
        if (start > (int)s_.size()) return -1;
        size_t p = s_.find(sub, (size_t)start);
        return p == std::string::npos ? -1 : (int)p;
    }
    int Find(char c, int start = 0) const {
        if (start < 0) start = 0;
        size_t p = s_.find(c, (size_t)start);
        return p == std::string::npos ? -1 : (int)p;
    }
    int ReverseFind(char c) const {
        size_t p = s_.rfind(c);
        return p == std::string::npos ? -1 : (int)p;
    }
    int FindOneOf(const char* set) const {
        size_t p = s_.find_first_of(set);
        return p == std::string::npos ? -1 : (int)p;
    }
    int Compare(const char* o) const { return strcmp(s_.c_str(), o); }
    int CompareNoCase(const char* o) const { return strcasecmp(s_.c_str(), o); }

    CString Mid(int first) const {
        if (first < 0) first = 0;
        if (first >= (int)s_.size()) return CString();
        return CString(s_.substr((size_t)first));
    }
    CString Mid(int first, int count) const {
        if (first < 0) first = 0;
        if (count < 0) count = 0;
        if (first >= (int)s_.size()) return CString();
        return CString(s_.substr((size_t)first, (size_t)count));
    }
    CString Left(int n) const {
        if (n < 0) n = 0;
        return CString(s_.substr(0, (size_t)n));
    }
    CString Right(int n) const {
        if (n < 0) n = 0;
        if (n >= (int)s_.size()) return *this;
        return CString(s_.substr(s_.size() - (size_t)n));
    }

    CString& MakeUpper() { for (auto& c : s_) if (c >= 'a' && c <= 'z') c = (char)(c - 32); return *this; }
    CString& MakeLower() { for (auto& c : s_) if (c >= 'A' && c <= 'Z') c = (char)(c + 32); return *this; }
    CString& MakeReverse() { s_.assign(s_.rbegin(), s_.rend()); return *this; }

    CString& TrimLeft() { size_t p = s_.find_first_not_of(" \t\r\n"); s_.erase(0, p == std::string::npos ? s_.size() : p); return *this; }
    CString& TrimRight() { size_t p = s_.find_last_not_of(" \t\r\n"); s_.erase(p == std::string::npos ? 0 : p + 1); return *this; }
    CString& Trim() { TrimRight(); return TrimLeft(); }
    CString& TrimLeft(const char* set) { size_t p = s_.find_first_not_of(set); s_.erase(0, p == std::string::npos ? s_.size() : p); return *this; }
    CString& TrimRight(const char* set) { size_t p = s_.find_last_not_of(set); s_.erase(p == std::string::npos ? 0 : p + 1); return *this; }
    CString& Trim(const char* set) { TrimRight(set); return TrimLeft(set); }
    CString& TrimRight(char c) { char b[2] = {c, 0}; return TrimRight(b); }
    CString& TrimLeft(char c) { char b[2] = {c, 0}; return TrimLeft(b); }

    int Replace(const char* from, const char* to) {
        size_t fl = strlen(from), tl = strlen(to), pos = 0;
        int n = 0;
        if (!fl) return 0;
        while ((pos = s_.find(from, pos)) != std::string::npos) { s_.replace(pos, fl, to); pos += tl; n++; }
        return n;
    }
    int Replace(char from, char to) {
        int n = 0;
        for (auto& c : s_) if (c == from) { c = to; n++; }
        return n;
    }
    int Remove(char ch) {
        size_t before = s_.size();
        std::string out;
        for (char c : s_) if (c != ch) out += c;
        s_.swap(out);
        return (int)(before - s_.size());
    }
    int Delete(int index, int count = 1) {
        if (index >= 0 && index < (int)s_.size()) s_.erase((size_t)index, (size_t)count);
        return (int)s_.size();
    }
    int Insert(int index, const char* str) {
        if (index < 0) index = 0;
        if (index > (int)s_.size()) index = (int)s_.size();
        s_.insert((size_t)index, str);
        return (int)s_.size();
    }

    // MFC's wide Format treats %s as TCHAR*; with narrow TCHAR plain vsnprintf matches.
    void Format(const char* fmt, ...) __attribute__((format(printf, 2, 3))) {
        va_list ap;
        va_start(ap, fmt);
        FormatV(fmt, ap);
        va_end(ap);
    }
    void FormatV(const char* fmt, va_list ap) {
        va_list ap2;
        va_copy(ap2, ap);
        int n = vsnprintf(nullptr, 0, fmt, ap2);
        va_end(ap2);
        if (n < 0) { s_.clear(); return; }
        std::string buf((size_t)n + 1, '\0');
        vsnprintf(&buf[0], (size_t)n + 1, fmt, ap);
        buf.resize((size_t)n);
        s_.swap(buf);
    }
    void AppendFormat(const char* fmt, ...) __attribute__((format(printf, 2, 3))) {
        va_list ap;
        va_start(ap, fmt);
        CString t;
        t.FormatV(fmt, ap);
        va_end(ap);
        s_ += t.s_;
    }
    void Append(const char* s) { s_ += s; }

    CString& operator+=(const CString& o) { s_ += o.s_; return *this; }
    CString& operator+=(const char* o) { s_ += o; return *this; }
    CString& operator+=(char c) { s_ += c; return *this; }

    friend CString operator+(const CString& a, const CString& b) { return CString(a.s_ + b.s_); }
    friend CString operator+(const CString& a, const char* b) { return CString(a.s_ + b); }
    friend CString operator+(const char* a, const CString& b) { return CString(std::string(a) + b.s_); }
    friend CString operator+(const CString& a, char b) { return CString(a.s_ + b); }
    friend bool operator==(const CString& a, const CString& b) { return a.s_ == b.s_; }
    friend bool operator==(const CString& a, const char* b) { return a.s_ == b; }
    friend bool operator==(const char* a, const CString& b) { return b.s_ == a; }
    friend bool operator!=(const CString& a, const CString& b) { return a.s_ != b.s_; }
    friend bool operator!=(const CString& a, const char* b) { return a.s_ != b; }
    friend bool operator<(const CString& a, const CString& b) { return a.s_ < b.s_; }

private:
    void assignWide(const wchar_t* w) {
        s_.clear();
        if (!w) return;
        for (; *w; ++w) s_ += (*w < 0x80) ? (char)*w : '?';
    }
    std::string s_;
};
typedef CString CStringA;
typedef CString CStringW;

// ---- CArray / CStringArray --------------------------------------------------
template <class T, class ARG = const T&>
class CArray {
public:
    INT_PTR GetCount() const { return (INT_PTR)v_.size(); }
    INT_PTR GetSize() const { return (INT_PTR)v_.size(); }
    bool IsEmpty() const { return v_.empty(); }
    INT_PTR Add(const T& t) { v_.push_back(t); return (INT_PTR)v_.size() - 1; }
    void RemoveAll() { v_.clear(); }
    void RemoveAt(INT_PTR i, INT_PTR n = 1) { v_.erase(v_.begin() + i, v_.begin() + i + n); }
    void SetAt(INT_PTR i, const T& t) { v_[(size_t)i] = t; }
    T& GetAt(INT_PTR i) { return v_[(size_t)i]; }
    const T& GetAt(INT_PTR i) const { return v_[(size_t)i]; }
    T& ElementAt(INT_PTR i) { return v_[(size_t)i]; }
    T& operator[](INT_PTR i) { return v_[(size_t)i]; }
    const T& operator[](INT_PTR i) const { return v_[(size_t)i]; }
    T* GetData() { return v_.data(); }
private:
    std::vector<T> v_;
};
typedef CArray<CString, CString> CStringArray;

// ---- Windows structures referenced by AtaSmart.h ---------------------------
#pragma pack(push, 1)
typedef struct _IDEREGS {
    BYTE bFeaturesReg;
    BYTE bSectorCountReg;
    BYTE bSectorNumberReg;
    BYTE bCylLowReg;
    BYTE bCylHighReg;
    BYTE bDriveHeadReg;
    BYTE bCommandReg;
    BYTE bReserved;
} IDEREGS, *PIDEREGS, *LPIDEREGS;

typedef struct _DRIVERSTATUS {
    BYTE bDriverError;
    BYTE bIDEError;
    BYTE bReserved[2];
    DWORD dwReserved[2];
} DRIVERSTATUS, *PDRIVERSTATUS, *LPDRIVERSTATUS;

typedef struct _SENDCMDINPARAMS {
    DWORD cBufferSize;
    IDEREGS irDriveRegs;
    BYTE bDriveNumber;
    BYTE bReserved[3];
    DWORD dwReserved[4];
    BYTE bBuffer[1];
} SENDCMDINPARAMS, *PSENDCMDINPARAMS, *LPSENDCMDINPARAMS;

typedef struct _SENDCMDOUTPARAMS {
    DWORD cBufferSize;
    DRIVERSTATUS DriverStatus;
    BYTE bBuffer[1];
} SENDCMDOUTPARAMS, *PSENDCMDOUTPARAMS, *LPSENDCMDOUTPARAMS;
#pragma pack(pop)

typedef union _LARGE_INTEGER {
    struct { DWORD LowPart; LONG HighPart; };
    LONGLONG QuadPart;
} LARGE_INTEGER;

typedef struct _DISK_EXTENT {
    DWORD DiskNumber;
    LARGE_INTEGER StartingOffset;
    LARGE_INTEGER ExtentLength;
} DISK_EXTENT, *PDISK_EXTENT;

typedef struct _GUID {
    uint32_t Data1;
    uint16_t Data2;
    uint16_t Data3;
    uint8_t Data4[8];
} GUID;

// JMicron USB RAID bridge structures (upstream JMicronUsbRaidDef.h); never filled on Linux,
// declared because AddDiskNVMe takes them as optional arguments.
#pragma pack(push, 1)
typedef struct _NVME_PORT_40 {
    uint8_t ModelName[41]; uint8_t SerialNumber[21]; uint32_t SectorSize; uint32_t Capacity; uint32_t CapacityOffset;
    uint8_t DeviceState; uint8_t RaidIndex; uint8_t MemberIndex; uint8_t PortType; uint8_t PCIeSpeed; uint8_t PCIeLANE;
    uint16_t PortErrorStatus; uint8_t DiskType;
} NVME_PORT_40;
typedef struct _NVME_PORT_20 {
    uint8_t ModelName[21]; uint8_t SerialNumber[21]; uint32_t SectorSize; uint32_t Capacity; uint32_t CapacityOffset;
    uint8_t DeviceState; uint8_t RaidIndex; uint8_t MemberIndex; uint8_t PortType; uint8_t PCIeSpeed; uint8_t PCIeLANE;
    uint16_t PortErrorStatus; uint8_t DiskType;
} NVME_PORT_20;
typedef struct _NVME_ID {
    uint16_t PCIeVID; uint16_t PCIeSubSysVID; uint8_t ControllerMultIO; uint8_t MaxTransferSize; uint16_t ControllerID;
    uint8_t FirmwareRevision[8]; uint8_t FGUID[16]; uint16_t WarnTemperatureThreshold; uint16_t CriticalTemperatureThreshold;
    uint16_t MinThermalTemperature; uint16_t MaxThermalTemperature; uint32_t NumOFNamespace; uint8_t IeeeOuiID[3];
} NVME_ID;
#pragma pack(pop)

#define IDENTIFY_BUFFER_SIZE 512
#define READ_ATTRIBUTE_BUFFER_SIZE 512
#define READ_THRESHOLD_BUFFER_SIZE 512
#define SMART_CMD 0xB0
#define ID_CMD 0xEC
#define ATAPI_ID_CMD 0xA1
#define READ_ATTRIBUTES 0xD0
#define READ_THRESHOLDS 0xD1
#define ENABLE_SMART 0xD8
#define DISABLE_SMART 0xD9
#define RETURN_SMART_STATUS 0xDA
#define SMART_CYL_LOW 0x4F
#define SMART_CYL_HI 0xC2

// SlotSpeedGetter.h (PCIe link speed lookup through Windows SetupAPI) replacement.
typedef enum _PCIeSpecification { PCIe1d0 = 1, PCIe2d0 = 2, PCIe3d0 = 3, PCIe4d0 = 4, PCIe5d0 = 5 } PCIeSpecification;
typedef enum _PCIeDataWidth {
    PCIex1 = 1, PCIex2 = 2, PCIex4 = 4, PCIex8 = 8, PCIex12 = 12, PCIex16 = 16, PCIex32 = 32
} PCIeDataWidth;
typedef struct _SlotSpeed { PCIeSpecification SpecVersion; PCIeDataWidth LinkWidth; } SlotSpeed;
typedef struct _SlotMaxCurrSpeed { SlotSpeed Maximum; SlotSpeed Current; } SlotMaxCurrSpeed;
// Implemented in linux_io.cpp from sysfs.
SlotMaxCurrSpeed GetPCIeSlotSpeed(const INT physicalDriveId, const BOOL IsKernelVerEqualOrOver6);
CString SlotSpeedToString(SlotSpeed speedtoconv);
