//#pragma once
//
//#include <Windows.h>
//#include <iostream>
//#include <EspLines/Memory/Memory.hpp>
//#include <EspLines/Offsets.hpp>
//#include <EspLines/Math/Vector/Vector3.hpp>
//
///*
// * ============================================================
// *  PURE MEMORY-READ VISIBILITY CHECK
// * ============================================================
// *  No shellcode. No hooking. No thread safety issues.
// *
// *  HOW IT WORKS (traced from IDA + Android Source class.h):
// *
// *  The game's server already computes visibility every tick.
// *  The result is stored as a GCommon_BitArray at:
// *
// *      player + 0x6A0  ->  GCommon_BitArray managed object
// *                              └─ [obj + 0x08] = 32-bit raw flags int
// *                                   bit 0   = IsVisible (COW_GamePlay_Player::IsVisible)
// *                                   bit 4   = IsPartialVisible (COW_GamePlay_Player::IsStreamerVisible)
// *
// *  IsStreamerVisible (used by the Android cheat to filter enemies) returns TRUE
// *  if ANY of these conditions hold:
// *      a) if the streamer system is OFF -> always checks IsPartialVisible(flag=4)
// *      b) if streamer system is ON and player is truly visible -> returns IsPartialVisible
// *
// *  COW_GamePlay_Player::IsPartialVisible(player, flag=4):
// *      Gets BitArray at player+0x6A0, checks HasFlag(4)
// *
// *  GCommon_BitArray::HasFlagByPos(bitArray_value, pos):
// *      return (bitArray_value & (1 << pos)) != 0
// *
// *  So: player is VISIBLE if:  ((*(player+0x6A0) object)[+8]) & (1 << 4) != 0
// *      player is IN COVER if: ((*(player+0x6A0) object)[+8]) & (1 << 4) == 0
// *
// * ============================================================
// */
//
//namespace FWork {
//    class VisCheck {
//    public:
//        static inline bool Initialized = false;
//
//        static bool Init() {
//            // No shellcode needed! Just mark as ready.
//            Initialized = true;
//            std::cout << "[+] VisCheck (Memory-Read Mode) Initialized!" << std::endl;
//            return true;
//        }
//
//        /*
//         * Reads the game's own server-computed visibility flags from memory.
//         * Returns TRUE if the enemy player is VISIBLE (not fully hidden behind cover).
//         * Returns FALSE if enemy is HIDDEN (fully behind a wall/obstacle).
//         *
//         * player_address = the raw pointer to the Player C# object in game memory.
//         *
//         * Equivalent to: COW_GamePlay_Player::IsStreamerVisible(player)
//         */
//        static bool IsPlayerVisible(uint32_t player_address) {
//            if (!player_address) return true;
//
//            // Step 1: Read the GCommon_BitArrayBoolean managed object pointer at player+0x6A0
//            // This is what IsVisible and IsStreamerVisible both read.
//            uint32_t bitArrayObjPtr = Mem.ReadS<uint32_t>(player_address + 0x6A0);
//            if (!bitArrayObjPtr) return true; // null = assume visible (fail-open)
//
//            // Step 2: Read the raw 32-bit flags integer from the managed object
//            // GCommon_BitArrayBoolean stores its flags at object+8
//            uint32_t rawFlags = Mem.ReadS<uint32_t>(bitArrayObjPtr + 0x8);
//
//            // Step 3: Check flags against -1 (0xFFFFFFFF)
//            // In mode 0 (as initialized in Player::_ctor), op_Implicit returns true ONLY if rawFlags == -1.
//            // If any bit (like bit 2 for streamer visibility) is cleared, result is false (Hidden).
//            return (rawFlags == 0xFFFFFFFF);
//        }
//
//        /*
//         * Returns TRUE if visible (no cover), FALSE if hidden (behind cover).
//         * Same interface as the old shellcode-based IsVisible().
//         */
//        static bool IsVisible(Vector3 /*rayOrigin*/, Vector3 /*enemyHead*/, uint32_t player_address = 0) {
//            if (!player_address) return true;
//            return IsPlayerVisible(player_address);
//        }
//    };
//}
