; HOOKS.COM -- the oracle's resident hooks in the original game (nasm -f bin -o HOOKS.COM).
;
; tests/oracle/oracle.py assembles this, fills in the configuration block below (it finds
; 'OCFG'), puts HOOKS.COM on the run's C: drive and starts it before VICEROY.EXE. It also
; patches the copy of VICEROY.EXE so that the game calls these interrupts:
;
; INT F1h  rand(): the run-time's rand() ends in `int 0f1h; retf; nop` in place of
;          `and ah,7fh; retf`. The handler does the `and`, counts the call, and with the
;          `randlog` flag writes one line per call to the Bochs debug port E9h (DOSBox-X
;          logs it): "R <tick> <value> <ip>:<8 code bytes at rand's return>". The count goes
;          into every checkpoint, so two runs can be lined up draw by draw.
; INT F2h  a C function's `enter N,0` (c8 NN NN 00 becomes cd f2 NN NN): the handler does the
;          enter and fills the new frame with zeros. The original reads at least one local
;          before setting it (plan_move), so without this its course depends on stack
;          garbage; the port starts every local at zero too.
; INT F3h  the same, at indian_turns: a checkpoint of kind 1, the start of a turn.
; INT F4h  the same, at new_turn_bookkeeping: a checkpoint of kind 2, a nation's step.
; INT F5h  the same, at buy_mercs (called just before human_turn): the scenario's actions,
;          once: with `declare`, g_autoplay is set and revolution() is called (what a yes to
;          the DECLARE question does), then the human's nation is handed to the computer;
;          with `allai`, only the hand-over. buy_mercs and revolution share overlay 6's code
;          segment, so revolution is called there directly, at buy_mercs' address plus the
;          distance between the two: not through RTLink's thunk, whose manager does not
;          expect a caller outside the program. RTLink restores overlay 6 whenever
;          revolution calls out of it, so the code this handler returns to is still there.
; INT F6h  the same, at human_turn: right after the hand-over, this turn's human_turn returns
;          at once, as if the player had ended the turn (the branch for a human was taken
;          before the hand-over, and its end-of-turn prompt would wait for input forever).
;
; INT 16h  the keyboard, when the configuration has a key script: up to 16 keys, each with
;          the number of "is a key ready?" calls (AH 01h/11h) to answer "no" before it is
;          ready. Reading it (AH 00h/10h) moves to the next. With virtual time the game polls
;          the same number of times between the same keys in every run, so a scripted start
;          (the menus, loading a saved game) is as deterministic as the game itself; keys typed
;          by the emulator arrive by the wall clock. Other functions go to the BIOS.
;          An entry whose key is F000h | x is the mouse's, with the next one (buttons << 8 | y,
;          E000h); x and y in the driver's 640 x 200 units. While it is next there is no key.
; INT 33h  the mouse, with a key script: a position read (AX 03h), when the script's next
;          entry is the mouse's and `polls` reads have read the mouse as it was, takes it --
;          the buttons and the position from then on; when the
;          position is new, the game's event handler (set by AX 0Ch or 14h, its mask with bit
;          0, movement) is called first, as the driver would on the move. Until the script's
;          first mouse entry, and after a reset (AX 00h), reads go to the driver. The other
;          functions go to the driver.
;
; With the screens flag, each key a script delivers and each mouse step it takes is first a
; checkpoint of kind 3: the state before the input, and the screen port's 320 x 200 bitmap after
; the far data.
;
; A checkpoint appends one record to the file named in the configuration (C:\CKPT.BIN):
;   'CKPT', kind (word), rand calls so far (dword), the data segment DS:0000-a8af, the four
;   map planes (g_plane0..3 at DS:015c, g_map_bytes at DS:0180 bytes each), and the far data
;   frame (the load segment + 1b22h, 380h bytes: the route table, the coarse grids).
cpu 186
org 0x100
start:  jmp     install

; ---- configuration, filled in by oracle.py ----------------------------------------------
cfg:            db      'OCFG'
cfg_flags:      dw      0               ; 1 randlog, 2 checkpoints, 4 declare, 8 allai
cfg_t0:         dd      0               ; randlog from this game tick on
cfg_rev_delta:  dw      0               ; revolution's offset less buy_mercs', in overlay 6
cfg_unused:     dw      0
cfg_file:       db      'C:\CKPT.BIN', 0, 0, 0, 0, 0
%ifndef KEYS
%define KEYS 512                        ; oracle.py: more for a longer script (nasm -DKEYS=n)
%endif
cfg_keys:       times KEYS dw 0, 0      ; (polls before it is ready, key: scan code << 8 | ascii); 0, 0 ends
; ------------------------------------------------------------------------------------------

