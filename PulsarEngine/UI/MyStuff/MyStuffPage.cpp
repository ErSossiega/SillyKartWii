#include <UI/MyStuff/MyStuffPage.hpp>
#include <Settings/Settings.hpp>
#include <Settings/UI/SettingsPageSelect.hpp>
#include <MarioKartWii/UI/Page/Menu/VSSettings.hpp>
#include <MarioKartWii/UI/Ctrl/Menu/CtrlMenuText.hpp>
#include <core/nw4r/lyt/TextBox.hpp>
#include <core/System/SystemManager.hpp>
#include <include/c_stdio.h>

namespace Pulsar {
namespace UI {

static const char* const textPanes[] = { "text", "text_light_01" };
static const float columnX = 116.0f;
static const float buttonScale = 1.35f;
static const float buttonScale43 = 0.99f;
static const float textWidth = 195.0f;
static const float arrowX = 250.0f;
static const float arrowY = 26.0f;
static const wchar_t pickedMark = 0x2605;

MyStuffPage::MyStuffPage() {
    externControlCount = 0;
    internControlCount = slotCount + 1;
    hasBackButton = true;
    nextPageId = PAGE_NONE;
    prevPageId = static_cast<PageId>(SettingsPageSelect::id);
    titleBmg = BMG_TEXT;
    activePlayerBitfield = 1;
    movieStartFrame = -1;
    extraControlNumber = 0;
    isLocked = false;
    controlCount = 0;
    nextSection = SECTION_NONE;
    controlSources = 2;

    onButtonClickHandler.subject = this;
    onButtonClickHandler.ptmf = &MyStuffPage::OnButtonClick;
    onButtonSelectHandler.subject = this;
    onButtonSelectHandler.ptmf = &MyStuffPage::OnButtonSelect;
    onButtonDeselectHandler.subject = this;
    onButtonDeselectHandler.ptmf = &MyStuffPage::OnButtonDeselect;
    onBackPressHandler.subject = this;
    onBackPressHandler.ptmf = &MyStuffPage::OnBackPress;
    onBackButtonClickHandler.subject = this;
    onBackButtonClickHandler.ptmf = &MyStuffPage::OnBackButtonClick;
    onRightArrowSelectHandler.subject = this;
    onRightArrowSelectHandler.ptmf = &MyStuffPage::OnRightArrowSelect;
    onLeftArrowSelectHandler.subject = this;
    onLeftArrowSelectHandler.ptmf = &MyStuffPage::OnLeftArrowSelect;

    this->controlsManipulatorManager.Init(1, false);
    this->SetManipulatorManager(controlsManipulatorManager);
    this->controlsManipulatorManager.SetGlobalHandler(BACK_PRESS, onBackPressHandler, false, false);
    this->controlsManipulatorManager.SetDistanceFunc(1);
}

void MyStuffPage::OnInit() {
    MenuInteractable::OnInit();
    this->SetTransitionSound(0, 0);
    this->backButton.SetOnClickHandler(this->onBackButtonClickHandler, 0);
}

UIControl* MyStuffPage::CreateControl(u32 id) {
    if(id < slotCount) {
        PushButton& button = this->slots[id];
        this->AddControl(this->controlCount++, button, 0);
        char variant[16];
        snprintf(variant, 16, "Page%d", id / 2 * 3 + id % 2 * 2);
        button.Load(UI::buttonFolder, "SettingsPageSelect", variant, this->activePlayerBitfield, 0, false);
        button.buttonId = id;
        this->SetButtonHandlers(button);
        PositionAndScale& place = button.positionAndscale[1];
        const float scale = SystemManager::sInstance->isWideScreen ? buttonScale : buttonScale43;
        const float widening = scale / place.scale.x;
        place.position.x = id % 2 == 0 ? -columnX : columnX;
        place.scale.x = scale;
        for(u32 pane = 0; pane < 2; ++pane) {
            lyt::TextBox* text = static_cast<lyt::TextBox*>(button.layout.GetPaneByName(textPanes[pane]));
            if(text == nullptr) continue;
            text->size.x = textWidth;
            text->fontSizeX /= widening;
        }
        return &button;
    }
    if(id == slotCount) {
        this->AddControl(this->controlCount++, this->arrows, 0);
        this->arrows.SetRightArrowHandler(this->onRightArrowSelectHandler);
        this->arrows.SetLeftArrowHandler(this->onLeftArrowSelectHandler);
        this->arrows.Load(UI::buttonFolder, "RegionArrowR", "CountryR", "RegionArrowL", "CountryL", 1, 0, false);
        PositionAndScale& right = this->arrows.rightArrow.positionAndscale[1];
        PositionAndScale& left = this->arrows.leftArrow.positionAndscale[1];
        right.position.x = arrowX;
        left.position.x = -arrowX;
        right.position.y = arrowY;
        left.position.y = arrowY;
        return &this->arrows;
    }
    return nullptr;
}

void MyStuffPage::SetButtonHandlers(PushButton& button) {
    button.SetOnClickHandler(this->onButtonClickHandler, 0);
    button.SetOnSelectHandler(this->onButtonSelectHandler);
    button.SetOnDeselectHandler(this->onButtonDeselectHandler);
}

void MyStuffPage::OnActivate() {
    for(u32 kind = 0; kind < MyStuff::KIND_COUNT; ++kind) this->picked[kind] = MyStuff::GetChosen(static_cast<MyStuff::Kind>(kind));
    this->patches = Settings::Mgr::Get().GetSettingValue(Settings::SETTINGSTYPE_MISC, SETTING_LOOSEARCHIVEOVERRIDES);
    MenuInteractable::OnActivate();
    this->Open(rootKind, 0);
}

const ut::detail::RuntimeTypeInfo* MyStuffPage::GetRuntimeTypeInfo() const {
    return Pages::VSSettings::typeInfo;
}

u32 MyStuffPage::GetFolder(u32 slot) const {
    const u32 entry = this->sheet * slotCount + slot;
    return entry == 0 ? 0 : this->sorted[entry - 1];
}

const char* MyStuffPage::GetFolderLabel(u32 kind, u32 folder) const {
    return folder == 0 ? "Original" : MyStuff::GetFolderName(static_cast<MyStuff::Kind>(kind), folder);
}

void MyStuffPage::Open(u32 kind, u32 entry) {
    const u32 slot = entry % slotCount;
    for(u32 i = 0; i < slotCount; ++i) {
        if(i != slot && this->slots[i].IsSelected()) this->slots[i].HandleDeselect(0, -1);
    }
    if(this->backButton.IsSelected()) this->backButton.HandleDeselect(0, -1);

    this->openKind = kind;
    this->entryCount = (kind == rootKind ? MyStuff::KIND_COUNT : MyStuff::GetSorted(static_cast<MyStuff::Kind>(kind), this->sorted)) + 1;
    this->sheet = entry / slotCount;
    const bool hideArrows = this->GetSheetCount() < 2;
    this->arrows.leftArrow.isHidden = hideArrows;
    this->arrows.leftArrow.manipulator.inaccessible = hideArrows;
    this->arrows.rightArrow.isHidden = hideArrows;
    this->arrows.rightArrow.manipulator.inaccessible = hideArrows;
    this->RefreshSlots();
    if(!this->slots[slot].IsSelected()) this->slots[slot].Select(0);
    this->SetBottomText(slot);
}

void MyStuffPage::OpenKind(u32 kind) {
    const u32 count = MyStuff::GetSorted(static_cast<MyStuff::Kind>(kind), this->sorted);
    u32 entry = 0;
    for(u32 i = 0; i < count; ++i) {
        if(this->sorted[i] == this->picked[kind]) entry = i + 1;
    }
    this->Open(kind, entry);
}

void MyStuffPage::RefreshSlots() {
    for(u32 i = 0; i < slotCount; ++i) {
        PushButton& button = this->slots[i];
        const bool isHidden = this->sheet * slotCount + i >= this->entryCount;
        button.isHidden = isHidden;
        button.manipulator.inaccessible = isHidden;
        if(isHidden) continue;

        if(this->openKind != rootKind) {
            const u32 folder = this->GetFolder(i);
            SetText(button, this->GetFolderLabel(this->openKind, folder), folder == this->picked[this->openKind] ? pickedMark : L'\0');
            continue;
        }
        char text[0x40];
        if(i == patchesEntry) snprintf(text, sizeof(text), "Patches: %s", this->patches == LOOSEARCHIVEOVERRIDES_ENABLED ? "Enabled" : "Disabled");
        else snprintf(text, sizeof(text), "%s: %s", MyStuff::kindNames[i], this->GetFolderLabel(i, this->picked[i]));
        SetText(button, text);
    }
    char title[0x20] = "My Stuff";
    if(this->openKind != rootKind) snprintf(title, sizeof(title), "%s   %d / %d", MyStuff::kindNames[this->openKind], this->sheet + 1, this->GetSheetCount());
    SetText(*this->titleText, title);
}

void MyStuffPage::SetBottomText(u32 slot) {
    char text[0x40];
    if(this->openKind != rootKind) snprintf(text, sizeof(text), "%s", this->GetFolderLabel(this->openKind, this->GetFolder(slot)));
    else if(slot == patchesEntry) snprintf(text, sizeof(text), "Turn all the files of My Stuff on or off.");
    else snprintf(text, sizeof(text), "Pick one of the folders in My Stuff/%s.", MyStuff::kindNames[slot]);
    this->bottomText->SetMessage(BMG_TEXT);
    SetText(*this->bottomText, text);
}

void MyStuffPage::ChangeSheet(s32 direction) {
    const u32 sheetCount = this->GetSheetCount();
    this->sheet = (this->sheet + sheetCount + direction) % sheetCount;
    this->RefreshSlots();
    this->bottomText->SetMessage(0);
}

void MyStuffPage::OnButtonSelect(PushButton& button, u32 hudSlotId) {
    this->SetBottomText(button.buttonId);
}

void MyStuffPage::OnButtonClick(PushButton& button, u32 hudSlotId) {
    if(this->openKind != rootKind) {
        const u32 kind = this->openKind;
        this->picked[kind] = this->GetFolder(button.buttonId);
        this->Open(rootKind, kind);
    }
    else if(button.buttonId == patchesEntry) {
        this->patches = this->patches == LOOSEARCHIVEOVERRIDES_ENABLED ? LOOSEARCHIVEOVERRIDES_DISABLED : LOOSEARCHIVEOVERRIDES_ENABLED;
        this->RefreshSlots();
    }
    else this->OpenKind(button.buttonId);
}

void MyStuffPage::Leave(PushButton& button) {
    Settings::Mgr& settings = Settings::Mgr::GetNonConst();
    bool isChanged = this->patches != settings.GetSettingValue(Settings::SETTINGSTYPE_MISC, SETTING_LOOSEARCHIVEOVERRIDES);
    for(u32 i = 0; i < MyStuff::KIND_COUNT; ++i) {
        const MyStuff::Kind kind = static_cast<MyStuff::Kind>(i);
        if(this->picked[i] == MyStuff::GetChosen(kind)) continue;
        MyStuff::Choose(kind, this->picked[i]);
        isChanged = true;
    }
    if(!isChanged) {
        this->nextPageId = static_cast<PageId>(SettingsPageSelect::id);
        this->EndStateAnimated(0, button.GetAnimationFrameSize());
        return;
    }
    settings.SetSettingValue(Settings::SETTINGSTYPE_MISC, SETTING_LOOSEARCHIVEOVERRIDES, this->patches);
    settings.Update();
    this->ChangeSectionBySceneChange(SectionMgr::sInstance->curSection->sectionId, 0, button.GetAnimationFrameSize());
}

void MyStuffPage::OnBackPress(u32 hudSlotId) {
    if(this->openKind != rootKind) {
        this->Open(rootKind, this->openKind);
        return;
    }
    this->backButton.SelectFocus();
    this->Leave(this->backButton);
}

void MyStuffPage::OnBackButtonClick(PushButton& button, u32 hudSlotId) {
    this->OnBackPress(hudSlotId);
}

}
}
