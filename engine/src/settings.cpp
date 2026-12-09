#include "app.h"
#include <cstdio>
#include <ctime>

#include <cerrno>
#include <fcntl.h>
#include <fstream>
#include <sstream>
#include <sys/stat.h>
#include <unistd.h>

namespace cdi {

Json defaultSettings() {
    static const char* text = R"({
      "alerts": {"caution": true, "bad": true, "degradation": true, "temperature": true, "weeklySummary": false},
      "thresholds": {"hddTemp": 50, "ssdTemp": 60},
      "healthStatus": {"t05": 1, "tC5": 1, "tC6": 1, "tFF": 10},
      "monitoring": {"intervalMinutes": 10, "historyDays": 365, "noWake": true, "postponeDuringRaid": true},
      "schedule": {
        "short": {"enabled": false, "frequency": "weekly", "weekday": 6, "day": 1, "hour": 3},
        "extended": {"enabled": false, "frequency": "monthly", "weekday": 6, "day": 1, "hour": 2}
      },
      "display": {"hideSerial": true}
    })";
    return Json::parse(text);
}

static long long clampInt(const Json& v, long long def, long long lo, long long hi) {
    long long x = v.isNumber() ? v.i() : def;
    return x < lo ? lo : x > hi ? hi : x;
}

static long long oneOf(const Json& v, long long def, std::initializer_list<long long> allowed) {
    long long x = v.isNumber() ? v.i() : def;
    for (long long a : allowed) if (a == x) return x;
    return def;
}

// Rebuild the settings from scratch: unknown keys are dropped, values are bounded.
Json sanitizeSettings(const Json& c) {
    Json d = defaultSettings();
    Json o = Json::object();
    auto boolOf = [&](const char* sec, const char* key) {
        const Json& v = c.get(sec).get(key);
        return v.isBool() ? v.b() : d.get(sec).get(key).b();
    };
    for (const char* k : {"caution", "bad", "degradation", "temperature", "weeklySummary"}) o["alerts"][k] = boolOf("alerts", k);
    o["thresholds"]["hddTemp"] = clampInt(c.get("thresholds").get("hddTemp"), 50, 20, 90);
    o["thresholds"]["ssdTemp"] = clampInt(c.get("thresholds").get("ssdTemp"), 60, 20, 100);
    o["healthStatus"]["t05"] = clampInt(c.get("healthStatus").get("t05"), 1, 0, 65535);
    o["healthStatus"]["tC5"] = clampInt(c.get("healthStatus").get("tC5"), 1, 0, 65535);
    o["healthStatus"]["tC6"] = clampInt(c.get("healthStatus").get("tC6"), 1, 0, 65535);
    o["healthStatus"]["tFF"] = clampInt(c.get("healthStatus").get("tFF"), 10, 0, 99);
    o["monitoring"]["intervalMinutes"] = oneOf(c.get("monitoring").get("intervalMinutes"), 10, {1, 5, 10, 30, 60, 180, 360, 720, 1440});
    o["monitoring"]["historyDays"] = oneOf(c.get("monitoring").get("historyDays"), 365, {30, 90, 180, 365, 730, 1825});
    o["monitoring"]["noWake"] = boolOf("monitoring", "noWake");
    o["monitoring"]["postponeDuringRaid"] = boolOf("monitoring", "postponeDuringRaid");
    for (const char* t : {"short", "extended"}) {
        const Json& s = c.get("schedule").get(t);
        const Json& ds = d.get("schedule").get(t);
        Json e = Json::object();
        e["enabled"] = s.get("enabled").isBool() ? s.get("enabled").b() : ds.get("enabled").b();
        std::string f = s.get("frequency").str();
        e["frequency"] = (f == "daily" || f == "weekly" || f == "monthly") ? f : ds.get("frequency").str();
        e["weekday"] = clampInt(s.get("weekday"), ds.get("weekday").i(), 0, 6);
        e["day"] = clampInt(s.get("day"), ds.get("day").i(), 1, 28);
        e["hour"] = clampInt(s.get("hour"), ds.get("hour").i(), 0, 23);
        o["schedule"][t] = e;
    }
    o["display"]["hideSerial"] = boolOf("display", "hideSerial");
    return o;
}

std::string readTextFile(const std::string& file, bool* ok) {
    std::ifstream f(file, std::ios::binary);
    if (ok) *ok = (bool)f;
    if (!f) return "";
    std::stringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

Json loadSettings(const std::string& file) {
    bool ok = false;
    std::string text = readTextFile(file, &ok);
    if (!ok) return defaultSettings();
    bool parsed = false;
    Json j = Json::parse(text, &parsed);
    return parsed ? sanitizeSettings(j) : defaultSettings();
}

bool writeFileAtomic(const std::string& file, const std::string& content, int mode) {
    std::string tmp = file + ".tmp." + std::to_string((long)getpid());
    int fd = ::open(tmp.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW | O_CLOEXEC, mode);
    if (fd < 0) return false;
    size_t off = 0;
    while (off < content.size()) {
        ssize_t n = ::write(fd, content.data() + off, content.size() - off);
        if (n < 0) { if (errno == EINTR) continue; ::close(fd); ::unlink(tmp.c_str()); return false; }
        off += (size_t)n;
    }
    ::fchmod(fd, (mode_t)mode);
    ::close(fd);
    if (::rename(tmp.c_str(), file.c_str()) != 0) { ::unlink(tmp.c_str()); return false; }
    return true;
}

static std::string g_logFile;

void setLogFile(const std::string& file) { g_logFile = file; }

void logLine(const char* who, const std::string& message) {
    if (g_logFile.empty()) return;
    struct stat st;
    if (stat(g_logFile.c_str(), &st) == 0 && st.st_size > 512 * 1024) rename(g_logFile.c_str(), (g_logFile + ".1").c_str());
    int fd = open(g_logFile.c_str(), O_WRONLY | O_APPEND | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0644);
    if (fd < 0) return;
    if (geteuid() == 0) {
        // written by root before the service account takes over: keep it writable for that account
        std::string dir = g_logFile.substr(0, g_logFile.rfind('/'));
        struct stat ds;
        if (stat(dir.c_str(), &ds) == 0 && ds.st_uid != 0) { if (fchown(fd, ds.st_uid, ds.st_gid) != 0) {} }
    }
    time_t now = time(nullptr);
    struct tm tm;
    localtime_r(&now, &tm);
    char stamp[32];
    strftime(stamp, sizeof stamp, "%Y-%m-%d %H:%M:%S", &tm);
    std::string line = std::string(stamp) + " [" + who + " " + std::to_string((long)getpid()) + " uid=" + std::to_string((long)geteuid()) + "] ";
    for (char c : message) line += ((unsigned char)c < 0x20 || c == 0x7f) ? ' ' : c;
    if (line.size() > 4000) line.resize(4000);
    line += "\n";
    if (write(fd, line.data(), line.size()) < 0) {}
    close(fd);
}

}  // namespace cdi
