#include "SpeedTimingsPopup.hpp"

#include <Geode/ui/Notification.hpp>

namespace st = speed_timings;

static void fitNode(CCNode* node, float maxWidth, float maxHeight) {
    auto size = node->getContentSize();
    if (size.width <= 0.f || size.height <= 0.f) return;
    node->setScale(std::min(maxWidth / size.width, maxHeight / size.height));
}

CCNode* createPortalSprite(int objectId) {
    // speed changers, same arrows as the editor's "Select Speed" popup
    const char* speedFrame = nullptr;
    switch (objectId) {
        case 200: speedFrame = "boost_01_001.png"; break;
        case 201: speedFrame = "boost_02_001.png"; break;
        case 202: speedFrame = "boost_03_001.png"; break;
        case 203: speedFrame = "boost_04_001.png"; break;
        case 1334: speedFrame = "boost_05_001.png"; break;
        default: break;
    }
    if (speedFrame) {
        if (auto spr = CCSprite::createWithSpriteFrameName(speedFrame)) return spr;
    } else if (auto toolbox = ObjectToolbox::sharedState()) {
        auto frame = toolbox->intKeyToFrame(objectId);
        if (frame && !std::string_view(frame).empty()) {
            if (auto spr = GameObject::createWithSpriteFrameName(frame)) return spr;
        }
    }
    // fallback if the sprite isn't loaded
    return CCLabelBMFont::create(st::labelFor(objectId), "bigFont.fnt");
}

// portals are tall, speed changers are wide
static void fitPortal(CCNode* node, int objectId, float size) {
    auto info = st::portalById(objectId);
    if (info && info->category == st::Category::SPEED) fitNode(node, size, size * .9f);
    else fitNode(node, size * .75f, size * 1.15f);
}

