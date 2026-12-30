# Design and rationale

## Goal and threat model

The adversary sees the timing of key events on the computer, for example a web
page listening for `keydown` and `keyup`, and compares it with samples of your
typing. Two features matter most:

- **Dwell time:** from pressing a key to releasing it.
- **Interval:** from one key press to the next. It depends on the key pair and
  is highly personal.

Randomising only the dwell time is therefore not enough.

Out of scope: writing style, typos, mouse movement, and an adversary who
controls the computer and simply reads the text.

## Hardware choices

**Why a separate device?** It works with any operating system, including
machines where you cannot install software. On Linux,
[kloak](https://github.com/Whonix/kloak) does a similar job in software, with no
hardware to buy. Try it first if it fits your needs.

**Why RP2040?** The device must be a USB host towards the keyboard and a USB
device towards the computer at the same time. The RP2040 has one native USB
controller, used for the computer, and its programmable I/O (PIO) can act as a
second port for the keyboard.

**Why not ESP32?** The original ESP32, C3 and C6 have no USB OTG. The S3 has one
OTG controller, so it needs an extra host chip. The P4 has two, but is more
than this job needs. The RP2040 itself also has no radio, which is a good
property for something that sees every keystroke.

**Why the Feather?** It has the USB-A socket and switchable 5 V already fitted.

## Timing

### 1. A clock that ignores you

A random clock ticks every 40-100 ms, whether or not you type. At most one
ordinary key press leaves per tick. Adding random delay to each key instead
would keep your rhythm underneath the noise, where averaging recovers it.

### 2. Synthetic dwell time

The real dwell time is discarded and replaced by a random 50-110 ms. To make
that possible, each press waits at least 120 ms, by which time the real release
has usually arrived. If the key is still down, it is treated as held, so
auto-repeat and held arrow keys work. The maximum stays well below the usual
auto-repeat delay, so a tap never repeats by accident.

### 3. Batches

The first two steps hide dwell time but not intervals. Delaying every key by a
similar amount leaves the average interval unchanged. This is a limit of
short-delay schemes in general, not something a better random distribution fixes.

Batch mode waits until you pause for 250 ms, or for at most 1.5 s, and then
replays everything with fresh timing. Within a batch, the intervals come from
the clock alone. Pauses between batches still leak.

Batch mode is the default because fast mode does not meet the goal above. A
privacy device should not quietly fail to protect.

### Order comes first

- Key presses never change order.
- Modifiers stay on the correct side of each key, so Shift and Ctrl combinations
  mean the same thing. They follow the same clock, since Shift timing is also
  personal.
- If the queue fills up, new ordinary presses are dropped before modifier
  releases. A lost letter is annoying; a stuck Ctrl is dangerous.

## Measurements

`./test/run.sh` simulates a typist with a characteristic time for each key and
key pair, then compares the input with the output. **r** is the correlation
between the two, averaged per key pair. 0 means hidden and 1 means fully visible.

After 5,000 keystrokes, as r / average latency:

| Typing speed | Fast | Batch, default | Batch, 600 ms idle / 4 s max |
|---|---|---|---|
| 90 ms per key | 0.79 / 0.17 s | 0.13 / 1.4 s | 0.09 / 3.6 s |
| 130 ms per key | 0.92 / 0.16 s | 0.18 / 1.2 s | 0.09 / 3.1 s |
| 200 ms per key | 0.97 / 0.16 s | 0.64 / 1.0 s | 0.12 / 2.8 s |
| 300 ms per key | 0.99 / 0.16 s | 0.84 / 0.5 s | 0.23 / 2.6 s |

- The idle limit must be well above your own interval. Otherwise batches end
  between ordinary keys and expose them.
- More text reveals more. At 130 ms per key, default batch mode rises to about
  0.6 after 50,000 keystrokes.
- Correlation for individual dwell times is close to 0 in both modes.

The typist is a simple statistical model, not recorded human data, and r is not
the success rate of a real identification system. Use these numbers to compare
settings, not as a guarantee.

The same test also fuzzes the logic: random typing must produce the same presses,
in the same order, with the same modifiers, and leave no key stuck.

## Implementation choices

- **The timing core is plain C** with no hardware dependencies
  (`src/sched.c`), so it can be tested on a computer.
- **One core per USB side.** PIO USB is timing-critical, so core 1 only runs the
  keyboard side. Core 0 runs the computer side and the scheduler.
- **Boot protocol only.** It has a fixed report format, so no report parser is
  needed. The cost is a limit of 6 ordinary keys and no media keys.
- **No USB serial number.** One would identify the device itself.
- **USB ID `CAFE:4B4A`** is an unofficial test ID. It is fine for personal use,
  but not for selling devices.
- **Randomness** comes from the Pico SDK's `pico_rand`, which is seeded from
  hardware but is not a cryptographic generator.
- **Nothing is stored.** Keystrokes exist only in RAM. Protection always starts
  enabled, so a power cut cannot leave it off.
- **Dependencies and GitHub Actions are pinned** to fixed versions.
