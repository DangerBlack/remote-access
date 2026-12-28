# Third-party licences

The game itself is MIT ([LICENCE.md](../LICENCE.md)). These parts keep their own licences:

| Part | Where | Licence |
|---|---|---|
| ARM7 core, from [BlocksDS](https://github.com/blocksds/sdk) | `arm7/source/main.c` | zlib, see [`arm7/COPYING`](../arm7/COPYING) |
| ARM7 linker script, from BlocksDS | `arm7/iwram.ld` | MPL-2.0 and FSFAP, see [`blocksds-crts-mpl2.txt`](blocksds-crts-mpl2.txt) |
| ARM7 makefile, from BlocksDS | `arm7/Makefile.generic` | CC0-1.0 |
| BlocksDS startup code | linked into the ROM | [zlib](blocksds-crts-zlib.txt) and [MPL-2.0](blocksds-crts-mpl2.txt), source in the BlocksDS repository |
| [libnds](https://github.com/blocksds/libnds) | linked into the ROM | [zlib](libnds.txt) |
| FatFs, by ChaN | linked into the ROM through libnds | [BSD-style](FatFs.txt) |
| [picolibc](https://github.com/picolibc/picolibc) | linked into the ROM | [BSD-style, several authors](picolibc.txt) |
| GCC runtime (libgcc) | linked into the ROM | GPL-3.0 with the GCC Runtime Library Exception |
