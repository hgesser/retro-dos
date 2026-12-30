# netcat

This is Netcat from mTCP, the TCP/IP programs for DOS by Michael B. Brutman, adapted
for Retro-DOS. There it is called `nc`, but this name already belongs to the Network
Commander here.

Source: https://github.com/mbbrutman/mTCP, commit f8a92111 of December 2026, file
`src/APPS/NC/NC.CPP`. Homepage: https://www.brutman.com/mTCP/mTCP.html

**License:** GNU General Public License, version 3 or later, see `LICENSE`. It covers
everything in this directory, including the changes.

## Examples

On one computer wait for a file, on the other one send it:

```
netcat -listen 5555 -bin > file.zip
netcat -target 192.168.1.20 5555 -bin < file.zip
```

On macOS and Linux the other side is `nc -l 5555 > file.zip` or
`nc -N 192.168.1.20 5555 < file.zip` (without `-N` on macOS). GNU Netcat, for example
from Homebrew, needs `nc -l -p 5555`: without `-p` it listens on any port. On macOS
port 5000 is often taken by the system.

Without redirection you type what is sent: Alt-H shows help, Ctrl-Z ends the input,
Ctrl-C the program. Nothing is encrypted.

## Changes for Retro-DOS (December 2026)

- TCP/IP comes from the kernel through `libs/mtcp`. So the settings for buffers of
  mTCP have no effect, and there are no statistics of the packets at the end
- The kernel chooses the local port if `-srcport` is missing
- Ctrl-C ends the program instead of being sent, because there is no Ctrl-Break
- Text mode is part of the program, in DOS it was part of the C library. If the
  other side sends lines with CR/LF, they stay that way even without `-telnet_nl`
- A line is sent when you press Enter, like on Unix. Until then Backspace corrects it.
  With `-bin` or `-char` every key is sent at once, as in the original
- What you type is visible, like in a terminal on Unix. `-noecho` or Alt-E turn this
  off, for example if the other side sends it back. `-echo` is no longer necessary
- Error messages tell the reason, Alt-E shows a message instead of a sound
- A message if the other side closes before a file was sent completely
- Fixed: keys are counted correctly with `-telnet_nl`, errors when sending them and
  when reading the input are noticed, names that are too long are rejected
