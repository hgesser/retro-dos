<!-- Generated from functions.txt and intro.en.md by "make docs", do not edit -->

# BDOS functions

[Deutsch](README.de.md)

All function numbers of Retro-DOS, MS-DOS 6.22 (`int 21h`) and CP/M (`CALL 5`). MS-DOS took
over the first numbers from CP/M, and Retro-DOS uses those of MS-DOS. Our own functions begin
at 0x100.

X = available, – = not available. Retro-DOS has 93 functions, MS-DOS 103 and CP/M 74.

- **Retro-DOS** means the kernel (`kernel/bdos.c`). Programs for MS-DOS run in the emulator
  [`x86`](../../tools/x86/README.md), which offers many more functions of MS-DOS.
- **CP/M** means CP/M 2.2, CP/M 3 (CP/M Plus) and CP/M-86. If only one of them has a function,
  the description says so. Functions that only MP/M and other relatives have are missing. The
  manuals of CP/M count in decimal, so function 44 is 0x2C here.
- If a number means something else in CP/M than in MS-DOS, it has two rows.
- Functions that only exist in versions of MS-DOS for ROM (0x6D to 0x6F) or from Windows 95 on
  (0x70 to 0x73) are missing, except for 0x7143, which Retro-DOS uses, too.

## Differences for all functions

| | Retro-DOS | MS-DOS |
|---|---|---|
| Call | `SVC #0`, number in `x8` | `INT 21h`, number in `AH` |
| Parameters | `x0` to `x2`, addresses with 64 bits | 16-bit registers, addresses with segment and offset |
| Result | `x0`, errors are negative (`ERR_...` in [`bdos.h`](../../kernel/bdos.h)) | registers, mostly errors with the carry flag and a number in `AX` |
| File names | long names, up to 259 characters for a path | 8.3 |
| Unknown number | -1 | 0 in `AL` |

The last column of the table only contains what goes beyond this.

## Table

