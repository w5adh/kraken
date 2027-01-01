/* The loader keeps the first 4 KB. RAM starts above the 0x1010 bytes the loader uses, and stays
 * inside the 22 KB both boards are known to have. */
MEMORY
{
  FLASH (rx) : ORIGIN = 0x08001000, LENGTH = 120K
  RAM (rw)   : ORIGIN = 0x20001010, LENGTH = 0x57F0 - 0x1010
}
_stack_top = 0x200057F0;
ENTRY(reset)
SECTIONS
{
  .vectors : { KEEP(*(.vectors)) } > FLASH
  .text : { *(.text*) *(.rodata*) } > FLASH
  .ARM.exidx : { *(.ARM.exidx*) } > FLASH
  .data : ALIGN(4) { _data_start = .; *(.data*) . = ALIGN(4); _data_end = .; } > RAM AT > FLASH
  _data_load = LOADADDR(.data);
  .bss (NOLOAD) : ALIGN(4) { _bss_start = .; *(.bss*) *(COMMON) . = ALIGN(4); _bss_end = .; } > RAM
  /DISCARD/ : { *(.comment*) *(.ARM.attributes*) }
}
