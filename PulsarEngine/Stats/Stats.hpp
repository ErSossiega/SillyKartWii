#ifndef _PUL_STATS_
#define _PUL_STATS_
#include <kamek.hpp>

namespace Pulsar {
namespace Stats {

struct License {
    u32 isUsed;
    u8 miiId[8];
    u16 vr;
    u16 br;
    wchar_t miiName[12];
    u32 offlineVSWins;
    u32 offlineVSLosses;
    u32 offlineBattleWins;
    u32 offlineBattleLosses;
    u32 onlineVSWins;
    u32 onlineVSLosses;
    u32 onlineBattleWins;
    u32 onlineBattleLosses;
    u32 ghostWins;
    u32 ghostLosses;
    u32 races;
    u32 battles;
    u32 racesOnWheel;
    u32 battlesOnWheel;
    u32 itemHitsDelivered;
    u32 itemHitsReceived;
    u32 tricks;
    u32 firstPlaces;
    u32 competitions;
    float distance;
    float distanceInFirst;
    float distanceInVS;
    u16 racesOnCharacter[25];
    u16 racesOnKart[36];
    u16 racesOnSlot[42];
    u8 reserved[18];
};
size_assert(License, 0x160);

struct Combo {
    u8 license;
    u8 character;
    u8 kart;
    u8 reserved;
    u32 races;
};
size_assert(Combo, 0x8);

struct TrackLicense {
    u16 races;
    u16 wins;
    u16 podiums;
    u8 bestPosition;
    u8 reserved;
    u32 bestRaceMs[2];
    u32 bestTimeTrialMs[2];
};
size_assert(TrackLicense, 0x18);

struct TrackStats {
    u32 crc32;
    wchar_t name[64];
    TrackLicense licenses[4];
};
size_assert(TrackStats, 0xE4);

struct Race {
    u32 time;
    u32 crc32;
    u32 finishTimeMs;
    u32 framesInFirst;
    u8 license;
    u8 character;
    u8 kart;
    u8 position;
    u8 playerCount;
    u8 gamemode;
    u8 is200;
    u8 region;
    u16 vr;
    u16 br;
    u8 isFeather;
    u8 reserved[3];
};
size_assert(Race, 0x20);

struct File {
    static const u32 fileMagic = 'PSTA';
    static const u16 curVersion = 1;
    static const u32 licenseCount = 4;
    static const u32 comboCount = 512;
    static const u32 trackCount = 384;
    static const u32 raceCount = 256;

    u32 magic;
    u16 version;
    u16 headerSize;
    u32 fileSize;
    u32 crc32;
    u32 saveCount;
    u32 lastSave;
    u32 totalRaces;
    u32 reserved;
    u16 counts[4];
    u16 sizes[4];
    char modFolder[16];
    License licenses[licenseCount];
    Combo combos[comboCount];
    TrackStats tracks[trackCount];
    Race races[raceCount];
};
size_assert(File, 0x18BC0);

}
}
#endif
