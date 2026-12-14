#include "GamemodePopup.hpp"

#include "../Settings/ObjectSettings.hpp"

static void fitNode(CCNode* node, float maxWidth, float maxHeight) {
    auto size = node->getScaledContentSize();
    if (size.width <= 0.f || size.height <= 0.f) return;
    float factor = std::min(maxWidth / size.width, maxHeight / size.height);
    node->setScale(node->getScale() * factor);
}

GamemodePopup* GamemodePopup::create(GamemodeSettingsNode* node, int portalId) {
    auto ret = new GamemodePopup();
    if (ret->init(node, portalId)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

GamemodePopup::~GamemodePopup() { CC_SAFE_RELEASE(m_node); }

bool GamemodePopup::init(GamemodeSettingsNode* node, int portalId) {
    auto info = gamemodes::byPortalId(portalId);
    if (!info) return false;

    const CCSize size{440.f, 300.f};
    if (!Popup::init(size.width, size.height)) return false;

    m_node = node;
    CC_SAFE_RETAIN(m_node);
    m_portalId = portalId;
    m_config = node->getValue().get(portalId);

    setTitle(fmt::format("{} settings", info->name));

    m_menu = CCMenu::create();
    m_menu->ignoreAnchorPointForPosition(false);
    m_menu->setContentSize(size);
    m_mainLayer->addChildAtPosition(m_menu, Anchor::Center);

    // player icon next to the title
    auto icon = createGamemodeIcon(*info, 26.f);
    icon->setPosition({40.f, size.height - 22.f});
    m_menu->addChild(icon);

    // top row: enabled, portal chance, time in mode
    const float topY = 240.f;
    m_enabledToggle = CCMenuItemExt::createTogglerWithStandardSprites(.6f, [this](auto) {
        m_config.enabled = !m_config.enabled;
        apply();
    });
    // state is driven by refresh()
    m_enabledToggle->m_notClickable = true;
    m_enabledToggle->setPosition({35.f, topY});
    m_menu->addChild(m_enabledToggle);

    auto enabledLabel = CCLabelBMFont::create("Use this\ngamemode", "bigFont.fnt");
    enabledLabel->setScale(.3f);
    enabledLabel->setAnchorPoint({0.f, .5f});
    enabledLabel->setPosition({52.f, topY});
    m_menu->addChild(enabledLabel);

    addStepper("Portal chance", 215.f, topY, &m_config.chance, m_chanceLabel);
    addStepper("Time in mode", 350.f, topY, &m_config.stay, m_stayLabel);

    // object rows
    auto hint = CCLabelBMFont::create("Generated in this mode (tap to turn off):", "bigFont.fnt");
    hint->setScale(.35f);
    hint->setPosition({size.width / 2.f, 208.f});
    m_menu->addChild(hint);

    auto const& layout = ObjectSettingsNode::getLayout();
    const float rowYs[] = {180.f, 140.f, 104.f};
    for (size_t i = 0; i < layout.size() && i < 3; i++) {
        createObjectRow(layout[i], size.width - 30.f, rowYs[i], i == 0);
    }

    auto nextHint = CCLabelBMFont::create("Can switch to:", "bigFont.fnt");
    nextHint->setScale(.35f);
    nextHint->setPosition({size.width / 2.f, 76.f});
    m_menu->addChild(nextHint);

    std::vector<int> otherPortals;
    for (auto& other : gamemodes::all()) {
        if (other.portalId != portalId) otherPortals.push_back(other.portalId);
    }
    createObjectRow(otherPortals, size.width - 120.f, 50.f, true);

    // reset button
    auto resetSpr = ButtonSprite::create("Reset", "goldFont.fnt", "GJ_button_05.png", .7f);
    resetSpr->setScale(.6f);
    auto resetBtn = CCMenuItemExt::createSpriteExtra(resetSpr, [this](auto) {
        m_config = GamemodeConfig{};
        apply();
    });
    resetBtn->setPosition({size.width / 2.f, 18.f});
    m_menu->addChild(resetBtn);

    refresh();
    return true;
}

CCMenu* GamemodePopup::createObjectRow(std::vector<int> const& objectIds, float width, float y,
                                       bool portals) {
    auto row = CCMenu::create();
    row->ignoreAnchorPointForPosition(false);
    row->setContentSize({width, 36.f});
    row->setLayout(RowLayout::create()->setAutoScale(true)->setGap(objectIds.size() >= 12 ? 2.f : 6.f));

    for (auto objectId : objectIds) {
        auto frame = ObjectToolbox::sharedState()->intKeyToFrame(objectId);
        if (std::string_view(frame).empty()) continue;

        auto makeSprite = [&](bool on) -> CCNode* {
            auto spr = GameObject::createWithSpriteFrameName(frame);
            // portals are tall, orbs and pads are small
            if (portals || spr->getContentHeight() > 45.f) {
                fitNode(spr, 22.f, 34.f);
            } else {
                fitNode(spr, 26.f, 26.f);
            }
            if (spr->getContentHeight() < 20.f) spr->setContentHeight(20.f);
            if (!on) {
                spr->setOpacity(70);
                spr->setColor(ccGRAY);
            }
            return spr;
        };

        auto toggle = CCMenuItemExt::createToggler(makeSprite(true), makeSprite(false),
                                                   [this, objectId](auto) {
                                                       if (m_config.excluded.contains(objectId)) {
                                                           m_config.excluded.erase(objectId);
                                                       } else {
                                                           m_config.excluded.insert(objectId);
                                                       }
                                                       apply();
                                                   });
        toggle->m_notClickable = true;
        toggle->setTag(objectId);
        m_objectToggles.push_back(toggle);
        row->addChild(toggle);
    }

    row->updateLayout();
    row->setPosition({m_size.width / 2.f, y});
    m_menu->addChild(row);
    return row;
}

void GamemodePopup::addStepper(const char* title, float x, float y, int* step,
                               CCLabelBMFont*& label) {
    auto titleLabel = CCLabelBMFont::create(title, "goldFont.fnt");
    titleLabel->setScale(.45f);
    titleLabel->setPosition({x, y + 14.f});
    m_menu->addChild(titleLabel);

    label = CCLabelBMFont::create("1x", "bigFont.fnt");
    label->setScale(.45f);
    label->setPosition({x, y - 6.f});
    m_menu->addChild(label);

    auto leftSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
    leftSpr->setScale(.4f);
    auto leftBtn = CCMenuItemExt::createSpriteExtra(leftSpr, [this, step](auto) {
        *step = std::max(0, *step - 1);
        apply();
    });
    leftBtn->setPosition({x - 40.f, y - 6.f});
    m_menu->addChild(leftBtn);

    auto rightSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
    rightSpr->setScale(.4f);
    rightSpr->setFlipX(true);
    auto rightBtn = CCMenuItemExt::createSpriteExtra(rightSpr, [this, step](auto) {
        *step = std::min(gamemodes::STEP_COUNT - 1, *step + 1);
        apply();
    });
    rightBtn->setPosition({x + 40.f, y - 6.f});
    m_menu->addChild(rightBtn);
}

void GamemodePopup::refresh() {
    m_enabledToggle->toggle(m_config.enabled);
    m_chanceLabel->setString(gamemodes::stepLabel(m_config.chance));
    m_stayLabel->setString(gamemodes::stepLabel(m_config.stay));
    for (auto toggle : m_objectToggles) {
        toggle->toggle(!m_config.excluded.contains(toggle->getTag()));
    }
}

void GamemodePopup::apply() {
    if (m_node) m_node->setConfig(m_portalId, m_config);
    refresh();
}
