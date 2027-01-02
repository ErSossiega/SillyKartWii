#include <MarioKartWii/3D/Camera/RaceCamera.hpp>
#include <MarioKartWii/Input/ControllerHolder.hpp>
#include <MarioKartWii/KCL/KCLManager.hpp>
#include <MarioKartWii/Kart/KartCollision.hpp>
#include <MarioKartWii/Kart/KartPhysics.hpp>
#include <MarioKartWii/Kart/KartPointers.hpp>
#include <MarioKartWii/Kart/KartStatus.hpp>
#include <MarioKartWii/Kart/KartWheel.hpp>
#include <MarioKartWii/Race/RaceInfo/RaceInfo.hpp>
#include <PulsarSystem.hpp>
#include <Race/ChargeJumps.hpp>
#include <Race/WallRide.hpp>
#include <Settings/Settings.hpp>
#include <Settings/SettingsParam.hpp>
#include <include/c_string.h>

namespace Pulsar {
namespace Race {

namespace {
enum { MAX_KART_PLAYERS = 24 };

const u8 RIDE_FRAMES = 72;
const u8 SLIDE_FRAMES = 28;
const u8 GRACE_FRAMES = 7;
const u8 HOP_FRAMES = 56;
const u8 DEPARTURE_FRAMES = 7;
const u8 CREST_DEPARTURE_FRAMES = 12;
const u8 SETTLE_FRAMES = 4;

const float STAND_OFF = 75.0f;
const float WALL_REACH = 160.0f;
const float ATTACH_DISTANCE = 125.0f;
const float MAX_WALL_SLOPE = 0.35f;
const float MAX_SLIDE_SPEED = 26.0f;
const float SEAT_REACH = 230.0f;
const float SEAT_TRAVEL = 8.0f;
const float WHEEL_DROP_PER_FRAME = 5.0f;
const float CAMERA_TILT = 0.7f;
const float CAMERA_TILT_RATE = 0.12f;

const u32 WALL_TYPES = KCL_BITFIELD_WALL | KCL_BITFIELD_WALL_3;
const u32 BLOCKING_WALL_TYPES = WALL_TYPES | KCL_BITFIELD_PLAYER_ONLY_WALL;
const u32 ALL_WALL_TYPES = 0xD010F000;
const u32 FLOOR_TYPES = 0x20E80FFF;
const u32 DRIVER_FLOOR_TYPES = 0x20E80DFF;

const u32 OOB_FLAG = 0x10;
const u32 ANY_WHEEL_FLAG = 0x800;
const u32 STICKY_ROAD_FLAG = 0x10000;
const u32 GROUND_FLAG = 0x40000;
const u32 HOP_FLAG = 0x80000;
const u32 JUMP_PAD_FLAG = 0x40000000;
const u32 TRICK_START_FLAG = 0x20;
const u32 TRICK_FLAG = 0x40;
const u32 GROUND_DIRECTION_FLAG = 0x20000000;
const u32 BLOCKED_FLAGS1 = 0x1 | 0x2 | 0x8 | 0x10 | 0x400;
const u32 BLOCKED_FLAGS2 = 0x2000 | 0x800000 | 0x8000000;
const u32 CPU_FLAG = 0x1;
const u32 REAL_LOCAL_FLAG = 0x2;
const u16 DRIFT_ACTION = 0x8;

struct WallRideState {
    u8 rideFrames;
    u8 graceFrames;
    u8 hopFrames;
    u8 landingFrames;
    u8 departureFrames;
    Vec normal;
};

struct CameraTilt {
    float x;
    float z;
};

WallRideState wallRideStates[MAX_KART_PLAYERS];
CameraTilt cameraTilts[MAX_KART_PLAYERS];
const WallRideState* bodyState;
bool hitCeiling;

float Clamp(float value, float min, float max) {
    return value < min ? min : (value > max ? max : value);
}

float Dot(const Vec& a, const Vec& b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

void SetVec(Vec& dest, float x, float y, float z) {
    dest.x = x;
    dest.y = y;
    dest.z = z;
}

void BlendTowards(Vec3& dest, const Vec& target, float rate) {
    dest.x += (target.x - dest.x) * rate;
    dest.y += (target.y - dest.y) * rate;
    dest.z += (target.z - dest.z) * rate;
    dest.Normalize();
}

Vec3 GetHorizontalNormal(const Vec& normal) {
    Vec3 away(normal.x, 0.0f, normal.z);
    away.Normalize();
    return away;
}

bool IsKartOnWall(const Kart::Physics& physics, const Vec& normal) {
    Vec3 kartUp;
    const_cast<Quat&>(physics.fullRot).RotateVector(Vec3(0.0f, 1.0f, 0.0f), kartUp);
    return Dot(kartUp, normal) > 0.93f;
}

void MoveFromWall(Kart::Physics& physics, const Vec& normal, float distance) {
    const Vec3 away = GetHorizontalNormal(normal);
    const float scaled = distance / Dot(away, normal);
    physics.position.x += away.x * scaled;
    physics.position.z += away.z * scaled;
}

bool FindCourseCollision(const Vec3& position, float radius, u32 types, CollisionInfo& info) {
    memset(&info, 0, sizeof(CollisionInfo));
    info.minDistToFloorTri = -1.0f;
    info.minDistToWallTri = -1.0f;
    KCLManager* course = KCLManager::sInstance;
    return course != nullptr && course->IsColliding(nullptr, position, KCLManager::infinitePos,
        static_cast<KCLBitfield>(types), &info, nullptr, 1.0f, radius);
}

bool CanWallRide(const Kart::Status& status) {
    return (status.bitfield4 & (REAL_LOCAL_FLAG | CPU_FLAG)) == REAL_LOCAL_FLAG
        && (status.bitfield0 & OOB_FLAG) == 0 && (status.bitfield1 & BLOCKED_FLAGS1) == 0
        && (status.bitfield2 & BLOCKED_FLAGS2) == 0 && Raceinfo::sInstance->IsAtLeastStage(RACESTAGE_RACE);
}

void SetTravelDirection(Kart::Movement& movement, Kart::Status& status, const Vec3& dir) {
    movement.dir = dir;
    movement.vel1Dir = dir;
    movement.unknown_0x80 = dir;
    SetVec(movement.dirDiff, 0.0f, 0.0f, 0.0f);
    status.bitfield1 &= ~GROUND_DIRECTION_FLAG;
}

void UpdateContact(Kart::Movement& movement, Kart::Status& status, Kart::Physics& physics, WallRideState& state) {
    CollisionInfo wall;
    if(!FindCourseCollision(physics.position, WALL_REACH, WALL_TYPES, wall) || wall.minDistToWallTri <= 0.0f) return;

    const Vec3& normal = wall.dirToClosestWallTri;
    if(normal.y < -MAX_WALL_SLOPE || normal.y > MAX_WALL_SLOPE) return;

    const float distance = WALL_REACH - wall.minDistToWallTri;
    Vec3 forward = movement.dir;
    if(state.rideFrames != 0) {
        if(Dot(normal, state.normal) <= 0.75f) return;
    } else {
        SetVec(forward, movement.vel1Dir.x * movement.engineSpeed + physics.speed0.x, 0.0f,
            movement.vel1Dir.z * movement.engineSpeed + physics.speed0.z);
        forward.Normalize();
        if(distance > ATTACH_DISTANCE || Dot(forward, normal) >= -0.15f) return;

        EndChargeJump(movement.GetPlayerIdx());
        if((status.bitfield1 & TRICK_FLAG) != 0) movement.trick->End();
        status.bitfield0 &= ~(HOP_FLAG | JUMP_PAD_FLAG);
        movement.jumpPadMinSpeed = 0.0f;
        SetVec(physics.speed0, 0.0f, 0.0f, 0.0f);
        state.rideFrames = RIDE_FRAMES;
        state.hopFrames = 0;
        state.landingFrames = 0;
    }

    state.graceFrames = GRACE_FRAMES;
    state.normal = normal;

    Vec3 tangent(normal.z, 0.0f, -normal.x);
    if(Dot(tangent, forward) < 0.0f) SetVec(tangent, -tangent.x, 0.0f, -tangent.z);
    tangent.Normalize();
    SetTravelDirection(movement, status, tangent);

    if(!IsKartOnWall(physics, normal)) MoveFromWall(physics, normal, Clamp(STAND_OFF - distance, -24.0f, 24.0f));
}

float& GetWheelTravel(Kart::WheelPhysics& wheel) {
    return *reinterpret_cast<float*>(reinterpret_cast<u8*>(&wheel) + 0x44);
}

const Vec& GetWheelEdge(const Kart::WheelPhysics& wheel) {
    return *reinterpret_cast<const Vec*>(reinterpret_cast<const u8*>(&wheel) + 0x60);
}

void SeatWheels(const Kart::Pointers& pointers, const Vec3& lastPosition, Kart::Physics& physics, const WallRideState& state) {
    CollisionInfo wall;
    if(!IsKartOnWall(physics, state.normal) || !FindCourseCollision(physics.position, SEAT_REACH, WALL_TYPES, wall)
        || wall.minDistToWallTri <= 0.0f || Dot(wall.dirToClosestWallTri, state.normal) <= 0.94f) return;

    const Vec3& normal = wall.dirToClosestWallTri;
    const u16 wheelCount = pointers.values->wheelCount0;
    float reaches[4];
    float longestReach = 0.0f;
    for(u16 i = 0; i < wheelCount && i < 4; ++i) {
        Kart::WheelPhysics& wheel = *pointers.wheels[i]->wheelPhysics;
        const Vec& edge = GetWheelEdge(wheel);
        reaches[i] = Dot(lastPosition, normal) - Dot(edge, normal) - GetWheelTravel(wheel);
        if(reaches[i] > longestReach) longestReach = reaches[i];
    }

    const float distance = SEAT_REACH - wall.minDistToWallTri;
    const float correction = Clamp(longestReach + SEAT_TRAVEL - distance, -42.0f, 42.0f);
    MoveFromWall(physics, normal, correction);
    for(u16 i = 0; i < wheelCount && i < 4; ++i) {
        GetWheelTravel(*pointers.wheels[i]->wheelPhysics) = distance + correction - reaches[i] - WHEEL_DROP_PER_FRAME;
    }
}

bool IsAtWallTop(const Vec3& position, const Vec& normal) {
    CollisionInfo info;
    const Vec3 ledge(position.x - normal.x * 215.0f, position.y - normal.y * 215.0f, position.z - normal.z * 215.0f);
    if(!FindCourseCollision(ledge, 205.0f, DRIVER_FLOOR_TYPES, info) || info.dirToClosestFloorTri.y <= 0.65f
        || info.minDistToFloorTri <= 0.0f || info.minDistToFloorTri >= 135.0f) return false;

    const Vec3 above(position.x - normal.x * 105.0f, position.y - normal.y * 105.0f + 105.0f,
        position.z - normal.z * 105.0f);
    return !FindCourseCollision(above, 130.0f, BLOCKING_WALL_TYPES, info);
}

void JumpOffWall(Kart::Movement& movement, Kart::Status& status, Kart::Physics& physics, WallRideState& state,
    const Vec3& away) {
    movement.Hop();
    const float lift = movement.hopVelY * 2.35f + 7.0f;
    movement.hopVelY = 0.0f;
    movement.hopGravity = 0.0f;
    SetVec(movement.hopUp, 0.0f, 1.0f, 0.0f);
    movement.hopDir = movement.dir;
    state.hopFrames = HOP_FRAMES;
    SetVec(physics.speed0, away.x * 26.0f, lift, away.z * 26.0f);

    // Reset camera orientation before trick so camera follows properly
    SetVec(movement.up, 0.0f, 1.0f, 0.0f);
    SetVec(movement.smoothedUp, 0.0f, 1.0f, 0.0f);

    if(movement.trick->nextTimer <= 0) movement.trick->nextDirection = 1;
    status.bitfield1 |= TRICK_START_FLAG;
    movement.trick->TryStart(Vec3(movement.dir.z, 0.0f, -movement.dir.x));
}

void LeaveWall(Kart::Movement& movement, Kart::Status& status, Kart::Physics& physics, WallRideState& state,
    bool crest, bool jumpOff, bool reachedRoad) {
    const Vec3 away = GetHorizontalNormal(state.normal);
    state.rideFrames = 0;
    state.landingFrames = HOP_FRAMES;
    state.departureFrames = crest ? CREST_DEPARTURE_FRAMES : DEPARTURE_FRAMES;

    SetVec(movement.up, 0.0f, 1.0f, 0.0f);
    BlendTowards(movement.smoothedUp, movement.up, crest ? 1.0f : 0.22f);

    if(crest) {
        SetVec(physics.speed0, away.x * -28.0f, 10.0f, away.z * -28.0f);
    } else if(jumpOff) {
        JumpOffWall(movement, status, physics, state, away);
    } else {
        const float fall = reachedRoad || physics.speed0.y > 0.0f ? 0.0f : physics.speed0.y;
        SetVec(physics.speed0, away.x * 9.0f, fall, away.z * 9.0f);
    }
}

float GetSlideSpeed(float alongWall, u8 rideFrames, float previous) {
    float passive = 0.0f;
    if(rideFrames < SLIDE_FRAMES) {
        const float progress = static_cast<float>(SLIDE_FRAMES - rideFrames) / SLIDE_FRAMES;
        passive = -9.0f * progress * progress;
    }
    const float strength = alongWall < 0.0f ? -alongWall : alongWall;
    const float target = MAX_SLIDE_SPEED * alongWall + passive * (1.0f - strength);
    return previous + (target - previous) * 0.3f;
}

void UpdateRide(Kart::Movement& movement, Kart::Status& status, Kart::Physics& physics, WallRideState& state) {
    const Input::ControllerHolder& controller = movement.GetControllerHolder();
    const bool jumpOff = (controller.inputStates[0].buttonActions & DRIFT_ACTION) != 0
        && (controller.inputStates[1].buttonActions & DRIFT_ACTION) == 0;
    const bool reachedRoad = (status.bitfield0 & GROUND_FLAG) != 0 && (status.bitfield0 & ANY_WHEEL_FLAG) != 0
        && physics.speed.y < -2.0f;

    const float wallSide = movement.dir.z * state.normal.x - movement.dir.x * state.normal.z < 0.0f ? -1.0f : 1.0f;
    const float alongWall = status.stickY > 0.35f ? 1.0f : status.stickX * wallSide;
    const bool climb = alongWall > 0.7f;
    if(climb && state.rideFrames <= 3) state.rideFrames = 6;
    --state.rideFrames;
    --state.graceFrames;

    const bool crest = climb && !jumpOff && !reachedRoad && physics.speed.y > 0.0f
        && IsAtWallTop(physics.position, state.normal);
    if(crest || jumpOff || reachedRoad || state.rideFrames == 0 || state.graceFrames == 0) {
        LeaveWall(movement, status, physics, state, crest, jumpOff, reachedRoad);
        return;
    }

    if(state.rideFrames % 3 == 0) UpdateContact(movement, status, physics, state);

    const Vec& normal = state.normal;
    Vec3 upWall(-normal.x * normal.y, 1.0f - normal.y * normal.y, -normal.z * normal.y);
    upWall.Normalize();
    const float slide = GetSlideSpeed(alongWall, state.rideFrames, Dot(physics.speed0, upWall));
    SetVec(physics.speed0, upWall.x * slide, upWall.y * slide, upWall.z * slide);
    SetVec(physics.normalAcceleration, 0.0f, 0.0f, 0.0f);
    physics.gravity = 0.0f;
    physics.stabilizationFactor = 0.3f;

    status.bitfield0 &= ~STICKY_ROAD_FLAG;
    SetTravelDirection(movement, status, movement.dir);
    SetVec(movement.up, normal.x, normal.y, normal.z);
    BlendTowards(movement.smoothedUp, normal, 0.28f);
    movement.boost.Activate(0, 6);
}

void UpdateWallHop(Kart::Movement& movement, Kart::Status& status, const Kart::Physics& physics, WallRideState& state) {
    const bool landed = (status.bitfield0 & ANY_WHEEL_FLAG) != 0 && state.hopFrames < HOP_FRAMES - 2
        && physics.speed0.y <= 0.0f;
    --state.hopFrames;
    if(landed || state.hopFrames == 0) {
        state.hopFrames = 0;
        status.bitfield0 &= ~HOP_FLAG;
        return;
    }
    SetTravelDirection(movement, status, movement.hopDir);
    SetVec(movement.up, 0.0f, 1.0f, 0.0f);
    BlendTowards(movement.smoothedUp, movement.up, 0.22f);
}

bool IsTriangleIgnored(const KCLController* controller, const Vec3& normal, u16 flag) {
    const u32 type = 1 << (flag & 0x1F);
    const bool riding = bodyState->rideFrames != 0;
    if((type & FLOOR_TYPES) != 0) return riding || bodyState->landingFrames != 0;
    if(controller != KCLManager::sInstance->handler) return false;
    if((type & WALL_TYPES) != 0 && (riding || bodyState->departureFrames != 0)
        && Dot(normal, bodyState->normal) > 0.94f) return true;
    if((type & ALL_WALL_TYPES) != 0 && !riding && bodyState->landingFrames != 0 && normal.y < -0.45f) hitCeiling = true;
    return false;
}

typedef bool (KCLController::*TriangleCheck)(float*, Vec3*, u16*);

bool FindNextTriangle(KCLController* controller, float* distance, Vec3* normal, u16* flag) {
    register const TriangleCheck* check;
    asm(mr check, r12;);
    while((controller->*(*check))(distance, normal, flag)) {
        if(bodyState == nullptr || !IsTriangleIgnored(controller, *normal, *flag)) return true;
    }
    return false;
}
kmCall(0x807c397c, FindNextTriangle);

void UpdateBodyCollisions(Kart::Collision& collision) {
    const u8 playerId = collision.GetPlayerIdx();
    if(playerId >= MAX_KART_PLAYERS) {
        collision.UpdateCollisions();
        return;
    }

    WallRideState& state = wallRideStates[playerId];
    Kart::Movement& movement = *collision.pointers->kartMovement;
    Kart::Status& status = *collision.pointers->kartStatus;
    Kart::PhysicsHolder& physicsHolder = collision.GetPhysicsHolder();
    Kart::Physics& physics = *physicsHolder.physics;
    if(IsWallRideEnabled() && state.rideFrames == 0 && state.departureFrames == 0 && (status.bitfield0 & GROUND_FLAG) == 0
        && ((status.bitfield1 & TRICK_FLAG) != 0 || IsChargeJumpAirborne(playerId))
        && movement.engineSpeed > 5.0f && CanWallRide(status)) {
        UpdateContact(movement, status, physics, state);
    }

    hitCeiling = false;
    if(state.rideFrames != 0 || state.landingFrames != 0 || state.departureFrames != 0) bodyState = &state;
    collision.UpdateCollisions();
    bodyState = nullptr;

    if(state.rideFrames != 0) SeatWheels(*collision.pointers, physicsHolder.position, physics, state);
    if(hitCeiling) {
        state.landingFrames = 0;
        if(physics.speed0.y > 0.0f) physics.speed0.y = 0.0f;
    }
}
kmCall(0x805971c8, UpdateBodyCollisions);

void TurnTowards(Quat& rotation, const Vec3& axis, const Vec& target) {
    Vec3 from, to;
    rotation.RotateVector(axis, from);
    to = from;
    BlendTowards(to, target, 0.3f);
    Quat turn;
    turn.MakeVectorRotation(from, to);
    const Quat old = rotation;
    rotation.x = turn.w * old.x + turn.x * old.w + turn.y * old.z - turn.z * old.y;
    rotation.y = turn.w * old.y + turn.y * old.w + turn.z * old.x - turn.x * old.z;
    rotation.z = turn.w * old.z + turn.z * old.w + turn.x * old.y - turn.y * old.x;
    rotation.w = turn.w * old.w - turn.x * old.x - turn.y * old.y - turn.z * old.z;
}

void UpdateRotationWithWallRide(Kart::Movement& movement) {
    if(!IsWallRideActive(movement.GetPlayerIdx())) {
        movement.UpdateRotation();
        return;
    }
    Kart::Physics& physics = *movement.GetPhysicsHolder().physics;
    TurnTowards(physics.mainRot, Vec3(0.0f, 0.0f, 1.0f), movement.dir);
    TurnTowards(physics.mainRot, Vec3(0.0f, 1.0f, 0.0f), movement.smoothedUp);
    SetVec(*reinterpret_cast<Vec*>(&physics.speed1Adj.y), movement.up.x, movement.up.y, movement.up.z);
}
kmCall(0x8057993c, UpdateRotationWithWallRide);

void UpdateCameraWithWallRide(RaceCamera& camera) {
    if(camera.playerId < MAX_KART_PLAYERS) {
        const WallRideState& state = wallRideStates[camera.playerId];
        CameraTilt& tilt = cameraTilts[camera.playerId];
        const float strength = state.rideFrames != 0 ? CAMERA_TILT : 0.0f;
        tilt.x += (state.normal.x * strength - tilt.x) * CAMERA_TILT_RATE;
        tilt.z += (state.normal.z * strength - tilt.z) * CAMERA_TILT_RATE;
        SetVec(camera.targetDir, tilt.x, 1.0f, tilt.z);
        camera.targetDir.Normalize();
    }
    camera.DoUpdateMatrix();
}
kmCall(0x805a2acc, UpdateCameraWithWallRide);

void ResetAllWallRides() {
    memset(wallRideStates, 0, sizeof(wallRideStates));
    memset(cameraTilts, 0, sizeof(cameraTilts));
}
RaceLoadHook resetWallRides(ResetAllWallRides);
}//namespace

void ResetWallRide(u8 playerId) {
    if(playerId < MAX_KART_PLAYERS) memset(&wallRideStates[playerId], 0, sizeof(WallRideState));
}

bool IsWallRideActive(u8 playerId) {
    return playerId < MAX_KART_PLAYERS
        && (wallRideStates[playerId].rideFrames != 0 || wallRideStates[playerId].hopFrames != 0);
}

bool UpdateWallRide(Kart::Movement& movement) {
    const u8 playerId = movement.GetPlayerIdx();
    WallRideState& state = wallRideStates[playerId];
    Kart::Status& status = *movement.pointers->kartStatus;
    if(!CanWallRide(status) || !IsWallRideEnabled()) {
        if(state.hopFrames != 0) status.bitfield0 &= ~HOP_FLAG;
        ResetWallRide(playerId);
        return false;
    }

    Kart::Physics& physics = *movement.GetPhysicsHolder().physics;
    if(state.departureFrames != 0) --state.departureFrames;
    if(state.landingFrames != 0) {
        --state.landingFrames;
        if((status.bitfield0 & GROUND_FLAG) != 0 && physics.speed0.y <= 0.0f && state.landingFrames > SETTLE_FRAMES) {
            state.landingFrames = SETTLE_FRAMES;
        }
    }

    if(state.rideFrames != 0) UpdateRide(movement, status, physics, state);
    else if(state.hopFrames != 0) UpdateWallHop(movement, status, physics, state);
    return IsWallRideActive(playerId);
}

bool IsWallRideEnabled() {
    return true;
}

}//namespace Race
}//namespace Pulsar