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

/** lab.html's intents: only answered while a lab runs (terraverse --lab). */
export type LabIntents = {
    "lab.knobs": { request: {}; response: LabKnobs }
    /** Refused: no such knob, text that isn't a value, or one out of its range. */
    "lab.set": { request: { name: string; value: string }; response: { tier: string; knobs: LabKnobs } }
    /** One knob back to what's saved, or every knob. */
    "lab.reset": { request: { name?: string }; response: LabKnobs }
    /** Show the world made with the saved tuning, or the edited (A/B). */
    "lab.flip": { request: { saved: boolean }; response: LabKnobs }
    /** The edited knobs into the checkout's tuning.json. */
    "lab.save": { request: {}; response: { changed: string[]; knobs: LabKnobs } }
}
