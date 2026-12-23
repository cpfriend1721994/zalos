#pragma once

#include <QString>

namespace Zalos::Core::Platform::VulkanProbe {

enum class Issue { None = 0, LoaderMissing = 1, DriverMissing = 2, NoCapableGpu = 3, CheckFailed = 4, NotBuilt = 5 };

struct Result {
    bool ok{false};
    Issue issue{Issue::CheckFailed};
    QString detail;
};

Result probe(const QString& platform);
int runCli(const char* platform);
int exitCodeFor(Issue issue);
Issue issueFromExitCode(int code);
bool runSubprocess(const QString& platform, int timeoutMs);
QString cacheKey(const QString& platform);
int cachedVerdict(const QString& platform);
void storeVerdict(const QString& platform, bool ok);
void clearVerdict();
bool checkCached(const QString& platform, int timeoutMs);

}
