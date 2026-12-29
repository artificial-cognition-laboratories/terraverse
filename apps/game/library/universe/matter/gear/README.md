# gear

What a tool, a weapon or armour is like in what it's made of (sprint 203, `.agents/planning/arc-gear.md`). An item is
form × material; every number between them is worked out here, never authored.

## The door: `gear.h`

- **`Materials::load(dir)`**: `assets/matter/gear.json`, each material a substance or a blend (which gives its density)
  with its Vickers hardness, strength and toughness. An alloy's numbers are its own: averaging its parts gets them wrong.
- **`form(id, json)`**: a form as `assets/world/forms.json` has it: its head and haft in cm³, the harm it does by kind,
  and what it takes, by group (`metal`) or material (`flint`).
- **`work(form, material)`**: its mass, swing, pace, harm (cut, pierce, blunt) and how many blows it lasts, each
  against the form in steel.

How each follows, and the powers they're raised to, is `src/worked.cpp`. To read the whole table:
`gear_tests -ts=sheet --no-skip`.

Pure, no threads; a `Materials` is immutable once loaded.

What rock it bites (`grade`, against `rockGrade` of a rock's crushing strength) follows from how well its head does.

Owed: armour's constructions (205).
