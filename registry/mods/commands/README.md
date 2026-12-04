# @terraverse/commands

The base commands every Terraverse server has, as a TypeScript mod:

| Command | Who | Does |
|---|---|---|
| `/msg <player> <text>` | everyone | says something to one player |
| `/players` | everyone | lists who's here |
| `/kick <player> [reason]` | `commands:kick` | disconnects them, saying why |
| `/announce <text>` | `commands:announce` | a line to everyone, from the server |
| `/tp <x> [<y>] <z>` · `/tp <player>` · `/tp spawn` | `commands:tp` | puts you there: `~` is where you are, and without a y, on the ground. A player's name first moves them instead |

Until roles are granted permissions, admins (the engine's `server` privilege) hold every one.
