# ci: furniture and stations depend on materials by `file:`, which publish refuses

Raised by the CI control, 2026-12-26. Owner: whoever owns the official mods (registry/mods), with the developer's call.

**What's red.** push.yml's `fast` job, step "Check the official mods"
(`bun apps/game/scripts/release/publish-mods.ts --dry-run --warn-unbumped`), and a tag's `mods` job:

    FAIL  @terraverse/furniture@0.1.0: refused ... PUBLISH_INVALID
    every dependency is pinned to an exact version ... Not: @terraverse/materials: file:../materials
    FAIL  @terraverse/stations@0.1.0: (the same)

Sprint 201 (125811bf2) gave both mods `"@terraverse/materials": "file:../materials"`. terra publish
(`apps/cli/src/terra/registry/registry.ts`, the `loose` check) only takes exact versions, so no
release can publish them, and every master push is red until it's settled.

Reproduce: `bun apps/game/scripts/release/publish-mods.ts --dry-run --warn-unbumped` (~30 s, from the root).

**Why it isn't CI's to just fix.** The obvious pin (`"@terraverse/materials": "0.1.4"`) needs:
1. materials bumped (it's changed since 0.1.3 anyway: publish-mods warns) and published *before*
   furniture and stations: publish-mods goes alphabetically, so furniture would come first;
2. local installs to keep using the checkout's materials, not the registry's: apps/game/server's
   package.json (and terra's scratch servers, which already add `overrides` for `file:` deps) would
   need an override naming `file:` for it, or the repo's mods resolve from the registry in dev.

So it's a decision about how official mods depend on one another (pins plus overrides, or a
publish step that rewrites `file:` to the version it's publishing, as workspaces do), not a
one-line fix.

**Also unbumped** (warnings on push, failures on a tag; CI run 52008320058): arms 0.1.2, fauna 0.1.1, flora 0.1.0, magic 0.1.1, materials 0.1.3, props 0.1.0,
tools 0.2.2, vehicles 0.2.2 (their `baked/` changed: sprint 198/201's art). The release control bumps those.

**Settled by the release control, 2026-12-27 (d4fa2fda2).** Pins plus overrides: furniture and stations pin
`@terraverse/materials` at `0.2.0` and override it to `file:../materials` in their own package.json; terra's
scratch server (publish, dev) carries a mod's overrides; publish-mods orders each mod after the official mods it
pins. The unbumped mods were bumped (materials and magic to 0.2.0: new blocks and items). A sibling's bump now
means its dependants' pins move with it.
