#pragma once

#include <Geode/Geode.hpp>

#include <map>
#include <set>

using namespace geode::prelude;

// Per-gamemode generation settings, edited from the "Gamemodes" setting.
// Everything is keyed by the gamemode portal object id (12 cube, 13 ship, ...).
namespace gamemodes {

struct Info {
    int portalId;
    int state;  // PoolState::GAMEMODE_*
    IconType iconType;
    const char* name;
};

// all 8 gamemodes in the order they are shown
std::vector<Info> const& all();

Info const* byPortalId(int portalId);

Info const* byState(int state);

// multipliers for the "portal chance" and "time in mode" steppers
constexpr int STEP_COUNT = 5;
constexpr int STEP_DEFAULT = 2;
float stepValue(int step);
const char* stepLabel(int step);

}  // namespace gamemodes

struct GamemodeConfig {
    // gamemode portals into this mode can be generated
    bool enabled = true;
    // how often portals into this mode are picked
    int chance = gamemodes::STEP_DEFAULT;
    // how long the generator stays in this mode before leaving it
    int stay = gamemodes::STEP_DEFAULT;
    // object ids that are never generated while the player is in this mode
    std::set<int> excluded;

    bool operator==(GamemodeConfig const&) const = default;

    bool isDefault() const { return *this == GamemodeConfig{}; }
};

struct GamemodeSettingsValue {
    std::map<int, GamemodeConfig> modes;

    bool operator==(GamemodeSettingsValue const&) const = default;

    GamemodeConfig get(int portalId) const;

    // stores the config, default configs are dropped so equality stays simple
    void set(int portalId, GamemodeConfig const& config);
};

template <>
struct matjson::Serialize<GamemodeSettingsValue> {
    static geode::Result<GamemodeSettingsValue> fromJson(matjson::Value const& value);
    static matjson::Value toJson(GamemodeSettingsValue const& value);
};

class GamemodeSettings : public SettingBaseValueV3<GamemodeSettingsValue> {
   public:
    static Result<std::shared_ptr<SettingV3>> parse(std::string const& key,
                                                    std::string const& modID,
                                                    matjson::Value const& json);

    SettingNodeV3* createNode(float width) override;
};

template <>
struct geode::SettingTypeForValueType<GamemodeSettingsValue> {
    using SettingType = GamemodeSettings;
};

class GamemodeSettingsNode : public SettingValueNodeV3<GamemodeSettings> {
   public:
    static GamemodeSettingsNode* create(std::shared_ptr<GamemodeSettings> setting, float width);

    // called by the detail popup
    void setConfig(int portalId, GamemodeConfig const& config);

   protected:
    CCMenu* m_iconMenu = nullptr;

    std::vector<std::pair<int, CCMenuItemSpriteExtra*>> m_buttons;

    bool init(std::shared_ptr<GamemodeSettings> setting, float width);

    void updateState(CCNode* invoker) override;
};

// player icon of the given gamemode, using the icons and colors selected in the garage
CCNode* createGamemodeIcon(gamemodes::Info const& info, float size);
