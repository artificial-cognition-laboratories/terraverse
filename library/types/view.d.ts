// A mod's view/ (sprint 187): its panels (view/<name>.vue), HUD pieces (view/hud/<name>.vue) and what it
// draws over a film (view/film/<name>.vue).
// Each runs in the mod's own sandboxed frame, where Vue and the game's kit are served by the game:
// the kit's components are in every .vue file without an import. Props come from the server
// (`player.ui.open`, `player.ui.hud`); what a piece asks for, its `defineEmits`, goes back to it.
// Seen by an editor with `vue` as the mod's devDependency, for its types only: it's never bundled.
import type { DefineComponent } from "vue"

type Tone = "ok" | "warn" | "danger"

declare module "vue" {
    export interface GlobalComponents {
        /** A titled box, the game's own: `actions` and `lead` slots in its header. */
        Panel: DefineComponent<{ title?: string }>
        Button: DefineComponent<{ variant?: "primary" | "plain" | "ghost" | "danger"; size?: "lg" | "md" | "sm"; disabled?: boolean; busy?: boolean }>
        /** How full: `value` of `max`, with `marks` along it. */
        Meter: DefineComponent<{ value: number; max: number; label: string; marks?: number[]; tone?: Tone }>
        /** Numbers side by side, each over its label; a `lit` one stands out. */
        Readout: DefineComponent<{ items: readonly { label: string; value: string; lit?: boolean }[] }>
        /** A kicker over a title, and a line under it. */
        Heading: DefineComponent<{ kicker: string; title: string; lede?: string | null }>
        /** A titled group in a panel. */
        Section: DefineComponent<{ title: string; hint?: string }>
        /** Over `seconds`, or at `value` (0–1): one of them. */
        Progress: DefineComponent<{ seconds?: number; value?: number; label?: string }>
        /** A line that needs reading: info, warn or danger. */
        Notice: DefineComponent<{ tone?: "info" | "warn" | "danger" }>
    }
}

declare module "@terraverse/view" {
    /**
     * In a piece over a film (view/film/): the moment it's drawn at, `t` s into the `seconds` it's up. Draw from it
     * alone, never a clock: a film's frames are drawn slower than they're shown. CSS animations are held to it for you.
     */
    export function useFilm(): { readonly t: number; readonly seconds: number }
}
