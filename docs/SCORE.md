# The lhwmon score

One number for how fast a computer is, and three behind it, to compare it with
another or with itself after a change.

**It is experimental.** Until many people use it, its rules may still get
better. Every change of them has a number of its own, and this is **scale 0.1**:
points of two scales are never compared, and lhwmon does not mix them. When the
rules have proved themselves they are frozen as scale 1.

lhwmon sends nothing anywhere. A score can be saved as a [file](#the-file), to be
kept or taken by hand to where scores are compared.

## What the points say

- **1000 points** is a fixed amount of work in a fixed time, written in the
  [table](#the-table-of-1000-points): what the reference computer does, a
  Ryzen 5 5600X.
- **Twice the points, twice as fast.** There is no maximum.
- Two scores less than 1 % apart are equal: a run does not repeat better.

## What is measured

Nine jobs, each on **one core** and then on **all cores** together:

| Job | What it does | Measures |
|---|---|---|
| Compiling | reads 64 KiB of source, finds its names, builds and simplifies the tree of every expression, writes instructions | `compile` |
| Compression | packs 256 KiB of text, and unpacks it (LZ77) | `pack`, `unpack` |
| Scripts | runs a program of a dynamic language, where every value is an object that is counted, as in Python, with few objects around it (512 KiB) and with many (2 MiB) | `script.small`, `script.large` |
| Database | puts 32,768 rows in a B+ tree, looks each of them up, adds them up by group | `database` |
| Encryption | AES-256 in counter mode, and SHA3-256 | `aes`, `sha3` |
| Text | finds and counts the words of 256 KiB of text | `words` |
| Images | softens a picture of 256 × 256 points | `soften` |
| Paths | finds the cheapest way across a map of 512 × 512 squares | `path` |
| Calculation | multiply-add on 48 numbers at once, as many as the registers hold; and a scene of balls and mirrors drawn point by point, one number after the other | `wide`, `trace` |

And the **memory**, in two halves:

| Half | What it does | Measures |
|---|---|---|
| Bandwidth | reads, writes and copies 512 MiB, all cores together | `memory.read`, `memory.write`, `memory.copy` |
| Access | random steps, each known only after the one before, in 16 KiB, 64 KiB, 256 KiB, 1 MiB, 4 MiB, 16 MiB, 64 MiB and 256 MiB | `access.16K` to `access.256M` |

The sizes are the same for everybody. Sizes that follow the caches of the
processor would take points away from whoever has larger ones.

## From a measure to points

1. **A measure:** `1000 × value ÷ value in the table`; for a time in
   nanoseconds, where less is better, `1000 × value in the table ÷ value`.
   With 547 MB/s in the table, 820 MB/s are 1500 points.
2. **A job of two measures:** their geometric mean.
3. **One core** and **All cores:** the geometric mean of the nine jobs.
4. **Memory:** the geometric mean of its two halves, each the geometric mean of
   its measures.
5. **The score:** the geometric mean of One core, All cores and Memory. With
   1200, 1500 and 900 it is 1174.

Every weight is the same, so there is none to argue about. The geometric mean is
the one average of ratios that gives the same comparison whatever computer is
taken as the reference. Values are kept with four digits; points are rounded only
when they are shown.

## How a run is made

- It takes a little more than a minute: 24 rounds, and in each of them every
  measure once, for 0.08 seconds (0.04 for the access). Before its clock starts a
  measure is gone through once, so that the caches hold what it needs.
- **The best round counts.** Whatever disturbs a run can only slow it down.
- One core: the rounds take turns on four cores, the ones the firmware ranks
  highest or, where it says nothing, with the highest clock. All cores: a thread
  on each logical processor, which stays there; their speeds are added up.
- **Every answer is checked** against the one in these rules, which is the same to
  the last bit on x86-64 and on ARM. After a wrong one there is no score: the
  computer is not stable.
- The memory is asked for in large pages (2 MiB), after making room for them: on a
  computer that has been on for days the free memory is in small pieces.
- The work is **frozen machine code**, carried by lhwmon in three variants: x86-64
  with AVX2, x86-64 without it, ARM (AArch64). It calls no library. The same
  source compiled by seven distributions gave results up to 12 % apart on one
  processor; frozen, about 1 %. Its source and how it was made are in
  [src/core/score](../src/core/score/jobs.cpp), and the tests fail if a byte of it
  changes. Processors without instructions for AES do the same work without them.

## When a score is not official

- Other programs used more than 5 % of the processor, or the system gave lhwmon
  less than 90 % of it, the time taken by the host of a virtual machine included.
- Not every logical processor could be used.
- The system gave no large pages.
- It is a virtual machine, or a laptop on its battery.
- The clock of the kernel, that of the library and the counter of the processor do
  not agree.
- It has no [seal](#the-seal), or a broken one.

lhwmon shows the points all the same, says why, and writes it in the file. What
takes no points away is only told: rounds slowed by heat or by a power limit, the
power saving that is set.

## The file

About 8 KB of JSON that anybody can read, made when it is asked for, and shown
before it is saved. **It never holds** a name, a serial number, an address, or
more of the date than the month; of the kernel's version only the numbers.

| Member | What it is |
|---|---|
| `format`, `scale` | `"lhwmon-score"`, `"0.1"` |
| `month` | `"2026-12"` |
| `points` | total, one core, all cores, memory: for people. Whoever reads the file works them out again from the rounds. |
| `computer` | `processor`, `sockets`, `cores`, `threads`, `memory`, `model` |
| `software` | `lhwmon` (its version), `package`, `code` (the variant), `system`, `kernel` |
| `conditions` | `others` and `granted` (%), `used` and `present` logical processors, `large_pages`, `virtual_machine`, `battery`, `clocks_agree`, `counter_mhz`, and the power saving: `governor`, `preference`, `profile` |
| `rounds` | for each measure (`one.pack`, `all.pack`, `memory.read`, `access.64K`, ...) its value in every round, 24 numbers in the unit of the table; and `clock`, millions of cycles a second of the core at work, worth no points |
| `seal` | see below |

## The seal

lhwmon is open source and never sends anything: no protection of a file made on
somebody else's computer is absolute. There are four, one behind the other.

1. **The seal.** Official builds sign the file (Ed25519). Each build has a key of
   its own, made for it and kept nowhere else, and a certificate: the project's
   signature that says which version and package that key belongs to. Whoever
   changes a figure, the name of the processor or a condition breaks the seal; a
   key taken out of a program is worth that one build, and can be refused.
2. **The guards.** Time is asked to the kernel without going through any library,
   and must agree with the counter of the processor. A virtual machine that hides
   gives itself away by how long its processor takes to say who it is: 2,960
   cycles against 111.
3. **What does not add up.** All the cores cannot be faster than so many times
   one, and real rounds differ. A site can tell much more: how the results stand to
   one another depends on how the processor is made and not on its clock. Honest
   runs were within 2 % of that fingerprint, other processors at least 6 % away;
   and `counter_mhz` is the nominal clock of the model.
4. **The middle value.** A processor should be listed with the median of at least
   five computers, and be provisional until then. A forged file that gets past the
   rest does not move it.

To check a seal: the signature is of the text of the file up to and including the
line break before `"seal"`, with `key`; `certificate` is the project's signature,
with the key in `packaging/score/authority.pub`, of these four lines:

    lhwmon score key
    <software.lhwmon>
    <software.package>
    <seal.key>

`key`, `certificate` and `signature` are in base64, and after the seal comes nothing
but the closing brace.

## What it was tried on

Before the scale was drawn, on GitHub's computers: three AMD, two Intel and two ARM
processors, in 28 runs.

- The answers were the same on all of them.
- Ten runs of the reference computer, with the usual programs open (they took 3 %
  of the processor), were within 0.7 % of one another; one core and all cores
  within 0.5 %, the memory within 1.6 %. With other programs at 9 % the score was
  0.6 % lower, at 38 % it was 9 % lower.
- The points of one core were compared with 13 real programs (a compiler, four
  compressors, three interpreters, a database, sorting, searching, two kinds of
  encryption). On the four processors of the second trial they agree within 10 %:
  a little low on Intel (−9 %), a little high on the newest AMD (+8 %), and −2 % on
  ARM. The scene of `trace` came after, to weigh less on the width of the
  vectors: it has run on one processor so far.

## The table of 1000 points

The middle one of ten runs of the reference computer on 28 December 2026, with
three digits: a Ryzen 5 5600X that reaches 4.73 GHz, four modules of DDR4-3600,
Linux 7.3.

| Measure | One core | All cores | Unit |
|---|---:|---:|---|
| `compile` | 187 | 1460 | MB/s |
| `pack` | 547 | 5310 | MB/s |
| `unpack` | 3450 | 26400 | MB/s |
| `script.small` | 1070 | 7420 | run/s |
| `script.large` | 971 | 6310 | run/s |
| `database` | 7390 | 55100 | krow/s |
| `aes` | 9960 | 58900 | MB/s |
| `sha3` | 581 | 3350 | MB/s |
| `words` | 450 | 3400 | MB/s |
| `soften` | 4650 | 30700 | Mpoint/s |
| `path` | 172 | 1550 | search/s |
| `wide` | 75.5 | 435 | GFLOPS |
| `trace` | 1690 | 12600 | picture/s |

| Measure | Value | Unit |
|---|---:|---|
| `memory.read` | 42.1 | GB/s |
| `memory.write` | 19.6 | GB/s |
| `memory.copy` | 13 | GB/s |
| `access.16K` | 0.845 | ns |
| `access.64K` | 2.54 | ns |
| `access.256K` | 2.54 | ns |
| `access.1M` | 7.8 | ns |
| `access.4M` | 9.53 | ns |
| `access.16M` | 9.91 | ns |
| `access.64M` | 58.6 | ns |
| `access.256M` | 72.8 | ns |

## What the score does not say

It says nothing of graphics cards or drives, which need scales of their own, nor
of how long a computer keeps its speed under a load of many minutes.

## Before scale 1

- [ ] Many people use it, on laptops, processors with two kinds of cores, and
      large ones.
- [ ] `trace` compared with real programs on other processors.
- [ ] A place where files are compared, with a fingerprint for each processor.
