// Layout check: after generating, scans the generated objects against the path the player
// actually took in the last (not dead) attempt and fixes or marks what can't be played or isn't
// needed. The path is the one recorded while generating, so it's exactly what the generator
// expected the player to do.

#include "LayoutGeneratorLayer.hpp"
#include "../PlayerData/PlayerData.hpp"
#include "../PoolObject/PoolObject.hpp"
#include <set>
#include <tuple>

namespace
{
    // the editor ground, objects completely below it can never be seen or touched
    constexpr float GROUND_Y = 90.f;

    struct PathSample
    {
        CCPoint pos;
        CCSize size;
        int state = 0;
        bool isClicking = false;
        // filled in between two recorded physics steps
        bool interpolated = false;
    };

    CCRect playerRect(const PathSample &sample, float scale = 1.f, float inset = 0.f)
    {
        float w = std::max(0.f, sample.size.width * scale - inset * 2.f);
        float h = std::max(0.f, sample.size.height * scale - inset * 2.f);
        return CCRect(sample.pos.x - w / 2.f, sample.pos.y - h / 2.f, w, h);
    }

    // strict overlap, only touching edges doesn't count
    bool overlaps(const CCRect &a, const CCRect &b)
    {
        return a.getMinX() < b.getMaxX() && b.getMinX() < a.getMaxX() &&
               a.getMinY() < b.getMaxY() && b.getMinY() < a.getMaxY();
    }

    // which player state bits a portal changes
    int portalStateMask(int tags)
    {
        if (tags & PoolTag::GAMEMODE)
            return PoolState::NOT_WAVE | PoolState::GAMEMODE_WAVE;
        if (tags & PoolTag::SPEED)
            return PoolState::SPEED_SLOW | PoolState::SPEED_NORMAL | PoolState::SPEED_2 |
                   PoolState::SPEED_3 | PoolState::SPEED_4;
        if (tags & PoolTag::SIZE_)
            return PoolState::SIZE_NORMAL | PoolState::SIZE_MINI | PoolState::SIZE_BIG;
        if (tags & PoolTag::GRAVITY)
            return PoolState::GRAVITY_NORMAL | PoolState::GRAVITY_REVERSE;
        return 0;
    }
}

