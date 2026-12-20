/* At the native icon call x0 is the object, x1 is its resource descriptor,
   and x22 holds the layout record. Pass that record as the third argument. */
    .text
    .balign 4
select_icon:
    mov x2,x22
    b live_create
    .section .live_icon,"ax"
    bl select_icon

/* The stills compositor passes a native callback, context and layer filter. */
    .section .live_list,"ax"
    bl live_walk

    .section .live_switch,"ax"
    bl live_switch

/* Leave all stock direction and quadrature decoding in place. */
    .section .live_rear_press,"ax"
    bl live_rear_press
    .section .live_turn_0,"ax"
    bl live_turn
    .section .live_turn_1,"ax"
    bl live_turn
    .section .live_turn_2,"ax"
    bl live_turn
    .section .live_turn_3,"ax"
    bl live_turn
    .section .live_turn_4,"ax"
    bl live_turn
    .section .live_turn_5,"ax"
    bl live_turn
    .section .live_turn_6,"ax"
    bl live_turn
    .section .live_turn_7,"ax"
    bl live_turn
    .section .live_turn_8,"ax"
    bl live_turn

    .text
    .balign 4
select_info:
    ldrh w0,[x0,#0xc28]
    stp x29,x30,[sp,#-16]!
    bl live_disp
    mov w19,w0
    ldp x29,x30,[sp],#16
    ret
    .section .live_disp,"ax"
    bl select_info

/* Physical key 119 (MENU/OK) and key 121 (DISP) read the same ADC.
   The original UI scans key 119 before checking the DISP threshold. */
    .text
    .balign 4
select_menu_ok:
    ldrh w0,[x0,#0xc28]
    stp x29,x30,[sp,#-16]!
    bl live_menu_ok
    mov w19,w0
    ldp x29,x30,[sp],#16
    ret
    .section .live_menu_ok,"ax"
    bl select_menu_ok

/* Virtual preview profile. Ask 1.14 to supply its actual LCD objects.
   Zero is ON for these three display preferences. No settings writes. */
    .section .live_grid,"ax"
    mov w0,#0
    .section .live_hist,"ax"
    mov w0,#0
    .section .live_dist,"ax"
    mov w0,#0
