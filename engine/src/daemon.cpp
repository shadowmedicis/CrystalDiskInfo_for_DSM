// Monitoring service. Needs root to read the disks; everything it publishes is
// plain JSON so that the unprivileged web API only ever reads files.
//
//   <run>/state.json        latest scan (tmpfs: polling never wakes the disks)
//   <run>/requests/*.req    commands dropped by the web API (scan, selftest, reload)
//   <run>/responses/*.res   their outcome
//   <var>/settings.json     written by the web API
//   <var>/known.json        last known state per drive (alert baseline)
//   <var>/events.json       alert history
//   <var>/history/<id>.csv  one row per poll
#include "app.h"
#include "upstream_version.h"

#include <algorithm>
#include <cerrno>
#include <csignal>
#include <ctime>
#include <dirent.h>
#include <fcntl.h>
#include <fstream>
#include <sstream>
#include <grp.h>
#include <linux/capability.h>
#include <sys/prctl.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

namespace cdi {

static volatile sig_atomic_t g_stop = 0;
static void onSignal(int) { g_stop = 1; }

namespace {

struct Paths {
    std::string var, run, fixtures;
};

bool isRealDir(const std::string& p) {
    struct stat st;
    return lstat(p.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

bool ensureDir(const std::string& p, mode_t mode) {
    if (isRealDir(p)) return true;
    struct stat st;
    if (lstat(p.c_str(), &st) == 0) return false;  // exists but is not a directory (or is a link)
    return mkdir(p.c_str(), mode) == 0;
}

// Reads a small regular file without following links.
bool readSmallFile(const std::string& p, std::string& out, size_t limit = 256 * 1024) {
    int fd = open(p.c_str(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) return false;
    struct stat st;
    if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || (size_t)st.st_size > limit) { close(fd); return false; }
    out.clear();
    char buf[8192];
    ssize_t n;
    while ((n = read(fd, buf, sizeof buf)) > 0) {
        out.append(buf, (size_t)n);
        if (out.size() > limit) { close(fd); return false; }
    }
    close(fd);
    return n == 0;
}

Json readJsonFile(const std::string& p) {
    std::string text;
    if (!readSmallFile(p, text, 4 * 1024 * 1024)) return Json();
    bool ok = false;
    Json j = Json::parse(text, &ok);
    return ok ? j : Json();
}

std::string isoLocal(time_t t) {
    struct tm tm;
    localtime_r(&t, &tm);
    char b[32];
    strftime(b, sizeof b, "%Y-%m-%d %H:%M:%S", &tm);
    return b;
}

int statusRank(const std::string& s) { return s == "good" ? 1 : s == "caution" ? 2 : s == "bad" ? 3 : 0; }

// Least privilege for the monitoring daemon. Root is only needed to get here: the process
// becomes the package's service account and keeps three capabilities, nothing else:
//   CAP_SYS_RAWIO        ATA pass-through (SG_IO) for IDENTIFY, SMART and self-tests
//   CAP_SYS_ADMIN        NVMe admin commands (the kernel asks for it; there is no narrower one)
//   CAP_DAC_READ_SEARCH  open the /dev nodes read-only (they belong to root)
// It cannot write to a drive or to files of other accounts, and cannot become root again.
bool dropToServiceAccount(uid_t uid, gid_t gid) {
    const unsigned keep = (1u << CAP_SYS_RAWIO) | (1u << CAP_SYS_ADMIN) | (1u << CAP_DAC_READ_SEARCH);
    struct __user_cap_header_struct hdr;
    struct __user_cap_data_struct data[2];
    memset(&hdr, 0, sizeof hdr);
    memset(data, 0, sizeof data);
    hdr.version = _LINUX_CAPABILITY_VERSION_3;
    if (syscall(SYS_capget, &hdr, data) != 0) return false;
    const unsigned have = data[0].permitted & keep;   // a container may not grant all three

    for (int cap = 0; cap < 64; cap++) {
        if (cap < 32 && (keep & (1u << cap))) continue;
        if (prctl(PR_CAPBSET_DROP, cap, 0, 0, 0) != 0 && errno == EINVAL) break;   // past the last capability
    }
    if (prctl(PR_SET_KEEPCAPS, 1, 0, 0, 0) != 0) return false;
    if (setgroups(0, nullptr) != 0 || setgid(gid) != 0 || setuid(uid) != 0) return false;

    memset(&hdr, 0, sizeof hdr);
    memset(data, 0, sizeof data);
    hdr.version = _LINUX_CAPABILITY_VERSION_3;
    data[0].permitted = data[0].effective = have;
    if (syscall(SYS_capset, &hdr, data) != 0) return false;
    prctl(PR_SET_KEEPCAPS, 0, 0, 0, 0);
    prctl(PR_SET_DUMPABLE, 0, 0, 0, 0);   // same-account processes cannot attach to it or read its memory
    if (setuid(0) == 0 || geteuid() != uid) return false;   // must be irreversible
    return true;
}

class Daemon {
public:
    explicit Daemon(const Paths& p) : p_(p) {}

    int run(bool once) {
        if (!ensureDir(p_.run, 0755) || !ensureDir(p_.run + "/requests", 0733) || !ensureDir(p_.run + "/responses", 0755) ||
            !ensureDir(p_.var + "/history", 0755)) {
            fprintf(stderr, "cdi daemon: cannot prepare %s or %s\n", p_.run.c_str(), p_.var.c_str());
            return 1;
        }
        // The web API runs as the package's service account (owner of <var>): let it drop requests.
        chmod((p_.run + "/requests").c_str(), 0700);
        // One daemon at a time (systemd unit, a leftover supervisor of version 0.1, a manual start).
        // The lock is taken before switching accounts and kept for the life of the process.
        lockFd_ = open((p_.run + ".daemon.lock").c_str(), O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0600);
        if (lockFd_ >= 0) {
            struct flock fl;
            memset(&fl, 0, sizeof fl);
            fl.l_type = F_WRLCK;
            fl.l_whence = SEEK_SET;
            if (fcntl(lockFd_, F_SETLK, &fl) != 0) {
                logLine("daemon", "another monitoring daemon is already running, exiting");
                return 0;
            }
        }
        rawAccess_ = geteuid() == 0;
        struct stat st;
        if (geteuid() == 0 && stat(p_.var.c_str(), &st) == 0 && st.st_uid != 0) {
            // Started as root: hand the working files to the service account, then become
            // that account for good, keeping only what reading S.M.A.R.T. data requires.
            for (const std::string& d : {p_.run, p_.run + "/requests", p_.run + "/responses", p_.var + "/history"}) {
                if (chown(d.c_str(), st.st_uid, st.st_gid) != 0) {}
                if (DIR* dir = opendir(d.c_str())) {
                    while (struct dirent* e = readdir(dir)) {
                        if (e->d_name[0] == '.') continue;
                        if (lchown((d + "/" + e->d_name).c_str(), st.st_uid, st.st_gid) != 0) {}
                    }
                    closedir(dir);
                }
            }
            for (const char* f : {"/known.json", "/events.json", "/settings.json"})
                if (lchown((p_.var + f).c_str(), st.st_uid, st.st_gid) != 0) {}
            if (!dropToServiceAccount(st.st_uid, st.st_gid)) {
                logLine("daemon", std::string("cannot switch to the service account: ") + strerror(errno));
                fprintf(stderr, "cdi daemon: cannot switch to the service account, not running as root instead\n");
                return 1;
            }
        }
        {
            std::string caps;
            std::ifstream f("/proc/self/status");
            for (std::string l; std::getline(f, l);) if (l.compare(0, 6, "CapEff") == 0 || l.compare(0, 6, "CapPrm") == 0) caps += " " + l;
            logLine("daemon", "started, version " CDI_PACKAGE_VERSION " engine " CDI_UPSTREAM_VERSION ", uid " + std::to_string((long)geteuid()) +
                              ", gid " + std::to_string((long)getegid()) + "," + caps);
        }
        startedAt_ = time(nullptr);
        known_ = readJsonFile(p_.var + "/known.json");
        if (!known_.isObject()) known_ = Json::object();
        events_ = readJsonFile(p_.var + "/events.json");
        if (!events_.isArray()) events_ = Json::array();
        reloadSettings(true);
        writeFileAtomic(p_.run + "/daemon.pid", std::to_string((long)getpid()) + "\n");

        scan("startup");
        if (once) { flush(true); return 0; }

        time_t lastMinute = 0;
        while (!g_stop) {
            time_t now = time(nullptr);
            // package stopped, upgraded or removed (the grace period covers DSM creating its
            // "enabled" flag only after the start script has returned)
            if (now % 5 == 0 && now - startedAt_ > 120 && !packageActive()) break;
            processRequests();
            if (reloadSettings(false)) scan("settings");
            if (now >= nextScan_) scan("timer");
            if (now / 60 != lastMinute) {
                lastMinute = now / 60;
                everyMinute(now);
            }
            sleep(1);
        }
        flush(true);
        unlink((p_.run + "/daemon.pid").c_str());
        return 0;
    }

private:
    // ---- settings ------------------------------------------------------------
    bool reloadSettings(bool force) {
        struct stat st;
        std::string f = p_.var + "/settings.json";
        time_t m = lstat(f.c_str(), &st) == 0 ? st.st_mtime : 0;
        long sz = m ? (long)st.st_size : 0;
        if (!force && m == settingsMtime_ && sz == settingsSize_) return false;
        settingsMtime_ = m;
        settingsSize_ = sz;
        Json j = m ? readJsonFile(f) : Json();
        settings_ = j.isObject() ? sanitizeSettings(j) : defaultSettings();
        return !force;
    }

    int intervalSeconds() const { return (int)settings_.get("monitoring").get("intervalMinutes").i(10) * 60; }

    // ---- scan ------------------------------------------------------------------
    void scan(const char* why) {
        time_t now = time(nullptr);
        auto disks = p_.fixtures.empty() ? enumerateLinuxDisks() : loadFixtureDir(p_.fixtures);
        Engine engine;
        Json drives = engine.scan(disks, EvalSettings::fromJson(settings_));
        {
            // one line per drive in the debug log, but only when something changed
            std::string sum = std::to_string(disks.size()) + " device(s):";
            for (const Json& d : drives.elems())
                sum += " [" + d.get("dev").str() + " " + d.get("bus").str() + " \"" + d.get("model").str() + "\" status=" + d.get("status").str() +
                       " smart=" + (d.get("smart").b() ? "1" : "0") + (d.get("asleep").b() ? " asleep" : "") +
                       " attrs=" + std::to_string(d.get("attributes").elems().size()) +
                       (d.get("error").str().empty() ? "" : " error=" + d.get("error").str()) + "]";
            for (auto& io : disks) if (!io->lastError.empty()) sum += " {" + io->meta.name + ": " + io->lastError + "}";
            if (sum != lastScanLog_) { lastScanLog_ = sum; logLine("daemon", std::string("scan (") + why + ") " + sum); }
        }

        Json merged = Json::array();
        bool anyHddAsleep = false, arrayBusy = false;
        std::string scanError;
        for (const Json& d0 : drives.elems()) {
            Json d = d0;
            const std::string role = d.get("role").str();
            if (role == "resync" || role == "recovery" || role == "check" || role == "reshape") arrayBusy = true;
            if (d.get("asleep").b()) {
                anyHddAsleep = true;
                // Show what was known before the drive went to sleep.
                for (auto& kv : known_.items()) {
                    const Json& last = kv.second.get("last");
                    if (last.get("dev").str() == d.get("dev").str()) {
                        d = last;
                        d["asleep"] = true;
                        break;
                    }
                }
            } else if (d.has("error")) {
                scanError = d.get("error").str();
            } else {
                evaluate(d, now);
            }
            merged.push(d);
        }
        arrayBusy_ = arrayBusy;
        anyHddAsleep_ = anyHddAsleep;

        Json state = Json::object();
        state["version"] = CDI_PACKAGE_VERSION;
        state["engine"] = CDI_UPSTREAM_VERSION;
        state["scannedAt"] = (long long)now;
        state["scannedAtText"] = isoLocal(now);
        state["reason"] = why;
        state["seq"] = ++seq_;
        state["privileged"] = rawAccess_ || !p_.fixtures.empty();
        state["runAsUid"] = (long long)geteuid();
        state["demo"] = !p_.fixtures.empty();
        state["arrayBusy"] = arrayBusy;
        state["intervalMinutes"] = intervalSeconds() / 60;
        Json dm = Json::object();
        dm["pid"] = (long)getpid();
        dm["startedAt"] = (long long)startedAt_;
        state["daemon"] = dm;
        if (!scanError.empty()) state["scanError"] = scanError;
        state["drives"] = merged;
        Json recent = Json::array();
        size_t n = events_.size();
        for (size_t i = n > 100 ? n - 100 : 0; i < n; i++) recent.push(events_.at(i));
        state["events"] = recent;
        writeFileAtomic(p_.run + "/state.json", state.dump());
        nextScan_ = now + intervalSeconds();
        flush(false);
    }

    void addEvent(const Json& d, time_t now, const char* level, int code, const std::vector<std::string>& args) {
        Json e = Json::object();
        e["t"] = (long long)now;
        e["id"] = d.get("id").str();
        e["location"] = d.get("location").str();
        e["model"] = d.get("model").str();
        e["level"] = level;
        e["code"] = code;
        Json a = Json::array();
        for (auto& s : args) a.push(s);
        e["args"] = a;
        events_.push(e);
        eventsDirty_ = true;
    }

    // DSM desktop notification. The text lives in ui/texts/<lang>/strings, key notify:<key>.
    void notify(const std::string& key, const std::vector<std::string>& args) {
        if (!p_.fixtures.empty() && !getenv("CDI_NOTIFY_CMD")) return;
        const char* custom = getenv("CDI_NOTIFY_CMD");
        std::vector<std::string> argv;
        if (custom) {
            argv = {custom, key};
        } else {
            if (access("/usr/syno/bin/synodsmnotify", X_OK) != 0) return;
            argv = {"/usr/syno/bin/synodsmnotify", "-c", "SYNO.SDS.App.CrystalDiskInfo.Instance", "@administrators",
                    "crystaldiskinfo:notify:title", "crystaldiskinfo:notify:" + key};
        }
        for (auto& a : args) argv.push_back(a);
        pid_t pid = fork();
        if (pid == 0) {
            std::vector<char*> c;
            for (auto& a : argv) c.push_back(const_cast<char*>(a.c_str()));
            c.push_back(nullptr);
            int devnull = open("/dev/null", O_RDWR);
            if (devnull >= 0) { dup2(devnull, 0); dup2(devnull, 1); dup2(devnull, 2); }
            execv(c[0], c.data());
            _exit(127);
        }
        if (pid > 0) {
            int st = 0;
            waitpid(pid, &st, 0);
            std::string a;
            for (auto& x : args) a += " | " + x;
            logLine("daemon", "notification " + key + a + " -> exit " + std::to_string(WIFEXITED(st) ? WEXITSTATUS(st) : -1));
        }
    }

    static std::string label(const Json& d) { return d.get("location").str() + " (" + d.get("model").str() + ")"; }

    // Alert rules: CDiskInfoDlg::AlarmHealthStatus (upstream event IDs 601-607, 701-707).
    void evaluate(Json& d, time_t now) {
        const std::string id = d.get("id").str();
        const Json prev = known_.get(id);
        const bool first = !prev.isObject();
        const Json& al = settings_.get("alerts");
        const std::string name = label(d);

        std::string st = d.get("status").str(), pst = prev.get("status").str("unknown");
        int cur = statusRank(st), pre = statusRank(pst);
        if (cur != 0 && cur > pre && st != "good") {
            addEvent(d, now, "warning", 601, {pst, st});
            if ((st == "caution" && al.get("caution").b(true)) || (st == "bad" && al.get("bad").b(true)))
                notify(st == "bad" ? "status_bad" : "status_caution", {name, reasonText(d)});
        } else if (cur != 0 && cur < pre) {
            addEvent(d, now, "info", 701, {pst, st});
        }

        if (!first) {
            long long life = d.get("life").isNumber() ? d.get("life").i() : -1;
            long long plife = prev.get("life").isNumber() ? prev.get("life").i() : -1;
            if (life >= 0 && plife >= 0 && life != plife) {
                addEvent(d, now, life < plife ? "warning" : "info", life < plife ? 607 : 707, {std::to_string(plife), std::to_string(life)});
                if (life < plife && al.get("degradation").b(true) && (life <= 10 || life % 10 == 0))
                    notify("life", {name, std::to_string(plife), std::to_string(life)});
            }
            static const struct { const char* id; int code; } watched[] = {{"05", 602}, {"C4", 603}, {"C5", 604}, {"C6", 605}};
            for (auto& w : watched) {
                const Json& v = d.get("watch").get(w.id);
                const Json& pv = prev.get("watch").get(w.id);
                if (!v.isNumber() || !pv.isNumber() || v.i() == pv.i()) continue;
                bool worse = v.i() > pv.i();
                addEvent(d, now, worse ? "warning" : "info", worse ? w.code : w.code + 100, {w.id, std::to_string(pv.i()), std::to_string(v.i())});
                if (worse && al.get("degradation").b(true)) notify("attribute", {name, w.id, std::to_string(pv.i()), std::to_string(v.i())});
            }
        }

        bool hot = d.get("temperature").isNumber() && d.get("alarmTemperature").i() > 0 &&
                   d.get("temperature").i() >= d.get("alarmTemperature").i();
        if (hot && !prev.get("hot").b()) {
            addEvent(d, now, "warning", 606, {std::to_string(d.get("temperature").i()), std::to_string(d.get("alarmTemperature").i())});
            if (al.get("temperature").b(true)) notify("temperature", {name, std::to_string(d.get("temperature").i()), std::to_string(d.get("alarmTemperature").i())});
        }

        // self-test completion
        const Json& t = d.get("selfTest");
        bool running = t.get("running").b();
        if (prev.get("testRunning").b() && !running && t.get("log").size() > 0) {
            const Json& r = t.get("log").at(0);
            std::string res = r.get("result").str();
            addEvent(d, now, res == "passed" ? "info" : "warning", 800, {r.get("type").str(), res});
            if (res == "failed" || res == "fatal") notify("selftest_failed", {name, r.get("type").str()});
        }

        Json k = Json::object();
        k["status"] = st;
        k["life"] = d.get("life");
        k["watch"] = d.get("watch");
        k["hot"] = hot;
        k["testRunning"] = running;
        k["seen"] = (long long)now;
        k["last"] = d;
        // known.json only needs rewriting when something an alert depends on changed
        if (first || prev.get("status").str() != st || prev.get("life").dump() != d.get("life").dump() ||
            prev.get("watch").dump() != d.get("watch").dump() || prev.get("hot").b() != hot || prev.get("testRunning").b() != running)
            knownDirty_ = true;
        known_[id] = k;

        // history row: t,temp,status,life,05,C4,C5,C6,poh
        auto num = [](const Json& v) { return v.isNumber() ? std::to_string(v.i()) : std::string(); };
        std::string row = std::to_string((long long)now) + "," + num(d.get("temperature")) + "," + std::to_string(cur) + "," + num(d.get("life")) +
                          "," + num(d.get("watch").get("05")) + "," + num(d.get("watch").get("C4")) + "," + num(d.get("watch").get("C5")) + "," +
                          num(d.get("watch").get("C6")) + "," + num(d.get("powerOnHours")) + "\n";
        pending_[id] += row;
    }

    static std::string reasonText(const Json& d) {
        std::string s;
        for (const Json& t : d.get("triggers").elems()) {
            if (!s.empty()) s += ", ";
            s += t.get("id").str() + "=" + std::to_string(t.get("rawNum").i());
        }
        if (s.empty() && d.get("life").isNumber()) s = "life " + std::to_string(d.get("life").i()) + " %";
        return s;
    }

    // Persistent writes. Skipped while a hard disk sleeps so that monitoring an
    // idle NAS does not spin the volume up; rows wait in memory meanwhile.
    void flush(bool force) {
        if (anyHddAsleep_ && !force) {
            size_t buffered = 0;
            for (auto& kv : pending_) buffered += kv.second.size();
            if (buffered < 256 * 1024) return;
        }
        for (auto& kv : pending_) {
            if (kv.second.empty()) continue;
            std::string f = p_.var + "/history/" + kv.first + ".csv";
            int fd = open(f.c_str(), O_WRONLY | O_CREAT | O_APPEND | O_NOFOLLOW | O_CLOEXEC, 0644);
            if (fd < 0) continue;
            if (write(fd, kv.second.data(), kv.second.size()) < 0) { /* disk full: drop */ }
            if (geteuid() == 0 && ownerUid_) { if (fchown(fd, ownerUid_, ownerGid_) != 0) {} }
            close(fd);
            kv.second.clear();
        }
        if (knownDirty_) { writeOwned(p_.var + "/known.json", known_.dump()); knownDirty_ = false; }
        if (eventsDirty_) {
            if (events_.size() > 500) {
                Json keep = Json::array();
                for (size_t i = events_.size() - 400; i < events_.size(); i++) keep.push(events_.at(i));
                events_ = keep;
            }
            writeOwned(p_.var + "/events.json", events_.dump());
            eventsDirty_ = false;
        }
    }

    void writeOwned(const std::string& f, const std::string& content) {
        if (writeFileAtomic(f, content) && geteuid() == 0 && ownerUid_) { if (lchown(f.c_str(), ownerUid_, ownerGid_) != 0) {} }
    }

    // ---- periodic work ---------------------------------------------------------
    void everyMinute(time_t now) {
        struct tm tm;
        localtime_r(&now, &tm);
        char hourKey[16];
        strftime(hourKey, sizeof hourKey, "%Y%m%d%H", &tm);

        for (const char* kind : {"short", "extended"}) {
            const Json& s = settings_.get("schedule").get(kind);
            if (!s.get("enabled").b()) continue;
            std::string f = s.get("frequency").str();
            bool due = tm.tm_hour == s.get("hour").i() &&
                       (f == "daily" || (f == "weekly" && tm.tm_wday == s.get("weekday").i()) || (f == "monthly" && tm.tm_mday == s.get("day").i()));
            std::string& fired = kind[0] == 's' ? firedShort_ : firedExtended_;
            if (due && fired != hourKey) {
                fired = hourKey;
                (kind[0] == 's' ? postponedShort_ : postponedExtended_) = now + 24 * 3600;  // give up after a day
                (kind[0] == 's' ? wantShort_ : wantExtended_) = true;
            }
            bool& want = kind[0] == 's' ? wantShort_ : wantExtended_;
            time_t limit = kind[0] == 's' ? postponedShort_ : postponedExtended_;
            if (want) {
                if (now > limit) { want = false; continue; }
                if (settings_.get("monitoring").get("postponeDuringRaid").b(true) && arrayBusyNow()) continue;
                want = false;
                std::string err;
                startSelfTest("all", kind, err, true);
            }
        }

        // weekly summary: Monday 08:00
        if (settings_.get("alerts").get("weeklySummary").b() && tm.tm_wday == 1 && tm.tm_hour == 8 && firedSummary_ != hourKey) {
            firedSummary_ = hourKey;
            int c[4] = {0, 0, 0, 0};
            for (auto& kv : known_.items()) c[statusRank(kv.second.get("status").str())]++;
            notify("summary", {std::to_string(c[1]), std::to_string(c[2]), std::to_string(c[3]), std::to_string(c[0])});
        }

        // history retention, once a day at 04:xx
        if (tm.tm_hour == 4 && firedPrune_ != hourKey && !anyHddAsleep_) {
            firedPrune_ = hourKey;
            prune(now);
        }

        // old request/response files
        cleanDir(p_.run + "/responses", now, 300);
        cleanDir(p_.run + "/requests", now, 300);
    }

    bool arrayBusyNow() {
        std::string text = readTextFile("/proc/mdstat");
        for (const char* w : {"resync =", "recovery =", "check =", "reshape ="})
            if (text.find(w) != std::string::npos) return true;
        return p_.fixtures.empty() ? false : arrayBusy_;
    }

    void prune(time_t now) {
        long long keep = settings_.get("monitoring").get("historyDays").i(365) * 86400LL;
        std::string dir = p_.var + "/history";
        DIR* dp = opendir(dir.c_str());
        if (!dp) return;
        std::vector<std::string> files;
        while (dirent* e = readdir(dp)) {
            std::string n = e->d_name;
            if (n.size() > 4 && n.substr(n.size() - 4) == ".csv") files.push_back(n);
        }
        closedir(dp);
        for (auto& n : files) {
            std::string text;
            if (!readSmallFile(dir + "/" + n, text, 64 * 1024 * 1024)) continue;
            std::string out;
            size_t pos = 0;
            bool dropped = false;
            while (pos < text.size()) {
                size_t nl = text.find('\n', pos);
                if (nl == std::string::npos) nl = text.size() - 1;
                long long t = atoll(text.c_str() + pos);
                if ((long long)now - t <= keep) { out.append(text, pos, std::string::npos); break; }
                dropped = true;
                pos = nl + 1;
            }
            if (dropped) writeOwned(dir + "/" + n, out);
        }
    }

    void cleanDir(const std::string& dir, time_t now, int maxAge) {
        DIR* dp = opendir(dir.c_str());
        if (!dp) return;
        while (dirent* e = readdir(dp)) {
            if (e->d_name[0] == '.') continue;
            std::string f = dir + "/" + e->d_name;
            struct stat st;
            if (lstat(f.c_str(), &st) == 0 && now - st.st_mtime > maxAge) unlink(f.c_str());
        }
        closedir(dp);
    }

    // ---- requests from the web API ---------------------------------------------
    bool startSelfTest(const std::string& target, const std::string& kind, std::string& err, bool scheduled) {
        if (kind != "short" && kind != "extended" && kind != "abort") { err = "bad kind"; return false; }
        auto disks = p_.fixtures.empty() ? enumerateLinuxDisks() : loadFixtureDir(p_.fixtures);
        int started = 0;
        time_t now = time(nullptr);
        for (auto& io : disks) {
            const Json* match = nullptr;
            for (auto& kv : known_.items())
                if (kv.second.get("last").get("dev").str() == io->meta.name) match = &kv.second.get("last");
            if (!match) continue;
            if (target != "all" && match->get("id").str() != target) continue;
            if (!match->get("selfTest").get("supported").b()) { if (target != "all") err = "self-test not supported"; continue; }
            if (io->meta.bus == "usb" && target == "all") continue;
            std::string e;
            if (io->selfTest(kind, e)) {
                started++;
                Json d = *match;
                addEvent(d, now, "info", kind == "abort" ? 802 : 801, {kind, scheduled ? "scheduled" : "manual"});
            } else {
                err = e;
            }
        }
        if (!started && err.empty()) err = "no matching drive";
        return started > 0;
    }

    void processRequests() {
        std::string dir = p_.run + "/requests";
        DIR* dp = opendir(dir.c_str());
        if (!dp) return;
        std::vector<std::string> names;
        while (dirent* e = readdir(dp)) {
            std::string n = e->d_name;
            if (n.size() > 4 && n.size() <= 44 && n.substr(n.size() - 4) == ".req") names.push_back(n);
        }
        closedir(dp);
        std::sort(names.begin(), names.end());
        for (auto& n : names) {
            std::string id = n.substr(0, n.size() - 4);
            bool clean = !id.empty() && std::all_of(id.begin(), id.end(), [](char c) { return isalnum((unsigned char)c); });
            std::string text;
            bool readOk = clean && readSmallFile(dir + "/" + n, text, 4096);
            unlink((dir + "/" + n).c_str());
            if (!readOk) continue;
            bool ok = false;
            Json req = Json::parse(text, &ok);
            Json res = Json::object();
            std::string cmd = ok ? req.get("cmd").str() : "";
            if (cmd == "scan" || cmd == "reload") {
                reloadSettings(true);
                scan(cmd.c_str());
                res["ok"] = true;
            } else if (cmd == "selftest") {
                std::string err;
                bool started = startSelfTest(req.get("id").str(), req.get("kind").str(), err, false);
                if (started) { sleep(1); scan("selftest"); }
                res["ok"] = started;
                if (!started) res["error"] = err;
            } else {
                res["ok"] = false;
                res["error"] = "unknown command";
            }
            res["seq"] = seq_;
            writeFileAtomic(p_.run + "/responses/" + id + ".res", res.dump());
        }
    }

    Paths p_;
    Json settings_, known_, events_;
    std::map<std::string, std::string> pending_;
    time_t settingsMtime_ = -1, nextScan_ = 0, startedAt_ = 0;
    long settingsSize_ = -1;
    long long seq_ = 0;
    bool knownDirty_ = false, eventsDirty_ = false, anyHddAsleep_ = false, arrayBusy_ = false;
    bool wantShort_ = false, wantExtended_ = false;
    time_t postponedShort_ = 0, postponedExtended_ = 0;
    std::string firedShort_, firedExtended_, firedSummary_, firedPrune_;
    bool rawAccess_ = false;
    int lockFd_ = -1;
    std::string lastScanLog_;
    uid_t ownerUid_ = 0;
    gid_t ownerGid_ = 0;
};

}  // namespace

// True while the package is started in Package Center and this binary is still the installed one.
bool packageActive() {
    const char* flag = getenv("CDI_ENABLED_FLAG");
    if (flag && *flag && access(flag, F_OK) != 0) return false;
    char buf[4096];
    ssize_t n = readlink("/proc/self/exe", buf, sizeof buf - 1);
    if (n > 0) {
        buf[n] = 0;
        if (strstr(buf, " (deleted)")) return false;
    }
    return true;
}

// Version 0.1 started the monitoring from a root supervisor ("cdi service"): from the
// application with the administrator's password, or from a Task Scheduler boot-up task.
// The monitoring is now the systemd unit DSM installs with the package, so this command
// only remains for what 0.1 left behind:
//   - its running supervisor re-executes "cdi service <pkgDir>" after the upgrade;
//   - a boot-up task still runs "cdi service" at every start of the NAS.
// Both are handed over to the systemd unit. A boot-up task is reported in the application,
// which asks the administrator to delete it (a package cannot delete Task Scheduler tasks).
static const char* kUnit = "pkg-crystaldiskinfo-monitor.service";

static int runAndWait(const std::vector<std::string>& argv) {
    pid_t pid = fork();
    if (pid < 0) return -1;
    if (pid == 0) {
        int devnull = open("/dev/null", O_RDWR);
        if (devnull >= 0) { dup2(devnull, 0); dup2(devnull, 1); dup2(devnull, 2); if (devnull > 2) close(devnull); }
        std::vector<char*> c;
        for (auto& a : argv) c.push_back(const_cast<char*>(a.c_str()));
        c.push_back(nullptr);
        execv(c[0], c.data());
        _exit(127);
    }
    int st = 0;
    while (waitpid(pid, &st, 0) < 0 && errno == EINTR) {}
    return WIFEXITED(st) ? WEXITSTATUS(st) : 128 + WTERMSIG(st);
}

int runService(const std::string& pkgDir, bool bootTask) {
    const std::string bin = pkgDir + "/target/bin/cdi", var = pkgDir + "/var";
    setLogFile(var + "/cdi.log");
    logLine("service", std::string(bootTask ? "run by a Task Scheduler boot-up task" : "run by the supervisor of version 0.1") +
                           ", handing over to " + kUnit);
    if (geteuid() != 0) {
        fprintf(stderr, "cdi service: no longer needed. The monitoring service is %s, started with the package.\n", kUnit);
        return 1;
    }
    if (bootTask) {
        const std::string marker = var + "/legacy-boot-task";
        struct stat st;
        if (writeFileAtomic(marker, std::to_string((long long)time(nullptr)) + "\n", 0644) && stat(var.c_str(), &st) == 0)
            if (lchown(marker.c_str(), st.st_uid, st.st_gid) != 0) {}
    }
    for (const char* sc : {"/bin/systemctl", "/usr/bin/systemctl"}) {
        if (access(sc, X_OK) != 0) continue;
        int rc = runAndWait({sc, "start", kUnit});
        if (rc == 0) {
            logLine("service", std::string("started ") + kUnit);
            printf("CrystalDiskInfo monitoring runs as %s; this command is no longer needed.\n", kUnit);
            return 0;
        }
        logLine("service", std::string("systemctl start ") + kUnit + " failed, exit " + std::to_string(rc));
        break;
    }
    // No usable unit (it should come with the package): run the daemon directly, stopped
    // with the package like in version 0.1. Its lock prevents a second daemon.
    if (access(bin.c_str(), X_OK) != 0) return 1;
    pid_t pid = fork();
    if (pid < 0) return 1;
    if (pid == 0) {
        setsid();
        int devnull = open("/dev/null", O_RDWR);
        if (devnull >= 0) { dup2(devnull, 0); dup2(devnull, 1); dup2(devnull, 2); if (devnull > 2) close(devnull); }
        if (chdir("/") != 0) {}
        setenv("CDI_ENABLED_FLAG", (pkgDir + "/enabled").c_str(), 1);
        execl(bin.c_str(), bin.c_str(), "daemon", "--var", var.c_str(), (char*)nullptr);
        _exit(127);
    }
    logLine("service", "started the daemon directly, pid " + std::to_string((long)pid));
    printf("CrystalDiskInfo monitoring started.\n");
    return 0;
}

int runDaemon(const std::string& varDir, const std::string& fixtures, bool once) {
    Paths p;
    p.var = varDir;
    p.fixtures = fixtures;
    const char* run = getenv("CDI_RUN");
    p.run = run && *run ? run : "/run/crystaldiskinfo";
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = onSignal;
    sigaction(SIGTERM, &sa, nullptr);
    sigaction(SIGINT, &sa, nullptr);
    signal(SIGPIPE, SIG_IGN);
    umask(022);
    if (fixtures.empty() || getenv("CDI_LOG")) setLogFile(varDir + "/cdi.log");
    Daemon d(p);
    int rc = d.run(once);
    logLine("daemon", "stopped, exit " + std::to_string(rc));
    return rc;
}

}  // namespace cdi
