/* The 1.14 call site keeps the slot in w21 and the style pointer in x22.
   Its own epilogue restores x22. Deliver the same style to both the stock
   path builder and the subsequent object setter that refreshes the pen. */
    .text
    .balign 4
select_frame:
    stp x29,x30,[sp,#-16]!
    mov x29,sp
    mov w6,w21
    bl live_frame
    mov x22,x0
    ldp x29,x30,[sp],#16
    ret
    .section .live_frame,"ax"
    bl select_frame
