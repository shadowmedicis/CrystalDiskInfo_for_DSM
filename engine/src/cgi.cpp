// Web API, executed by DSM's web server as the package user for
// /webman/3rdparty/crystaldiskinfo/api.cgi. It never touches a disk: it reads
// what the daemon published and leaves requests for it.
//
// The monitoring service itself is a systemd unit installed by DSM with the package
// (pkg-crystaldiskinfo-monitor.service); this API never starts or stops anything.
//
// Every call must come from a logged-in DSM administrator (checked with DSM's
// own authenticate.cgi, which also validates the SynoToken against CSRF).
#include "app.h"
#include "upstream_version.h"

#include <algorithm>
#include <cerrno>
#include <ctime>
#include <fcntl.h>
#include <fstream>
#include <sstream>
#include <cstring>
#include <csignal>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

namespace cdi {

namespace {

const char* kPkgVar = "/var/packages/crystaldiskinfo/var";
const char* kRun = "/run/crystaldiskinfo";

std::string envStr(const char* k) { const char* v = getenv(k); return v ? v : ""; }

std::string urlDecode(const std::string& s) {
    std::string o;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '+') o += ' ';
        else if (s[i] == '%' && i + 2 < s.size() && isxdigit((unsigned char)s[i + 1]) && isxdigit((unsigned char)s[i + 2])) {
            o += (char)strtol(s.substr(i + 1, 2).c_str(), nullptr, 16);
            i += 2;
        } else o += s[i];
    }
    return o;
}

std::map<std::string, std::string> parseQuery(const std::string& q) {
    std::map<std::string, std::string> m;
    size_t pos = 0;
    while (pos <= q.size()) {
        size_t amp = q.find('&', pos);
        if (amp == std::string::npos) amp = q.size();
        std::string kv = q.substr(pos, amp - pos);
        size_t eq = kv.find('=');
        if (!kv.empty()) m[urlDecode(kv.substr(0, eq))] = eq == std::string::npos ? "" : urlDecode(kv.substr(eq + 1));
        pos = amp + 1;
    }
    return m;
}

void reply(int status, const Json& body) {
    const char* text = status == 200 ? "OK" : status == 400 ? "Bad Request" : status == 401 ? "Unauthorized"
                     : status == 403 ? "Forbidden" : status == 404 ? "Not Found" : status == 405 ? "Method Not Allowed"
                     : status == 429 ? "Too Many Requests" : "Error";
    printf("Status: %d %s\r\nContent-Type: application/json; charset=utf-8\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\n\r\n%s\n",
           status, text, body.dump().c_str());
}

void fail(int status, const std::string& code, const std::string& detail = "") {
    Json j = Json::object();
    j["ok"] = false;
    j["error"] = code;
    if (!detail.empty()) j["detail"] = detail;
    reply(status, j);
}

// Runs DSM's authenticate.cgi with our CGI environment; it prints the user name.
std::string dsmUser() {
    // Documented location first (DSM Developer Guide, "Application Authentication").
    const char* auth = "/usr/syno/synoman/webman/modules/authenticate.cgi";
    if (access(auth, X_OK) != 0) auth = "/usr/syno/synoman/webman/authenticate.cgi";
    if (access(auth, X_OK) != 0) return "";
    int fds[2];
    if (pipe(fds) != 0) return "";
    pid_t pid = fork();
    if (pid < 0) { close(fds[0]); close(fds[1]); return ""; }
    if (pid == 0) {
        close(fds[0]);
        dup2(fds[1], 1);
        int devnull = open("/dev/null", O_RDWR);
        if (devnull >= 0) { dup2(devnull, 0); dup2(devnull, 2); }
        // authenticate.cgi looks for the token in the query string
        std::string token = envStr("HTTP_X_SYNO_TOKEN");
        std::string q = envStr("QUERY_STRING");
        if (!token.empty() && q.find("SynoToken=") == std::string::npos) {
            bool safe = std::all_of(token.begin(), token.end(), [](char c) { return isalnum((unsigned char)c) || c == '.' || c == '-' || c == '_'; });
            if (safe) setenv("QUERY_STRING", (q.empty() ? "" : q + "&").append("SynoToken=").append(token).c_str(), 1);
        }
        setenv("REQUEST_METHOD", "GET", 1);
        unsetenv("CONTENT_LENGTH");
        execl(auth, auth, (char*)nullptr);
        _exit(127);
    }
    close(fds[1]);
    std::string out;
    char buf[256];
    ssize_t n;
    while ((n = read(fds[0], buf, sizeof buf)) > 0 && out.size() < 1024) out.append(buf, (size_t)n);
    close(fds[0]);
    int st = 0;
    waitpid(pid, &st, 0);
    if (!WIFEXITED(st) || WEXITSTATUS(st) != 0) return "";
    while (!out.empty() && (out.back() == '\n' || out.back() == '\r' || out.back() == ' ')) out.pop_back();
    bool clean = !out.empty() && out.size() <= 256 && std::none_of(out.begin(), out.end(), [](char c) { return c == ':' || c == ',' || c == '\n' || c == '/'; });
    return clean ? out : "";
}

