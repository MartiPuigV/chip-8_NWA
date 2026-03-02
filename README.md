# Chip-8 Emulator in C for NumWorks (NWA)

A Chip-8 Emulator written in C. It is in the form of an NWA (NumWorks App).

## Controls

Chip-8 uses a 4x4 keyboard, (left layout), and is mapped to
the layout on the right for the calculator:

    1 2 3 C         7 8 9 (
    4 5 6 D         4 5 6 x
    7 8 9 E         1 2 3 +
    A 0 B F         0 . E A     (NB: E and A are x10^ and Ans)

Each game has different binds, but uses only those keys!

For the emulator UI:

| **Key**           | **Action**                    |
| ----------------- | ----------------------------- |
| `OK`              | Opens ROM selection menu      |
| `Return`          | Reloads current ROM           |
| `Var`             | Toggles debugging text        |
| `Toolbox`         | Toggles pause                 |
| `Backspace`       | Step program (only in pause)  |

## Usage

For NWA, simply flash the `.nwa` binary using the official NumWorks [app flasher](https://my.numworks.com/apps).
To load a ROM, find your desired ROM by searching for it online, most of them should be free and easy to find.

Use this unofficial (but very handy) [site](https://yaya-cout.github.io/Numworks-connector/#/) to load your ROMs
to your calculators filesystem. Ensure it ends in `.c8` or it won't be recognized. Having a long filename may
be ugly in the menu selection -- please keep it simple for your own sake. Eg. `Tetris.ch8`

## Credits

(For links to docs, see `/resources`)

Thanks to Thomas P. Greene (AKA Cowgod) for his documentation

Thanks to tobiasvl for his documentation/guide

Thanks to the Emulator Development Discord for being very helpful (@Janitor Raus, @Gulrak)

Thanks to Yaya-Cout for the storage API for NWAs

Thanks to online ROMs from various sources to test the emulator (mostly @Timendus)