F_RANDLOG       equ     1
F_CKPT          equ     2
F_DECLARE       equ     4
F_ALLAI         equ     8
F_TRACE         equ     16
F_SCREENS       equ     32
TICK            equ     0x92e8          ; the game tick count (with virtual time: queries)
AUTOPLAY        equ     0x0826          ; g_autoplay
NATION_TEXT     equ     0x540e          ; g_nation_text[4], 0x34 bytes each, control at +0x31
DG_SIZE         equ     0xa8b0          ; DS:0000 to the end of the game's data
PLANES          equ     0x015c          ; g_plane0..3, far pointers
MAP_BYTES       equ     0x0180          ; g_map_bytes
FAR_FRAME       equ     0x1b22          ; the far data frame, relative to the load segment
FAR_SIZE        equ     0x0380
SCREEN_PORT     equ     0x2da8          ; g_screen_port {int h, w; void far *bits}
SCREEN_SIZE     equ     64000           ; its 320 x 200 bitmap

ncall:          dd      0
hexd:           db      '0123456789abcdef'
sdone:          db      0
kidx:           dw      0               ; the key script's next entry (byte offset)
kpolls:         dw      0
old16:          dd      0
old33:          dd      0
mhandler:       dd      0               ; the game's mouse event handler, its mask
mmask:          dw      0
mown:           db      0               ; has the script placed the mouse
mx:             dw      0
my:             dw      0
mb:             dw      0
skip:           db      0
started:        db      0               ; has the game run a function yet
tmp:            dw      0
fh:             dw      0
gds:            dw      0
revptr:         dd      0
hdr:            db      'CKPT'
hdr_kind:       dw      0
hdr_ncall:      dd      0

puthex8:                                ; al -> two hex digits; clobbers ax, bx
        push    ax
        shr     al, 4
        mov     bx, hexd
        cs      xlatb
        out     0xe9, al
        pop     ax
        and     al, 0x0f
        mov     bx, hexd
        cs      xlatb
        out     0xe9, al
        ret

puthex16:                               ; ax -> four hex digits; clobbers ax, bx
        push    ax
        mov     al, ah
        call    puthex8
        pop     ax
        jmp     puthex8

; INT F1h -- rand()
rand_hook:
        and     ah, 0x7f
        add     word [cs:ncall], 1
        adc     word [cs:ncall+2], 0
        test    word [cs:cfg_flags], F_RANDLOG
        jz      .out
        push    bp
        mov     bp, sp                  ; [bp+2] int ip, [bp+4] int cs, [bp+6] flags, [bp+8] rand's return
        push    ax
        push    bx
        push    cx
        push    dx
        push    si
        push    es
        mov     dx, ax
        mov     ax, [TICK+2]
        cmp     ax, [cs:cfg_t0+2]
        jb      .done
        ja      .go
        mov     ax, [TICK]
        cmp     ax, [cs:cfg_t0]
        jb      .done
.go:    mov     al, 'R'
        out     0xe9, al
        mov     al, ' '
        out     0xe9, al
        mov     ax, [TICK+2]
        call    puthex16
        mov     ax, [TICK]
        call    puthex16
        mov     al, ' '
        out     0xe9, al
        mov     ax, dx
        call    puthex16
        mov     al, ' '
        out     0xe9, al
        les     si, [bp+8]
        mov     ax, si
        call    puthex16
        mov     al, ':'
        out     0xe9, al
        mov     cx, 8
.b:     mov     al, [es:si]
        call    puthex8
        inc     si
        loop    .b
        ; the caller's caller: rand() keeps its caller's BP, so [BP+2] is where that caller returns
        mov     al, ' '
        out     0xe9, al
        mov     bx, [bp]                ; the BP rand() was called with
        les     si, [ss:bx+2]
        mov     ax, si
        call    puthex16
        mov     al, ':'
        out     0xe9, al
        mov     cx, 8
.c:     mov     al, [es:si]
        call    puthex8
        inc     si
        loop    .c
        mov     al, 10
        out     0xe9, al
.done:  pop     es
        pop     si
        pop     dx
        pop     cx
        pop     bx
        pop     ax
        pop     bp
.out:   iret

; INT F2h -- `enter N,0` with a zeroed frame; [cs:ip] = N
sax:    dw      0
scx:    dw      0
sdi:    dw      0
ses:    dw      0
retip:  dw      0
retcs:  dw      0
retfl:  dw      0
enter0:
        cmp     byte [cs:started], 0    ; the game's first function: the key script's polls
        jne     .go                     ; count from here (the shell polls before the game)
        mov     byte [cs:started], 1
        mov     word [cs:kpolls], 0
