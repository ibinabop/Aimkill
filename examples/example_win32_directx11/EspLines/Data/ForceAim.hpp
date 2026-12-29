
#include <atomic>
#include <thread>
#include <cstdint>
#include <EspLines/Math/Vector/Vector3.hpp>

class HeadOnly {
public:
    class HeadOnlyAim {
    public:

        static void Start();
        static void Stop();
        static bool IsRunning();


        static bool IsLocalFiring();


        static uint32_t FindBestTarget();
        static void MoveTargetToCrosshair(uint32_t entityAddr);
        static void LockTargetPosition(uint32_t entityAddr);
        static void ForceEntityToLockedPosition();
        static void RestoreOriginalPosition();

    private:

        static void EnemyPullLoop();
    };
};

