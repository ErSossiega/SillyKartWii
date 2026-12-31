#include <kamek.hpp>
#include <PulsarSystem.hpp>
#include <Config.hpp>
#include <Settings/SettingsParam.hpp>

namespace Pulsar {

namespace Settings {

u8 Params::radioCount[Params::pageCount] ={
    5, 5, 3, 5, 2, 7, 8, 4, 1, 0, 0, 0
};
u8 Params::scrollerCount[Params::pageCount] ={ 1, 2, 1, 0, 2, 1, 1, 0, 0, 1, 0, 3 };

u8 Params::buttonsPerPagePerRow[Params::pageCount][Params::maxRadioCount] =
{
    { 3, 2, 3, 2, 2, 0, 0, 0 },
    { 2, 2, 2, 2, 3, 0, 0, 0 },
    { 2, 4, 2, 0, 0, 0, 0, 0 },
    { 3, 3, 2, 2, 2, 0, 0, 0 },
    { 2, 2, 0, 0, 0, 0, 0, 0 },
    { 2, 2, 2, 2, 2, 4, 2, 0 },  // RACE2 page: removed Random Events radio button (was 2 at position 7)
    { 2, 2, 2, 2, 2, 2, 2, 2 },  // MISC page: 8 radio buttons (added Wall Ride as 9th setting)
    { 2, 2, 2, 2, 0, 0, 0, 0 },
    { 2, 0, 0, 0, 0, 0, 0, 0 },
    { 3, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0 },  // BUTTONREMAP page: no radio buttons (special page)
    { 0, 0, 0, 0, 0, 0, 0, 0 },  // SOUND page: no radio buttons
};

u8 Params::optionsPerPagePerScroller[Params::pageCount][Params::maxScrollerCount] =
{
    { 5, 0, 0, 0, 0, 0, 0, 0},
    { 4, 2, 0, 0, 0, 0, 0, 0},  // RACE page: SOM scroller (4 options) + Players scroller (2 options)
    { 4, 0, 0, 0, 0, 0, 0, 0},
    { 0, 0, 0, 0, 0, 0, 0, 0},
    { 4, 4, 0, 0, 0, 0, 0, 0},
    { 4, 0, 0, 0, 0, 0, 0, 0},  // RACE2 page: Gamemodes scroller now has 4 options (Disabled, Countdown, ItemRain, RandomEvents)
    { 15, 0, 0, 0, 0, 0, 0, 0},
    { 0, 0, 0, 0, 0, 0, 0, 0},
    { 0, 0, 0, 0, 0, 0, 0, 0},
    { 4, 0, 0, 0, 0, 0, 0, 0},
    { 0, 0, 0, 0, 0, 0, 0, 0},  // BUTTONREMAP page: no scrollers (special page)
    { 11, 11, 11, 0, 0, 0, 0, 0},  // SOUND page: 3 volume scrollers (0-10 = 11 options each)
};

}//namespace Settings
}//namespace Pulsar



