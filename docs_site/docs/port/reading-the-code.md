# Reading the code

The console's main processor, the Emotion Engine ([EE](../game/glossary.md#ee)), runs MIPS instructions. Reading the
game means reading those instructions, one module at a time, with the module's names and relocations beside them.

```mermaid
flowchart TD
    X["GAMECORE.XFF"] --> E["the module extractor"]
    E --> IMG["GAMECORE_relocated.bin<br/>the module as placed in memory"]
    E --> SYM["the symbol table<br/>name = address"]
    X --> REL["tools/dump_xff_reloc.py<br/>the relocations, by name"]
    IMG --> G["Ghidra<br/>a C-like first reading"]
    SYM --> G
    IMG --> D["tools/mips_disasm.py<br/>every instruction, every field"]
    G --> P["the port"]
    D --> P
    REL --> P
```

## Opening a module

The project's extractor takes an [XFF](../game/glossary.md#xff) module apart. It lays the module's sections out at a
base address, applies its relocations, and writes an image of the module as it would sit in memory
(`*_relocated.bin`), the symbol table as a list of names and addresses, and scripts that create and name the
functions in the decompiler. The port's addresses put each module at its own base: KERNEL at `0x40000000`, GAMECORE
at `0x40100000`, MANAGER at `0x40200000`. The address in a port's [banner](function-by-function.md#the-banner) is an
address in that layout.

## The decompiler

Ghidra, with a processor module for the EE (its R5900 core and its vector instructions), turns the instructions
into C-like code. Each module has its own Ghidra instance, and each answers on a local port (MANAGER 8080, KERNEL
8081, GAMECORE 8082), so a function's decompilation can be fetched by name from a terminal:

```
curl -s -X POST http://localhost:8082/decompile -d "initgc"
```

Ghidra's output is a first reading, not the last word. Where it and the instructions disagree, the instructions win,
and for some code it is not used at all (see [The vector unit](#the-vector-unit-vu0) below).

## The project's own tools

- A disassembler prints the raw instructions of an image with every field decoded. It is the reading of
  record when the decompiler is in doubt.
- A relocation lister gives a module's relocations, each with the name of its symbol.
- An extent check finds where a function really ends.
- Two more compare each function across the preview and retail
  builds (see [The retail switch](retail-switch.md)).

## Relocations: the number printed is not always the address meant

A module can load anywhere, so an instruction that names a global, or calls into another module, is written with a
placeholder. The loader fills it in from a [relocation](../game/glossary.md#relocation) record, which names the
symbol. The decompiler does not apply those records to every operand, so the address it shows can be stale. The
relocation's name decides what an instruction means, never the number printed.

The trap is real. KERNEL keeps its unit vectors 16 bytes apart, and in the preview build a stale data address sits 16
bytes past the true one. So the address printed for `XUnitVector` is the true place of `YUnitVector`, and the one
printed for `YUnitVector` is `ZUnitVector`'s: real constants, correctly aligned, and the wrong axis. Only the
relocation, which names `XUnitVector`, tells them apart.

Calls between modules have the same trap. Measured on 5 September 2026, between 37% and 61% of the call and jump
instructions in each module carry a relocation against a symbol the module does not hold. The address such an
instruction encodes is not its target, and it can decode onto a real, unrelated function.

## What else the instructions hide

- **Where a function ends.** The first return is not always the end, and a function that ends by jumping into
  another one has no return at all. A start is found right after another function's final jump and the instruction
  that follows it, not by the look of its first instructions.
- **Delay slots.** On MIPS the instruction right after a branch or a call runs before the branch lands. In the port
  its effect comes first.
- **Floats.** The EE's floating-point unit has no NaN and no denormals. The bit pattern `0x7FFFFFFF` is its largest
  number and a NaN on a PC, so the port compares such constants on their bits.
- **Address 0.** The console has memory at address 0, and the game reads through null pointers on purpose. The port
  gives the first 64 KB a zero-filled stand-in (`kernel::ps2mem`); a null pointer is never "fixed" by changing the
  order things start in.
- **Pointer width.** A pointer is 4 bytes on the console and 8 on a PC. The game's memory keeps 4-byte pointers (a
  [struct view](../reference/data/views.md) reads them as `Ptr32`), because an 8-byte write would overwrite the field
  beside it.
- **Text.** The game's debug strings are in EUC-JP, a Japanese encoding.
- **Two builds, one address.** One address can hold different functions in the preview and the retail build, or in
  two modules. On 18 September 2026, at least 136 addresses were named by different functions in the two builds. So
  the build is settled before anything at an address is read.

## The vector unit (VU0)

The EE has a vector unit, [VU0](../game/glossary.md#vu0), which the game uses as a coprocessor for its vector and
matrix maths. One instruction works on four floats at once, and many take one lane of a register and apply it to all
four, as `vmulbc.x` does with the x lane. The decompiler loses which lane. So VU0 code is not ported from Ghidra: it
is read from the disassembler, whose vector decoder was rewritten from the processor's definitions on 12 May 2026,
and translated one instruction at a time with `src/kernel/math/vu0_intrinsics.h`:

| Instruction | In the port |
|---|---|
| `vmul` | `vu0::vmul(a, b)` |
| `vmulbc.x` | `vu0::vmulbc_x(a, b)` |
| `vopmula` | `vu0::vopmula(a, b)` |

The header rounds as the console does, toward zero, so its results are the console's to the bit. On ARM it runs on
NEON, and `tests/test_vu0_simd.cpp` checks that the bits stay the same.

The second vector unit, [VU1](../game/glossary.md#vu1), runs the game's microprograms, which prepare models,
particles and shadows for the graphics chip. A disassembler of their own prints them; the port draws what they
would have prepared with bgfx (see [Drawing a frame](../game/rendering.md)).

## The parts that spoke to the hardware

Some functions write the console's hardware registers directly: the graphics chip ([GS](../game/glossary.md#gs)) and
the transfers that feed it ([DMA](../game/glossary.md#dma), [GIF](../game/glossary.md#gif),
[VIF](../game/glossary.md#vif)), the sound chip ([SPU2](../game/glossary.md#spu2)), the video decoder, and the disc
and the controllers through the IOP. A PC has none of these. Such a function is not translated: its row in the
tracking database is a [skip](../game/glossary.md#skip) with its reason, and a
[host equivalent](../game/glossary.md#host-equivalent) in a `*_backend.h` file does the same job, marked
`// Host equivalent of <name>`. The disc-stream reader `iosCdStRead`, for one, has a host equivalent that reads the
player's copy of the game.

The line is drawn as low as it can be. The game's display-list code still builds the packets it built for the
console, and the IOP's sound driver is ported as logic like the rest; only the chips under them are PC code.
[Original and new](../game/original-and-new.md#what-the-pc-does-in-place-of-the-console) goes through each system.
