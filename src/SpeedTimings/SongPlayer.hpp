#pragma once

#include <Geode/Geode.hpp>

#include <string>

// Plays the level's song on its own FMOD channel, so it doesn't touch the game's music state.
// Used by the timings popup to listen to the song, seek and place markers.
class SongPlayer {
   public:
    ~SongPlayer();

    // loads the song of the level that is open in the editor, returns false if it can't be played
    bool loadEditorSong();

    // display name of the loaded song file
    std::string const& getName() const { return m_name; }

    bool isLoaded() const { return m_sound != nullptr; }

    void play();

    void pause();

    void togglePlay();

    bool isPlaying();

    // current position in milliseconds
    unsigned int getPositionMS();

    unsigned int getLengthMS() const { return m_lengthMS; }

    void seekMS(unsigned int ms);

    void release();

   protected:
    FMOD::Sound* m_sound = nullptr;

    FMOD::Channel* m_channel = nullptr;

    unsigned int m_lengthMS = 0;

    // position kept while there is no channel (paused before the first play, or the song ended)
    unsigned int m_positionMS = 0;

    std::string m_name;

    bool hasChannel();
};