// Membership of DSM's "administrators" group, read from /etc/group (no NSS in a static binary).
bool isAdmin(const std::string& user) {
    std::ifstream f("/etc/group");
    std::string line;
    while (std::getline(f, line)) {
        if (line.compare(0, 15, "administrators:") != 0) continue;
        size_t p = line.rfind(':');
        std::stringstream ss(line.substr(p + 1));
        std::string m;
        while (std::getline(ss, m, ',')) if (m == user) return true;
    }
    return false;
}

std::string readBody() {
    long len = atol(envStr("CONTENT_LENGTH").c_str());
    if (len <= 0 || len > 65536) return "";
    std::string b((size_t)len, '\0');
    size_t got = 0;
    while (got < (size_t)len) {
        ssize_t n = read(0, &b[got], (size_t)len - got);
        if (n <= 0) break;
        got += (size_t)n;
    }
    b.resize(got);
    return b;
}

bool daemonAlive(const std::string& run) {
    long pid = atol(readTextFile(run + "/daemon.pid").c_str());
    if (pid <= 1) return false;
    return kill((pid_t)pid, 0) == 0 || errno == EPERM;
}

bool validId(const std::string& id) {
    return !id.empty() && id.size() <= 128 &&
           std::all_of(id.begin(), id.end(), [](char c) { return isalnum((unsigned char)c) || c == '-' || c == '_' || c == '.'; }) &&
           id.find("..") == std::string::npos;
}

// Leaves a request for the daemon and waits for its answer.
Json request(const std::string& run, const Json& req, int waitSeconds) {
    Json res = Json::object();
    if (!daemonAlive(run)) { res["ok"] = false; res["error"] = "service_not_running"; return res; }
    unsigned char rnd[8] = {0};
    int ur = open("/dev/urandom", O_RDONLY | O_CLOEXEC);
    if (ur >= 0) { if (read(ur, rnd, sizeof rnd) < 0) {} close(ur); }
    std::string id = toHex(rnd, sizeof rnd) + std::to_string((long)getpid());
    if (!writeFileAtomic(run + "/requests/" + id + ".req", req.dump(), 0644)) { res["ok"] = false; res["error"] = "cannot_queue"; return res; }
    std::string resFile = run + "/responses/" + id + ".res";
    for (int i = 0; i < waitSeconds * 5; i++) {
        usleep(200 * 1000);
        bool ok = false;
        std::string text = readTextFile(resFile, &ok);
        if (ok && !text.empty()) {
            bool parsed = false;
            Json j = Json::parse(text, &parsed);
            if (parsed) return j;
        }
    }
    res["ok"] = false;
    res["error"] = "timeout";
    return res;
}

