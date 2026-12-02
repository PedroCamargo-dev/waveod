/* fwports' adapter (adapter.c): code only, at 0, the table last; fwports/adapter/gen.py reads the result. */
ENTRY(fwp_init)

SECTIONS
{
  ER_IROM 0x00000000 : ALIGN(8)
  {
    KEEP(*(.text.fwp_init))
    KEEP(*(.text.fwp_process))
    *(.text .text.*)
    . = ALIGN(4);
    KEEP(*(.text.fwp_tab))
  }
  /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.comment) *(.note*) *(.ARM.attributes) }
}
