# Music Idea Tagger

A Qt 6 desktop app for browsing, auditioning and categorising the musical
recordings you make on your phone.

Point it at a folder (e.g. wherever your phone syncs voice memos to). It finds
the audio files recursively (m4a, mp3, wav, opus, ogg, flac, aac, amr, 3gp, …)
and **never modifies them**. Everything you add is stored separately in SQLite:

- Linux: `~/.local/share/music-idea-tagger/library.sqlite`
- Settings: `~/.config/music-idea-tagger/settings.ini`

Recordings are identified by a content fingerprint, not their path, so renaming
or moving files (or re-syncing them into a new folder) keeps their tags.

## What you can record about each take

Title, status (Unsorted → Idea → Developing → Used / Discard), 0–5 star rating,
colour label, free-form tags (e.g. `riff`, `chorus`, `song: lantern`), musical
key, BPM and notes.

## At a glance

- Rows are tinted by colour label, with status and tags shown as coloured chips.
- Sidebar filters by status, colour and tags (tick several tags to AND them), with counts.
- "Active" hides discarded takes; "(untagged)" finds what still needs sorting.
- Search covers titles, file names, tags, notes and keys.
- The recording date is read from phone-style file names
  (`Recording_20240312_183005`, `2024-06-01 09.15.22`, `Voice 230501_121500`),
  falling back to the file's timestamps.

## Keys (in the list)

| Key | Action |
|---|---|
| Space | Play / pause |
| Enter / double-click | Play from start |
| ← / → | Seek ∓5 s |
| 0–5 | Rate the selection |
| F2 / Ctrl+T | Edit title / add tag |
| Right-click | Bulk status, colour, rating, tags |
| Ctrl+F, Ctrl+O, F5 | Search, open folder, rescan |

Turn on **Auto-play on select** to step through a batch with the arrow keys.

## Build & run

```sh
make                      # builds if needed, then opens the app (reopens your last folder)
make DIR=~/Recordings     # open a specific folder
make clean
```

Requires Qt 6.5+ (Widgets, Multimedia, Sql with the SQLite driver, Concurrent) and CMake.

Or with CMake directly:

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/music-idea-tagger [folder]
```
