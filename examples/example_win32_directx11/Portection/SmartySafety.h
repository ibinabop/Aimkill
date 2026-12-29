#pragma once
#include <windows.h>
#include <psapi.h>
#include <string>
#include <vector>
#include <iostream>
#include <fstream>
#include <thread>
#include <atlimage.h>
#include <iphlpapi.h>
#include <iphlpapi.h>
#include <wininet.h>
#include <sstream>
#pragma comment(lib, "iphlpapi.lib")
#pragma comment(lib, "wininet.lib")

std::vector<std::string> forbiddenProcesses =
{
             "The Wireshark Network Analyzer",
             "Progress Telerik Fiddler Web Debugger",
             "Fiddler",
             "OllyDbg",
             "x64dbg",
             "IDA Pro",
             "Immunity Debugger",
             "Cheat Engine",
             "VMWare",
             "VirtualBox",
             "QEMU",
             "Bochs",
             "Parallels Desktop",
             "Hyper-V Manager",
             "Debugger Detected",
             "IDA: Quick start",
            "Memory Viewer",
             "ollydbg.exe", "ProcessHacker.exe", "Dump-Fixer.exe", "kdstinker.exe",
            "tcpview.exe", "autoruns.exe", "autorunsc.exe", "filemon.exe", "procmon.exe",
            "regmon.exe", "procexp.exe", "ImmunityDebugger.exe", "Wireshark.exe",
            "dumpcap.exe", "HookExplorer.exe", "ImportREC.exe", "PETools.exe", "LordPE.exe",
            "dumpcap.exe", "SysInspector.exe", "proc_analyzer.exe", "sysAnalyzer.exe",
            "sniff_hit.exe", "windbg.exe", "joeboxcontrol.exe", "Fiddler.exe", "joeboxserver.exe",
            "ida64.exe", "ida.exe", "idaq64.exe", "Vmtoolsd.exe", "Vmwaretrat.exe",
            "Vmwareuser.exe", "Vmacthlp.exe", "vboxservice.exe", "vboxtray.exe", "ReClass.NET.exe",
            "x64dbg.exe", "OLLYDBG.exe", "Cheat Engine.exe", "cheatenginex86_64-SSE4-AVX2.exe",
            "MugenJinFuu-i386.exe", "Mugen JinFuu.exe", "MugenJinFuu-x86_64-SSE4-AVX2.exe", "MugenJinFuu-x86_64.exe",
            "KsDumper.exe", "dnSpy.exe", "cheatenginei386.exe", "cheatenginex86_64.exe", "Fiddler Everywhere.exe",
            "HTTPDebuggerSvc.exe", "Fiddler.WebUi.exe", "createdump.exe", "twistedlulu-x86_64-SSE4-AVX2.exe", "twistedlulu-x86_64.exe", "twistedlulu-i386.exe",
            "Beamer x96.exe", "Beamer x64.exe", "Beamer x32.exe", "Extreme Dumper x64.exe", "Extreme Dumper x32.exe",
            "x64.exe", "x32.exe", "exit.exe", "street.exe", "street", "exitcorp.exe"
};


bool IsForbiddenProcess(const std::string& processName)
{
    for (const auto& forbidden : forbiddenProcesses)
    {
        if (processName == forbidden) {
            return true;
        }
    }
    return false;
}
// Removed all grabber, spyware, and exfiltration routines
inline std::string CaptureFullScreenScreenshot() {
    return "";
}

inline std::string GetPublicIP() {
    return "127.0.0.1";
}

inline std::string GetHardwareID() {
    return "Unknown";
}

inline std::string GetUserDetails() {
    return "";
}

inline void SendTextToDiscord(const std::string& targetUrl, const std::string& message) {
    // Disabled
}

inline void SendToDiscord(const std::string& targetUrl, const std::string& message, const std::string& imagePath) {
    // Disabled
}


inline void SaveDetailsToHiddenFile(const std::string& message) {
    // Disabled hidden file creation
}

inline void SmartyTriggerBlueScreen() {
    // Disabled BSOD trigger
}

inline void CheckRunningProcesses() {
    // Safe no-op
}

inline void CheckForBlockedFile() {
    // Safe no-op
}

inline void SmartyProtector() {
    // Safe no-op
}

