#include <Extensions/ItemExpansion/FrenzyMode.hpp>
#include <MarioKartWii/Item/ItemManager.hpp>
#include <MarioKartWii/System/Random.hpp>
#include <MarioKartWii/Kart/KartManager.hpp>
#include <MarioKartWii/Kart/KartMovement.hpp>
#include <MarioKartWii/Kart/KartLink.hpp>
#include <MarioKartWii/Kart/KartSub.hpp>
#include <MarioKartWii/Kart/KartPhysics.hpp>
#include <MarioKartWii/Race/RaceData.hpp>
#include <SillyKartWii.hpp>
#include <core/rvl/os/OS.hpp>

extern u8 REGION;

namespace Pulsar {
namespace Race {

FrenzyManager* FrenzyManager::sInstance = nullptr;

FrenzyManager* FrenzyManager::CreateInstance() {
    if (!sInstance) {
        sInstance = new FrenzyManager();
    }
    return sInstance;
}

void FrenzyManager::DestroyInstance() {
    if (sInstance) {
        delete sInstance;
        sInstance = nullptr;
    }
}

FrenzyManager::FrenzyManager() {
    Reset();
}

u8 FrenzyManager::GetFrenzyProbabilityPlayer() const {
    const Racedata* racedata = Racedata::sInstance;
    if (racedata) {
        u8 playerCount = racedata->racesScenario.playerCount;
        return (playerCount > 12) ? FRENZY_PROBABILITY_PLAYER_24 : FRENZY_PROBABILITY_PLAYER_12;
    }
    return FRENZY_PROBABILITY_PLAYER_12;
}

u8 FrenzyManager::GetFrenzyProbabilityCPU() const {
    const Racedata* racedata = Racedata::sInstance;
    if (racedata) {
        u8 playerCount = racedata->racesScenario.playerCount;
        return (playerCount > 12) ? FRENZY_PROBABILITY_CPU_24 : FRENZY_PROBABILITY_CPU_12;
    }
    return FRENZY_PROBABILITY_CPU_12;
}

u8 FrenzyManager::GetMaxSimultaneousFrenzies() const {
    const Racedata* racedata = Racedata::sInstance;
    if (racedata) {
        u8 playerCount = racedata->racesScenario.playerCount;
        return (playerCount > 12) ? MAX_SIMULTANEOUS_FRENZIES_24 : MAX_SIMULTANEOUS_FRENZIES_12;
    }
    return MAX_SIMULTANEOUS_FRENZIES_12;
}

void FrenzyManager::Reset() {
    for (u8 i = 0; i < 24; i++) {
        playerFrenzies[i].Reset(true);
    }
}

bool FrenzyManager::CanItemBeFrenzied(ItemId item) const {
    // Blacklist is currently empty (size = 0), so this loop never executes
    for (u32 i = 0; i < 0; i++) {
        if (item == FRENZY_BLACKLIST[i]) {
            return false;
        }
    }
    
    if (item >= ITEM_NONE || item < GREEN_SHELL) {
        return false;
    }
    
    return true;
}

u8 FrenzyManager::GetActiveFrenzyCount() const {
    u8 count = 0;
    for (u8 i = 0; i < 24; i++) {
        if (playerFrenzies[i].frenzyFrames > 0) {
            count++;
        }
    }
    return count;
}

bool FrenzyManager::ShouldActivateFrenzy(u8 playerId, bool isHuman) {
    const Racedata* racedata = Racedata::sInstance;
    if (racedata) {
        const GameMode mode = racedata->racesScenario.settings.gamemode;
        
        if (mode == MODE_TIME_TRIAL || mode == MODE_GHOST_RACE) {
            return false;
        }
        
        if (mode == MODE_BATTLE || mode == MODE_PUBLIC_BATTLE || mode == MODE_PRIVATE_BATTLE) {
            return false;
        }
    }
    
    if (U16_FREE_ROAM != 0x0000) {
        return false;
    }
    
    FrenzyInfo& info = playerFrenzies[playerId];
    
    if (info.forceNextFrenzy) {
        return true;
    }
    
    if (info.totalFrenziesUsed >= MAX_FRENZIES_PER_PLAYER) {
        return false;
    }
    
    if (GetActiveFrenzyCount() >= GetMaxSimultaneousFrenzies()) {
        return false;
    }
    
    Random random;
    u8 threshold = isHuman ? GetFrenzyProbabilityPlayer() : GetFrenzyProbabilityCPU();
    u32 roll = random.NextLimited(100);
    
    return roll < threshold;
}

void FrenzyManager::OnItemBoxHit(u8 playerId) {
    if (playerId >= 24) return;
    
    if (playerFrenzies[playerId].frenzyFrames > 0) {
        return;
    }
    
    Item::Manager* mgr = Item::Manager::sInstance;
    if (!mgr || !mgr->players) {
        return;
    }
    
    Item::Player* itemPlayer = &mgr->players[playerId];
    bool isHuman = itemPlayer->isHuman;
    
    if (ShouldActivateFrenzy(playerId, isHuman)) {
        playerFrenzies[playerId].nextItemIsFrenzy = true;
    }
}

void FrenzyManager::OnItemDecided(u8 playerId, ItemId decidedItem) {
    if (playerId >= 24) return;
    
    FrenzyInfo& info = playerFrenzies[playerId];
    
    if (info.nextItemIsFrenzy) {
        if (CanItemBeFrenzied(decidedItem)) {
            info.nextItemIsFrenzy = false;
            info.forceNextFrenzy = false;
            StartFrenzy(playerId, decidedItem);
        } else {
            info.nextItemIsFrenzy = false;
            info.forceNextFrenzy = true;
        }
    }
}

void FrenzyManager::StartFrenzy(u8 playerId, ItemId item) {
    FrenzyInfo& info = playerFrenzies[playerId];
    
    info.frenzyFrames = FRENZY_DURATION;
    info.frenzyItem = item;
    info.totalFrenziesUsed++;
    
    Item::Manager* mgr = Item::Manager::sInstance;
    Kart::Manager* kartMgr = Kart::Manager::sInstance;
    if (mgr && mgr->players) {
        Item::Player* itemPlayer = &mgr->players[playerId];
        itemPlayer->UseStar();
        
        if (kartMgr && kartMgr->players[playerId]) {
            Kart::Link* kartLink = kartMgr->players[playerId];
            Kart::Movement& movement = kartLink->GetMovement();
            movement.starTimer = 540;
        }
    }
}

void FrenzyManager::GiveFrenzyItem(u8 playerId, Item::Player* itemPlayer) {
    if (!itemPlayer) return;
    
    FrenzyInfo& info = playerFrenzies[playerId];
    
    itemPlayer->inventory.SetItem(info.frenzyItem, false);
}

void FrenzyManager::UpdatePlayer(u8 playerId, Item::Player* itemPlayer, Kart::Link* kartLink) {
    if (playerId >= 24 || !itemPlayer) return;
    
    FrenzyInfo& info = playerFrenzies[playerId];
    
    if (info.frenzyFrames == 0) {
        return;
    }
    
    // Check if player is out of bounds (respawning) and end frenzy
    if (kartLink) {
        const Kart::Sub& sub = kartLink->GetSub();
        if (sub.kartStatus) {
            // Check OOB bitfield (0x10 = bit 4 = oob, before being respawned)
            if (sub.kartStatus->bitfield0 & 0x10) {
                // Player is OOB, end frenzy immediately
                info.frenzyFrames = 0;
                itemPlayer->inventory.currentItemId = ITEM_NONE;
                itemPlayer->inventory.currentItemCount = 0;
                return;
            }
        }
    }
    
    info.frenzyFrames--;
    
    if (info.frenzyFrames == 0) {
        itemPlayer->inventory.currentItemId = ITEM_NONE;
        itemPlayer->inventory.currentItemCount = 0;
        return;
    }
    
    if (kartLink) {
        Kart::PhysicsHolder& physicsHolder = kartLink->GetPhysicsHolder();
        if (physicsHolder.speed.y > 0.0f) {
            physicsHolder.speed.y = 0.0f;
        }
    }
    
    if (itemPlayer->inventory.currentItemId == ITEM_NONE && 
        !itemPlayer->roulette.isTheRouletteSpinning) {
        
        GiveFrenzyItem(playerId, itemPlayer);
    }
}

static ItemId lastPlayerItems[24] = {ITEM_NONE, ITEM_NONE, ITEM_NONE, ITEM_NONE, 
                                     ITEM_NONE, ITEM_NONE, ITEM_NONE, ITEM_NONE,
                                     ITEM_NONE, ITEM_NONE, ITEM_NONE, ITEM_NONE,
                                     ITEM_NONE, ITEM_NONE, ITEM_NONE, ITEM_NONE,
                                     ITEM_NONE, ITEM_NONE, ITEM_NONE, ITEM_NONE,
                                     ITEM_NONE, ITEM_NONE, ITEM_NONE, ITEM_NONE};
static bool lastRouletteStates[24] = {false, false, false, false,
                                      false, false, false, false,
                                      false, false, false, false,
                                      false, false, false, false,
                                      false, false, false, false,
                                      false, false, false, false};

static void FrenzyFrameUpdate() {
    Item::Manager* mgr = Item::Manager::sInstance;
    Kart::Manager* kartMgr = Kart::Manager::sInstance;
    const Racedata* racedata = Racedata::sInstance;
    FrenzyManager* frenzyMgr = FrenzyManager::sInstance;
    if (!mgr || !mgr->players || !kartMgr || !frenzyMgr || !racedata) return;
    
    // Fix: only loop through actual players in the race, not always 24
    u8 playerCount = racedata->racesScenario.playerCount;
    
    for (u8 i = 0; i < playerCount; i++) {
        Item::Player* itemPlayer = &mgr->players[i];
        if (!itemPlayer) continue;
        
        Kart::Link* kartLink = kartMgr->players[i];
        
        frenzyMgr->UpdatePlayer(i, itemPlayer, kartLink);
        
        // Per-player trick-anywhere: set boostRampEnabled on each player's Trick object
        if (kartLink && frenzyMgr->IsFrenzyActive(i)) {
            Kart::Trick& trick = kartLink->GetTrick();
            trick.boostRampEnabled = true;
        }
        
        bool isSpinning = itemPlayer->roulette.isTheRouletteSpinning;
        if (isSpinning && !lastRouletteStates[i]) {
            frenzyMgr->OnItemBoxHit(i);
        }
        lastRouletteStates[i] = isSpinning;
        
        ItemId inventoryItem = itemPlayer->inventory.currentItemId;
        
        if (inventoryItem != ITEM_NONE && inventoryItem != lastPlayerItems[i]) {
            frenzyMgr->OnItemDecided(i, inventoryItem);
            lastPlayerItems[i] = inventoryItem;
        }
        
        if (inventoryItem == ITEM_NONE) {
            lastPlayerItems[i] = ITEM_NONE;
        }
    }
}

RaceFrameHook FrenzyUpdate(FrenzyFrameUpdate);

static void CreateFrenzyManager() {
    FrenzyManager::CreateInstance();
}

static void ResetFrenzyOnStart() {
    if (FrenzyManager::sInstance) {
        FrenzyManager::sInstance->Reset();
    }
}

BootHook CreateFrenzyOnBoot(CreateFrenzyManager, 5);
RaceLoadHook ResetFrenzyOnLoad(ResetFrenzyOnStart);

} // namespace Race
} // namespace Pulsar
