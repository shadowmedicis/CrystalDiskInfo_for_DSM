// Application layer: settings, monitoring daemon, web API.
#pragma once
#include "engine.h"

#ifndef CDI_PACKAGE_VERSION
#define CDI_PACKAGE_VERSION "1.0.0"
#endif

namespace cdi {

// settings.cpp
Json defaultSettings();
Json loadSettings(const std::string& file);          // defaults merged with the file
Json sanitizeSettings(const Json& candidate);        // keep known keys, clamp values
bool writeFileAtomic(const std::string& file, const std::string& content, int mode = 0644);
std::string readTextFile(const std::string& file, bool* ok = nullptr);
// Debug log, <var>/cdi.log (rotated to cdi.log.1 at 512 KB). Never receives passwords.
void setLogFile(const std::string& file);
void logLine(const char* who, const std::string& message);

// daemon.cpp
int runDaemon(const std::string& varDir, const std::string& fixtures, bool once);
int runService(const std::string& pkgDir, bool bootTask);   // 0.1 leftovers: hands over to the systemd unit
bool packageActive();

// cgi.cpp
int runCgi();

}  // namespace cdi
