#pragma once
#include <string>
#include <vector>
#include <cstdint>

class adb_module {
public:
    static uintptr_t libil2cpp_base;

    static void initialize(const std::string& adb_path);
    static std::string get_game_pid(const std::string& adb_path);
    static std::vector<std::string> get_libil2cpp_maps(const std::string& adb_path, const std::string& pid);
    static uintptr_t get_first_mapping_base(const std::vector<std::string>& lines);

    class utils {
    public:
        static std::string get_bluestacks_path();
        static std::string get_short_path(const std::string& long_path);
    };

private:
    static std::string active_device_ip;
    static std::string exec_cmd(const std::string& cmd);
};