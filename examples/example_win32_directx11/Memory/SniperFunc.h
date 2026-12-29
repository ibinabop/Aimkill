

#include "AimHexAll.hpp"

int ScopeKey = 0;
int ScopeKey2 = 0;
int ScopeKey3 = 0;

bool runningSniper = false;
bool runningSniper1 = false;

int sniperDelayKeyboard = 50;
int sniperDelayMouse = 50;

std::vector<BYTE> SniperSearch = { 0xFF, 0xFF, 0xFF, 0xFF, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x60, 0x40, 0xCD, 0xCC, 0x8C, 0x3F, 0x8F, 0xC2, 0xF5, 0x3C, 0xCD, 0xCC, 0xCC, 0x3D, 0x06, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x3F, 0x33, 0x33, 0x13, 0x40, 0x00, 0x00, 0xB0, 0x3F, 0x00, 0x00, 0x80, 0x3F, 0x01 };
std::vector<BYTE> SniperReplace = { 0xFF, 0xFF, 0xFF, 0xFF, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x60, 0x40, 0xCD, 0xCC, 0x8C, 0x3F, 0x8F, 0xC2, 0xF5, 0x3C, 0xCD, 0xCC, 0xCC, 0x3D, 0x06, 0x00, 0x00, 0x00, 0x00, 0x00, 0x4F, 0x3F, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x3F, 0x33, 0x33, 0x13, 0x40, 0x00, 0x00, 0xB0, 0x3F, 0x00, 0x00, 0x80, 0x3F, 0x01 };


void SniperScope()
{
    sniperScope("sniper", SniperSearch, SniperReplace);
    RestoreModification("sniper");
    Beep(600, 300);
}

void Hotkey() {

    ReapplyModification("sniper");

    std::this_thread::sleep_for(std::chrono::milliseconds(sniperDelayMouse));  // 50 ms delay Adjust Based On PC Config

    RestoreModification("sniper");

}

void Hotkeyb() {

    ReapplyModification("sniper");

    std::this_thread::sleep_for(std::chrono::milliseconds(sniperDelayKeyboard));  // 50 ms delay Adjust Based On PC Config

    RestoreModification("sniper");

}

void pause_short() {
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
}



std::atomic<bool> running{ true };

void HotKeyboard() {
    bool prevPressed2 = false;

    while (running.load(std::memory_order_relaxed)) {

        SHORT state = GetAsyncKeyState(ScopeKey3);
        bool pressed = (state & 0x8000) != 0;


        if (pressed && !prevPressed2) {
            Hotkeyb();
        }

        prevPressed2 = pressed;


        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}

std::atomic<bool> running2{ true };

// 0 = Left Click, 1 = Mouse X1, 2 = Mouse X2
int selected_mouse_key = 0;

const char* mouse_keys[] = {
    "Left Mouse",
    "Mouse X1",
    "Mouse X2"
};

bool IsMouseKeyPressed(int key)
{
    SHORT state = 0;

    switch (key)
    {
    case 0: // Left Mouse
        state = GetAsyncKeyState(VK_LBUTTON);
        break;

    case 1: // Mouse X1
        state = GetAsyncKeyState(VK_XBUTTON1);
        break;

    case 2: // Mouse X2
        state = GetAsyncKeyState(VK_XBUTTON2);
        break;
    }

    return (state & 0x8000) != 0;
}
void MouseHotKey()
{
    bool prevPressed = false;

    while (running2.load(std::memory_order_relaxed))
    {
        bool pressed = IsMouseKeyPressed(selected_mouse_key);

        if (pressed && !prevPressed)
        {
            Hotkey(); // your function
        }

        prevPressed = pressed;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}
