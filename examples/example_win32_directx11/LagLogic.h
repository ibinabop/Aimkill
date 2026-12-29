#pragma once
#include <windows.h>
#include <thread>
#include <vector>
#include <mutex>
#include <atomic>
#include "windivert.h"

namespace LagLogic
{
    // Function Pointers for Dynamic Loading
    inline P_WINDIVERT_OPEN m_WinDivertOpen = nullptr;
    inline P_WINDIVERT_RECV m_WinDivertRecv = nullptr;
    inline P_WINDIVERT_SEND m_WinDivertSend = nullptr;
    inline P_WINDIVERT_CLOSE m_WinDivertClose = nullptr;
    inline HMODULE m_hDivert = NULL;
    inline std::atomic<bool> m_initialized{ false };

    inline bool Init()
    {
        if (m_initialized) return true;
        m_hDivert = GetModuleHandleA("WinDivert.dll");
        if (!m_hDivert) m_hDivert = LoadLibraryA("WinDivert.dll");
        if (!m_hDivert) return false;

        m_WinDivertOpen = (P_WINDIVERT_OPEN)GetProcAddress(m_hDivert, "WinDivertOpen");
        m_WinDivertRecv = (P_WINDIVERT_RECV)GetProcAddress(m_hDivert, "WinDivertRecv");
        m_WinDivertSend = (P_WINDIVERT_SEND)GetProcAddress(m_hDivert, "WinDivertSend");
        m_WinDivertClose = (P_WINDIVERT_CLOSE)GetProcAddress(m_hDivert, "WinDivertClose");

        if (m_WinDivertOpen && m_WinDivertRecv && m_WinDivertSend && m_WinDivertClose) {
            m_initialized = true;
            return true;
        }
        return false;
    }

    // Filters
    const char* FILTER_TELE = "udp and udp.DstPort >= 10000 and udp.DstPort <= 10099 and ip.Length > 54";
    const char* FILTER_FREEZE = "inbound and udp.SrcPort >= 10000 and udp.SrcPort <= 10099 and ip and ip.Protocol == 17 and ip.Length >= 50 and ip.Length <= 1491";
    const char* FILTER_GHOST = "udp and udp.DstPort >= 10000 and udp.DstPort <= 10099 and ip.Length and udp.PayloadLength >= 54 and udp.PayloadLength <= 63";

    // State
    inline std::atomic<bool> tele_mode{ false };
    inline std::atomic<bool> freeze_mode{ false };
    inline std::atomic<bool> ghost_mode{ false };
    inline std::atomic<bool> running{ true };

    struct PacketData {
        std::vector<unsigned char> raw;
        WINDIVERT_ADDRESS addr;
    };

    inline std::vector<PacketData> packet_tele;
    inline std::vector<PacketData> packet_freeze;
    inline std::vector<PacketData> packet_ghost;
    inline std::mutex lag_mutex;

    inline void SendPackets(const std::vector<PacketData>& packets, const char* filter)
    {
        if (!m_initialized && !Init()) return;

        HANDLE handle = m_WinDivertOpen(filter, WINDIVERT_LAYER_NETWORK, 0, WINDIVERT_FLAG_NO_INSTALL);
        if (handle == INVALID_HANDLE_VALUE) return;

        for (const auto& pkg : packets) {
            m_WinDivertSend(handle, (const void*)pkg.raw.data(), (UINT32)pkg.raw.size(), NULL, &pkg.addr);
        }
        m_WinDivertClose(handle);
    }

    inline void DivertThread(const char* filter, std::atomic<bool>& mode_ref, std::vector<PacketData>& packet_list)
    {
        if (!m_initialized && !Init()) return;

        HANDLE handle = INVALID_HANDLE_VALUE;
        unsigned char packet[MAX_PACKET_SIZE];
        WINDIVERT_ADDRESS addr;
        UINT32 packetLen;

        while (running) {
            if (!mode_ref) {
                if (handle != INVALID_HANDLE_VALUE) {
                    m_WinDivertClose(handle);
                    handle = INVALID_HANDLE_VALUE;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
                continue;
            }

            if (handle == INVALID_HANDLE_VALUE) {
                handle = m_WinDivertOpen(filter, WINDIVERT_LAYER_NETWORK, 0, 0);
                if (handle == INVALID_HANDLE_VALUE) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(1000));
                    continue;
                }
            }

            if (m_WinDivertRecv(handle, (void*)packet, (UINT32)sizeof(packet), &packetLen, &addr)) {
                std::lock_guard<std::mutex> lock(lag_mutex);
                if (mode_ref) {
                    PacketData pd;
                    pd.raw.assign(packet, packet + (size_t)packetLen);
                    pd.addr = addr;
                    packet_list.push_back(pd);
                } else {
                    m_WinDivertSend(handle, (const void*)packet, (UINT32)packetLen, NULL, &addr);
                }
            }
        }

