ENTRY(Reset_Handler)

MEMORY
{
    FLASH  (rx)  : ORIGIN = 0x08000000, LENGTH = 1024K
    SRAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 448K
    TCM    (rwx) : ORIGIN = 0x10000000, LENGTH = 64K
}

__stack_size = 4K;
__stack_top = ORIGIN(SRAM) + LENGTH(SRAM);
__stack_bottom = __stack_top - __stack_size;

SECTIONS
{
    .isr_vector ORIGIN(FLASH) :
    {
        KEEP(*(.isr_vector))
    } > FLASH

    .text :
    {
        *(.text .text.*)
        *(.rodata .rodata.*)
    } > FLASH

    .ARM.extab : { *(.ARM.extab* .gnu.linkonce.armextab.*) } > FLASH
    .ARM.exidx :
    {
        __exidx_start = .;
        *(.ARM.exidx* .gnu.linkonce.armexidx.*)
        __exidx_end = .;
    } > FLASH

    .preinit_array :
    {
        . = ALIGN(4);
        __preinit_array_start = .;
        KEEP(*(.preinit_array .preinit_array.*))
        __preinit_array_end = .;
    } > FLASH

    .init_array :
    {
        . = ALIGN(4);
        __init_array_start = .;
        KEEP(*(SORT_BY_INIT_PRIORITY(.init_array.*)))
        KEEP(*(.init_array))
        __init_array_end = .;
    } > FLASH

    .data :
    {
        . = ALIGN(4);
        __data_start = .;
        *(.data .data.*)
        . = ALIGN(4);
        __data_end = .;
    } > SRAM AT > FLASH
    __data_load = LOADADDR(.data);

    .bss (NOLOAD) :
    {
        . = ALIGN(8);
        __bss_start = .;
        *(.bss .bss.* COMMON)
        . = ALIGN(8);
        __bss_end = .;
    } > SRAM

    __heap_start = __bss_end;
    __heap_end = __stack_bottom;

    .stack __stack_bottom (NOLOAD) :
    {
        . += __stack_size;
    } > SRAM

}

ASSERT(ADDR(.isr_vector) % 512 == 0, "Vector table must be 512-byte aligned")
ASSERT(SIZEOF(.isr_vector) > 0 && SIZEOF(.isr_vector) <= 512, "Invalid vector table size")
ASSERT(__heap_start <= __heap_end, "Internal RAM overlaps the main stack")
ASSERT(__stack_top % 8 == 0, "Main stack must be 8-byte aligned")
