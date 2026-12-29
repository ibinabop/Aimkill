#include "shared_data.h"

namespace externaltest {
    // Define all globals here (ONCE)
    std::atomic<bool> g_modeSelected{ false };
    std::atomic<bool> g_startOperation{ false };
    DumpMode g_selectedMode = DumpMode::FocusedLibrary;
    std::string g_pvm_str;
    std::string g_pvcpu_str;
    std::string g_cpu_count_str;
    std::string g_il2cpp_base_str;
    std::string g_task_cr3_str;
    bool g_initializationComplete = false;
    bool g_taskFound = false;
    bool g_showInitInfo = true;
    int g_countdown_seconds = 5;
    std::chrono::steady_clock::time_point g_initStartTime;
    std::atomic<bool> g_espShutDown{ false };
    std::atomic<bool> g_programShutDown{ false };
}