| Number | Name | Retro-DOS | MS-DOS 6.22 | CP/M | Purpose | Differences from MS-DOS |
|---|---|:-:|:-:|:-:|---|---|
| 0x00 | Terminate Program | – | X | X | End the program |  |
| 0x01 | Read Keyboard with Echo | X | X | X | Read a character and show it | Special keys such as the arrows arrive as ESC sequences, not as 0 and a second code. Ctrl-Z at the end of redirected input |
| 0x02 | Display Character | X | X | X | Print a character |  |
| 0x03 | Auxiliary Input | – | X | X | Read a character from the auxiliary device (serial port, in CP/M first the paper tape reader) |  |
| 0x04 | Auxiliary Output | – | X | X | Send a character to the auxiliary device |  |
| 0x05 | Print Character | – | X | X | Send a character to the printer |  |
| 0x06 | Direct Console I/O | – | X | X | Read or print a character without handling of Ctrl-C and the like, without waiting |  |
| 0x07 | Direct Console Input | – | X | – | Wait for a character, no echo, no check for Ctrl-C |  |
| 0x07 | Get I/O Byte / Aux Input Status | – | – | X | CP/M 2: get the assignment of the devices (I/O byte). CP/M 3: is a character waiting at the auxiliary device? |  |
| 0x08 | Read Keyboard Without Echo | X | X | – | Read a character without showing it | As with 0x01 |
| 0x08 | Set I/O Byte / Aux Output Status | – | – | X | CP/M 2: set the assignment of the devices. CP/M 3: can the auxiliary device take a character? |  |
| 0x09 | Display String | X | X | X | Print a text | The text ends with a zero byte instead of `$` |
| 0x0A | Buffered Keyboard Input | X | X | X | Read a line into a buffer | The text ends with a zero byte instead of CR. Returns 0, or an error after Ctrl-C and at the end of redirected input. COMMAND.COM also gets earlier lines and completion with Tab |
| 0x0B | Check Keyboard Status | X | X | X | Is a character waiting? | 1 = yes instead of FFh. Redirected input always counts as ready |
| 0x0C | Flush Buffer, Read Keyboard | – | X | – | Forget keys typed ahead, then call an input function |  |
| 0x0C | Return Version Number | – | – | X | Version of CP/M (MS-DOS: 0x30) |  |
| 0x0D | Reset Drive | – | X | X | MS-DOS: write all buffers to the disks. CP/M: also make drive A: the current one |  |
| 0x0E | Set Default Drive | X | X | X | Change the current drive, 0 = A: | Returns 0 or an error instead of the number of drives |
| 0x0F | Open File with FCB | – | X | X | Open a file by file control block (FCB) |  |
| 0x10 | Close File with FCB | – | X | X | Close a file by FCB |  |
| 0x11 | Find First File with FCB | – | X | X | Find the first matching file by FCB |  |
| 0x12 | Find Next File with FCB | – | X | X | Find the next matching file by FCB |  |
| 0x13 | Delete File with FCB | – | X | X | Delete files by FCB |  |
| 0x14 | Sequential Read | – | X | X | Read the next record by FCB |  |
| 0x15 | Sequential Write | – | X | X | Write the next record by FCB |  |
| 0x16 | Create File with FCB | – | X | X | Create a file by FCB |  |
| 0x17 | Rename File with FCB | – | X | X | Rename files by FCB |  |
| 0x18 | Return Login Vector | – | – | X | Which drives are in use? One bit each. In MS-DOS an empty function that only returns 0 |  |
| 0x19 | Get Default Drive | X | X | X | Number of the current drive, 0 = A: |  |
| 0x1A | Set Disk Transfer Address | – | X | X | Set the buffer (DTA, in CP/M DMA address) for searching and for FCB functions |  |
| 0x1B | Get Default Drive Data | – | X | – | Cluster size, number of clusters and media type of the current drive |  |
| 0x1B | Get Allocation Vector Address | – | – | X | Address of the bitmap of used blocks |  |
| 0x1C | Get Drive Data | – | X | – | The same as MS-DOS 0x1B for any drive |  |
| 0x1C | Write Protect Disk | – | – | X | Protect the current drive from writing until the next reset |  |
| 0x1D | Get Read-Only Vector | – | – | X | Which drives are write-protected? In MS-DOS an empty function that only returns 0 |  |
| 0x1E | Set File Attributes | – | – | X | Set attributes of a file by FCB. In MS-DOS an empty function that only returns 0, see 0x43 |  |
| 0x1F | Get Default DPB | – | X | X | Address of the parameter block (DPB) of the current drive |  |
| 0x20 | Set/Get User Code | – | – | X | Get or change the user number (0 to 15). In MS-DOS an empty function that only returns 0 |  |
| 0x21 | Random Read | – | X | X | Read any record by FCB |  |
| 0x22 | Random Write | – | X | X | Write any record by FCB |  |
| 0x23 | Get File Size | – | X | X | Size of a file in records, by FCB |  |
| 0x24 | Set Random Record Number | – | X | X | Calculate the record number for random access from the current position |  |
| 0x25 | Set Interrupt Vector | – | X | – | Set the handler of an interrupt |  |
| 0x25 | Reset Drive | – | – | X | Reset certain drives, for example after changing the disk |  |
| 0x26 | Create New PSP | – | X | – | Create the program segment prefix (PSP) of a new program |  |
| 0x27 | Random Block Read | – | X | – | Read several records by FCB |  |
| 0x28 | Random Block Write | – | X | – | Write several records by FCB |  |
| 0x28 | Write Random with Zero Fill | – | – | X | As 0x22, but fill newly allocated blocks with zeros |  |
| 0x29 | Parse Filename | – | X | – | Turn a file name from a text into an FCB (CP/M 3: 0x98) |  |
| 0x2A | Get Date | X | X | – | Get the date | Fills a structure with date and time, the same as 0x2C |
| 0x2A | Lock Record | – | – | X | CP/M 3: lock a record. Only for programs made for MP/M, always successful |  |
| 0x2B | Set Date | X | X | – | Set the date | Pointer to a structure. An invalid date returns a negative error instead of FFh |
| 0x2B | Unlock Record | – | – | X | CP/M 3: unlock a record. Only for programs made for MP/M, always successful |  |
| 0x2C | Get Time | X | X | – | Get the time | Fills a structure with date and time, the same as 0x2A |
| 0x2C | Set Multi-Sector Count | – | – | X | CP/M 3: number of records that read and write functions transfer at once |  |
| 0x2D | Set Time | X | X | – | Set the time | As with 0x2B |
| 0x2D | Set BDOS Error Mode | – | – | X | CP/M 3: end the program after errors, or return them to it |  |
| 0x2E | Set/Reset Verify Flag | – | X | – | Switch checking after writing on or off |  |
| 0x2E | Get Disk Free Space | – | – | X | CP/M 3: free space of a drive |  |
| 0x2F | Get Disk Transfer Address | – | X | – | Get the address set by 0x1A |  |
| 0x2F | Chain to Program | – | – | X | CP/M 3: end and start another program |  |
| 0x30 | Get Version Number | – | X | – | Version of MS-DOS |  |
| 0x30 | Flush Buffers | – | – | X | CP/M 3: write all buffers to the disks |  |
| 0x31 | Keep Program | – | X | – | End the program but keep it in memory (TSR) |  |
| 0x31 | Get/Set System Control Block | – | – | X | CP/M 3: read or change variables of the system |  |
| 0x32 | Get DPB | – | X | – | Address of the parameter block (DPB) of any drive |  |
| 0x32 | Direct BIOS Call | – | – | X | CP/M 3 and CP/M-86: call a function of the BIOS |  |
| 0x33 | Ctrl-C Check | X | X | – | Retro-DOS: has Ctrl-C been pressed? MS-DOS: get or set when Ctrl-C is checked (00h, 01h), startup drive (05h), version (06h) | **Different meaning.** 0 = has it been pressed, 1 = the program handles Ctrl-C itself from now on, 2 = dealt with, 3 = Ctrl-C ends the program again, 4 = not dealt with after all, so the program that started this one sees it. None of the subfunctions of MS-DOS exist |
| 0x33 | Set DMA Base | – | – | X | CP/M-86: segment of the address set by 0x1A |  |
| 0x34 | Get InDOS Flag Address | – | X | – | Address of the flag that tells whether MS-DOS is busy |  |
| 0x34 | Get DMA Address | – | – | X | CP/M-86: get segment and offset of the buffer |  |
| 0x35 | Get Interrupt Vector | – | X | – | Get the handler of an interrupt |  |
| 0x35 | Get Maximum Memory | – | – | X | CP/M-86: allocate the largest free area of memory |  |
| 0x36 | Get Disk Free Space | X | X | – | Size and free space of a drive | Fills a structure with the volume label and both sizes in bytes (64 bits) instead of clusters and sectors |
| 0x36 | Get Absolute Maximum Memory | – | – | X | CP/M-86: largest possible area at a given address |  |
| 0x37 | Get/Set Switch Character | – | X | – | Character that introduces options, usually `/` (undocumented) |  |
| 0x37 | Allocate Memory | – | – | X | CP/M-86: allocate memory |  |
| 0x38 | Get/Set Country Information | – | X | – | Formats of date, time, numbers and currency |  |
| 0x38 | Allocate Absolute Memory | – | – | X | CP/M-86: allocate memory at a given address |  |
| 0x39 | Create Directory | X | X | – | Create a directory |  |
| 0x39 | Free Memory | – | – | X | CP/M-86: give memory back |  |
| 0x3A | Remove Directory | X | X | – | Remove an empty directory |  |
| 0x3A | Free All Memory | – | – | X | CP/M-86: give all memory back |  |
| 0x3B | Change Current Directory | X | X | – | Change the current directory of a drive |  |
| 0x3B | Load Overlay / Program Load | – | – | X | CP/M 3: load part of a program. CP/M-86: load a program |  |
| 0x3C | Create File with Handle | X | X | – | Create a file or empty an existing one, returns a handle | Only the attributes read-only and hidden. The only devices are `CON` and `NUL` |
| 0x3C | Call RSX | – | – | X | CP/M 3: call a resident system extension |  |
| 0x3D | Open File with Handle | X | X | – | Open an existing file, returns a handle | Modes 0 to 2 only, without the bits for sharing and inheritance. Several may read a file, but writing needs it exclusively. Devices as with 0x3C |
| 0x3E | Close File with Handle | X | X | – | Close a file | Handles 0 to 2 cannot be closed, the call has no effect |
| 0x3F | Read File or Device | X | X | – | Read from a file or device | Number of bytes with 64 bits. Only handles 0 to 2 are open from the start, 3 (`AUX`) and 4 (`PRN`) are not |
| 0x40 | Write File or Device | X | X | – | Write to a file or device | As with 0x3F. Writing 0 bytes does not cut off the file at the current position |
| 0x41 | Delete File | X | X | – | Delete a file |  |
| 0x42 | Move File Pointer | X | X | – | Change the position in a file | Offset with 64 bits in one register. A position before the beginning is an error |
| 0x43 | Get/Set File Attributes | X | X | – | Get (00h) or set (01h) the attributes of a file | Only gets them, without a subfunction. To set them there is 0x7143 |
| 0x44 | IOCTL | X | X | – | Retro-DOS: is a handle the console? MS-DOS: 18 subfunctions (00h to 11h) for devices and drives | Only a small part of subfunction 00h: 1 = console, 0 = file or `NUL`, instead of the bits for the device |
| 0x45 | Duplicate File Handle | X | X | – | Get a second handle for an open file | Returns the first free handle that is not below `from`, and never 0 to 2. Both share the position in the file, and each has to be closed |
| 0x46 | Force Duplicate File Handle | X | X | – | Make a handle refer to another file, for redirections | Works for all handles from 0 to 63. Returns the old assignment of `which`, which can be given back as `handle`, so 0x45 is not necessary. As `handle`, 0 to 2 always mean the console, and -1 changes nothing and only returns the assignment |
| 0x47 | Get Current Directory | X | X | – | Current directory of a drive, without drive and leading `\` | The buffer needs 260 bytes instead of 64 |
| 0x48 | Allocate Memory | X | X | – | Allocate memory | Size in bytes instead of paragraphs of 16 bytes. Returns the address, or 0 if there is not enough, and not the size of the largest free block |
| 0x49 | Free Allocated Memory | X | X | – | Give memory back | Address instead of a segment |
| 0x4A | Set Memory Block Size | – | X | – | Make allocated memory larger or smaller |  |
| 0x4B | Load and Execute Program | X | X | – | Start a program and wait for its end. MS-DOS can also only load it (01h) or load an overlay (03h) | Only starting. Parameters and environment are direct pointers, there is no parameter block. Recognizes programs for MS-DOS and refuses them with an error of its own, COMMAND.COM then calls `x86`. A text file with the line `#!link other.com` stands for that program, which sees the name of the link as its own |
| 0x4C | End Program | X | X | – | End the program with an exit code | Exit code with 64 bits instead of 8 |
| 0x4D | Get Child-Program Return Value | X | X | – | Exit code of the program started last | Can be read more than once. Does not tell how the program ended, after Ctrl-C the code is 255 |
| 0x4E | Find First File | X | X | – | Find the first matching file | The result goes to a structure given by the caller, not to the DTA, with long and short name. Finds all files, there is no choice by attributes |
| 0x4F | Find Next File | X | X | – | Find the next matching file | Needs the structure from 0x4E |
| 0x50 | Set PSP Address | – | X | – | Set the PSP of the running program |  |
| 0x51 | Get PSP Address | – | X | – | Get the PSP of the running program, the same as 0x62 |  |
| 0x52 | Get List of Lists | – | X | – | Address of internal tables (undocumented) |  |
| 0x53 | Translate BPB to DPB | – | X | – | Calculate a drive parameter block from the data of the boot sector (undocumented) |  |
| 0x54 | Get Verify State | – | X | – | Get the setting from 0x2E |  |
| 0x55 | Create Child PSP | – | X | – | Create the PSP of a child program (undocumented) |  |
| 0x56 | Rename File | X | X | – | Rename a file or directory or move it on the same drive |  |
| 0x57 | Get/Set File Date and Time | X | X | – | Get (00h) or set (01h) date and time of an open file | Only sets them, without a subfunction, and the file has to be open for writing. To get them there is 0x4E |
| 0x58 | Allocation Strategy | – | X | – | How 0x48 looks for memory, and whether it uses the upper memory (UMB) |  |
| 0x59 | Get Extended Error | – | X | – | Details about the last error |  |
| 0x5A | Create Temporary File | – | X | – | Create a file with a name not used yet |  |
| 0x5B | Create New File | – | X | – | Create a file, but fail if it exists |  |
| 0x5C | Lock/Unlock File | – | X | – | Lock part of a file for others, or unlock it |  |
| 0x5D | Server Functions | – | X | – | Internal functions for networks, among others 0Ah: set the extended error |  |
| 0x5E | Network Machine Name and Printer | – | X | – | Name of the computer in the network (00h), settings of network printers (02h, 03h) |  |
| 0x5F | Network Connections | – | X | – | List (02h), make (03h) and delete (04h) connections to network drives and printers |  |
| 0x60 | Get Full Path | X | X | – | Turn a name into its full path (in MS-DOS undocumented, known as TRUENAME) | The buffer needs 260 bytes instead of 128 |
| 0x62 | Get PSP Address | – | X | – | Get the PSP of the running program |  |
| 0x62 | Free Blocks | – | – | X | CP/M 3: free blocks of files that were never closed |  |
| 0x63 | Get DBCS Lead Byte Table | – | X | – | Table for characters of two bytes in East Asian versions. Microsoft calls this function obsolete |  |
| 0x63 | Truncate File | – | – | X | CP/M 3: cut off a file after a record |  |
| 0x64 | Set Device Driver Lookahead | – | X | – | Internal setting for reading from the keyboard, used by PRINT (undocumented) |  |
| 0x64 | Set Directory Label | – | – | X | CP/M 3: set the label of a drive and its options for passwords and time stamps |  |
| 0x65 | Get Extended Country Information | – | X | – | Tables for capital letters, sorting and file names, convert characters to capitals |  |
| 0x65 | Return Directory Label Data | – | – | X | CP/M 3: get the options from 0x64 |  |
| 0x66 | Get/Set Global Code Page | – | X | – | Get or change the code page |  |
| 0x66 | Read File Date Stamps | – | – | X | CP/M 3: time stamps and password mode of a file |  |
| 0x67 | Set Maximum Handle Count | – | X | – | How many files the program may open |  |
| 0x67 | Write File XFCB | – | – | X | CP/M 3: set the password of a file |  |
| 0x68 | Commit File | X | X | – | Write the buffers of a file to the disk | Otherwise a file only gets its new size when it is closed |
| 0x68 | Set Date and Time | – | – | X | CP/M 3: set date and time |  |
| 0x69 | Get/Set Disk Serial Number | – | X | – | Serial number and label of a disk (undocumented) |  |
| 0x69 | Get Date and Time | – | – | X | CP/M 3: get date and time |  |
| 0x6A | Commit File | – | X | – | The same as 0x68 (undocumented) |  |
| 0x6A | Set Default Password | – | – | X | CP/M 3: password that is tried for protected files |  |
| 0x6B | Return Serial Number | – | – | X | CP/M 3: serial number of the system. In MS-DOS from version 5 an empty function that only returns 0 |  |
| 0x6C | Extended Open/Create | – | X | – | Combines 0x3C, 0x3D and 0x5B: says what to do if the file exists or not |  |
| 0x6C | Get/Set Program Return Code | – | – | X | CP/M 3: exit code for the next program |  |
| 0x6D | Get/Set Console Mode | – | – | X | CP/M 3: how input and output treat Ctrl-C, Ctrl-S, tabs and the like |  |
| 0x6E | Get/Set Output Delimiter | – | – | X | CP/M 3: character that ends a text for 0x09, at first `$` |  |
| 0x6F | Print Block | – | – | X | CP/M 3: print a text of a given length |  |
| 0x70 | List Block | – | – | X | CP/M 3: send a text of a given length to the printer |  |
| 0x98 | Parse Filename | – | – | X | CP/M 3: turn a file name from a text into an FCB (MS-DOS: 0x29) |  |
| 0x100 | Graphics Mode | X | – | – | Graphics with 640 x 480 pixels on or off, returns the old state |  |
| 0x101 | Draw Image | X | – | – | Draw an image in graphics mode |  |
| 0x102 | Read Screen Text | X | – | – | Get characters and colors of the text screen |  |
| 0x103 | Check Devices | X | – | – | Look for connected and removed devices now |  |
| 0x104 | Get PCI Device | X | – | – | Information about a PCI device |  |
| 0x105 | Get USB Device | X | – | – | Information about a USB device |  |
| 0x106 | Get Drive Place | X | – | – | On which device and partition is a drive? |  |
| 0x107 | Set Glyphs | X | – | – | Change the images of characters, or return to the usual ones |  |
| 0x108 | Get Glyphs | X | – | – | Get the images of all 256 characters |  |
| 0x109 | Print Symbol | X | – | – | Print the symbol of a character, also of control characters |  |
| 0x10A | Get Network Adapter | X | – | – | State, addresses and counters of a network adapter |  |
| 0x10B | Get ARP Entry | X | – | – | Known hardware addresses in the network |  |
| 0x10C | ARP Request | X | – | – | Which hardware address belongs to an IP address? |  |
| 0x10D | Ping | X | – | – | Send a packet to an IP address and wait for the answer |  |
| 0x10E | UDP Open | X | – | – | Open a UDP socket |  |
| 0x10F | UDP Send | X | – | – | Send a UDP packet |  |
| 0x110 | UDP Receive | X | – | – | Wait for a UDP packet |  |
| 0x111 | UDP Close | X | – | – | Close a UDP socket |  |
| 0x112 | TCP Connect | X | – | – | Open a TCP connection |  |
| 0x113 | TCP Send | X | – | – | Send data over a TCP connection |  |
| 0x114 | TCP Receive | X | – | – | Receive data from a TCP connection |  |
| 0x115 | TCP Close | X | – | – | Close a TCP socket |  |
| 0x116 | Random Bytes | X | – | – | Random numbers from the hardware, for encryption |  |
| 0x117 | TCP Listen | X | – | – | Wait for TCP connections at a port |  |
| 0x118 | TCP Accept | X | – | – | Fetch the next connection at this port |  |
| 0x119 | TCP Info | X | – | – | State of a TCP connection |  |
| 0x11A | TCP Finish | X | – | – | Send nothing more, but still receive |  |
| 0x11B | Start Capture | X | – | – | Keep copies of all network packets, or stop |  |
| 0x11C | Get Captured Packet | X | – | – | Fetch the next copy |  |
| 0x11D | Large Screen | X | – | – | Graphics in true color with the pixels of the monitor |  |
| 0x11E | Draw Picture | X | – | – | Draw on the large screen |  |
| 0x11F | Get Mouse | X | – | – | Movements, buttons and wheel of the mouse |  |
| 0x120 | Read Kernel Message | X | – | – | Messages of the kernel, for `dmesg` |  |
| 0x121 | Get Keyboard | X | – | – | Name and layout of a keyboard |  |
| 0x122 | Set Keyboard Layout | X | – | – | Change the layout of one or all keyboards |  |
| 0x123 | Run on Core | X | – | – | Start a program on the second core without waiting for it |  |
| 0x124 | Get Core | X | – | – | What is the second core doing? |  |
| 0x125 | Stop Core | X | – | – | End the program on the second core |  |
| 0x126 | Set Service | X | – | – | Start a program whenever somebody connects to a port, or remove this service |  |
| 0x127 | Get Service | X | – | – | Information about a service |  |
| 0x128 | Get Service Port | X | – | – | For which port was this program started as a service? |  |
| 0x129 | Look at Session | X | – | – | What does the screen show? For `sshd` |  |
| 0x12A | Type into Session | X | – | – | Type characters as if they came from the keyboard, for `sshd` |  |
| 0x12B | Write Kernel Message | X | – | – | Add a message for `dmesg` |  |
| 0x12C | Get System Information | X | – | – | Information about the computer, such as memory and time since power-on |  |
| 0x12D | WLAN Scan | X | – | – | Look for WLANs nearby |  |
| 0x12E | Get WLAN State | X | – | – | State of the WLAN connection |  |
| 0x12F | WLAN Reconfigure | X | – | – | Read `wpa_supplicant.conf` again and connect |  |
| 0x130 | Restart | X | – | – | Restart the computer, on request from another partition or once with `tryboot.txt` |  |
| 0x131 | Protect Memory | X | – | – | No access to a part of the program's own memory. The C library puts it at the end of the stack |  |
| 0x132 | Fork Program | X | – | – | Continue the program twice, like `fork()` in Unix, but one after the other: the child gets 0 and runs first. When it ends, its parent gets back its memory, registers, redirections and current directories, and continues with the number of the child. Then x1 is the exit code of the child, in the child x1 is its own number. Up to 15 copies in each other |  |
| 0x133 | Create Pipe | X | – | – | Create a pipe in memory: what is written to `handles[1]` can be read from `handles[0]`. Reading never waits, an empty pipe is at its end. Up to 64 MB can wait there |  |
| 0x7143 | Set File Attributes | X | – | – | Set the attributes of a file. The number comes from Windows 95, where 7143h gets and sets attributes of files with long names | Not in MS-DOS 6.22, there 0x43 with subfunction 01h does this. Without the subfunctions of Windows 95 |

