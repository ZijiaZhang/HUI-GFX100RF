/* GFX100RF 1.14 photo OSD. Preserve the stock conversion, completion
   and return value. Only the source canvas is borrowed during submission. */
    .text
    .balign 4
gfx_before:
    stp x29,x30,[sp,#-16]!
    mov x29,sp
    mov x0,x19
    bl gfx_paint
    ldr x1,[x19,#32]
    ldp x29,x30,[sp],#16
    ret
    .section .paint,"ax"
    bl gfx_before

/* Route both edges before the stock touch task updates its contact state.
   The original prologue saved fp/lr and reserved 32 bytes. */
    .text
    .balign 4
gfx_input:
    stp x29,x30,[sp,#-32]!
    stp x0,x1,[sp,#-16]!
    bl gfx_contact
    ldp x0,x1,[sp],#16
    ldr x30,[sp,#8]
    b 1f
    .section .tap,"ax"
    b gfx_input
1:

/* Four sampled dial inputs. Never write device registers or camera preferences.
   A zero choice leaves the original sample intact. Latch both halves of a
   shutter/ISO choice for the same physical scan even if a tap arrives mid-scan. */
    .text
    .macro dbase
    adrp x16,dials
    add x16,x16,:lo12:dials
    .endm
gfx_iris:
    ldrh w19,[x1,#0xc24]
    dbase
    str w19,[x16,#12]
    ldr w17,[x16,#4]
    cbz w17,1f
    mov w19,w17
1:  ret
gfx_ev:
    ldrh w19,[x1,#0xc1e]
    dbase
    str w19,[x16,#24]
    ldr w17,[x16,#8]
    cbz w17,1f
    mov w19,w17
1:  ret
gfx_speed:
    ldrh w21,[x0,#0xc1c]
    dbase
    str w21,[x16,#16]
    ldar w17,[x16]
    str w17,[x16,#28]
    cbz w17,1f
    uxth w21,w17
1:  ret
gfx_gain:
    ldrh w21,[x0,#0xc1a]
    dbase
    str w21,[x16,#20]
    ldr w17,[x16,#28]
    cbz w17,1f
    lsr w21,w17,#16
1:  ret
    .section .iris,"ax"
    bl gfx_iris
    .section .comp,"ax"
    bl gfx_ev
    .section .speed,"ax"
    bl gfx_speed
    .section .gain,"ax"
    bl gfx_gain

/* Retain the normal display commit. The compositor receives a transient
   copy of the plane mask, with no change to the camera's saved state. */
    .text
    .balign 4
gfx_compose:
    stp x0,x30,[sp,#-16]!
    bl gfx_layers
    mov w1,w0
    ldp x0,x30,[sp],#16
    b stock_layer_submit
    .section .compose,"ax"
    bl gfx_compose

/* A successful display refresh has released its locks and restored its
   frame. Tail-call the same no-argument refresh for each remaining phase.
   No recursion, sleeps, interrupt work or timer ownership. */
    .text
    .balign 4
gfx_refresh_done:
    cbnz w0,1f
    stp x0,x30,[sp,#-16]!
    bl gfx_repeat
    mov w16,w0
    ldp x0,x30,[sp],#16
    cbnz w16,2f
1:  ret
2:  b stock_refresh
    .section .refresh,"ax"
    b gfx_refresh_done
