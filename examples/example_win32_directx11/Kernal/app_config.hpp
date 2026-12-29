#pragma once

#include <cstdint>

namespace externaltest {

inline constexpr wchar_t kDefaultProcessName[] = L"HD-Player.exe";
inline constexpr wchar_t kDefaultModuleName[] = L"BstkVMM.dll";
inline constexpr char kDefaultGuestProcessFilter[] = "com.dts.freefiremax";
inline constexpr char kDefaultGuestLibraryFilter[] = "libil2cpp.so";
inline constexpr char kDefaultLicenseTimeUrl[] = "https://worldtimeapi.org/api/timezone/Etc/UTC.txt";

const wchar_t* GetDefaultProcessName();
const wchar_t* GetDefaultModuleName();
const char* GetDefaultGuestProcessFilter();
const char* GetDefaultGuestLibraryFilter();
inline constexpr std::int64_t kEmbeddedExpiryUtc = 1778763764;
const char* GetDefaultLicenseTimeUrl();

enum class DumpMode {
    FocusedLibrary = 1,
    FullMaps = 2,
    EspOverlay = 3,
};

}  // namespace externaltest
//
