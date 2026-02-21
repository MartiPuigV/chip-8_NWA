# Chip-8 Emulator in C for NumWorks (NWA)

A Chip-8 Emulator written in C. It is in the form of an NWA (NumWorks App), but can easily
be ported to any other platform. The graphics are done via a pixel array, and the keyboard
is an array of key flags. Only very little functionality is exclusive to thee `eadk` (NWA) API.

You only need a `rand_byte()`, `wait_ms(ms)`, `set_pixel(x, y, color)` and `get_key_state(key)`
to port this to any platform. The ROM can then be loaded into a uint8_t array, through a file read
or similar.

I have not implemented it, but if you want to stay true to the original chip-8, you should also
implement sound (simply add the code to make sound in the `if (ST) { ... }` clause, at the end
of the `step` function). According to the very useful documentation I found (located at
`resources/chip-8.htm`), sound should be produced as long as the Sound Timer (ST) register is non-zero.

## Usage

For NWA, simply flash the `.nwa` binary using the official NumWorks [app flasher](https://my.numworks.com/apps).
To load a ROM, find your desired ROM by searching for it online, most of them should be free and easy to find.

Use this unofficial (but very handy) [site](https://yaya-cout.github.io/Numworks-connector/#/) to load your ROMs
to your calculators filesystem. Ensure it ends in `.c8` or it won't be recognized. Multiple ROMs and choosing
between them will be added in the future.

## Credits

Thanks to Thomas P. Greene (AKA Cowgod) for his Chip-8 documentation site (available in `resources`)

Thanks to Yaya-Cout for the storage API for NWAs, go check out his [github account](https://github.com/Yaya-Cout)

Thanks to online ROMs from various sources to test the emulator

