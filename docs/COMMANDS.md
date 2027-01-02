# Command reference

Every command the USR Modem Emulator accepts, on the USB maintenance console (115200 8N1), the RS232 host port and the USB modem port. The modem also lists them itself: `AT*HELP` (project commands), `AT*HW?` (hardware tests) and `AT*REFERENCE` (everything).

The authenticated browser terminal accepts the local command set, apart from serial-only Client Tests, transfers and PPP/SLIP. Its menu sends the same `AT*` lines; forms use friendly labels, units and schema validation, and the phonebook opens as a table. Answer Wi-Fi password prompts and Y/N confirmations in the terminal. Scans, sounds and LED tests wait for terminal keys; Ctrl-X ends a hardware bridge. Menus are disabled while the modem is busy or a command is partly typed. The browser's `AT*HELP` also explains this relationship.

The **USB modem port** is the S3's native USB, carried by the rear USB-C socket. A PC sees it as a USB serial port (a new COM port on Windows). It works like the RS232 port, with its own session, configuration screen and Client Tests settings. Only one port can have a call at a time. Differences: it has no line speed (the speed the PC sets is shown but not used) and USB does the flow control. DTR is the PC program's DTR: closing the port drops DTR, and `&D` applies. The modem sends DCD, DSR and RI to the PC as USB serial-state notifications, by the same rules as on RS232: DCD follows `&C`, DSR is always on and RI follows an incoming call's rings. On Windows (`usbser.sys`) programs see all three as modem-status lines (pyserial `.cd`, `.dsr`, `.ri`; RI as a level, on and off with each ring), and CTS shows as on. The PC sees the device as the selected model: product name and serial-port name "US Robotics Sportster 14.4k" (or the model `AT*MODEL` chose), maker "US Robotics", serial number the Wi-Fi MAC address as 12 hex digits (the `MAC:` line of `AT*WIFI?` without the colons). The serial number keeps the same COM port for the modem across firmware versions and gives each modem its own. The names are read when the modem starts, so a new model shows after `AT*RESTART`.

- Commands start with `AT` and end with Enter (CR, `S3`). Several standard commands can share a line: `ATE1V1X4`. A project command (`AT*...`) takes the rest of the line.
- `A/` (no Enter) repeats the last command line. Lines with a password are not repeated.
- Upper or lower case both work, but `AT` must be `AT` or `at`.
- `?` after a command shows its value; `=?` shows the allowed values where supported.
- A remote caller (someone who dialled in on port 23) can never reach command mode, any `AT*` command or the configuration screen.

The **network console** is the USB maintenance console over Wi-Fi, on TCP port 2001 (raw bytes, no Telnet negotiation): `socket://usr-modem.local:2001` in `pio device monitor`, pyserial or the end-to-end tests' `--console-port`, or any raw TCP client. It shows the selected model and the modem's status (for example "US Robotics Sportster 14.4k" and "Idle") on two lines, then asks for the device password (no echo; three wrong ones close the connection, and after a wrong one every log-in is refused for a second). Then it shows the console's recent output (the last 16 KB, so the boot messages if they still fit) and works as the same console session as the cable: commands, the configuration screen and the hardware tests, with the same rules, including the device password lines. One logged-in client at a time: a new connection gets its own password prompt, and when it logs in the earlier client is told and closed, so a hung connection never keeps you out. If no prompt shows, press Enter. Not over the network: flashing after a full erase, on-board tests, crash output as it happens (`AT*RESETINFO` shows the record afterwards) and a modem that hasn't joined Wi-Fi.

## Standard commands

The menu's friendly names, input types, units, ranges and choices are defined in `lib/config/ui-bindings.json` and generated for C++ and the browser in `web/src/ui-commands.js`. Templates omit the leading `AT`; callers add it once when sending a complete command. `ui/README.md` documents composite forms, optional fields and validation. The metadata describes the command set below; `AT*HELP` continues to list the production registry.

These follow the US Robotics Sportster. "Profile" means the setting is part of the active profile: `AT&W` saves it, `ATZ` reloads it.

### Calls

