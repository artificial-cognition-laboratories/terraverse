# Sprint 130: plants as objects

Flora is a graph now (`library/life/flora/README.md`): its thick beams are the map's wood, and the
rest of a tree (its crown) is drawn from the sprig at its foot. That's in the game and looks right,
but it's drawn inside its foot's map block mesh: forests are laggy, a crown's culled with its foot's
block, and it's lit as its foot (dark under a canopy). This sprint makes a plant an object: the
foundation for pushing through brush and harvesting.

## The idea

A plant is a primitive with the four parts every primitive has:

| Part | For plants |
|---|---|
| Properties | lineage × site (genes, traits); its graph is the plant |
| Sparse state | per plant, kept by map blocks as sprigs are: id, pose, foot; later what's been taken (cut axes, stripped leaves, fruit) and its regrowth clock |
| Mod verbs | query a plant at, harvest, subscribe to cut and grown (policy: what's worth what, regrowth) |
| Couplings | wood is matter's (burns, has density); the body feels its stiffness; weather's wind pushes it |

The graph is its skeleton: each axis a chain of points with a parent. Bending, wind and pushing are
springs on that chain, stiffness from radius and wood; leaf shapes ride on their node, kept whole.

## Steps

1. **Plant objects** (this sprint's first slice). The client draws each crown on its own
   (`client/views/game/plants`), not in a map block's mesh: one mesh per plant id and detail, shared,
   placed by its block's transform (atlas or not), lit where its crown is. Distance picks its detail.
   Fixes the lag (map meshes no longer carry crowns), the culling and the light.
2. **Ground fit.** The foot on the true surface (sixteenths), the trunk's wood run into the ground;
   a site's aspect (which way its slope faces): stems set off square to the slope and turn upright;
   each lineage's steepest ground.
3. **Spines.** Spring chains on the graph near players (Live), at rest further (Settled); the body
   pushes them, wind is a force on them; the old sway shader goes. Resistance from what's bent
   slows the body a little (the server's word), the bending itself is the client's.
4. **Harvest.** A ray against beams and leaf clusters; the parts taken kept on the plant; tool ×
   material decides what comes out (hands: leaves and green stems; a knife on a branch: a stick;
   the trunk is mined as it is); mass from the graph and the substance; regrowth Scheduled.

## Decided

- Voxel styled: square beams, leaves as voxel shapes.
- Pushing slows for real but slightly (server); bending is the client's.
- First harvest: leaves and sticks off shrubs (the making-and-moving first slice wants sticks).

## Known after step 1

- Plants are found among the blocks the map draws: a crown whose foot's block isn't loaded isn't
  drawn.
- A crown is one light (its brightest of a few samples up its height), not per vertex.
- Not instanced on the GPU yet: a draw call a plant, each a shared static buffer.
