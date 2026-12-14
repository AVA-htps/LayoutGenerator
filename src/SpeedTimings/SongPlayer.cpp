#include "SongPlayer.hpp"

#include <filesystem>

using namespace geode::prelude;

SongPlayer::~SongPlayer() {
    release();
}

static std::string resolveSongPath(std::string file) {
    if (file.empty()) return file;

    std::error_code ec;
    if (std::filesystem::exists(std::filesystem::path(file), ec)) return file;

    // built-in songs are stored by file name only
    std::string full = CCFileUtils::sharedFileUtils()->fullPathForFilename(file.c_str(), false);
    if (!full.empty() && std::filesystem::exists(std::filesystem::path(full), ec)) return full;

#ifdef GEODE_IS_ANDROID
    // songs inside the apk
    if (full.rfind("assets/", 0) == 0) return "file:///android_asset/" + full.substr(7);
#endif
    return full.empty() ? file : full;
}

bool SongPlayer::loadEditorSong() {
    release();

    auto editor = LevelEditorLayer::get();
    if (!editor || !editor->m_level) return false;

    std::string file = editor->m_level->getAudioFileName();
    auto path = resolveSongPath(file);
    if (path.empty()) return false;
    m_name = std::filesystem::path(file).filename().string();

    auto engine = FMODAudioEngine::sharedEngine();
    if (!engine || !engine->m_system) return false;

    // accurate time: exact length and seeking for mp3 files
    auto result = engine->m_system->createStream(
        path.c_str(), FMOD_DEFAULT | FMOD_CREATESTREAM | FMOD_ACCURATETIME, nullptr, &m_sound);
    if (result != FMOD_OK || !m_sound) {
        log::warn("song player: could not open {} ({})", path, (int)result);
        m_sound = nullptr;
        return false;
    }
    if (m_sound->getLength(&m_lengthMS, FMOD_TIMEUNIT_MS) != FMOD_OK) m_lengthMS = 0;
    m_positionMS = 0;
    log::info("song player: loaded {} ({} ms)", path, m_lengthMS);
    return true;
}

bool SongPlayer::hasChannel() {
    if (!m_channel) return false;
    bool playing = false;
    // a paused channel still counts as playing, an ended one returns an invalid handle
    if (m_channel->isPlaying(&playing) != FMOD_OK || !playing) {
        m_channel = nullptr;
        return false;
    }
    return true;
}

void SongPlayer::play() {
    if (!m_sound) return;
    if (hasChannel()) {
        m_channel->setPaused(false);
        return;
    }
    // start over when the song already ended
    if (m_lengthMS > 0 && m_positionMS >= m_lengthMS) m_positionMS = 0;

    auto engine = FMODAudioEngine::sharedEngine();
    if (engine->m_system->playSound(m_sound, nullptr, true, &m_channel) != FMOD_OK || !m_channel) {
        m_channel = nullptr;
        return;
    }
    // follow the game's music volume, but stay audible when menu music is muted
    float volume = engine->m_musicVolume;
    m_channel->setVolume(volume > 0.f ? volume : 1.f);
    m_channel->setPosition(m_positionMS, FMOD_TIMEUNIT_MS);
    m_channel->setPaused(false);
}

void SongPlayer::pause() {
    if (!hasChannel()) return;
    getPositionMS();
    m_channel->setPaused(true);
}

void SongPlayer::togglePlay() {
    if (isPlaying()) pause();
    else play();
}

bool SongPlayer::isPlaying() {
    if (!hasChannel()) return false;
    bool paused = true;
    if (m_channel->getPaused(&paused) != FMOD_OK) return false;
    return !paused;
}

unsigned int SongPlayer::getPositionMS() {
    if (m_channel) {
        unsigned int pos = 0;
        if (hasChannel() && m_channel->getPosition(&pos, FMOD_TIMEUNIT_MS) == FMOD_OK) {
            m_positionMS = pos;
        } else if (!m_channel) {
            // the song played to the end
            m_positionMS = m_lengthMS;
        }
    }
    return m_positionMS;
}

void SongPlayer::seekMS(unsigned int ms) {
    if (m_lengthMS > 0) ms = std::min(ms, m_lengthMS);
    m_positionMS = ms;
    if (hasChannel()) m_channel->setPosition(ms, FMOD_TIMEUNIT_MS);
}

void SongPlayer::release() {
    if (m_channel) {
        bool playing = false;
        if (m_channel->isPlaying(&playing) == FMOD_OK) m_channel->stop();
        m_channel = nullptr;
    }
    if (m_sound) {
        m_sound->release();
        m_sound = nullptr;
    }
    m_lengthMS = 0;
    m_positionMS = 0;
}
