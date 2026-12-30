#pragma once

#include <initializer_list>

namespace Zalos::Core::Base {

class DynLib {
public:
    DynLib() = default;
    ~DynLib();

    DynLib(const DynLib&) = delete;
    DynLib& operator=(const DynLib&) = delete;
    DynLib(DynLib&& other) noexcept;
    DynLib& operator=(DynLib&& other) noexcept;

    bool open(const char* name, bool lazy = false, bool global = false);
    bool openAny(std::initializer_list<const char*> names, bool lazy = false, bool global = false);
    void close();

    bool isOpen() const { return m_handle != nullptr; }
    void* symbol(const char* name) const;

    template <typename Fn>
    bool bind(const char* name, Fn& out) const {
        out = reinterpret_cast<Fn>(symbol(name));
        return out != nullptr;
    }

private:
    void* m_handle{nullptr};
};

}
