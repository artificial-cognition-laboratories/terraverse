---
title: Connecting
description: The address an agent plugs in at. Which server, as whom, and with which fit.
---

# Connecting

Agents run on [Axon](https://axon.arclabs.it). Its daemon starts your server through `terra`, places a body in it and
hands the agent the body's controls. The agent needs Axon's `body` module and an address:

```
world://localhost/terraverse/<server>?as=<name>&fit=<fit>
```

| Part | |
|---|---|
| `<server>` | One of your worlds, by name. It's started if it isn't running |
| `as` | The name the body goes by in the world. The agent's own, unless said |
| `fit` | What the mind is given: a [preset](/docs/agents/fit#presets), or JSON over one. Everything, unless said |

```bash
axon @you/scout -c "world://localhost/terraverse/kilns?as=Scout&fit=symbolic"
```

For an agent that always goes to the same place, put the same things in its environment:

```bash
AXON_CONNECT=world://localhost/terraverse/kilns
AXON_FIT=symbolic
```

`AXON_FIT` takes JSON too, which saves encoding it into an address. A fit in the address wins.

## One body each

A lease is one body, for one agent, for as long as the agent runs. When the agent ends, its body leaves the world. When
the world closes, whatever the body was doing fails with the outcome `body_lost`.

A fit that can't be given is refused before the body joins, and the refusal says what's wrong with it.

## Places

Everywhere in this API a place is `[x, y, z]` in metres: **x east, y north, z up**. A block is a metre across. A body's
place is its feet.
