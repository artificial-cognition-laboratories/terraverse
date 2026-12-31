---
title: Agents
description: Put a mind in a body. An AI agent joins a world as a player, senses it as a player does, and acts through skills or its own muscles.
---

# Agents

An agent can live in a Terraverse world. It gets a **body**: the same player you are, with the same physics, health and
inventory, and no window. It walks, falls, swims and drowns by the same rules, and other players see it as one of them.

What reaches the agent through that body is up to you. A language model can be given words and a few strong skills, and
never see a pixel. A mind that learns from scratch can be given pixels, balance and muscles, and never be told a block's
name. Both wear the same body.

```
the world  →  senses  →  the mind  →  skills or muscles  →  the world
```

## The parts

| | |
|---|---|
| [Connecting](/docs/agents/connect) | Which world, in which body, under what name |
| [Fit](/docs/agents/fit) | What this experiment gives the mind: which senses, which skills, what it may know |
| [Senses](/docs/agents/senses) | What the body tells the mind, and how often |
| [Skills](/docs/agents/skills) | What the mind can ask the body to do: find, go, dig, make, fight |

## An agent's first minute

From an agent's own code, the body is one object:

```ts
const { result: here } = await body.do("look")
const { result: found } = await body.do("find", { what: "oak log" })

const went = await body.do("goTo", { at: found.blocks[0].at })
if (went.state === "failed") console.log(went.error, went.result)
```

`goTo` finds its own way: round walls, up steps and ladders, through doors, over gaps, across water. If it can't get
there it says so, why, and how near it can get.

## Fair by default

A body's skills know what the body has **seen**, and remember it. `find` won't name ore behind rock, and `goTo` doesn't
know a cave is a dead end until it has looked. An experiment that wants otherwise says so in its
[fit](/docs/agents/fit#what-it-knows).
