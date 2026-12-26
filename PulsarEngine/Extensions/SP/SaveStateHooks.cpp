#include <PulsarSystem.hpp>
#include <MarioKartWii/Race/RaceData.hpp>
#include <MarioKartWii/Race/RaceInfo/RaceInfo.hpp>
#include <MarioKartWii/Input/ControllerHolder.hpp>
#include <MarioKartWii/Input/Controller.hpp>
#include <MarioKartWii/Kart/KartManager.hpp>
#include <MarioKartWii/Kart/KartStatus.hpp>
#include <MarioKartWii/UI/Section/SectionMgr.hpp>
#include <MarioKartWii/UI/Page/RaceHUD/RaceHUD.hpp>
#include <MarioKartWii/UI/Layout/ControlLoader.hpp>
#include <core/rvl/PAD.hpp>
#include <core/rvl/WPAD.hpp>
#include <Extensions/SP/SaveStateManager.hpp>

namespace Pulsar {
namespace SP {

static bool isRunUsed = false;
static u16 minusFrames = 0;
static u16 lastButtons = 0;

bool IsActive() {
    const Racedata* racedata = Racedata::sInstance;
    if(racedata == nullptr) return false;
    const RacedataScenario& scenario = racedata->racesScenario;
    return scenario.settings.gamemode == MODE_TIME_TRIAL && scenario.players[0].playerType == PLAYER_REAL_LOCAL
        && !System::sInstance->IsContext(PULSAR_MODE_OTT);
}

static bool isSaveStatesOn = false;

bool IsSaveStatesOn() { return isSaveStatesOn; }

void SetSaveStates(bool isOn) { isSaveStatesOn = isOn; }

bool IsRunUsed() { return isRunUsed && IsActive(); }

static bool IsKartRespawning() {
    const Kart::Manager* karts = Kart::Manager::sInstance;
    if(karts == nullptr || karts->playerCount == 0) return true;
    const Kart::Player* player = karts->GetKartPlayer(0);
    if(player == nullptr || player->pointers.kartStatus == nullptr) return true;
    const Kart::Status* status = player->pointers.kartStatus;
    return (status->bitfield0 & 0x10) || (status->bitfield1 & 0x2) || (status->bitfield2 & 0x2000) || (status->bitfield2 & 0x4000);
}

static bool CanUseState() {
    const Raceinfo* raceinfo = Raceinfo::sInstance;
    return IsActive() && IsSaveStatesOn() && raceinfo != nullptr && raceinfo->stage == RACESTAGE_RACE && !IsKartRespawning();
}

bool SaveState() {
    if(!CanUseState()) return false;
    SaveStateManager::Instance()->save();
    return SaveStateManager::Instance()->hasState();
}

bool LoadState() {
    if(!CanUseState() || !SaveStateManager::Instance()->reload()) return false;
    isRunUsed = true;
    return true;
}

static u16 GetLoadStateButton(ControllerType type) {
    switch(type) {
        case GCN: return PAD::PAD_BUTTON_Y;
        case CLASSIC: return WPAD::WPAD_CL_TRIGGER_ZL;
        case NUNCHUCK: return WPAD::WPAD_BUTTON_DOWN;
        case WHEEL: return WPAD::WPAD_BUTTON_MINUS;
    }
    return 0;
}

bool TakesButton(ControllerType type, u16 button) {
    if(!IsActive() || !IsSaveStatesOn()) return false;
    const u16 loadButton = GetLoadStateButton(type);
    return loadButton != 0 && (button & loadButton) != 0;
}

static void OnRaceFrame() {
    if(!IsActive()) return;
    const Raceinfo* raceinfo = Raceinfo::sInstance;
    const SectionMgr* sectionMgr = SectionMgr::sInstance;
    if(raceinfo == nullptr || raceinfo->stage != RACESTAGE_RACE || sectionMgr == nullptr) { minusFrames = 0; lastButtons = 0; return; }
    const Input::RealControllerHolder* holder = sectionMgr->pad.padInfos[0].controllerHolder;
    if(holder == nullptr || holder->curController == nullptr) return;
    const ControllerType type = holder->curController->GetType();
    const u16 buttons = holder->inputStates[0].buttonRaw;
    const u16 pressed = buttons & ~lastButtons;
    lastButtons = buttons;

    const u16 loadButton = GetLoadStateButton(type);
    if(loadButton != 0 && (pressed & loadButton) != 0 && IsSaveStatesOn()) {
        LoadState();
    }

    if(type == CLASSIC) {
        if((buttons & WPAD::WPAD_CL_BUTTON_MINUS) != 0) {
            if(minusFrames < 0xFFFF) ++minusFrames;
        }
        else if(minusFrames != 0) {
            if(minusFrames >= 60) LoadState();
            else SaveState();
            minusFrames = 0;
        }
    }
}
static RaceFrameHook raceFrame(OnRaceFrame);

static void OnRaceLoad() {
    isSaveStatesOn = false;
    SaveStateManager::Instance()->reset();
    isRunUsed = false;
    minusFrames = 0;
    lastButtons = 0;
}
static RaceLoadHook raceLoad(OnRaceLoad);

static void LoadGhostMessage(ControlLoader* loader, const char* folder, const char*, const char* variant, const char** anims) {
    loader->Load(folder, "PULGhostMessage", variant, anims);
}
kmCall(0x8085853c, LoadGhostMessage);

static bool IsPauseMenuUp() {
    const SectionMgr* mgr = SectionMgr::sInstance;
    if(!IsActive() || mgr == nullptr || mgr->curSection == nullptr) return false;
    const Page* top = mgr->curSection->GetTopLayerPage();
    return top != nullptr && top->pageId == PAGE_TT_PAUSE_MENU;
}

static void SetGhostMessageHidden(LayoutUIControl* message, bool isHidden) {
    message->isHidden = (isHidden && !IsRunUsed()) || IsPauseMenuUp();
}
kmCall(0x80857aac, SetGhostMessageHidden);

}//namespace SP
}//namespace Pulsar
