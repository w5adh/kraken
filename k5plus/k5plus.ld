/* The UV-K5 Plus (5RHNRF board): 60 KB for the program after the loader's 4, and 16 KB of RAM. The lettering and the pictures
 * don't fit in that, so they live in the memory chip from ART on; the website puts them there. They are linked at their
 * place in that chip, and gfx.c fetches what it needs (art.h). */
MEMORY
{
  FLASH (rx) : ORIGIN = 0x08001000, LENGTH = 60K
  RAM (rw)   : ORIGIN = 0x20000000, LENGTH = 16K
  ART (r)    : ORIGIN = 0x001F0000, LENGTH = 60K
}
_stack_top = 0x20004000;
ENTRY(reset)
SECTIONS
{
  .art : { KEEP(*(.art_head)) *(.rodata.font_name_bits .rodata.font_long_bits .rodata.font_town_bits .rodata.font_small_bits .rodata.font_huge_bits)
           *(.rodata.font_name_g .rodata.font_long_g .rodata.font_town_g .rodata.font_small_g .rodata.font_huge_g)
           *(.rodata.tentacle_top .rodata.tentacle_bot) *ui-*.o(.rodata.str*) *storm-*.o(.rodata.str*) *assets-*.o(.rodata.str*)
           *(.rodata.kraken_body .rodata.kraken_dark .rodata.kraken_eye .rodata.kraken_word .rodata.land .rodata.themes) } > ART
  .vectors : { KEEP(*(.vectors)) } > FLASH
  .text : { *(.text*) *(.rodata*) } > FLASH
  .ARM.exidx : { *(.ARM.exidx*) } > FLASH
  .data : ALIGN(4) { _data_start = .; *(.data*) . = ALIGN(4); _data_end = .; } > RAM AT > FLASH
  _data_load = LOADADDR(.data);
  .kept (NOLOAD) : ALIGN(4) { *(.kept*) } > RAM
  .bss (NOLOAD) : ALIGN(4) { _bss_start = .; *(.bss*) *(COMMON) . = ALIGN(4); _bss_end = .; } > RAM
  /DISCARD/ : { *(.comment*) *(.ARM.attributes*) }
}
