#include "GamemodeSettings.hpp"

#include "../PoolObject/PoolEnums.hpp"
#include "GamemodePopup.hpp"

namespace gamemodes {

std::vector<Info> const& all() {
    static const std::vector<Info> list = {
        {12, PoolState::GAMEMODE_CUBE, IconType::Cube, "Cube"},
        {13, PoolState::GAMEMODE_SHIP, IconType::Ship, "Ship"},
        {47, PoolState::GAMEMODE_BALL, IconType::Ball, "Ball"},
        {111, PoolState::GAMEMODE_UFO, IconType::Ufo, "UFO"},
        {660, PoolState::GAMEMODE_WAVE, IconType::Wave, "Wave"},
        {745, PoolState::GAMEMODE_ROBOT, IconType::Robot, "Robot"},
        {1331, PoolState::GAMEMODE_SPIDER, IconType::Spider, "Spider"},
        {1933, PoolState::GAMEMODE_SWING, IconType::Swing, "Swing"},
    };
    return list;
}

Info const* byPortalId(int portalId) {
    for (auto& info : all()) {
        if (info.portalId == portalId) return &info;
    }
    return nullptr;
}

Info const* byState(int state) {
    for (auto& info : all()) {
        if (state & info.state) return &info;
    }
    return nullptr;
}

static const float STEP_VALUES[STEP_COUNT] = {.25f, .5f, 1.f, 2.f, 4.f};
static const char* STEP_LABELS[STEP_COUNT] = {"0.25x", "0.5x", "1x", "2x", "4x"};

float stepValue(int step) { return STEP_VALUES[std::clamp(step, 0, STEP_COUNT - 1)]; }

const char* stepLabel(int step) { return STEP_LABELS[std::clamp(step, 0, STEP_COUNT - 1)]; }

}  // namespace gamemodes

GamemodeConfig GamemodeSettingsValue::get(int portalId) const {
    auto it = modes.find(portalId);
    if (it == modes.end()) return GamemodeConfig{};
    return it->second;
}

void GamemodeSettingsValue::set(int portalId, GamemodeConfig const& config) {
    if (config.isDefault()) {
        modes.erase(portalId);
    } else {
        modes[portalId] = config;
    }
}

geode::Result<GamemodeSettingsValue> matjson::Serialize<GamemodeSettingsValue>::fromJson(
    matjson::Value const& value) {
    GamemodeSettingsValue result;
    if (!value.isObject()) return geode::Ok(result);

    for (auto const& [key, entry] : value) {
        auto id = geode::utils::numFromString<int>(key);
        if (!id || !entry.isObject()) continue;

        GamemodeConfig config;
        if (entry.contains("enabled")) {
            if (auto v = entry["enabled"].asBool()) config.enabled = v.unwrap();
        }
        if (entry.contains("chance")) {
            if (auto v = entry["chance"].asInt())
                config.chance = std::clamp((int)v.unwrap(), 0, gamemodes::STEP_COUNT - 1);
        }
        if (entry.contains("stay")) {
            if (auto v = entry["stay"].asInt())
                config.stay = std::clamp((int)v.unwrap(), 0, gamemodes::STEP_COUNT - 1);
        }
        if (entry.contains("exclude")) {
            if (auto arr = entry["exclude"].asArray()) {
                for (auto& item : arr.unwrap()) {
                    if (auto v = item.asInt()) config.excluded.insert((int)v.unwrap());
                }
            }
        }
        result.set(id.unwrap(), config);
    }
    return geode::Ok(result);
}

matjson::Value matjson::Serialize<GamemodeSettingsValue>::toJson(GamemodeSettingsValue const& value) {
    auto obj = matjson::Value::object();
    for (auto& [id, config] : value.modes) {
        auto entry = matjson::Value::object();
        entry["enabled"] = config.enabled;
        entry["chance"] = config.chance;
        entry["stay"] = config.stay;
        auto exclude = matjson::Value::array();
        for (auto objectId : config.excluded) exclude.push(objectId);
        entry["exclude"] = exclude;
        obj[std::to_string(id)] = entry;
    }
    return obj;
}

Result<std::shared_ptr<SettingV3>> GamemodeSettings::parse(std::string const& key,
                                                           std::string const& modID,
                                                           matjson::Value const& json) {
    auto res = std::make_shared<GamemodeSettings>();
    auto root = checkJson(json, "GamemodeSettings");
    res->parseBaseProperties(key, modID, root);
    root.checkUnknownKeys();
    return root.ok(std::static_pointer_cast<SettingV3>(res));
}

