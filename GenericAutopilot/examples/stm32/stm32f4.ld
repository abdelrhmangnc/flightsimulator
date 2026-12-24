/* Memory of an STM32F4. CMake gives flash_size and ram_size. */
MEMORY
{
    FLASH (rx)  : ORIGIN = 0x08000000, LENGTH = flash_size
    RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = ram_size
}
/* 16K are for the stack; the heap may use what is left. */
ENTRY(reset_handler)
stack_top = ORIGIN(RAM) + LENGTH(RAM);
stack_size = 16K;
minimum_heap = 92K; /* the helicopter example needs 90K */

SECTIONS
{
    .text : { KEEP(*(.vectors)) *(.text*) *(.rodata*) KEEP(*(.init)) KEEP(*(.fini)) *(.glue*) *(.vfp11_veneer) *(.v4_bx) *(.iplt) . = ALIGN(4); } > FLASH
    .ARM.extab : { *(.ARM.extab*) } > FLASH
    .ARM.exidx : { __exidx_start = .; *(.ARM.exidx*) __exidx_end = .; } > FLASH
    .init_array :
    {
        __preinit_array_start = .; KEEP(*(.preinit_array*)) __preinit_array_end = .;
        __init_array_start = .; KEEP(*(SORT(.init_array.*))) KEEP(*(.init_array)) __init_array_end = .;
        . = ALIGN(4);
    } > FLASH
    .data : { data_start = .; *(.data*) *(.got*) *(.igot*) . = ALIGN(4); data_end = .; } > RAM AT > FLASH
    data_source = LOADADDR(.data);
    .bss (NOLOAD) : { bss_start = .; *(.bss*) *(COMMON) . = ALIGN(8); bss_end = .; } > RAM
    .heap (NOLOAD) : { heap_start = .; . = . + minimum_heap; } > RAM
    heap_end = stack_top - stack_size;
    .rel.dyn : { *(.rel.iplt) } > FLASH
    ASSERT(SIZEOF(.rel.dyn) == 0, "relocation at run time is not supported")
    ASSERT(heap_start + minimum_heap <= heap_end, "not enough RAM")

    /* Information for the debugger, which is not loaded. A section that is not named anywhere here is an error. */
    .comment 0 : { *(.comment) }
    .debug_aranges 0 : { *(.debug_aranges) }
    .debug_info 0 : { *(.debug_info) }
    .debug_abbrev 0 : { *(.debug_abbrev) }
    .debug_line 0 : { *(.debug_line) }
    .debug_line_str 0 : { *(.debug_line_str) }
    .debug_str 0 : { *(.debug_str) }
    .debug_frame 0 : { *(.debug_frame) }
    .debug_loc 0 : { *(.debug_loc) }
    .debug_loclists 0 : { *(.debug_loclists) }
    .debug_ranges 0 : { *(.debug_ranges) }
    .debug_rnglists 0 : { *(.debug_rnglists) }
    .debug_macro 0 : { *(.debug_macro) }
    .symtab 0 : { *(.symtab) }
    .strtab 0 : { *(.strtab) }
    .shstrtab 0 : { *(.shstrtab) }
    .ARM.attributes 0 : { *(.ARM.attributes) }
}
