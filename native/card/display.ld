ENTRY(gfx_paint)
SECTIONS {
    /* Data only. No stock font or language destination overlays this window. */
    .catalog 0x660000 : { *(.catalog) }
    ASSERT(. <= 0x678000, "LCD glyph bank too large")
    . = 0xf08000;
    .text : { *(.text .text.*) }
    .rodata : { *(.rodata .rodata.*) }
    .data : { *(.data .data.* .bss .bss.*) }
    ASSERT(SIZEOF(.data) == 0, "All state must be explicit")
    .mask_buffer (NOLOAD) : { *(.mask_buffer) }
    .live_buffer (NOLOAD) : { *(.live_buffer) }
    ASSERT(. <= 0xf40000, "Control application too large")
    .stats 0xf40000 : { KEEP(*(.stats)) }
    .dials 0xf40100 : { KEEP(*(.dials)) }
    .nav 0xf40120 : { KEEP(*(.nav)) }
    .editor 0xf40180 : { KEEP(*(.editor)) }
    ASSERT(SIZEOF(.editor)<=128, "Oversize editor state")
    ASSERT(SIZEOF(.nav)<=96 && SIZEOF(.dials)<=32, "Oversize navigation state")
    .live_report 0xf40200 : { KEEP(*(.live_report)) }
    ASSERT(SIZEOF(.live_report)<=0xe00, "Oversize live diagnostics")
    ASSERT(. <= 0xf41000, "Live controls too large")
    /* 1.14 populates a resource table at 0xf41000 during startup. */
    .live_grid 0x13a50ec : { KEEP(*(.live_grid)) }
    .live_hist 0x13a5188 : { KEEP(*(.live_hist)) }
    .live_dist 0x13a51ec : { KEEP(*(.live_dist)) }
    .iris 0x14ecb98 : { KEEP(*(.iris)) }
    .live_disp 0x14ec7d4 : { KEEP(*(.live_disp)) }
    .live_menu_ok 0x14ec8fc : { KEEP(*(.live_menu_ok)) }
    .comp 0x14ecee8 : { KEEP(*(.comp)) }
    .speed 0x14ee104 : { KEEP(*(.speed)) }
    .gain 0x14ee15c : { KEEP(*(.gain)) }
    .tap 0x14fd1d0 : { KEEP(*(.tap)) }
    stock_layer_submit = 0x9ed78;
    stock_post_frame = 0x15643e0;
    stock_refresh = 0x155fb40;
    .compose 0x1519970 : { KEEP(*(.compose)) }
    stock_walk = 0x1560fc4;
    stock_make_frame = 0x1563b30;
    stock_switch = 0x14712c0;
    stock_turn = 0x14ef814;
    .live_rear_press 0x14ec640 : { KEEP(*(.live_rear_press)) }
    .live_turn_0 0x14f0434 : { KEEP(*(.live_turn_0)) }
    .live_turn_1 0x14f0470 : { KEEP(*(.live_turn_1)) }
    .live_turn_2 0x14f048c : { KEEP(*(.live_turn_2)) }
    .live_turn_3 0x14f04a0 : { KEEP(*(.live_turn_3)) }
    .live_turn_4 0x14f04c8 : { KEEP(*(.live_turn_4)) }
    .live_turn_5 0x14f0504 : { KEEP(*(.live_turn_5)) }
    .live_turn_6 0x14f051c : { KEEP(*(.live_turn_6)) }
    .live_turn_7 0x14f0530 : { KEEP(*(.live_turn_7)) }
    .live_turn_8 0x14f18b8 : { KEEP(*(.live_turn_8)) }
    stock_param_allowed = 0x2e83fa4;
    stock_param_set = 0x2e6ef40;
    stock_param_get = 0x2e7cc24;
    stock_menu_snapshot = 0x13eccec;
    stock_profile_active = 0x13f4d08;
    stock_profile_target = 0x13f4c70;
    stock_profile_edit = 0x13f4ca8;
    stock_profile_exists = 0x2e4ad3c;
    stock_profile_save = 0x2e49d14;
    stock_interval_locked = 0x13fcf40;
    stock_interval_blocked = 0x2dba360;
    stock_interval_prepare = 0x141e6e4;
    stock_interval_arm = 0x2da593c;
    stock_interval_stop = 0x2db9a1c;
    stock_interval_refresh = 0x2e22ab0;
    stock_setting = 0x11f37ac;
    stock_set_setting = 0x11f3784;
    stock_wb_kelvin = 0x13d05d8;
    stock_wb_shift = 0x13d4e88;
    stock_wb_red = 0x141a2bc;
    stock_wb_blue = 0x141a560;
    stock_wb_apply = 0x1417250;
    stock_gesture = 0x14fe6f8;
    .live_switch 0x14ed554 : { KEEP(*(.live_switch)) }
    .live_list 0x155f070 : { KEEP(*(.live_list)) }
    .refresh 0x155fd78 : { KEEP(*(.refresh)) }
    stock_create_icon = 0x15622f4;
    .live_icon 0x1564aa0 : { KEEP(*(.live_icon)) }
    .live_frame 0x1565170 : { KEEP(*(.live_frame)) }
    .paint 0x15658b4 : { KEEP(*(.paint)) }
    stock_reset_power_off = 0x2da1e4c;
    stock_reset_standby = 0x2da2118;
    stock_reset_power_save = 0x2da2eb8;
    ASSERT(SIZEOF(.stats)<=256 && SIZEOF(.dials)<=256, "Oversize control state")
    /DISCARD/ : { *(.comment .note* .eh_frame*) }
}
