/*
 * Icons of the custom characters of "My Stuff": character select page and leaderboards.
 *
 * Adapted from PulsarEngine/UI/CustomCharacters.cpp of Retro Rewind
 * (https://github.com/Retro-Rewind-Team/rr-pulsar, commit 5146204).
 * SPDX-License-Identifier: GPL-3.0-only
 */
#include <CustomCharacters/CustomCharacters.hpp>
#include <IO/LooseArchiveOverrides.hpp>
#include <core/rvl/gx/GX.hpp>
#include <core/rvl/tpl.hpp>

namespace Pulsar {
namespace CustomCharacters {

static bool GetIconPath(CharacterId character, u8 table, char* path, u32 pathSize) {
    if(IsFolderSkin(character, table)) return GetFolderFile(character, table, "icon.tpl", false, path, pathSize);
    const char* postfix = GeneratedCustomPostfix(character, table);
    if(postfix == nullptr) return false;
    snprintf(path, pathSize, "/Scene/Model/Driver/%s.tpl", postfix);
    u32 size;
    return DiscFileSize(path, size);
}

static TPLPalette* LoadIcon(CharacterId character, u8 table) {
    char path[IOOverrides::OVERRIDE_MAX_PATH];
    if(!HasSkin(character, table) || !GetIconPath(character, table, path, sizeof(path))) return nullptr;

    EGG::Heap* heap = GameScene::GetCurrent()->structsHeaps.heaps[0];
    const u16 flags = heap->dameFlag;
    UnlockHeap(heap);
    u32 size = 0;
    void* icon = LoadFileToMainRAM(path, heap, EGG::DvdRipper::ALLOC_FROM_HEAD, &size);
    heap->dameFlag = flags;
    if(icon == nullptr || IsValidIcon(icon, size)) return static_cast<TPLPalette*>(icon);
    heap->free(icon);
    return nullptr;
}

static void ReplaceTexture(nw4r::lyt::Pane* pane, TPLPalette* icon) {
    if(pane != nullptr) pane->GetMaterial()->GetTexMapAry()->ReplaceImage(icon);
}

static u8 buttonTables[MENU_DRIVER_MODEL_COUNT];
static TPLPalette* buttonIcons[MENU_DRIVER_MODEL_COUNT];

static void SetButtonIcon(LayoutUIControl& button, CharacterId character, u8 table) {
    static const char* const panes[] = { "chara", "chara_shadow", "chara_light_01", "chara_light_02", "chara_c_down" };
    const char* picture = GetCharacterIconPaneName(character);
    TPLPalette* icon = LoadIcon(character, table);
    for(u32 i = 0; i < ARRAY_COUNT(panes); ++i) {
        if(icon == nullptr) button.SetPicturePane(panes[i], picture);
        else ReplaceTexture(button.layout.GetPaneByName(panes[i]), icon);
    }
    buttonTables[character] = table;
    buttonIcons[character] = icon;
}

void UpdateButtonIcon(LayoutUIControl& button, CharacterId character, u8 table) {
    if(buttonTables[character] == table) return;
    TPLPalette* oldIcon = buttonIcons[character];
    SetButtonIcon(button, character, table);
    if(oldIcon == nullptr) return;
    GX::DrawDone();
    EGG::Heap::free(oldIcon, nullptr);
}

static void CreateButtonIcon(PushButton& button, const char* pane, const char* picture) {
    button.SetPicturePane(pane, picture);
    const CharacterId character = static_cast<CharacterId>(button.buttonId);
    if(button.buttonId < MENU_DRIVER_MODEL_COUNT) SetButtonIcon(button, character, SelectedTable(character));
}
kmCall(0x807e2b38, CreateButtonIcon);

static void SetResultIcon(LayoutUIControl& control, CharacterId character, u8 table) {
    TPLPalette* icon = LoadIcon(character, table);
    if(icon == nullptr) return;
    ReplaceTexture(control.layout.GetPaneByName("chara_icon"), icon);
    ReplaceTexture(control.layout.GetPaneByName("chara_icon_sha"), icon);
}

static void SetRacerIcon(LayoutUIControl& control, u32 playerId) {
    if(playerId >= ONLINE_PLAYER_COUNT) return;
    const CharacterId character = Racedata::sInstance->racesScenario.players[playerId].characterId;
    SetResultIcon(control, character, RaceSkinTable(playerId, character));
}

static void SetRaceResultIcon(LayoutUIControl& control, const char* pane, const char* picture) {
    register u32 playerId;
    asm(mr playerId, r30;);
    control.SetPicturePane(pane, picture);
    SetRacerIcon(control, playerId);
}
kmCall(0x807f60e4, SetRaceResultIcon);

static void SetTeamResultIcon(LayoutUIControl& control, const char* pane, const char* picture) {
    register u32 playerId;
    asm(mr playerId, r19;);
    control.SetPicturePane(pane, picture);
    SetRacerIcon(control, playerId);
}
kmCall(0x807f6ec8, SetTeamResultIcon);

static void SetAwardResultIcon(LayoutUIControl& control, const char* pane, const char* picture) {
    register u32 playerId;
    asm(mr playerId, r28;);
    control.SetPicturePane(pane, picture);
    if(playerId >= ONLINE_PLAYER_COUNT) return;
    const RacedataPlayer& player = Racedata::sInstance->awardScenario.players[playerId];
    if(player.playerType == PLAYER_REAL_LOCAL) SetResultIcon(control, player.characterId, SelectedTable(player.characterId));
}
kmCall(0x805bbca4, SetAwardResultIcon);

}
}
