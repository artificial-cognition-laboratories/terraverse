# Sprint 204: tools

The second of the gear arc (`arc-gear.md`). 203 made a form in a material worth something; this makes the set: eleven
work forms in every material that takes them, digging by the rock's strength, tools that wear and break, and a job for
each form.

**The test.** A stone pick bites chalk quickly and granite slowly, and is soon worn out by it. Bronze goes through both.
Shear a sheep and it's still alive. Walk a scythe through ripe wheat.

## Decisions

- **Rock is graded by its crushing strength** (MPa, `strength` in `blends.json`), each rock's own as an alloy's is: chalk
  10, limestone 85, granite 180. Not by Mohs averaged over its minerals: that has limestone as hard as granite, and
  sandstone harder than either. Four grades: soft, firm, hard, and beyond (metal).
- **A tool's grade follows from how well its head bites** (203's hardness and toughness). Each grade it's short takes
  2.5× as long and wears it 3× as fast; each over, a little quicker. **Never a wall:** a player who starts on granite can
  still get their first stone, slowly, by hand.
- **The client works out the same time** the server does: the grade is a block's `level` and a tool's `maxlevel`, which
  Luanti already sends and never used.
- **Wear in one place** (`engine/runtime/game/wear`): digging, boring, chopping, tilling, mowing, striking and carving.
  Creative wears nothing.
- **Every form has a job:** hammer (crushes stone to gravel, gravel to sand; a blunt blow), chisel (dresses stone into
  bricks), knife (a kill gives the most it can; leather goes further), sickle and scythe (mow what's ripe or wild about
  where they cut, leaving what's still growing), shears (wool off a living sheep), saw (six planks a log, not four).
- **A recipe can use a tool:** `with: ["tag:chisel"]`. It's kept, and worn. That's what makes hand work and, later, a
  machine's the same process.
- **Two worn tools of a kind make a better one** in the grid.
- **Tongs wait** until heat in the world is something to be held away from: nothing they'd do today is real.
- **A gem edge is set in a steel tool:** the recipe takes the steel one.

## Not this sprint

Breaking giving rubble or cut blocks by the tool (the next slice in AGENTS.md). Swords and the rest of what's for
fighting (206). Wear on a worn-out tool's looks.

## Built

**Tools.** 214 items: eleven forms in every material that takes them, and the two iron swords. One design a form
(`registry/mods/tools/server/shapes.ts`), drawn in a kit of materials; a gem or carbide is an edge set in steel. Recipes for
each, by its shard, stone, plank, bone or ingot.

**Digging.** `gear::rockGrade` and `Worked::grade`; `define/materials/hardness` sets each cracked block's `level`;
`getDigParams` holds one against the other. By hand, soft rock is 3 s (was 6 for all), the world's granite about 28. A shovel bores as
fast as its material digs.

**Wear.** `runtime/game/wear`, one place. The server now checks that what's held can carve what's carved.

**Forms' jobs.** `Field::mow`; `Creature::shorn` and a species' `fleece`; a clean kill (`drops::Taken`); recipes' `with`;
mending two into one; the tooltip says what a tool bites and what it has left.

**Changed on the way.** A wooden shovel and mallet have patterns of their own (a bar stool's and a sign's were theirs).

**Owed.** Nothing smelts titanium or aluminium. A shorn sheep looks as it did. A tool breaking is told in a line, with no
sound. Mowing shows at once only where it's aimed; the rest when the server says. Tongs, until heat is in the world.
