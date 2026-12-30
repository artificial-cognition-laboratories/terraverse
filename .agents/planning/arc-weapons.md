# Arc: weapons, stone age to military

Agreed with Cody, 29 December 2026: replace the four guns with replicas of real weapons, wide enough for survival (melee,
bows, black powder) and Holdout (mostly the World Wars, more from the Crate). Every plausible material where a weapon's a form.

## Two families

- **Forms × materials**, as tools and armour are: twelve melee forms, bows, thrown things. Numbers from `matter/gear`.
- **Replicas**: one real weapon at its real size. What's written is what's published: cartridge, bullet, muzzle speed, rate,
  capacity, weight. Harm follows from the bullet's energy; recoil from its momentum over the gun's weight.

Designations, never makers' marks. (Some names are trademarks: a lawyer's look before a commercial release.)

## The set

| Era | Weapons |
|---|---|
| Melee forms | shortsword, longsword, club, dagger, greatsword, rapier, sabre, battleaxe, mace, warhammer, spear, halberd |
| Thrown and strung | sling, atlatl, throwing axe, self bow, recurve, longbow, crossbow, compound bow |
| Black powder | hand cannon, matchlock arquebus, flintlock pistol, blunderbuss, Brown Bess, Baker rifle, Colt 1851 Navy, Springfield 1861 |
| Frontier | Single Action Army, Winchester 1873, Sharps 1874, coach gun, Gatling gun |
| World wars | M1911, Luger P08, Webley Mk VI, Thompson, MP 40, PPSh-41, Sten, Kar98k, Mosin–Nagant, Lee–Enfield, M1 Garand, M1 Carbine, StG 44, BAR, Bren, MG 42, M1897, Bazooka, M2 flamethrower |
| Cold War to modern | M9, Glock 17, Model 29, Desert Eagle, Uzi, MP5, P90, AK-47, M16A1, M4A1, FAL, AUG, G36, SVD, M24, AWM, M82, Remington 870, SPAS-12, AA-12, M60, PKM, M249, M134, RPG-7, M79 |
| Explosives | dynamite, Mk 2, stick grenade, M67, Molotov, smoke, Claymore, C4 |
| Modern melee | combat knife, machete, bayonet, baseball bat, crowbar, fire axe |

## The engine

1. **Actions**: single, bolt, lever, pump, revolver, semi, burst, auto. What the trigger does, and what's worked between shots.
2. **Moving parts** (`content.items`' `moving`): a slide, bolt, pump, lever, hammer, cylinder, magazine, barrel, string, each a
   shape and its travel. The mod says how far, the engine when (`library/universe/arms/src/works.h`); a hand goes with what it works.
3. **Reloads**: whole, a clip, or a round at a time, which firing breaks off.
4. **Recoil by weight**, and the gun moving in the hands.
5. **Scopes** by magnification. **Rockets and grenades**: a shot that bursts where it lands. **Bows**: held to draw, loosed.
6. **Guns are drawn at 128 cells a metre** (7.8 mm), chosen by eye: at 32 an M1911 is seven cells long and can't be told from a Luger.
7. **Through thin walls**: a shot pays for what it passes by its thickness and strength.
8. **Fighting hand to hand** (sprint 206's): reach and sweep by form, crits, block and parry, stagger, knockback.

## Order

A. The engine's guns (1–6) with the M1911. B. Every gun and explosive. C. Holdout's set. D. Melee, bows and fighting. E. Survival's recipes.
