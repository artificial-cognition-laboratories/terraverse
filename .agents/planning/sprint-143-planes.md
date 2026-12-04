# Sprint 143: Planes

An aluminium aircraft built only from parts and joints, flown from its seat. It sets the standard
for flying machines as the buggy did for driving ones: what we build, a player can later build
the same way. Lift still comes from shape (sprint 103); nothing is a wing by name.

## Plan

1. **Aero across the assembly.** Wings are found over every body together, so an aileron on its
   own hinge is part of its wing, and its aspect is the whole wing's. Thin sections join into a
   wing; a thick one (a fuselage) doesn't, but a wing is bridged across it when its two halves
   line up. A tail is no longer counted into the main wing's aspect.
2. **Driven hinges: control surfaces.** A `control` joint is a hinge with a motor that holds an
   angle: the stick's `pitch`, `roll` or `yaw` × its throw (degrees, signed). Aero needs nothing
   new: the moving body's surfaces meet the air at their new angle.
3. **The pilot.** `Pilot` (beside `Driver`): keys to stick, rudder and a throttle lever that stays
   where it's left. W/S pitch, A/D roll, `[`/`]` rudder, Shift/Ctrl throttle, Space wheel brakes.
   On the ground the nose wheel steers by rudder and roll.
4. **Propellers.** A part that's a propeller turns its engine's power into thrust along its axle:
   strong standing, falling off with airspeed (momentum theory), by the field's air density, so
   it does nothing on the Moon. Its diameter is read from its shape. The bench marks where it pushes.
5. **The wire.** Network protocol 113 (the drive carries yaw and throttle), mod wire protocol 9
   (control joints, propellers).
6. **The aircraft.** `vehicles:plane`: a high-wing aluminium monoplane, a tractor propeller,
   ailerons, elevator, rudder, a tricycle undercarriage on the buggy's wheels.
7. **`check:flight`:** it takes off, climbs, answers roll and pitch, stalls and recovers.
   A wiki scene: a wing turned through its angles to its stall.

## Built

(as it lands)
