ENTRY(gu_start)
SECTIONS {
    . = 0xf8100000;
    .header : {
        LONG(0x31475552) LONG(gu_start) LONG(gu_apply) LONG(end)
        LONG(text_end) LONG(DEFINED(gu_test_get) ? gu_test_get : 0) LONG(gu_compat)
        LONG(gu_monster_trace) LONG(gu_monster_op) LONG(gu_actor_style) LONG(gu_town)
    }
    .text : { *(.text .text.*) }
    text_end = .;
    .rodata : { *(.rodata .rodata.*) }
    .data : { *(.data .data.*) }
    .bss (NOLOAD) : { *(.bss .bss.* COMMON) }
    end = ALIGN(4096);
    ASSERT(end <= 0xf9000000, "Relink GU adapter too large")
    /DISCARD/ : { *(.ARM.exidx* .ARM.extab* .eh_frame* .comment) }
}
