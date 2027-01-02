#include <CustomCharacters/CustomCharacters.hpp>

namespace Pulsar {
namespace CustomCharacters {

static const PackCharacter packCharacters[] = {
    { MARIO, "Fco64 The Fox", "Fco64" },
    { WARIO, "CaseOh", "Fco64" },
    { TOADETTE, "Toadette (Tanooki)", "Toadette Hack Fan" },
    { DAISY, "Aurora the Lucario", "GH0STP4WZ" },
    { BIRDO, "Noly", "Fco64, Nolynn" },
    { ROSALINA, "WeebOwO", "Weebo64" },
    { ROSALINA, "WeebOwO (Goth)", "Weebo64, Kytronix" },
    { ROSALINA, "WeebOwO (Weebo Outfit)", "Weebo64" },
    { ROSALINA, "WeebOwO (Overalls)", "Weebo64" },
    { ROSALINA, "Brazilian WeebOwO", "Weebo64, Kytronix" },
    { ROSALINA, "Rapper WeebOwO", "Weebo64, Kytronix" }
};

const PackCharacter* GetPackCharacter(CharacterId character, u8 table) {
    if(table == TABLE_DEFAULT) return nullptr;
    const CharacterId stateCharacter = StateCharacter(character);
    for(u32 i = 0; i < ARRAY_COUNT(packCharacters); ++i) {
        if(packCharacters[i].character == stateCharacter && --table == 0) return &packCharacters[i];
    }
    return nullptr;
}

}
}