std::vector<Ref<GameObject>> LayoutGeneratorLayer::validateLayout()
{
    auto mod = Mod::get();
    auto editor = LevelEditorLayer::get();
    const bool fix = mod->getSettingValue<bool>("layout-check-fix");

    // the path: the recorded trail of the last attempt, filled in between physics steps so a
    // lower tick rate (physics bypass) doesn't leave gaps that a spike can sit in
    std::vector<PathSample> path;
    const PlayerTrailData *prev = nullptr;
    for (auto &trail : m_playerTrail)
    {
        // spider teleports don't touch anything on the way
        if (trail.filled)
        {
            prev = nullptr;
            continue;
        }
        PathSample sample{trail.pos, trail.rectSize, trail.state, trail.isClicking};
        if (prev)
        {
            CCPoint delta = trail.pos - prev->pos;
            float dist = std::max(std::abs(delta.x), std::abs(delta.y));
            // a big jump is a teleport (spider, playtest restart), not movement
            if (dist > 3.f && dist < 60.f)
            {
                int steps = (int)std::ceil(dist / 3.f);
                for (int i = 1; i < steps; i++)
                {
                    PathSample mid = sample;
                    mid.pos = prev->pos + delta * ((float)i / steps);
                    mid.size = prev->rectSize;
                    mid.state = prev->state;
                    mid.isClicking = prev->isClicking;
                    mid.interpolated = true;
                    path.push_back(mid);
                }
            }
        }
        path.push_back(sample);
        prev = &trail;
    }
    std::sort(path.begin(), path.end(), [](const PathSample &a, const PathSample &b) { return a.pos.x < b.pos.x; });

    const float pathEndX = path.empty() ? -FLT_MAX : path.back().pos.x;

    // samples whose x is near [minX, maxX]
    auto samplesNear = [&](float minX, float maxX) {
        constexpr float reach = 32.f; // half of the largest player hitbox plus some
        auto begin = std::lower_bound(path.begin(), path.end(), minX - reach,
                                      [](const PathSample &s, float x) { return s.pos.x < x; });
        auto end = std::upper_bound(begin, path.end(), maxX + reach,
                                    [](float x, const PathSample &s) { return x < s.pos.x; });
        return std::make_pair(begin, end);
    };

    // collect the generated objects
    struct Entry
    {
        Ref<GameObject> object;
        PlacedInfo info;
        CCRect rect;
    };
    std::vector<Entry> entries;
    for (auto object : CCArrayExt<GameObject *>(editor->m_objects))
    {
        if (!object)
            continue;
        auto it = m_placedInfo.find(object->m_uniqueID);
        if (it == m_placedInfo.end() || it->second.attempt < 0)
            continue;
        entries.push_back({object, it->second, getObjectRect(object)});
    }

    int hazardsOnPath = 0;
    int unusedInteract = 0;
    int uselessPortals = 0;
    int duplicates = 0;
    int underGround = 0;
    int leftovers = 0;
    int untappedOrbs = 0;
    int fastPortalChains = 0;

    // whether the game's "used" flag works here: if nothing at all reports being used, the
    // flag can't be trusted and nothing is removed for being unused
    bool activationKnown = !m_activatedIds.empty();

    std::unordered_set<int> toRemove;
    std::vector<Ref<GameObject>> flagged;
    auto problem = [&](Entry &entry, int &counter, bool removable) {
        counter++;
        if (fix && removable)
            toRemove.insert(entry.object->m_uniqueID);
        else
            flagged.push_back(entry.object);
    };

    // duplicates: the same object at the same spot (e.g. placed twice on a platform)
    {
        std::set<std::tuple<long, long, int, bool, long>> seen;
        for (auto &entry : entries)
        {
            auto pos = entry.object->getPosition();
            auto key = std::make_tuple(std::lround(pos.x), std::lround(pos.y), entry.object->m_objectID,
                                       entry.object->m_isFlipY, std::lround(entry.object->getRotation()));
            if (!seen.insert(key).second)
                problem(entry, duplicates, true);
        }
    }

    // gamemode portals that were touched, for the portal chain check
    std::vector<float> touchedGamemodePortalX;

    for (auto &entry : entries)
    {
        if (toRemove.contains(entry.object->m_uniqueID))
            continue;
        const auto &rect = entry.rect;

        // left over from an attempt that died (only the part before the respawn point stays,
        // the rest is removed when the playtest restarts, this catches what slipped through)
        if (entry.info.attempt < m_attempt && rect.getMinX() > (path.empty() ? FLT_MAX : path.front().pos.x))
        {
            problem(entry, leftovers, true);
            continue;
        }

        // hidden below the ground
        if (rect.getMaxY() <= GROUND_Y && entry.info.kind != PlacedKind::DECO)
        {
            problem(entry, underGround, true);
            continue;
        }

        // only the part of the layout the player actually went through can be checked
        if (path.empty() || rect.getMinX() > pathEndX - 30.f || entry.info.attempt != m_attempt)
            continue;

        auto [begin, end] = samplesNear(rect.getMinX(), rect.getMaxX());

        switch (entry.info.kind)
        {
        case PlacedKind::HAZARD:
        {
            // a spike the player's hitbox goes through: placed behind the player, but on its path.
            // impossible to pass when playing it for real
            // only recorded positions, and the hitbox a bit smaller, so rounding can't make a
            // spike that the player only grazes count as being on the path
            for (auto it = begin; it != end; ++it)
            {
                if (!it->interpolated && overlaps(playerRect(*it, 1.f, 2.f), rect))
                {
                    problem(entry, hazardsOnPath, true);
                    break;
                }
            }
            break;
        }
        // blocks aren't checked: the player went through this attempt without dying, so a
        // block "inside" the path can only be a measuring error (the first version of the check
        // removed blocks the player was landing on or teleporting from this way)
        case PlacedKind::INTERACT:
        {
            const CCRect touchRect(rect.getMinX() - 2.f, rect.getMinY() - 2.f,
                                   rect.size.width + 4.f, rect.size.height + 4.f);

            bool touched = false;
            bool clicked = false;
            int stateBefore = 0;
            int stateAfter = 0;
            for (auto it = begin; it != end; ++it)
            {
                auto pr = playerRect(*it);
                if (overlaps(pr, touchRect))
                {
                    touched = true;
                    if (it->isClicking)
                        clicked = true;
                }
                else if (pr.getMaxX() <= touchRect.getMinX())
                    stateBefore = it->state;
                else if (pr.getMinX() >= touchRect.getMaxX() && !stateAfter)
                    stateAfter = it->state;
            }
            // the click can be registered a moment before the orb is reached (buffered)
            if (touched && !clicked && entry.info.tags & PoolTag::RING)
            {
                auto [b2, e2] = samplesNear(rect.getMinX() - 30.f, rect.getMaxX());
                for (auto it = b2; it != e2 && !clicked; ++it)
                    clicked = it->isClicking;
            }

            const bool activated = m_activatedIds.contains(entry.object->m_uniqueID);

            // the game itself says it was used: always part of the gameplay. a spider pad or orb
            // teleports the player in the same physics step it's hit in, so the recorded path
            // often never overlaps it, that's why the game's own flag comes first
            if (!activated)
            {
                if (touched || !activationKnown)
                {
                    // passed through an orb without clicking (a fake orb), or the game couldn't
                    // tell what was used: only selected, never removed
                    if (entry.info.tags & PoolTag::RING)
                    {
                        untappedOrbs++;
                        flagged.push_back(entry.object);
                    }
                    break;
                }
                // never used and nowhere near the path: does nothing in this run, but could be
                // hit by accident when playing and send the player off the path
                problem(entry, unusedInteract, true);
                break;
            }

            if (entry.info.tags & PoolTag::PORTAL)
            {
                int mask = portalStateMask(entry.info.tags);
                if (mask && touched && stateBefore & mask && stateAfter & mask &&
                    (stateBefore & mask) == (stateAfter & mask))
                {
                    // e.g. a ship portal while already a ship: changes nothing for the player, but
                    // GD moves the ground/ceiling to it, which the generator didn't plan for
                    problem(entry, uselessPortals, true);
                    break;
                }
                if (entry.info.tags & PoolTag::GAMEMODE)
                    touchedGamemodePortalX.push_back(rect.getMidX());
            }
            break;
        }
        default:
            break;
        }
    }

    // gamemode portals too close after each other: a mode that only lasts a few frames can't
    // really be played. only marked, removing one would change everything after it
    std::sort(touchedGamemodePortalX.begin(), touchedGamemodePortalX.end());
    for (size_t i = 1; i < touchedGamemodePortalX.size(); i++)
    {
        if (touchedGamemodePortalX[i] - touchedGamemodePortalX[i - 1] < 90.f)
        {
            fastPortalChains++;
            for (auto &entry : entries)
            {
                if (std::abs(entry.rect.getMidX() - touchedGamemodePortalX[i]) < .5f &&
                    entry.info.tags & PoolTag::GAMEMODE)
                    flagged.push_back(entry.object);
            }
        }
    }

    // remove, but keep what was removed so the report can put it back
    std::string removedSave;
    for (auto &entry : entries)
    {
        if (!toRemove.contains(entry.object->m_uniqueID))
            continue;
        std::string save = entry.object->getSaveString(editor);
        if (!save.empty())
        {
            removedSave += save;
            removedSave += ";";
        }
        m_placedObjectUniqueIds.erase(entry.object->m_uniqueID);
        m_placedInfo.erase(entry.object->m_uniqueID);
        editor->removeObject(entry.object, true);
    }

    // report
    std::vector<std::string> lines;
    auto line = [&](int count, const char *text) {
        if (count > 0)
            lines.push_back(fmt::format("<cy>{}</c> {}", count, text));
    };
    line(hazardsOnPath, "spikes on the player's path (impossible)");
        line(uselessPortals, "portals that change nothing");
    line(unusedInteract, "orbs, pads or portals never used and away from the path");
    line(duplicates, "duplicate objects");
    line(underGround, "objects hidden under the ground");
    line(leftovers, "objects left from attempts that died");
    const int fixable = hazardsOnPath + uselessPortals + unusedInteract + duplicates + underGround + leftovers;

    std::vector<std::string> marks;
    if (untappedOrbs > 0)
        marks.push_back(fmt::format("<cy>{}</c> orbs passed without clicking (fake orbs?)", untappedOrbs));
    if (fastPortalChains > 0)
        marks.push_back(fmt::format("<cy>{}</c> gamemode portals too close together", fastPortalChains));

    log::info("layout check: {} objects, {} problems{}, {} marked, {} removed on restarts",
              entries.size(), fixable, fix ? " removed" : "", marks.size(), m_failedAttemptObjectsRemoved);

    std::string text;
    if (lines.empty() && marks.empty())
        text = fmt::format("Checked <cg>{}</c> objects, no problems found.", entries.size());
    else
    {
        text = fmt::format("Checked <cg>{}</c> objects.\n", entries.size());
        if (!lines.empty())
        {
            text += fix ? "<cg>Removed:</c>\n" : "<co>Found (selected):</c>\n";
            for (auto &l : lines)
                text += l + "\n";
        }
        if (!marks.empty())
        {
            text += "<co>Selected, check by hand:</c>\n";
            for (auto &l : marks)
                text += l + "\n";
        }
    }
    if (m_attempt > 0)
        text += fmt::format("\nThe player died {} time(s) while generating. {} objects of those attempts were removed "
                            "and that part was generated again.",
                            m_attempt, m_failedAttemptObjectsRemoved);

    if (removedSave.empty())
        FLAlertLayer::create(nullptr, "Layout check", text, "OK", nullptr, 400.f)->show();
    else
    {
        // if the check removed something that was needed, one tap puts it all back
        createQuickPopup(
            "Layout check", text, "OK", "Restore",
            400.f,
            [removedSave](FLAlertLayer *, bool restore)
            {
                if (!restore)
                    return;
                auto editor = LevelEditorLayer::get();
                if (!editor)
                    return;
                auto restored = editor->createObjectsFromString(removedSave, true, true);
                log::info("layout check: restored {} objects", restored ? restored->count() : 0);
                editor->m_editorUI->updateButtons();
            });
    }

    return flagged;
}
