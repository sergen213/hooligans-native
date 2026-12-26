# The platform layer

`XIIIGame.dll` stands between the game and Windows. It exports 285 functions. The program file imports 179 of them, `Logix.dll` three of
these (time, debug text, debug mode), and the other 106 are called by nobody. The program and `Logix.dll` ask Windows itself only for
functions of `KERNEL32.dll`. So when the 179 functions are ours, nothing uses the emulated DirectDraw, DirectSound, DirectShow, GDI, window
and multimedia functions any more.

`src/platform` replaces the file. This page lists what the functions do, which state they share, and what does the work now.

## What the program sees

* Every object is a number for the program: it stores what it gets and hands it back. Only four things have a layout that both sides know:
  colours (blue, green, red), rectangles and colour keys for copying, the clock (year to milliseconds), and the event that input handlers
  receive.
* Pixels are the exception: `GetPixelAddress` gives the address of a pixel, and the program reads and writes there. They must lie below 4 GiB.
* Missing objects are allowed almost everywhere: the function writes a line to `Debug.txt` and returns 0.
* All functions run on the thread of the game. Input comes from the thread of the window and waits in a queue.

## Functions that are called

"Exe" is `Hooligans.exe`; "both" means `Logix.dll` as well. "Before" names our code that did the work behind the emulated Windows functions.

### Start, loop and end

| Functions | Called by | What they do | State | Before |
|---|---|---|---|---|
| `InitializeRTS`, `InformRTS` | exe | reads `XIIIHooligans.ini`, opens window, sound and archive, then calls the program's own start function | everything below | `user32`, `ddraw`, `dsound`, `kernel32` |
| `RunRTS` | exe | main loop: calls the timer function when a step is due; without a running timer it only handles messages | timer, messages | `src/game/timing.cpp` made it sleep |
| `HandleMessages` | exe | takes everything out of the message queue; once in each step | messages, input switch | `user32` |
| `ExitRTS`, `ErrorMessage` | exe | asks the program, calls its end function, gives everything back, ends the process | everything | `kernel32` |
| `DebugMessage`, `GetDebugMode` | both | writes to `Debug.txt`; says whether that is on | debug file | files |
| `GetDebugLevel` | exe | how much to write, 0 to 4 | debug file | – |

### Time

| Functions | Called by | What they do | State | Before |
|---|---|---|---|---|
| `GetSystemUpTime` | both | milliseconds, monotonic | – | `kernel32` |
| `GetLocalClock`, `ClockToStamp` | exe | date and time of day; packs them into two numbers | – | `kernel32` |
| `CreateTimer`, `SetTimer`, `StartTimer`, `StopTimer`, `DestroyTimer` | exe | the one timer of the game: a function and the length of a step | the timer | – |

### Files

| Functions | Called by | What they do | State | Before |
|---|---|---|---|---|
| `OpenFile`, `CloseFile`, `ReadFile`, `WriteFile`, `SeekFile`, `FlushFile`, `GetFileError` | exe | files with a buffer | open files | `winmm`, `files` |
| `OpenCompound`, `CreateCompound`, `CloseCompound`, `LookupCompound`, `AppendCompound`, `UpdateCompound`, `GetCompound`, `SetCompound`, `GetCompoundCount`, `GetCompoundInfo`, `GetCompoundName`, `GetCompoundFile` | exe | archives (`.x13`): a list of names with place and length, sorted by name. One archive is the current one; pictures and sounds are looked up in it first | the current archive | files |
| `RemoveFile`, `RenameFile`, `OpenFolder`, `ReadFolder` | exe | delete, rename, list a folder | – | `files` |
| `GetFolderName`, `SetFolderName` | exe | folders for archives, pictures, sounds, films, the program, the disc | nine folder names | `kernel32` |
| `ValidateFileName`, `AbsoluteFileName`, `RelativeFileName`, `AppendToPath` | exe | work on names, with the ending of a file type | table of file types | – |
| `GetFirstStandardFileInfo`, `GetLastStandardFileInfo`, `GetFirstCustomFileInfo`, `GetLastCustomFileInfo`, `GetIconName`, `GetIconData`, `SetIconData` | exe | 19 known file types and their icons, used by dialogs for files | table of file types | – |

