#pragma once
#include <utility>
#include <vector>

void ApkBridge_Init();
void ApkBridge_Shutdown();
void ApkBridge_Reconnect();

bool ApkBridge_IsConnected();
bool ApkBridge_IsSessionActive();
const char* ApkBridge_StatusText();

void ApkBridge_SetHost(const char* ip);
const char* ApkBridge_GetHost();

void ApkBridge_SetFeature(int id, int value);
void ApkBridge_SyncAll(const std::vector<std::pair<int, int>>& items);
