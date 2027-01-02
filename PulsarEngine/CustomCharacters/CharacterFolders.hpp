#ifndef _PULSAR_CHARACTER_FOLDERS_
#define _PULSAR_CHARACTER_FOLDERS_

#include <kamek.hpp>
#include <MarioKartWii/System/Identifiers.hpp>

namespace Pulsar {
namespace CustomCharacters {

enum { MAX_CHARACTER_FOLDERS = 100 };

CharacterId GetCharacterByName(const char* name);
bool IsFolderSkin(CharacterId character, u8 table);
const char* GetFolderSkinName(CharacterId character, u8 table);
bool HasFolderMenuModel(CharacterId character, u8 table);
void DisableFolderMenuModel(CharacterId character, u8 table);
bool GetFolderFile(CharacterId character, u8 table, const char* fileName, bool isAward, char* path, u32 pathSize);
bool ResolvePath(const char* path, char* resolvedPath, u32 resolvedSize);
bool IsValidIcon(const void* file, u32 size);

}
}

#endif