### Pictures

A graphic is a rectangle of 16-bit pixels (5-6-5), an alpha a table with one byte for each pixel.

| Functions | Called by | What they do | State | Before |
|---|---|---|---|---|
| `CreateGraphic`, `LoadGraphic`, `DestroyGraphic`, `GetGraphicSize`, `FillGraphic`, `GetGraphicPixel` | exe | make, load (own format in a `.bmp` name), delete, measure, fill | – | `ddraw`; format: `src/base/image.cpp` |
| `SetGraphicMemory`, `GetGraphicMemory`, `ResetGraphicMemory`, `VolatileGraphic`, `LostGraphic`, `SafeToLockGraphic`, `SelectGraphic`, `UnselectGraphic` | exe | video memory or main memory, and what followed from it in 2002 | place of new graphics | `ddraw` |
| `LockGraphic`, `UnlockGraphic`, `GetPixelFormat`, `GetPixelAddress` | exe | access to pixels; the access also has a pen position | – | `ddraw` |
| `SelectPixelAt`, `SelectPixelX`, `SelectPixelY`, `MovePixelX`, `NextPixelX`, `NextPixelLine`, `GetPixelX`, `GetPixelY` | exe | move the pen | pen | – |
| `GetPixelColor`, `SetPixelColor`, `GetPixelColorAt`, `SetPixelColorAt`, `NextLine`, `FillNextRectangle` | exe | read and draw at the pen | pen | – |
| `ReplaceInkAndPaper`, `ReplacePaper`, `BlendPixel`, `BlendPlain`, `BlendTransparent`, `BlendAlpha`, `BlendMask` | exe | recolour or mix a rectangle at the pen: constant share, with one colour left out, or with an alpha | pen | – |
| `GetColor`, `GetRed`, `GetGreen`, `GetBlue`, `ConvertRGB`, `MatrixInt` | exe | colour to pixel value and back; a * b / c | pixel format | – |
| `LoadAlpha`, `CreateAlpha`, `DestroyAlpha`, `GetAlphaSize`, `ExtractAlpha` | exe | tables of transparency (`.a13`) | – | files |
| `GraphicToGraphic`, `StretchGraphicToGraphic`, `PartialGraphicToGraphic` | exe | copy between graphics, with colour key, clipped or scaled. The partial copy ignores its colour key, a fault of the original | – | `pixels` |

### Screen

| Functions | Called by | What they do | State | Before |
|---|---|---|---|---|
| `ScreenWidth`, `ScreenHeight`, `BitsPerPixel` | exe | size of the picture | screen | `src/game/viewport.cpp` freed them from a fixed list |
| `CreateViewport`, `DestroyViewport`, `MoveViewport`, `GetViewportBounds`, `GraphicToViewport`, `StretchGraphicToViewport` | exe | rectangles of the back buffer, and copies into them | back buffer | `ddraw`, `pixels` |
| `BeginScreenUpdate`, `EndScreenUpdate`, `GetBackground`, `StopBackground` | exe | shows the next picture of running films; draws the pointer and shows the back buffer | screen, films, pointer, regions | `ddraw` |
| `PrintViewport` | exe | prints a part of the screen; answers no without a printer | – | never worked |

### Input

| Functions | Called by | What they do | State | Before |
|---|---|---|---|---|
| `SetInputHandlers`, `StartInput`, `StopInput` | exe | 13 functions of the program for keys, characters and the mouse; on and off | input | `user32` |
| `CreateRegion`, `DestroyRegion`, `MoveRegion`, `OrderRegion`, `CompareRegion`, `LastRegion`, `PreviousRegion` | exe | rectangles that take part in input, in an order from back to front | list of regions | – |
| `KeyPressed`, `MapControlKeys` | exe | state of a key; keys with a fixed meaning such as Alt+F4 | keys | `user32` |
| `LoadCursor`, `DestroyCursor`, `SelectCursor`, `EnableCursor`, `DisableCursor`, `GetCursorPosition`, `SetCursorOffset` | exe | the pointer of the menus | pointer | `src/game/cursor.cpp` hands it to the desktop |
| `SupportedJoysticks`, `ValidJoystick`, `CreateJoystick`, `DestroyJoystick`, `SetJoystickEmulation` | exe | two joysticks, none of them connected; the window turns controllers into mouse and keys | – | `winmm` |

