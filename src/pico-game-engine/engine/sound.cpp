#include "sound.hpp"

#ifdef ENGINE_SOUND_INCLUDE
#include ENGINE_SOUND_INCLUDE
#endif

Sound::Sound()
{
#ifdef ENGINE_SOUND_INIT
    ENGINE_SOUND_INIT();
#endif
}

Sound::~Sound()
{
    stop();
#ifdef ENGINE_SOUND_DEINIT
    ENGINE_SOUND_DEINIT();
#endif
}

void Sound::playNote(const SoundNote &note)
{
#ifdef ENGINE_SOUND_PLAY_STEREO_FREQUENCY
    ENGINE_SOUND_PLAY_STEREO_FREQUENCY(note.leftFrequency, note.rightFrequency, note.durationMs);
#elif defined(ENGINE_SOUND_PLAY_MONO_FREQUENCY)
    ENGINE_SOUND_PLAY_MONO_FREQUENCY(note.leftFrequency, note.durationMs);
#else
    (void)note;
#endif
}

void Sound::playPCMSample(const int16_t *samples, int count)
{
#ifdef ENGINE_SOUND_PLAY_PCM
    ENGINE_SOUND_PLAY_PCM(samples, count);
#else
    (void)samples;
    (void)count;
#endif
}

void Sound::playWAV(const char *path)
{
#ifdef ENGINE_SOUND_PLAY_WAV
    ENGINE_SOUND_PLAY_WAV(path);
#else
    (void)path;
#endif
}

void Sound::stop()
{
#ifdef ENGINE_SOUND_STOP
    ENGINE_SOUND_STOP();
#endif
}

void Sound::setSong(const SoundSong &song)
{
    currentSong = song;
    currentNoteIndex = 0;
    time = 0;
}

void Sound::tick()
{
    time++;

    if (currentSong.notes == nullptr || currentNoteIndex >= currentSong.noteCount)
    {
        return; // No song or finished
    }

    // will come back to here later
}