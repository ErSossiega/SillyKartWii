#ifndef _PUL_MYSTUFFPAGE_
#define _PUL_MYSTUFFPAGE_
#include <kamek.hpp>
#include <MarioKartWii/UI/Page/Menu/Menu.hpp>
#include <MarioKartWii/UI/Ctrl/PushButton.hpp>
#include <MarioKartWii/UI/Ctrl/SheetSelect.hpp>
#include <IO/MyStuffFolders.hpp>
#include <UI/UI.hpp>

namespace Pulsar {
namespace UI {

class MyStuffPage : public Pages::MenuInteractable {
public:
    static const PulPageId id = PULPAGE_MYSTUFF;
    static const u32 slotCount = 10;
    static const u32 rootKind = MyStuff::KIND_COUNT;
    static const u32 patchesEntry = MyStuff::KIND_COUNT;

    MyStuffPage();
    ~MyStuffPage() override {}

    void OnInit() override;
    void OnActivate() override;
    const ut::detail::RuntimeTypeInfo* GetRuntimeTypeInfo() const override;
    int GetActivePlayerBitfield() const override { return this->activePlayerBitfield; }
    int GetPlayerBitfield() const override { return this->playerBitfield; }
    ManipulatorManager& GetManipulatorManager() override { return this->controlsManipulatorManager; }
    UIControl* CreateExternalControl(u32 id) override { return nullptr; }
    UIControl* CreateControl(u32 id) override;
    void SetButtonHandlers(PushButton& button) override;

private:
    void OnButtonClick(PushButton& button, u32 hudSlotId);
    void OnButtonSelect(PushButton& button, u32 hudSlotId);
    void OnButtonDeselect(PushButton& button, u32 hudSlotId) {}
    void OnBackPress(u32 hudSlotId);
    void OnBackButtonClick(PushButton& button, u32 hudSlotId);
    void OnRightArrowSelect(SheetSelectControl& control, u32 hudSlotId) { this->ChangeSheet(1); }
    void OnLeftArrowSelect(SheetSelectControl& control, u32 hudSlotId) { this->ChangeSheet(-1); }

    void Open(u32 kind, u32 entry);
    void OpenKind(u32 kind);
    void Leave(PushButton& button);
    void ChangeSheet(s32 direction);
    void RefreshSlots();
    void SetBottomText(u32 slot);
    u32 GetSheetCount() const { return (this->entryCount + slotCount - 1) / slotCount; }
    u32 GetFolder(u32 slot) const;
    const char* GetFolderLabel(u32 kind, u32 folder) const;

    PtmfHolder_2A<MyStuffPage, void, PushButton&, u32> onBackButtonClickHandler;
    PtmfHolder_2A<MyStuffPage, void, SheetSelectControl&, u32> onRightArrowSelectHandler;
    PtmfHolder_2A<MyStuffPage, void, SheetSelectControl&, u32> onLeftArrowSelectHandler;
    PushButton slots[slotCount];
    SheetSelectControl arrows;
    u32 openKind;
    u32 entryCount;
    u32 sheet;
    u8 picked[MyStuff::KIND_COUNT];
    u8 patches;
    u8 sorted[MyStuff::MAX_FOLDERS];
};

}
}
#endif