Json historySeries(const std::string& var, const std::string& id, long long since, const std::string& what) {
    // t,temp,status,life,05,C4,C5,C6,poh
    int col = what == "temp" ? 1 : what == "status" ? 2 : what == "life" ? 3 : what == "05" ? 4 : what == "C4" ? 5
            : what == "C5" ? 6 : what == "C6" ? 7 : what == "poh" ? 8 : 1;
    std::vector<std::pair<long long, long long>> pts;
    std::ifstream f(var + "/history/" + id + ".csv");
    std::string line;
    while (std::getline(f, line)) {
        long long t = atoll(line.c_str());
        if (t < since) continue;
        size_t pos = 0;
        for (int c = 0; c < col && pos != std::string::npos; c++) { pos = line.find(',', pos); if (pos != std::string::npos) pos++; }
        if (pos == std::string::npos || pos >= line.size() || line[pos] == ',' ) continue;
        pts.emplace_back(t, atoll(line.c_str() + pos));
    }
    // At most ~600 points: keep min and max of each bucket so spikes stay visible.
    Json out = Json::array();
    const size_t maxPts = 600;
    if (pts.size() <= maxPts) {
        for (auto& p : pts) { Json a = Json::array(); a.push(p.first); a.push(p.second); out.push(a); }
        return out;
    }
    size_t bucket = (pts.size() + maxPts / 2 - 1) / (maxPts / 2);
    for (size_t i = 0; i < pts.size(); i += bucket) {
        size_t e = std::min(pts.size(), i + bucket), lo = i, hi = i;
        for (size_t k = i; k < e; k++) { if (pts[k].second < pts[lo].second) lo = k; if (pts[k].second > pts[hi].second) hi = k; }
        for (size_t k : {std::min(lo, hi), std::max(lo, hi)}) {
            Json a = Json::array(); a.push(pts[k].first); a.push(pts[k].second); out.push(a);
            if (lo == hi) break;
        }
    }
    return out;
}

// Name of the Unix user this CGI runs as (/etc/passwd; no NSS in this binary).
std::string currentUserName() {
    std::ifstream f("/etc/passwd");
    std::string line;
    const std::string uid = std::to_string((long)geteuid());
    while (std::getline(f, line)) {
        size_t a = line.find(':'), b = a == std::string::npos ? a : line.find(':', a + 1), c = b == std::string::npos ? b : line.find(':', b + 1);
        if (c == std::string::npos) continue;
        if (line.substr(b + 1, c - b - 1) == uid) return line.substr(0, a);
    }
    return "";
}

}  // namespace

