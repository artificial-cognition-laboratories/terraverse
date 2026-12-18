/** The session's music, played in this order and round again. Files are apps/game/assets/music,
 *  served at /music/ by the dev server (vite.config.ts); credits in assets/CREDITS.md and Attributions.
 *  `release` tracks have their licence recorded and ship in the built UI (dist/music); the rest are
 *  the local preview's only. vite.config.ts reads this list to copy them. */
export const TRACKS = [
    { title: "Shredder", file: "shredder-evgeny-bardyuzha-main-version-47098-01-57.mp3", release: true },
    { title: "If Gaia Was One Of Us Part Four", file: "if-gaia-was-one-of-us-part-four-denovaire-main-version-25244-02-27.mp3", release: false },
    { title: "The Farwatch Plains", file: "the-farwatch-plains-ian-aisling-main-version-47698-03-10.mp3", release: false },
    { title: "Kinetic", file: "kinetic-revo-main-version-17657-04-16.mp3", release: true },
    { title: "Perspectives", file: "perspectives-kevin-macleod-main-version-11-58-10847.mp3", release: false },
] as const

export type Track = (typeof TRACKS)[number]

/** What this build plays: everything in the local preview, only the licensed tracks in a release. */
export function playable(dev: boolean): readonly Track[] {
    return dev ? TRACKS : TRACKS.filter(track => track.release)
}
