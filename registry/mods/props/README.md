# @terraverse/props

Things to put in a map (sprint 190). Each is its blocks, made when the mod loads, and a thing declared from them
(`content.things.create`): the blocks as offsets from where it's put, which any scene places whole by name, facing a
side.

| Thing | What | Light |
|---|---|---|
| `props:lamp_post` | an iron post three high, a lantern on top | 14 |
| `props:lantern` | a lantern alone: on a wall's face, beside a door | 14 |
| `props:ceiling_lamp` | hung under a ceiling (`up: storey.height`) | 13 |
| `props:fire_barrel` | a rusted drum with a fire in it | 14 |

```ts
// in a scene's layout; nothing imported: the server runs @terraverse/props
scene.thing("corner lamp", "props:lamp_post", { at: [37, 37] })
inn.south.thing("inn lantern", "props:lantern", { at: 11 })
```

Pictures are drawn by hand (`art.texture`), as the torch is. Holdout's town is lit with them.

**Not yet:** lights that go out and come on (a power switch), flicker, the fire as the world's fire.
