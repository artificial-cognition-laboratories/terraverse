# error

The game's structured errors. Every failure the game can name is an entry in a catalogue, and a call site
can only fail with an entry: no string codes, no ad-hoc exception types.

- **Catalogues.** One `errors.json` per owning area (`library/universe/worlds/gen/terra/terragen/src/spec/errors.json`,
  `src/client/app/shell/errors.json`, …), each entry keyed by a SNAKE_CASE key: a stable `code`
  (`TERRA-<AREA>-<NNN>`, never reused or renumbered), a `title` (the headline a person reads), a
  `description` (a sentence or two for someone who's never read the code), a `source` (`player`, `world`,
  `mod`, `engine`, `network`, `file`), a `severity` (`fatal`, `recovered`, `degraded`) and `expected: true`
  when the person caused it and can fix it. `"namespace"` names the C++ namespace its constants go in.
- **`bun gen:errors`** (apps/game, `scripts/gen/errors.ts`) writes each catalogue's `errors.gen.h` beside it
  (`terragen::errors::BadVersion`, an `err::Entry`) and the same catalogue as TypeScript in the interface's
  `src/errors/` (with `index.ts`: every entry by code), which the UI reads and terra imports by path. It
  refuses an unknown field, a malformed code, and a code or area used twice. `bun check` fails if any output
  is stale.
- **This library** (`error.h`, the door): `err::fail(entry, {.detail, .context, .cause})` throws,
  `err::make` returns the `err::Error`, `err::wrap(std::current_exception())` turns whatever was caught into
  one (a coded one unchanged; anything else UNKNOWN, `TERRA-ERROR-001`, its `what()` the detail), and
  `err::Result<T>` (`tl::expected<T, err::Error>`, C++23's `std::expected` by rename) carries one as a value.
  An `Error` knows where it was made (`std::source_location`) and, unless expected, its backtrace (where the
  platform has `backtrace()`). `render()` is for the log (expected: the headline alone), `json()` for the
  bridge, the wire and the sidecar, `headline()` for a player.

**No sink, no global.** Making an error has no side effect. It's a value, reported by the catch that owns
the place a person sees it (the log, the page, chat). That differs from ArcLabs' `err`, which emits as it's
made: C++ has no AsyncLocalStorage, and the standards forbid mutable globals. A worker thread returns a
`Result` rather than throwing across the thread.

**Not for hot loops.** An outcome expected per block or per tick (a placement that doesn't fit, a step that
finds nothing) stays an enum or an optional; an `Error` is for what reaches a person. Where each kind of
failure goes is AGENTS.md's "Errors, by where they happen".

**Adding one:** add the entry to its area's `errors.json` (the next number of that area; a new area gets a
new `errors.json` and a new AREA), run `bun gen:errors`, include the generated header, and
`err::fail(area::errors::Name, { .detail = what })`. The page shows it by its code (bridge `BridgeError`:
the catalogue's title and the detail).
