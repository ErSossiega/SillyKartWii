#include <kamek.hpp>
#include <runtimeWrite.hpp>
#include <MarioKartWii/Kart/KartManager.hpp>

namespace Pulsar {
namespace Race {

// 1, 2, 4, 7 (empfohlen), 15
static const u8 SPEED = 7;

static u8 sTimer;
static u8 sPhase;

static const u8 SWIZZLE[6][3] = {
    {0x14, 0x16, 0x16},
    {0x14, 0x14, 0x16},
    {0x16, 0x14, 0x16},
    {0x16, 0x14, 0x14},
    {0x16, 0x16, 0x14},
    {0x14, 0x16, 0x14}
};

kmRuntimeUse(0x8056BEB3);
kmRuntimeUse(0x8056BEBB);
kmRuntimeUse(0x8056BEC3);
static void RainbowStarFrame() {
    sTimer += SPEED;
    if (sTimer < 0x30) return;
    sTimer = 0;
    ++sPhase;
    if (sPhase >= 6) sPhase = 0;

    kmRuntimeWrite8A(0x8056BEB3, SWIZZLE[sPhase][0]);
    kmRuntimeWrite8A(0x8056BEBB, SWIZZLE[sPhase][1]);
    kmRuntimeWrite8A(0x8056BEC3, SWIZZLE[sPhase][2]);
}
static RaceFrameHook rainbowStarHook(RainbowStarFrame);

} // namespace Race
} // namespace Pulsar