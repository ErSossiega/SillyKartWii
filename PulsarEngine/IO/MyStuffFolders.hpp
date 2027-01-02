#ifndef _PULSAR_MY_STUFF_FOLDERS_
#define _PULSAR_MY_STUFF_FOLDERS_

#include <kamek.hpp>

namespace Pulsar {
namespace MyStuff {

enum Kind { KIND_MENU, KIND_MUSIC, KIND_SOUNDS, KIND_COUNT };
enum { MAX_FOLDERS = 250 };

extern const char* const kindNames[KIND_COUNT];
u32 GetFolderCount(Kind kind);
const char* GetFolderName(Kind kind, u32 idx);
u32 GetSorted(Kind kind, u8 (&sorted)[MAX_FOLDERS]);
u32 GetChosen(Kind kind);
void Choose(Kind kind, u32 idx);

bool IsLeftOut(const char* parent, const char* name);
const char* GetPathInPicked(const char* relativePath);

}
}

#endif
