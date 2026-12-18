# Crash reports

When Spore crashes with Ribosome installed, Ribosome writes a report into `ribosome/crashes/`:

- `crash <date> <time>.txt`: what crashed and how the game got there, readable as it is.
- `crash <date> <time>.dmp`: a minidump for developers. It holds every thread's stack and the memory the
  crashing thread's stack points to, such as the objects the game was working on.

`ribosome.log` gets one line naming the crash and the report. The newest 10 reports are kept. To report a crash,
send the `.txt` and the `.dmp`.

## What the report holds

- **The game:** the game, its store and build, the Ribosome version, the app mode and stage, and the Windows
  version (or Wine's).
- **The crash:** the crash itself, at a named game function. The names come from the decompilation
  (`ribosome/data/functions.tsv`). For a DLL, the report gives the DLL and the nearest function it exports. A
  crash that reads or writes near address 0 is a null pointer.
- **The call stack:** the values on the crashing thread's stack that are return addresses, named the same way.
  The game's code keeps no frame pointers, so this is read from the stack rather than walked. The first few
  entries are the surest; entries further down may be left over from earlier calls.
- **Patched functions:** game functions on the stack whose first instruction another program has replaced with a
  jump, such as another mod loader's hook, and the DLL the jump goes to.
- **What was installed:** the mods and plugins, and every other DLL in the game that isn't part of Windows.
- **The log:** the last 40 lines of `ribosome.log`.

The report has no computer or user names. Paths in your own folders start with `%USERPROFILE%`.

## Crashes the game survives

Windows and Wine swallow a crash that happens while a program handles a window message. Some of Spore's frames
run inside one. So Ribosome writes the report the moment a crash happens in the game's code or in a mod's DLL,
before anything has a chance to swallow it. If the game carries on, the report says the crash may have been
caught: the game kept running, maybe in a bad state. At most three are written per run.

`[debug] crash_reports=0` in `ribosome.ini` turns crash reports off. With `[debug] crash_test=1`, the script
call `crashTest("game")` crashes the next frame inside game code, to try the reports out.

## The game's own reports

Spore has a crash reporter of its own, with or without mods. When the game closes on a crash, it writes
`Exception Report <computer> <date> <time> exception.txt` and `... minidump.mdmp` next to `SporeApp.exe`. Ribosome's
report comes first, and then the game's reporter runs as before. The game's reports name your computer and your
Windows user, so leave them out of public posts.

The game's call stack shows little more than the crashing address. `tools/crash/read_crash.py`, in the source
repository, reads one of its minidumps (or Ribosome's) the way Ribosome's report reads the stack. It works for
crashes without Ribosome installed, such as a game with other mod loaders:

    python3 tools/crash/read_crash.py "Exception Report ... minidump.mdmp" [--exe SporeApp.exe] [--dll NAME=PATH]

- `--exe` gives it the game's executable, so it keeps only real return addresses. It needs an unencrypted
  copy: GOG's, not Steam's.
- `--dll` does the same for a DLL in the dump.
