#include "platform/os_runtime.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusReply>
#include <QFileInfo>
#include <QSocketNotifier>

#include <csignal>
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <fstream>
#include <iostream>
#include <link.h>
#include <string>
#include <string_view>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

namespace Zalos::Core::Platform::OsRuntime {

namespace {

int g_quitSignalFds[2] = {-1, -1};

void onQuitSignal(int) {
    const char byte = 1;
    [[maybe_unused]] const ssize_t written = ::write(g_quitSignalFds[0], &byte, 1);
}

bool insideReadOnlySegment(const dl_phdr_info& info, ElfW(Addr) start, ElfW(Addr) end) {
    for (int i = 0; i < info.dlpi_phnum; ++i) {
        const ElfW(Phdr)& segment = info.dlpi_phdr[i];
        if (segment.p_type != PT_LOAD || (segment.p_flags & PF_W)) continue;
        const ElfW(Addr) from = info.dlpi_addr + segment.p_vaddr;
        if (start >= from && end <= from + segment.p_filesz) return true;
    }
    return false;
}

int releaseRelocationsOf(dl_phdr_info* info, size_t, void* total) {
    ElfW(Addr) table = 0;
    ElfW(Xword) bytes = 0;
    for (int i = 0; i < info->dlpi_phnum; ++i) {
        if (info->dlpi_phdr[i].p_type != PT_DYNAMIC) continue;
        const auto* entry = reinterpret_cast<const ElfW(Dyn)*>(info->dlpi_addr + info->dlpi_phdr[i].p_vaddr);
        for (; entry->d_tag != DT_NULL; ++entry) {
            if (entry->d_tag == DT_RELA) table = entry->d_un.d_ptr;
            else if (entry->d_tag == DT_RELASZ) bytes = entry->d_un.d_val;
        }
    }
    if (table == 0 || bytes == 0) return 0;
    if (table < info->dlpi_addr) table += info->dlpi_addr;
    if (!insideReadOnlySegment(*info, table, table + bytes)) return 0;
    const ElfW(Addr) page = ElfW(Addr)(::sysconf(_SC_PAGESIZE));
    const ElfW(Addr) start = (table + page - 1) & ~(page - 1);
    const ElfW(Addr) end = (table + bytes) & ~(page - 1);
    if (end <= start) return 0;
    if (::madvise(reinterpret_cast<void*>(start), size_t(end - start), MADV_DONTNEED) == 0)
        *static_cast<quint64*>(total) += quint64(end - start);
    return 0;
}

}

void initProcessLimits() {
    constexpr int kPrSetMemoryMerge = 67;
    ::prctl(kPrSetMemoryMerge, 1, 0, 0, 0);
}

void configureUmask() {
    ::umask(077);
}

void installGracefulQuitOnTerm(QCoreApplication* app) {
    if (!app) return;
    installGracefulQuitOnTerm(app, [app]() { app->quit(); });
}

void installGracefulQuitOnTerm(QCoreApplication* app, const std::function<void()>& quitApp) {
    if (!app) return;
    if (::socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, g_quitSignalFds) != 0) return;
    auto* notifier = new QSocketNotifier(g_quitSignalFds[1], QSocketNotifier::Read, app);
    QObject::connect(notifier, &QSocketNotifier::activated, app, [notifier, quitApp]() {
        char byte = 0;
        [[maybe_unused]] const ssize_t got = ::read(g_quitSignalFds[1], &byte, 1);
        notifier->setEnabled(false);
        std::cerr << "[zalos] quit requested by SIGTERM" << std::endl;
        quitApp();
    });
    struct sigaction action {};
    action.sa_handler = onQuitSignal;
    sigemptyset(&action.sa_mask);
    action.sa_flags = SA_RESTART;
    ::sigaction(SIGTERM, &action, nullptr);
}

bool hasInputMethodService(const QString& key) {
    return sessionBusOwnedNames().contains(key);
}

