#pragma once

#include "../PoolObject/PoolEnums.hpp"
#include "../SpeedTimings/SpeedTimings.hpp"
#include <Geode/Geode.hpp>

using namespace geode::prelude;

class PlayerData;
class PlayerTrailData;
class PoolObject;

class LayoutGeneratorLayer : public CCLayer
{
public:
    static LayoutGeneratorLayer *create();

protected:
    bool m_isBuilding = false;

    float m_boundsCeil = 0.f;

    float m_boundsFloor = 0.f;

    bool m_canPlaceNextFrame = false;

    float m_elapsedTime = 0.f;

    // current time in the song, taken from the game's level time
    float m_songTime = 0.f;

    int m_fishId = 0;

    float m_gamemodePortalY = 0.f;

    int m_halfBeatCount = 0;

    // show a warning once per session when generating in platformer mode
    bool m_hasShownPlatformerWarning = false;

    bool m_hasTappedThisGamemode = false;

    bool m_isClickingLastFrame = false;

    const PoolObject *m_lastPlacedFish = nullptr;

    CCPoint m_lastPlacedFishPos;

    GameObject *m_lastPlacedJumpIndicator = nullptr;

    PoolState m_lastPlayerGamemode = PoolState::GAMEMODE_CUBE;

    CCPoint m_lastSpikeBottomPos;

    CCPoint m_lastSpikeTopPos;

    int m_placeAgainTimer = -1;

    std::unordered_set<int> m_placedObjectUniqueIds;

    // stores the player position to check if the playtest is paused
    // also has the benefit of not spamming objects in platformer
    CCPoint m_playerPosPauseCheck;

    std::vector<PlayerTrailData> m_playerTrail;

    PoolTap m_shouldTap = PoolTap::NO;

    int m_shouldTapTimer = -1;

    float m_tapBalance = 0.f;

    // custom portal timings (empty if disabled)
    std::vector<speed_timings::Timing> m_speedTimings;

    size_t m_speedTimingIndex = 0;

    // speed portals are only placed by the timings (at least one speed timing exists)
    bool m_useCustomSpeedTimings = false;

    // same for gamemode, gravity and size portals
    bool m_timedGamemodes = false;

    bool m_timedGravity = false;

    bool m_timedSize = false;

    // portals whose time has come but that couldn't be placed yet, at most one per category
    std::vector<int> m_pendingPortals;

    // ticks to wait before placing the next timed portal
    int m_speedPortalCooldown = 0;

    // the generator decides at a fixed rate of game time (see TICK), not once per frame, so the
    // result doesn't depend on fps, physics bypass / tps or speedhack
    float m_tickAccumulator = 0.f;

    // what was placed, for the layout check after generating
    enum class PlacedKind : uint8_t { DECO, SOLID, HAZARD, INTERACT };
    struct PlacedInfo
    {
        int attempt = 0;
        PlacedKind kind = PlacedKind::DECO;
        int tags = 0;
    };
    std::unordered_map<int, PlacedInfo> m_placedInfo;

    // playtest attempt, goes up every time the player dies and the playtest restarts
    int m_attempt = 0;

    // objects removed because they were left over from an attempt that died
    int m_failedAttemptObjectsRemoved = 0;

    // orbs, pads and portals the game itself says the player used in the last attempt, read
    // right before the playtest stops (the editor resets them after that)
    std::unordered_set<int> m_activatedIds;

    // song time when the player entered the current gamemode
    float m_gamemodeStartTime = 0.f;

protected:
    bool init() override;

    void reset();

    // reads and parses the custom portal timings setting
    void loadSpeedTimings();

    // places a pending timed portal if possible, returns the placed fish
    const PoolObject *updateSpeedTimings(PlayerData *pd);

    // start building
    void buildStart();

    // stop building (via the EditorUI, which later calls playtestStopped)
    void buildStop();

    void update(float dt) override;

    // creates an object in the LevelEditorLayer and adds it to m_placedObjectUniqueIds
    GameObject *createObject(int key, CCPoint position);

    // the player died and the playtest restarted at respawnX: remove what the dead attempt
    // placed from there on, the new attempt generates that part again
    void removeFailedAttemptObjects(float respawnX);

    // scans the generated layout against the path the player took and fixes or marks
    // impossible spots and extra objects (LayoutValidator.cpp). returns the objects that
    // should be selected for the user to look at
    std::vector<Ref<GameObject>> validateLayout();

    const PoolObject *fishLegally(PlayerData *pd, float dt, int excludeTags, int requireTap);

    // returns whether the object was actually placed
    bool placeFish(PlayerData *pd, const PoolObject *fish, bool dedup = false, bool useLastY = false);

    void placeCreditText(std::string text, CCPoint pos);

    void placeDBlock(CCPoint pos);

    void placeDebugTrailBar(CCPoint pos);

    void placeDebugTrailClicking(CCPoint pos, bool isClicking);

    void placeJumpIndicator(CCPoint pos, int state);

    void placeLabel(std::string text, CCPoint pos);

    void placeSpikeBoundary(
        bool bottom,
        CCPoint bottomPos,
        bool top,
        CCPoint topPos,
        const PlayerTrailData &midTrail,
        float dedupDistance);

    void placeSpikeInBounds(CCPoint pos, const PlayerTrailData &trail, bool flipY);

    bool doesRectInterfereWithTrail(CCRect rect, float playerX, bool isBlock, bool isMini);

    void fillSpiderTrail(CCPoint pos);

    bool isOutOfBounds(float y, float height, bool hasUpperBound, float boundsCeil, float boundsFloor);

    bool isOutOfBounds(float y, float height, PlayerData *pd);

    bool isOutOfBounds(float y, float height, const PlayerTrailData &trail);

    GameObject *getObjectNearPoint(CCPoint point, float radius, int objectId = -1);

    CCRect getObjectRect(GameObject *obj);

public:
    bool getIsBuilding();

    // called right before the editor stops the playtest
    void capturePlaytestState();

    void onBuildButton(CCObject *);

    void onSettingsButton(CCObject *);

    void onSpeedTimingsButton(CCObject *);

    // checks the selection or the whole level for duplicates and objects that can't matter
    void onCleanupButton(CCObject *);

    void playtestStopped();
};