int runCgi() {
    std::string var = kPkgVar, run = kRun, user;
#ifdef CDI_DEV
    // Development harness only (never compiled into the package).
    if (!envStr("CDI_VAR").empty()) var = envStr("CDI_VAR");
    if (!envStr("CDI_RUN").empty()) run = envStr("CDI_RUN");
    const bool devNoAuth = envStr("CDI_DEV_NOAUTH") == "1";
    if (devNoAuth) user = envStr("CDI_DEV_USER");
#else
    const bool devNoAuth = false;
#endif

    setLogFile(var + "/cdi.log");
    if (!devNoAuth) {
        user = dsmUser();
        if (user.empty()) { logLine("api", "refused: no DSM session (authenticate.cgi gave no user), query " + envStr("QUERY_STRING").substr(0, 80)); fail(401, "not_logged_in"); return 0; }
        if (!isAdmin(user)) { logLine("api", "refused: " + user + " is not an administrator"); fail(403, "admin_required"); return 0; }
    }

    const std::string method = envStr("REQUEST_METHOD");
    auto q = parseQuery(envStr("QUERY_STRING"));
    const std::string m = q["m"];
    const bool post = method == "POST";

    if (m == "state") {
        bool ok = false;
        std::string text = readTextFile(run + "/state.json", &ok);
        bool parsed = false;
        Json state = ok ? Json::parse(text, &parsed) : Json();
        Json out = Json::object();
        out["ok"] = true;
        out["version"] = CDI_PACKAGE_VERSION;
        out["engine"] = CDI_UPSTREAM_VERSION;
        out["serviceRunning"] = daemonAlive(run);
        // set by "cdi service" when an old Task Scheduler boot-up task still runs it
        out["legacyTask"] = access((var + "/legacy-boot-task").c_str(), F_OK) == 0;
        out["now"] = (long long)time(nullptr);
        out["settings"] = loadSettings(var + "/settings.json");
        out["state"] = parsed ? state : Json();
        reply(200, out);
        return 0;
    }
    if (m == "history") {
        if (!validId(q["id"])) { fail(400, "bad_id"); return 0; }
        long long days = atoll(q["days"].c_str());
        if (days <= 0 || days > 3650) days = 1;
        Json out = Json::object();
        out["ok"] = true;
        out["id"] = q["id"];
        out["series"] = q["series"].empty() ? "temp" : q["series"];
        out["points"] = historySeries(var, q["id"], (long long)time(nullptr) - days * 86400, out["series"].str());
        reply(200, out);
        return 0;
    }
    if (m == "log") {
        // Debug log for bug reports (also in <var>/cdi.log on the NAS).
        std::string text = readTextFile(var + "/cdi.log.1") + readTextFile(var + "/cdi.log");
        if (text.size() > 300 * 1024) text = text.substr(text.size() - 300 * 1024);
        Json out = Json::object();
        out["ok"] = true;
        out["apiUser"] = currentUserName() + " (uid " + std::to_string((long)geteuid()) + ")";
        out["serviceRunning"] = daemonAlive(run);
        out["log"] = text;
        reply(200, out);
        return 0;
    }
    if (m == "events") {
        bool ok = false, parsed = false;
        std::string text = readTextFile(var + "/events.json", &ok);
        Json ev = ok ? Json::parse(text, &parsed) : Json();
        Json out = Json::object();
        out["ok"] = true;
        out["events"] = parsed && ev.isArray() ? ev : Json::array();
        reply(200, out);
        return 0;
    }

    // Everything below changes something.
    if (!post) { fail(405, "post_required"); return 0; }
    Json body;
    {
        std::string raw = readBody();
        bool parsed = false;
        body = raw.empty() ? Json::object() : Json::parse(raw, &parsed);
        if (!raw.empty() && !parsed) { fail(400, "bad_json"); return 0; }
    }

    if (m == "clientlog") {
        // errors caught by the application in the browser
        logLine("ui", body.get("message").str().substr(0, 2000));
        Json out = Json::object();
        out["ok"] = true;
        reply(200, out);
        return 0;
    }
    logLine("api", "call " + m + " by " + (user.empty() ? "?" : user) + ", api runs as " + currentUserName());
    if (m == "legacytask") {
        // The administrator has deleted (or chosen to keep) the old boot-up task: stop reminding.
        unlink((var + "/legacy-boot-task").c_str());
        Json out = Json::object();
        out["ok"] = true;
        reply(200, out);
        return 0;
    }
    if (m == "settings") {
        Json clean = sanitizeSettings(body);
        if (!writeFileAtomic(var + "/settings.json", clean.dump(2) + "\n", 0644)) { fail(500, "cannot_save"); return 0; }
        Json req = Json::object();
        req["cmd"] = "reload";
        Json res = request(run, req, 25);
        Json out = Json::object();
        out["ok"] = true;
        out["settings"] = clean;
        out["applied"] = res.get("ok").b();
        reply(200, out);
        return 0;
    }
    if (m == "refresh") {
        Json req = Json::object();
        req["cmd"] = "scan";
        reply(200, request(run, req, 40));
        return 0;
    }
    if (m == "selftest") {
        std::string id = body.get("id").str(), kind = body.get("kind").str();
        if (id != "all" && !validId(id)) { fail(400, "bad_id"); return 0; }
        if (kind != "short" && kind != "extended" && kind != "abort") { fail(400, "bad_kind"); return 0; }
        Json req = Json::object();
        req["cmd"] = "selftest";
        req["id"] = id;
        req["kind"] = kind;
        reply(200, request(run, req, 40));
        return 0;
    }
    fail(404, "unknown_method");
    return 0;
}

}  // namespace cdi