SettingNodeV3* GamemodeSettings::createNode(float width) {
    return GamemodeSettingsNode::create(
        std::static_pointer_cast<GamemodeSettings>(shared_from_this()), width);
}

CCNode* createGamemodeIcon(gamemodes::Info const& info, float size) {
    auto gm = GameManager::sharedState();

    auto container = CCNodeRGBA::create();
    container->setContentSize({size, size});
    container->setAnchorPoint({.5f, .5f});
    container->setCascadeOpacityEnabled(true);
    container->setCascadeColorEnabled(true);

    auto player = SimplePlayer::create(1);
    player->updatePlayerFrame(gm->activeIconForType(info.iconType), info.iconType);
    player->setColor(gm->colorForIdx(gm->getPlayerColor()));
    player->setSecondColor(gm->colorForIdx(gm->getPlayerColor2()));
    if (gm->getPlayerGlow()) {
        player->setGlowOutline(gm->colorForIdx(gm->getPlayerGlowColor()));
    } else {
        player->disableGlowOutline();
    }
    player->setCascadeOpacityEnabled(true);
    player->setCascadeColorEnabled(true);

    // icons are roughly 30-40 units big at scale 1, robots and spiders a bit larger
    float base = 32.f;
    if (info.iconType == IconType::Robot || info.iconType == IconType::Spider) base = 40.f;
    if (info.iconType == IconType::Ship || info.iconType == IconType::Swing) base = 38.f;
    player->setScale(size / base);
    player->setPosition({size / 2.f, size / 2.f});
    container->addChild(player);

    return container;
}

GamemodeSettingsNode* GamemodeSettingsNode::create(std::shared_ptr<GamemodeSettings> setting,
                                                   float width) {
    auto ret = new GamemodeSettingsNode();
    if (ret->init(setting, width)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool GamemodeSettingsNode::init(std::shared_ptr<GamemodeSettings> setting, float width) {
    if (!SettingValueNodeV3::init(setting, width)) return false;

    const float height = 75.f;
    setContentSize({width, height});

    getNameMenu()->setContentWidth(width);
    getNameMenu()->setLayout(
        RowLayout::create()->setAxisAlignment(AxisAlignment::Start)->setAutoScale(false));
    getNameMenu()->setLayoutOptions(
        AnchorLayoutOptions::create()->setAnchor(Anchor::TopLeft)->setOffset({10.f, -15.f}));

    m_iconMenu = CCMenu::create();
    m_iconMenu->setContentSize({width - 20.f, 40.f});
    m_iconMenu->ignoreAnchorPointForPosition(false);
    m_iconMenu->setLayout(RowLayout::create()->setGap(8.f)->setAutoScale(false));

    for (auto& info : gamemodes::all()) {
        auto icon = createGamemodeIcon(info, 30.f);
        int portalId = info.portalId;
        auto button = CCMenuItemExt::createSpriteExtra(icon, [this, portalId](auto) {
            if (!getSetting()->shouldEnable()) return;
            if (auto popup = GamemodePopup::create(this, portalId)) popup->show();
        });
        button->setCascadeOpacityEnabled(true);
        button->setCascadeColorEnabled(true);
        m_buttons.push_back({portalId, button});
        m_iconMenu->addChild(button);
    }
    m_iconMenu->updateLayout();
    addChildAtPosition(m_iconMenu, Anchor::Center, {0.f, -10.f});

    updateState(nullptr);
    return true;
}

void GamemodeSettingsNode::setConfig(int portalId, GamemodeConfig const& config) {
    auto value = getValue();
    value.set(portalId, config);
    setValue(value, nullptr);
}

void GamemodeSettingsNode::updateState(CCNode* invoker) {
    SettingValueNodeV3::updateState(invoker);

    auto shouldEnable = getSetting()->shouldEnable();
    auto value = getValue();

    for (auto& [portalId, button] : m_buttons) {
        auto config = value.get(portalId);
        bool on = shouldEnable && config.enabled;
        button->setOpacity(on ? 255 : 90);
        button->setColor(on ? ccWHITE : ccGRAY);

        // small marker when the mode has custom settings
        auto marker = button->getChildByID("custom-marker");
        bool custom = config.enabled && !config.isDefault();
        if (custom && !marker) {
            auto dot = CCLabelBMFont::create("*", "goldFont.fnt");
            dot->setScale(.7f);
            dot->setID("custom-marker");
            dot->setPosition({button->getContentWidth() - 2.f, button->getContentHeight() - 4.f});
            button->addChild(dot, 5);
        } else if (!custom && marker) {
            marker->removeFromParent();
        }
    }
}