void scanRunningInputMethods(bool& fcitxRunning, bool& ibusRunning) {
    DIR* dir = ::opendir("/proc");
    if (!dir) return;
    char path[64];
    char buf[64];
    while (const struct dirent* ent = ::readdir(dir)) {
        const char* name = ent->d_name;
        if (name[0] < '0' || name[0] > '9') continue;
        bool numeric = true;
        size_t len = 0;
        for (; name[len] != '\0'; ++len) {
            if (name[len] < '0' || name[len] > '9') {
                numeric = false;
                break;
            }
        }
        if (!numeric || len == 0 || len + 12 >= sizeof(path)) continue;
        std::memcpy(path, "/proc/", 6);
        std::memcpy(path + 6, name, len);
        std::memcpy(path + 6 + len, "/comm", 6);
        const int fd = ::open(path, O_RDONLY | O_CLOEXEC);
        if (fd < 0) continue;
        const ssize_t n = ::read(fd, buf, sizeof(buf) - 1);
        ::close(fd);
        if (n <= 0) continue;
        ssize_t end = n;
        while (end > 0 && (buf[end - 1] == '\n' || buf[end - 1] == '\r' || buf[end - 1] == ' ' || buf[end - 1] == '\t')) {
            --end;
        }
        const std::string_view comm(buf, static_cast<size_t>(end));
        if (comm == "fcitx5" || comm == "fcitx") fcitxRunning = true;
        else if (comm == "ibus-daemon") ibusRunning = true;
        if (fcitxRunning && ibusRunning) break;
    }
    ::closedir(dir);
}

QStringList sessionBusOwnedNames() {
    static const QStringList names = [] {
        QDBusConnection bus = QDBusConnection::sessionBus();
        if (!bus.isConnected()) return QStringList{};
        QDBusConnectionInterface* iface = bus.interface();
        if (!iface) return QStringList{};
        const QDBusReply<QStringList> reply = iface->registeredServiceNames();
        return reply.isValid() ? reply.value() : QStringList{};
    }();
    return names;
}

bool isAppImageRuntime() {
    return qEnvironmentVariableIsSet("APPIMAGE") && qEnvironmentVariableIsSet("APPDIR");
}

void detachFromTerminalIfNeeded() {}

void markColdAnonymousMappings() {
    constexpr int kMadvCold = 20;
    std::ifstream maps("/proc/self/maps");
    std::string line;
    while (std::getline(maps, line)) {
        const size_t sp1 = line.find(' ');
        if (sp1 == std::string::npos) continue;
        const size_t sp2 = line.find(' ', sp1 + 1);
        if (sp2 == std::string::npos) continue;
        if (sp2 - sp1 - 1 != 4 || line.compare(sp1 + 1, 4, "rw-p") != 0) continue;

        const size_t dash = line.find('-');
        if (dash == std::string::npos || dash >= sp1) continue;

        size_t pos = sp2 + 1;
        for (int field = 0; field < 3 && pos != std::string::npos; ++field) {
            while (pos < line.size() && line[pos] == ' ') ++pos;
            if (field == 2) break;
            pos = line.find(' ', pos);
        }
        if (pos == std::string::npos) continue;
        if (line[pos] != '0' || (pos + 1 < line.size() && line[pos + 1] != ' ')) continue;
        pos = line.find_first_not_of(' ', pos + 1);
        const std::string path = (pos != std::string::npos) ? line.substr(pos) : std::string();
        if (!path.empty() && path != "[heap]") continue;

        unsigned long start = 0;
        unsigned long end = 0;
        try {
            start = std::stoul(line.substr(0, dash), nullptr, 16);
            end = std::stoul(line.substr(dash + 1, sp1 - dash - 1), nullptr, 16);
        } catch (...) {
            continue;
        }
        if (end > start && end - start >= 65536UL) {
            ::madvise(reinterpret_cast<void*>(start), size_t(end - start), kMadvCold);
        }
    }
}

int discardWaylandBufferPages() {
    constexpr unsigned long kMinBufferBytes = 1024UL * 1024UL;
    std::ifstream maps("/proc/self/maps");
    std::string line;
    int discarded = 0;
    while (std::getline(maps, line)) {
        if (line.find(" rw-s ") == std::string::npos || line.find("/memfd:wayland-shm") == std::string::npos) continue;
        unsigned long start = 0;
        unsigned long end = 0;
        if (std::sscanf(line.c_str(), "%lx-%lx", &start, &end) != 2 || end < start + kMinBufferBytes) continue;
        if (::madvise(reinterpret_cast<void*>(start), size_t(end - start), MADV_REMOVE) == 0) ++discarded;
    }
    return discarded;
}

quint64 releaseRelocationPages() {
    quint64 total = 0;
    ::dl_iterate_phdr(releaseRelocationsOf, &total);
    return total;
}

quint64 currentUserId() {
    return quint64(::getuid());
}

bool verifyDirOwner(const QString& path, quint64 uid) {
    const QFileInfo rtInfo(path);
    return rtInfo.isDir() && !rtInfo.isSymLink() && quint64(rtInfo.ownerId()) == uid;
}

}
