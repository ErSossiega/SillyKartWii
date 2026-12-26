#include <kamek.hpp>
#include <MarioKartWii/UI/Page/RaceMenu/TTPause.hpp>
#include <MarioKartWii/UI/Page/RaceHUD/RaceHUD.hpp>
#include <MarioKartWii/UI/Ctrl/PushButton.hpp>
#include <MarioKartWii/UI/Section/SectionMgr.hpp>
#include <MarioKartWii/UI/Layout/ControlLoader.hpp>
#include <MarioKartWii/Input/ControllerHolder.hpp>
#include <MarioKartWii/Input/Controller.hpp>
#include <PulsarSystem.hpp>
#include <UI/UI.hpp>
#include <Extensions/SP/SaveStateManager.hpp>
#include <Extensions/SP/SaveStatePause.hpp>

namespace Pulsar {
namespace SP {

enum PauseButtonId {
    PAUSEBUTTON_SAVESTATE = 37,
    PAUSEBUTTON_LOADSTATE = 38,
    PAUSEBUTTON_SWITCH = 39
};

static const char* buttonVariants[] ={
    "ButtonContinue", "ButtonQuit", "ButtonRestart", "ButtonRestart", "ButtonReplay", "ButtonChangeCourse", "ButtonChangeCharacter",
    "ButtonNext", "ButtonRanking", "ButtonContinueReplay", "ButtonRestartReplay", "ButtonQuitReplay", "ButtonContinue", "ButtonQuit",
    "ButtonBattleGhost", "ButtonRestart", "ButtonContinue", "ButtonQuit", "ButtonChangeMission", "ButtonSend", "ButtonNoSend",
    "ButtonGoRanking", "ButtonNotGoRanking", "ButtonConfirmContinue", "ButtonConfirmQuit", "ButtonSendRecord", "ButtonSend",
    "ButtonNoSend", "ButtonFriendGhostBattle", "ButtonGoFriendRoom", "ButtonNotGoFriendRoom", "ButtonNextGhost", "ButtonYes", "ButtonNo",
    "ButtonQuit", "ButtonYes", "ButtonNo",
    "ButtonSaveState", "ButtonLoadState", "ButtonSaveStates"
};

asmFunc LoadButtonVariants() {
    ASM(
        nofralloc;
    lis r15, buttonVariants@ha;
    addi r15, r15, buttonVariants@l;
    blr;
        )
}
kmCall(0x80858eec, LoadButtonVariants);
kmWrite32(0x80858ef4, 0x60000000);

static const u32 pauseButtons[] ={ 0, 2, PAUSEBUTTON_SWITCH, PAUSEBUTTON_SAVESTATE, PAUSEBUTTON_LOADSTATE, 5, 6, 1 };
static const u32 pauseButtonCount = sizeof(pauseButtons) / sizeof(pauseButtons[0]);
static const u32 switchIdx = 2;
static const u32 firstStateIdx = 3;
static const u32 lastStateIdx = 4;

static bool HasSaveStateButtons() {
    const SectionMgr* mgr = SectionMgr::sInstance;
    if(mgr == nullptr || mgr->curSection == nullptr) return false;
    const SectionId id = mgr->curSection->sectionId;
    return (id == SECTION_TT || id == SECTION_GHOST_RACE_1 || id == SECTION_GHOST_RACE_2) && !System::sInstance->IsContext(PULSAR_MODE_OTT);
}

class PauseButtons : public Pages::RaceMenu {
public:
    void OnButtonClick(PushButton& button, u32 hudSlotId);
};

static void ShowSwitch(PushButton& button) {
    button.SetMessage(IsSaveStatesOn() ? UI::BMG_SAVESTATES_ON : UI::BMG_SAVESTATES_OFF);
}

void PauseButtons::OnButtonClick(PushButton& button, u32 hudSlotId) {
    switch(button.buttonId) {
        case PAUSEBUTTON_SAVESTATE:
            SaveState();
            return;
        case PAUSEBUTTON_LOADSTATE:
            LoadState();
            return;
        case PAUSEBUTTON_SWITCH:
            SetSaveStates(!IsSaveStatesOn());
            ShowSwitch(button);
            return;
    }
    this->Pages::RaceMenu::OnButtonClick(button, hudSlotId);
}

static u32 GetButtonCount(Pages::TTPause* page) {
    if(!HasSaveStateButtons()) return page->Pages::TTPause::GetButtonCount();
    return page->Pages::TTPause::GetButtonCount();
}
kmWritePointer(0x808bded8, GetButtonCount);

static const u32* GetVariantsIdxArray(const Pages::TTPause* page) {
    if(!HasSaveStateButtons()) return page->Pages::TTPause::GetVariantsIdxArray();
    return page->Pages::TTPause::GetVariantsIdxArray();
}
kmWritePointer(0x808bdedc, GetVariantsIdxArray);

static const char* GetButtonsBRCTRName(const Pages::TTPause* page) {
    if(!HasSaveStateButtons()) return page->Pages::TTPause::GetButtonsBRCTRName();
    return page->Pages::TTPause::GetButtonsBRCTRName();
}
kmWritePointer(0x808bdee4, GetButtonsBRCTRName);

static const u32 slideFrames = 10;
static struct {
    const Pages::RaceMenu* page;
    bool isRead;
    float openY[pauseButtonCount];
    float openScale;
    u32 players;
    u32 openFrames;
} pauseMenu;

static bool IsMenuReady(const Pages::TTPause* page) {
    return pauseMenu.page == page && page->buttons != nullptr && page->buttonCount == pauseButtonCount;
}

static void SetButtonUsable(PushButton& button, bool isUsable) {
    button.manipulator.inaccessible = !isUsable;
    button.localPlayerBitfield = isUsable ? pauseMenu.players : 0;
    button.manipulator.enabledHudSlotsBitfield = button.localPlayerBitfield;
}

static void SetPlace(UIControl& control, float y, u8 opacity, float scale) {
    control.positionAndscale[0].position.y = y;
    control.positionAndscale[0].scale.x = scale;
    control.positionAndscale[0].scale.z = scale;
    control.positionAndscale[0].opacity = opacity;
    control.CalcPositions();
}

static const float closedScale = 0.92f;
static const float closedSpacing = 67.5f;

static void PlaceButtons(Pages::TTPause* page) {
    const float x = static_cast<float>(pauseMenu.openFrames) / slideFrames;
    const float t = x * x * (3.0f - 2.0f * x);
    const float scale = closedScale + (pauseMenu.openScale - closedScale) * t;
    const float closedSwitchY = pauseMenu.openY[0] - switchIdx * closedSpacing;
    u32 shown = 0;
    for(u32 i = 0; i < pauseButtonCount; ++i) {
        PushButton& button = page->buttons[i];
        if(i >= firstStateIdx && i <= lastStateIdx) {
            SetPlace(button, closedSwitchY + (pauseMenu.openY[i] - closedSwitchY) * t, static_cast<u8>(255.0f * t), scale);
            button.isHidden = pauseMenu.openFrames == 0;
            SetButtonUsable(button, pauseMenu.openFrames == slideFrames);
        }
        else {
            const float closedY = pauseMenu.openY[0] - static_cast<float>(shown) * closedSpacing;
            ++shown;
            SetPlace(button, closedY + (pauseMenu.openY[i] - closedY) * t, 255, scale);
        }
    }
}

static void OnActivate(Pages::TTPause* page) {
    page->Pages::RaceMenu::OnActivate();
    if(!IsMenuReady(page)) return;
    if(!pauseMenu.isRead) {
        for(u32 i = 0; i < pauseButtonCount; ++i) pauseMenu.openY[i] = page->buttons[i].positionAndscale[0].position.y;
        pauseMenu.openScale = page->buttons[0].positionAndscale[0].scale.x;
        pauseMenu.players = page->buttons[0].localPlayerBitfield;
        pauseMenu.isRead = true;
    }
    pauseMenu.openFrames = IsSaveStatesOn() ? slideFrames : 0;
    ShowSwitch(page->buttons[switchIdx]);
    PlaceButtons(page);
    Pages::RaceHUD* hud = Pages::RaceHUD::sInstance;
    if(hud != nullptr && hud->ghostMessage != nullptr) hud->ghostMessage->isHidden = true;
}
kmWritePointer(0x808bde9c, OnActivate);

static void AfterControlUpdate(Pages::TTPause* page) {
    page->Pages::RaceMenu::AfterControlUpdate();
    if(!IsMenuReady(page) || !pauseMenu.isRead) return;
    const u32 target = IsSaveStatesOn() ? slideFrames : 0;
    if(pauseMenu.openFrames != target) {
        if(pauseMenu.openFrames < target) ++pauseMenu.openFrames;
        else --pauseMenu.openFrames;
        PlaceButtons(page);
    }
}
kmWritePointer(0x808bdeb8, AfterControlUpdate);

}//namespace SP
}//namespace Pulsar
