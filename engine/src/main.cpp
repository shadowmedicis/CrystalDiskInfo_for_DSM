// cdi — CrystalDiskInfo engine for Synology DSM.
//   cdi scan    [--fixtures DIR] [--settings FILE] [--pretty]   JSON description of every drive
//   cdi dump    [DEVICE...]                                      raw pages, for bug reports and tests
//   cdi daemon  --var DIR                                        monitoring service (systemd unit
//                                                                pkg-crystaldiskinfo-monitor.service)
//   cdi service                                                  kept for version 0.1 leftovers
//   cdi cgi                                                      web API (called by DSM's web server)
//   cdi version
#include "app.h"
#include "upstream_version.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>

using namespace cdi;

static int usage() {
    fprintf(stderr,
            "CrystalDiskInfo for DSM %s (engine: CrystalDiskInfo %s)\n"
            "usage: cdi scan [--fixtures DIR] [--settings FILE] [--pretty]\n"
            "       cdi dump [DEVICE...]\n"
            "       cdi selftest DEVICE short|extended|abort\n"
            "       cdi daemon --var DIR [--fixtures DIR] [--once]\n"
            "       cdi service                      (version 0.1, no longer needed)\n"
            "       cdi cgi\n"
            "       cdi version\n",
            CDI_PACKAGE_VERSION, CDI_UPSTREAM_VERSION);
    return 2;
}

int main(int argc, char** argv) {
    // DSM runs api.cgi (a link to this binary) with CGI variables set.
    std::string self = argv[0] ? argv[0] : "";
    bool asCgi = self.size() >= 4 && self.compare(self.size() - 4, 4, ".cgi") == 0;
    if (asCgi) return runCgi();
    if (argc < 2) return usage();

    std::string cmd = argv[1];
    std::string fixtures, settingsFile, var;
    bool pretty = false, once = false;
    std::vector<std::string> rest;
    for (int i = 2; i < argc; i++) {
        std::string a = argv[i];
        if (a == "--fixtures" && i + 1 < argc) fixtures = argv[++i];
        else if (a == "--settings" && i + 1 < argc) settingsFile = argv[++i];
        else if (a == "--var" && i + 1 < argc) var = argv[++i];
        else if (a == "--pretty") pretty = true;
        else if (a == "--once") once = true;
        else rest.push_back(a);
    }

    if (cmd == "version") {
        printf("%s (CrystalDiskInfo %s)\n", CDI_PACKAGE_VERSION, CDI_UPSTREAM_VERSION);
        return 0;
    }
    if (cmd == "cgi") return runCgi();
    // without argument: a 0.1 boot-up task; with the package folder: the 0.1 supervisor after an upgrade
    if (cmd == "service") return runService(rest.empty() ? "/var/packages/crystaldiskinfo" : rest[0], rest.empty());
    if (cmd == "daemon") {
        if (var.empty()) return usage();
        return runDaemon(var, fixtures, once);
    }
    if (cmd == "scan") {
        Json settings = settingsFile.empty() ? defaultSettings() : loadSettings(settingsFile);
        auto disks = fixtures.empty() ? enumerateLinuxDisks() : loadFixtureDir(fixtures);
        Engine engine;
        Json out = Json::object();
        out["engine"] = CDI_UPSTREAM_VERSION;
        out["drives"] = engine.scan(disks, EvalSettings::fromJson(settings));
        printf("%s\n", out.dump(pretty ? 2 : -1).c_str());
        return 0;
    }
    if (cmd == "dump") {
        std::vector<DiskIoPtr> disks;
        if (rest.empty()) disks = enumerateLinuxDisks();
        else for (auto& r : rest) if (auto d = openLinuxDisk(r)) disks.push_back(d);
        if (disks.empty()) { fprintf(stderr, "no device found\n"); return 1; }
        for (auto& d : disks) printf("%s\n", dumpFixture(*d).c_str());
        return 0;
    }
    if (cmd == "selftest") {
        if (rest.size() != 2) return usage();
        auto d = openLinuxDisk(rest[0]);
        std::string err;
        if (!d || !d->selfTest(rest[1], err)) { fprintf(stderr, "self-test failed: %s\n", err.c_str()); return 1; }
        printf("ok\n");
        return 0;
    }
    return usage();
}
