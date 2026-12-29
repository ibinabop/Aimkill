#pragma once

#include <Windows.h>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>
#include <thread>
#include <atomic>
#include <chrono>
#include <mutex>
#include <Kernal/gva_memory_bridge.hpp>

class MemoryUtils {
public:
    inline static constexpr std::uintptr_t MIN_VALID_ADDRESS = 0x1000;
    inline static constexpr size_t MAX_CACHE_SIZE = 5000;

    std::unordered_map<std::uintptr_t, std::uintptr_t> Cache;
    std::mutex CacheMutex;

    std::atomic<bool> cacheCleanerRunning{ false };
    std::thread cleanerThread;

    MemoryUtils() = default;

    ~MemoryUtils() {
        StopCacheCleaner();
    }

    static void BindBridge(externaltest::GvaMemoryBridge* bridge) {
        bridge_ = bridge;
    }

    static bool IsReady() {
        return bridge_ != nullptr && bridge_->IsReady();
    }

    static void ClearEngineCaches() {
        if (bridge_) {
            bridge_->ClearTranslationCaches();
        }
    }

    void ClearCache() {
        std::lock_guard<std::mutex> lock(CacheMutex);
        Cache.clear();
    }

    void CleanCache() {
        std::lock_guard<std::mutex> lock(CacheMutex);
        if (Cache.size() > MAX_CACHE_SIZE) {
            size_t to_remove = Cache.size() - MAX_CACHE_SIZE / 2;
            auto it = Cache.begin();
            for (size_t i = 0; i < to_remove && it != Cache.end(); ++i) {
                it = Cache.erase(it);
            }
        }
    }

    void StartCacheCleaner() {
        if (cacheCleanerRunning) return;

        cacheCleanerRunning = true;
        cleanerThread = std::thread([this]() {
            while (cacheCleanerRunning) {
                CleanCache();
                std::this_thread::sleep_for(std::chrono::seconds(1));
            }
            });
    }

    void StopCacheCleaner() {
        cacheCleanerRunning = false;
        if (cleanerThread.joinable()) {
            cleanerThread.join();
        }
    }

    void FullFlush() {
        {
            std::lock_guard<std::mutex> lock(CacheMutex);
            Cache.clear();
        }
        ClearEngineCaches();
    }

    bool Convert(std::uintptr_t address, std::uintptr_t& phys) {
        phys = 0;

        if (!IsReady() || address <= MIN_VALID_ADDRESS)
            return false;

        {
            std::lock_guard<std::mutex> lock(CacheMutex);

            auto it = Cache.find(address);
            if (it != Cache.end() && it->second != 0) {
                phys = it->second;
                return true;
            }

            phys = address;
            Cache[address] = phys;
        }

        return true;
    }

    template <typename T>
    bool ReadPhys(std::uintptr_t phys_address, T& data) {
        if (!IsReady())
            return false;

        return bridge_->Read(phys_address, data);
    }

    template <typename T>
    bool Read(std::uintptr_t address, T& data) {
        if (!IsReady())
            return false;

        std::uintptr_t phys = 0;
        if (!Convert(address, phys))
            return false;

        return bridge_->Read(phys, data);
    }

    template <typename T>
    T ReadS(std::uintptr_t address) {
        T result{};
        Read(address, result);
        return result;
    }

    template<typename T>
    static bool ReadFast2(std::uintptr_t address, T* out) {
        if (!IsReady() || !out || address <= MIN_VALID_ADDRESS)
            return false;

        std::uintptr_t phys = 0;

        if (!Mem.Convert(address, phys))
            return false;

        return bridge_->Read(phys, *out);
    }

    template <typename T>
    bool Write(std::uintptr_t address, const T& value) {
        if (!IsReady())
            return false;

        std::uintptr_t phys = 0;
        if (!Convert(address, phys))
            return false;

        return bridge_->Write(phys, value);
    }

    template<typename T>
    static bool WriteFast(std::uintptr_t address, const T* value) {
        if (!IsReady() || !value || address <= MIN_VALID_ADDRESS)
            return false;

        std::uintptr_t phys = 0;

        if (!Mem.Convert(address, phys))
            return false;

        return bridge_->Write(phys, *value);
    }

    template <typename T>
    bool ReadArray(std::uintptr_t address, std::vector<T>& array) {
        if (!IsReady() || array.empty())
            return false;

        std::uintptr_t phys = 0;
        if (!Convert(address, phys))
            return false;

        return bridge_->ReadArray(phys, array.data(), sizeof(T) * array.size());
    }

    static std::string utf16_to_utf8(const std::wstring& wstr) {
        std::string str;
        if (wstr.empty()) return str;

        int len = WideCharToMultiByte(
            CP_UTF8, 0,
            wstr.data(),
            static_cast<int>(wstr.size()),
            nullptr, 0,
            nullptr, nullptr
        );

        if (len > 0) {
            str.resize(len);
            WideCharToMultiByte(
                CP_UTF8, 0,
                wstr.data(),
                static_cast<int>(wstr.size()),
                str.data(),
                len,
                nullptr, nullptr
            );
        }

        return str;
    }

    std::string String(std::uintptr_t address, int size, bool unicode = true) {
        if (size <= 0) return {};

        std::vector<std::uint8_t> bytes(size, 0);
        if (!ReadArray(address, bytes))
            return {};

        std::string out;

        if (unicode) {
            const wchar_t* wide = reinterpret_cast<const wchar_t*>(bytes.data());
            int count = size / sizeof(wchar_t);

            if (count <= 0)
                return {};

            std::wstring temp(wide, wide + count);
            out = utf16_to_utf8(temp);
        }
        else {
            out.assign(reinterpret_cast<const char*>(bytes.data()), bytes.size());
        }

        size_t nul = out.find('\0');
        if (nul != std::string::npos)
            out.resize(nul);

        return out;
    }

private:
    inline static externaltest::GvaMemoryBridge* bridge_ = nullptr;
};

inline MemoryUtils Mem;