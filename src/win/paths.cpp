#include "paths.h"

#include <windows.h>

namespace paths {

namespace {

// The folder of the module this code is in: the loader's (libfpv-VC.asi) or
// the core's (libfpv-VC.core.dll, loaded from a copy in the same folder).
std::string module_dir() {
    HMODULE self = nullptr;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCSTR>(&module_dir), &self);
    char path[MAX_PATH];
    DWORD n = GetModuleFileNameA(self, path, MAX_PATH);
    std::string dir(path, n);
    size_t slash = dir.find_last_of("\\/");
    return slash == std::string::npos ? std::string(".") : dir.substr(0, slash);
}

}  // namespace

std::string library_dir() {
    static std::string dir = module_dir();
    return dir;
}

std::string data_dir() { return library_dir(); }

std::string legacy_data_dir() { return library_dir() + "\\fpv-data"; }

}  // namespace paths
