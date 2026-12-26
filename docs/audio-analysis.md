# Audio and film analysis

**Since 2026-12-26 the game does this itself (`src/platform`).** The files named below answer the original program in developer builds, and the game keeps the
same behaviour.

## 1. Sounds

The game uses DirectSound 1 with software 3D buffers. `src/compare/win32/dsound.cpp` provides them on a mixer that writes to SDL3 audio.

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
`src/compare/win32/winmm.cpp` answers these commands from `music/trackNN.wav`, which the importer creates from the disc image.

* Commands: open, play from and to, stop, pause, resume, and the status questions for track, position, length and state.
* The next track follows by itself, as on a real drive.
* Track 08 of the USA image is silent from beginning to end. The European one has sound. Whether every USA disc is like that is
  unknown.
* Track 02 starts after its silent lead-in of 2 seconds, which is not imported.

## 3. Volumes

The options page of the game has sliders for everything, CD music and effects. The game sets the first two through the Windows mixer
device. `src/compare/win32/mixer.cpp` provides such a device with exactly these two volumes. They act on this program's own sound only and
never on the volume of the desktop. Windows remembers them between two starts, and the game relies on that, so they are kept in
`volume.txt` beside the saves.

The launcher has the same three volumes. Both sets multiply. Films count as music there.

A starting sound has its full level from the first sample. An earlier version ignored the user's volume for the first 10 ms, which was
audible as a click; `tests/audio` guards this.

## 4. Films

The `.m13` files are AVI files with Indeo 5 video. The engine opens them through DirectShow's streaming objects and asks for the
current picture on every tick. `src/compare/win32/amstream.cpp` provides these objects, and `src/video/movie.cpp` decodes with FFmpeg.

* The time comes from the clock, not from counted pictures. A slow computer skips pictures and stays in step.
* Subtitles are separate films of 640x40 pixels that run beside the main film.
* 184 of 1212 packets in `subtitlvl1.m13` contain no new picture. The previous one stays, as intended by the format.

## 5. Comparison with the disc

The mixed output of a mission was written to a file and compared with the imported tracks. Effects were switched off for this.

| Track | Correlation with the file | Level |
|---|---:|---:|
| 06 | 0.9999 | 100.1 % |
| 09 | 0.9999 | 100.2 % |

Neither recording has a gap: track 09 was compared second by second for 12 seconds. The other tracks were not played in these runs.

## 6. Not verified

* Nobody has listened to the result yet. All runs used an output without a loudspeaker.
* Comparison of the 3D loudness with the original.
