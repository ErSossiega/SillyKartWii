#include <kamek.hpp>
#include <core/rvl/OS/OS.hpp>
#include <core/egg/Thread.hpp>
#include <MarioKartWii/Race/Racedata.hpp>
#include <MarioKartWii/Race/RaceInfo/RaceInfo.hpp>
#include <MarioKartWii/RKSYS/RKSYSMgr.hpp>
#include <Extensions/SP/SaveStateManager.hpp>
#include <IO/IO.hpp>
#include <PulsarSystem.hpp>
#include <Race/Players24/Players24.hpp>
#include <SlotExpansion/CupsConfig.hpp>
#include <SlotExpansion/UI/ExpansionUIMisc.hpp>
#include <Stats/Stats.hpp>
#include <UI/UI.hpp>

namespace Pulsar {
namespace Stats {

struct PendingRace {
    Race race;
    wchar_t trackName[64];
};

static File file __attribute__((aligned(0x20)));
static PendingRace pending;
static IO* io = nullptr;
static bool isLoaded = false;
static bool isDisabled = false;
static bool isRaceRecorded = false;
static volatile bool isSaveQueued = false;
static volatile bool hasPendingRace = false;

static const char mainName[] = "Stats.pul";
static const char backupName[] = "Stats.bak";

static u32 ComputeCRC() {
    return OS::CalcCRC32(file.licenses, sizeof(File) - offsetof(File, licenses));
}

static bool ReadFile(const char* name) {
    char path[IOS::ipcMaxPath];
    snprintf(path, IOS::ipcMaxPath, "%s/%s", System::sInstance->GetModFolder(), name);
    if(!io->OpenFile(path, FILE_MODE_READ)) return false;
    const s32 size = io->Read(sizeof(File), &file);
    io->Close();
    if(size < 0x20 || file.magic != File::fileMagic) return false;
    if(file.version > File::curVersion) {
        isDisabled = true;
        return false;
    }
    return size == sizeof(File) && file.fileSize == sizeof(File) && file.crc32 == ComputeCRC();
}

static void WriteFile(const char* name) {
    char path[IOS::ipcMaxPath];
    snprintf(path, IOS::ipcMaxPath, "%s/%s", System::sInstance->GetModFolder(), name);
    if(!io->OpenFile(path, FILE_MODE_READ_WRITE) && !io->CreateAndOpen(path, FILE_MODE_READ_WRITE)) return;
    io->Overwrite(sizeof(File), &file);
    io->Close();
}

static void Load() {
    isLoaded = true;
    const System* system = System::sInstance;
    const IOType type = IO::sInstance->type;
    io = IO::CreatePrivateInstance(type, system->heap, system->taskThread);
    if(io == nullptr) {
        isDisabled = true;
        return;
    }
    if(ReadFile(mainName) || isDisabled || ReadFile(backupName) || isDisabled) return;
    memset(&file, 0, sizeof(File));
    file.magic = File::fileMagic;
    file.version = File::curVersion;
    file.headerSize = offsetof(File, licenses);
    file.fileSize = sizeof(File);
    file.counts[0] = File::licenseCount;
    file.counts[1] = File::comboCount;
    file.counts[2] = File::trackCount;
    file.counts[3] = File::raceCount;
    file.sizes[0] = sizeof(License);
    file.sizes[1] = sizeof(Combo);
    file.sizes[2] = sizeof(TrackStats);
    file.sizes[3] = sizeof(Race);
    strncpy(file.modFolder, system->GetModFolder(), sizeof(file.modFolder) - 1);
}

static void CopyLicense(License& dest, const RKSYS::LicenseMgr& src) {
    memset(&dest, 0, sizeof(License));
    if(!src.isInitialized) return;
    dest.isUsed = 1;
    memcpy(dest.miiId, &src.createID, sizeof(dest.miiId));
    for(int i = 0; i < 10 && src.miiName[i] != 0; ++i) dest.miiName[i] = src.miiName[i];
    dest.vr = src.vr.points;
    dest.br = src.br.points;
    dest.offlineVSWins = src.offlineVSWins;
    dest.offlineVSLosses = src.offlineVSLosses;
    dest.offlineBattleWins = src.offlineBattleWins;
    dest.offlineBattleLosses = src.offlineBattleLosses;
    dest.onlineVSWins = src.wFCVSWins;
    dest.onlineVSLosses = src.wFCVSLosses;
    dest.onlineBattleWins = src.wFCBattleWins;
    dest.onlineBattleLosses = src.wFCBattleLosses;
    dest.ghostWins = src.ghostRacesWins;
    dest.ghostLosses = src.ghostRacesLosses;
    dest.races = src.totalRacePlayed;
    dest.battles = src.totalBattlePlayed;
    dest.racesOnWheel = src.racesOnWheel;
    dest.battlesOnWheel = src.battlesOnWheel;
    dest.itemHitsDelivered = src.itemHitsDelivered;
    dest.itemHitsReceived = src.itemHitsReceived;
    dest.tricks = src.tricksPerformed;
    dest.firstPlaces = src.times1stPlaceAchieved;
    dest.competitions = src.competitionsEntered;
    dest.distance = src.distanceTravelled;
    dest.distanceInFirst = src.distancetravelledwhilein1stplace;
    dest.distanceInVS = src.distancetravelledonVSRaces;
    memcpy(dest.racesOnCharacter, src.racesOnCharacter, sizeof(dest.racesOnCharacter));
    memcpy(dest.racesOnKart, src.racesOnKart, sizeof(dest.racesOnKart));
    memcpy(dest.racesOnSlot, src.racesOnTrack, sizeof(dest.racesOnSlot));
}

static void AddCombo(const Race& race) {
    for(u32 i = 0; i < File::comboCount; ++i) {
        Combo& combo = file.combos[i];
        if(combo.races == 0) {
            combo.license = race.license;
            combo.character = race.character;
            combo.kart = race.kart;
        }
        else if(combo.license != race.license || combo.character != race.character || combo.kart != race.kart) continue;
        ++combo.races;
        return;
    }
}

static void AddTrack(const Race& race, const wchar_t* name) {
    for(u32 i = 0; i < File::trackCount; ++i) {
        TrackStats& track = file.tracks[i];
        if(track.crc32 == 0) track.crc32 = race.crc32;
        else if(track.crc32 != race.crc32) continue;
        memcpy(track.name, name, sizeof(track.name));
        TrackLicense& stats = track.licenses[race.license];
        const bool isTimeTrial = race.gamemode == MODE_TIME_TRIAL || race.gamemode == MODE_GHOST_RACE;
        if(stats.races < 0xFFFF) ++stats.races;
        if(!isTimeTrial && race.playerCount > 1) {
            if(race.position == 1) ++stats.wins;
            if(race.position <= 3) ++stats.podiums;
            if(stats.bestPosition == 0 || race.position < stats.bestPosition) stats.bestPosition = race.position;
        }
        if(isTimeTrial && race.isFeather) return;
        u32& best = isTimeTrial ? stats.bestTimeTrialMs[race.is200] : stats.bestRaceMs[race.is200];
        if(race.finishTimeMs != 0 && (best == 0 || race.finishTimeMs < best)) best = race.finishTimeMs;
        return;
    }
}

static void SaveTask(void*) {
    isSaveQueued = false;
    if(!isLoaded) Load();
    if(isDisabled) return;
    if(hasPendingRace) {
        AddCombo(pending.race);
        AddTrack(pending.race, pending.trackName);
        file.races[file.totalRaces % File::raceCount] = pending.race;
        ++file.totalRaces;
        hasPendingRace = false;
    }
    const RKSYS::Mgr* rksysMgr = RKSYS::Mgr::sInstance;
    for(u32 i = 0; i < File::licenseCount; ++i) CopyLicense(file.licenses[i], rksysMgr->licenses[i]);
    ++file.saveCount;
    file.lastSave = OS::TicksToSeconds(OS::GetTime());
    file.crc32 = ComputeCRC();
    WriteFile(backupName);
    WriteFile(mainName);
}

static void RequestSave() {
    isSaveQueued = true;
    if(!System::sInstance->taskThread->Request(&SaveTask, static_cast<void*>(nullptr), 0)) isSaveQueued = false;
}

static void CopyTrackName(wchar_t* dest, PulsarId id) {
    memset(dest, 0, sizeof(pending.trackName));
    const wchar_t* src = UI::GetCustomMsg(UI::GetTrackBMGId(id, true));
    if(src == nullptr) return;
    for(int i = 0; i < 63 && *src != 0;) {
        if(*src == 0x1A) {
            src += reinterpret_cast<const u8*>(src)[2] / 2;
            continue;
        }
        dest[i++] = *src++;
    }
}

static bool IsRecordedMode(GameMode mode) {
    return mode == MODE_GRAND_PRIX || mode == MODE_VS_RACE || mode == MODE_TIME_TRIAL || mode == MODE_GHOST_RACE
        || mode == MODE_PRIVATE_VS || mode == MODE_PUBLIC_VS;
}

static void RefreshLicenses() {
    if(isDisabled || isSaveQueued) return;
    if(hasPendingRace) {
        RequestSave();
        return;
    }
    const RKSYS::Mgr* rksysMgr = RKSYS::Mgr::sInstance;
    if(!isLoaded || rksysMgr->curLicenseId >= File::licenseCount) return;
    License current;
    CopyLicense(current, rksysMgr->licenses[rksysMgr->curLicenseId]);
    if(memcmp(&current, &file.licenses[rksysMgr->curLicenseId], sizeof(License)) != 0) RequestSave();
}
static PageLoadHook RefreshLicensesHook(RefreshLicenses);

static void CheckRaceEnd() {
    const Raceinfo* raceinfo = Raceinfo::sInstance;
    if(raceinfo == nullptr) return;
    if(raceinfo->stage < 2) {
        isRaceRecorded = false;
        return;
    }
    const RKSYS::Mgr* rksysMgr = RKSYS::Mgr::sInstance;
    if(isRaceRecorded || hasPendingRace) return;
    const Racedata* racedata = Racedata::sInstance;
    const RacedataScenario& scenario = racedata->racesScenario;
    if(!IsRecordedMode(scenario.settings.gamemode)) return;
    const u32 playerId = racedata->GetPlayerIdOfLocalPlayer(0);
    if(playerId >= 12 || scenario.players[playerId].playerType != PLAYER_REAL_LOCAL) return;
    const RaceinfoPlayer* player = raceinfo->players[playerId];
    if((player->stateFlags & 0x2) == 0) return;
    isRaceRecorded = true;
    if((player->stateFlags & 0x10) != 0 || rksysMgr->curLicenseId >= File::licenseCount || SP::IsRunUsed()) return;

    const RKSYS::LicenseMgr& license = rksysMgr->licenses[rksysMgr->curLicenseId];
    const PulsarId track = CupsConfig::sInstance->GetWinning();
    Race& race = pending.race;
    memset(&race, 0, sizeof(Race));
    race.time = OS::TicksToSeconds(OS::GetTime());
    race.crc32 = CupsConfig::sInstance->GetCRC32(track);
    if(player->raceFinishTime->isActive) {
        race.finishTimeMs = (player->raceFinishTime->minutes * 60 + player->raceFinishTime->seconds) * 1000 + player->raceFinishTime->milliseconds;
    }
    race.framesInFirst = player->framesInFirst;
    race.license = rksysMgr->curLicenseId;
    race.character = scenario.players[playerId].characterId;
    race.kart = scenario.players[playerId].kartId;
    race.position = player->position;
    race.playerCount = Players24::HasExtraRacers() ? Players24::GetRacePlayerCount() : scenario.playerCount;
    race.gamemode = scenario.settings.gamemode;
    race.is200 = System::sInstance->IsContext(PULSAR_200);
    if(race.gamemode == MODE_TIME_TRIAL || race.gamemode == MODE_GHOST_RACE) race.isFeather = System::sInstance->ttMode >= TTMODE_150_FEATHER;
    race.region = *reinterpret_cast<const u8*>(0x80000003);
    race.vr = license.vr.points;
    race.br = license.br.points;
    CopyTrackName(pending.trackName, track);
    hasPendingRace = true;
    RequestSave();
}
static RaceFrameHook CheckRaceEndHook(CheckRaceEnd);

}
}
