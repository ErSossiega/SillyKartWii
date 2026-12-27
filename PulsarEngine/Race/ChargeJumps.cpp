#include <MarioKartWii/Kart/KartMovement.hpp>
#include <MarioKartWii/Kart/KartPointers.hpp>
#include <MarioKartWii/Kart/KartStatus.hpp>
#include <MarioKartWii/Race/RaceInfo/RaceInfo.hpp>
#include <Race/ChargeJumps.hpp>
#include <Race/WallRide.hpp>

namespace Pulsar {
namespace Race {

namespace {
enum { MAX_KART_PLAYERS = 24 };
const u32 STEERING_INPUT_MASK = 0x2000 | 0x1000000;
const u32 DRIFT_INPUT = 0x4;
const u32 HOP_FLAG = 0x80000;
const u32 GROUND_FLAG = 0x40000;
const u32 FIRST_GROUND_FLAG = 0x200;
const u32 JUMP_PAD_FLAG = 0x40000000;
const u32 DAMAGE_FLAG = 0x1;
const u32 DIRECTION_LOCK_MASK = HOP_FLAG | JUMP_PAD_FLAG;
const u8 NEUTRAL_START_FRAMES = 4;
const float CHARGE_STEERING_FACTOR = 0.5f;

// Helper function to check if charge jump button is pressed (B without R, or 1 button)
bool IsChargeJumpButtonPressed(u8 playerId, u16 buttonRaw) {
    const Raceinfo* raceinfo = Raceinfo::sInstance;
    if(!raceinfo || !raceinfo->players || playerId >= MAX_KART_PLAYERS) return false;
    
    const RaceinfoPlayer* player = raceinfo->players[playerId];
    if(!player) return false;
    
    const Input::RealControllerHolder* controllerHolder = player->realControllerHolder;
    if(!controllerHolder || !controllerHolder->curController) return false;
    
    const ControllerType controllerType = controllerHolder->curController->GetType();
    
    if(controllerType == GCN) {
        const bool isBButtonPressed = (buttonRaw & PAD::PAD_BUTTON_B) != 0;
        const bool isRButtonPressed = (buttonRaw & PAD::PAD_BUTTON_R) != 0;
        return isBButtonPressed && !isRButtonPressed;
    } else if(controllerType == NUNCHUCK) {
        return (buttonRaw & WPAD::WPAD_BUTTON_1) != 0;
    } else if(controllerType == WHEEL) {
        const bool is1ButtonPressed = (buttonRaw & WPAD::WPAD_BUTTON_1) != 0;
        const bool isBButtonPressed = (buttonRaw & WPAD::WPAD_BUTTON_B) != 0;
        return is1ButtonPressed && !isBButtonPressed;
    } else if(controllerType == CLASSIC) {
        const bool isBButtonPressed = (buttonRaw & WPAD::WPAD_CL_BUTTON_B) != 0;
        const bool isRButtonPressed = (buttonRaw & WPAD::WPAD_CL_TRIGGER_R) != 0;
        return isBButtonPressed && !isRButtonPressed;
    }
    
    return false;
}

struct PlayerDriftState {
    bool isDrifting;
    bool isStraight;
    bool pendingStraightDrift;
    bool blockChargeUntilDriftRelease;
    bool chargeOnly;
    bool chargeJump;
    bool chargeJumpAirborne;
    bool directionOverride;
    u8 turboTier;
    u8 pendingBoostTier;
    u8 chargeFrame;
    u8 neutralStartFrames;
    u16 framesAtSmt;
    u32 savedDirectionFlags;
    u32 savedAirtime;
};

PlayerDriftState playerDriftStates[MAX_KART_PLAYERS];

void ResetPlayerDriftState(PlayerDriftState& state) {
    state.isDrifting = false;
    state.isStraight = false;
    state.pendingStraightDrift = false;
    state.blockChargeUntilDriftRelease = false;
    state.chargeOnly = false;
    state.turboTier = 0;
    state.chargeFrame = 0;
    state.neutralStartFrames = 0;
    state.framesAtSmt = 0;
}

void BeginPlayerDrift(PlayerDriftState& state, bool isStraight) {
    state.isDrifting = true;
    state.isStraight = isStraight;
    state.pendingStraightDrift = false;
    state.blockChargeUntilDriftRelease = false;
    state.chargeOnly = false;
    state.turboTier = 0;
    state.chargeFrame = 0;
    state.neutralStartFrames = 0;
    state.framesAtSmt = 0;
}

u8 GetTurboTier(const Kart::Movement& movement) {
    const KartType type = movement.GetType();
    if(movement.driftState >= 4
        || (type == INSIDE_BIKE && movement.smtCharge >= 350)
        || (type != INSIDE_BIKE && type != OUTSIDE_BIKE && movement.smtCharge >= 550)) {
        return 3;
    }
    if(movement.driftState >= 3) return 2;
    if(movement.driftState >= 2) return 1;
    return 0;
}

void TrackDrift(Kart::Movement& movement, PlayerDriftState& state) {
    const u8 tier = GetTurboTier(movement);
    if(tier > state.turboTier) state.turboTier = tier;
}

void TrackUmtCharge(Kart::Movement& movement, PlayerDriftState& state) {
    if(movement.driftState < 3) {
        state.framesAtSmt = 0;
        return;
    }

    const u16 umtChargeFrames = movement.GetType() == INSIDE_BIKE ? 90 : 125;
    if(state.framesAtSmt < umtChargeFrames) ++state.framesAtSmt;
    if(state.framesAtSmt >= umtChargeFrames) state.turboTier = 3;
}

void StartChargeJump(Kart::Movement& movement, Kart::Status& status, PlayerDriftState& state) {
    if(state.turboTier < 1) return;

    state.chargeJump = true;
    state.chargeJumpAirborne = false;
    state.pendingBoostTier = state.turboTier;
    movement.CancelWheelie();
    status.jumpPadType = 0;
    status.trickableTimer = 4;
    movement.specialFloor |= 0x4;
}

void KeepStraightDriftNeutral(Kart::Movement& movement) {
    movement.hopStickX = 0;
    movement.outsideDriftAngle = 0.0f;
    const KartType type = movement.GetType();
    if(type == INSIDE_BIKE || type == OUTSIDE_BIKE) {
        static_cast<Kart::MovementBike&>(movement).leanRot = 0.0f;
    }
}

void UpdateStraightCharge(Kart::Movement& movement, Kart::Status& status, PlayerDriftState& state) {
    const int hopStickX = movement.hopStickX;
    const float stickX = status.stickX;
    const KartType type = movement.GetType();
    const bool isBike = type == INSIDE_BIKE || type == OUTSIDE_BIKE;
    movement.hopStickX = 0;
    status.stickX = 0.0f;
    ++state.chargeFrame;
    const int chargeUpdates = state.chargeFrame == 4 ? 2 : 1;
    if(state.chargeFrame == 4) state.chargeFrame = 0;
    for(int i = 0; i < chargeUpdates; ++i) {
        movement.UpdateMTCharge();
        if(isBike && movement.driftState >= 2) {
            // Bikes lack the kart's neutral-stick SMT charge counter.
            const s16 smtThreshold = type == INSIDE_BIKE ? 170 : 300;
            const s16 umtThreshold = type == INSIDE_BIKE ? 350 : 550;
            if(movement.smtCharge < umtThreshold) movement.smtCharge += 2;
            if(movement.smtCharge >= umtThreshold) movement.driftState = 4;
            else if(movement.smtCharge >= smtThreshold) movement.driftState = 3;
        }
        TrackDrift(movement, state);
        if(!isBike) TrackUmtCharge(movement, state);
    }
    movement.hopStickX = hopStickX;
    status.stickX = stickX;
}

void CancelChargeOnDamage(Kart::Movement& movement, Kart::Status& status, u8 playerId,
    PlayerDriftState& state) {
    if((status.bitfield1 & DAMAGE_FLAG) == 0
        || (!state.pendingStraightDrift && !state.chargeOnly && !state.chargeJump)) return;

    status.bitfield0 &= ~HOP_FLAG;
    movement.hopDir = movement.dir;
    if(state.pendingStraightDrift || state.chargeOnly) {
        status.bitfield0 &= ~0x8;
        movement.hopStickX = 0;
        movement.hopFrame = 0;
        movement.driftState = 0;
        movement.mtCharge = 0;
        movement.smtCharge = 0;
    }
    state.chargeJump = false;
    state.chargeJumpAirborne = false;
    state.pendingBoostTier = 0;
    chargeJumpBoostTiers[playerId] = 0;
    ResetPlayerDriftState(state);
    state.blockChargeUntilDriftRelease = (status.bitfield0 & DRIFT_INPUT) != 0;
}

void ReleaseStraightChargeJump(Kart::Movement& movement, Kart::Status& status, PlayerDriftState& state) {
    movement.driftState = 0;
    movement.mtCharge = 0;
    movement.smtCharge = 0;
    StartChargeJump(movement, status, state);
    ResetPlayerDriftState(state);
}

void UpdateManualDriftWithChargeJump(Kart::Movement& movement) {
    const u8 playerId = movement.GetPlayerIdx();
    if(playerId >= MAX_KART_PLAYERS || movement.pointers == nullptr
        || movement.pointers->kartStatus == nullptr) {
        movement.UpdateManualDrift();
        return;
    }
    if(IsWallRideActive(playerId)) return;

    Kart::Status& status = *movement.pointers->kartStatus;
    PlayerDriftState& state = playerDriftStates[playerId];
    CancelChargeOnDamage(movement, status, playerId, state);
    const bool wasDrifting = (status.bitfield0 & 0x8) != 0;
    const bool accelerating = (status.bitfield0 & 0x1) != 0;
    const bool groundedBefore = (status.bitfield0 & 0x40000) != 0;
    const bool noCollision = (status.bitfield0 & 0x70) == 0;
    const u32 steeringInput = status.bitfield0 & STEERING_INPUT_MASK;
    const bool driftInput = (status.bitfield0 & DRIFT_INPUT) != 0;
    const bool manualDriftMode = (status.bitfield4 & 0x10) == 0;
    
    // Check for charge jump button press - get buttonRaw from controller holder
    const Raceinfo* raceinfo = Raceinfo::sInstance;
    bool chargeJumpInput = false;
    if(raceinfo && raceinfo->players && raceinfo->players[playerId]) {
        const RaceinfoPlayer* player = raceinfo->players[playerId];
        if(player->realControllerHolder) {
            const u16 buttonRaw = player->realControllerHolder->inputStates[0].buttonRaw;
            chargeJumpInput = IsChargeJumpButtonPressed(playerId, buttonRaw);
        }
    }
    
    // Start straight drift only with charge jump button (not drift button)
    const bool startStraightDrift = !wasDrifting && !state.pendingStraightDrift
        && steeringInput == 0 && chargeJumpInput && accelerating && groundedBefore
        && noCollision && manualDriftMode && (status.bitfield1 & DAMAGE_FLAG) == 0;

    if(state.chargeOnly) {
        if(chargeJumpInput) {
            UpdateStraightCharge(movement, status, state);
            return;
        }
        ReleaseStraightChargeJump(movement, status, state);
        return;
    }

    if(state.blockChargeUntilDriftRelease) {
        if(driftInput) {
            movement.UpdateManualDrift();
            return;
        }
        ResetPlayerDriftState(state);
    }

    if(state.pendingStraightDrift) {
        const bool stillNeutral = steeringInput == 0 && chargeJumpInput && accelerating
            && noCollision && manualDriftMode;
        if(!stillNeutral) {
            ResetPlayerDriftState(state);
            state.blockChargeUntilDriftRelease = driftInput;
            movement.UpdateManualDrift();
            return;
        }

        ++state.neutralStartFrames;
        if(state.neutralStartFrames < NEUTRAL_START_FRAMES) return;

        movement.driftState = 1;
        movement.mtCharge = 0;
        movement.smtCharge = 0;
        BeginPlayerDrift(state, true);
        state.chargeOnly = true;
        UpdateStraightCharge(movement, status, state);
        return;
    }

    if(wasDrifting) {
        if(!state.isDrifting) BeginPlayerDrift(state, state.pendingStraightDrift);
        TrackDrift(movement, state);
    }

    if(startStraightDrift) {
        movement.UpdateManualDrift();
        if((status.bitfield0 & 0x80000) == 0) movement.Hop();
        state.pendingStraightDrift = true;
        state.neutralStartFrames = 1;
        KeepStraightDriftNeutral(movement);
        return;
    }

    movement.UpdateManualDrift();
    bool isDrifting = (status.bitfield0 & 0x8) != 0;
    if(isDrifting) {
        if(!state.isDrifting) BeginPlayerDrift(state, state.pendingStraightDrift);
        TrackDrift(movement, state);
    }
    if(state.isStraight && (state.isDrifting || state.pendingStraightDrift)) {
        KeepStraightDriftNeutral(movement);
    }

    if(state.isDrifting && (!isDrifting || !driftInput)) {
        if(state.isStraight) {
            status.bitfield0 &= ~0x8;
            StartChargeJump(movement, status, state);
        }
        ResetPlayerDriftState(state);
    } else if(isDrifting && state.isStraight) {
        TrackUmtCharge(movement, state);
    } else if(!isDrifting && !state.pendingStraightDrift) {
        ResetPlayerDriftState(state);
    }
}

void ResetChargeJumps() {
    for(int i = 0; i < MAX_KART_PLAYERS; ++i) {
        ResetPlayerDriftState(playerDriftStates[i]);
        playerDriftStates[i].chargeJump = false;
        playerDriftStates[i].chargeJumpAirborne = false;
        playerDriftStates[i].pendingBoostTier = 0;
        playerDriftStates[i].directionOverride = false;
        chargeJumpBoostTiers[i] = 0;
    }
}

RaceLoadHook resetChargeJumps(ResetChargeJumps);

void RestoreDirectionStatus(Kart::Status& status, PlayerDriftState& state) {
    if(!state.directionOverride) return;
    status.bitfield0 = (status.bitfield0 & ~DIRECTION_LOCK_MASK) | state.savedDirectionFlags;
    status.airtime = state.savedAirtime;
    state.directionOverride = false;
}

void UpdateChargeJumpLanding(Kart::Movement& movement, Kart::Status& status, u8 playerId,
    PlayerDriftState& state) {
    if(!state.chargeJump) return;

    if((status.bitfield0 & 0x10) != 0 || (status.bitfield1 & 0x1a) != 0
        || (status.bitfield2 & 0x80c0100) != 0 || (status.bitfield4 & 0x80) != 0) {
        state.chargeJump = false;
        state.chargeJumpAirborne = false;
        state.pendingBoostTier = 0;
        return;
    }

    if((status.bitfield0 & JUMP_PAD_FLAG) != 0 && status.airtime != 0) {
        state.chargeJumpAirborne = true;
    }
    if(state.chargeJumpAirborne && (status.bitfield0 & (GROUND_FLAG | FIRST_GROUND_FLAG))
        == (GROUND_FLAG | FIRST_GROUND_FLAG)) {
        const s16 driftState = movement.driftState;
        const u8 tier = state.pendingBoostTier;
        state.chargeJump = false;
        state.chargeJumpAirborne = false;
        state.pendingBoostTier = 0;
        chargeJumpBoostTiers[playerId] = tier;
        movement.driftState = tier + 1;
        movement.ReleaseMt(1, tier + 1);
        movement.driftState = driftState;
    } else if((status.bitfield0 & JUMP_PAD_FLAG) == 0) {
        state.chargeJump = false;
        state.chargeJumpAirborne = false;
        state.pendingBoostTier = 0;
    }
}

void UpdateChargeJumpDirection(Kart::Movement& movement) {
    const u8 playerId = movement.GetPlayerIdx();
    if(playerId >= MAX_KART_PLAYERS || movement.pointers == nullptr
        || movement.pointers->kartStatus == nullptr) {
        movement.UpdateDir();
        return;
    }

    Kart::Status& status = *movement.pointers->kartStatus;
    PlayerDriftState& state = playerDriftStates[playerId];
    CancelChargeOnDamage(movement, status, playerId, state);
    UpdateChargeJumpLanding(movement, status, playerId, state);
    if(UpdateWallRide(movement)) return;
    if(state.chargeOnly || state.chargeJump) {
        // Let the native direction smoothing follow steering instead of the hop/jump-pad lock.
        state.savedDirectionFlags = status.bitfield0 & DIRECTION_LOCK_MASK;
        state.savedAirtime = status.airtime;
        state.directionOverride = true;
        status.bitfield0 &= ~DIRECTION_LOCK_MASK;
        status.airtime = 0;
    }
    movement.UpdateDir();
    RestoreDirectionStatus(status, state);
}

void TryStartChargeJumpTrick(Kart::Trick& trick, const Vec3& left) {
    const u8 playerId = trick.GetPlayerIdx();
    if(playerId < MAX_KART_PLAYERS && trick.pointers != nullptr
        && trick.pointers->kartStatus != nullptr) {
        RestoreDirectionStatus(*trick.pointers->kartStatus, playerDriftStates[playerId]);
    }
    trick.TryStart(left);
}

int UpdateChargeJumpTurn(Kart::Movement& movement) {
    const u8 playerId = movement.GetPlayerIdx();
    if(playerId >= MAX_KART_PLAYERS || movement.pointers == nullptr
        || movement.pointers->kartStatus == nullptr) return movement.UpdateTurn();

    Kart::Status& status = *movement.pointers->kartStatus;
    const PlayerDriftState& state = playerDriftStates[playerId];
    if((!state.chargeOnly && !state.chargeJump) || (status.bitfield1 & DAMAGE_FLAG) != 0) {
        return movement.UpdateTurn();
    }

    const float stickX = status.stickX;
    status.stickX *= CHARGE_STEERING_FACTOR;
    const int result = movement.UpdateTurn();
    status.stickX = stickX;
    return result;
}

float GetChargeJumpBikeLean(const Kart::MovementBike& movement) {
    const u8 playerId = movement.GetPlayerIdx();
    if(playerId < MAX_KART_PLAYERS) {
        const PlayerDriftState& state = playerDriftStates[playerId];
        const bool chargeJumpAirborne = state.chargeJump
            && movement.pointers != nullptr && movement.pointers->kartStatus != nullptr
            && movement.pointers->kartStatus->airtime != 0;
        if((state.isDrifting && state.isStraight) || state.pendingStraightDrift || chargeJumpAirborne) {
            return 0.0f;
        }
    }
    return movement.leanRot;
}
}//namespace

u8 GetChargeJumpChargeTier(u8 playerId) {
    if(playerId >= MAX_KART_PLAYERS || !playerDriftStates[playerId].chargeOnly) return 0;
    return playerDriftStates[playerId].turboTier;
}

bool IsChargeJumpAirborne(u8 playerId) {
    return playerId < MAX_KART_PLAYERS && playerDriftStates[playerId].chargeJump
        && playerDriftStates[playerId].chargeJumpAirborne;
}

void EndChargeJump(u8 playerId) {
    if(playerId >= MAX_KART_PLAYERS) return;
    playerDriftStates[playerId].chargeJump = false;
    playerDriftStates[playerId].chargeJumpAirborne = false;
    playerDriftStates[playerId].pendingBoostTier = 0;
}

u8 chargeJumpBoostTiers[24];


kmCall(0x80578ddc, UpdateManualDriftWithChargeJump);
kmCall(0x8057931c, UpdateManualDriftWithChargeJump);
kmCall(0x80578da4, UpdateChargeJumpDirection);
kmCall(0x805792dc, UpdateChargeJumpDirection);
kmCall(0x8057a688, TryStartChargeJumpTrick);
kmCall(0x80579300, UpdateChargeJumpTurn);
kmBranch(0x805896bc, GetChargeJumpBikeLean);

}//namespace Race
}//namespace Pulsar