SpeedTimingsPopup* SpeedTimingsPopup::create() {
    auto ret = new SpeedTimingsPopup();
    if (ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

SpeedTimingsPopup::~SpeedTimingsPopup() {
    m_player.release();
}

bool SpeedTimingsPopup::init() {
    const CCSize size{440.f, 330.f};
    if (!Popup::init(size.width, size.height)) return false;
    setTitle("Portal Timings");

    load();

    // one menu covering the whole popup, children are positioned in popup coordinates
    m_menu = CCMenu::create();
    m_menu->ignoreAnchorPointForPosition(false);
    m_menu->setContentSize(size);
    m_mainLayer->addChildAtPosition(m_menu, Anchor::Center);

    initPlayer(size);

    // list of timings
    const float listY = 166.f;
    const CCSize listSize{380.f, 100.f};
    auto listBg = NineSlice::create("square02b_001.png", {0, 0, 80, 80});
    listBg->setColor({0, 0, 0});
    listBg->setOpacity(75);
    listBg->setContentSize(listSize);
    listBg->setPosition({size.width / 2.f, listY});
    m_menu->addChild(listBg);

    m_listMenu = CCMenu::create();
    m_listMenu->ignoreAnchorPointForPosition(false);
    m_listMenu->setContentSize(listSize);
    m_listMenu->setPosition({size.width / 2.f, listY});
    m_menu->addChild(m_listMenu);

    m_emptyLabel = CCLabelBMFont::create(
        "No timings yet.\nPlay the song and press Mark, or type a second and press Add.",
        "bigFont.fnt");
    m_emptyLabel->setAlignment(kCCTextAlignmentCenter);
    m_emptyLabel->setScale(.3f);
    m_emptyLabel->setPosition({size.width / 2.f, listY});
    m_menu->addChild(m_emptyLabel);

    // page arrows
    auto prevSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
    prevSpr->setScale(.45f);
    auto prevBtn = CCMenuItemExt::createSpriteExtra(prevSpr, [this](auto) { onPage(-1); });
    prevBtn->setPosition({14.f, listY});
    m_menu->addChild(prevBtn);

    auto nextSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
    nextSpr->setFlipX(true);
    nextSpr->setScale(.45f);
    auto nextBtn = CCMenuItemExt::createSpriteExtra(nextSpr, [this](auto) { onPage(1); });
    nextBtn->setPosition({size.width - 14.f, listY});
    m_menu->addChild(nextBtn);

    m_pageLabel = CCLabelBMFont::create("", "goldFont.fnt");
    m_pageLabel->setScale(.35f);
    m_pageLabel->setPosition({size.width / 2.f, listY - listSize.height / 2.f - 7.f});
    m_menu->addChild(m_pageLabel);

    // time input
    const float inputY = 92.f;
    auto timeLabel = CCLabelBMFont::create("Second:", "goldFont.fnt");
    timeLabel->setScale(.5f);
    timeLabel->setPosition({40.f, inputY});
    m_menu->addChild(timeLabel);

    m_timeInput = geode::TextInput::create(85.f, "15.5");
    m_timeInput->setFilter("0123456789.:");
    m_timeInput->setPosition({118.f, inputY});
    m_menu->addChild(m_timeInput);

    // portal selection: speed, gravity and size next to the input, gamemodes below
    float x = 185.f;
    float y = inputY;
    int index = 0;
    for (auto& portal : st::allPortals()) {
        if (portal.category == st::Category::GAMEMODE && y == inputY) {
            y = inputY - 32.f;
            x = 150.f;
        }
        auto objectId = portal.objectId;
        auto spr = createPortalSprite(objectId);
        fitPortal(spr, objectId, 26.f);
        auto btn = CCMenuItemExt::createSpriteExtra(spr, [this, objectId](auto) {
            m_selectedPortal = objectId;
            updatePortalButtons();
        });
        btn->setPosition({x, y});
        m_menu->addChild(btn);
        m_portalButtons.push_back({objectId, btn});
        x += portal.category == st::Category::GAMEMODE ? 32.f : 28.f;
        // a small gap between the groups
        auto next = index + 1 < (int)st::allPortals().size() ? &st::allPortals()[index + 1] : nullptr;
        if (next && next->category != portal.category && next->category != st::Category::GAMEMODE) x += 6.f;
        index++;
    }

    m_selectedLabel = CCLabelBMFont::create("", "bigFont.fnt");
    m_selectedLabel->setScale(.3f);
    m_selectedLabel->setAnchorPoint({0.f, .5f});
    m_selectedLabel->setPosition({16.f, inputY - 32.f});
    m_menu->addChild(m_selectedLabel);
    updatePortalButtons();

    // forced mode: timed gamemode, gravity and size portals replace the random ones
    auto forcedToggle = CCMenuItemExt::createTogglerWithStandardSprites(.5f, [](auto) {
        auto mod = Mod::get();
        mod->setSettingValue<bool>("timings-forced", !mod->getSettingValue<bool>("timings-forced"));
    });
    forcedToggle->toggle(Mod::get()->getSettingValue<bool>("timings-forced"));
    forcedToggle->setPosition({size.width - 128.f, 24.f});
    m_menu->addChild(forcedToggle);
    auto forcedLabel = CCLabelBMFont::create("Forced:\nno random\nportals", "bigFont.fnt");
    forcedLabel->setScale(.22f);
    forcedLabel->setAnchorPoint({0.f, .5f});
    forcedLabel->setPosition({size.width - 114.f, 24.f});
    m_menu->addChild(forcedLabel);

    // add / clear buttons
    auto addBtn = CCMenuItemExt::createSpriteExtra(
        ButtonSprite::create("Add", "goldFont.fnt", "GJ_button_01.png", .8f), [this](auto) { onAdd(); });
    addBtn->setPosition({size.width / 2.f + 20.f, 24.f});
    m_menu->addChild(addBtn);

    auto clearBtn = CCMenuItemExt::createSpriteExtra(
        ButtonSprite::create("Clear all", "goldFont.fnt", "GJ_button_06.png", .8f),
        [this](auto) { onClearAll(); });
    clearBtn->setPosition({size.width / 2.f - 90.f, 24.f});
    m_menu->addChild(clearBtn);

    rebuildList();
    scheduleUpdate();
    return true;
}

void SpeedTimingsPopup::initPlayer(CCSize const& size) {
    const float sliderY = 266.f;
    const float controlsY = 240.f;

    bool loaded = m_player.loadEditorSong();

    m_songLabel = CCLabelBMFont::create(
        loaded ? m_player.getName().c_str() : "Song not found. Download the level's song first.",
        "chatFont.fnt");
    m_songLabel->setPosition({size.width / 2.f, 289.f});
    m_songLabel->limitLabelWidth(360.f, .6f, .1f);
    if (!loaded) m_songLabel->setColor({255, 120, 120});
    m_menu->addChild(m_songLabel);

    // seek slider
    m_slider = Slider::create(this, menu_selector(SpeedTimingsPopup::onSlider), 1.2f);
    m_slider->setPosition({size.width / 2.f, sliderY});
    m_slider->setValue(0.f);
    m_mainLayer->addChild(m_slider);
    m_sliderWidth = 200.f * 1.2f;
    if (m_slider->m_groove) {
        m_sliderWidth = m_slider->m_groove->getContentSize().width * m_slider->m_groove->getScaleX();
    }
    if (!loaded) m_slider->setVisible(false);

    // ticks above the slider for every timing
    m_markerNode = CCNode::create();
    m_markerNode->setPosition({size.width / 2.f, sliderY});
    m_mainLayer->addChild(m_markerNode);

    // play / pause / step buttons
    auto makeStep = [&](const char* text, int deltaMS, float px) {
        auto spr = ButtonSprite::create(text, "goldFont.fnt", "GJ_button_04.png", .7f);
        spr->setScale(.55f);
        auto btn = CCMenuItemExt::createSpriteExtra(spr, [this, deltaMS](auto) { onStep(deltaMS); });
        btn->setPosition({px, controlsY});
        btn->setEnabled(loaded);
        m_menu->addChild(btn);
    };
    makeStep("-1s", -1000, 32.f);
    makeStep("-0.1s", -100, 76.f);

    auto playSpr = CCSprite::createWithSpriteFrameName("GJ_playBtn2_001.png");
    fitNode(playSpr, 26.f, 26.f);
    m_playButton = CCMenuItemExt::createSpriteExtra(playSpr, [this](auto) {
        m_player.togglePlay();
        updatePlayButton();
    });
    m_playButton->setPosition({120.f, controlsY});
    m_playButton->setEnabled(loaded);
    m_menu->addChild(m_playButton);

    makeStep("+0.1s", 100, 164.f);
    makeStep("+1s", 1000, 208.f);

    m_clockLabel = CCLabelBMFont::create("0:00.000", "bigFont.fnt");
    m_clockLabel->setScale(.45f);
    m_clockLabel->setAnchorPoint({0.f, .5f});
    m_clockLabel->setPosition({236.f, controlsY});
    m_menu->addChild(m_clockLabel);

    auto markSpr = ButtonSprite::create("Mark", "goldFont.fnt", "GJ_button_02.png", .7f);
    markSpr->setScale(.7f);
    auto markBtn = CCMenuItemExt::createSpriteExtra(markSpr, [this](auto) { onMark(); });
    markBtn->setPosition({size.width - 40.f, controlsY});
    markBtn->setEnabled(loaded);
    m_menu->addChild(markBtn);

    updateClock(0);
    updatePlayButton();
    rebuildMarkers();
}

void SpeedTimingsPopup::update(float dt) {
    Popup::update(dt);
    if (!m_player.isLoaded()) return;

    if (m_isDragging) {
        // seek once the thumb is let go, seeking while playing on every move stutters.
        // the thumb shows its selected sprite while it is held
        m_dragIdleTime += dt;
        auto thumb = m_slider->getThumb();
        bool held = thumb && thumb->isSelected();
        if (held || m_dragIdleTime < .15f) return;
        m_isDragging = false;
        m_player.seekMS(m_dragTargetMS);
    }
    else if (auto thumb = m_slider->getThumb(); thumb && thumb->isSelected()) {
        // held but not moved yet, don't pull it back to the playing position
        return;
    }

    auto pos = m_player.getPositionMS();
    updateClock(pos);
    auto length = m_player.getLengthMS();
    m_slider->setValue(length > 0 ? std::clamp((float)pos / (float)length, 0.f, 1.f) : 0.f);

    if (m_player.isPlaying() != m_shownAsPlaying) updatePlayButton();
}

void SpeedTimingsPopup::onClose(CCObject* sender) {
    m_player.release();
    Popup::onClose(sender);
}

void SpeedTimingsPopup::keyDown(cocos2d::enumKeyCodes key, double p1) {
    if (key == KEY_Space && m_player.isLoaded()) {
        m_player.togglePlay();
        updatePlayButton();
        return;
    }
    if (key == KEY_M && m_player.isLoaded()) {
        onMark();
        return;
    }
    Popup::keyDown(key, p1);
}

void SpeedTimingsPopup::updatePlayButton() {
    if (!m_playButton) return;
    m_shownAsPlaying = m_player.isPlaying();
    auto spr = CCSprite::createWithSpriteFrameName(m_shownAsPlaying ? "GJ_pauseBtn_001.png"
                                                                    : "GJ_playBtn2_001.png");
    if (!spr) return;
    fitNode(spr, 26.f, 26.f);
    m_playButton->setNormalImage(spr);
    // keep the button centered on the new image
    m_playButton->setContentSize(spr->getScaledContentSize());
    spr->setPosition(spr->getScaledContentSize() / 2.f);
    spr->setAnchorPoint({.5f, .5f});
}

void SpeedTimingsPopup::updateClock(unsigned int ms) {
    if (!m_clockLabel) return;
    auto text = st::formatClock(ms / 1000.f);
    if (m_player.getLengthMS() > 0) text += " / " + st::formatClock(m_player.getLengthMS() / 1000.f);
    m_clockLabel->setString(text.c_str());
    m_clockLabel->limitLabelWidth(135.f, .45f, .1f);
}

void SpeedTimingsPopup::rebuildMarkers() {
    if (!m_markerNode) return;
    m_markerNode->removeAllChildren();
    auto length = m_player.getLengthMS();
    if (length == 0 || m_sliderWidth <= 0.f) return;
    for (auto& timing : m_timings) {
        float t = std::clamp(timing.time * 1000.f / (float)length, 0.f, 1.f);
        auto tick = CCLayerColor::create({255, 220, 60, 220}, 2.f, 7.f);
        tick->ignoreAnchorPointForPosition(false);
        tick->setAnchorPoint({.5f, 0.f});
        tick->setPosition({(t - .5f) * m_sliderWidth, 7.f});
        m_markerNode->addChild(tick);
    }
}

void SpeedTimingsPopup::load() {
    auto result = st::parse(Mod::get()->getSettingValue<std::string>("speed-timings"));
    m_timings = result.timings;
}

void SpeedTimingsPopup::save() {
    st::sortTimings(m_timings);
    Mod::get()->setSettingValue<std::string>("speed-timings", st::serialize(m_timings));
    rebuildMarkers();
}

void SpeedTimingsPopup::updatePortalButtons() {
    for (auto& [objectId, btn] : m_portalButtons) {
        bool selected = objectId == m_selectedPortal;
        if (auto rgba = typeinfo_cast<CCRGBAProtocol*>(btn->getNormalImage())) {
            rgba->setColor(selected ? ccColor3B{255, 255, 255} : ccColor3B{110, 110, 110});
        }
        btn->setScale(selected ? 1.2f : 1.f);
        btn->m_baseScale = btn->getScale();
    }
    if (m_selectedLabel) {
        m_selectedLabel->setString(fmt::format("Portal: {}", st::labelFor(m_selectedPortal)).c_str());
    }
}

void SpeedTimingsPopup::rebuildList() {
    m_listMenu->removeAllChildren();

    int pageCount = std::max(1, ((int)m_timings.size() + ROWS_PER_PAGE - 1) / ROWS_PER_PAGE);
    m_page = std::clamp(m_page, 0, pageCount - 1);
    m_pageLabel->setString(fmt::format("Page {}/{}", m_page + 1, pageCount).c_str());
    m_pageLabel->setVisible(pageCount > 1);
    m_emptyLabel->setVisible(m_timings.empty());

    const float rowHeight = 23.f;
    const float top = 100.f - 15.f;
    for (int i = 0; i < ROWS_PER_PAGE; i++) {
        size_t index = (size_t)(m_page * ROWS_PER_PAGE + i);
        if (index >= m_timings.size()) break;
        auto& timing = m_timings[index];
        float y = top - i * rowHeight;

        // jump the player to this timing
        auto seekSpr = CCSprite::createWithSpriteFrameName("GJ_playBtn2_001.png");
        fitNode(seekSpr, 15.f, 15.f);
        auto seekBtn = CCMenuItemExt::createSpriteExtra(seekSpr, [this, index](auto) { onSeekTo(index); });
        seekBtn->setPosition({16.f, y});
        seekBtn->setEnabled(m_player.isLoaded());
        if (!m_player.isLoaded()) seekSpr->setOpacity(80);
        m_listMenu->addChild(seekBtn);

        auto text = fmt::format("{}  ({} sec)", st::formatClock(timing.time), st::formatTime(timing.time));
        auto label = CCLabelBMFont::create(text.c_str(), "bigFont.fnt");
        label->setScale(.38f);
        label->setAnchorPoint({0.f, .5f});
        label->setPosition({32.f, y});
        m_listMenu->addChild(label);

        // tap the portal to change it to the selected one
        auto spr = createPortalSprite(timing.objectId);
        fitPortal(spr, timing.objectId, 20.f);
        auto portalBtn = CCMenuItemExt::createSpriteExtra(spr, [this, index](auto) { onSetPortal(index); });
        portalBtn->setPosition({262.f, y});
        m_listMenu->addChild(portalBtn);

        auto name = CCLabelBMFont::create(st::labelFor(timing.objectId), "goldFont.fnt");
        name->setScale(.35f);
        name->setAnchorPoint({0.f, .5f});
        name->setPosition({280.f, y});
        m_listMenu->addChild(name);

        auto removeSpr = CCSprite::createWithSpriteFrameName("GJ_deleteIcon_001.png");
        removeSpr->setScale(.5f);
        auto removeBtn = CCMenuItemExt::createSpriteExtra(removeSpr, [this, index](auto) { onRemove(index); });
        removeBtn->setPosition({360.f, y});
        m_listMenu->addChild(removeBtn);
    }
}

void SpeedTimingsPopup::addTiming(float time, int objectId) {
    st::Timing timing{time, objectId};
    // replace a timing that changes the same thing at the same millisecond
    std::erase_if(m_timings, [&](auto& t) { return st::sameSlot(t, timing); });
    m_timings.push_back(timing);
    save();

    // jump to the page with the new timing
    for (size_t i = 0; i < m_timings.size(); i++) {
        if (m_timings[i].time == time && m_timings[i].objectId == objectId) m_page = (int)i / ROWS_PER_PAGE;
    }
    rebuildList();
}

void SpeedTimingsPopup::onAdd() {
    float time;
    if (!st::parseTime(st::trim(std::string(m_timeInput->getString())), time)) {
        Notification::create("Enter a second, e.g. 15.5 or 1:05.250", NotificationIcon::Error)->show();
        return;
    }
    // keep millisecond precision only
    time = std::round(time * 1000.f) / 1000.f;
    addTiming(time, m_selectedPortal);
    m_timeInput->setString("");
}

void SpeedTimingsPopup::onMark() {
    if (!m_player.isLoaded()) return;
    auto ms = m_isDragging ? m_dragTargetMS : m_player.getPositionMS();
    float time = ms / 1000.f;
    addTiming(time, m_selectedPortal);
    Notification::create(fmt::format("Marked {} at {}", st::labelFor(m_selectedPortal), st::formatClock(time)),
                         NotificationIcon::Success, .6f)
        ->show();
}

void SpeedTimingsPopup::onSlider(CCObject*) {
    if (!m_player.isLoaded() || !m_slider) return;
    auto length = m_player.getLengthMS();
    float value = std::clamp(m_slider->getValue(), 0.f, 1.f);
    m_dragTargetMS = (unsigned int)(value * (float)length);
    updateClock(m_dragTargetMS);
    if (m_player.isPlaying()) {
        m_isDragging = true;
        m_dragIdleTime = 0.f;
    } else {
        // nothing is audible while paused, seek right away
        m_player.seekMS(m_dragTargetMS);
    }
}

void SpeedTimingsPopup::onStep(int deltaMS) {
    if (!m_player.isLoaded()) return;
    long long pos = (long long)m_player.getPositionMS() + deltaMS;
    pos = std::clamp<long long>(pos, 0, (long long)m_player.getLengthMS());
    m_player.seekMS((unsigned int)pos);
    updateClock((unsigned int)pos);
}

void SpeedTimingsPopup::onSeekTo(size_t index) {
    if (index >= m_timings.size() || !m_player.isLoaded()) return;
    auto ms = (unsigned int)std::max(0.f, std::round(m_timings[index].time * 1000.f));
    m_player.seekMS(ms);
    updateClock(ms);
}

void SpeedTimingsPopup::onSetPortal(size_t index) {
    if (index >= m_timings.size()) return;
    auto time = m_timings[index].time;
    if (m_timings[index].objectId == m_selectedPortal) return;
    m_timings.erase(m_timings.begin() + index);
    // rebuild on the next frame: the rebuild deletes the button that is calling this
    Ref<SpeedTimingsPopup> self = this;
    auto portal = m_selectedPortal;
    Loader::get()->queueInMainThread([self, time, portal] { self->addTiming(time, portal); });
}

void SpeedTimingsPopup::onRemove(size_t index) {
    if (index >= m_timings.size()) return;
    m_timings.erase(m_timings.begin() + index);
    save();
    // rebuild on the next frame: the rebuild deletes the remove button that is calling this
    Ref<SpeedTimingsPopup> self = this;
    Loader::get()->queueInMainThread([self] { self->rebuildList(); });
}

void SpeedTimingsPopup::onClearAll() {
    if (m_timings.empty()) return;
    Ref<SpeedTimingsPopup> self = this;
    geode::createQuickPopup("Clear all", "Remove all portal timings?", "Cancel", "Clear",
                            [self](FLAlertLayer*, bool clear) {
                                if (!clear) return;
                                self->m_timings.clear();
                                self->save();
                                self->rebuildList();
                            });
}

void SpeedTimingsPopup::onPage(int delta) {
    m_page += delta;
    rebuildList();
}
