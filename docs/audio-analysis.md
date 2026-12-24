# Audio and film analysis

## 1. Sounds

The game uses DirectSound 1 with software 3D buffers. `src/win32/dsound.cpp` provides them on a mixer that writes to SDL3 audio.

| Topic | Behaviour |
|---|---|
| Formats | PCM with 8 or 16 bits, mono or stereo, any rate; others are refused with a warning |
| Copies of a buffer | share the sample data, so repeated sounds need no extra memory |
| Volume and balance | hundredths of a decibel, as in DirectSound |
| 3D | loudness falls with distance between the minimum and the maximum; direction becomes left and right at equal power |
| Not implemented | Doppler effect, sound cones, EAX. The settings are stored and returned, but not audible |
| Output channels | the engine's own default is one channel; the program sets two in `XIIIHooligans.ini` |
| No sound device | the game runs on without sound |

## 2. Music

The music is on audio tracks of the disc. The engine plays them through MCI, the Windows interface for CD drives.
`src/win32/winmm.cpp` answers these commands from `music/trackNN.wav`, which the importer creates from the disc image.

* Commands: open, play from and to, stop, pause, resume, and the status questions for track, position, length and state.
* The next track follows by itself, as on a real drive.
* Track 08 of the USA image is silent from beginning to end. The European one has sound. Whether every USA disc is like that is
  unknown.
* Track 02 starts after its silent lead-in of 2 seconds, which is not imported.
* The game finds no Windows mixer device, so its own music slider has no effect. The launcher has a volume for music.

## 3. Volumes

The launcher has volumes for everything, music and effects. They are applied in the mixer after the game's own values. Films count
as music.

## 4. Films

The `.m13` files are AVI files with Indeo 5 video. The engine opens them through DirectShow's streaming objects and asks for the
current picture on every tick. `src/win32/amstream.cpp` provides these objects, and `src/video/movie.cpp` decodes with FFmpeg.

* The time comes from the clock, not from counted pictures. A slow computer skips pictures and stays in step.
* Subtitles are separate films of 640x40 pixels that run beside the main film.
* 184 of 1212 packets in `subtitlvl1.m13` contain no new picture. The previous one stays, as intended by the format.

## 5. Not verified

* Nobody has listened to the result yet. All runs used an output without a loudspeaker.
* Comparison of the 3D loudness with the original.
