#pragma once

#include <kamek.hpp>
#include <MarioKartWii/System/Identifiers.hpp>
#include <Extensions/SP/KartSaveState.hpp>

namespace Pulsar {
namespace SP {

bool IsActive();
bool IsSaveStatesOn();
void SetSaveStates(bool isOn);
bool IsRunUsed();
bool SaveState();
bool LoadState();
bool TakesButton(ControllerType type, u16 button);

class SaveStateManager {
public:
    void save();
    bool reload();
    void reset();
    bool hasState() const { return m_hasSaveState; }

    static SaveStateManager* Instance();

private:
    KartSaveState m_kartSaveState;
    bool m_hasSaveState;

    static SaveStateManager* s_instance;
};

}//namespace SP
}//namespace Pulsar