### Sound and films

| Functions | Called by | What they do | State | Before |
|---|---|---|---|---|
| `LoadSound`, `DuplicateSound`, `DestroySound`, `PlaySound`, `StopSound`, `PauseSound`, `ResumeSound`, `PlayingSound`, `GetSoundSize`, `GetSoundPosition`, `SetSoundPosition`, `GetSoundVolume`, `SetSoundVolume`, `GetSoundPan`, `SetSoundPan` | exe | sounds (`.wav`); duplicates share the samples. Volume -100 to 0, balance -100 to 100 | – | `dsound`, `src/audio` |
| `PlayCDAudio`, `StopCDAudio`, `PauseCDAudio`, `ResumeCDAudio`, `PlayingCDAudio` | exe | music from the tracks of the disc | the player | `winmm`, `src/audio` |
| `GetMasterVolume`, `SetMasterVolume`, `GetCDAudioVolume`, `SetCDAudioVolume` | exe | volume of everything and of the music, kept between two starts | volumes | `win32/mixer.cpp` |
| `OpenMovie`, `CloseMovie`, `SetMovieDisplay`, `PlayMovie`, `StopMovie`, `PauseMovie`, `ResumeMovie`, `PlayingMovie`, `GetMoviePosition`, `SetMoviePosition`, `GetMovieDuration` | exe | films, drawn into a graphic at the start of each screen update; milliseconds | running films | `amstream`, `src/video` |

## How it works now

`provide_exports` (`src/platform/exports.cpp`) offers the 179 functions under their old names and addresses, and the file is not loaded any
more. Only `HGN_PORT=original` still takes it, together with the emulated Windows functions in `src/compare/win32`. `tests/platform` starts the
user's own file beside our functions and compares both.

| Files in `src/platform` | Work |
|---|---|
| `program`, `events`, `input` | start, main loop and end; the queue of events; regions and handlers |
| `settings`, `names`, `report` | the settings file, folders and types of files, `Debug.txt` |
| `drive`, `files`, `archive` | the game's folder with the save folder over it, open files, archives |
| `graphic`, `picture_file`, `pixels`, `alpha`, `screen`, `pointer` | pictures, bitmap files, drawing, the finished picture |
| `film`, `sound`, `cd_audio` | films, sounds, music and volumes, all through one mixer |

What differs on purpose:

* There is no joystick (controllers act as mouse and keyboard) and no printer. A pixel always has 16 bits, and the picture may have any size.
* The original decoded bitmaps with one bit for each pixel wrongly. None of the game's files has that format; ours are right.
* When the selected pointer is destroyed it is no longer drawn; the original drew from memory that was free.
* Messages for the player have our own words.

Faults that stay: the colour key of `PartialGraphicToGraphic` is never used, and clipping moves a rectangle instead of cutting it;
`BlendMask` reads its table as if it had the width of the rectangle; `OpenMovie` returns the time of one picture, not of the film; before
the first `PlayCDAudio` the track number counts the data track; names of sounds with fewer than three letters are not looked up in the
folder for sounds.

## Functions that nobody calls

They are not rewritten, because nothing could show whether they are right, and the finished program would never run them. By subject:

* pictures: single lines and rectangles, pixels by red, green and blue, saving, printing and other changes (27), background pictures (3)
* names of files, volumes and folders, copies for safety (22)
* archives: checking, packing, inserting, deleting, extracting (10). Packing also happens when a changed archive is closed; that is rewritten
* configuration files (9): the start function reads `XIIIHooligans.ini` itself
* joystick axes and buttons (7), names of keys and switches for the fixed ones (5), pointer (3), regions (5)
* setting and formatting clocks (6), modules (3), other start functions and debug switches (5), counting music tracks (1)
