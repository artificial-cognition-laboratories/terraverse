---
title: terra view
description: Lay every scene the project's mods declare without the game, check it, and draw it.
---

# `terra view`

Every [scene](/docs/mods/api/game/scenes) the nearest project's mods declare, laid without the game, checked,
and drawn into `.terra/view/<scene>/`: `plan.png` from the sky, `floor-N.png` cut over each floor (its rooms,
stairs and openings), and `sw.png` and `ne.png` in isometric. The mods are loaded as `terra prepare` loads them.

```bash
terra view                    # every scene
terra view --match town       # only those whose name has "town"
terra view --json             # each scene's problems and pictures, as JSON
```

It prints each scene's check and fails (exit 1) when any scene has a problem, after drawing it, so a broken
scene can still be looked at.