        if (handle != INVALID_HANDLE_VALUE) m_WinDivertClose(handle);
    }

    inline void ToggleTele()
    {
        if (tele_mode) {
            std::vector<PacketData> to_send;
            {
                std::lock_guard<std::mutex> lock(lag_mutex);
                tele_mode = false;
                to_send = std::move(packet_tele);
                packet_tele.clear();
            }
            Beep(500, 150); // OFF
            if (!to_send.empty() && m_WinDivertOpen) {
                std::thread([to_send]() {
                    HANDLE handle = m_WinDivertOpen(FILTER_TELE, WINDIVERT_LAYER_NETWORK, 0, WINDIVERT_FLAG_NO_INSTALL);
                    if (handle != INVALID_HANDLE_VALUE) {
                        for (size_t i = 0; i < to_send.size(); ++i) {
                            if (i >= 4) { // Reproducing Python's to_send[4:]
                                m_WinDivertSend(handle, (const void*)to_send[i].raw.data(), (UINT32)to_send[i].raw.size(), NULL, &to_send[i].addr);
                                std::this_thread::sleep_for(std::chrono::microseconds(5050));
                            }
                        }
                        m_WinDivertClose(handle);
                    }
                }).detach();
            }
        } else {
            std::lock_guard<std::mutex> lock(lag_mutex);
            tele_mode = true;
            packet_tele.clear();
            Beep(800, 150); // ON
        }
    }

    inline void ToggleFreeze()
    {
        if (freeze_mode) {
            std::vector<PacketData> to_send;
            {
                std::lock_guard<std::mutex> lock(lag_mutex);
                freeze_mode = false;
                to_send = std::move(packet_freeze);
                packet_freeze.clear();
            }
            Beep(500, 150); // OFF
            if (!to_send.empty()) {
                std::thread([to_send]() { SendPackets(to_send, FILTER_FREEZE); }).detach();
            }
        } else {
            std::lock_guard<std::mutex> lock(lag_mutex);
            freeze_mode = true;
            packet_freeze.clear();
            Beep(800, 150); // ON
        }
    }

    inline void ToggleGhost()
    {
        if (ghost_mode) {
            std::vector<PacketData> to_send;
            {
                std::lock_guard<std::mutex> lock(lag_mutex);
                ghost_mode = false;
                to_send = std::move(packet_ghost);
                packet_ghost.clear();
            }
            Beep(500, 150); // OFF
            if (!to_send.empty()) {
                std::thread([to_send]() { SendPackets(to_send, FILTER_GHOST); }).detach();
            }
        } else {
            std::lock_guard<std::mutex> lock(lag_mutex);
            ghost_mode = true;
            packet_ghost.clear();
            Beep(800, 150); // ON
        }
    }

    inline void Start()
    {
        if (!Init()) {
            MessageBoxA(NULL, "Failed to load WinDivert.dll. Please ensure it is in the same folder as the application.", "Error", MB_ICONERROR);
            return;
        }
        std::thread(DivertThread, FILTER_TELE, std::ref(tele_mode), std::ref(packet_tele)).detach();
        std::thread(DivertThread, FILTER_FREEZE, std::ref(freeze_mode), std::ref(packet_freeze)).detach();
        std::thread(DivertThread, FILTER_GHOST, std::ref(ghost_mode), std::ref(packet_ghost)).detach();
    }

    inline void Stop()
    {
        running = false;
        tele_mode = false;
        freeze_mode = false;
        ghost_mode = false;
        if (m_hDivert) FreeLibrary(m_hDivert);
    }
}
