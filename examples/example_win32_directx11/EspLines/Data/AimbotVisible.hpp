#pragma once
#include <cstdint>
#include <cmath>
#include <Windows.h>
#include <src/Globals.hpp>
#include <EspLines/Memory/Memory.hpp>
#include <EspLines/Offsets.hpp>
#include <EspLines/Player.h>
#include <EspLines/Math/Vector/Vector3.hpp>
#include <EspLines/Math/WordToScreen.hpp>

namespace Exploit {
namespace AimVis {
void Start();
void Stop();
void Tick();
bool Running();
}
}