| Command | What it does |
|---|---|
| `ATD<string>` | Dial. `ATDT` tone, `ATDP` pulse; plain `ATD` uses the default (`P`/`T`). See [Dialling](#dialling) |
| `ATDL` | Redial the last number (`AT&ZL?` shows it) |
| `ATDS<n>` | Dial stored number `n` (0-3, saved with `AT&Z<n>=`) |
| `ATA` | Answer a ringing incoming call on this port |
| `ATH` / `ATH0` | Hang up, or reject a ringing call. `ATH1` is accepted and does nothing |
| `ATO` / `ATO1` | Go back online after `+++` |
| `+++` | Escape to online-command mode: one second of silence (`S12`), three `+` (`S2`), one second of silence. The call stays up; `OK` follows |
| `ATZ` / `ATZ<n>` | Hang up and reload: `Z0` the power-on template, `Z1`/`Z2` stored template 0/1, `Z3`-`Z5` factory profile 0-2. The rest of the line is ignored |
| `AT&F` / `AT&F<n>` | Load factory profile 0 (no flow control), 1 (hardware flow control, default) or 2 (software flow control). Wi-Fi, passwords, model and phonebook are kept |

### Settings in the profile

Factory values are for `&F1`, the power-on default.

| Command | Values | Factory |
|---|---|---|
| `B` | Answer sequence: 0 ITU-T, 1 Bell (emulated) | 0 |
| `E` | Command echo: 0 off, 1 on. Passwords are always masked | 1 |
| `F` | Online local echo: 0 on, 1 off | 1 |
| `L` | Speaker level within the volume knob: 0/1 low, 2 medium, 3 high | 2 |
| `M` | Speaker: 0 off (calls connect at once), 1 on until CONNECT, 2 always (carrier tone stays on), 3 like 1 but no dial tone | 1 |
| `Q` | Results: 0 shown, 1 none, 2 none for answered calls | 0 |
| `V` | Results as 0 numbers, 1 words | 1 |
| `X` | Result set 0-4 (USR): `X0` basic, `X4` all including BUSY and NO DIAL TONE | 4 |
| `P` / `T` | Default dial method pulse / tone | T |
| `&A` | Extra CONNECT text: 0 none, 1 `/ARQ`, 2 modulation, 3 protocol | 0 |
| `&B` | RS232 speed: 0 follows the call speed, 1 stays at the speed of "AT", 2 mixed (follows the call speed, as 0). Ignored when `AT*BAUD` fixes the speed | 1 |
| `&C` | DCD (RS232 and USB modem port): 0 always on, 1 follows the call | 1 |
| `&D` | DTR: 0 ignored, 2 dropping DTR hangs up, 3 dropping DTR hangs up and runs `ATZ` | 2 |
| `&G` | Guard tone (stored for compatibility) | 0 |
| `&H` | Transmit flow control: 0 none, 1 CTS, 2 XON/XOFF, 3 both | 1 |
| `&I` | Receive software flow control: 0 off, 1 or 2 XON/XOFF (2 removes them), 5 compatibility | 0 |
| `&K` | Data compression (stored for compatibility; data is never changed) | 1 |
| `&L` | PPP address: 0 private behind NAT, 1 an address of the computer's own from the Wi-Fi network. See [PPP on your own network](#ppp-on-your-own-network). Also `S55` | 0 |
| `&M` | Error control: 0, 4 or 5 (stored for compatibility) | 4 |
| `&N` | Line speed: 0 highest (56000), 1-38 fixed (table below). Sets the reported CONNECT speed and, with `&B0`, the RS232 speed | 8 (14400) |
| `&P` | Pulse ratio: 0 US, 1 UK | 1 |
| `&R` | Receive hardware flow control: 1 ignore RTS, 2 obey RTS | 2 |
| `&S` | DSR: only 0. DSR is wired on permanently | 0 |
| `&T` | Remote digital loopback: 4 allow, 5 refuse (emulated) | 5 |
| `&U` | Lowest line speed, as an `&N` index: 0 none. A call slower than this gives NO CARRIER | 0 |
| `&Y` | Break handling (stored for compatibility) | 1 |

`&N` speeds: 1 300, 2 1200, 3 2400, 4 4800, 5 7200, 6 9600, 7 12000, 8 14400, 9 16800, 10 19200, 11 21600, 12 24000, 13 26400, 14 28800, 15 31200, 16 33600, 17 28000, 18 29333, 19 30666, 20 32000, 21 33333, 22 34666, 23 36000, 24 37333, 25 38666, 26 40000, 27 41333, 28 42666, 29 44000, 30 45333, 31 46666, 32 48000, 33 49333, 34 50666, 35 52000, 36 53333, 37 54666, 38 56000.

If no `&N` was typed since `&F`, CONNECT reports the speed of the selected model (`AT*MODEL`). A phonebook entry's own speed wins over both.

### S-registers

`ATS<r>?` reads a register, `ATS<r>=<n>` sets it (0-255), `ATS<r>.<bit>=<0|1>` sets one bit, and `ATS<r>` selects it for a following `?` or `=`. Registers 0-63 exist; those not listed are stored for compatibility only.

| Register | Meaning | Factory |
|---|---|---|
| S0 | Auto-answer after this many rings; 0 manual (`ATA`) only. A call nobody answers is dropped after 8 rings (about 24 s), so a value above 8 answers on ring 8 | 0 |
| S1 | Ring count of the current call (read only, never saved) | 0 |
| S2 | Escape character; above 127 disables `+++` | 43 (`+`) |
| S3 | Command terminator; 0-127, and never a printable character (32-126), so `ATS3=49` gives `ERROR` | 13 (CR) |
| S4 | Line feed character for results; 0-127 | 10 (LF) |
| S5 | Backspace character (DEL also works); 0-127 | 8 |
| S6 | Dial tone length, seconds | 2 |
| S7 | Time limit for an outgoing call (name lookup and connect), seconds | 60 |
| S8 | Comma pause (compatibility) | 2 |
| S10 | Carrier loss delay (compatibility; a dropped TCP link is seen at once) | 14 |
| S11 | DTMF tone length, milliseconds | 70 |
| S12 | `+++` guard time, fiftieths of a second | 50 |
| S22 / S23 | XON / XOFF character | 17 / 19 |
| S25 | DTR drop filter, hundredths of a second | 5 |
| S55 | PPP address, the same setting as `&L`; 0 or 1 | 0 |

### Stored numbers and templates

| Command | What it does |
|---|---|
| `AT&W` / `AT&W<n>` | Save the active profile, with the current RS232 speed, as template 0 or 1 |
| `ATY<n>` | Power-on profile: 0/1 template 0/1, 2-4 factory profile 0-2. Saved at once |
| `AT&Z<n>=<number>` | Store a number in slot 0-3 (up to 40 characters; `AT&Z<n>=L` stores the last number dialled) |
| `AT&Z<n>?` / `AT&ZL?` | Show slot `n` / the last number dialled |

### Information

| Command | What it shows |
|---|---|
| `ATI0` | Product code of the selected model |
| `ATI1` | ROM checksum (placeholder) |
| `ATI2` | RAM test (`OK`) |
| `ATI3` / `ATI9` | Model name |
| `ATI4` | Current settings and S-registers |
| `ATI5` | Stored templates and numbers |
| `ATI6` | Last call diagnostics |
| `ATI7` | Configuration (ROM and DSP details are marked as emulated) |
| `AT&V` | `ATI4` and `ATI5` together |
| `AT+FCLASS?` / `AT+FCLASS=0` | Data mode only; fax classes give ERROR |

### Result codes

`OK`, `CONNECT [speed]`, `RING`, `NO CARRIER`, `ERROR`, `NO DIAL TONE`, `BUSY`, `NO ANSWER`, with numeric forms under `ATV0`. For calls:

- `BUSY`: the remote host refused the connection.
- `NO ANSWER`: no connection within `S7` seconds. `S7` counts only the wait for the network connection; once it is open, the handshake sound is not cut short.
- `NO DIAL TONE`: no Wi-Fi, the host name could not be looked up, or the network gave no address for PPP with `&L1`.
- `NO CARRIER`: the call ended, a key was pressed while dialling, or a sound file is missing. It also follows when the other end vanishes without hanging up: the modem sends TCP keepalive probes (idle 60 s, then 6 probes 10 s apart), so a dead peer ends the call after about 2 minutes. This applies to outgoing and incoming calls.

### Incoming calls

A call on port 23 rings every 3 s (`RING` on every port, RI and the ring sound). Nobody answering is not the end of the line: after **8 rings** (about 24 s) the modem hangs up on the caller, frees the line and records it in the call log. The limit is fixed: it has no `AT*` command. `S0` above 8 counts as 8. `ATA` before the 8th ring answers as usual.

## Dialling

What follows `ATDT`/`ATDP`:

| Dial string | Meaning |
|---|---|
| `1` ... up to 11 digits | Phonebook entry with that number |
| `bbs.example.com` | Host name, port 23. Any string with `.` or `:`, or in quotes, is a host |
| `bbs.example.com:2323` / `"name:2323"` | Host and port |
| `bbs.example.com:22` | Port 22: basic SSH if the server greets as SSH, otherwise Telnet (see [SSH](#ssh-basic)) |
| `10.0.0.5:2323` | IP address and port |
| `170064142064` | 12 digits: zero-padded IP address, port 23 (170.64.142.64) |
| `0010020030047890` | 13-17 digits: zero-padded IP address then port (1.2.3.4:7890) |
| `123` | Configuration screen, after dial sounds |
| `666` or `5517546` | Internet by PPP |
| `667` or `5517545` | Internet by SLIP |

In numbers, spaces, `-`, brackets and the modifiers `, W @ ! ;` are ignored. Invalid strings give ERROR without any sound. `AT*DIALTEST <string>` shows how a string would be dialled.

With the speaker on (`M1` or `M2`) an outgoing call plays: dial tone (`S6`), the digits (DTMF or pulse), ringing (`AT*RINGDELAY`), the handshake for the line speed, a pause (`AT*CONNECTDELAY`), then `CONNECT`. Host names and phonebook speed dials are resolved during the dial tone; the digits of the final IPv4 address are played, without the port or phonebook slot, and that address is used for the connection. Numeric IP dial strings retain their entered digits. `ATM0` connects without sounds or pauses; `ATM3` skips the dial tone and digit lookup stage. Pressing a key before `CONNECT` cancels the call. Telnet entries negotiate binary mode, ANSI terminal type and the session window size (serial defaults to 80x24; browser reports live dimensions); RAW entries pass bytes unchanged. SSH entries use the basic SSH client below.

### SSH (basic)

**SSH support is basic and meant for novelty and hobby use, such as reaching BBSes that only offer SSH. It is not suitable for production or secure use: the server's host key is trusted without any check (so a man-in-the-middle cannot be detected), the cipher set is limited and not the most modern, and there is no public-key authentication.**

- A phonebook entry of type `SSH` is always dialled as SSH. A direct dial (`ATDT`, `AT*DIAL=`) to port 22 waits up to 3 s for the server to speak first: an SSH greeting makes it an SSH call, anything else (or silence) a Telnet call on the same connection. Phonebook entries keep their type whatever the port.
- The key exchange runs while the call is connecting; `CONNECT` follows it. If it fails, the modem shows the reason on its own line (for example `SSH: no common cipher`) and then `NO CARRIER`.
- After `CONNECT` the modem asks in the terminal, as PuTTY does: `login as: ` (typed name shown; Backspace edits) and then `<name>@<host>'s password: ` (nothing shown). Nothing is stored: the name and password are asked for on every call, and the password is wiped from memory once it has been sent. Only password login is supported. A wrong password shows `Access denied` and asks again; after three the modem hangs up. A server that does not accept password login is told so and the call ends.
- The session is one terminal: type `ansi`, the session's window size (updated when it changes), 8-bit clean. `+++` and `ATH` work as on any call. When the shell ends or the server disconnects, the modem gives `NO CARRIER`.
- Algorithms offered: key exchange `curve25519-sha256`, `ecdh-sha2-nistp256` (with strict key exchange); ciphers `aes128-gcm@openssh.com`, `aes256-gcm@openssh.com`, `aes128-ctr`, `aes256-ctr`; MACs `hmac-sha2-256-etm@openssh.com`, `hmac-sha2-256`; no compression. Any host key type is accepted, because the key is not checked. Servers that only offer older algorithms (Diffie-Hellman groups, SHA-1, CBC ciphers) or only ChaCha20 cannot be reached.

### PPP on your own network

`AT&L1D666` dials PPP and gives the computer an address of its own on the Wi-Fi network, instead of a private one behind the modem's NAT. Every port on the computer can then be reached from the network, with no port forwarding.

- The modem leases the address from the network's DHCP server, under a made-up MAC address and the name `usr-modem-ppp`. It answers ARP for the address while the call is up and releases it at the end. `AT*INTERNET?` shows the address and the MAC address; reserve the MAC address in the DHCP server to get the same address on every call. With a weak Wi-Fi signal the address can take several seconds to arrive.
- `&L` is a profile setting: it stays as set until `AT&L0`, `ATZ`, `AT&F` or a restart. `AT&L1&W` keeps it. It can also go in the computer's initialisation string, before a plain `ATD666`.
- If the network gives no address within 20 seconds of dialling, the call ends with `NO DIAL TONE`. If the address is lost later, the call ends with `NO CARRIER`. `AT*INTERNET?` then shows `no network address`.
- It is not a bridge: broadcasts and multicasts do not reach the computer, so network discovery does not find it. Connect to it by address.
- The network's access point must let one Wi-Fi client use two addresses. Client isolation, ARP inspection and some DHCP protection prevent that.
- The computer has no protection from the network while the call is up. Anything it serves can be reached.
- SLIP cannot tell the computer its address, so SLIP calls always use NAT.

## Project commands (`AT*`)

"Saved" means stored at once and kept after a restart, `ATZ` and `AT&F`; `AT*FACTORY` resets it. "This boot" means it lasts until the next restart.

### Modem and calls

| Command | What it does |
|---|---|
| `AT*MODEL[?]` / `=?` / `=<14400\|28800\|33600\|56000>` | Sportster model: changes `ATI` identity and the default CONNECT speed only. Saved; factory 14400 |
| `AT*THROTTLE[?]` / `=<ON\|OFF>` | Limit data in both directions to the line speed. Saved; factory OFF |
| `AT*RINGDELAY[?]` / `=?` / `=<0-60000>` | Ringing before an outgoing call connects, in ms (0 skips it). Saved; factory 1500 |
| `AT*CONNECTDELAY[?]` / `=?` / `=<0-60000>` | Pause after the handshake sound, before CONNECT, in ms. Saved; factory 250 |
| `AT*ANSWERPORT[?]` / `=?` / `=<RS232\|USB\|CONSOLE\|AUTO>` | Which port auto-answers (`S0`). AUTO uses the first port with DTR on, in the order RS232, USB, console (the console has no DTR, so it is the fallback). Not during a call. Saved; factory AUTO |
| `AT*BAUD[?]` / `=AUTO` / `=<rate>` | RS232 speed: AUTO detects it from each "AT"; or fixed at 300, 600, 1200, 2400, 4800, 9600, 19200, 38400, 57600 or 115200. Saved; factory AUTO (starting at 38400). Setting it from the console, USB or browser is refused (`ERROR`) while a call is up on the RS232 port; change it from the RS232 port, or hang up first |
| `AT*PHONEBOOK[?]` | List the phonebook (64 entries) |
| `AT*PHONEBOOK=<number>,<host>,<port>,<TELNET\|RAW\|SSH>[,<speed>]` | Add or replace an entry. Number 1-11 digits (leading zeros count, special numbers refused); host up to 63 characters; port 1-65535; type TELNET, RAW or SSH ([basic, hobby use only](#ssh-basic)); speed 0 or omitted = no override |
| `AT*PHONEDELETE=<number>` | Delete an entry |
| `AT*BOOKCLEAR` | Empty the phonebook (used by export restore). If the stored phonebook is damaged, `AT*PHONEBOOK=` and `AT*PHONEDELETE=` give `ERROR` and change nothing; this command is the way out |
| `AT*DIAL=<number\|host:port>` | Dial like `ATDT` on the requesting session, including the browser terminal |
| `AT*DIALTEST <string>` | Show how a dial string is understood, without dialling |
| `AT*TESTCALL[=<seconds>]` | Test call to a built-in echo, to try `+++`, `ATO`, `ATH`, DTR, DCD and flow control. With seconds (1-3600), the far end hangs up after that long |
| `AT*INTERNET[?]` | Internet (PPP/SLIP) state, addresses, DNS, counters and last end reason. With `&L1` also the computer's address on the network and the MAC address to use for a DHCP reservation |
| `AT*INTERNET=IP,<local>,<peer>` | Private address pair for PPP/SLIP (default 10.64.64.1 and 10.64.64.2). With `&L1` only the modem's is used. Saved |
| `AT*INTERNET=DNS,<AUTO\|ip>` | DNS given to the computer: AUTO uses the Wi-Fi DNS. Saved |
| `AT*INTERNET=HANGUP` | End an Internet call from the other local port |

### Wi-Fi and clock

| Command | What it does |
|---|---|
| `AT*WIFI[?]` | Wi-Fi state, network, signal, address. The password shows only as "set" or "not set" |
| `AT*WIFI=<ON\|OFF>` | Switch Wi-Fi on or off. Saved |
| `AT*WIFISCAN` | List networks in range. `ERROR` ("A call is in progress; hang up first") while a call is up on any port. With Wi-Fi off, the radio goes off again when the scan ends |
| `AT*WIFIJOIN=<n\|"name">` | Join network `n` from the scan, or by name. Asks for the password at a masked prompt (8-63 characters, UTF-8 allowed, or 64 hex digits); saved only once connected. `ERROR` while a call is up on any port |
| `AT*WIFIFORGET` | Forget the network and its password |
| `AT*WIFIIP=DHCP` / `=<ip>,<mask>,<gateway>[,<dns>]` | Automatic or static address. Saved. `ERROR` while a call is up on any port (the change would drop it) |
| `AT*HOSTNAME=<name>` | Network name, reached as `<name>.local`. Saved; factory `usr-modem` |
| `AT*TIME` | Date and time (from NTP) |
| `AT*TZ=<zone\|POSIX rule>` / `AT*TZ=?` | Time zone; `?` lists the named zones. Saved; factory Pacific/Auckland |
| `AT*NTP=<server>` | Time server (letters, digits, `-` and `.`; no empty labels such as `a..b`). Saved; factory `pool.ntp.org` |

### Device, web and updates

| Command | What it does |
|---|---|
| `AT*PASS` | New random device password, shown once on this local port or authenticated browser terminal |
| `AT*PASS=<text>` | Set the device password: 8-32 printable characters. Masked as you type |
| `AT*OTA[?]` | OTA policy and state |
| `AT*OTA=<ALWAYS\|DEMAND>` | OTA always listening, or only on demand. Saved; factory ALWAYS |
| `AT*OTA=<ON\|OFF>` | In DEMAND mode, open OTA for 10 minutes / close it |
| `AT*WEB[?]` / `=<ON\|OFF>` | Web interface on or off. Saved; factory ON |
| `AT*NETCONSOLE[?]` / `=<ON\|OFF>` | Network console (TCP port 2001) on or off. OFF closes a connected client. Saved; factory ON |
| `AT*FACTORY` | Erase everything (settings, Wi-Fi, phonebook, history, passwords) and restart. Asks Y/N, then Enter, within 30 seconds |
| `AT*RESTART` | Restart, after Y/N |
| `AT*VER` | Firmware version and commit |

The device password (user `admin`) protects the web interface, the network console and OTA uploads. Each successful login prints a `Login:` line on the console. Changing it ends every web login. A new one is made at first boot and printed on the USB console at each boot until it is first used or changed.

### Configuration screen and terminal

The menus, keys and dialogs of the configuration screen and the browser menu bar are described in [ui/README.md](../ui/README.md). The browser terminal (automatic access, reconnecting, the idle guard for browser calls, recent console history) is described in [the web protocol](../web/README.md). None of these adds an AT command.

| Command | What it does |
|---|---|
| `AT*CONFIG` | Open the wrapping letter menu now (`ATDT123` opens it after dial sounds). Letters open items, Enter confirms text/choices, X/Esc goes back, P/R pages, Q exits at the root. Entries show friendly names, units and available current values; explanatory help is reserved for browser tooltips. A screen with no key for 5 minutes closes itself ("Screen closed after 5 minutes idle."), drops unsaved edits and frees the line. A running test or command is not cut off; the 5 minutes start again when it ends |
| `AT*STYLE[?]` / `=<ANSI\|PLAIN\|CP437\|UTF8>` | `ANSI` or `PLAIN`: this port's configuration list in colour or plain text (never cursor positioning). `CP437` (default) or `UTF8`: the BBS character set, browser terminal only. This port, this boot |
| `AT*SIZE[?]` / `=<cols>,<rows>` | Transport dimensions for this port: serial 1-132 by 1-50; browser 80-65535 by 25-65535, also sent as Telnet NAWS. Independent of menu layout; this boot |
| `AT*STATUS` | Model, front panel, ports, call, Wi-Fi, the network console's client, and the least free stack so far of the main loop, the network (lwIP) task, the web server, the upload worker and the SSH key agreement, in bytes (-1: task not started) |
| `AT*SETTING[?]` / `=<modem command>` | Show the profiles, or change a setting through the normal checks (`AT*SETTING=S0=2`). Exactly one setting command is accepted (`E0`, `&N8`, `S7=45`, `S7.1=1`, `&Z2=host`); anything after it, such as `E0DT555`, gives `ERROR` |
| `AT*HELP` / `AT*?` | List project commands and hardware tests; in the browser, also explain that menus send these commands, prompts stay in the terminal, history is under Help > Diagnostics and Hang up appears during calls |
| `AT*REFERENCE` | All AT and AT* commands |
| `AT*ABOUT` | Version, copyright, the project URL, the US Robotics acknowledgement and the third-party projects with their URLs. Full credits and licences are in `CREDITS.md` |
| `AT*GITHUB` | Print the project repository URL; Help > GitHub opens it in a new browser tab |
| `AT*SOUNDS` | List generated tones and sound files |
| `AT*PLAY=<name\|speed>` | Play `DIAL`, `BUSY`, `RING`, `DTMF`, `PULSE`, `SWEEP`, a line speed (handshake) or a `/sounds/...` file. Any key stops it |

### Logs and diagnostics

| Command | What it does |
|---|---|
| `AT*LOG` | Show the last 8 KB of the debug log (events only, never typed text, passwords or call data) |
| `AT*LOG?` / `=<0\|1\|2>` | Log level: 0 off, 1 calls and changes, 2 also diagnostics. This boot |
| `AT*LOG=CLEAR` / `=<offset>,<count>` | Clear the log / read part of it (up to 8192 bytes) |
| `AT*CALLLOG` | The last 50 calls, kept across restarts |
| `AT*DNS=<host>` | Look up a name. Any key cancels |
| `AT*PING=<host>` | Ping a host (not during an Internet call). Any key cancels |
| `AT*RESETINFO` | Why the modem last restarted, and any crash summary. "task watchdog" means the main loop stopped for 15 s and the watchdog restarted the modem |
| `AT*EXPORT` | Print commands that restore this configuration, without passwords |

To restore an export, paste it in command mode with no call or menu open; join Wi-Fi and set the device password separately. Export uses these restore commands, which you don't normally type yourself: `AT*BOOKCLEAR`, `AT*PROFILE=<slot>,<baud>`, `AT*PROFILECTL=<slot>,<cr>,<lf>,<q>,<v>`, `AT*EXPLICIT=<0|1>` and `AT*RESTOREEND=<baud>,<q>,<v>,<cr>,<lf>`.

### Client Tests and file transfers

Run on the USB console, RS232 port or USB modem port, not in the browser. Each port keeps its own client settings (three: console, RS232 and USB).

| Command | What it does |
|---|---|
| `AT*TEST ANSI` / `PC` / `PLAIN` / `LATIN1` | Character and colour test screens |
| `AT*TEST SIZE` | Measure the screen size |
| `AT*TEST KEYS` / `ID` / `ECHO` | Show key codes / ask the terminal's identity / echo test (Ctrl-] ends) |
| `AT*TEST BELL` / `FORMAT` | Bell / show the serial format |
| `AT*TEST TX=<s>` / `RX=<s>` | Throughput test, 1-30 seconds |
| `AT*TEST CABLE` | Check RS232 handshake lines (RS232 only; restores after six seconds) |
| `AT*TEST SUMMARY` | Results so far |
| `AT*TEST SET=<ANSI\|CP437\|PLAIN\|LATIN1>,<cols>,<rows>,<8\|127>` | Stage client settings: charset, size, Backspace code |
| `AT*TEST APPLY` / `RESET` | Save the staged settings for this port / back to defaults (asks Y/N) |
| `AT*SX=<source>[,SUM\|CRC\|1K[,bytes]]` | Send by XMODEM |
| `AT*SY=<source\|ALL>[,bytes]` | Send by YMODEM (ALL = log and all handshake sounds) |
| `AT*SZ=<source\|ALL>[,bytes]` | Send by ZMODEM |
| `AT*RX[=SUM\|CRC\|1K]` / `AT*RY` / `AT*RZ` | Receive by XMODEM / YMODEM / ZMODEM, check and discard |

Sources: `TEST` (generated, 1 byte to 16 MB), `LOG`, `HS1200.WAV`, `HS2400.WAV`, `HS9600.WAV`, `HS14400.WAV`, `HS28800.WAV`, `HS33600.WAV`, `HS56000.WAV`. Received files are never stored. Cancel a transfer with the protocol's own cancel (Ctrl-X several times).

### Hardware tests (`AT*HW...`)

On the USB console, the USB modem port and in the browser all tests run. On the RS232 port the line, loopback and bridge tests are not available. Remote callers can't run any. Audio tests need the modem idle.

| Command | What it does |
|---|---|
| `AT*HW?` | List the hardware tests |
| `AT*HWTEST` | Guided test of LEDs, speaker, full volume, pot, RS232 lines and loopback |
| `AT*HWPINS` | GPIO pin map |
| `AT*HWINFO` | Chip, memory, firmware, reset reason, LittleFS |
| `AT*HWFILES` | Files in LittleFS |
| `AT*HWLED=<AA\|CD\|RD\|SD\|TR\|CS\|ARQ\|ALL\|OFF\|CHASE\|WALK>` | Light LEDs; `AT*HWLED=AUTO` gives them back to the modem. `FAX` is accepted for `ARQ` (the front-panel label reads ARQ/FAX) |
| `AT*HWAMP=<AUTO\|ON\|OFF>` | Amplifier shutdown pin (AUTO: on only while playing) |
| `AT*HWVOL=<0-100\|POT>` | Test volume, % of full volume (default 75) |
| `AT*HWTONE=<Hz>[,<ms>]` / `DIAL` / `BUSY` / `RING` / `SWEEP` | Play a tone |
| `AT*HWDTMF=<digits>` / `AT*HWPULSE=<digits>` | Play DTMF / UK pulse clicks |
| `AT*HWPOT[=TONE]` | Live pot reading (TONE: a 1 kHz tone follows the knob) |
| `AT*HWLINES` | Live DTR/RTS; toggle DCD/RI/CTS |
| `AT*HWSIG=<DCD\|RI\|CTS>,<ON\|OFF>` / `AT*HWSIG=AUTO` | Set one RS232 output / give them back |
| `AT*HWLOOP[=<baud>\|ALL]` | Loopback test; needs a plug joining RXD-TXD, CTS-RTS, DCD-DTR (DB25 3-2, 5-4, 8-20) |
| `AT*HWBRIDGE[=<baud>]` | Pass bytes between the console and RS232 (default 38400; Ctrl-X ends) |

**Hardware tests cannot freeze the modem:**

- A test that waits for a key (`AT*HWLED` patterns, `AT*HWTONE`, `AT*HWDTMF`, `AT*HWPULSE`, `AT*HWPOT`, `AT*HWLINES`, `AT*HWBRIDGE`, the `AT*HWTEST` prompts) stops by itself after **5 minutes with no key**, printing `Stopped: no key for 5 minutes`.
- It also stops when its terminal goes away: DTR drops on the RS232 or USB port, or the browser closes or leaves. The console UART has no DTR, so only the time-out applies there.
- During a call on another port, `AT*HWLED=CHASE`, `=WALK` and `AT*HWLED` with no argument are refused (`ERROR`, "LED patterns are not available during a call."). Lighting one LED, `ALL`, `OFF`, `NONE` and `AUTO` still work. Tones, volume and the other audio tests are refused during a call.
- When the browser leaves, it gives back only the LEDs, amp mode and RS232 outputs it set itself. Holds made from the console, USB or RS232 stay until `AUTO`.

There is no volume cap: full volume is full scale, which the 2 W speaker can take. The tests play at full scale. Call sounds (dial, ring, busy, carrier, DTMF) are 10.5 dB below it, so they are as loud as the handshake recordings.
