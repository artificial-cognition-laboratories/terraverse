/** Every sense but the eye, by its name in a fit: the engine's table (client/app/headless/senses.cpp), its channel `/<name>`. */
export const SENSES = ["imu", "contact", "interoception", "position", "blocks", "chat", "joints"] as const
export type SenseName = (typeof SENSES)[number]

/** One sense as asked for: readings a second, and noise (one standard deviation, in its unit). Neither said, its own rate and none. */
export type SenseFit = { rate?: number; noise?: number }

/** A fit resolved: exactly what a body is given, and what the engine's told (client/app/headless/fit.h). */
export type Fitted = {
    eye: { width: number; height: number; rate: number } | null
    senses: Partial<Record<SenseName, SenseFit>>
    muscles: boolean
    skills: "every" | string[]
    knows: "seen" | "loaded"
    truth: boolean
}