## Calling the functions of Retro-DOS

Programs in C use `bdos_call()`, `bdos_call2()` and `bdos_call3()` from
[`bdos.h`](../../kernel/bdos.h) or the C library. The structures are there and in
[`devices.h`](../../kernel/devices.h), [`image.h`](../../kernel/image.h),
[`log.h`](../../kernel/log.h) and [`reboot.h`](../../kernel/reboot.h). "error" is one of the
negative numbers `ERR_...`. A drive is 0 = the current one, 1 = A: and so on, only 0x0E and 0x19
count from 0 = A:.

| Number | Name | `x0`, `x1`, `x2` | Result in `x0` |
|---|---|---|---|
| 0x01 | Read Keyboard with Echo |  | character |
| 0x02 | Display Character | `char c` |  |
| 0x08 | Read Keyboard Without Echo |  | character |
| 0x09 | Display String | `const char *text` |  |
| 0x0A | Buffered Keyboard Input | `uint8_t *buf` | 0 or error |
| 0x0B | Check Keyboard Status |  | 1 or 0 |
| 0x0E | Set Default Drive | `int drive` | 0 or error |
| 0x19 | Get Default Drive |  | drive |
| 0x2A | Get Date | `struct date_time *` |  |
| 0x2B | Set Date | `const struct date_time *` | 0 or error |
| 0x2C | Get Time | `struct date_time *` |  |
| 0x2D | Set Time | `const struct date_time *` | 0 or error |
| 0x33 | Ctrl-C Check | `BREAK_...` | 1 = pressed, 0 |
| 0x36 | Get Disk Free Space | `int drive, struct drive_info *` | 0 or error |
| 0x39 | Create Directory | `const char *path` | 0 or error |
| 0x3A | Remove Directory | `const char *path` | 0 or error |
| 0x3B | Change Current Directory | `const char *path` | 0 or error |
| 0x3C | Create File with Handle | `const char *path, int attributes` | handle or error |
| 0x3D | Open File with Handle | `const char *path, OPEN_...` | handle or error |
| 0x3E | Close File with Handle | `int handle` | 0 or error |
| 0x3F | Read File or Device | `int handle, void *buf, uint64_t size` | bytes or error |
| 0x40 | Write File or Device | `int handle, const void *buf, uint64_t size` | bytes or error |
| 0x41 | Delete File | `const char *path` | 0 or error |
| 0x42 | Move File Pointer | `int handle, int64_t offset, SEEK_FROM_...` | position or error |
| 0x43 | Get/Set File Attributes | `const char *path` | FILE_... or error |
| 0x44 | IOCTL | `int handle` | 1 or 0 |
| 0x45 | Duplicate File Handle | `int handle, int from` | new handle or error |
| 0x46 | Force Duplicate File Handle | `int handle, int which` | old assignment or error |
| 0x47 | Get Current Directory | `int drive, char *buf` | 0 or error |
| 0x48 | Allocate Memory | `uint64_t size` | address or 0 |
| 0x49 | Free Allocated Memory | `uint64_t address` | 0 or error |
| 0x4B | Load and Execute Program | `const char *path, const char *args, const char *env` | 0 or error |
| 0x4C | End Program | `int64_t code` | does not return |
| 0x4D | Get Child-Program Return Value |  | exit code |
| 0x4E | Find First File | `const char *pattern, struct find_data *` | 0 or error |
| 0x4F | Find Next File | `struct find_data *` | 0 or error |
| 0x56 | Rename File | `const char *from, const char *to` | 0 or error |
| 0x57 | Get/Set File Date and Time | `int handle, uint16_t date, uint16_t time` | 0 or error |
| 0x60 | Get Full Path | `const char *name, char *buf` | 0 or error |
| 0x68 | Commit File | `int handle` | 0 or error |
| 0x100 | Graphics Mode | `int on` | old state |
| 0x101 | Draw Image | `const struct image *` |  |
| 0x102 | Read Screen Text | `uint16_t cells[30 * 80]` | row * 256 + column |
| 0x103 | Check Devices |  | 0 |
| 0x104 | Get PCI Device | `int number, struct pci_info *` | 0 or error |
| 0x105 | Get USB Device | `int number, struct usb_info *` | 0 or error |
| 0x106 | Get Drive Place | `int drive, struct drive_place *` | 0 or error |
| 0x107 | Set Glyphs | `int first, int count, const uint8_t *images` | 0 |
| 0x108 | Get Glyphs | `uint8_t images[256 * 16]` | 0 |
| 0x109 | Print Symbol | `char c` | 0 |
| 0x10A | Get Network Adapter | `int number, struct net_info *` | 0 or error |
| 0x10B | Get ARP Entry | `int number, struct arp_entry *` | 0 or error |
| 0x10C | ARP Request | `struct arp_entry *` | 0 or error |
| 0x10D | Ping | `struct ping *` | 0 or error |
| 0x10E | UDP Open | `int port` | socket or error |
| 0x10F | UDP Send | `const struct udp_packet *` | 0 or error |
| 0x110 | UDP Receive | `struct udp_packet *` | 0 or error |
| 0x111 | UDP Close | `int socket` | 0 or error |
| 0x112 | TCP Connect | `const struct tcp_connect *` | socket or error |
| 0x113 | TCP Send | `const struct tcp_data *` | 0 or error |
| 0x114 | TCP Receive | `struct tcp_data *` | 0 or error |
| 0x115 | TCP Close | `int socket` | 0 or error |
| 0x116 | Random Bytes | `void *buf, uint64_t size` | 0 or error |
| 0x117 | TCP Listen | `int port` | socket or error |
| 0x118 | TCP Accept | `const struct tcp_accept *` | socket or error |
| 0x119 | TCP Info | `struct tcp_info *` | 0 or error |
| 0x11A | TCP Finish | `int socket` | 0 or error |
| 0x11B | Start Capture | `int bytes` | 0 or error |
| 0x11C | Get Captured Packet | `struct net_capture *` | 0 or error |
| 0x11D | Large Screen | `struct screen_size *` | 0 or error |
| 0x11E | Draw Picture | `const struct picture *` | 0 |
| 0x11F | Get Mouse | `struct mouse_event * or 0` | 1, 0 or error |
| 0x120 | Read Kernel Message | `uint64_t number, struct log_entry *` | next number or error |
| 0x121 | Get Keyboard | `int number, struct keyboard_info *` | 0 or error |
| 0x122 | Set Keyboard Layout | `const char *layout, uint32_t keyboards` | 0 or error |
| 0x123 | Run on Core | `const char *path, const char *args, const char *env` | 0 or error |
| 0x124 | Get Core | `int core, struct core_info *` | 0 or error |
| 0x125 | Stop Core | `int core` | 0 or error |
| 0x126 | Set Service | `const struct service *` | 0 or error |
| 0x127 | Get Service | `int number, struct service_info *` | 0 or error |
| 0x128 | Get Service Port |  | port or 0 |
| 0x129 | Look at Session | `struct session_screen *` | 0 |
| 0x12A | Type into Session | `const char *keys, uint64_t count` | count or error |
| 0x12B | Write Kernel Message | `const char *subsystem, const char *text` | 0 |
| 0x12C | Get System Information | `struct system_info *` | 0 |
| 0x12D | WLAN Scan | `struct wlan_network *, int count` | count or error |
| 0x12E | Get WLAN State | `struct wlan_state *` | 0 or error |
| 0x12F | WLAN Reconfigure |  | 0 or error |
| 0x130 | Restart | `int partition, RESTART_...` | error |
| 0x131 | Protect Memory | `void *start, uint64_t size` | 0 or error |
| 0x132 | Fork Program |  | 0 or number of the child, or error |
| 0x133 | Create Pipe | `int *handles` | 0 or error |
| 0x7143 | Set File Attributes | `const char *path, int attributes` | 0 or error |

