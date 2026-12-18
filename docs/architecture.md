# Rift Architecture


## ELF Reader

Rift supports little-endian x86-64 Linux executables, both regular (ET_EXEC) and position-independent (PIE, typically ET_DYN), using a custom read-only ELF reader. 


## Interface

Rift uses `ncursesw` for its full-screen Linux TUI.



### Prompt / Output Pane

```
rift> x/s $rax
0x400000 <main>: "Hello, world!"

rift> [command]
```

The command prompt stays pinned to the bottom of the pane. The transcript above it can show command results, debugger messages, and the target's standard output and standard error. The Rift configuration file controls which output appears and whether `Enter` on an empty prompt repeats the last command. By default, repetition applies to every command, including `send` and `sendline`.

Rift retains the transcript for the entire session and rewraps it to the current pane width on resize. With the pane focused, `Page Up` and `Page Down` scroll the transcript independently of the prompt. New output returns the view to the bottom.



#### Target Input

The command prompt accepts all commands while the target runs, including after `continue` and while the target waits for input. If the user explicitly requests a live inspection that requires a stop, such as reading the current registers, Rift interrupts execution immediately and runs the inspection once the target stops. The target stays stopped after the inspection.

Rift displays `rift<` while it has an open input channel to the target and `rift>` otherwise. The marker reflects channel availability while the target is running or stopped. Both prompt forms accept debugger commands.

The `send` and `sendline` commands take byte literals. `send(b"Hello")` writes the supplied bytes to the target's standard input. `sendline(b"Hello")` writes the bytes followed by a newline. Rift reports a closed or unavailable input channel in the transcript and displays target output as it arrives according to the output configuration.

```
rift< continue
Enter your name:
rift< sendline(b"Hello")
Welcome, Hello!
```



### Disassembly Pane

The Instruction pane shows the target's disassembly. The Call/Jump/Ret pane shows a one-line preview for supported instructions at the stopped thread's `$rip`.



#### Instruction Pane

```text
    0x401000 <main+0x0> endbr64
    0x401004 <main+0x4> add rax, rdi
    0x401007 <main+0x7> syscall
● → 0x401009 <main+0x9> jnz 0x401020 <main+0x20>
    0x40100b <main+0xb> call rax
```

An arrow (`→`) marks the instruction at `$rip`. A red dot (`●`) in the left gutter marks a breakpoint. When both apply to the same instruction, the dot appears before the arrow. The user can scroll while the target is stopped. At the next debugger stop, including after a single-step, the pane returns to the current `$rip` and updates the arrow.

Resizing the instruction list allows room for 4 to 10 instruction rows. At a stop, for a list with room for `n` rows, Rift reserves `floor(n / 3)` rows before `$rip`, one row for `$rip`, and the remaining `n − floor(n / 3) − 1` rows after it. At the minimum size, that gives one row before `$rip` and two after it. At the maximum size, it gives three before and six after.

If Rift cannot establish reliable instruction boundaries before `$rip`, it shows fewer preceding instructions and decodes forward from `$rip`. Call and jump instructions include a destination address or symbol, such as `<setvbuf@plt>` or `<main+0x20>`, when available.



#### Call/Jump/Ret Pane

The preview stays on one line at every pane width. When the full line extends past the pane edge, the focused pane uses the Left and Right arrow keys to scroll horizontally and reveal the remaining fields.

When Rift cannot determine a value in the preview, it displays `<unresolved>` in that field. A known address can still appear without a symbol or decoded instruction.



##### Function Calls

```text
call parse_record | rdi=0x1337000 rsi=0x64 rdx=0x0 rcx=0x2 r8=0x0 r9=0x0
```

For every `call` instruction, Rift displays the call target and the values in the six integer and pointer argument registers. The preview labels the values `rdi`, `rsi`, `rdx`, `rcx`, `r8`, and `r9` so it makes no assumption about the function's signature or parameter count.



##### System Calls

```text
read(0, 0x1337000, 100)
```

