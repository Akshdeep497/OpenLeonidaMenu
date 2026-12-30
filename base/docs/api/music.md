# Music

`music.hpp`

Plays the songs in `/data/<id>/music/` on the console, which the loader makes when it is not there. They take the place
of one of the game's radio stations, so they sound like the radio does and stop when it is off.

```cpp
constexpr uint16_t stationNumber = 64;

void playFirst() {
    Music::replaceStation(stationNumber);
    Music::play(0);
}

void playNext() {
    static int32_t song;
    if (Music::state() == Music::State::Ended) {
        song = (song + 1) % Music::songCount();
        Music::play(song);
    }
}

const Feature musicFeature = {.background = playNext};

constexpr Item items[] = {
    Action("Play my music", playFirst).needs(needs<musicNeeds>),
};
```

The number of a station is the 16 bits at `+0x08` of the game's data about it. The player still has to tune to it, and
it has to play something itself: only sounds that the game makes can be replaced.

| | |
|---|---|
| `songCount()` | at most 160, sorted by the names of the files |
| `songName(song)` | the name of the file, without its ending |
| `songTitle(song)`, `songArtist(song)` | what the file says about itself; without a title the name of the file, and without an artist an empty text |
| `readFolder()`, `isReadingFolder()` | looks for new songs |
| `play(song)`, `stop()`, `setPaused(paused)` | one song; another follows without a gap when it is asked for at the end |
| `state()` | `Stopped`, `Loading`, `Playing`, `Ended`, or `Failed` for a file that cannot be read |
| `time()`, `length()` | in seconds |
| `replaceStation(number)` | 0 gives the station back to the game |

Files can be MP3, FLAC, OGG (Vorbis), or WAV with 16, 24 or 32 bits. The title and the artist come from the ID3 tag of an
MP3 file, the comments of a FLAC or OGG file, and the `INFO` list or the ID3 tag of a WAV file. Symbols that the fonts of
the game do not have are left out. A title in letters that they do not have, such as Arabic ones, counts as none, and so
does a Chinese, Japanese or Korean one while the game runs in another language.
