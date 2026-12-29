#pragma once

#include <chrono>
#include <string>
#include <vector>

namespace externaltest::startup_menu {

inline bool g_active = false;
inline bool g_connect_requested = false;
inline std::chrono::steady_clock::time_point g_logs_until{};
inline std::vector<std::string> g_logs{};

inline void Activate(std::vector<std::string> logs, std::chrono::seconds log_duration = std::chrono::seconds(5)) {
    g_logs = std::move(logs);
    g_logs_until = std::chrono::steady_clock::now() + log_duration;
    g_connect_requested = false;
    g_active = true;
}

inline void Deactivate() {
    g_active = false;
    g_connect_requested = false;
    g_logs.clear();
}

inline bool IsActive() {
    return g_active;
}

inline bool ShouldShowLogs() {
    return g_active && std::chrono::steady_clock::now() < g_logs_until;
}

inline const std::vector<std::string>& Logs() {
    return g_logs;
}

inline void RequestConnect() {
    if (g_active) {
        g_connect_requested = true;
    }
}

inline bool ConsumeConnectRequested() {
    const bool requested = g_connect_requested;
    g_connect_requested = false;
    return requested;
}

}  // namespace externaltest::startup_menu