.go:    mov     [cs:sax], ax
        mov     [cs:scx], cx
        mov     [cs:sdi], di
        mov     [cs:ses], es
        pop     word [cs:retip]
        pop     word [cs:retcs]
        pop     word [cs:retfl]
        les     di, [cs:retip]
        mov     cx, [es:di]             ; N
        add     word [cs:retip], 2
        push    bp                      ; the enter
        mov     bp, sp
        sub     sp, cx
        push    ss                      ; ss:[sp .. bp) = 0
        pop     es
        mov     di, sp
        xor     ax, ax
        shr     cx, 1                   ; MSC frames are whole words
        cld
        rep     stosw
        push    word [cs:retfl]         ; back after the operand, flags as they were
        push    word [cs:retcs]
        push    word [cs:retip]
        mov     ax, [cs:sax]
        mov     cx, [cs:scx]
        mov     di, [cs:sdi]
        mov     es, [cs:ses]
        iret

; write cx bytes at ds:dx to the open checkpoint file
wr:     push    ax
        push    bx
        mov     ah, 0x40
        mov     bx, [cs:fh]
        int     0x21
        pop     bx
        pop     ax
        ret

; append a checkpoint record of kind [cs:hdr_kind]; ds = the game's DGROUP; keeps every register
checkpoint:
        test    word [cs:cfg_flags], F_CKPT
        jz      .ret
        pusha
        push    ds
        push    es
        mov     [cs:gds], ds
        mov     ax, [cs:ncall]
        mov     [cs:hdr_ncall], ax
        mov     ax, [cs:ncall+2]
        mov     [cs:hdr_ncall+2], ax
        push    cs
        pop     ds
        mov     dx, cfg_file
        mov     ax, 0x3d01              ; open for writing
        int     0x21
        jnc     .open
        mov     ah, 0x3c                ; or create
        xor     cx, cx
        int     0x21
        jc      .out
.open:  mov     [cs:fh], ax
        mov     bx, ax
        mov     ax, 0x4202              ; to its end
        xor     cx, cx
        xor     dx, dx
        int     0x21
        mov     dx, hdr                 ; ds = cs
        mov     cx, 10
        call    wr
        mov     ds, [cs:gds]            ; the data segment
        xor     dx, dx
        mov     cx, DG_SIZE
        call    wr
        mov     si, PLANES              ; the four map planes
        mov     di, 4
.pl:    mov     ds, [cs:gds]
        mov     cx, [MAP_BYTES]
        mov     dx, [si]
        mov     ax, [si+2]
        mov     ds, ax
        call    wr
        add     si, 4
        dec     di
        jnz     .pl
        mov     ah, 0x62                ; the load segment: the game's PSP + 10h
        int     0x21
        lea     ax, [bx+0x10+FAR_FRAME]
        mov     ds, ax
        xor     dx, dx
        mov     cx, FAR_SIZE
        call    wr
        cmp     word [cs:hdr_kind], 3   ; an input step: the screen port's bitmap too
        jne     .close
        mov     ds, [cs:gds]
        mov     dx, [SCREEN_PORT+4]
        mov     ax, [SCREEN_PORT+6]
        mov     ds, ax
        mov     cx, SCREEN_SIZE
        call    wr
.close: mov     ah, 0x3e
        mov     bx, [cs:fh]
        int     0x21
.out:   pop     es
        pop     ds
        popa
.ret:   ret

; INT F3h -- indian_turns: a checkpoint at the start of a turn
turn_hook:
        mov     word [cs:hdr_kind], 1
        call    checkpoint
        jmp     enter0

; INT F4h -- new_turn_bookkeeping: a checkpoint at a nation's step
nation_hook:
        mov     word [cs:hdr_kind], 2
        call    checkpoint
        jmp     enter0

; INT F5h -- buy_mercs, just before human_turn: the scenario's actions, once
human_hook:
        test    word [cs:cfg_flags], F_DECLARE | F_ALLAI
        jz      .enter
        cmp     byte [cs:sdone], 0
        jne     .enter
        mov     byte [cs:sdone], 1
        push    bp
        mov     bp, sp                  ; [bp+2] ip after `int 0f5h`, [bp+4] its cs
        mov     ax, [bp+2]
        sub     ax, 2                   ; buy_mercs' first byte
        add     ax, [cs:cfg_rev_delta]
        mov     [cs:revptr], ax
        mov     ax, [bp+4]
        mov     [cs:revptr+2], ax
        pop     bp
        pusha
        push    ds
        push    es
        mov     [cs:gds], ds
        mov     word [AUTOPLAY], 1      ; popups close themselves from now on
        test    word [cs:cfg_flags], F_DECLARE
        jz      .ai
        sti
        call    far [cs:revptr]         ; revolution(): the declaration and the war's start
        mov     ds, [cs:gds]
