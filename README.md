# MeshTerm4DOS

A native 386+ DOS terminal for MeshCore Companion radios. Read channel conversations, send direct messages and reply with mentions from an 80×25 text screen.

**0.4.2-beta** · MIT · [Manual em português](LEIAME.TXT) · [Release notes](RELEASE.md)

## Run

Download the DOS binary ZIP from **Releases** and extract it into a writable directory. Run the demo without a radio first.

```dos
MESHTERM DEMO
```

Connect a Companion radio to the serial port visible to DOS. For COM1 at 115200 baud, run

```dos
MESHTERM 1 115200
```

The port number is 1–4. Match the radio's baud rate. The default is COM1 at 115200, 8N1. In DOSBox, map the host serial port to the corresponding virtual COM port. Close other programs using that port. For example, with a Windows radio on COM8, use this line under `[serial]` in the DOSBox configuration.

```ini
serial1=directserial realport:COM8
```

Use an 80386 or later, DOS real mode, an 80×25 colour text display and code page 850. The DOS executable runs without Python. English is the default on first launch. Existing preferences take precedence.

## Keyboard guide

| Keys | Action |
| --- | --- |
| F1, F2 / F3 | List channels, previous / next channel |
| F4 | Open a private conversation |
| F5 | Reconnect and refresh the radio |
| F6 | Cycle amber, green and white |
| F7 | Select a live message with arrows. Enter prepares a reply. Enter again sends it |
| F8 | Filter incoming messages by sender or content |
| F9 then L / B | Switch English and Portuguese / toggle the bell |
| F9 then G / H | Toggle logging / read the active archive |
| F9 then A / I | All activity / radio information |
| Ctrl-U | Clear a draft before changing destination |
| F10 | Confirm exit |

## Files and privacy

Settings and filters live in MESHTERM.CFG in the working directory. Logging starts off. Enabling it writes new messages, including private conversations, in plain CP850 text to .CH and .DM files. Keep these files private. Disabling logging leaves existing archives readable. The chat restores up to 64 archived lines after radio sync and on conversation changes. F7 applies to live messages only.

**F1 then C can overwrite a radio channel.** Select an empty slot or back up its existing settings first. Supply a name of 1–31 UTF-8 bytes and a 32-digit hexadecimal key. Confirm with Y in English or S in Portuguese. Esc cancels before confirmation. Slot zero is protected. If verification fails, refresh with F5 before retrying.

## Build and test

On Linux with GCC supporting -m16, GNU binutils and Python 3, run

```sh
sh BUILD.SH
gcc -O1 -no-pie -fsanitize=address,undefined -x c TEST.C -o build/test
./build/test
```

The build produces MESHTERM.EXE. Host tests simulate serial traffic and use temporary files. They do not exercise DOS interrupts or physical serial hardware.

## Português

Extrai o ZIP da versão DOS para uma pasta com permissões de escrita. Executa `MESHTERM DEMO` para experimentar. Para usar a COM1 a 115200 baud, executa `MESHTERM 1 115200`. Prime F9 e depois L para mudar para português. Consulta o [manual](LEIAME.TXT) para configurar os canais e o histórico.

Copyright © 2026 Ama. [MIT licence](LICENSE.TXT).
