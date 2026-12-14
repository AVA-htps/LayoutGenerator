#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>

#include "SongPlayer.hpp"
#include "SpeedTimings.hpp"

using namespace geode::prelude;

// In-editor popup for choosing at which second the generator places a portal.
// Has a player for the level's song with a seek slider and a marker button.
class SpeedTimingsPopup : public geode::Popup {
   public:
    static SpeedTimingsPopup* create();

   protected:
    static constexpr int ROWS_PER_PAGE = 4;

    std::vector<speed_timings::Timing> m_timings;

    int m_selectedPortal = 202;

    int m_page = 0;

    CCMenu* m_menu = nullptr;

    CCMenu* m_listMenu = nullptr;

    CCLabelBMFont* m_emptyLabel = nullptr;

    CCLabelBMFont* m_pageLabel = nullptr;

    CCLabelBMFont* m_selectedLabel = nullptr;

    geode::TextInput* m_timeInput = nullptr;

    std::vector<std::pair<int, CCMenuItemSpriteExtra*>> m_portalButtons;

    // song player
    SongPlayer m_player;

    Slider* m_slider = nullptr;

    float m_sliderWidth = 0.f;

    CCNode* m_markerNode = nullptr;

    CCLabelBMFont* m_clockLabel = nullptr;

    CCLabelBMFont* m_songLabel = nullptr;

    CCMenuItemSpriteExtra* m_playButton = nullptr;

    bool m_shownAsPlaying = false;

    // the slider is being dragged, seek when it is let go
    bool m_isDragging = false;

    unsigned int m_dragTargetMS = 0;

    // seconds since the last slider callback
    float m_dragIdleTime = 0.f;

    ~SpeedTimingsPopup() override;

    bool init();

    void initPlayer(CCSize const& size);

    void update(float dt) override;

    void onClose(CCObject*) override;

    void keyDown(cocos2d::enumKeyCodes key, double p1) override;

    void load();

    void save();

    void rebuildList();

    void rebuildMarkers();

    void updatePortalButtons();

    void updatePlayButton();

    void updateClock(unsigned int ms);

    void addTiming(float time, int objectId);

    void onAdd();

    void onMark();

    void onSlider(CCObject*);

    void onStep(int deltaMS);

    void onSeekTo(size_t index);

    void onSetPortal(size_t index);

    void onRemove(size_t index);

    void onClearAll();

    void onPage(int delta);
};

// sprite of a portal for the popup and the editor button
CCNode* createPortalSprite(int objectId);