.ai:    mov     si, NATION_TEXT + 0x31  ; a human nation (control 0) to the computer (1);
        mov     cx, 4                   ; a nation out of the game (2) stays out
.n:     cmp     byte [si], 0
        jne     .nx
        mov     byte [si], 1
.nx:    add     si, 0x34
        loop    .n
        mov     byte [cs:skip], 1
        pop     es
        pop     ds
        popa
.enter: jmp     enter0

; INT F7h -- the traced function (oracle.py run --trace NAME): "A tick w0 w1 w2 w3 w4 w5" with
; the first six argument words of a far cdecl call, then the frame as usual
trace_hook:
        test    word [cs:cfg_flags], F_TRACE
        jz      .t_enter
        push    bp
        mov     bp, sp                  ; [bp+2] ip, [bp+4] cs, [bp+6] flags, [bp+8] the return
        push    ax                      ;   address (ip, cs), [bp+12] the arguments
        push    cx
        push    si
        mov     al, 'A'
        out     0xe9, al
        mov     al, ' '
        out     0xe9, al
        mov     ax, [TICK+2]
        call    puthex16
        mov     ax, [TICK]
        call    puthex16
        mov     si, 12
        mov     cx, 6
.t_w:   mov     al, ' '
        out     0xe9, al
        mov     ax, [bp+si]
        call    puthex16
        add     si, 2
        loop    .t_w
        mov     al, 10
        out     0xe9, al
        pop     si
        pop     cx
        pop     ax
        pop     bp
.t_enter:
        jmp     enter0

; INT F6h -- human_turn: once after the hand-over, return at once
skip_hook:
        cmp     byte [cs:skip], 0
        je      enter0
        mov     byte [cs:skip], 0
        pop     word [cs:tmp]           ; the interrupt's ip and cs
        pop     word [cs:tmp]
        popf                            ; its flags, interrupts as they were
        retf                            ; human_turn returns to its caller
; INT 16h -- the key script
key_hook:
        cmp     ah, 0x01
        je      .check
        cmp     ah, 0x11
        je      .check
        cmp     ah, 0x00
        je      .read
        cmp     ah, 0x10
        je      .read
.bios:  jmp     far [cs:old16]
.check: push    bp
        mov     bp, sp                  ; [bp+6] the caller's flags
        push    si
        mov     si, [cs:kidx]
        cmp     word [cs:cfg_keys+si+2], 0
        je      .none                   ; the script is done: no key, ever
        push    ax
        mov     ax, [cs:cfg_keys+si+2]
        and     ax, 0xf000
        cmp     ax, 0xf000
        pop     ax
        je      .none                   ; the mouse's turn: no key, no poll counted
        mov     ax, [cs:kpolls]
        cmp     ax, [cs:cfg_keys+si]
        jae     .ready
        inc     word [cs:kpolls]
.none:  or      word [bp+6], 0x40       ; ZF: no key
        pop     si
        pop     bp
        iret
.ready: mov     ax, [cs:cfg_keys+si+2]
        and     word [bp+6], ~0x40      ; a key, in ax
        pop     si
        pop     bp
        iret
.read:  push    si
        mov     si, [cs:kidx]
        mov     ax, [cs:cfg_keys+si+2]
        or      ax, ax
        jz      .rbios
        call    step_ckpt
        test    word [cs:cfg_flags], F_RANDLOG
        jz      .kdone
        push    ax                      ; with --randlog: "K tick key polls" for each key read
        push    dx
        mov     dx, ax
        mov     al, 'K'
        call    logkm
        pop     dx
        pop     ax
.kdone: add     word [cs:kidx], 4
        mov     word [cs:kpolls], 0
        pop     si
        iret
.rbios: pop     si
        jmp     .bios
step_ckpt:                              ; with F_SCREENS: a kind 3 checkpoint, the state before an input step
        test    word [cs:cfg_flags], F_SCREENS
        jz      .no
        push    word [cs:hdr_kind]
        mov     word [cs:hdr_kind], 3
        call    checkpoint
        pop     word [cs:hdr_kind]
.no:    ret
logkm:                                  ; "<al> tick <dx> <polls so far>" to the debug port
        pusha
        out     0xe9, al
        mov     al, ' '
        out     0xe9, al
        mov     ax, [TICK+2]
        call    puthex16
        mov     ax, [TICK]
        call    puthex16
        mov     al, ' '
        out     0xe9, al
        mov     ax, dx
        call    puthex16
        mov     al, ' '
        out     0xe9, al
        mov     ax, [cs:kpolls]
        call    puthex16
        mov     al, 10
        out     0xe9, al
        popa
        ret
