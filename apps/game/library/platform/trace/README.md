# trace

The always-on recorder behind the debugger's Perf, Network and Memory tabs. Every thread records what it
spends its time on, the client records every message, and owners say how much memory they hold, all the
time, cheaply, so the last twenty seconds are there to look at after a spike, and the whole session's
report is on disk after a run (or a crash).

## The door: `trace.h`

| Part | What | Who writes | Who reads |
|---|---|---|---|
| zones | Named spans of time, nested, on any thread: `TF_ZONE("far.update")` | Any thread | The Perf tab (`between`) |
| counters | A value reported during a frame, folded per frame (`Fold`) | Any thread | Each frame |
| frames | The main thread's frame boundary (`frame()`), and what each frame held | The main thread | The Perf tab (`framesSince`) |
| marks | Named spans kept for good: a start-up's waterfall (`Marking`, `Stages`) | Any thread | The debugger's timelines |
| owned | Who holds how much memory, by `"System: what"` | Any owner | The Memory tab |
| net | Every message the client sent and received, and the join's milestones | The client's connection | The Network tab |
| report | The session's performance as Markdown: `last.md` each minute and at the end | The main thread | A person or an agent, after a run |

## Why it's a process-wide recorder

The standard says mutable state belongs to a noun that's passed down. trace is the one deliberate
exception, as logging is: what it records is written from everywhere (deep in the mesher, in a mod's
call, on a worker), it never changes what the code does, and handing a recorder through every `Opts` in
the engine would cost more than it buys. So its state lives behind its own functions, each part's in a
function-local static (`detail.h`, and each part's `.cpp`), and nothing else in the game may do this.

`TF_ZONE` is a macro for the same kind of reason: only a macro can give each use its own static name id
(by `__LINE__`), interned once, so a zone never hashes a string on the hot path.

## Threads

- A thread's zones go into its own ring, written with no lock (a worker preempted holding one held the
  main thread's frame up; sprint 136). Readers copy a span and check it wasn't overwritten as they read.
- A thread's ring is made on its first zone and kept after it ends until no kept frame could show it.
- Its state is made on first use and never destroyed (`detail::forever`): anything may record while the
  process shuts down (terragen's cached worlds report their memory as they go), so it must outlive every
  other static. A function-local static wouldn't: it's destroyed in the reverse order of first use.
- Everything else (names, counters, frames, marks, owners, messages) is one mutex each, held only inside
  the part's own functions, never across a call out. `frame()` never waits for the counters' lock: if a
  worker holds it, that frame's counters go into the next.
- `frame()` and `report::tick`/`finish` are the main thread's only.

## Failures

`report::write`, `tick` and `finish` return `err::Result<void>`: a report that couldn't be written is
`TERRA-TRACE-001` (`errors.json`), degraded, and the caller logs it. Nothing else here can fail.

## Owed

- `report` reads the whole session's frames; past an hour of play its memory grows (frame times kept,
  ~4 bytes a frame). Fine for now.
