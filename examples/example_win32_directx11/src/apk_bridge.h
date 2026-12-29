#pragma once
#include <utility>
#include <vector>

void ApkBridge_Init();
void ApkBridge_Shutdown();
void ApkBridge_Reconnect();

// Task 4: explicit manual target bridge (single package, no auto-inject).
bool ApkBridge_Inject(const char* package);
void ApkBridge_Disconnect();
bool ApkBridge_IsInjecting();
const char* ApkBridge_InjectStatusText();
void ApkBridge_SetTargetPackage(const char* package);
const char* ApkBridge_GetTargetPackage();

bool ApkBridge_IsConnected();
bool ApkBridge_IsSessionActive();
const char* ApkBridge_StatusText();

void ApkBridge_SetHost(const char* ip);
const char* ApkBridge_GetHost();

void ApkBridge_SetFeature(int id, int value);
void ApkBridge_SyncAll(const std::vector<std::pair<int, int>>& items);