; INT 33h -- the mouse script
mouse_hook:
        cmp     ax, 0x0003
        je      .read
        cmp     ax, 0x0000
        je      .reset
        cmp     ax, 0x000c
        je      .set
        cmp     ax, 0x0014
        je      .set
.drv:   jmp     far [cs:old33]
.set:   mov     [cs:mhandler], dx       ; the handler and its mask, then the driver's own
        mov     [cs:mhandler+2], es
        mov     [cs:mmask], cx
        jmp     .drv
.reset: mov     word [cs:mhandler], 0
        mov     word [cs:mhandler+2], 0
        mov     byte [cs:mown], 0
        jmp     .drv
.read:  test    word [cs:cfg_flags], F_RANDLOG
        jz      .rd
        push    dx                      ; with --randlog: "m tick 0 reads" for every read
        xor     dx, dx
        mov     al, 'm'
        call    logkm
        pop     dx
        mov     ax, 3
.rd:    push    si
        mov     si, [cs:kidx]
        push    ax
        mov     ax, [cs:cfg_keys+si+2]
        and     ax, 0xf000
        cmp     ax, 0xf000
        pop     ax
        jne     .notmine
        push    ax
        mov     ax, [cs:kpolls]         ; not due yet: the mouse as it was
        inc     word [cs:kpolls]
        cmp     ax, [cs:cfg_keys+si]
        jb      .notdue
        test    word [cs:cfg_flags], F_RANDLOG
        jz      .nolog
        push    dx                      ; with --randlog: "M tick x-key reads" for each step taken
        mov     dx, [cs:cfg_keys+si+2]
        mov     al, 'M'
        call    logkm
        pop     dx
.nolog: call    step_ckpt
        mov     byte [cs:mown], 1
        mov     ax, [cs:cfg_keys+si+2]
        and     ax, 0x0fff              ; x
        mov     dx, [cs:cfg_keys+si+4]
        mov     bl, dh                  ; the buttons
        xor     bh, bh
        xor     dh, dh                  ; y
        mov     [cs:mb], bx
        add     word [cs:kidx], 8
        mov     word [cs:kpolls], 0
        cmp     ax, [cs:mx]
        jne     .moved
        cmp     dx, [cs:my]
        je      .same
.moved: mov     [cs:mx], ax
        mov     [cs:my], dx
        cmp     word [cs:mhandler+2], 0
        je      .same
        test    word [cs:mmask], 1
        jz      .same
        pusha                           ; the handler, as the driver calls it on a move
        push    ds
        push    es
        mov     ax, 1
        mov     bx, [cs:mb]
        mov     cx, [cs:mx]
        mov     dx, [cs:my]
        xor     si, si
        xor     di, di
        call    far [cs:mhandler]
        pop     es
        pop     ds
        popa
.same:  pop     ax
        pop     si
.mine:  cmp     byte [cs:mown], 0
        je      .drv                    ; the script has not placed it yet: the driver's
        mov     bx, [cs:mb]
        mov     cx, [cs:mx]
        mov     dx, [cs:my]
        iret
.notdue:
        pop     ax
.notmine:
        pop     si
        jmp     .mine
resident_end:

install:
        mov     ax, 0x25f1
        mov     dx, rand_hook
        int     0x21
        mov     ax, 0x25f2
        mov     dx, enter0
        int     0x21
        mov     ax, 0x25f3
        mov     dx, turn_hook
        int     0x21
        mov     ax, 0x25f4
        mov     dx, nation_hook
        int     0x21
        mov     ax, 0x25f5
        mov     dx, human_hook
        int     0x21
        mov     ax, 0x25f6
        mov     dx, skip_hook
        int     0x21
        mov     ax, 0x25f7
        mov     dx, trace_hook
        int     0x21
        cmp     word [cfg_keys+2], 0    ; a key script: take over INT 16h
        je      .tsr
        mov     ax, 0x3516
        int     0x21
        mov     [old16], bx
        mov     [old16+2], es
        mov     ax, 0x2516
        mov     dx, key_hook
        int     0x21
        mov     ax, 0x3533
        int     0x21
        mov     [old33], bx
        mov     [old33+2], es
        mov     ax, 0x2533
        mov     dx, mouse_hook
        int     0x21
.tsr:
        mov     dx, (resident_end - start + 0x100 + 15) >> 4
        mov     ax, 0x3100
        int     0x21
