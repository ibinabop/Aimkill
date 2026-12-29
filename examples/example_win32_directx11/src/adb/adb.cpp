#include "adb.hpp"
#include <windows.h>
#include <sstream>
#include <array>
#include <memory>
#include <thread>
#include <chrono>
#include <iostream>

#include "obfusheader.h"
#include "lazy_importer.h"

#pragma comment(lib, "Advapi32.lib")

#ifdef _WIN32
#define popen _popen
#define pclose _pclose
#endif

uint64_t adb_module::libil2cpp_base = 0;
std::string adb_module::active_device_ip = OBF("127.0.0.1:5555");

std::string adb_module::utils::get_short_path(const std::string& long_path)
{
    char short_path[MAX_PATH];
    if (LI_FN(GetShortPathNameA).cached()(long_path.c_str(), short_path, MAX_PATH) == 0) {
        return OBF("");
    }
    return std::string(short_path);
}

std::string adb_module::utils::get_bluestacks_path()
{
    HKEY hkey;
    if (LI_FN(RegOpenKeyExA).cached()(HKEY_LOCAL_MACHINE, OBF("SOFTWARE\\BlueStacks_nxt"), 0, KEY_READ, &hkey) != ERROR_SUCCESS) {
        return OBF("");
    }

    char path[512];
    DWORD len = sizeof(path);

    if (LI_FN(RegQueryValueExA).cached()(hkey, OBF("InstallDir"), nullptr, nullptr, reinterpret_cast<LPBYTE>(path), &len) != ERROR_SUCCESS) {
        LI_FN(RegCloseKey).cached()(hkey);
        return OBF("");
    }

    LI_FN(RegCloseKey).cached()(hkey);
    return std::string(path);
}

std::string adb_module::exec_cmd(const std::string& cmd)
{
    std::array<char, 128> buffer;
    std::string result;

    std::unique_ptr<FILE, decltype(&pclose)> pipe(popen(cmd.c_str(), OBF("r")), pclose);
    if (!pipe) {
        return OBF("");
    }

    while (fgets(buffer.data(), buffer.size(), pipe.get()) != nullptr) {
        result += buffer.data();
    }

    return result;
}

void adb_module::initialize(const std::string& adb_path)
{
    system((adb_path + OBF(" kill-server")).c_str());
    system((adb_path + OBF(" start-server")).c_str());

    for (int attempt = 0; attempt < 10; ++attempt) {
        active_device_ip.clear();
        std::string devices = exec_cmd(adb_path + OBF(" devices"));

        for (int port = 5555; port <= 5570; ++port) {
            std::string ip = OBF("127.0.0.1:") + std::to_string(port);

            if (devices.find(ip) != std::string::npos) {
                active_device_ip = ip;
                break;
            }

            system((adb_path + OBF(" connect ") + ip).c_str());
            devices = exec_cmd(adb_path + OBF(" devices"));

            if (devices.find(ip) != std::string::npos) {
                active_device_ip = ip;
                break;
            }
        }

        if (!active_device_ip.empty()) {
            break;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }

    if (active_device_ip.empty()) {
        active_device_ip = OBF("127.0.0.1:5555");
    }

    system((adb_path + OBF(" connect ") + active_device_ip).c_str());
}

std::string adb_module::get_game_pid(const std::string& adb_path)
{
    std::string cmd =
        adb_path + OBF(" -s ") + active_device_ip +
        OBF(" exec-out pidof com.dts.freefiremax");

    FILE* pipe = _popen(cmd.c_str(), OBF("r"));
    if (!pipe) {
        return OBF("");
    }

    char buffer[128];
    std::string pid;

    if (fgets(buffer, sizeof(buffer), pipe)) {
        pid = buffer;
        pid.erase(pid.find_last_not_of(OBF(" \n\r\t")) + 1);
    }

    _pclose(pipe);
    std::cout << OBF("[module] pid: ") << (pid.empty() ? OBF("not found!") : pid) << std::endl;

    return pid;
}

std::vector<std::string> adb_module::get_libil2cpp_maps(
    const std::string& adb_path,
    const std::string& pid)
{
    std::string cmd =
        adb_path + OBF(" -s ") + active_device_ip +
        OBF(" exec-out /boot/android/android/system/xbin/bstk/su -c \"cat /proc/") +
        pid +
        OBF("/maps | grep libil2cpp.so\"");

    FILE* pipe = _popen(cmd.c_str(), OBF("r"));
    std::vector<std::string> lines;

    if (!pipe) {
        return lines;
    }

    char buffer[512];
    while (fgets(buffer, sizeof(buffer), pipe)) {
        std::string line = buffer;
        line.erase(line.find_last_not_of(OBF("\n\r")) + 1);
        lines.push_back(line);
    }

    _pclose(pipe);
    return lines;
}





uint64_t adb_module::get_first_mapping_base(
    const std::vector<std::string>& lines)
{
    if (lines.empty()) {
        return 0;
    }

    std::string first = lines[0];
    std::istringstream iss(first);
    std::string range;
    iss >> range;

    size_t dash_pos = range.find('-');
    std::string start = range.substr(0, dash_pos);

    return std::stoull(start, nullptr, 16);
}












//
//std::vector<std::string> adb_module::get_libunity_maps(const std::string& adb_path, const std::string& pid)
//{
//    std::string cmd = adb_path + OBF(" -s ") + active_device_ip + OBF(" exec-out /boot/android/android/system/xbin/bstk/su -c \"cat /proc/") + pid + OBF("/maps | grep libunity.so\"");
//
//    FILE* pipe = _popen(cmd.c_str(), OBF("r"));
//    std::vector<std::string> lines;
//
//    if (!pipe) {
//        return lines;
//    }
//
//    char buffer[512];
//    while (fgets(buffer, sizeof(buffer), pipe)) {
//        std::string line = buffer;
//        line.erase(line.find_last_not_of(OBF("\n\r")) + 1);
//        lines.push_back(line);
//    }
//
//    _pclose(pipe);
//    return lines;
//}

//uint64_t adb_module::get_second_mapping_base(const std::vector<std::string>& lines)
//{
//    if (lines.size() < 2) {
//        return 0;
//    }
//
//    std::string second = lines[1];
//    std::istringstream iss(second);
//    std::string range;
//    iss >> range;
//
//    size_t dash_pos = range.find('-');
//    std::string start = range.substr(0, dash_pos);
//
//    return std::stoull(start, nullptr, 16);
//}