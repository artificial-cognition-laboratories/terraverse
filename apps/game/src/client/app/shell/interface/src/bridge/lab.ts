/**
 * A lab (src/client/app/shell/lab/lab.h, planning/sprint-172-terragen-lab.md): a library's tuning
 * constants, tuned by eye on lab.html. The engine holds every value: the page shows what lab.knobs
 * (or the last verb) answered, and sends text as a person writes it (`1/160`, `0.8`, `3`).
 */
export type LabKnob = {
    /** group.knob */
    name: string
    kind: "fix" | "int"
    /** What a change to it makes again (the library's tiers: terragen's "grid" or "world"). */
    tier: string
    /** As edited, as its tuning.json says, and as this build was built with. */
    value: string
    saved: string
    shipped: string
    min: string
    max: string
    unit: string
    why: string
    /** The same as numbers, for a slider (a fixed value in its units). */
    numbers: { value: number; min: number; max: number }
}
export type LabGroup = { name: string; why: string; knobs: LabKnob[] }
/** `revision` changes with every tuning shown: the planet's body carries it, so a change is a new body. */
export type LabKnobs = { revision: number; showing: "edited" | "saved"; groups: LabGroup[] }

/**
 * How the terragen lab looks at the land (planetarium/bench/look.h): a camera that leans in as it comes down, a sun
 * set by hand (radians: its bearing clockwise from north, its height over the horizon), the land drawn `lift` times
 * as tall and its slopes shaded `relief` times as steep, shadows, and holes in the land shown magenta.
 */
export type LabLook = {
    on: boolean; tilt: number; azimuth: number; elevation: number; lift: number; relief: number; shadows: boolean; holes: boolean
    /** What colours the land: 0 its own, 1 height (a ramp and contours), 2 slope, 3 roughness; `ramp`, the blocks the height colours span */
    colour: 0 | 1 | 2 | 3; ramp: number
}

/** A place on the planet, radians. */
export type LabPlace = { latitude: number; longitude: number }
/** The terragen lab's land at a place (lab/terragen/readout.h): blocks over the sea, what each part adds, the grid cell under it. */
export type LabReading = LabPlace & {
    height: number; water: number | null; parts: Record<string, number>
    cell: { index: number; setting: string; province: string; raised: number; worn: number; belt: number; oldness: number; rain: number }
}
/** Along a line: `length` blocks, each sample's height, water and what each part adds. */
export type LabProfile = { length: number; heights: number[]; water: (number | null)[]; parts: Record<string, number[]> }

/** Where the camera is (planetarium/camera.h's Placed): over a place (radians), blocks from the ground it looks at, turned from north and leaning (radians). */
export type LabCamera = LabPlace & { altitude: number; heading: number; tilt: number }

/** lab.html's intents: only answered while a lab runs (terraverse --lab). */
export type LabIntents = {
    "lab.knobs": { request: {}; response: LabKnobs }
    /** The terragen lab's camera where it is (null: nothing shown), and put somewhere (eased there). */
    "lab.camera": { request: {}; response: LabCamera | null }
    "lab.goto": { request: LabCamera; response: null }
    /** The terragen lab's: the place under a page pixel, or under the mouse now (none given); null off the planet. */
    "lab.pick": { request: { x?: number; y?: number }; response: LabPlace | null }
    /** The terragen lab's land at a place. */
    "lab.read": { request: LabPlace; response: LabReading }
    /** Along the great circle from one place to another, its line drawn on the land. */
    "lab.profile": { request: { from: LabPlace; to: LabPlace; samples: number }; response: LabProfile }
    /** The grid's making: each stage's name, then one drawn as a map (equirectangular, base64 RGBA). */
    "lab.stages": { request: {}; response: string[] }
    "lab.stage": { request: { index: number; width: number }; response: { width: number; height: number; top: number; rgba: string } }
    /** The profile's line off the land. */
    "lab.unline": { request: {}; response: null }
    /** The terragen lab's: how the planet's drawn (refused: a value out of its range). */
    "lab.look": { request: LabLook; response: null }
    /** Refused: no such knob, text that isn't a value, or one out of its range. */
    "lab.set": { request: { name: string; value: string }; response: { tier: string; knobs: LabKnobs } }
    /** One knob back to what's saved, or every knob. */
    "lab.reset": { request: { name?: string }; response: LabKnobs }
    /** Show the world made with the saved tuning, or the edited (A/B). */
    "lab.flip": { request: { saved: boolean }; response: LabKnobs }
    /** The edited knobs into the checkout's tuning.json. */
    "lab.save": { request: {}; response: { changed: string[]; knobs: LabKnobs } }
}
