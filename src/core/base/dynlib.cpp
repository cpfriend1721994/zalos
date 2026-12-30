#include "dynlib.h"

#include <QtGlobal>

#if defined(Q_OS_WIN)
#include <QString>
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace Zalos::Core::Base {

DynLib::~DynLib() {
    close();
}

DynLib::DynLib(DynLib&& other) noexcept
    : m_handle(other.m_handle) {
    other.m_handle = nullptr;
}

DynLib& DynLib::operator=(DynLib&& other) noexcept {
    if (this != &other) {
        close();
        m_handle = other.m_handle;
        other.m_handle = nullptr;
    }
    return *this;
}

bool DynLib::open(const char* name, bool lazy, bool global) {
    close();
    if (!name || !name[0]) return false;
#if defined(Q_OS_WIN)
    Q_UNUSED(lazy);
    Q_UNUSED(global);
    const QString wide = QString::fromUtf8(name);
    HMODULE mod = ::LoadLibraryW(reinterpret_cast<LPCWSTR>(wide.utf16()));
    if (!mod) return false;
    m_handle = static_cast<void*>(mod);
    return true;
#else
    int flags = (lazy ? RTLD_LAZY : RTLD_NOW) | (global ? RTLD_GLOBAL : RTLD_LOCAL);
    void* handle = ::dlopen(name, flags);
    if (!handle) return false;
    m_handle = handle;
    return true;
#endif
}

bool DynLib::openAny(std::initializer_list<const char*> names, bool lazy, bool global) {
    for (const char* name : names) {
        if (open(name, lazy, global)) return true;
    }
    return false;
}

void DynLib::close() {
    if (!m_handle) return;
#if defined(Q_OS_WIN)
    ::FreeLibrary(static_cast<HMODULE>(m_handle));
#else
    ::dlclose(m_handle);
#endif
    m_handle = nullptr;
}

void* DynLib::symbol(const char* name) const {
    if (!m_handle || !name || !name[0]) return nullptr;
#if defined(Q_OS_WIN)
    return reinterpret_cast<void*>(::GetProcAddress(static_cast<HMODULE>(m_handle), name));
#else
    return ::dlsym(m_handle, name);
#endif
}

}
