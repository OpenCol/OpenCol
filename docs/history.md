# Where OpenCol comes from

*Colonization* came out for DOS, Windows 3.1 and the Mac, all three from one program, with
mostly the screens different. OpenCol was rebuilt in four steps:

1. **win-decomp**: the patched Windows version, decompiled to C, one function at a time, each
   one checked to compile to exactly the original's bytes. The names come from the Mac version,
   which still carries most of the developers' own; the Windows version's GDI calls and its
   debugging aids helped with the rest. The result was the same game, rebuilt from its code, and
   it runs on Windows 3.1.
2. **[win-port](https://github.com/OpenCol/win-port)**: win-decomp moved to C++. It no longer
   made the same `.exe`, but it ran on today's Windows without an emulator, with any copy of the
   game sold now (GOG, Steam) or the unpatched CD.
3. **dos-decomp**: the DOS version, decompiled the same way. Since the DOS and Windows versions
   share most of their code, this went much faster. Like win-decomp, it compiles to exactly the
   original's bytes, and it runs in DOSBox.
4. **OpenCol**: dos-decomp moved to a modern compiler and to SDL3, so that it runs on today's
   systems, at higher resolutions and with quality-of-life improvements, each one an option.

The goal is to keep the design, the pictures and the rules as close to the original as they can
be, while giving the game a modern base to experiment with and improve.

How the result is checked against the original, turn by turn: [DEVELOPING.md](DEVELOPING.md).
