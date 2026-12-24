#include <kamek.hpp>
#include <MarioKartWii/UI/Page/Page.hpp>
#include <MarioKartWii/UI/Section/SectionMgr.hpp>
#include <MarioKartWii/Archive/ArchiveMgr.hpp>
#include <MarioKartWii/3D/Model/Menu/MenuModelMgr.hpp>
#include <MarioKartWii/3D/Model/Menu/MenuDriverModel.hpp>
#include <MarioKartWii/3D/Model/Menu/MenuKartModel.hpp>
#include <core/egg/Thread.hpp>
#include <core/rvl/OS/OS.hpp>
#include <Settings/Settings.hpp>
#include <SillyKartWii.hpp>
#include <RuntimeWrite.hpp>

extern "C" void OSSleepTicks(s64 ticks);

namespace Pulsar {
namespace UI {

static void ResetKartPreviewsWhenLoaded(ArchiveMgr* archiveMgr) {
    const s64 frame = OS::GetTimerClock() / 60;
    for(int i = 0; i < 5 * 60 && archiveMgr->taskThread->isTaskExist(); ++i) OSSleepTicks(frame);
    archiveMgr->ResetAllkartArchivesLoaders();
}
kmBranch(0x805f5518, ResetKartPreviewsWhenLoaded);

static bool IsInHeap(const EGG::Heap* heap, const void* address) {
    if(heap == nullptr || heap->rvlHeap == nullptr) return false;
    return address >= heap->rvlHeap->startAddr && address < heap->rvlHeap->endAddr;
}
static void KeepDriversOffFreedAnms(MenuModelMgr* models, u8 hudSlotId) {
    const ArchiveMgr* archiveMgr = ArchiveMgr::sInstance;
    MenuDriverModelMgr* drivers = models->driverModels;
    if(archiveMgr == nullptr || drivers == nullptr || drivers->models == nullptr || hudSlotId >= 4) return;
    EGG::Heap* const* loaderHeaps = reinterpret_cast<EGG::Heap* const*>(&archiveMgr->allkartsModelsLoaders[hudSlotId]);
    u8* driverArray = reinterpret_cast<u8*>(drivers->models);
    for(u32 i = 0; i < drivers->modelCount; ++i) {
        u8* driver = driverArray + i * 0x28;
        ModelTransformator** onKart = reinterpret_cast<ModelTransformator**>(driver + 0x10);
        if(*onKart == nullptr || (!IsInHeap(loaderHeaps[1], *onKart) && !IsInHeap(loaderHeaps[2], *onKart))) continue;
        if(*reinterpret_cast<const u32*>(driver + 8) != MenuDriverModel::MENUDRIVERMODEL_STATE_ONCHARSELECT)
            reinterpret_cast<MenuDriverModel*>(driver)->SwitchState(hudSlotId, MenuDriverModel::MENUDRIVERMODEL_STATE_ONCHARSELECT);
        *onKart = nullptr;
    }
}
static void ResetKartModelsKeepingDrivers(MenuModelMgr* models, u8 hudSlotId) {
    if(!models->isActive) return;
    KeepDriversOffFreedAnms(models, hudSlotId);
    models->kartModels->Reset(hudSlotId);
}
kmBranch(0x8059e550, ResetKartModelsKeepingDrivers);

//Adapted from east_'s code
static void FasterMenusOnSceneChange(SectionMgr* sectionMgr, u32 delay, u32 color) {
    if(Settings::Mgr::Get().GetSettingValue(Settings::SETTINGSTYPE_MENU, SETTINGMENU_RADIO_FASTMENUS) == MENUSETTING_FASTMENUS_ENABLED) delay = 0;
    sectionMgr->RequestSceneChange(delay, color);
}
kmCall(0x80602510, FasterMenusOnSceneChange);

asmFunc FastMenusButSlower() {
    ASM(
  cmpwi     r4, 0x3;
  bne-      loc_0x10;
  lis       r12, 0x42FE;
  stw       r12, 0x8(r23);

loc_0x10:
  lfs       f1, 0x8(r23);
  blr;
    )
}
//Adapted from east_'s code
kmRuntimeUse(0x805C31A0);
static void FasterMenuPatchTransitionDelay() {
    const u8 val = Settings::Mgr::Get().GetSettingValue(Settings::SETTINGSTYPE_MENU, SETTINGMENU_RADIO_FASTMENUS);
    float transitionDelay = 176.0f;
    F32_MENUSPEED = 0.0f;
    if(val == MENUSETTING_FASTMENUS_ENABLED) {
        transitionDelay -= transitionDelay;
        F32_MENUSPEED = 300.0f;
    }
    kmRuntimeWrite32A(0x805C31A0, 0xC0370008);
    if(val == 1) {
        kmRuntimeCallA(0x805C31A0, FastMenusButSlower);
    }
    Page::transitionDelay = transitionDelay;
};
static Settings::Hook FasterMenus(FasterMenuPatchTransitionDelay);
BootHook FasterMenusBoot(FasterMenuPatchTransitionDelay, 3);

}//namespace UI
}//namespace Pulsar