Rift identifies the Linux x86-64 system call by its number in `rax`. For supported calls, it shows the name and reads only the arguments defined for that call from `rdi`, `rsi`, `rdx`, `r10`, `r8`, and `r9`, in that order. The initial set covers 20 common system calls. For a call outside that set, Rift displays the system call number.



##### Jumps

```text
jnz 0x401020 | will fall through | ZF=1 | target 0x401020 | next 0x40100b <main+0xb>: call rax
```

For a conditional jump, Rift previews the branch outcome using the flags or registers tested by the instruction. The preview shows those values, the branch target, and the expected next instruction. For example, `jnz` tests `ZF`, while `jrcxz` tests `rcx`. For an unconditional jump, the resolved destination is the expected next instruction. Rift includes symbol offsets and destination instructions when available.



##### Returns

```text
ret | returning to <address> <function+offset>: <instruction>
```

For `ret`, Rift displays the return destination when it can resolve the address. It also shows the symbol and offset and decodes the destination instruction when available.



### Registers Pane

```
_______________________________________________________
| rax: 0x11AA22BB33CC44DD |    rsp: 0x11AA22BB33CC44DD |
| rdi: 0x11AA22BB33CC44DD |    rbp: 0x11AA22BB33CC44DD |
| rsi: 0x11AA22BB33CC44DD |    rbx: 0x11AA22BB33CC44DD |
| rdx: 0x11AA22BB33CC44DD |    r12: 0x11AA22BB33CC44DD |
| rcx: 0x11AA22BB33CC44DD |    r13: 0x11AA22BB33CC44DD |
|  r8: 0x11AA22BB33CC44DD |    r14: 0x11AA22BB33CC44DD |
|  r9: 0x11AA22BB33CC44DD |    r15: 0x11AA22BB33CC44DD |
| r10: 0x11AA22BB33CC44DD |    rip: 0x11AA22BB33CC44DD |
| r11: 0x11AA22BB33CC44DD |                            |
| rflags: CF PF AF ZF SF TF IF DF OF ...               |
-------------------------------------------------------
```

The Registers pane shows 18 x86-64 registers by default. It uses two columns when both fit at the current width, taking into account the longest enabled register name (`rflags` in the default set), a full-width formatted value with its prefix, the separator, and the pane borders. The columns loosely group registers by calling-convention role.

In the two-column layout, the decoded `rflags` entry starts below the left column and spans both columns. Each flag appears by name in green when set and red when clear. In the single-column layout, Rift shows the raw `rflags` value. A command displays the decoded flags in the Prompt / Output pane.

The Rift configuration file can select additional registers. The user can scroll to see additional rows within the current pane size.

Rift refreshes the register values and current-instruction marker together at every debugger stop, even when `$rip` stays the same. The first snapshot and the first view after switching threads establish a new baseline and show no change highlights. At subsequent stops with the same thread selected, Rift highlights values that differ from the previous snapshot.

While the target runs, the pane shows the last stop's values. At a breakpoint reached after `continue`, the comparison shows the net changes since the last stop for that thread. A register that changes and then returns to its original value appears unchanged.



### Stack Pane

```
________________________________________________________
|0x7fffffffff00|+0x0000| <contents> <- $rsp             |
|0x7fffffffff08|+0x0008| <contents>                     |
|0x7fffffffff10|+0x0010| <contents> -> "Hello, World!"  |
|0x7fffffffff18|+0x0018| <contents> -> <main+0000>      |
|0x7fffffffff20|+0x0020| <contents>                     |
|0x7fffffffff28|+0x0028| <contents> <- $rbp             |
--------------------------------------------------------
```

The Stack pane lets the user scroll through the selected thread's entire stack across function frames. Each row's offset is relative to the current `$rsp`, even when the visible addresses stay fixed after a step. The pane marks the addresses in `$rsp` and `$rbp` when they appear in view. Rift can annotate stack contents with interpretations such as strings and instruction addresses.

By default, the view follows `$rsp` and places it at the top of the pane after each step. After manual scrolling, stepping preserves the visible address range. A command returns `$rsp` to the top of the pane and resumes following it.

Switching threads resets the view to the newly selected thread's current `$rsp` at the top of the pane and resumes following it. This also applies when switching back to a previously viewed thread.


