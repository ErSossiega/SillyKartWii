#ifndef _PUL_CHARGE_JUMPS_
#define _PUL_CHARGE_JUMPS_

#include <kamek.hpp>

namespace Pulsar {
namespace Race {

extern u8 chargeJumpBoostTiers[24];
u8 GetChargeJumpChargeTier(u8 playerId);
bool IsChargeJumpAirborne(u8 playerId);
void EndChargeJump(u8 playerId);

}//namespace Race
}//namespace Pulsar

#endif