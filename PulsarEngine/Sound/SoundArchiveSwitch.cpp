/*
 * The sounds of "My Stuff" (revo_kart.brsar and single ones), changed without a new start of the game.
 *
 * Adapted from PulsarEngine/IO/StartFiles.cpp and FileCheck.cpp of CTGP-C Luminous
 * (https://github.com/Renverse420/CTGP-C-Luminous-Pulsar, commit 6701bc3).
 * SPDX-License-Identifier: GPL-3.0-only
 */
#include <kamek.hpp>
#include <IO/LooseArchiveOverrides.hpp>
#include <IO/MyStuffFolders.hpp>
#include <Settings/Settings.hpp>
#include <Sound/MiscSound.hpp>
#include <MarioKartWii/Archive/ArchiveMgr.hpp>
#include <MarioKartWii/Audio/AudioManager.hpp>
#include <MarioKartWii/Audio/GameAudioHeap.hpp>
#include <core/rvl/OS/OS.hpp>
#include <core/rvl/dvd/dvd.hpp>

extern "C" {
void OSSleepTicks(s64 ticks);
void* DisposeCallbackMgrGet();
void DisposeCallbackErase(void* manager, void* callback);
snd::detail::SoundArchivePlayer_FileManager* AudioFilesInit(snd::SoundArchive* archive, snd::SoundHeap* heap);
u32 GameHeapSetType(Audio::GameHeap* heap, u32 type);
}

namespace Pulsar {
namespace Sound {

static const char archivePath[] = "/sound/revo_kart.brsar";

struct Source {
    s32 archive;
    u32 folder;
    bool arePatchesOn;

    bool operator==(const Source& other) const {
        return this->archive == other.archive && this->folder == other.folder && this->arePatchesOn == other.arePatchesOn;
    }
};

static Source GetSource() {
    char path[IOOverrides::OVERRIDE_MAX_PATH];
    Source source;
    source.archive = DVD::ConvertPathToEntryNum(IOOverrides::ResolveWholeFileOverride(archivePath, path, sizeof(path), nullptr));
    source.folder = Settings::Mgr::GetMyStuffFolder(MyStuff::KIND_SOUNDS);
    source.arePatchesOn = IOOverrides::AreLooseArchiveOverridesEnabledForDebug();
    return source;
}

static bool IsSoundArchive(s32 entry) {
    DVD::FileInfo info;
    if(entry < 0 || !DVD::FastOpen(entry, &info)) return false;
    alignas(0x20) u32 start[16];
    bool isGood = info.length > sizeof(start) && DVD::ReadPrio(&info, start, sizeof(start), 0, 2) == sizeof(start)
        && start[0] == 'RSAR' && start[1] >= 0xFEFF0100 && start[1] <= 0xFEFF0104;
    for(u32 i = 4; isGood && i < 8; i += 2) isGood = start[i] < info.length && start[i + 1] <= info.length - start[i] && start[i + 1] <= 0x200000;
    if(isGood) isGood = start[8] < info.length && start[9] <= info.length - start[8] + 0x10000;
    DVD::Close(&info);
    return isGood;
}

static void RefuseBrokenArchive() {
    if(Settings::Mgr::GetMyStuffFolder(MyStuff::KIND_SOUNDS) != 0 && !IsSoundArchive(GetSource().archive)) MyStuff::Choose(MyStuff::KIND_SOUNDS, 0);
}
static BootHook RefuseAtStart(RefuseBrokenArchive, 4);

static bool isOpen = false;
static void OpenArchive(void*) {
    EGG::ArcPlayer* player = Audio::Manager::sInstance;
    isOpen = player->OpenArchive(archivePath, nullptr, 1, nullptr) != nullptr;
}

static void CloseArchive() {
    Audio::Manager* manager = Audio::Manager::sInstance;
    static_cast<EGG::ArcPlayer*>(manager)->CloseArchive();
    static_cast<EGG::SoundHeapMgr*>(manager)->LoadState(1);
    *reinterpret_cast<void**>(&manager->sound3DManager.sound3DParamPool) = nullptr;
}

static void Switch() {
    Audio::Manager* manager = Audio::Manager::sInstance;
    EGG::ArcPlayer* player = manager;
    player->StopAllSound();
    OSSleepTicks(20 * (OS::GetTimerClock() / 1000));
    DisposeCallbackErase(DisposeCallbackMgrGet(), reinterpret_cast<u8*>(player->soundArchivePlayer->fileManager) + 4);
    CloseArchive();
    ForgetLooseSounds();
    ArchiveMgr::sInstance->ExecuteTask(OpenArchive, nullptr);
    if(!isOpen) {
        MyStuff::Choose(MyStuff::KIND_SOUNDS, 0);
        CloseArchive();
        ArchiveMgr::sInstance->ExecuteTask(OpenArchive, nullptr);
    }
    player->soundArchivePlayer->fileManager = AudioFilesInit(player->dvdSoundArchiveptr, &static_cast<EGG::SoundHeapMgr*>(manager)->heap);
    manager->LoadControlsGroup();
}

static u32 StartMenuScene(Audio::GameHeap* heap, u32 type) {
    static Source inUse;
    static bool isKnown = false;
    if(isKnown && !(GetSource() == inUse)) {
        RefuseBrokenArchive();
        if(!(GetSource() == inUse)) Switch();
    }
    inUse = GetSource();
    isKnown = true;
    return GameHeapSetType(heap, type);
}
kmCall(0x805551a0, StartMenuScene);

}
}