## Sources

The columns for MS-DOS and CP/M come from these documents:

- **MS-DOS, documented functions:** Microsoft,
  [*MS-DOS Programmer's Reference*, version 5, 1991](https://ftp.mirrorservice.org/sites/www.bitsavers.org/pdf/microsoft/msdos_5/Microsoft_-_MS-DOS_Programmers_Reference_1991.pdf),
  chapter 8. Section 8.4 lists the obsolete functions 18h, 1Dh, 1Eh, 20h, 61h and 63h.
- **MS-DOS, all numbers up to 6Ch:** Microsoft,
  [source code of MS-DOS 4.0, `MS_TABLE.ASM`](https://github.com/microsoft/MS-DOS/blob/main/v4.0/src/DOS/MS_TABLE.ASM),
  the table of the system calls.
- **MS-DOS, undocumented functions and versions:** Ralf Brown's Interrupt List,
  [`INT 21h`](http://www.ctyme.com/intr/int-21.htm), among others
  [37h](http://www.ctyme.com/intr/rb-2752.htm), [52h](http://www.ctyme.com/intr/rb-2983.htm),
  [53h](http://www.ctyme.com/intr/rb-2985.htm), [55h](http://www.ctyme.com/intr/rb-2989.htm),
  [60h](http://www.ctyme.com/intr/rb-3137.htm), [61h](http://www.ctyme.com/intr/rb-3138.htm),
  [63h](http://www.ctyme.com/intr/rb-3143.htm), [64h](http://www.ctyme.com/intr/rb-3148.htm),
  [69h](http://www.ctyme.com/intr/rb-3171.htm), [6Ah](http://www.ctyme.com/intr/rb-3176.htm),
  [6Bh](http://www.ctyme.com/intr/rb-3178.htm), [6Dh](http://www.ctyme.com/intr/rb-3181.htm) and
  [71h](http://www.ctyme.com/intr/rb-3194.htm).
- **CP/M 2.2:** Digital Research, *CP/M Operating System Manual*,
  [section 5, "CP/M 2 System Interface"](http://www.gaby.de/cpm/manuals/archive/cpm22htm/ch5.htm).
- **CP/M 3:** Digital Research,
  [*CP/M Plus Programmer's Guide*, April 1983](https://ftp.mirrorservice.org/sites/www.bitsavers.org/pdf/digitalResearch/cpm_plus/CPM_Plus_Programmers_Guide_Apr83.pdf),
  section 3. According to it, 38, 39 and 41 are functions of MP/M without support in CP/M 3.
- **CP/M-86:** Digital Research,
  [*CP/M-86 System Guide*, June 1983](https://ftp.mirrorservice.org/sites/www.bitsavers.org/pdf/digitalResearch/cpm-86/CPM-86_System_Guide_Jun83.pdf),
  functions 50 to 59.
- **Comparison of all versions of CP/M:** John Elliott,
  [*BDOS system calls*](https://www.seasip.info/Cpm/bdos.html).

There was no list by Microsoft for exactly version 6.22. The column relies on the manual of
version 5 and on the versions in the Interrupt List ("DOS 4.0+" and the like).

## Keeping it up to date

This page is generated, do not edit it. A new function of the kernel needs a block in
[`functions.txt`](functions.txt), then call `make docs`. It reports functions that are in
`kernel/bdos.c` but not in the table, or the other way round.
