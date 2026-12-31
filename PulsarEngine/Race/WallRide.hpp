#ifndef _PUL_WALL_RIDE_
#define _PUL_WALL_RIDE_

#include <kamek.hpp>
#include <MarioKartWii/Kart/KartMovement.hpp>

namespace Pulsar {
namespace Race {

void ResetWallRide(u8 playerId);
bool IsWallRideActive(u8 playerId);
bool UpdateWallRide(Kart::Movement& movement);
bool IsWallRideEnabled();

}//namespace Race
}//namespace Pulsar

#endif