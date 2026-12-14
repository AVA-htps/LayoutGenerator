#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>

#include "GamemodeSettings.hpp"

using namespace geode::prelude;

// Detail settings for one gamemode: whether it is used, how often, and which
// orbs/pads/portals are never generated while the player is in it.
class GamemodePopup : public geode::Popup {
   public:
    static GamemodePopup* create(GamemodeSettingsNode* node, int portalId);

    ~GamemodePopup() override;

   protected:
    GamemodeSettingsNode* m_node = nullptr;

    int m_portalId = 0;

    GamemodeConfig m_config;

    CCMenu* m_menu = nullptr;

    CCMenuItemToggler* m_enabledToggle = nullptr;

    CCLabelBMFont* m_chanceLabel = nullptr;

    CCLabelBMFont* m_stayLabel = nullptr;

    std::vector<CCMenuItemToggler*> m_objectToggles;

    bool init(GamemodeSettingsNode* node, int portalId);

    CCMenu* createObjectRow(std::vector<int> const& objectIds, float width, float y,
                            bool portals);

    void addStepper(const char* title, float x, float y, int* step, CCLabelBMFont*& label);

    void refresh();

    void apply();
};
