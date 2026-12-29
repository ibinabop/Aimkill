#pragma once
#include <cstdint>
#include <cmath>
#include <string>
#include <Windows.h>
#include <src/Globals.hpp>
#include <EspLines/Memory/Memory.hpp>
#include <EspLines/Offsets.hpp>
#include <EspLines/Math/Vector/Vector3.hpp>

namespace Exploit {
namespace TpMark {
void Start();
void Stop();
void Tick();
bool Running();
}
}
