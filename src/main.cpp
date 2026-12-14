#include <Geode/Geode.hpp>
#include <smjs.object-collab/include/object_collab_optional.hpp>

#include "GameObjectPool/GameObjectPool.hpp"
#include "Settings/ObjectSettings.hpp"
#include "Gamemodes/GamemodeSettings.hpp"

using namespace geode::prelude;

$on_mod(Loaded) {
    if (!Mod::get()->registerCustomSettingType("objects", &ObjectSettings::parse)) {
        log::error("Failed to register custom setting type");
    }
    if (!Mod::get()->registerCustomSettingType("gamemodes", &GamemodeSettings::parse)) {
        log::error("Failed to register gamemodes setting type");
    }
}

// gamemode portals used to be in the "objects" setting, carry over the ones that were turned off
static void migrateGamemodePortals() {
    auto mod = Mod::get();
    if (mod->getSavedValue<bool>("gamemodes-migrated", false)) return;
    mod->setSavedValue("gamemodes-migrated", true);

    auto setting = std::static_pointer_cast<GamemodeSettings>(mod->getSetting("gamemodes"));
    if (!setting) return;
    auto objects = mod->getSettingValue<std::unordered_set<int>>("objects");
    auto value = setting->getValue();
    bool changed = false;
    for (auto& info : gamemodes::all()) {
        if (!objects.contains(info.portalId)) {
            auto config = value.get(info.portalId);
            config.enabled = false;
            value.set(info.portalId, config);
            changed = true;
        }
    }
    if (changed) setting->setValue(value);
}

$on_game(Loaded) {
    std::unordered_map<std::string, uint32_t> customObjects;
    Result<object_collab::OptionalRegister> result = object_collab::getOptionalRegister();
    if (result) {
        log::info("Found Object Collab");
        for (auto [objectId, info] : result.unwrap()) {
            customObjects[info.id] = objectId;
        }
    }
    GameObjectPool::generatePool(customObjects);
    ObjectSettingsNode::generateLayout(customObjects);
    migrateGamemodePortals();

    // auto levelManager = LocalLevelManager::get();
    // if (!levelManager) {
    //     log::error("Failed to get LocalLevelManager instance.");
    //     return;
    // }

    // if (levelManager->m_localLevels) {
    //     auto level = static_cast<GJGameLevel*>(levelManager->m_localLevels->objectAtIndex(0));
    //     auto scene = LevelEditorLayer::scene(level, false);
    //     CCDirector::sharedDirector()->pushScene(scene);
    // }
};
