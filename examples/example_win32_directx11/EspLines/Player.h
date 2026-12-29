#pragma once
#include "Math/Vector/Vector3.hpp"
#include <string>
#ifndef BOOL3_H
#define BOOL3_H

enum class Bool3 {
    True,
    False,
    Unknown
};

enum class XPose {
    Standing = 0,   // Standing (idle or walking normally)
    Crouching = 1,  // Crouched
    Dashing = 2,    // Running / Sprinting
    Creeping = 3,   // Prone (lying on the ground)
    Jumping = 11,   // Jumping (in air)
    Knocked = 8     // Knocked down (injured/incapacitated)
};

class Player 
{
public:
    uint32_t lastSeenFrame = 0;
    bool IsBot;
    bool IsKnown;
    bool IsDead;
    bool IsVisible;


    int Level;
    int CurrentShield;
    uint64_t ID;
    XPose Pose;
    int Distance;
    short Health;
    short Shield;
    short Gun;
    Bool3 IsTeam;
    bool IsKnocked;
    short WeaponID;

    bool IsFemale;

    std::string Name;
    uintptr_t Address;

    Vector3 Head;            // Head bone
    Vector3 Neck;            // Neck bone

	Vector3 RightEye;         // Right eye
    Vector3 RightShoulder;   // Right shoulder
    Vector3 LeftShoulder;    // Left shoulder

    Vector3 RightElbow;      // Right elbow
    Vector3 LeftElbow;       // Left elbow

    Vector3 RightWrist;      // Right wrist
    Vector3 LeftWrist;       // Left wrist

    Vector3 LeftHand;        // Left hand
    Vector3 RightHand;       // Right hand

    Vector3 Hip;             // Hip
    Vector3 Groin;           // Groin / pelvis center

    Vector3 RightAnkle;      // Right ankle
    Vector3 LeftAnkle;       // Left ankle

    Vector3 LeftFoot;        // Left foot
    Vector3 RightFoot;       // Right foot

    Vector3 Root;            // Root position (main body origin)
    Vector3 RootBone;        // Secondary root bone

    float LastSeenTime;      // Last time entity was detected in scan
    float LastVisibleTime;   // Last time entity was visible on screen
};

#endif
