/** The session's music, played in this order and round again. Files are apps/game/assets/music,
 *  served at /music/ by the dev server (vite.config.ts); credits in assets/CREDITS.md and Attributions. */
export const TRACKS = [
    { title: "If Gaia Was One Of Us Part Four", file: "if-gaia-was-one-of-us-part-four-denovaire-main-version-25244-02-27.mp3" },
    { title: "The Farwatch Plains", file: "the-farwatch-plains-ian-aisling-main-version-47698-03-10.mp3" },
    { title: "Kinetic", file: "kinetic-revo-main-version-17657-04-16.mp3" },
    { title: "Perspectives", file: "perspectives-kevin-macleod-main-version-11-58-10847.mp3" },
] as const

export type Track = (typeof TRACKS)[number]
