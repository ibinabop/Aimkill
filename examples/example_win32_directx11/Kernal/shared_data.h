#pragma once
#include <atomic>
#include <string>
#include <chrono>
#include "app_config.hpp"

namespace externaltest {
    // Declare all globals as extern
    extern std::atomic<bool> g_modeSelected;
    extern std::atomic<bool> g_startOperation;
    extern DumpMode g_selectedMode;
    extern std::string g_pvm_str;
    extern std::string g_pvcpu_str;
    extern std::string g_cpu_count_str;
    extern std::string g_il2cpp_base_str;
    extern std::string g_task_cr3_str;
    extern bool g_initializationComplete;
    extern bool g_taskFound;
    extern bool g_showInitInfo;
    extern int g_countdown_seconds;
    extern std::chrono::steady_clock::time_point g_initStartTime;
    extern std::atomic<bool> g_espShutDown;
    extern std::atomic<bool> g_programShutDown;
}