/* One 1 KB page at the start of the program area. RAM use starts above the loader's 0x1010 bytes. */
MEMORY { FLASH (rx) : ORIGIN = 0x08001000, LENGTH = 1K  RAM (rw) : ORIGIN = 0x20001010, LENGTH = 256 }
ENTRY(reset)
SECTIONS {
  .text : { KEEP(*(.vectors)) *(.text*) *(.rodata*) } > FLASH
  .bss (NOLOAD) : { *(.bss*) *(COMMON) } > RAM
  /DISCARD/ : { *(.ARM.exidx*) *(.ARM.attributes*) *(.comment*) }
}
